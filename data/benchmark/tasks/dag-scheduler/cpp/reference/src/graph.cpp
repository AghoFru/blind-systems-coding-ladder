#include "graph.hpp"

#include "cycle.hpp"
#include "text.hpp"

Graph buildGraph(const Problem& p) {
    if (p.jobs.size() > static_cast<size_t>(kMaxJobs)) {
        throw InputError("too many jobs");
    }
    if (p.resources.size() > static_cast<size_t>(kMaxResources)) {
        throw InputError("too many resources");
    }
    Graph g;
    g.workers = p.workers;
    g.addResources(p);
    for (const JobDecl& jd : p.jobs) {
        bool fresh = false;
        g.jobs.intern(jd.name, fresh);
        if (!fresh) {
            throw InputError("duplicate job '" + jd.name + "'");
        }
    }
    g.nodes.resize(p.jobs.size());
    for (size_t i = 0; i < p.jobs.size(); i++) {
        g.resolveJob(i, p.jobs[i]);
    }
    g.linkDependents();
    std::vector<int> cyc = findCycle(g);
    if (!cyc.empty()) {
        throw InputError("cycle: " + g.formatCycle(cyc));
    }
    return g;
}

void Graph::addResources(const Problem& p) {
    for (const ResourceDecl& rd : p.resources) {
        bool fresh = false;
        resNames.intern(rd.name, fresh);
        if (!fresh) {
            throw InputError("duplicate resource '" + rd.name + "'");
        }
        capacity.push_back(rd.count);
    }
}

void Graph::resolveJob(size_t idx, const JobDecl& jd) {
    Node& n = nodes[idx];
    n.id = static_cast<int>(idx);
    n.name = jd.name;
    n.dur = jd.dur;
    n.prio = jd.prio;
    for (const std::string& dep : jd.after) {
        int id = 0;
        if (!jobs.lookup(dep, id)) {
            throw InputError("job '" + jd.name + "' depends on unknown job '" + dep + "'");
        }
        if (!containsInt(n.deps, id)) {
            n.deps.push_back(id);
        }
    }
    for (const ResourceReq& rq : jd.res) {
        int rid = 0;
        if (!resNames.lookup(rq.name, rid)) {
            throw InputError("job '" + jd.name + "' uses unknown resource '" + rq.name + "'");
        }
        n.addReq(rid, rq.count);
    }
    for (const Req& rq : n.reqs) {
        int cap = capacity[static_cast<size_t>(rq.res)];
        if (rq.count > cap) {
            throw InputError("job '" + jd.name + "' needs " + std::to_string(rq.count) + " of '" +
                             resNames.name(rq.res) + "' but capacity is " + std::to_string(cap));
        }
    }
}

// addReq merges repeated requests for one resource into a single entry.
void Node::addReq(int res, int count) {
    for (Req& r : reqs) {
        if (r.res == res) {
            r.count += count;
            return;
        }
    }
    Req r;
    r.res = res;
    r.count = count;
    reqs.push_back(r);
}

void Graph::linkDependents() {
    for (size_t i = 0; i < nodes.size(); i++) {
        for (int d : nodes[i].deps) {
            nodes[static_cast<size_t>(d)].dependents.push_back(static_cast<int>(i));
        }
    }
}

std::string Graph::formatCycle(const std::vector<int>& cyc) const {
    std::string out;
    for (int id : cyc) {
        out += nodes[static_cast<size_t>(id)].name + " -> ";
    }
    return out + nodes[static_cast<size_t>(cyc[0])].name;
}

bool containsInt(const std::vector<int>& xs, int v) {
    for (int x : xs) {
        if (x == v) {
            return true;
        }
    }
    return false;
}

// roots lists jobs that depend on nothing, in job-file order.
std::vector<int> Graph::roots() const {
    std::vector<int> out;
    for (size_t i = 0; i < nodes.size(); i++) {
        if (nodes[i].deps.empty()) {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

// leaves lists jobs that no other job depends on, in job-file order.
std::vector<int> Graph::leaves() const {
    std::vector<int> out;
    for (size_t i = 0; i < nodes.size(); i++) {
        if (nodes[i].dependents.empty()) {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

// joinNames renders job ids as a comma separated list.
std::string Graph::joinNames(const std::vector<int>& ids) const {
    std::string out;
    for (size_t i = 0; i < ids.size(); i++) {
        if (i > 0) {
            out += ",";
        }
        out += nodes[static_cast<size_t>(ids[i])].name;
    }
    return out;
}
