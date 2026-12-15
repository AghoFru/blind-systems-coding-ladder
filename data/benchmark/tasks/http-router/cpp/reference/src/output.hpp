#ifndef OUTPUT_HPP
#define OUTPUT_HPP

#include <string>
#include <vector>

#include "trie.hpp"

std::string format_match(const Match& m);
std::string format_allow(std::vector<std::string> methods);

#endif
