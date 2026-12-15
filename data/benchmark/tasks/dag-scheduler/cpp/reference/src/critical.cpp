#include "critical.hpp"

#include <algorithm>

#include "text.hpp"

CriticalPath computeCriticalPath(const Graph& g) {
    size_t n = g.nodes.size();
    CriticalPath cp;
    if (n == 0) {
        return cp;
    }
    std::vector<int> best(n, 0);
    std::vector<int> pred(n, -1);
    for (int id : topoOrder(g)) {
        size_t ui = static_cast<size_t>(id);
        const Node& node = g.nodes[ui];
        pred[ui] = -1;
        int base = 0;
        for (int d : node.deps) {
            size_t di = static_cast<size_t>(d);
            if (pred[ui] < 0 || best[di] > base || (best[di] == base && nameLess(g, d, pred[ui]))) {
                base = best[di];
                pred[ui] = d;
            }
        }
        best[ui] = base + node.dur;
    }
    size_t end = 0;
    for (size_t id = 1; id < n; id++) {
        if (best[id] > best[end] ||
            (best[id] == best[end] && nameLess(g, static_cast<int>(id), static_cast<int>(end)))) {
            end = id;
        }
    }
    for (int id = static_cast<int>(end); id >= 0; id = pred[static_cast<size_t>(id)]) {
        cp.jobs.push_back(id);
    }
    std::reverse(cp.jobs.begin(), cp.jobs.end());
    cp.length = best[end];
    return cp;
}

bool nameLess(const Graph& g, int a, int b) {
    return compareStrings(g.nodes[static_cast<size_t>(a)].name,
                          g.nodes[static_cast<size_t>(b)].name) < 0;
}

// topoOrder lists jobs so that every job follows its dependencies.
std::vector<int> topoOrder(const Graph& g) {
    std::vector<int> left(g.nodes.size(), 0);
    std::vector<int> queue;
    for (size_t i = 0; i < g.nodes.size(); i++) {
        left[i] = static_cast<int>(g.nodes[i].deps.size());
        if (left[i] == 0) {
            queue.push_back(static_cast<int>(i));
        }
    }
    for (size_t head = 0; head < queue.size(); head++) {
        for (int d : g.nodes[static_cast<size_t>(queue[head])].dependents) {
            size_t di = static_cast<size_t>(d);
            left[di]--;
            if (left[di] == 0) {
                queue.push_back(d);
            }
        }
    }
    return queue;
}

std::vector<int> computeSlack(const Graph& g) {
    size_t n = g.nodes.size();
    std::vector<int> order = topoOrder(g);
    std::vector<int> earlyFinish(n, 0);
    int project = 0;
    for (int id : order) {
        size_t ui = static_cast<size_t>(id);
        int start = 0;
        for (int d : g.nodes[ui].deps) {
            if (earlyFinish[static_cast<size_t>(d)] > start) {
                start = earlyFinish[static_cast<size_t>(d)];
            }
        }
        earlyFinish[ui] = start + g.nodes[ui].dur;
        if (earlyFinish[ui] > project) {
            project = earlyFinish[ui];
        }
    }
    std::vector<int> lateStart(n, 0);
    std::vector<int> slack(n, 0);
    for (size_t i = order.size(); i > 0; i--) {
        size_t ui = static_cast<size_t>(order[i - 1]);
        int lateFinish = project;
        for (int d : g.nodes[ui].dependents) {
            if (lateStart[static_cast<size_t>(d)] < lateFinish) {
                lateFinish = lateStart[static_cast<size_t>(d)];
            }
        }
        lateStart[ui] = lateFinish - g.nodes[ui].dur;
        slack[ui] = lateStart[ui] - (earlyFinish[ui] - g.nodes[ui].dur);
    }
    return slack;
}
