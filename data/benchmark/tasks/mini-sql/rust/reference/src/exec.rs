use crate::ast::{contains_aggregate, AggFunc, Expr, NamedExpr, OrderItem, SelectItem};
use crate::ast::{SelectStmt, Stmt};
use crate::errors::{new_error, ErrKind, SqlResult};
use crate::eval::eval_expr;
use crate::group::project_groups;
use crate::sort::{sort_rows, OutRow};
use crate::storage::{accepts_value, new_schema, Column, Database, Row, Schema, Table};
use crate::value::{truth_of, Value};

/// What executing one statement produces. Statements that do not return rows give a message.
pub enum ExecResult {
    Message(String),
    Query { columns: Vec<String>, rows: Vec<Row> },
}

pub fn execute(db: &mut Database, st: &Stmt) -> SqlResult<ExecResult> {
    match st {
        Stmt::Create { table, columns } => {
            let schema = new_schema(table, columns)?;
            db.create(schema)?;
            Ok(ExecResult::Message("OK".to_string()))
        }
        Stmt::Insert { table, columns, rows } => exec_insert(db, table, columns, rows),
        Stmt::Select(sel) => exec_select(db, sel),
        Stmt::Delete { table, where_clause } => exec_delete(db, table, where_clause.as_ref()),
        Stmt::Update { table, sets, where_clause } => {
            let pairs: Vec<(&str, &Expr)> =
                sets.iter().map(|s| (s.column.as_str(), &s.value)).collect();
            exec_update(db, table, &pairs, where_clause.as_ref())
        }
    }
}

fn lookup_table<'a>(db: &'a mut Database, name: &str) -> SqlResult<&'a mut Table> {
    db.find(name)
        .ok_or_else(|| new_error(ErrKind::Catalog, format!("no such table \"{name}\"")))
}

fn no_such_column(name: &str) -> crate::errors::SqlError {
    new_error(ErrKind::Catalog, format!("no such column \"{name}\""))
}

/// Verifies that v fits column col of the schema.
fn check_storable(col: &Column, v: &Value) -> SqlResult<()> {
    if accepts_value(col.ty, v) {
        return Ok(());
    }
    let msg = format!("type mismatch for column \"{}\"", col.name);
    Err(new_error(ErrKind::Type, msg))
}

fn exec_insert(
    db: &mut Database,
    table: &str,
    names: &[String],
    exprs_rows: &[Vec<Expr>],
) -> SqlResult<ExecResult> {
    let t = lookup_table(db, table)?;
    let schema = &t.schema;
    let mut targets: Vec<usize> = Vec::new();
    if names.is_empty() {
        targets.extend(0..schema.columns.len());
    }
    for name in names {
        targets.push(schema.find_column(name).ok_or_else(|| no_such_column(name))?);
    }
    let mut built: Vec<Row> = Vec::new();
    for exprs in exprs_rows {
        if exprs.len() != targets.len() {
            let msg = format!("expected {} values but got {}", targets.len(), exprs.len());
            return Err(new_error(ErrKind::Syntax, msg));
        }
        let mut row = vec![Value::Null; schema.columns.len()];
        for (e, &target) in exprs.iter().zip(&targets) {
            let v = eval_expr(e, None, &[])?;
            check_storable(&schema.columns[target], &v)?;
            row[target] = v;
        }
        built.push(row);
    }
    let count = built.len();
    t.rows.extend(built);
    Ok(ExecResult::Message(format!("INSERT {count}")))
}

/// Reports whether a row passes the WHERE clause. A missing clause matches all rows.
fn matches(where_clause: Option<&Expr>, schema: &Schema, row: &[Value]) -> SqlResult<bool> {
    let Some(w) = where_clause else {
        return Ok(true);
    };
    let v = eval_expr(w, Some(schema), row)?;
    Ok(truth_of(&v)? == Some(true))
}

fn exec_delete(db: &mut Database, table: &str, where_clause: Option<&Expr>) -> SqlResult<ExecResult> {
    let t = lookup_table(db, table)?;
    let mut keep = Vec::with_capacity(t.rows.len());
    for row in &t.rows {
        keep.push(!matches(where_clause, &t.schema, row)?);
    }
    Ok(ExecResult::Message(format!("DELETE {}", t.retain(&keep))))
}

fn exec_update(
    db: &mut Database,
    table: &str,
    sets: &[(&str, &Expr)],
    where_clause: Option<&Expr>,
) -> SqlResult<ExecResult> {
    let t = lookup_table(db, table)?;
    let mut idx = Vec::with_capacity(sets.len());
    for (column, _) in sets {
        idx.push(t.schema.find_column(column).ok_or_else(|| no_such_column(column))?);
    }
    // Compute every new row first so a failing row leaves the table untouched.
    let mut updated: Vec<(usize, Row)> = Vec::new();
    for (i, row) in t.rows.iter().enumerate() {
        if !matches(where_clause, &t.schema, row)? {
            continue;
        }
        let mut next = row.clone();
        for ((_, value), &col) in sets.iter().zip(&idx) {
            let v = eval_expr(value, Some(&t.schema), row)?;
            check_storable(&t.schema.columns[col], &v)?;
            next[col] = v;
        }
        updated.push((i, next));
    }
    let count = updated.len();
    for (i, row) in updated {
        t.rows[i] = row;
    }
    Ok(ExecResult::Message(format!("UPDATE {count}")))
}

