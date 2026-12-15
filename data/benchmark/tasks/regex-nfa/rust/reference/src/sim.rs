use crate::compiler::Inst;

#[derive(Clone, Copy)]
struct Thread {
    pc: usize,
    start: usize,
}

pub struct Sim<'p, 'a> {
    prog: &'p [Inst<'a>],
    cur: Vec<Thread>,
    next: Vec<Thread>,
    seen: Vec<u32>,
    stamp: u32,
    stack: Vec<usize>,
}

impl<'p, 'a> Sim<'p, 'a> {
    pub fn new(prog: &'p [Inst<'a>]) -> Sim<'p, 'a> {
        Sim {
            prog,
            cur: Vec::with_capacity(prog.len()),
            next: Vec::with_capacity(prog.len()),
            seen: vec![0; prog.len()],
            stamp: 0,
            stack: Vec::with_capacity(2 * prog.len() + 2),
        }
    }

    /// Starts a new generation of visited marks.
    fn new_stamp(&mut self) {
        if self.stamp == u32::MAX {
            self.seen.iter_mut().for_each(|s| *s = 0);
            self.stamp = 0;
        }
        self.stamp += 1;
    }

    /// Follows empty transitions from pc at text position pos. Threads that reach a state
    /// earlier in the list win, which keeps the smallest start for every state.
    fn add_thread(&mut self, to_next: bool, pc: usize, start: usize, pos: usize, len: usize) {
        self.stack.clear();
        self.stack.push(pc);
        while let Some(cur) = self.stack.pop() {
            if self.seen[cur] == self.stamp {
                continue;
            }
            self.seen[cur] = self.stamp;
            match &self.prog[cur] {
                Inst::Jmp(x) => self.stack.push(*x),
                Inst::Split(x, y) => {
                    self.stack.push(*y);
                    self.stack.push(*x);
                }
                Inst::Bol => {
                    if pos == 0 {
                        self.stack.push(cur + 1);
                    }
                }
                Inst::Eol => {
                    if pos == len {
                        self.stack.push(cur + 1);
                    }
                }
                Inst::Set(_) | Inst::Match => {
                    let list = if to_next { &mut self.next } else { &mut self.cur };
                    list.push(Thread { pc: cur, start });
                }
            }
        }
    }

    fn swap_lists(&mut self) {
        std::mem::swap(&mut self.cur, &mut self.next);
        self.next.clear();
    }

    /// Whole-string match.
    pub fn full_match(&mut self, text: &[u8]) -> bool {
        let len = text.len();
        self.cur.clear();
        self.next.clear();
        self.new_stamp();
        self.add_thread(false, 0, 0, 0, len);
        for (i, &c) in text.iter().enumerate() {
            self.new_stamp();
            for t in 0..self.cur.len() {
                let pc = self.cur[t].pc;
                if let Inst::Set(set) = &self.prog[pc] {
                    if set.has(c) {
                        self.add_thread(true, pc + 1, 0, i + 1, len);
                    }
                }
            }
            self.swap_lists();
            if self.cur.is_empty() {
                return false;
            }
        }
        self.cur.iter().any(|t| matches!(self.prog[t.pc], Inst::Match))
    }

    /// Leftmost-longest match that starts at or after from.
    pub fn search(&mut self, text: &[u8], from: usize) -> Option<(usize, usize)> {
        let len = text.len();
        let mut best: Option<(usize, usize)> = None;
        self.cur.clear();
        self.next.clear();
        self.new_stamp();
        for i in from..=len {
            // A new start only matters while no match exists: later starts cannot be leftmost.
            if best.is_none() {
                self.add_thread(false, 0, i, i, len);
            }
            self.new_stamp();
            for t in 0..self.cur.len() {
                let th = self.cur[t];
                if let Some((bs, _)) = best {
                    if th.start > bs {
                        break; // list is ordered by start
                    }
                }
                match &self.prog[th.pc] {
                    Inst::Match => match best {
                        Some((bs, _)) if th.start >= bs => best = Some((bs, i)),
                        _ => best = Some((th.start, i)),
                    },
                    Inst::Set(set) => {
                        if i < len && set.has(text[i]) {
                            self.add_thread(true, th.pc + 1, th.start, i + 1, len);
                        }
                    }
                    _ => {}
                }
            }
            self.swap_lists();
            if best.is_some() && self.cur.is_empty() {
                break;
            }
        }
        best
    }

    /// Number of non-overlapping leftmost-longest matches.
    pub fn count(&mut self, text: &[u8]) -> usize {
        let mut count = 0;
        let mut pos = 0;
        while pos <= text.len() {
            match self.search(text, pos) {
                Some((s, e)) => {
                    count += 1;
                    pos = if e > s { e } else { s + 1 };
                }
                None => break,
            }
        }
        count
    }
}
