use crate::graph::Graph;
use crate::text::compare_strings;
use std::cmp::Ordering;

/// The longest dependency chain by total duration.
pub struct CriticalPath {
    pub jobs: Vec<usize>,
    pub length: i64,
}

/// Finds the longest chain. Ties between chains ending at different jobs
/// go to the smaller name, and ties between predecessors go to the smaller name.
pub fn compute_critical_path(g: &Graph) -> CriticalPath {
    let n = g.nodes.len();
    if n == 0 {
        return CriticalPath {
            jobs: Vec::new(),
            length: 0,
        };
    }
    let mut best = vec![0i64; n];
    let mut pred: Vec<Option<usize>> = vec![None; n];
    for id in topo_order(g) {
        let node = &g.nodes[id];
        let mut base = 0;
        for &d in &node.deps {
            let take = match pred[id] {
                None => true,
                Some(p) => best[d] > base || (best[d] == base && name_less(g, d, p)),
            };
            if take {
                base = best[d];
                pred[id] = Some(d);
            }
        }
        best[id] = base + node.dur;
    }
    let mut end = 0;
    for id in 1..n {
        if best[id] > best[end] || (best[id] == best[end] && name_less(g, id, end)) {
            end = id;
        }
    }
    let mut path = Vec::new();
    let mut cur = Some(end);
    while let Some(id) = cur {
        path.push(id);
        cur = pred[id];
    }
    path.reverse();
    CriticalPath {
        jobs: path,
        length: best[end],
    }
}

fn name_less(g: &Graph, a: usize, b: usize) -> bool {
    compare_strings(&g.nodes[a].name, &g.nodes[b].name) == Ordering::Less
}

/// Lists jobs so that every job follows its dependencies.
fn topo_order(g: &Graph) -> Vec<usize> {
    let mut left: Vec<usize> = g.nodes.iter().map(|n| n.deps.len()).collect();
    let mut queue: Vec<usize> = Vec::new();
    for (i, &l) in left.iter().enumerate() {
        if l == 0 {
            queue.push(i);
        }
    }
    let mut head = 0;
    while head < queue.len() {
        let cur = queue[head];
        head += 1;
        for &d in &g.nodes[cur].dependents {
            left[d] -= 1;
            if left[d] == 0 {
                queue.push(d);
            }
        }
    }
    queue
}

/// Returns, for every job, how long it could be delayed without
/// lengthening the project when run with unlimited workers and resources.
pub fn compute_slack(g: &Graph) -> Vec<i64> {
    let n = g.nodes.len();
    let order = topo_order(g);
    let mut early_finish = vec![0i64; n];
    let mut project = 0;
    for &id in &order {
        let mut start = 0;
        for &d in &g.nodes[id].deps {
            if early_finish[d] > start {
                start = early_finish[d];
            }
        }
        early_finish[id] = start + g.nodes[id].dur;
        if early_finish[id] > project {
            project = early_finish[id];
        }
    }
    let mut late_start = vec![0i64; n];
    let mut slack = vec![0i64; n];
    for &id in order.iter().rev() {
        let mut late_finish = project;
        for &d in &g.nodes[id].dependents {
            if late_start[d] < late_finish {
                late_finish = late_start[d];
            }
        }
        late_start[id] = late_finish - g.nodes[id].dur;
        slack[id] = late_start[id] - (early_finish[id] - g.nodes[id].dur);
    }
    slack
}
