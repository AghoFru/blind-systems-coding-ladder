use crate::errors::{new_error, ErrKind, SqlResult};
use std::cmp::Ordering;
use std::fmt;

/// A SQL scalar. Booleans are represented as the integers 1 and 0, and an unknown truth
/// value is NULL.
#[derive(Debug, Clone, PartialEq)]
pub enum Value {
    Null,
    Int(i64),
    Text(String),
}

impl Value {
    pub fn is_null(&self) -> bool {
        matches!(self, Value::Null)
    }

    fn rank(&self) -> u8 {
        match self {
            Value::Null => 0,
            Value::Int(_) => 1,
            Value::Text(_) => 2,
        }
    }
}

/// Renders a value the way result sets print it.
impl fmt::Display for Value {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Value::Int(n) => write!(f, "{n}"),
            Value::Text(s) => f.write_str(s),
            Value::Null => f.write_str("NULL"),
        }
    }
}

pub fn bool_value(b: bool) -> Value {
    Value::Int(i64::from(b))
}

/// Compares two non-NULL values of the same kind.
pub fn compare_values(a: &Value, b: &Value) -> SqlResult<Ordering> {
    match (a, b) {
        (Value::Int(x), Value::Int(y)) => Ok(x.cmp(y)),
        (Value::Text(x), Value::Text(y)) => Ok(x.cmp(y)),
        (Value::Null, Value::Null) => Ok(Ordering::Equal),
        _ => Err(new_error(ErrKind::Type, "type mismatch")),
    }
}

/// The total order used for sorting: NULL is smaller than every other value, and two NULLs
/// are equal.
pub fn compare_nulls_first(a: &Value, b: &Value) -> Ordering {
    match (a, b) {
        (Value::Null, Value::Null) => Ordering::Equal,
        (Value::Null, _) => Ordering::Less,
        (_, Value::Null) => Ordering::Greater,
        _ => compare_values(a, b).unwrap_or_else(|_| {
            // Mixed kinds never share a sort key position, but keep the order total.
            if a.rank() < b.rank() {
                Ordering::Less
            } else {
                Ordering::Greater
            }
        }),
    }
}

/// Converts a value to a three-valued truth: None means unknown (NULL).
pub fn truth_of(v: &Value) -> SqlResult<Option<bool>> {
    match v {
        Value::Null => Ok(None),
        Value::Int(n) => Ok(Some(*n != 0)),
        Value::Text(_) => Err(new_error(ErrKind::Type, "type mismatch")),
    }
}
