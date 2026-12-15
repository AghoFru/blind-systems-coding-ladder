#include "cycle.hpp"

#include "text.hpp"

namespace {

enum Color { kWhite = 0, kGray, kBlack };

class CycleFinder {
public:
    explicit CycleFinder(const Graph& g) : g_(g), color_(g.nodes.size(), kWhite) {}

    std::vector<int> run();

private:
    std::vector<int> sortByName(const std::vector<int>& ids) const;
    bool visit(int id);
    std::vector<int> extract(int start) const;
    std::vector<int> canonical(const std::vector<int>& cyc) const;
    bool rotationLess(const std::vector<int>& cyc, size_t a, size_t b) const;

    const Graph& g_;
    std::vector<int> color_;
    std::vector<int> stack_;
    std::vector<std::vector<int>> order_;
    std::vector<int> result_;
};

// Nodes and their dependencies are visited in name order, and the first back edge
// found closes the reported cycle. The cycle is rotated to its smallest name.
std::vector<int> CycleFinder::run() {
    order_.resize(g_.nodes.size());
    for (size_t i = 0; i < g_.nodes.size(); i++) {
        order_[i] = sortByName(g_.nodes[i].deps);
    }
    for (int id : g_.jobs.sortedIds()) {
        if (color_[static_cast<size_t>(id)] == kWhite && visit(id)) {
            return result_;
        }
    }
    return std::vector<int>();
}

std::vector<int> CycleFinder::sortByName(const std::vector<int>& ids) const {
    std::vector<int> out = ids;
    for (size_t i = 1; i < out.size(); i++) {
        int v = out[i];
        long j = static_cast<long>(i) - 1;
        while (j >= 0 && compareStrings(g_.nodes[static_cast<size_t>(out[static_cast<size_t>(j)])].name,
                                        g_.nodes[static_cast<size_t>(v)].name) > 0) {
            out[static_cast<size_t>(j) + 1] = out[static_cast<size_t>(j)];
            j--;
        }
        out[static_cast<size_t>(j + 1)] = v;
    }
    return out;
}

bool CycleFinder::visit(int id) {
    color_[static_cast<size_t>(id)] = kGray;
    stack_.push_back(id);
    for (int dep : order_[static_cast<size_t>(id)]) {
        int c = color_[static_cast<size_t>(dep)];
        if (c == kGray) {
            result_ = canonical(extract(dep));
            return true;
        }
        if (c == kWhite && visit(dep)) {
            return true;
        }
    }
    stack_.pop_back();
    color_[static_cast<size_t>(id)] = kBlack;
    return false;
}

// extract copies the stack from the first occurrence of start to the top.
std::vector<int> CycleFinder::extract(int start) const {
    size_t pos = 0;
    for (size_t i = 0; i < stack_.size(); i++) {
        if (stack_[i] == start) {
            pos = i;
            break;
        }
    }
    return std::vector<int>(stack_.begin() + static_cast<long>(pos), stack_.end());
}

// canonical returns the lexicographically smallest rotation by job name.
std::vector<int> CycleFinder::canonical(const std::vector<int>& cyc) const {
    size_t best = 0;
    for (size_t r = 1; r < cyc.size(); r++) {
        if (rotationLess(cyc, r, best)) {
            best = r;
        }
    }
    std::vector<int> out(cyc.size());
    for (size_t i = 0; i < cyc.size(); i++) {
        out[i] = cyc[(best + i) % cyc.size()];
    }
    return out;
}

bool CycleFinder::rotationLess(const std::vector<int>& cyc, size_t a, size_t b) const {
    size_t n = cyc.size();
    for (size_t i = 0; i < n; i++) {
        const std::string& x = g_.nodes[static_cast<size_t>(cyc[(a + i) % n])].name;
        const std::string& y = g_.nodes[static_cast<size_t>(cyc[(b + i) % n])].name;
        int c = compareStrings(x, y);
        if (c != 0) {
            return c < 0;
        }
    }
    return false;
}

}  // namespace

std::vector<int> findCycle(const Graph& g) {
    CycleFinder cf(g);
    return cf.run();
}
