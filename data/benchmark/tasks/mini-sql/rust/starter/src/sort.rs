use crate::ast::OrderItem;
use crate::storage::Row;
use crate::value::{compare_nulls_first, Value};
use std::cmp::Ordering;

/// One result row together with the values it is ordered by.
pub struct OutRow {
    pub values: Row,
    pub keys: Vec<Value>,
}

/// Orders two key lists according to the ORDER BY items. NULL sorts before every other
/// value in ascending order.
fn compare_keys(a: &[Value], b: &[Value], order: &[OrderItem]) -> Ordering {
    for ((x, y), item) in a.iter().zip(b).zip(order) {
        let mut c = compare_nulls_first(x, y);
        if item.desc && !x.is_null() && !y.is_null() {
            c = c.reverse();
        }
        if c != Ordering::Equal {
            return c;
        }
    }
    Ordering::Equal
}

/// Orders rows by their keys. The sort is stable so equal rows keep scan order.
pub fn sort_rows(rows: &mut [OutRow], order: &[OrderItem]) {
    if order.is_empty() {
        return;
    }
    rows.sort_by(|a, b| compare_keys(&a.keys, &b.keys, order));
}