/// Replaces * with one column reference per table column.
fn expand_items(schema: &Schema, items: &[SelectItem]) -> Vec<NamedExpr> {
    let mut out = Vec::new();
    for it in items {
        match it {
            SelectItem::Expr(named) => out.push(named.clone()),
            SelectItem::Star => {
                for c in &schema.columns {
                    out.push(NamedExpr { expr: Expr::Column(c.name.clone()), alias: None });
                }
            }
        }
    }
    out
}

/// The header shown for a select item.
fn output_name(it: &NamedExpr) -> String {
    if let Some(alias) = &it.alias {
        return alias.clone();
    }
    match &it.expr {
        Expr::Column(name) => name.clone(),
        Expr::Agg { func, arg } => {
            let f = match func {
                AggFunc::Count => "count",
                AggFunc::Sum => "sum",
                AggFunc::Min => "min",
                AggFunc::Max => "max",
            };
            match arg.as_deref() {
                None => format!("{f}(*)"),
                Some(Expr::Column(name)) => format!("{f}({name})"),
                Some(_) => format!("{f}(expr)"),
            }
        }
        _ => "?column?".to_string(),
    }
}

fn exec_select(db: &mut Database, sel: &SelectStmt) -> SqlResult<ExecResult> {
    let t = lookup_table(db, &sel.table)?;
    let mut source: Vec<Row> = Vec::new();
    for row in &t.rows {
        if matches(sel.where_clause.as_ref(), &t.schema, row)? {
            source.push(row.clone());
        }
    }
    let items = expand_items(&t.schema, &sel.items);
    let names: Vec<String> = items.iter().map(output_name).collect();
    let grouped = !sel.group_by.is_empty() || items.iter().any(|it| contains_aggregate(&it.expr));
    let keys = resolve_order_keys(&sel.order_by, &items, &names);
    let mut out = if grouped {
        project_groups(&t.schema, &sel.group_by, &source, &items, &keys)?
    } else {
        project_rows(&t.schema, &source, &items, &keys)?
    };
    sort_rows(&mut out, &sel.order_by);
    let rows = apply_window(out, sel.limit, sel.offset).into_iter().map(|r| r.values).collect();
    Ok(ExecResult::Query { columns: names, rows })
}

/// Says where the sort value of one ORDER BY item comes from: an output column when `out`
/// is set, otherwise the expression evaluated against the source row.
pub struct OrderKey<'a> {
    out: Option<usize>,
    expr: &'a Expr,
}

fn resolve_order_keys<'a>(
    order: &'a [OrderItem],
    items: &[NamedExpr],
    names: &[String],
) -> Vec<OrderKey<'a>> {
    let mut keys = Vec::with_capacity(order.len());
    for o in order {
        let mut out = None;
        if let Expr::Column(name) = &o.expr {
            out = names.iter().position(|n| n == name);
        }
        if out.is_none() {
            out = items.iter().position(|it| it.expr == o.expr);
        }
        keys.push(OrderKey { out, expr: &o.expr });
    }
    keys
}

fn project_rows(
    schema: &Schema,
    source: &[Row],
    items: &[NamedExpr],
    keys: &[OrderKey],
) -> SqlResult<Vec<OutRow>> {
    let mut out = Vec::new();
    for row in source {
        let mut vals = Vec::with_capacity(items.len());
        for it in items {
            vals.push(eval_expr(&it.expr, Some(schema), row)?);
        }
        let ks = sort_keys_for(keys, &vals, |e| eval_expr(e, Some(schema), row))?;
        out.push(OutRow { values: vals, keys: ks });
    }
    Ok(out)
}

pub fn sort_keys_for(
    keys: &[OrderKey],
    vals: &[Value],
    mut eval: impl FnMut(&Expr) -> SqlResult<Value>,
) -> SqlResult<Vec<Value>> {
    let mut ks = Vec::with_capacity(keys.len());
    for k in keys {
        match k.out.and_then(|i| vals.get(i)) {
            Some(v) => ks.push(v.clone()),
            None => ks.push(eval(k.expr)?),
        }
    }
    Ok(ks)
}

fn apply_window(rows: Vec<OutRow>, limit: Option<i64>, offset: i64) -> Vec<OutRow> {
    let skip = usize::try_from(offset).unwrap_or(usize::MAX);
    let mut rows: Vec<OutRow> = rows.into_iter().skip(skip).collect();
    if let Some(l) = limit {
        rows.truncate(usize::try_from(l).unwrap_or(usize::MAX));
    }
    rows
}
