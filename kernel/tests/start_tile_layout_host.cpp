#include "../src/win32k/start_tile_layout.hpp"
#include <cassert>
#include <limits>
using namespace pn::win32k::start_layout;
int main() {
    // Synthetic phone layout: no stock tile identities or assets.
    const std::vector<Tile> phone{{1,0,0,1,1},{2,0,1,1,1},{3,2,0,2,2},
        {4,4,0,2,2},{5,0,2,2,2},{6,2,2,4,2},{7,0,4,4,2},{8,4,4,2,2},
        {9,0,6,2,2},{10,2,6,2,2},{11,4,6,2,2},{12,0,8,2,2},
        {13,2,8,2,2},{14,4,8,2,2},{15,0,10,2,2},{16,2,10,2,2}};
    const auto before = phone;
    const auto wide = project(phone,6,12);
    assert(wide && wide->size() == phone.size() && phone == before);
    assert(project(phone,6,6) == std::optional<std::vector<Tile>>(phone));
    assert(project(phone,6,12) == wide);
    Rows rows{};
    bool right = false;
    unsigned phone_bottom = 0, wide_bottom = 0;
    for (unsigned i=0; i<phone.size(); ++i) {
        const auto& a=phone[i]; const auto& b=(*wide)[i];
        assert(a.id == b.id && a.width == b.width && a.height == b.height);
        assert(fits(rows,12,b)); place(rows,b);
        right |= b.column >= 6;
        phone_bottom=std::max(phone_bottom,a.row+a.height);
        wide_bottom=std::max(wide_bottom,b.row+b.height);
    }
    assert(right && wide_bottom < phone_bottom);
    auto reversed=phone;
    std::reverse(reversed.begin(),reversed.end());
    auto projected=project(reversed,6,12);
    assert(projected);
    std::reverse(projected->begin(),projected->end());
    assert(*projected == *wide);
    assert(!project({{1,0,0,2,2},{2,1,1,1,1}},6,12));
    assert(!project({{1,0,0,1,1},{1,2,0,1,1}},6,12));
    assert(!project({{1,5,0,2,2}},6,12));
    assert(!project({{1,0,std::numeric_limits<unsigned>::max(),2,2}},6,12));
    assert(!project({{1,0,0,3,3}},6,12));
    assert(!project(phone,6,4));
    assert(!project(phone,6,25));
    assert(project({},6,12)->empty());
    assert(project({{1,0,0,4,4}},6,12)->front().height == 4);
}
