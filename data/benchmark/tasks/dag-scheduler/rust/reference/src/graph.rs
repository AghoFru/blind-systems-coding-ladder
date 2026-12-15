use crate::cycle::find_cycle;
use crate::model::*;
use crate::symtab::SymTab;

/// A resolved resource request.
pub struct Req {
    pub res: usize,
    pub count: i64,
}

/// One job in the dependency graph.
pub struct Node {
    pub name: String,
    pub dur: i64,
    pub prio: i64,
    pub deps: Vec<usize>,
    pub dependents: Vec<usize>,
    pub reqs: Vec<Req>,
}

impl Node {
    /// Merges repeated requests for one resource into a single entry.
    fn add_req(&mut self, res: usize, count: i64) {
        for r in self.reqs.iter_mut() {
            if r.res == res {
                r.count += count;
                return;
            }
        }
        self.reqs.push(Req { res, count });
    }
}

/// Validated jobs and resource capacities.
pub struct Graph {
    pub workers: usize,
    pub nodes: Vec<Node>,
    pub jobs: SymTab,
    pub res_names: SymTab,
    pub capacity: Vec<i64>,
}

/// Resolves names and validates the problem. The first problem found is returned.
pub fn build(p: &Problem) -> Result<Graph, String> {
    if p.jobs.len() > MAX_JOBS {
        return Err("too many jobs".to_string());
    }
    if p.resources.len() > MAX_RESOURCES {
        return Err("too many resources".to_string());
    }
    let mut g = Graph {
        workers: p.workers,
        nodes: Vec::new(),
        jobs: SymTab::new(),
        res_names: SymTab::new(),
        capacity: Vec::new(),
    };
    g.add_resources(p)?;
    for jd in &p.jobs {
        let (_, fresh) = g.jobs.intern(&jd.name);
        if !fresh {
            return Err(format!("duplicate job '{}'", jd.name));
        }
    }
    for jd in &p.jobs {
        g.resolve_job(jd)?;
    }
    g.link_dependents();
    if let Some(cyc) = find_cycle(&g) {
        return Err(format!("cycle: {}", g.format_cycle(&cyc)));
    }
    Ok(g)
}

impl Graph {
    fn add_resources(&mut self, p: &Problem) -> Result<(), String> {
        for rd in &p.resources {
            let (_, fresh) = self.res_names.intern(&rd.name);
            if !fresh {
                return Err(format!("duplicate resource '{}'", rd.name));
            }
            self.capacity.push(rd.count);
        }
        Ok(())
    }

    fn resolve_job(&mut self, jd: &JobDecl) -> Result<(), String> {
        let mut n = Node {
            name: jd.name.clone(),
            dur: jd.dur,
            prio: jd.prio,
            deps: Vec::new(),
            dependents: Vec::new(),
            reqs: Vec::new(),
        };
        for dep in &jd.after {
            let id = match self.jobs.lookup(dep) {
                Some(id) => id,
                None => {
                    return Err(format!(
                        "job '{}' depends on unknown job '{}'",
                        jd.name, dep
                    ));
                }
            };
            if !n.deps.contains(&id) {
                n.deps.push(id);
            }
        }
        for rq in &jd.res {
            let rid = match self.res_names.lookup(&rq.name) {
                Some(rid) => rid,
                None => {
                    return Err(format!(
                        "job '{}' uses unknown resource '{}'",
                        jd.name, rq.name
                    ));
                }
            };
            n.add_req(rid, rq.count);
        }
        for rq in &n.reqs {
            if rq.count > self.capacity[rq.res] {
                return Err(format!(
                    "job '{}' needs {} of '{}' but capacity is {}",
                    jd.name,
                    rq.count,
                    self.res_names.name(rq.res),
                    self.capacity[rq.res]
                ));
            }
        }
        self.nodes.push(n);
        Ok(())
    }

    fn link_dependents(&mut self) {
        for i in 0..self.nodes.len() {
            for k in 0..self.nodes[i].deps.len() {
                let d = self.nodes[i].deps[k];
                self.nodes[d].dependents.push(i);
            }
        }
    }

    fn format_cycle(&self, cyc: &[usize]) -> String {
        let mut out = String::new();
        for &id in cyc {
            out.push_str(&self.nodes[id].name);
            out.push_str(" -> ");
        }
        out.push_str(&self.nodes[cyc[0]].name);
        out
    }

    /// Lists jobs that depend on nothing, in job-file order.
    pub fn roots(&self) -> Vec<usize> {
        let mut out = Vec::new();
        for (i, n) in self.nodes.iter().enumerate() {
            if n.deps.is_empty() {
                out.push(i);
            }
        }
        out
    }

    /// Lists jobs that no other job depends on, in job-file order.
    pub fn leaves(&self) -> Vec<usize> {
        let mut out = Vec::new();
        for (i, n) in self.nodes.iter().enumerate() {
            if n.dependents.is_empty() {
                out.push(i);
            }
        }
        out
    }

    /// Renders job ids as a comma separated list.
    pub fn join_names(&self, ids: &[usize]) -> String {
        let mut out = String::new();
        for (i, &id) in ids.iter().enumerate() {
            if i > 0 {
                out.push(',');
            }
            out.push_str(&self.nodes[id].name);
        }
        out
    }
}
