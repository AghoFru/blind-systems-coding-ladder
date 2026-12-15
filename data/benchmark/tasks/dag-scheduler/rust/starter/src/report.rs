use crate::critical::CriticalPath;
use crate::graph::Graph;
use crate::simulator::{Record, RecordKind, SimResult};

/// Returns busy*100/total rounded half up.
fn percent(busy: i64, total: i64) -> i64 {
    if total <= 0 {
        return 0;
    }
    (busy * 200 + total) / (2 * total)
}

/// Renders the timeline, makespan, utilization and critical path.
pub fn format_report(g: &Graph, r: &SimResult, cp: &CriticalPath, slack: &[i64]) -> String {
    let mut b = String::new();
    b.push_str("timeline:\n");
    for rec in &r.records {
        b.push_str(&format_record(g, rec));
        b.push('\n');
    }
    b.push_str(&format!("makespan: {}\n", r.makespan));
    b.push_str("utilization:\n");
    for (w, &busy) in r.busy_time.iter().enumerate() {
        b.push_str(&format!("w{}: {}%\n", w + 1, percent(busy, r.makespan)));
    }
    b.push_str(&format!("roots: {}\n", g.join_names(&g.roots())));
    b.push_str(&format!("leaves: {}\n", g.join_names(&g.leaves())));
    b.push_str("resources:\n");
    for (id, peak) in r.peaks.iter().enumerate() {
        b.push_str(&format!(
            "{}: {}/{}\n",
            g.res_names.name(id),
            peak,
            g.capacity[id]
        ));
    }
    b.push_str("waits:\n");
    for (id, node) in g.nodes.iter().enumerate() {
        b.push_str(&format!("{}: {}\n", node.name, r.waits[id]));
    }
    b.push_str("slack:\n");
    for (id, node) in g.nodes.iter().enumerate() {
        b.push_str(&format!("{}: {}\n", node.name, slack[id]));
    }
    b.push_str(&format_critical(g, cp));
    b.push('\n');
    b
}

fn format_record(g: &Graph, rec: &Record) -> String {
    let kind = if rec.kind == RecordKind::Finish {
        "finish"
    } else {
        "start"
    };
    format!(
        "t={} {} {} w{}",
        rec.time,
        kind,
        g.nodes[rec.job].name,
        rec.worker + 1
    )
}

fn format_critical(g: &Graph, cp: &CriticalPath) -> String {
    if cp.jobs.is_empty() {
        return "critical path: (none) (length 0)".to_string();
    }
    let names: Vec<&str> = cp
        .jobs
        .iter()
        .map(|&id| g.nodes[id].name.as_str())
        .collect();
    format!(
        "critical path: {} (length {})",
        names.join(" -> "),
        cp.length
    )
}
