package main

type ExprKind int

const (
	ExprInt ExprKind = iota
	ExprText
	ExprNull
	ExprColumn
	ExprUnary
	ExprBinary
	ExprIsNull
	ExprAgg
)

type Op int

const (
	OpAdd Op = iota
	OpSub
	OpMul
	OpDiv
	OpMod
	OpEq
	OpNe
	OpLt
	OpLe
	OpGt
	OpGe
	OpAnd
	OpOr
	OpNot
	OpNeg
)

type AggFunc int

const (
	AggCount AggFunc = iota
	AggSum
	AggMin
	AggMax
)

// Expr is a tagged expression node. Which fields are used depends on Kind.
type Expr struct {
	Kind    ExprKind
	Int     int64
	Text    string // text literal or column name
	Op      Op
	Agg     AggFunc
	Left    *Expr // operand of unary operators, IS NULL and aggregates
	Right   *Expr
	Negated bool // IS NOT NULL
	Star    bool // COUNT(*)
}

type StmtKind int

const (
	StmtCreate StmtKind = iota
	StmtInsert
	StmtSelect
	StmtDelete
	StmtUpdate
)

type SelectItem struct {
	Expr  *Expr
	Star  bool
	Alias string
}

type OrderItem struct {
	Expr *Expr
	Desc bool
}

type Assignment struct {
	Column string
	Value  *Expr
}

// Stmt is a parsed statement. Limit is -1 when absent.
type Stmt struct {
	Kind       StmtKind
	Table      string
	Columns    []Column
	InsertCols []string
	Rows       [][]*Expr
	Items      []SelectItem
	Where      *Expr
	GroupBy    []*Expr
	OrderBy    []OrderItem
	Limit      int64
	Offset     int64
	Sets       []Assignment
}

// exprEqual compares two expression trees structurally.
func exprEqual(a, b *Expr) bool {
	if a == nil || b == nil {
		return a == b
	}
	if a.Kind != b.Kind || a.Int != b.Int || a.Text != b.Text || a.Op != b.Op ||
		a.Agg != b.Agg || a.Negated != b.Negated || a.Star != b.Star {
		return false
	}
	return exprEqual(a.Left, b.Left) && exprEqual(a.Right, b.Right)
}

// containsAggregate reports whether any node of the tree is an aggregate call.
func containsAggregate(e *Expr) bool {
	if e == nil {
		return false
	}
	if e.Kind == ExprAgg {
		return true
	}
	return containsAggregate(e.Left) || containsAggregate(e.Right)
}
