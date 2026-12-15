//! Slab storage and an intrusive doubly linked list over slab handles.

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct Link {
    pub prev: Option<usize>,
    pub next: Option<usize>,
}

pub trait Linked {
    fn link(&self) -> &Link;
    fn link_mut(&mut self) -> &mut Link;
}

#[derive(Debug)]
pub struct Slab<T> {
    items: Vec<Option<T>>,
    free: Vec<usize>,
    live: usize,
}

impl<T> Slab<T> {
    pub fn new() -> Slab<T> {
        Slab {
            items: Vec::new(),
            free: Vec::new(),
            live: 0,
        }
    }

    pub fn insert(&mut self, item: T) -> usize {
        self.live += 1;
        match self.free.pop() {
            Some(handle) => {
                self.items[handle] = Some(item);
                handle
            }
            None => {
                self.items.push(Some(item));
                self.items.len() - 1
            }
        }
    }

    pub fn remove(&mut self, handle: usize) -> Option<T> {
        let taken = self.items.get_mut(handle)?.take();
        if taken.is_some() {
            self.free.push(handle);
            self.live -= 1;
        }
        taken
    }

    pub fn get(&self, handle: usize) -> Option<&T> {
        self.items.get(handle)?.as_ref()
    }

    pub fn get_mut(&mut self, handle: usize) -> Option<&mut T> {
        self.items.get_mut(handle)?.as_mut()
    }

    pub fn live(&self) -> usize {
        self.live
    }
}

#[derive(Debug)]
pub struct List {
    head: Option<usize>,
    tail: Option<usize>,
    len: usize,
}

fn link_of<T: Linked>(slab: &Slab<T>, handle: usize) -> Link {
    match slab.get(handle) {
        Some(item) => *item.link(),
        None => Link::default(),
    }
}

fn set_prev<T: Linked>(slab: &mut Slab<T>, handle: usize, prev: Option<usize>) {
    if let Some(item) = slab.get_mut(handle) {
        item.link_mut().prev = prev;
    }
}

fn set_next<T: Linked>(slab: &mut Slab<T>, handle: usize, next: Option<usize>) {
    if let Some(item) = slab.get_mut(handle) {
        item.link_mut().next = next;
    }
}

impl List {
    pub fn new() -> List {
        List {
            head: None,
            tail: None,
            len: 0,
        }
    }

    pub fn len(&self) -> usize {
        self.len
    }

    pub fn tail(&self) -> Option<usize> {
        self.tail
    }

    pub fn push_front<T: Linked>(&mut self, slab: &mut Slab<T>, handle: usize) {
        let old_head = self.head;
        set_prev(slab, handle, None);
        set_next(slab, handle, old_head);
        match old_head {
            Some(h) => set_prev(slab, h, Some(handle)),
            None => self.tail = Some(handle),
        }
        self.head = Some(handle);
        self.len += 1;
    }

    pub fn unlink<T: Linked>(&mut self, slab: &mut Slab<T>, handle: usize) {
        let link = link_of(slab, handle);
        match link.prev {
            Some(p) => set_next(slab, p, link.next),
            None => self.head = link.next,
        }
        match link.next {
            Some(n) => set_prev(slab, n, link.prev),
            None => self.tail = link.prev,
        }
        set_prev(slab, handle, None);
        set_next(slab, handle, None);
        self.len -= 1;
    }

    pub fn move_to_front<T: Linked>(&mut self, slab: &mut Slab<T>, handle: usize) {
        if self.head == Some(handle) {
            return;
        }
        self.unlink(slab, handle);
        self.push_front(slab, handle);
    }

    /// Handles from most to least recently used.
    pub fn handles<T: Linked>(&self, slab: &Slab<T>) -> Vec<usize> {
        let mut out = Vec::with_capacity(self.len);
        let mut cursor = self.head;
        while let Some(h) = cursor {
            out.push(h);
            if out.len() > self.len {
                break;
            }
            cursor = link_of(slab, h).next;
        }
        out
    }

    /// Walks the list in both directions and checks the links agree.
    pub fn audit<T: Linked>(&self, slab: &Slab<T>) -> bool {
        let forward = self.handles(slab);
        if forward.len() != self.len {
            return false;
        }
        let mut backward = Vec::with_capacity(self.len);
        let mut cursor = self.tail;
        while let Some(h) = cursor {
            backward.push(h);
            if backward.len() > self.len {
                return false;
            }
            cursor = link_of(slab, h).prev;
        }
        backward.reverse();
        forward == backward
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Node {
        link: Link,
    }

    impl Linked for Node {
        fn link(&self) -> &Link {
            &self.link
        }
        fn link_mut(&mut self) -> &mut Link {
            &mut self.link
        }
    }

    fn node() -> Node {
        Node {
            link: Link::default(),
        }
    }

    #[test]
    fn push_unlink_move() {
        let mut slab = Slab::new();
        let mut list = List::new();
        let a = slab.insert(node());
        let b = slab.insert(node());
        let c = slab.insert(node());
        for h in [a, b, c] {
            list.push_front(&mut slab, h);
        }
        assert_eq!(list.handles(&slab), vec![c, b, a]);
        list.move_to_front(&mut slab, a);
        assert_eq!(list.handles(&slab), vec![a, c, b]);
        list.unlink(&mut slab, c);
        assert_eq!(list.handles(&slab), vec![a, b]);
        assert_eq!(list.tail(), Some(b));
        assert!(list.audit(&slab));
    }

    #[test]
    fn slab_reuses_handles() {
        let mut slab = Slab::new();
        let a = slab.insert(node());
        assert!(slab.remove(a).is_some());
        assert!(slab.remove(a).is_none());
        assert_eq!(slab.insert(node()), a);
        assert_eq!(slab.live(), 1);
    }
}
