use crate::ast::{BinOp, Expr, UnaryOp};
use crate::errors::{new_error, ErrKind, SqlResult};
use crate::storage::Schema;
use crate::value::{bool_value, compare_values, truth_of, Value};
use std::cmp::Ordering;

fn type_mismatch() -> crate::errors::SqlError {
    new_error(ErrKind::Type, "type mismatch")
}

/// Evaluates e against one row of schema. A None schema means a constant context in which
/// column references are errors. Aggregates are handled by the executor, not here.
pub fn eval_expr(e: &Expr, schema: Option<&Schema>, row: &[Value]) -> SqlResult<Value> {
    match e {
        Expr::Int(n) => Ok(Value::Int(*n)),
        Expr::Text(s) => Ok(Value::Text(s.clone())),
        Expr::Null => Ok(Value::Null),
        Expr::Column(name) => {
            let found = schema.and_then(|s| s.find_column(name)).and_then(|i| row.get(i));
            match found {
                Some(v) => Ok(v.clone()),
                None => Err(new_error(ErrKind::Catalog, format!("no such column \"{name}\""))),
            }
        }
        Expr::Unary { op, operand } => eval_unary(*op, operand, schema, row),
        Expr::Binary { op, left, right } => eval_binary(*op, left, right, schema, row),
        Expr::IsNull { operand, negated } => {
            let v = eval_expr(operand, schema, row)?;
            Ok(bool_value(v.is_null() != *negated))
        }
        Expr::Agg { .. } => Err(new_error(ErrKind::Runtime, "aggregate not allowed here")),
    }
}

fn eval_unary(op: UnaryOp, operand: &Expr, schema: Option<&Schema>, row: &[Value]) -> SqlResult<Value> {
    let v = eval_expr(operand, schema, row)?;
    if v.is_null() {
        return Ok(v);
    }
    if op == UnaryOp::Not {
        let truth = truth_of(&v)? == Some(true);
        return Ok(bool_value(!truth));
    }
    match v {
        Value::Int(n) => Ok(Value::Int(n.wrapping_neg())),
        _ => Err(type_mismatch()),
    }
}

fn eval_binary(
    op: BinOp,
    left: &Expr,
    right: &Expr,
    schema: Option<&Schema>,
    row: &[Value],
) -> SqlResult<Value> {
    let l = eval_expr(left, schema, row)?;
    let r = eval_expr(right, schema, row)?;
    match op {
        BinOp::And | BinOp::Or => eval_logic(op, &l, &r),
        BinOp::Eq | BinOp::Ne | BinOp::Lt | BinOp::Le | BinOp::Gt | BinOp::Ge => {
            eval_comparison(op, &l, &r)
        }
        _ => eval_arithmetic(op, &l, &r),
    }
}

/// Implements AND and OR with three-valued logic. Both operands are evaluated.
fn eval_logic(op: BinOp, l: &Value, r: &Value) -> SqlResult<Value> {
    let lt = truth_of(l)?;
    let rt = truth_of(r)?;
    let (decisive, other) = if op == BinOp::And { (false, true) } else { (true, false) };
    if lt == Some(decisive) || rt == Some(decisive) {
        return Ok(bool_value(decisive));
    }
    if lt.is_none() || rt.is_none() {
        return Ok(Value::Null);
    }
    Ok(bool_value(other))
}

fn eval_comparison(op: BinOp, l: &Value, r: &Value) -> SqlResult<Value> {
    if l.is_null() || r.is_null() {
        return Ok(Value::Null);
    }
    let c = compare_values(l, r)?;
    let ok = match op {
        BinOp::Eq => c == Ordering::Equal,
        BinOp::Ne => c != Ordering::Equal,
        BinOp::Lt => c == Ordering::Less,
        BinOp::Le => c != Ordering::Greater,
        BinOp::Gt => c == Ordering::Greater,
        _ => c != Ordering::Less,
    };
    Ok(bool_value(ok))
}

/// Works on integers only. Results wrap around on overflow.
fn eval_arithmetic(op: BinOp, l: &Value, r: &Value) -> SqlResult<Value> {
    if l.is_null() || r.is_null() {
        return Ok(Value::Null);
    }
    let (Value::Int(a), Value::Int(b)) = (l, r) else {
        return Err(type_mismatch());
    };
    let (a, b) = (*a, *b);
    let n = match op {
        BinOp::Add => a.wrapping_add(b),
        BinOp::Sub => a.wrapping_sub(b),
        BinOp::Mul => a.wrapping_mul(b),
        _ if b == 0 => return Err(new_error(ErrKind::Runtime, "division by zero")),
        // Dividing by -1 would overflow for the smallest integer, so it is special-cased.
        BinOp::Div if b == -1 => a.wrapping_neg(),
        _ if b == -1 => 0,
        BinOp::Div => a / b,
        _ => a % b,
    };
    Ok(Value::Int(n))
}
