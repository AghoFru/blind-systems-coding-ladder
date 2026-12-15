use crate::lexer::{lex, FuncName, Sym, Token};
use crate::store::Cell;

#[derive(Clone, Copy)]
pub enum BinOp {
    Add,
    Sub,
    Mul,
    Div,
}

#[derive(Clone, Copy)]
pub enum CmpOp {
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
}

#[derive(Clone, Copy)]
pub enum AggFn {
    Sum,
    Min,
    Max,
    Count,
}

pub enum Arg {
    /// `None` when a corner is not a valid cell.
    Range(Option<(Cell, Cell)>),
    Expr(Expr),
}

pub enum Expr {
    Num(i64),
    Ref(Option<Cell>),
    Neg(Box<Expr>),
    Bin(BinOp, Box<Expr>, Box<Expr>),
    Cmp(CmpOp, Box<Expr>, Box<Expr>),
    If(Box<Expr>, Box<Expr>, Box<Expr>),
    Agg(AggFn, Vec<Arg>),
}

/// Returns `None` when the text is not a valid formula.
pub fn parse_formula(src: &[u8]) -> Option<Expr> {
    let mut p = Parser {
        tokens: lex(src)?,
        pos: 0,
    };
    let expr = p.cmp()?;
    if p.pos == p.tokens.len() {
        Some(expr)
    } else {
        None
    }
}

struct Parser {
    tokens: Vec<Token>,
    pos: usize,
}

impl Parser {
    fn peek(&self, ahead: usize) -> Option<Token> {
        self.tokens.get(self.pos + ahead).copied()
    }

    fn peek_sym(&self, ahead: usize) -> Option<Sym> {
        match self.peek(ahead) {
            Some(Token::Sym(s)) => Some(s),
            _ => None,
        }
    }

    fn expect(&mut self, sym: Sym) -> Option<()> {
        if self.peek_sym(0) == Some(sym) {
            self.pos += 1;
            Some(())
        } else {
            None
        }
    }

    fn cmp(&mut self) -> Option<Expr> {
        let left = self.sum()?;
        let op = match self.peek_sym(0) {
            Some(Sym::Eq) => CmpOp::Eq,
            Some(Sym::Ne) => CmpOp::Ne,
            Some(Sym::Lt) => CmpOp::Lt,
            Some(Sym::Le) => CmpOp::Le,
            Some(Sym::Gt) => CmpOp::Gt,
            Some(Sym::Ge) => CmpOp::Ge,
            _ => return Some(left),
        };
        self.pos += 1;
        let right = self.sum()?;
        Some(Expr::Cmp(op, Box::new(left), Box::new(right)))
    }

    fn sum(&mut self) -> Option<Expr> {
        let mut left = self.prod()?;
        loop {
            let op = match self.peek_sym(0) {
                Some(Sym::Plus) => BinOp::Add,
                Some(Sym::Minus) => BinOp::Sub,
                _ => return Some(left),
            };
            self.pos += 1;
            let right = self.prod()?;
            left = Expr::Bin(op, Box::new(left), Box::new(right));
        }
    }

    fn prod(&mut self) -> Option<Expr> {
        let mut left = self.unary()?;
        loop {
            let op = match self.peek_sym(0) {
                Some(Sym::Star) => BinOp::Mul,
                Some(Sym::Slash) => BinOp::Div,
                _ => return Some(left),
            };
            self.pos += 1;
            let right = self.unary()?;
            left = Expr::Bin(op, Box::new(left), Box::new(right));
        }
    }

    fn unary(&mut self) -> Option<Expr> {
        if self.peek_sym(0) == Some(Sym::Minus) {
            self.pos += 1;
            return Some(Expr::Neg(Box::new(self.unary()?)));
        }
        self.primary()
    }

    fn primary(&mut self) -> Option<Expr> {
        let token = self.peek(0)?;
        self.pos += 1;
        match token {
            Token::Num(n) => Some(Expr::Num(n)),
            Token::Ref(r) => Some(Expr::Ref(r)),
            Token::Sym(Sym::LParen) => {
                let inner = self.cmp()?;
                self.expect(Sym::RParen)?;
                Some(inner)
            }
            Token::Func(f) => {
                self.expect(Sym::LParen)?;
                self.call(f)
            }
            Token::Sym(_) => None,
        }
    }

    fn call(&mut self, func: FuncName) -> Option<Expr> {
        let agg = match func {
            FuncName::If => {
                let cond = self.cmp()?;
                self.expect(Sym::Comma)?;
                let then = self.cmp()?;
                self.expect(Sym::Comma)?;
                let other = self.cmp()?;
                self.expect(Sym::RParen)?;
                return Some(Expr::If(Box::new(cond), Box::new(then), Box::new(other)));
            }
            FuncName::Sum => AggFn::Sum,
            FuncName::Min => AggFn::Min,
            FuncName::Max => AggFn::Max,
            FuncName::Count => AggFn::Count,
        };
        let mut args = vec![self.arg()?];
        while self.peek_sym(0) == Some(Sym::Comma) {
            self.pos += 1;
            args.push(self.arg()?);
        }
        self.expect(Sym::RParen)?;
        Some(Expr::Agg(agg, args))
    }

    fn arg_ends(&self, ahead: usize) -> bool {
        matches!(self.peek_sym(ahead), Some(Sym::Comma | Sym::RParen))
    }

    fn arg(&mut self) -> Option<Arg> {
        if let Some(Token::Ref(first)) = self.peek(0) {
            if self.peek_sym(1) == Some(Sym::Colon) {
                // A colon is only legal in `REF : REF` directly inside an argument list.
                let Some(Token::Ref(second)) = self.peek(2) else {
                    return None;
                };
                if !self.arg_ends(3) {
                    return None;
                }
                self.pos += 3;
                return Some(Arg::Range(first.zip(second)));
            }
            if self.arg_ends(1) {
                self.pos += 1;
                return Some(Arg::Range(first.map(|c| (c, c))));
            }
        }
        Some(Arg::Expr(self.cmp()?))
    }
}
