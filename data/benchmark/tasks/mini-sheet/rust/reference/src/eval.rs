use std::cmp::Ordering;

use crate::parser::{AggFn, Arg, BinOp, CmpOp, Expr};
use crate::store::{rows, Cell, Content, Sheet, CELL_COUNT};

#[derive(Clone, Copy)]
enum ErrKind {
    Div0,
    Ref,
    Cycle,
    Value,
    Ovf,
}

impl ErrKind {
    fn name(self) -> &'static [u8] {
        match self {
            ErrKind::Div0 => b"#DIV/0!",
            ErrKind::Ref => b"#REF!",
            ErrKind::Cycle => b"#CYCLE!",
            ErrKind::Value => b"#VALUE!",
            ErrKind::Ovf => b"#OVF!",
        }
    }
}

#[derive(Clone)]
enum Value {
    Int(i64),
    Text(Vec<u8>),
    Err(ErrKind),
}

/// Evaluation state for one version of the sheet. Drop it after every change.
pub struct Evaluator {
    cyclic: Vec<bool>,
    memo: Vec<Option<Value>>,
}

impl Evaluator {
    pub fn new(sheet: &Sheet) -> Evaluator {
        Evaluator {
            cyclic: cyclic_cells(sheet),
            memo: vec![None; CELL_COUNT],
        }
    }

    pub fn display(&mut self, sheet: &Sheet, cell: Cell) -> Vec<u8> {
        if sheet.get(cell.index()).is_none() {
            return Vec::new();
        }
        match self.ensure(sheet, cell) {
            Value::Int(n) => n.to_string().into_bytes(),
            Value::Text(t) => t.clone(),
            Value::Err(e) => e.name().to_vec(),
        }
    }

    /// Memoized value of a cell. An empty cell counts as the integer 0.
    fn ensure(&mut self, sheet: &Sheet, cell: Cell) -> &Value {
        let i = cell.index();
        if self.memo[i].is_none() {
            let value = match sheet.get(i) {
                None => Value::Int(0),
                Some(Content::Int(n)) => Value::Int(*n),
                Some(Content::Text(t)) => Value::Text(t.clone()),
                Some(Content::Formula(_)) if self.cyclic[i] => Value::Err(ErrKind::Cycle),
                Some(Content::Formula(e)) => self.eval(sheet, e),
            };
            self.memo[i] = Some(value);
        }
        self.memo[i].as_ref().unwrap_or(&Value::Int(0))
    }

    fn eval(&mut self, sheet: &Sheet, expr: &Expr) -> Value {
        match expr {
            Expr::Num(n) => Value::Int(*n),
            Expr::Ref(None) => Value::Err(ErrKind::Ref),
            Expr::Ref(Some(cell)) => self.ensure(sheet, *cell).clone(),
            Expr::Neg(inner) => match self.eval(sheet, inner) {
                Value::Int(n) => n.checked_neg().map_or(Value::Err(ErrKind::Ovf), Value::Int),
                Value::Text(_) => Value::Err(ErrKind::Value),
                err => err,
            },
            Expr::Bin(op, a, b) => {
                let left = self.eval(sheet, a);
                let right = self.eval(sheet, b);
                binary(*op, left, right)
            }
            Expr::Cmp(op, a, b) => {
                let left = self.eval(sheet, a);
                let right = self.eval(sheet, b);
                compare(*op, left, right)
            }
            Expr::If(c, then, other) => match self.eval(sheet, c) {
                Value::Int(0) => self.eval(sheet, other),
                Value::Int(_) => self.eval(sheet, then),
                Value::Text(_) => Value::Err(ErrKind::Value),
                err => err,
            },
            Expr::Agg(func, args) => self.aggregate(sheet, *func, args),
        }
    }

    fn aggregate(&mut self, sheet: &Sheet, func: AggFn, args: &[Arg]) -> Value {
        let mut acc = Accumulator::new(func);
        for arg in args {
            if acc.decided() {
                break;
            }
            match arg {
                Arg::Range(None) => acc.feed(&Value::Err(ErrKind::Ref)),
                Arg::Range(Some((a, b))) => {
                    for cell in rows(*a, *b).flatten() {
                        if sheet.get(cell.index()).is_none() {
                            continue;
                        }
                        acc.feed(self.ensure(sheet, cell));
                    }
                }
                Arg::Expr(e) => {
                    let v = self.eval(sheet, e);
                    acc.feed(&v);
                }
            }
        }
        acc.finish()
    }
}

fn binary(op: BinOp, left: Value, right: Value) -> Value {
    let (a, b) = match (left, right) {
        (Value::Err(e), _) | (_, Value::Err(e)) => return Value::Err(e),
        (Value::Int(a), Value::Int(b)) => (a, b),
        _ => return Value::Err(ErrKind::Value),
    };
    let result = match op {
        BinOp::Add => a.checked_add(b),
        BinOp::Sub => a.checked_sub(b),
        BinOp::Mul => a.checked_mul(b),
        BinOp::Div if b == 0 => return Value::Err(ErrKind::Div0),
        BinOp::Div => a.checked_div(b),
    };
    result.map_or(Value::Err(ErrKind::Ovf), Value::Int)
}

