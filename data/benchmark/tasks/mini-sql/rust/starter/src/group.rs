use crate::ast::{AggFunc, Expr, NamedExpr};
use crate::errors::{new_error, ErrKind, SqlResult};
use crate::eval::eval_expr;
use crate::exec::{sort_keys_for, OrderKey};
use crate::sort::OutRow;
use crate::storage::{Row, Schema};
use crate::value::{compare_values, Value};
use std::cmp::Ordering;

/// One set of source rows that share the same GROUP BY key values.
struct Group {
    key: Vec<Value>,
    rows: Vec<Row>,
}

/// Verifies that a non-aggregate select expression only uses GROUP BY columns.
fn check_grouped(e: &Expr, group_by: &[Expr]) -> SqlResult<()> {
    if group_by.iter().any(|g| g == e) {
        return Ok(());
    }
    match e {
        Expr::Column(name) => {
            let msg = format!(
                "column \"{name}\" must appear in GROUP BY or be used in an aggregate"
            );
            Err(new_error(ErrKind::Runtime, msg))
        }
        Expr::Unary { operand, .. } | Expr::IsNull { operand, .. } => check_grouped(operand, group_by),
        Expr::Binary { left, right, .. } => {
            check_grouped(left, group_by)?;
            check_grouped(right, group_by)
        }
        Expr::Agg { .. } | Expr::Int(_) | Expr::Text(_) | Expr::Null => Ok(()),
    }
}

/// Partitions rows by the GROUP BY expressions in order of first appearance. Without
/// GROUP BY all rows form one group, even when there are none.
fn build_groups(schema: &Schema, group_by: &[Expr], rows: &[Row]) -> SqlResult<Vec<Group>> {
    if group_by.is_empty() {
        return Ok(vec![Group { key: Vec::new(), rows: rows.to_vec() }]);
    }
    let mut groups: Vec<Group> = Vec::new();
    for row in rows {
        let mut key = Vec::with_capacity(group_by.len());
        for e in group_by {
            key.push(eval_expr(e, Some(schema), row)?);
        }
        match groups.iter_mut().find(|g| g.key == key) {
            Some(g) => g.rows.push(row.clone()),
            None => groups.push(Group { key, rows: vec![row.clone()] }),
        }
    }
    Ok(groups)
}

pub fn project_groups(
    schema: &Schema,
    group_by: &[Expr],
    source: &[Row],
    items: &[NamedExpr],
    keys: &[OrderKey],
) -> SqlResult<Vec<OutRow>> {
    for it in items {
        check_grouped(&it.expr, group_by)?;
    }
    let groups = build_groups(schema, group_by, source)?;
    let mut out = Vec::new();
    for g in &groups {
        let mut vals = Vec::with_capacity(items.len());
        for it in items {
            vals.push(eval_in_group(&it.expr, schema, g)?);
        }
        let ks = sort_keys_for(keys, &vals, |e| {
            check_grouped(e, group_by)?;
            eval_in_group(e, schema, g)
        })?;
        out.push(OutRow { values: vals, keys: ks });
    }
    Ok(out)
}

/// Evaluates an aggregate over the group, or any other expression against the first row of
/// the group.
fn eval_in_group(e: &Expr, schema: &Schema, g: &Group) -> SqlResult<Value> {
    if let Expr::Agg { func, arg } = e {
        return compute_aggregate(*func, arg.as_deref(), schema, &g.rows);
    }
    match g.rows.first() {
        Some(row) => eval_expr(e, Some(schema), row),
        None => eval_expr(e, None, &[]),
    }
}

fn compute_aggregate(
    func: AggFunc,
    arg: Option<&Expr>,
    schema: &Schema,
    rows: &[Row],
) -> SqlResult<Value> {
    let Some(arg) = arg else {
        return Ok(Value::Int(i64::try_from(rows.len()).unwrap_or(i64::MAX)));
    };
    let mut acc = Value::Null;
    let mut count: i64 = 0;
    for row in rows {
        let v = eval_expr(arg, Some(schema), row)?;
        if v.is_null() {
            continue;
        }
        count += 1;
        acc = fold_aggregate(func, acc, v)?;
    }
    if func == AggFunc::Count {
        return Ok(Value::Int(count));
    }
    Ok(acc)
}

/// Combines the running value acc (NULL before the first input) with v.
fn fold_aggregate(func: AggFunc, acc: Value, v: Value) -> SqlResult<Value> {
    match func {
        AggFunc::Sum => match (&acc, &v) {
            (_, Value::Int(_)) if acc.is_null() => Ok(v),
            (Value::Int(a), Value::Int(b)) => Ok(Value::Int(a.wrapping_add(*b))),
            _ => Err(new_error(ErrKind::Type, "type mismatch")),
        },
        AggFunc::Min | AggFunc::Max => {
            if acc.is_null() {
                return Ok(v);
            }
            let c = compare_values(&v, &acc)?;
            let wanted = if func == AggFunc::Min { Ordering::Less } else { Ordering::Greater };
            Ok(if c == wanted { v } else { acc })
        }
        AggFunc::Count => Ok(acc),
    }
}

