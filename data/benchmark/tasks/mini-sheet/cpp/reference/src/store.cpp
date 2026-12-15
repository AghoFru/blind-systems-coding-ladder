#include "store.hpp"

#include <algorithm>

namespace {
bool is_digit(char c) { return c >= '0' && c <= '9'; }
}  // namespace

bool looks_like_ref(std::string_view w) {
    if (w.size() < 2 || w[0] < 'A' || w[0] > 'Z') return false;
    return std::all_of(w.begin() + 1, w.end(), is_digit);
}

std::optional<CellRef> parse_ref(std::string_view w) {
    if (!looks_like_ref(w) || w.size() > 3 || w[1] == '0') return std::nullopt;
    int row = 0;
    for (char c : w.substr(1)) row = row * 10 + (c - '0');
    if (row < 1 || row > kRows) return std::nullopt;
    return CellRef{w[0] - 'A', row - 1};
}

std::optional<Range> make_range(const CellRef& a, const CellRef& b) {
    return Range{{std::min(a.col, b.col), std::min(a.row, b.row)},
                 {std::max(a.col, b.col), std::max(a.row, b.row)}};
}

std::optional<Range> parse_range(std::string_view w) {
    size_t colon = w.find(':');
    if (colon == std::string_view::npos) return std::nullopt;
    auto a = parse_ref(w.substr(0, colon));
    auto b = parse_ref(w.substr(colon + 1));
    if (!a || !b) return std::nullopt;
    return make_range(*a, *b);
}

void Store::put(CellRef ref, Cell cell) {
    cells_[static_cast<size_t>(ref.index())] = std::move(cell);
    ++version_;
}
