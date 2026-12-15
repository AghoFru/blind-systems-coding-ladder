mod critical;
mod cycle;
mod graph;
mod heap;
mod model;
mod parser;
mod pool;
mod report;
mod simulator;
mod symtab;
mod text;

use std::io::Read;

fn fail(msg: &str) {
    println!("error: {}", msg);
}

fn main() {
    let mut buf = Vec::new();
    if let Err(e) = std::io::stdin().read_to_end(&mut buf) {
        fail(&e.to_string());
        return;
    }
    let text = String::from_utf8_lossy(&buf).into_owned();
    let problem = match parser::parse(&text) {
        Ok(p) => p,
        Err(e) => return fail(&e),
    };
    let graph = match graph::build(&problem) {
        Ok(g) => g,
        Err(e) => return fail(&e),
    };
    let result = simulator::simulate(&graph);
    let critical = critical::compute_critical_path(&graph);
    let slack = critical::compute_slack(&graph);
    print!(
        "{}",
        report::format_report(&graph, &result, &critical, &slack)
    );
}
