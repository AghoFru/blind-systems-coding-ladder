use crate::ast::*;
use crate::errors::{new_error, ErrKind, SqlError, SqlResult};
use crate::lexer::{TokKind, Token};
use crate::storage::{ColType, Column};

/// Turns the tokens of one statement (without the trailing semicolon) into a Stmt.
struct Parser<'a> {
    toks: &'a [Token],
    pos: usize,
}

const RESERVED_WORDS: [&str; 24] = [
    "select", "from", "where", "group", "by", "order", "limit", "offset", "asc", "desc",
    "insert", "into", "values", "update", "set", "delete", "create", "table", "and", "or",
    "not", "is", "null", "as",
];

fn agg_from_name(name: &str) -> Option<AggFunc> {
    match name {
        "count" => Some(AggFunc::Count),
        "sum" => Some(AggFunc::Sum),
        "min" => Some(AggFunc::Min),
        "max" => Some(AggFunc::Max),
        _ => None,
    }
}

pub fn parse_statement(toks: &[Token]) -> SqlResult<Stmt> {
    let mut p = Parser { toks, pos: 0 };
    let st = if p.accept_keyword("create") {
        p.parse_create()?
    } else if p.accept_keyword("insert") {
        p.parse_insert()?
    } else if p.accept_keyword("select") {
        p.parse_select()?
    } else if p.accept_keyword("delete") {
        p.parse_delete()?
    } else if p.accept_keyword("update") {
        p.parse_update()?
    } else {
        return Err(p.syntax_error());
    };
    if p.pos < toks.len() {
        return Err(p.syntax_error());
    }
    Ok(st)
}

struct OpSpec {
    text: &'static str,
    op: BinOp,
    word: bool,
}

const fn spec(text: &'static str, op: BinOp, word: bool) -> OpSpec {
    OpSpec { text, op, word }
}

// Binary operator levels from the loosest to the tightest binding. NOT_LEVEL holds the
// prefix NOT and CMP_LEVEL also takes IS [NOT] NULL.
const NOT_LEVEL: usize = 2;
const CMP_LEVEL: usize = 3;

const BINARY_LEVELS: [&[OpSpec]; 6] = [
    &[spec("or", BinOp::Or, true)],
    &[spec("and", BinOp::And, true)],
    &[],
    &[
        spec("=", BinOp::Eq, false),
        spec("<>", BinOp::Ne, false),
        spec("<=", BinOp::Le, false),
        spec(">=", BinOp::Ge, false),
        spec("<", BinOp::Lt, false),
        spec(">", BinOp::Gt, false),
    ],
    &[spec("+", BinOp::Add, false), spec("-", BinOp::Sub, false)],
    &[spec("*", BinOp::Mul, false), spec("/", BinOp::Div, false), spec("%", BinOp::Mod, false)],
];

impl<'a> Parser<'a> {
    fn syntax_error(&self) -> SqlError {
        match self.toks.get(self.pos) {
            Some(t) => new_error(ErrKind::Syntax, format!("syntax error near '{}'", t.text)),
            None => new_error(ErrKind::Syntax, "syntax error at end of statement"),
        }
    }

    fn peek_keyword(&self, kw: &str) -> bool {
        self.toks.get(self.pos).is_some_and(|t| t.kind == TokKind::Ident && t.text == kw)
    }

    fn accept_keyword(&mut self, kw: &str) -> bool {
        let found = self.peek_keyword(kw);
        if found {
            self.pos += 1;
        }
        found
    }

    fn expect_keyword(&mut self, kw: &str) -> SqlResult<()> {
        if self.accept_keyword(kw) {
            Ok(())
        } else {
            Err(self.syntax_error())
        }
    }

    fn peek_symbol(&self, sym: &str) -> bool {
        self.toks.get(self.pos).is_some_and(|t| t.kind == TokKind::Symbol && t.text == sym)
    }

    fn accept_symbol(&mut self, sym: &str) -> bool {
        let found = self.peek_symbol(sym);
        if found {
            self.pos += 1;
        }
        found
    }

    fn expect_symbol(&mut self, sym: &str) -> SqlResult<()> {
        if self.accept_symbol(sym) {
            Ok(())
        } else {
            Err(self.syntax_error())
        }
    }

