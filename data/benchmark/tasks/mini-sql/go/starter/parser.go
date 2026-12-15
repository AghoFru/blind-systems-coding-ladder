package main

// Parser turns the tokens of one statement (without the trailing semicolon) into a Stmt.
type Parser struct {
	toks []Token
	pos  int
}

var reservedWords = map[string]bool{
	"select": true, "from": true, "where": true, "group": true, "by": true,
	"order": true, "limit": true, "offset": true, "asc": true, "desc": true,
	"insert": true, "into": true, "values": true, "update": true, "set": true,
	"delete": true, "create": true, "table": true, "and": true, "or": true,
	"not": true, "is": true, "null": true, "as": true,
}

var aggNames = map[string]AggFunc{
	"count": AggCount, "sum": AggSum, "min": AggMin, "max": AggMax,
}

func parseStatement(toks []Token) (*Stmt, error) {
	p := &Parser{toks: toks}
	var st *Stmt
	var err error
	switch {
	case p.acceptKeyword("create"):
		st, err = p.parseCreate()
	case p.acceptKeyword("insert"):
		st, err = p.parseInsert()
	case p.acceptKeyword("select"):
		st, err = p.parseSelect()
	case p.acceptKeyword("delete"):
		st, err = p.parseDelete()
	case p.acceptKeyword("update"):
		st, err = p.parseUpdate()
	default:
		return nil, p.syntaxError()
	}
	if err != nil {
		return nil, err
	}
	if p.pos < len(p.toks) {
		return nil, p.syntaxError()
	}
	return st, nil
}

func (p *Parser) syntaxError() error {
	if p.pos < len(p.toks) {
		return newError(ErrSyntax, "syntax error near '%s'", p.toks[p.pos].Text)
	}
	return newError(ErrSyntax, "syntax error at end of statement")
}

func (p *Parser) peekKeyword(kw string) bool {
	return p.pos < len(p.toks) && p.toks[p.pos].Kind == TokIdent && p.toks[p.pos].Text == kw
}

func (p *Parser) acceptKeyword(kw string) bool {
	if p.peekKeyword(kw) {
		p.pos++
		return true
	}
	return false
}

func (p *Parser) expectKeyword(kw string) error {
	if !p.acceptKeyword(kw) {
		return p.syntaxError()
	}
	return nil
}

func (p *Parser) peekSymbol(sym string) bool {
	return p.pos < len(p.toks) && p.toks[p.pos].Kind == TokSymbol && p.toks[p.pos].Text == sym
}

func (p *Parser) acceptSymbol(sym string) bool {
	if p.peekSymbol(sym) {
		p.pos++
		return true
	}
	return false
}

func (p *Parser) expectSymbol(sym string) error {
	if !p.acceptSymbol(sym) {
		return p.syntaxError()
	}
	return nil
}

func (p *Parser) expectIdent() (string, error) {
	if p.pos < len(p.toks) && p.toks[p.pos].Kind == TokIdent && !reservedWords[p.toks[p.pos].Text] {
		p.pos++
		return p.toks[p.pos-1].Text, nil
	}
	return "", p.syntaxError()
}

func (p *Parser) expectInt() (int64, error) {
	if p.pos < len(p.toks) && p.toks[p.pos].Kind == TokInt {
		p.pos++
		return p.toks[p.pos-1].Int, nil
	}
	return 0, p.syntaxError()
}

// parseCommaList calls item once, then again after every comma.
func (p *Parser) parseCommaList(item func() error) error {
	for {
		if err := item(); err != nil {
			return err
		}
		if !p.acceptSymbol(",") {
			return nil
		}
	}
}

// parseOptionalWhere parses WHERE <expr> when the keyword is present.
func (p *Parser) parseOptionalWhere() (*Expr, error) {
	if !p.acceptKeyword("where") {
		return nil, nil
	}
	return p.parseExpr()
}

