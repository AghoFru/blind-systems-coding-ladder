use crate::lexer::ByteSet;
use crate::parser::Node;

const MAX_INSTS: usize = 2_000_000;

pub enum Inst<'a> {
    Set(&'a ByteSet),
    Split(usize, usize),
    Jmp(usize),
    Bol,
    Eol,
    Match,
}

pub struct TooLarge;

struct Gen<'a> {
    insts: Vec<Inst<'a>>,
}

impl<'a> Gen<'a> {
    fn emit(&mut self, inst: Inst<'a>) -> Result<usize, TooLarge> {
        if self.insts.len() >= MAX_INSTS {
            return Err(TooLarge);
        }
        self.insts.push(inst);
        Ok(self.insts.len() - 1)
    }

    fn here(&self) -> usize {
        self.insts.len()
    }

    fn gen_star(&mut self, body: &'a Node) -> Result<(), TooLarge> {
        let split = self.emit(Inst::Split(0, 0))?;
        let first = self.here();
        self.gen(body)?;
        self.emit(Inst::Jmp(split))?;
        self.insts[split] = Inst::Split(first, self.here());
        Ok(())
    }

    fn gen_plus(&mut self, body: &'a Node) -> Result<(), TooLarge> {
        let top = self.here();
        self.gen(body)?;
        let split = self.emit(Inst::Split(top, 0))?;
        self.insts[split] = Inst::Split(top, self.here());
        Ok(())
    }

    /// body{0,k}: k nested optional copies that all leave through the same exit.
    fn gen_optional_chain(&mut self, body: &'a Node, k: u32) -> Result<(), TooLarge> {
        let mut splits = Vec::new();
        let mut rc = Ok(());
        for _ in 0..k {
            match self.emit(Inst::Split(0, 0)) {
                Ok(s) => splits.push(s),
                Err(e) => {
                    rc = Err(e);
                    break;
                }
            }
            let first = self.here();
            if let Some(&s) = splits.last() {
                self.insts[s] = Inst::Split(first, 0);
            }
            rc = self.gen(body);
            if rc.is_err() {
                break;
            }
        }
        let exit = self.here();
        for s in splits {
            if let Inst::Split(x, _) = self.insts[s] {
                self.insts[s] = Inst::Split(x, exit);
            }
        }
        rc
    }

    fn gen_repeat(&mut self, body: &'a Node, min: u32, max: Option<u32>) -> Result<(), TooLarge> {
        match max {
            None => {
                if min == 0 {
                    return self.gen_star(body);
                }
                for _ in 0..min - 1 {
                    self.gen(body)?;
                }
                self.gen_plus(body)
            }
            Some(max) => {
                for _ in 0..min {
                    self.gen(body)?;
                }
                self.gen_optional_chain(body, max - min)
            }
        }
    }

    fn gen_alt(&mut self, a: &'a Node, b: &'a Node) -> Result<(), TooLarge> {
        let split = self.emit(Inst::Split(0, 0))?;
        let first = self.here();
        self.gen(a)?;
        let jmp = self.emit(Inst::Jmp(0))?;
        let second = self.here();
        self.insts[split] = Inst::Split(first, second);
        self.gen(b)?;
        self.insts[jmp] = Inst::Jmp(self.here());
        Ok(())
    }

    fn gen(&mut self, n: &'a Node) -> Result<(), TooLarge> {
        match n {
            Node::Empty => Ok(()),
            Node::Set(s) => self.emit(Inst::Set(s)).map(|_| ()),
            Node::Bol => self.emit(Inst::Bol).map(|_| ()),
            Node::Eol => self.emit(Inst::Eol).map(|_| ()),
            Node::Cat(a, b) => {
                self.gen(a)?;
                self.gen(b)
            }
            Node::Alt(a, b) => self.gen_alt(a, b),
            Node::Repeat { body, min, max } => self.gen_repeat(body, *min, *max),
        }
    }
}

/// Thompson construction. Fails if the program would be too large.
pub fn compile_regex(root: &Node) -> Result<Vec<Inst<'_>>, TooLarge> {
    let mut g = Gen { insts: Vec::new() };
    g.gen(root)?;
    g.emit(Inst::Match)?;
    Ok(g.insts)
}
