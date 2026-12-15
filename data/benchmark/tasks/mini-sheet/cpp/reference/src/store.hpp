#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

constexpr int kCols = 26;
constexpr int kRows = 99;
constexpr int kCellCount = kCols * kRows;

struct Expr;  // defined in parser.hpp

struct CellRef {
    int col = 0;  // 0-based
    int row = 0;  // 0-based
    int index() const { return row * kCols + col; }
};

struct Range {
    CellRef lo, hi;  // normalized: lo is top-left, hi is bottom-right
};

// Strict reference: one uppercase letter, row 1..99 without leading zero.
std::optional<CellRef> parse_ref(std::string_view word);
// Shape only: uppercase letter followed by digits. The row may be out of range.
bool looks_like_ref(std::string_view word);
std::optional<Range> make_range(const CellRef& a, const CellRef& b);
// Parses "REF:REF" exactly.
std::optional<Range> parse_range(std::string_view word);

enum class CellKind { Empty, Int, Text, Formula };

struct Cell {
    CellKind kind = CellKind::Empty;
    int64_t num = 0;
    std::string text;
    std::shared_ptr<const Expr> formula;
    std::vector<int> deps;  // cell indexes named by the formula, sorted and unique
};

class Store {
public:
    Store() : cells_(kCellCount) {}
    const Cell& at(int index) const { return cells_[static_cast<size_t>(index)]; }
    void put(CellRef ref, Cell cell);
    void clear(CellRef ref) { put(ref, Cell{}); }
    // Bumped on every change so derived data knows when it is stale.
    uint64_t version() const { return version_; }

private:
    std::vector<Cell> cells_;
    uint64_t version_ = 0;
};
