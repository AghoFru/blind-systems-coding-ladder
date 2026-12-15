#include "table.hpp"

namespace {

std::vector<std::string> split_fields(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t i = 0;
    while (i < line.size()) {
        if (line[i] == ' ') {
            i++;
            continue;
        }
        std::size_t end = line.find(' ', i);
        if (end == std::string::npos) {
            end = line.size();
        }
        fields.push_back(line.substr(i, end - i));
        i = end;
    }
    return fields;
}

}  // namespace

std::vector<std::string> load_table(LineReader& reader, Trie& trie) {
    std::vector<std::string> errors;
    int line_no = 0;
    while (std::optional<std::string> line = reader.next_line()) {
        if (*line == "---") {
            break;
        }
        line_no++;
        if (!line->empty() && (*line)[0] == '#') {
            continue;
        }
        std::vector<std::string> f = split_fields(*line);
        if (f.size() != 4 || f[0] != "route") {
            continue;
        }
        if (!trie.insert(f[1], f[2], f[3])) {
            errors.push_back("error: duplicate route " + std::to_string(line_no));
        }
    }
    return errors;
}
