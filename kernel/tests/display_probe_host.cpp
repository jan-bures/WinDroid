#include "../src/display_probe.hpp"
#include <cassert>
#include <thread>
#include <vector>
int main() {
    assert(pn::display_role(u"C:\\Windows\\System32\\DWM.EXE") == 1);
    assert(pn::display_role(u"siHost.exe") == 2);
    assert(pn::display_role(u"other-dwm.exe") == 0);
    std::atomic<unsigned> budget{8}, accepted{0};
    std::vector<std::thread> workers;
    for (int i = 0; i < 16; ++i)
        workers.emplace_back([&] { if (pn::display_sample(budget)) ++accepted; });
    for (auto& worker : workers) worker.join();
    assert(accepted == 8 && budget == 0 && !pn::display_sample(budget));
}
