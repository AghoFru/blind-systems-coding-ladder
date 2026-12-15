#include "trie.hpp"

#include <algorithm>

namespace {

enum class SegKind { Static, Param, Wild };

struct PatSeg {
    SegKind kind;
    std::string text;
};

std::vector<PatSeg> parse_pattern(const std::string& pattern) {
    std::vector<PatSeg> segs;
    std::size_t start = 0;
    while (start <= pattern.size()) {
        std::size_t at = pattern.find('/', start);
        if (at == std::string::npos) {
            at = pattern.size();
        }
        std::string part = pattern.substr(start, at - start);
        start = at + 1;
        if (part.empty()) {
            continue;
        }
        if (part[0] == ':') {
            segs.push_back({SegKind::Param, part.substr(1)});
        } else if (part[0] == '*') {
            segs.push_back({SegKind::Wild, part.substr(1)});
        } else {
            segs.push_back({SegKind::Static, part});
        }
    }
    return segs;
}

template <typename E>
const E* find_entry(const std::vector<E>& list, const std::string& method) {
    for (const E& e : list) {
        if (e.method == method) {
            return &e;
        }
    }
    return nullptr;
}

}  // namespace

bool Trie::insert(const std::string& method, const std::string& pattern,
                  const std::string& handler) {
    std::vector<PatSeg> segs = parse_pattern(pattern);
    std::vector<std::string> names;
    Node* cur = &root_;
    bool ends_wild = false;
    for (std::size_t i = 0; i < segs.size(); i++) {
        const PatSeg& seg = segs[i];
        if (seg.kind == SegKind::Wild) {
            names.push_back(seg.text);
            ends_wild = true;
            if (i + 1 != segs.size()) {
                return false;
            }
        } else if (seg.kind == SegKind::Param) {
            names.push_back(seg.text);
            if (!cur->param) {
                cur->param = std::make_unique<Node>();
            }
            cur = cur->param.get();
        } else {
            std::unique_ptr<Node>& child = cur->statics[seg.text];
            if (!child) {
                child = std::make_unique<Node>();
            }
            cur = child.get();
        }
    }
    std::vector<Entry>& list = ends_wild ? cur->wild : cur->exact;
    if (find_entry(list, method) != nullptr) {
        return false;
    }
    list.push_back({method, handler, names});
    if (std::find(methods_.begin(), methods_.end(), method) == methods_.end()) {
        methods_.push_back(method);
    }
    return true;
}

std::optional<Match> Trie::find(const Node& node, const std::string& method,
                                const std::vector<std::string>& segs, std::size_t i,
                                std::vector<std::string>& caps) {
    auto build = [&](const Entry& entry, const std::vector<std::string>& values) {
        Match m;
        m.handler = entry.handler;
        for (std::size_t k = 0; k < entry.names.size(); k++) {
            m.params.emplace_back(entry.names[k], values[k]);
        }
        return m;
    };
    if (i == segs.size()) {
        const Entry* e = find_entry(node.exact, method);
        if (e == nullptr) {
            return std::nullopt;
        }
        return build(*e, caps);
    }
    auto child = node.statics.find(segs[i]);
    if (child != node.statics.end()) {
        std::optional<Match> m = find(*child->second, method, segs, i + 1, caps);
        if (m) {
            return m;
        }
    }
    if (node.param) {
        caps.push_back(segs[i]);
        std::optional<Match> m = find(*node.param, method, segs, i + 1, caps);
        caps.pop_back();
        if (m) {
            return m;
        }
    }
    const Entry* e = find_entry(node.wild, method);
    if (e == nullptr) {
        return std::nullopt;
    }
    std::string rest;
    for (std::size_t k = i; k < segs.size(); k++) {
        rest += (k > i ? "/" : "") + segs[k];
    }
    std::vector<std::string> all = caps;
    all.push_back(rest);
    return build(*e, all);
}

std::optional<Match> Trie::lookup(const std::string& method,
                                  const std::vector<std::string>& segs) const {
    std::vector<std::string> caps;
    return find(root_, method, segs, 0, caps);
}

std::vector<std::string> Trie::matching_methods(const std::vector<std::string>& segs) const {
    std::vector<std::string> out;
    for (const std::string& m : methods_) {
        if (lookup(m, segs)) {
            out.push_back(m);
        }
    }
    return out;
}
