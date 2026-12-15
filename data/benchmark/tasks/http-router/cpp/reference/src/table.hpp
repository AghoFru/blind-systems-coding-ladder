#ifndef TABLE_HPP
#define TABLE_HPP

#include <string>
#include <vector>

#include "request.hpp"
#include "trie.hpp"

// Reads route lines up to the "---" line. Returns the duplicate error lines.
std::vector<std::string> load_table(LineReader& reader, Trie& trie);

#endif
