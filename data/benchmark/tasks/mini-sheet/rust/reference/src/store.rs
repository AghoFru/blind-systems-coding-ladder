use crate::parser::{parse_formula, Expr};

pub const COLS: usize = 26;
pub const ROWS: usize = 99;
pub const CELL_COUNT: usize = COLS * ROWS;

#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Cell {
    col: u8,
    row: u8,
}

impl Cell {
    /// Parses a reference such as `C10`. Rejects row 0, leading zeros, and rows above 99.
    pub fn parse(text: &[u8]) -> Option<Cell> {
        let (&letter, digits) = text.split_first()?;
        if !letter.is_ascii_uppercase() || digits.is_empty() || digits.len() > 2 {
            return None;
        }
        if digits[0] == b'0' || !digits.iter().all(u8::is_ascii_digit) {
            return None;
        }
        let row = digits.iter().fold(0u8, |acc, d| acc * 10 + (d - b'0'));
        Some(Cell {
            col: letter - b'A',
            row: row - 1,
        })
    }

    pub fn index(self) -> usize {
        usize::from(self.row) * COLS + usize::from(self.col)
    }
}

/// The rectangle between two corners, one iterator per row from the top, in row-major order.
pub fn rows(a: Cell, b: Cell) -> impl Iterator<Item = impl Iterator<Item = Cell>> {
    let (c0, c1) = (a.col.min(b.col), a.col.max(b.col));
    let (r0, r1) = (a.row.min(b.row), a.row.max(b.row));
    (r0..=r1).map(move |row| (c0..=c1).map(move |col| Cell { col, row }))
}

pub enum Content {
    Int(i64),
    Text(Vec<u8>),
    Formula(Expr),
}

impl Content {
    /// Interprets the argument of `set`. `None` means a parse error.
    pub fn parse(text: &[u8]) -> Option<Content> {
        if text.is_empty() {
            return None;
        }
        if text[0] == b'=' {
            return parse_formula(&text[1..]).map(Content::Formula);
        }
        let (negative, digits) = match text.split_first() {
            Some((b'-', rest)) => (true, rest),
            _ => (false, text),
        };
        if digits.is_empty() || !digits.iter().all(u8::is_ascii_digit) {
            return Some(Content::Text(text.to_vec()));
        }
        let mut n: i128 = 0;
        for d in digits {
            n = n * 10 + i128::from(d - b'0');
            if n > 1 << 63 {
                return None;
            }
        }
        let n = if negative { -n } else { n };
        i64::try_from(n).ok().map(Content::Int)
    }
}

pub struct Sheet {
    cells: Vec<Option<Content>>,
}

impl Sheet {
    pub fn new() -> Sheet {
        Sheet {
            cells: (0..CELL_COUNT).map(|_| None).collect(),
        }
    }

    pub fn get(&self, index: usize) -> Option<&Content> {
        self.cells[index].as_ref()
    }

    pub fn set(&mut self, cell: Cell, content: Option<Content>) {
        self.cells[cell.index()] = content;
    }
}
