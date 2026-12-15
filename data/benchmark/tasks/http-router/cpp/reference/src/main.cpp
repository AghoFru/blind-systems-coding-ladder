#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include "output.hpp"
#include "path.hpp"
#include "request.hpp"
#include "table.hpp"
#include "trie.hpp"

namespace {

std::string respond(const Trie& routes, const Request& req) {
    if (!req.reason.empty()) {
        return "400 " + req.reason;
    }
    if (!valid_percent(req.path)) {
        return "400 bad percent-encoding";
    }
    std::vector<std::string> segs;
    std::string norm = normalize(req.path, segs);
    if (norm != req.path) {
        return "301 Location: " + norm;
    }
    std::vector<std::string> decoded;
    for (const std::string& s : segs) {
        decoded.push_back(decode_segment(s));
    }
    std::string method = req.method == "HEAD" ? "GET" : req.method;
    if (std::optional<Match> m = routes.lookup(method, decoded)) {
        return format_match(*m);
    }
    std::vector<std::string> allowed = routes.matching_methods(decoded);
    if (allowed.empty()) {
        return "404";
    }
    return format_allow(allowed);
}

}  // namespace

int main() {
    std::string data((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    LineReader reader(data);
    Trie routes;
    std::string out;
    for (const std::string& line : load_table(reader, routes)) {
        out += line + "\n";
    }
    while (std::optional<Request> req = reader.next_request()) {
        out += respond(routes, *req) + "\n";
    }
    std::cout << out;
    return 0;
}