fn compare(op: CmpOp, left: Value, right: Value) -> Value {
    let order = match (left, right) {
        (Value::Err(e), _) | (_, Value::Err(e)) => return Value::Err(e),
        (Value::Int(a), Value::Int(b)) => a.cmp(&b),
        // Vec<u8> orders bytewise as unsigned bytes with a prefix being smaller.
        (Value::Text(a), Value::Text(b)) => a.cmp(&b),
        _ => return Value::Err(ErrKind::Value),
    };
    let truth = match op {
        CmpOp::Eq => order == Ordering::Equal,
        CmpOp::Ne => order != Ordering::Equal,
        CmpOp::Lt => order == Ordering::Less,
        CmpOp::Le => order != Ordering::Greater,
        CmpOp::Gt => order == Ordering::Greater,
        CmpOp::Ge => order != Ordering::Less,
    };
    Value::Int(i64::from(truth))
}

/// Folds items left to right. The first error or text item decides the result.
struct Accumulator {
    func: AggFn,
    count: i64,
    acc: Option<i64>,
    decision: Option<ErrKind>,
}

impl Accumulator {
    fn new(func: AggFn) -> Accumulator {
        Accumulator {
            func,
            count: 0,
            acc: None,
            decision: None,
        }
    }

    fn decided(&self) -> bool {
        self.decision.is_some()
    }

    fn feed(&mut self, item: &Value) {
        match item {
            Value::Err(e) => self.decision = self.decision.or(Some(*e)),
            Value::Text(_) if !matches!(self.func, AggFn::Count) => {
                self.decision = self.decision.or(Some(ErrKind::Value));
            }
            Value::Text(_) => {}
            Value::Int(n) => {
                self.count += 1;
                self.acc = match (self.func, self.acc) {
                    (AggFn::Sum, prev) => match prev.unwrap_or(0).checked_add(*n) {
                        Some(sum) => Some(sum),
                        None => {
                            self.decision = self.decision.or(Some(ErrKind::Ovf));
                            prev
                        }
                    },
                    (AggFn::Min, Some(m)) => Some(m.min(*n)),
                    (AggFn::Max, Some(m)) => Some(m.max(*n)),
                    _ => Some(*n),
                };
            }
        }
    }

    fn finish(&self) -> Value {
        if let Some(e) = self.decision {
            return Value::Err(e);
        }
        let n = match self.func {
            AggFn::Count => self.count,
            _ => self.acc.unwrap_or(0),
        };
        Value::Int(n)
    }
}

fn collect_deps(expr: &Expr, out: &mut Vec<Cell>) {
    match expr {
        Expr::Num(_) | Expr::Ref(None) => {}
        Expr::Ref(Some(c)) => out.push(*c),
        Expr::Neg(a) => collect_deps(a, out),
        Expr::Bin(_, a, b) | Expr::Cmp(_, a, b) => {
            collect_deps(a, out);
            collect_deps(b, out);
        }
        Expr::If(a, b, c) => {
            collect_deps(a, out);
            collect_deps(b, out);
            collect_deps(c, out);
        }
        Expr::Agg(_, args) => {
            for arg in args {
                match arg {
                    Arg::Range(Some((a, b))) => out.extend(rows(*a, *b).flatten()),
                    Arg::Range(None) => {}
                    Arg::Expr(e) => collect_deps(e, out),
                }
            }
        }
    }
}

fn dependency_graph(sheet: &Sheet) -> Vec<Vec<usize>> {
    (0..CELL_COUNT)
        .map(|i| {
            let Some(Content::Formula(expr)) = sheet.get(i) else {
                return Vec::new();
            };
            let mut cells = Vec::new();
            collect_deps(expr, &mut cells);
            let mut edges: Vec<usize> = cells.iter().map(|c| c.index()).collect();
            edges.sort_unstable();
            edges.dedup();
            edges
        })
        .collect()
}

/// Marks every cell that can reach itself, using an iterative Tarjan search so deep chains
/// cannot overflow the stack.
fn cyclic_cells(sheet: &Sheet) -> Vec<bool> {
    const UNSEEN: usize = usize::MAX;
    let adj = dependency_graph(sheet);
    let mut order = vec![UNSEEN; CELL_COUNT];
    let mut low = vec![0; CELL_COUNT];
    let mut on_stack = vec![false; CELL_COUNT];
    let mut cyclic = vec![false; CELL_COUNT];
    let mut stack = Vec::new();
    let mut calls: Vec<(usize, usize)> = Vec::new();
    let mut counter = 0;
    for root in 0..CELL_COUNT {
        if order[root] != UNSEEN {
            continue;
        }
        calls.push((root, 0));
        while let Some(&(v, pos)) = calls.last() {
            if pos == 0 && order[v] == UNSEEN {
                order[v] = counter;
                low[v] = counter;
                counter += 1;
                stack.push(v);
                on_stack[v] = true;
            }
            if pos < adj[v].len() {
                if let Some(top) = calls.last_mut() {
                    top.1 += 1;
                }
                let w = adj[v][pos];
                if order[w] == UNSEEN {
                    calls.push((w, 0));
                } else if on_stack[w] {
                    low[v] = low[v].min(order[w]);
                }
                continue;
            }
            calls.pop();
            if low[v] == order[v] {
                let mut members = Vec::new();
                while let Some(w) = stack.pop() {
                    on_stack[w] = false;
                    members.push(w);
                    if w == v {
                        break;
                    }
                }
                if members.len() > 1 || adj[v].contains(&v) {
                    for m in members {
                        cyclic[m] = true;
                    }
                }
            }
            if let Some(&(parent, _)) = calls.last() {
                low[parent] = low[parent].min(low[v]);
            }
        }
    }
    cyclic
}
