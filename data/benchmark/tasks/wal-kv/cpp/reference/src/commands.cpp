#include "commands.hpp"

#include <optional>
#include <string>

namespace {

std::vector<std::string_view> tokenize(std::string_view line) {
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && line[i] == ' ') {
            i++;
        }
        std::size_t start = i;
        while (i < line.size() && line[i] != ' ') {
            i++;
        }
        if (i > start) {
            out.push_back(line.substr(start, i - start));
        }
    }
    return out;
}

// Parses 1 to 9 ASCII digits.
std::optional<std::size_t> parse_number(std::string_view s) {
    if (s.empty() || s.size() > 9) {
        return std::nullopt;
    }
    std::size_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        v = v * 10 + static_cast<std::size_t>(c - '0');
    }
    return v;
}

bool starts_with(const std::string& s, std::string_view prefix) {
    return s.size() >= prefix.size() && std::string_view(s).substr(0, prefix.size()) == prefix;
}

}  // namespace

void Session::cmd_get(std::string_view key, std::ostream& out) const {
    if (auto v = store_.get(key)) {
        out << key << '=' << *v << '\n';
    } else {
        out << key << " not found\n";
    }
}

void Session::cmd_scan(const std::vector<std::string_view>& args, std::ostream& out) const {
    std::string_view prefix = args.empty() ? std::string_view() : args[0];
    bool any = false;
    for (const auto& [k, v] : store_.visible()) {
        if (starts_with(k, prefix)) {
            out << k << '=' << v << '\n';
            any = true;
        }
    }
    if (!any) {
        out << "(none)\n";
    }
}

void Session::cmd_txn(RecType type, std::ostream& out) {
    if (type == RecType::Begin) {
        if (store_.in_txn()) {
            out << "error: transaction already active\n";
            return;
        }
        store_.begin();
    } else {
        if (!store_.in_txn()) {
            out << "error: no active transaction\n";
            return;
        }
        if (type == RecType::Commit) {
            store_.commit();
        } else {
            store_.abort();
        }
    }
    wal_.log_marker(type);
    out << "ok\n";
}

void Session::cmd_crash(std::size_t n, std::ostream& out) {
    wal_.truncate(n);
    wal_.recover(store_);
    out << "recovered keys=" << store_.committed().size() << " size=" << wal_.size() << '\n';
}

void Session::cmd_checkpoint(std::ostream& out) {
    if (store_.in_txn()) {
        out << "error: transaction active\n";
        return;
    }
    wal_.checkpoint(store_);
    out << "ok\n";
}

void Session::run_line(std::string_view line, std::ostream& out) {
    auto tok = tokenize(line);
    if (tok.empty()) {
        return;
    }
    std::string_view name = tok[0];
    std::vector<std::string_view> args(tok.begin() + 1, tok.end());
    std::size_t argc = args.size();
    std::optional<std::size_t> num;
    if (argc == 1 && (name == "crash" || name == "corrupt")) {
        num = parse_number(args[0]);
    }
    bool known = name == "put" || name == "del" || name == "get" || name == "scan" ||
                 name == "logsize" || name == "crash" || name == "begin" || name == "commit" ||
                 name == "abort" || name == "checkpoint" || name == "corrupt";
    if (!known) {
        out << "error: unknown command\n";
    } else if (name == "put" && argc == 2) {
        wal_.log_put(args[0], args[1]);
        store_.put(args[0], args[1]);
        out << "ok\n";
    } else if (name == "del" && argc == 1) {
        wal_.log_del(args[0]);
        store_.del(args[0]);
        out << "ok\n";
    } else if (name == "get" && argc == 1) {
        cmd_get(args[0], out);
    } else if (name == "scan" && argc <= 1) {
        cmd_scan(args, out);
    } else if (name == "logsize" && argc == 0) {
        out << "logsize " << wal_.size() << '\n';
    } else if (name == "begin" && argc == 0) {
        cmd_txn(RecType::Begin, out);
    } else if (name == "commit" && argc == 0) {
        cmd_txn(RecType::Commit, out);
    } else if (name == "abort" && argc == 0) {
        cmd_txn(RecType::Abort, out);
    } else if (name == "checkpoint" && argc == 0) {
        cmd_checkpoint(out);
    } else if (name == "crash" && num) {
        cmd_crash(*num, out);
    } else if (name == "corrupt" && num) {
        out << (wal_.flip(*num) ? "ok\n" : "error: offset out of range\n");
    } else {
        out << "error: bad arguments\n";
    }
}
