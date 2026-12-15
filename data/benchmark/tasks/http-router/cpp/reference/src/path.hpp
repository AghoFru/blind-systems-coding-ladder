#ifndef PATH_HPP
#define PATH_HPP

#include <string>
#include <vector>

// Checks that every '%' starts a valid escape that is not %00.
bool valid_percent(const std::string& path);

// Expands %XX escapes. The input must have passed valid_percent.
std::string decode_segment(const std::string& seg);

// Removes empty and "." segments and resolves ".." on the raw path.
// Returns the normalized path and fills kept with the raw segments.
std::string normalize(const std::string& path, std::vector<std::string>& kept);

#endif
