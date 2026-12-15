#include "format.hpp"

namespace {
std::string join(const std::vector<std::string>& parts, const std::string& sep) {
  std::string s;
  for (size_t i = 0; i < parts.size(); i++) s += (i ? sep : "") + parts[i];
  return s;
}

// Pads each cell to its column width and joins them with " | ".
std::string formatLine(const std::vector<std::string>& cells, const std::vector<size_t>& widths) {
  std::vector<std::string> padded;
  for (size_t i = 0; i < cells.size(); i++) {
    padded.push_back(cells[i] + std::string(widths[i] - cells[i].size(), ' '));
  }
  std::string s = join(padded, " | ");
  s.erase(s.find_last_not_of(' ') + 1);
  return s;
}
}  // namespace

std::string formatResult(const Result& res) {
  if (!res.isQuery) return res.message;
  std::vector<size_t> widths;
  for (const std::string& name : res.columns) widths.push_back(name.size());
  std::vector<std::vector<std::string>> cells;
  for (const Row& row : res.rows) {
    cells.emplace_back();
    for (size_t c = 0; c < row.size(); c++) {
      cells.back().push_back(row[c].str());
      if (cells.back()[c].size() > widths[c]) widths[c] = cells.back()[c].size();
    }
  }
  std::vector<std::string> lines = {formatLine(res.columns, widths)};
  std::vector<std::string> dashes;
  for (size_t w : widths) dashes.push_back(std::string(w, '-'));
  lines.push_back(join(dashes, "-+-"));
  for (const auto& row : cells) lines.push_back(formatLine(row, widths));
  lines.push_back("(" + std::to_string(res.rows.size()) + (res.rows.size() == 1 ? " row)" : " rows)"));
  return join(lines, "\n");
}
