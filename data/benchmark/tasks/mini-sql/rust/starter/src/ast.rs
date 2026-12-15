use crate::storage::Column;

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum UnaryOp {
    Not,
    Neg,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum BinOp {
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    And,
    Or,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum AggFunc {
    Count,
    Sum,
    Min,
    Max,
}

/// An expression tree. Structural equality is what GROUP BY and ORDER BY matching need.
#[derive(Debug, Clone, PartialEq)]
pub enum Expr {
    Int(i64),
    Text(String),
    Null,
    Column(String),
    Unary { op: UnaryOp, operand: Box<Expr> },
    Binary { op: BinOp, left: Box<Expr>, right: Box<Expr> },
    IsNull { operand: Box<Expr>, negated: bool },
    /// An aggregate call. `arg` is None for COUNT(*).
    Agg { func: AggFunc, arg: Option<Box<Expr>> },
}

#[derive(Debug, Clone)]
pub struct NamedExpr {
    pub expr: Expr,
    pub alias: Option<String>,
}

#[derive(Debug, Clone)]
pub enum SelectItem {
    Star,
    Expr(NamedExpr),
}

#[derive(Debug, Clone)]
pub struct OrderItem {
    pub expr: Expr,
    pub desc: bool,
}

#[derive(Debug, Clone)]
pub struct Assignment {
    pub column: String,
    pub value: Expr,
}

#[derive(Debug, Clone)]
pub struct SelectStmt {
    pub table: String,
    pub items: Vec<SelectItem>,
    pub where_clause: Option<Expr>,
    pub group_by: Vec<Expr>,
    pub order_by: Vec<OrderItem>,
    pub limit: Option<i64>,
    pub offset: i64,
}

/// A parsed statement. An empty `columns` list in Insert means "all columns in order".
#[derive(Debug, Clone)]
pub enum Stmt {
    Create { table: String, columns: Vec<Column> },
    Insert { table: String, columns: Vec<String>, rows: Vec<Vec<Expr>> },
    Select(SelectStmt),
    Delete { table: String, where_clause: Option<Expr> },
    Update { table: String, sets: Vec<Assignment>, where_clause: Option<Expr> },
}

/// Reports whether any node of the tree is an aggregate call.
pub fn contains_aggregate(e: &Expr) -> bool {
    match e {
        Expr::Agg { .. } => true,
        Expr::Unary { operand, .. } | Expr::IsNull { operand, .. } => contains_aggregate(operand),
        Expr::Binary { left, right, .. } => contains_aggregate(left) || contains_aggregate(right),
        Expr::Int(_) | Expr::Text(_) | Expr::Null | Expr::Column(_) => false,
    }
}
