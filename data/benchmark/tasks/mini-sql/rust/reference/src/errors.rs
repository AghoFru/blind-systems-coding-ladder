/// Classifies a SqlError. The kind is not printed, but callers can use it to tell user
/// mistakes apart from internal failures.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum ErrKind {
    Syntax,
    Catalog,
    Type,
    Runtime,
}

/// The only error type the engine returns.
#[derive(Debug, Clone, PartialEq)]
pub struct SqlError {
    pub kind: ErrKind,
    pub msg: String,
}

pub type SqlResult<T> = Result<T, SqlError>;

pub fn new_error(kind: ErrKind, msg: impl Into<String>) -> SqlError {
    SqlError { kind, msg: msg.into() }
}
