use std::collections::HashMap;

#[derive(Debug, PartialEq)]
enum SegKind {
    Static,
    Param,
    Wild,
}

struct PatSeg {
    kind: SegKind,
    text: Vec<u8>,
}

struct Entry {
    method: Vec<u8>,
    handler: Vec<u8>,
    names: Vec<Vec<u8>>,
}

#[derive(Default)]
struct Node {
    statics: HashMap<Vec<u8>, Node>,
    param: Option<Box<Node>>,
    exact: Vec<Entry>,
    wild: Vec<Entry>,
}

/// A successful lookup: the handler with the captured (name, value) pairs.
pub struct Match {
    pub handler: Vec<u8>,
    pub params: Vec<(Vec<u8>, Vec<u8>)>,
}

#[derive(Default)]
pub struct Trie {
    root: Node,
    methods: Vec<Vec<u8>>,
}

fn parse_pattern(pattern: &[u8]) -> Vec<PatSeg> {
    let mut segs = Vec::new();
    for part in pattern.split(|&c| c == b'/').filter(|p| !p.is_empty()) {
        let (kind, text) = match part[0] {
            b':' => (SegKind::Param, &part[1..]),
            b'*' => (SegKind::Wild, &part[1..]),
            _ => (SegKind::Static, part),
        };
        segs.push(PatSeg {
            kind,
            text: text.to_vec(),
        });
    }
    segs
}

fn find_entry<'a>(list: &'a [Entry], method: &[u8]) -> Option<&'a Entry> {
    list.iter().find(|e| e.method == method)
}

fn build_match(entry: &Entry, caps: &[Vec<u8>]) -> Match {
    let params = entry
        .names
        .iter()
        .cloned()
        .zip(caps.iter().cloned())
        .collect();
    Match {
        handler: entry.handler.clone(),
        params,
    }
}

impl Node {
    fn find(&self, method: &[u8], segs: &[Vec<u8>], caps: &mut Vec<Vec<u8>>) -> Option<Match> {
        let Some((first, rest)) = segs.split_first() else {
            return find_entry(&self.exact, method).map(|e| build_match(e, caps));
        };
        if let Some(child) = self.statics.get(first) {
            if let Some(m) = child.find(method, rest, caps) {
                return Some(m);
            }
        }
        if let Some(child) = &self.param {
            caps.push(first.clone());
            let found = child.find(method, rest, caps);
            caps.pop();
            if found.is_some() {
                return found;
            }
        }
        let entry = find_entry(&self.wild, method)?;
        let mut all = caps.clone();
        all.push(segs.join(&b'/'));
        Some(build_match(entry, &all))
    }
}

impl Trie {
    pub fn new() -> Self {
        Trie::default()
    }

    /// Adds a route. Returns false when the same method and shape exist already.
    pub fn insert(&mut self, method: &[u8], pattern: &[u8], handler: &[u8]) -> bool {
        let segs = parse_pattern(pattern);
        let mut names = Vec::new();
        let mut cur = &mut self.root;
        let mut ends_wild = false;
        for (i, seg) in segs.iter().enumerate() {
            match seg.kind {
                SegKind::Wild => {
                    names.push(seg.text.clone());
                    ends_wild = i + 1 == segs.len();
                    if !ends_wild {
                        return false;
                    }
                }
                SegKind::Param => {
                    names.push(seg.text.clone());
                    cur = &mut **cur.param.get_or_insert_with(|| Box::new(Node::default()));
                }
                SegKind::Static => {
                    cur = cur.statics.entry(seg.text.clone()).or_default();
                }
            }
        }
        let list = if ends_wild {
            &mut cur.wild
        } else {
            &mut cur.exact
        };
        if find_entry(list, method).is_some() {
            return false;
        }
        list.push(Entry {
            method: method.to_vec(),
            handler: handler.to_vec(),
            names,
        });
        if !self.methods.iter().any(|m| m == method) {
            self.methods.push(method.to_vec());
        }
        true
    }

    pub fn lookup(&self, method: &[u8], segs: &[Vec<u8>]) -> Option<Match> {
        self.root.find(method, segs, &mut Vec::new())
    }

    /// Lists the registered methods that match the segments.
    pub fn matching_methods(&self, segs: &[Vec<u8>]) -> Vec<Vec<u8>> {
        let hits = self
            .methods
            .iter()
            .filter(|m| self.lookup(m, segs).is_some());
        hits.cloned().collect()
    }
}
