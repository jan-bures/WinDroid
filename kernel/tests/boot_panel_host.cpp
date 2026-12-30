// Actual registry index builder, with an ASCII-only fixture and a fixed clock.
#include "../src/boot_panel.hpp"
#include "../src/registry_index.hpp"
#include <cassert>
#include <cstdio>

namespace pn {
u64 system_time_100ns() { return 1; }
std::u16string upcase(std::u16string s) {
    for (auto& c : s) if (c >= 'a' && c <= 'z') c -= 32;
    return s;
}
}

using namespace pn;

int main() {
    std::vector<u8> journal;
    auto put = [&](u32 n) {
        for (int i = 0; i < 4; ++i) journal.push_back(static_cast<u8>(n >> (8 * i)));
    };
    auto text = [&](std::u16string_view s) {
        put(s.size() * 2);
        for (auto c : s) { journal.push_back(c); journal.push_back(0); }
    };
    auto record = [&](std::u16string_view name, u32 value, bool trial) {
        const bool temporary = trial && boot_panel::temporary(boot_panel::selector, name);
        put(regjournal::kSetValue | (temporary ? unsigned(regjournal::kVolatile) : 0u));
        put(4);
        text(boot_panel::selector);
        text(name);
        put(4);
        put(value);
    };
    record(u"Width",1440,false);
    record(u"Height",2560,false);
    const auto start = journal.size();
    put(regjournal::kTogether);
    const auto size_at = journal.size();
    put(0); put(0); put(0); put(0);
    record(u"WIDTH",1968,true);
    record(u"Height",2184,true);
    const u32 bytes = journal.size() - start - 20;
    std::memcpy(journal.data() + size_at, &bytes, sizeof bytes);
    record(u"Other",77,true);

    for (bool restart : {false,true}) {
        index::Input input{journal.data(),journal.size(),1,restart ? journal.size() : start,0,{},{}};
        const auto built = index::make(input);
        const auto& file = built.file;
        auto get = [&](auto& out, u32 at) {
            assert(at + sizeof out <= file.size());
            std::memcpy(&out,file.data() + at,sizeof out);
        };
        index::Header header{};
        get(header,0);
        assert(header.covers == journal.size() && built.records == 6);
        for (bool current : {false,true}) {
            index::Key key{};
            get(key,current ? header.of_session.root : header.lasting.root);
            while (key.kid_count) {
                assert(key.kid_count == 1);
                get(key,key.kids);
            }
            assert(key.value_count == 3);
            const bool panel = current && !restart;
            const u32 expected[] = {panel ? 1968u : 1440u, panel ? 2184u : 2560u,77u};
            for (unsigned i = 0; i < 3; ++i) {
                index::Value value{};
                get(value,key.values + i * sizeof value);
                u32 n;
                get(n,value.data + 4);
                assert(value.type == 4 && n == expected[i]);
            }
        }
    }
    std::puts("Trial cache visible in current registry only. Stock pair and unrelated write survived restart.");
}
