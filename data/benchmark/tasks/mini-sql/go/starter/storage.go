package main

type Row []Value

// Table holds the rows of one table in insertion order.
type Table struct {
	Schema *Schema
	Rows   []Row
}

// Database is the set of tables, kept in creation order.
type Database struct {
	tables []*Table
}

func newDatabase() *Database {
	return &Database{}
}

func (db *Database) Find(name string) *Table {
	for _, t := range db.tables {
		if t.Schema.Table == name {
			return t
		}
	}
	return nil
}

func (db *Database) Create(schema *Schema) error {
	if db.Find(schema.Table) != nil {
		return newError(ErrCatalog, "table \"%s\" already exists", schema.Table)
	}
	db.tables = append(db.tables, &Table{Schema: schema})
	return nil
}

func (t *Table) Append(row Row) {
	t.Rows = append(t.Rows, row)
}

// Retain keeps the rows whose flag is true and returns how many rows it removed.
func (t *Table) Retain(keep []bool) int {
	kept := t.Rows[:0]
	for i, row := range t.Rows {
		if keep[i] {
			kept = append(kept, row)
		}
	}
	removed := len(t.Rows) - len(kept)
	t.Rows = kept
	return removed
}

type ColType int

const (
	ColInt ColType = iota
	ColText
)

type Column struct {
	Name string
	Type ColType
}

// Schema describes one table.
type Schema struct {
	Table   string
	Columns []Column
}

func newSchema(table string, cols []Column) (*Schema, error) {
	for i, c := range cols {
		for _, d := range cols[:i] {
			if c.Name == d.Name {
				return nil, newError(ErrCatalog, "duplicate column \"%s\"", c.Name)
			}
		}
	}
	return &Schema{Table: table, Columns: cols}, nil
}

// FindColumn returns the position of a column, or -1 when the table has no such column.
func (s *Schema) FindColumn(name string) int {
	for i, c := range s.Columns {
		if c.Name == name {
			return i
		}
	}
	return -1
}

// acceptsValue reports whether v may be stored in a column of type t.
func acceptsValue(t ColType, v Value) bool {
	switch v.Kind {
	case ValNull:
		return true
	case ValInt:
		return t == ColInt
	}
	return t == ColText
}