    fn expect_ident(&mut self) -> SqlResult<String> {
        match self.toks.get(self.pos) {
            Some(t) if t.kind == TokKind::Ident && !RESERVED_WORDS.contains(&t.text.as_str()) => {
                self.pos += 1;
                Ok(t.text.clone())
            }
            _ => Err(self.syntax_error()),
        }
    }

    fn expect_int(&mut self) -> SqlResult<i64> {
        match self.toks.get(self.pos) {
            Some(t) if t.kind == TokKind::Int => {
                self.pos += 1;
                Ok(t.int)
            }
            _ => Err(self.syntax_error()),
        }
    }

    /// Calls item once, then again after every comma.
    fn parse_comma_list<T>(
        &mut self,
        mut item: impl FnMut(&mut Self) -> SqlResult<T>,
    ) -> SqlResult<Vec<T>> {
        let mut list = Vec::new();
        loop {
            list.push(item(self)?);
            if !self.accept_symbol(",") {
                return Ok(list);
            }
        }
    }

    /// Parses WHERE <expr> when the keyword is present.
    fn parse_optional_where(&mut self) -> SqlResult<Option<Expr>> {
        if !self.accept_keyword("where") {
            return Ok(None);
        }
        Ok(Some(self.parse_expr()?))
    }

    fn parse_create(&mut self) -> SqlResult<Stmt> {
        self.expect_keyword("table")?;
        let table = self.expect_ident()?;
        self.expect_symbol("(")?;
        let columns = self.parse_comma_list(|p| {
            let name = p.expect_ident()?;
            let ty = if p.accept_keyword("int") || p.accept_keyword("integer") {
                ColType::Int
            } else if p.accept_keyword("text") {
                ColType::Text
            } else {
                return Err(p.syntax_error());
            };
            Ok(Column { name, ty })
        })?;
        self.expect_symbol(")")?;
        Ok(Stmt::Create { table, columns })
    }

    fn parse_insert(&mut self) -> SqlResult<Stmt> {
        self.expect_keyword("into")?;
        let table = self.expect_ident()?;
        let mut columns = Vec::new();
        if self.accept_symbol("(") {
            columns = self.parse_comma_list(|p| p.expect_ident())?;
            self.expect_symbol(")")?;
        }
        self.expect_keyword("values")?;
        let rows = self.parse_comma_list(|p| {
            p.expect_symbol("(")?;
            let row = p.parse_comma_list(|p| p.parse_expr())?;
            p.expect_symbol(")")?;
            Ok(row)
        })?;
        Ok(Stmt::Insert { table, columns, rows })
    }

    fn parse_select_item(&mut self) -> SqlResult<SelectItem> {
        if self.accept_symbol("*") {
            return Ok(SelectItem::Star);
        }
        let expr = self.parse_expr()?;
        let alias = if self.accept_keyword("as") { Some(self.expect_ident()?) } else { None };
        Ok(SelectItem::Expr(NamedExpr { expr, alias }))
    }

    fn parse_select(&mut self) -> SqlResult<Stmt> {
        let items = self.parse_comma_list(|p| p.parse_select_item())?;
        self.expect_keyword("from")?;
        let table = self.expect_ident()?;
        let where_clause = self.parse_optional_where()?;
        let mut group_by = Vec::new();
        if self.accept_keyword("group") {
            self.expect_keyword("by")?;
            group_by = self.parse_comma_list(|p| p.parse_expr())?;
        }
        let mut order_by = Vec::new();
        if self.accept_keyword("order") {
            self.expect_keyword("by")?;
            order_by = self.parse_order_list()?;
        }
        let mut limit = None;
        let mut offset = 0;
        if self.accept_keyword("limit") {
            limit = Some(self.expect_int()?);
            if self.accept_keyword("offset") {
                offset = self.expect_int()?;
            }
        }
        Ok(Stmt::Select(SelectStmt { table, items, where_clause, group_by, order_by, limit, offset }))
    }

