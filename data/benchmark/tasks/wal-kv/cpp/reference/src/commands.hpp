#pragma once
#include <ostream>
#include <string_view>
#include <vector>

#include "store.hpp"
#include "wal.hpp"

class Session {
public:
    // Runs one command line (no newline) and writes its output lines to out.
    void run_line(std::string_view line, std::ostream& out);

private:
    void cmd_get(std::string_view key, std::ostream& out) const;
    void cmd_scan(const std::vector<std::string_view>& args, std::ostream& out) const;
    void cmd_txn(RecType type, std::ostream& out);
    void cmd_crash(std::size_t n, std::ostream& out);
    void cmd_checkpoint(std::ostream& out);

    Wal wal_;
    Store store_;
};