func (p *Parser) parseCreate() (*Stmt, error) {
	st := &Stmt{Kind: StmtCreate}
	var err error
	if err = p.expectKeyword("table"); err != nil {
		return nil, err
	}
	if st.Table, err = p.expectIdent(); err != nil {
		return nil, err
	}
	if err = p.expectSymbol("("); err != nil {
		return nil, err
	}
	err = p.parseCommaList(func() error {
		name, err := p.expectIdent()
		if err != nil {
			return err
		}
		col := Column{Name: name}
		switch {
		case p.acceptKeyword("int"), p.acceptKeyword("integer"):
			col.Type = ColInt
		case p.acceptKeyword("text"):
			col.Type = ColText
		default:
			return p.syntaxError()
		}
		st.Columns = append(st.Columns, col)
		return nil
	})
	if err != nil {
		return nil, err
	}
	return st, p.expectSymbol(")")
}

func (p *Parser) parseInsert() (*Stmt, error) {
	st := &Stmt{Kind: StmtInsert}
	var err error
	if err = p.expectKeyword("into"); err != nil {
		return nil, err
	}
	if st.Table, err = p.expectIdent(); err != nil {
		return nil, err
	}
	if p.acceptSymbol("(") {
		err = p.parseCommaList(func() error {
			name, err := p.expectIdent()
			st.InsertCols = append(st.InsertCols, name)
			return err
		})
		if err == nil {
			err = p.expectSymbol(")")
		}
		if err != nil {
			return nil, err
		}
	}
	if err = p.expectKeyword("values"); err != nil {
		return nil, err
	}
	err = p.parseCommaList(func() error {
		var row []*Expr
		if err := p.expectSymbol("("); err != nil {
			return err
		}
		err := p.parseCommaList(func() error {
			e, err := p.parseExpr()
			row = append(row, e)
			return err
		})
		st.Rows = append(st.Rows, row)
		if err != nil {
			return err
		}
		return p.expectSymbol(")")
	})
	return st, err
}

func (p *Parser) parseSelect() (*Stmt, error) {
	st := &Stmt{Kind: StmtSelect, Limit: -1}
	err := p.parseCommaList(func() error {
		item := SelectItem{Star: p.acceptSymbol("*")}
		if item.Star {
			st.Items = append(st.Items, item)
			return nil
		}
		var err error
		if item.Expr, err = p.parseExpr(); err != nil {
			return err
		}
		if p.acceptKeyword("as") {
			item.Alias, err = p.expectIdent()
		}
		st.Items = append(st.Items, item)
		return err
	})
	if err == nil {
		err = p.expectKeyword("from")
	}
	if err == nil {
		st.Table, err = p.expectIdent()
	}
	if err == nil {
		st.Where, err = p.parseOptionalWhere()
	}
	if err == nil && p.acceptKeyword("group") {
		err = p.expectKeyword("by")
		if err == nil {
			err = p.parseCommaList(func() error {
				e, err := p.parseExpr()
				st.GroupBy = append(st.GroupBy, e)
				return err
			})
		}
	}
	if err == nil && p.acceptKeyword("order") {
		err = p.expectKeyword("by")
		if err == nil {
			st.OrderBy, err = p.parseOrderList()
		}
	}
	if err == nil && p.acceptKeyword("limit") {
		st.Limit, err = p.expectInt()
		if err == nil && p.acceptKeyword("offset") {
			st.Offset, err = p.expectInt()
		}
	}
	return st, err
}

func (p *Parser) parseOrderList() ([]OrderItem, error) {
	var list []OrderItem
	desc := false
	err := p.parseCommaList(func() error {
		e, err := p.parseExpr()
		if p.acceptKeyword("desc") {
			desc = true
		} else if p.acceptKeyword("asc") {
			desc = false
		}
		list = append(list, OrderItem{Expr: e, Desc: desc})
		return err
	})
	return list, err
}

func (p *Parser) parseDelete() (*Stmt, error) {
	st := &Stmt{Kind: StmtDelete}
	var err error
	if err = p.expectKeyword("from"); err != nil {
		return nil, err
	}
	if st.Table, err = p.expectIdent(); err != nil {
		return nil, err
	}
	st.Where, err = p.parseOptionalWhere()
	return st, err
}

func (p *Parser) parseUpdate() (*Stmt, error) {
	st := &Stmt{Kind: StmtUpdate}
	var err error
	if st.Table, err = p.expectIdent(); err != nil {
		return nil, err
	}
	if err = p.expectKeyword("set"); err != nil {
		return nil, err
	}
	err = p.parseCommaList(func() error {
		name, err := p.expectIdent()
		if err == nil {
			err = p.expectSymbol("=")
		}
		if err != nil {
			return err
		}
		val, err := p.parseExpr()
		st.Sets = append(st.Sets, Assignment{Column: name, Value: val})
		return err
	})
	if err == nil {
		st.Where, err = p.parseOptionalWhere()
	}
	return st, err
}