    fn parse_order_list(&mut self) -> SqlResult<Vec<OrderItem>> {
        let mut desc = false;
        self.parse_comma_list(|p| {
            let expr = p.parse_expr()?;
            if p.accept_keyword("desc") {
                desc = true;
            } else if p.accept_keyword("asc") {
                desc = false;
            }
            Ok(OrderItem { expr, desc })
        })
    }

    fn parse_delete(&mut self) -> SqlResult<Stmt> {
        self.expect_keyword("from")?;
        let table = self.expect_ident()?;
        let where_clause = self.parse_optional_where()?;
        Ok(Stmt::Delete { table, where_clause })
    }

    fn parse_update(&mut self) -> SqlResult<Stmt> {
        let table = self.expect_ident()?;
        self.expect_keyword("set")?;
        let sets = self.parse_comma_list(|p| {
            let column = p.expect_ident()?;
            p.expect_symbol("=")?;
            let value = p.parse_expr()?;
            Ok(Assignment { column, value })
        })?;
        let where_clause = self.parse_optional_where()?;
        Ok(Stmt::Update { table, sets, where_clause })
    }

    fn parse_expr(&mut self) -> SqlResult<Expr> {
        self.parse_level(0)
    }

    fn match_op(&mut self, level: usize) -> Option<BinOp> {
        for s in BINARY_LEVELS[level] {
            let hit = if s.word { self.accept_keyword(s.text) } else { self.accept_symbol(s.text) };
            if hit {
                return Some(s.op);
            }
        }
        None
    }

    fn parse_level(&mut self, level: usize) -> SqlResult<Expr> {
        if level == BINARY_LEVELS.len() {
            return self.parse_unary();
        }
        if level == NOT_LEVEL && self.accept_keyword("not") {
            let operand = Box::new(self.parse_level(level)?);
            return Ok(Expr::Unary { op: UnaryOp::Not, operand });
        }
        let mut left = self.parse_level(level + 1)?;
        while let Some(op) = self.match_op(level) {
            let right = self.parse_level(level + 1)?;
            left = Expr::Binary { op, left: Box::new(left), right: Box::new(right) };
            if level == CMP_LEVEL {
                return Ok(left);
            }
        }
        if level == CMP_LEVEL && self.accept_keyword("is") {
            let negated = self.accept_keyword("not");
            self.expect_keyword("null")?;
            left = Expr::IsNull { operand: Box::new(left), negated };
        }
        Ok(left)
    }

    fn parse_unary(&mut self) -> SqlResult<Expr> {
        if self.accept_symbol("-") {
            let operand = Box::new(self.parse_unary()?);
            return Ok(Expr::Unary { op: UnaryOp::Neg, operand });
        }
        self.parse_primary()
    }

    fn parse_primary(&mut self) -> SqlResult<Expr> {
        let toks = self.toks;
        let Some(tok) = toks.get(self.pos) else {
            return Err(self.syntax_error());
        };
        if tok.kind == TokKind::Int {
            self.pos += 1;
            return Ok(Expr::Int(tok.int));
        }
        if tok.kind == TokKind::Str {
            self.pos += 1;
            return Ok(Expr::Text(tok.text.clone()));
        }
        if self.accept_keyword("null") {
            return Ok(Expr::Null);
        }
        if self.accept_symbol("(") {
            let e = self.parse_expr()?;
            self.expect_symbol(")")?;
            return Ok(e);
        }
        if tok.kind == TokKind::Ident {
            return self.parse_name_or_call();
        }
        Err(self.syntax_error())
    }

    /// Parses a column reference or an aggregate call.
    fn parse_name_or_call(&mut self) -> SqlResult<Expr> {
        let name = self.expect_ident()?;
        if !self.accept_symbol("(") {
            return Ok(Expr::Column(name));
        }
        let Some(func) = agg_from_name(&name) else {
            return Err(new_error(ErrKind::Syntax, format!("unknown function \"{name}\"")));
        };
        let arg = if self.accept_symbol("*") {
            if func != AggFunc::Count {
                return Err(self.syntax_error());
            }
            None
        } else {
            Some(Box::new(self.parse_expr()?))
        };
        self.expect_symbol(")")?;
        Ok(Expr::Agg { func, arg })
    }
}
