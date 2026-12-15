/// A binary min-heap of ints ordered by a caller-supplied predicate.
pub struct Heap {
    items: Vec<usize>,
}

pub type Less<'a> = &'a dyn Fn(usize, usize) -> bool;

impl Heap {
    pub fn new() -> Heap {
        Heap { items: Vec::new() }
    }

    /// Returns the number of queued items.
    pub fn len(&self) -> usize {
        self.items.len()
    }

    /// Returns the smallest item without removing it.
    pub fn peek(&self) -> usize {
        self.items[0]
    }

    /// Adds an item.
    pub fn push(&mut self, v: usize, less: Less) {
        self.items.push(v);
        let last = self.items.len() - 1;
        self.sift_up(last, less);
    }

    /// Removes and returns the smallest item.
    pub fn pop(&mut self, less: Less) -> usize {
        let top = self.items[0];
        let last = self.items.len() - 1;
        self.items[0] = self.items[last];
        self.items.pop();
        if last > 0 {
            self.sift_down(0, less);
        }
        top
    }

    fn sift_up(&mut self, mut i: usize, less: Less) {
        while i > 0 {
            let parent = (i - 1) / 2;
            if !less(self.items[i], self.items[parent]) {
                return;
            }
            self.items.swap(i, parent);
            i = parent;
        }
    }

    fn sift_down(&mut self, mut i: usize, less: Less) {
        let n = self.items.len();
        loop {
            let left = 2 * i + 1;
            if left >= n {
                return;
            }
            let mut small = left;
            let right = left + 1;
            if right < n && less(self.items[right], self.items[left]) {
                small = right;
            }
            if !less(self.items[small], self.items[i]) {
                return;
            }
            self.items.swap(i, small);
            i = small;
        }
    }
}
