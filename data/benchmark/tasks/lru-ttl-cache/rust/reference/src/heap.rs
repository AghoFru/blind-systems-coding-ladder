//! Binary min-heap of expiry deadlines. Ties break by insertion order.

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct HeapItem {
    pub deadline: i64,
    pub seq: u64,
    pub key: String,
}

#[derive(Debug)]
pub struct Heap {
    items: Vec<HeapItem>,
    next_seq: u64,
}

fn comes_before(a: &HeapItem, b: &HeapItem) -> bool {
    (a.deadline, a.seq) < (b.deadline, b.seq)
}

impl Heap {
    pub fn new() -> Heap {
        Heap {
            items: Vec::new(),
            next_seq: 0,
        }
    }

    pub fn len(&self) -> usize {
        self.items.len()
    }

    pub fn push(&mut self, deadline: i64, key: &str) {
        let item = HeapItem {
            deadline,
            seq: self.next_seq,
            key: key.to_string(),
        };
        self.next_seq += 1;
        self.items.push(item);
        let last = self.items.len() - 1;
        self.sift_up(last);
    }

    pub fn peek_deadline(&self) -> Option<i64> {
        self.items.first().map(|item| item.deadline)
    }

    pub fn pop(&mut self) -> Option<HeapItem> {
        if self.items.is_empty() {
            return None;
        }
        let last = self.items.len() - 1;
        self.items.swap(0, last);
        let top = self.items.pop();
        if !self.items.is_empty() {
            self.sift_down(0);
        }
        top
    }

    fn sift_up(&mut self, mut index: usize) {
        while index > 0 {
            let parent = (index - 1) / 2;
            if comes_before(&self.items[index], &self.items[parent]) {
                self.items.swap(index, parent);
                index = parent;
            } else {
                break;
            }
        }
    }

    fn sift_down(&mut self, mut index: usize) {
        let count = self.items.len();
        loop {
            let left = 2 * index + 1;
            let right = left + 1;
            let mut smallest = index;
            if left < count && comes_before(&self.items[left], &self.items[smallest]) {
                smallest = left;
            }
            if right < count && comes_before(&self.items[right], &self.items[smallest]) {
                smallest = right;
            }
            if smallest == index {
                break;
            }
            self.items.swap(index, smallest);
            index = smallest;
        }
    }

    pub fn audit(&self) -> bool {
        for index in 1..self.items.len() {
            let parent = (index - 1) / 2;
            if comes_before(&self.items[index], &self.items[parent]) {
                return false;
            }
        }
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pops_in_deadline_then_insertion_order() {
        let mut heap = Heap::new();
        heap.push(9, "late");
        heap.push(3, "first");
        heap.push(3, "second");
        heap.push(5, "mid");
        assert!(heap.audit());
        assert_eq!(heap.peek_deadline(), Some(3));
        let order: Vec<String> = std::iter::from_fn(|| heap.pop().map(|i| i.key)).collect();
        assert_eq!(order, vec!["first", "second", "mid", "late"]);
        assert_eq!(heap.len(), 0);
    }
}
