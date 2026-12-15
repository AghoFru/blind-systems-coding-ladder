use crate::graph::Graph;
use crate::text::compare_strings;
use std::cmp::Ordering;

#[derive(Clone, Copy, PartialEq)]
enum Color {
    White,
    Gray,
    Black,
}

struct CycleFinder<'a> {
    g: &'a Graph,
    color: Vec<Color>,
    stack: Vec<usize>,
    order: Vec<Vec<usize>>,
    result: Vec<usize>,
}

/// Returns the canonical cycle of the graph or None when it is acyclic.
/// Nodes and their dependencies are visited in name order, and the first back edge
/// found closes the reported cycle. The cycle is rotated to its smallest name.
pub fn find_cycle(g: &Graph) -> Option<Vec<usize>> {
    let mut cf = CycleFinder {
        g,
        color: vec![Color::White; g.nodes.len()],
        stack: Vec::new(),
        order: Vec::new(),
        result: Vec::new(),
    };
    for node in &g.nodes {
        let sorted = cf.sort_by_name(&node.deps);
        cf.order.push(sorted);
    }
    for id in g.jobs.sorted_ids() {
        if cf.color[id] == Color::White && cf.visit(id) {
            return Some(cf.result);
        }
    }
    None
}

impl CycleFinder<'_> {
    fn sort_by_name(&self, ids: &[usize]) -> Vec<usize> {
        let mut out = ids.to_vec();
        for i in 1..out.len() {
            let v = out[i];
            let mut j = i;
            while j > 0
                && compare_strings(&self.g.nodes[out[j - 1]].name, &self.g.nodes[v].name)
                    == Ordering::Greater
            {
                out[j] = out[j - 1];
                j -= 1;
            }
            out[j] = v;
        }
        out
    }

    fn visit(&mut self, id: usize) -> bool {
        self.color[id] = Color::Gray;
        self.stack.push(id);
        for k in 0..self.order[id].len() {
            let dep = self.order[id][k];
            if self.color[dep] == Color::Gray {
                let cyc = self.extract(dep);
                self.result = self.canonical(&cyc);
                return true;
            }
            if self.color[dep] == Color::White && self.visit(dep) {
                return true;
            }
        }
        self.stack.pop();
        self.color[id] = Color::Black;
        false
    }

    /// Copies the stack from the first occurrence of start to the top.
    fn extract(&self, start: usize) -> Vec<usize> {
        let mut pos = 0;
        for (i, &v) in self.stack.iter().enumerate() {
            if v == start {
                pos = i;
                break;
            }
        }
        self.stack[pos..].to_vec()
    }

    /// Returns the lexicographically smallest rotation by job name.
    fn canonical(&self, cyc: &[usize]) -> Vec<usize> {
        let mut best = 0;
        for r in 1..cyc.len() {
            if self.rotation_less(cyc, r, best) {
                best = r;
            }
        }
        let n = cyc.len();
        (0..n).map(|i| cyc[(best + i) % n]).collect()
    }

    fn rotation_less(&self, cyc: &[usize], a: usize, b: usize) -> bool {
        let n = cyc.len();
        for i in 0..n {
            let x = &self.g.nodes[cyc[(a + i) % n]].name;
            let y = &self.g.nodes[cyc[(b + i) % n]].name;
            match compare_strings(x, y) {
                Ordering::Equal => continue,
                c => return c == Ordering::Less,
            }
        }
        false
    }
}
