#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace pn::win32k::start_layout {

// Pure profile projection. The caller supplies actual top-level native tiles,
// with opaque identities and canonical phone positions. A folder is one tile.
// This neither reads nor writes the native tile database.
struct Tile {
    std::uint64_t id;
    unsigned column, row, width, height;
    friend bool operator==(const Tile& a, const Tile& b) {
        return a.id == b.id && a.column == b.column && a.row == b.row &&
               a.width == b.width && a.height == b.height;
    }
};
inline constexpr unsigned kMaximumColumns = 24, kMaximumRows = 4096, kMaximumTiles = 512;
using Rows = std::array<std::uint32_t, kMaximumRows>;

inline bool supported_size(const Tile& t) {
    return (t.width == 1 && t.height == 1) || (t.width == 2 && t.height == 2) ||
           (t.width == 4 && (t.height == 2 || t.height == 4));
}
inline bool fits(const Rows& rows, unsigned columns, const Tile& t) {
    if (columns > kMaximumColumns || !supported_size(t) || t.width > columns ||
        t.column > columns - t.width ||
        t.height > kMaximumRows || t.row > kMaximumRows - t.height) return false;
    const auto mask = ((std::uint32_t{1} << t.width) - 1) << t.column;
    for (unsigned y = t.row; y < t.row + t.height; ++y)
        if (rows[y] & mask) return false;
    return true;
}
inline void place(Rows& rows, const Tile& t) {
    const auto mask = ((std::uint32_t{1} << t.width) - 1) << t.column;
    for (unsigned y = t.row; y < t.row + t.height; ++y) rows[y] |= mask;
}

// Stable row-major, size-preserving placement. Return tiles in input order
// for identity matching. Same-width mode returns canonical coordinates.
// Invalid, overlapping or ambiguous source placements fail without mutation.
inline std::optional<std::vector<Tile>> project(const std::vector<Tile>& source,
                                                unsigned source_columns,
                                                unsigned target_columns) {
    if (source_columns < 4 || target_columns < source_columns ||
        target_columns > kMaximumColumns || source.size() > kMaximumTiles) return std::nullopt;
    Rows occupied{};
    std::vector<unsigned> order;
    order.reserve(source.size());
    for (unsigned i = 0; i < source.size(); ++i) {
        const auto& t = source[i];
        if (!fits(occupied, source_columns, t)) return std::nullopt;
        for (auto j : order) if (source[j].id == t.id) return std::nullopt;
        place(occupied, t);
        order.push_back(i);
    }
    if (source_columns == target_columns) return source;
    std::sort(order.begin(), order.end(), [&](unsigned i, unsigned j) {
        const auto& a = source[i]; const auto& b = source[j];
        return a.row != b.row ? a.row < b.row : a.column < b.column;
    });
    occupied.fill(0);
    auto result = source;
    unsigned next = 0;
    for (auto i : order) {
        auto& t = result[i];
        bool placed = false;
        for (unsigned p = next; p < target_columns * kMaximumRows; ++p) {
            t.column = p % target_columns;
            t.row = p / target_columns;
            if (!fits(occupied, target_columns, t)) continue;
            place(occupied, t);
            next = p + 1;
            placed = true;
            break;
        }
        if (!placed) return std::nullopt;
    }
    return result;
}
} // namespace pn::win32k::start_layout
