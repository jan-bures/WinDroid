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
    // Second independent fixture: three original UIX display settings are
    // present together in the native session and absent in the next boot.
    journal.clear();
    auto uix_record = [&](std::u16string_view name, u32 value) {
        const bool temp = boot_panel::uix_preference(boot_panel::uix_key, name) != 0;
        put(regjournal::kSetValue | (temp ? unsigned(regjournal::kVolatile) : 0u));
        put(4); text(boot_panel::uix_key); text(name); put(4); put(value);
    };
    uix_record(u"Other", 77);
    const auto uix_start = journal.size();
    put(regjournal::kTogether);
    const auto uix_size_at = journal.size();
    put(0); put(0); put(0); put(0);
    uix_record(u"ResolutionOverrideWidth",1080);
    uix_record(u"ResolutionOverrideHeight",2520);
    uix_record(u"PixelsPerViewPixelOverride",300);
    const u32 uix_bytes = journal.size() - uix_start - 20;
    std::memcpy(journal.data() + uix_size_at, &uix_bytes, sizeof uix_bytes);
    for (bool restart : {false,true}) {
        index::Input input{journal.data(),journal.size(),1,restart ? journal.size() : uix_start,0,{},{}};
        const auto built = index::make(input);
        auto get = [&](auto& out,u32 at) {
            assert(at + sizeof out <= built.file.size());
            std::memcpy(&out,built.file.data()+at,sizeof out);
        };
        index::Header header{};
        get(header,0);
        for (bool current : {false,true}) {
            index::Key key{};
            get(key,current ? header.of_session.root : header.lasting.root);
            while (key.kid_count) {
                assert(key.kid_count == 1); get(key,key.kids);
            }
            const bool panel = current && !restart;
            assert(key.value_count == (panel ? 4u : 1u));
            std::vector<u32> actual;
            for (unsigned i=0;i<key.value_count;++i) {
                index::Value value{};
                get(value,key.values + i * sizeof value);
                u32 n; get(n,value.data + 4);
                assert(value.type == 4); actual.push_back(n);
            }
            std::sort(actual.begin(),actual.end());
            assert(actual == (panel ? std::vector<u32>{77,300,1080,2520} : std::vector<u32>{77}));
        }
    }
    // Current candidate supplies only the exact density DWORD. A normal
    // restart must discard it, and other UIX properties remain persistent.
    journal.clear();
    auto density_record = [&](std::u16string_view name,u32 value) {
        const bool temp = boot_panel::uix_temporary(boot_panel::uix_key,name);
        put(regjournal::kSetValue | (temp ? unsigned(regjournal::kVolatile) : 0u));
        put(4); text(boot_panel::uix_key); text(name); put(4); put(value);
    };
    density_record(u"Other",77);
    const auto density_start=journal.size();
    density_record(u"PixelsPerViewPixelOverride",300);
    for (bool restart : {false,true}) {
        index::Input input{journal.data(),journal.size(),1,restart ? journal.size() : density_start,0,{},{}};
        const auto built=index::make(input);
        auto get = [&](auto& out,u32 at) {
            assert(at+sizeof out<=built.file.size());
            std::memcpy(&out,built.file.data()+at,sizeof out);
        };
        index::Header header{};
        get(header,0);
        for (bool current : {false,true}) {
            index::Key key{};
            get(key,current ? header.of_session.root : header.lasting.root);
            while(key.kid_count) { assert(key.kid_count==1); get(key,key.kids); }
            const bool panel=current && !restart;
            assert(key.value_count==(panel ? 2u : 1u));
            std::vector<u32> actual;
            for(unsigned i=0;i<key.value_count;++i) {
                index::Value value{};
                get(value,key.values+i*sizeof value);
                u32 n; get(n,value.data+4);
                assert(value.type==4); actual.push_back(n);
            }
            std::sort(actual.begin(),actual.end());
            assert(actual==(panel ? std::vector<u32>{77,300} : std::vector<u32>{77}));
        }
    }
    // A wide grid overrides the original phone column count only for
    // the selected native session, leaving the owner's saved six intact.
    journal.clear();
    auto tile_record=[&](std::u16string_view name,u32 value,bool trial) {
        const bool temp=trial && boot_panel::tile_preference(boot_panel::tile_key,name);
        put(regjournal::kSetValue | (temp ? unsigned(regjournal::kVolatile) : 0u));
        put(4); text(boot_panel::tile_key); text(name); put(4); put(value);
    };
    tile_record(u"TileColumnSize",6,false);
    const auto tile_start=journal.size();
    tile_record(u"TILECOLUMNSIZE",12,true);
    tile_record(u"Other",77,true);
    for(bool restart:{false,true}) {
        index::Input input{journal.data(),journal.size(),1,restart?journal.size():tile_start,0,{},{}};
        const auto built=index::make(input);
        auto get=[&](auto& out,u32 at) {
            assert(at+sizeof out<=built.file.size());
            std::memcpy(&out,built.file.data()+at,sizeof out);
        };
        index::Header header{};
        get(header,0);
        for(bool current:{false,true}) {
            index::Key key{};
            get(key,current?header.of_session.root:header.lasting.root);
            while(key.kid_count) { assert(key.kid_count==1); get(key,key.kids); }
            assert(key.value_count==2);
            std::vector<u32> actual;
            for(unsigned i=0;i<key.value_count;++i) {
                index::Value value{}; get(value,key.values+i*sizeof value);
                u32 n; get(n,value.data+4); assert(value.type==4); actual.push_back(n);
            }
            std::sort(actual.begin(),actual.end());
            assert(actual==(std::vector<u32>{current&&!restart?12u:6u,77u}));
        }
    }
    // Count outputs and per-user pin changes belong to the unfolded trial,
    // not the saved phone arrangement. Test each exact key independently.
    for (const auto& fixture : std::initializer_list<std::pair<std::u16string_view,std::u16string_view>>{
          {boot_panel::quick_shell_key,boot_panel::quick_shell_name},
          {boot_panel::quick_settings_key,boot_panel::quick_settings_name},
          {u"\\REGISTRY\\USER\\S-1-5-21-1\\Control Panel\\Quick Actions\\Pinned",u"0"}}) {
        journal.clear();
        auto count_record=[&](std::u16string_view key,std::u16string_view name,u32 value,bool trial) {
            const bool temp=trial && (boot_panel::quick_count_preference(key,name) || boot_panel::quick_pin_path(key));
            put(regjournal::kSetValue | (temp ? unsigned(regjournal::kVolatile) : 0u));
            put(4); text(key); text(name); put(4); put(value);
        };
        count_record(fixture.first,fixture.second,5,false);
        const auto start=journal.size();
        count_record(fixture.first,fixture.second,7,true);
        for(bool restart:{false,true}) {
            index::Input input{journal.data(),journal.size(),1,restart?journal.size():start,0,{},{}};
            const auto built=index::make(input);
            auto get=[&](auto& out,u32 at) { assert(at+sizeof out<=built.file.size()); std::memcpy(&out,built.file.data()+at,sizeof out); };
            index::Header header{}; get(header,0);
            for(bool current:{false,true}) {
                index::Key key{}; get(key,current?header.of_session.root:header.lasting.root);
                while(key.kid_count) { assert(key.kid_count==1); get(key,key.kids); }
                assert(key.value_count==1);
                index::Value value{}; get(value,key.values); u32 n; get(n,value.data+4);
                assert(value.type==4 && n==(current&&!restart?7u:5u));
            }
        }
    }
    std::puts("Trial cache, native UIX, wide grid and quick actions remain session-only; unrelated values survive.");
}