type opSpec struct {
	text string
	op   Op
	word bool
}

// Binary operator levels from the loosest to the tightest binding. Level notLevel holds the
// prefix NOT and level cmpLevel also takes IS [NOT] NULL.
const (
	notLevel = 2
	cmpLevel = 3
)

var binaryLevels = [][]opSpec{
	{{"or", OpOr, true}},
	{{"and", OpAnd, true}},
	{},
	{{"=", OpEq, false}, {"<>", OpNe, false}, {"<=", OpLe, false}, {">=", OpGe, false},
		{"<", OpLt, false}, {">", OpGt, false}},
	{{"+", OpAdd, false}, {"-", OpSub, false}},
	{{"*", OpMul, false}, {"/", OpDiv, false}, {"%", OpMod, false}},
}

func (p *Parser) parseExpr() (*Expr, error) {
	return p.parseLevel(0)
}

func (p *Parser) matchOp(specs []opSpec) *opSpec {
	for i := range specs {
		if (specs[i].word && p.acceptKeyword(specs[i].text)) ||
			(!specs[i].word && p.acceptSymbol(specs[i].text)) {
			return &specs[i]
		}
	}
	return nil
}

func (p *Parser) parseLevel(level int) (*Expr, error) {
	if level == len(binaryLevels) {
		return p.parseUnary()
	}
	if level == notLevel && p.acceptKeyword("not") {
		operand, err := p.parseLevel(level)
		return &Expr{Kind: ExprUnary, Op: OpNot, Left: operand}, err
	}
	left, err := p.parseLevel(level + 1)
	for err == nil {
		spec := p.matchOp(binaryLevels[level])
		if spec == nil {
			break
		}
		var right *Expr
		if right, err = p.parseLevel(level + 1); err == nil {
			left = &Expr{Kind: ExprBinary, Op: spec.op, Left: left, Right: right}
		}
		if level == cmpLevel {
			return left, err
		}
	}
	if err == nil && level == cmpLevel && p.acceptKeyword("is") {
		negated := p.acceptKeyword("not")
		err = p.expectKeyword("null")
		left = &Expr{Kind: ExprIsNull, Left: left, Negated: negated}
	}
	return left, err
}

func (p *Parser) parseUnary() (*Expr, error) {
	if p.acceptSymbol("-") {
		operand, err := p.parseUnary()
		return &Expr{Kind: ExprUnary, Op: OpNeg, Left: operand}, err
	}
	return p.parsePrimary()
}

func (p *Parser) parsePrimary() (*Expr, error) {
	if p.pos >= len(p.toks) {
		return nil, p.syntaxError()
	}
	tok := p.toks[p.pos]
	switch {
	case tok.Kind == TokInt:
		p.pos++
		return &Expr{Kind: ExprInt, Int: tok.Int}, nil
	case tok.Kind == TokString:
		p.pos++
		return &Expr{Kind: ExprText, Text: tok.Text}, nil
	case p.acceptKeyword("null"):
		return &Expr{Kind: ExprNull}, nil
	case p.acceptSymbol("("):
		e, err := p.parseExpr()
		if err == nil {
			err = p.expectSymbol(")")
		}
		return e, err
	case tok.Kind == TokIdent:
		return p.parseNameOrCall()
	}
	return nil, p.syntaxError()
}

// parseNameOrCall parses a column reference or an aggregate call.
func (p *Parser) parseNameOrCall() (*Expr, error) {
	name, err := p.expectIdent()
	if err != nil {
		return nil, err
	}
	if !p.acceptSymbol("(") {
		return &Expr{Kind: ExprColumn, Text: name}, nil
	}
	fn, ok := aggNames[name]
	if !ok {
		return nil, newError(ErrSyntax, "unknown function \"%s\"", name)
	}
	e := &Expr{Kind: ExprAgg, Agg: fn}
	if p.acceptSymbol("*") {
		if fn != AggCount {
			return nil, p.syntaxError()
		}
		e.Star = true
	} else if e.Left, err = p.parseExpr(); err != nil {
		return nil, err
	}
	return e, p.expectSymbol(")")
}
