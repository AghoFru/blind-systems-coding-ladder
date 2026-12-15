#ifndef TRIE_HPP
#define TRIE_HPP

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// A successful lookup: the handler with the captured (name, value) pairs.
struct Match {
    std::string handler;
    std::vector<std::pair<std::string, std::string>> params;
};

class Trie {
public:
    // Adds a route. Returns false when the same method and shape exist already.
    bool insert(const std::string& method, const std::string& pattern, const std::string& handler);
    std::optional<Match> lookup(const std::string& method, const std::vector<std::string>& segs) const;
    // Lists the registered methods that match the segments.
    std::vector<std::string> matching_methods(const std::vector<std::string>& segs) const;

private:
    struct Entry {
        std::string method;
        std::string handler;
        std::vector<std::string> names;
    };
    struct Node {
        std::map<std::string, std::unique_ptr<Node>> statics;
        std::unique_ptr<Node> param;
        std::vector<Entry> exact;  // routes that end at this node
        std::vector<Entry> wild;   // routes with a wildcard as the next segment
    };

    static std::optional<Match> find(const Node& node, const std::string& method,
                                     const std::vector<std::string>& segs, std::size_t i,
                                     std::vector<std::string>& caps);

    Node root_;
    std::vector<std::string> methods_;
};

#endif
