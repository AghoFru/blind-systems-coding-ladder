use crate::text::compare_strings;
use std::cmp::Ordering;
use std::collections::HashMap;

/// Interns names into dense integer ids in first-seen order.
pub struct SymTab {
    names: Vec<String>,
    index: HashMap<String, usize>,
}

impl SymTab {
    pub fn new() -> SymTab {
        SymTab {
            names: Vec::new(),
            index: HashMap::new(),
        }
    }

    /// Returns the id for name and whether it was newly added.
    pub fn intern(&mut self, name: &str) -> (usize, bool) {
        if let Some(&id) = self.index.get(name) {
            return (id, false);
        }
        let id = self.names.len();
        self.names.push(name.to_string());
        self.index.insert(name.to_string(), id);
        (id, true)
    }

    /// Returns the id for name without adding it.
    pub fn lookup(&self, name: &str) -> Option<usize> {
        self.index.get(name).copied()
    }

    /// Returns the string for an id.
    pub fn name(&self, id: usize) -> &str {
        &self.names[id]
    }

    /// Returns all ids ordered by name ascending.
    pub fn sorted_ids(&self) -> Vec<usize> {
        let mut ids: Vec<usize> = (0..self.names.len()).collect();
        for i in 1..ids.len() {
            let v = ids[i];
            let mut j = i;
            while j > 0
                && compare_strings(&self.names[ids[j - 1]], &self.names[v]) == Ordering::Greater
            {
                ids[j] = ids[j - 1];
                j -= 1;
            }
            ids[j] = v;
        }
        ids
    }
}
