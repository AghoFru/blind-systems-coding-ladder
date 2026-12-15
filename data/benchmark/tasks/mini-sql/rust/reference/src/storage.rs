use crate::errors::{new_error, ErrKind, SqlResult};
use crate::value::Value;

pub type Row = Vec<Value>;

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum ColType {
    Int,
    Text,
}

#[derive(Debug, Clone)]
pub struct Column {
    pub name: String,
    pub ty: ColType,
}

/// Describes one table.
#[derive(Debug, Clone)]
pub struct Schema {
    pub table: String,
    pub columns: Vec<Column>,
}

pub fn new_schema(table: &str, cols: &[Column]) -> SqlResult<Schema> {
    for (i, c) in cols.iter().enumerate() {
        if cols[..i].iter().any(|d| d.name == c.name) {
            let msg = format!("duplicate column \"{}\"", c.name);
            return Err(new_error(ErrKind::Catalog, msg));
        }
    }
    Ok(Schema { table: table.to_string(), columns: cols.to_vec() })
}

impl Schema {
    /// Returns the position of a column, or None when the table has no such column.
    pub fn find_column(&self, name: &str) -> Option<usize> {
        self.columns.iter().position(|c| c.name == name)
    }
}

/// Reports whether v may be stored in a column of type t.
pub fn accepts_value(t: ColType, v: &Value) -> bool {
    match v {
        Value::Null => true,
        Value::Int(_) => t == ColType::Int,
        Value::Text(_) => t == ColType::Text,
    }
}

/// Holds the rows of one table in insertion order.
pub struct Table {
    pub schema: Schema,
    pub rows: Vec<Row>,
}

impl Table {
    /// Keeps the rows whose flag is true and returns how many rows it removed.
    pub fn retain(&mut self, keep: &[bool]) -> usize {
        let before = self.rows.len();
        let mut flags = keep.iter();
        self.rows.retain(|_| flags.next().copied().unwrap_or(true));
        before - self.rows.len()
    }
}

/// The set of tables, kept in creation order.
pub struct Database {
    tables: Vec<Table>,
}

impl Database {
    pub fn new() -> Database {
        Database { tables: Vec::new() }
    }

    pub fn find(&mut self, name: &str) -> Option<&mut Table> {
        self.tables.iter_mut().find(|t| t.schema.table == name)
    }

    pub fn create(&mut self, schema: Schema) -> SqlResult<()> {
        if self.find(&schema.table).is_some() {
            let msg = format!("table \"{}\" already exists", schema.table);
            return Err(new_error(ErrKind::Catalog, msg));
        }
        self.tables.push(Table { schema, rows: Vec::new() });
        Ok(())
    }
}
