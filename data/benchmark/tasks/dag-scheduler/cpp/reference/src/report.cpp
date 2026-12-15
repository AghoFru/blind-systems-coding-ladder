#include "report.hpp"

#include "text.hpp"

int percent(int busy, int total) {
    if (total <= 0) {
        return 0;
    }
    return static_cast<int>((static_cast<long>(busy) * 200 + total) / (2L * total));
}

std::string formatReport(const Graph& g, const Result& r, const CriticalPath& cp,
                         const std::vector<int>& slack) {
    std::string b = "timeline:\n";
    for (const Record& rec : r.records) {
        b += formatRecord(g, rec);
        b += "\n";
    }
    b += "makespan: " + std::to_string(r.makespan) + "\n";
    b += "utilization:\n";
    for (size_t w = 0; w < r.busyTime.size(); w++) {
        b += "w" + std::to_string(w + 1) + ": ";
        b += std::to_string(percent(r.busyTime[w], r.makespan)) + "%\n";
    }
    b += "roots: " + g.joinNames(g.roots()) + "\n";
    b += "leaves: " + g.joinNames(g.leaves()) + "\n";
    b += "resources:\n";
    for (size_t id = 0; id < r.peaks.size(); id++) {
        b += g.resNames.name(static_cast<int>(id)) + ": " + std::to_string(r.peaks[id]) + "/" +
             std::to_string(g.capacity[id]) + "\n";
    }
    b += "waits:\n";
    for (size_t id = 0; id < g.nodes.size(); id++) {
        b += g.nodes[id].name + ": " + std::to_string(r.waits[id]) + "\n";
    }
    b += "slack:\n";
    for (size_t id = 0; id < g.nodes.size(); id++) {
        b += g.nodes[id].name + ": " + std::to_string(slack[id]) + "\n";
    }
    b += formatCritical(g, cp);
    b += "\n";
    return b;
}

std::string formatRecord(const Graph& g, const Record& rec) {
    std::string kind = "start";
    if (rec.kind == RecordKind::Finish) {
        kind = "finish";
    }
    return "t=" + std::to_string(rec.time) + " " + kind + " " +
           g.nodes[static_cast<size_t>(rec.job)].name + " w" + std::to_string(rec.worker + 1);
}

std::string formatCritical(const Graph& g, const CriticalPath& cp) {
    if (cp.jobs.empty()) {
        return "critical path: (none) (length 0)";
    }
    std::vector<std::string> names;
    for (int id : cp.jobs) {
        names.push_back(g.nodes[static_cast<size_t>(id)].name);
    }
    return "critical path: " + joinStrings(names, " -> ") + " (length " +
           std::to_string(cp.length) + ")";
}
