#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace pn::emulator_counter {
// Same substitute as trap.cpp's existing SIGILL emulation of PMCCNTR_EL0.
// A Mac Android emulator can abort in HVF before that SIGILL is delivered.
constexpr std::uint32_t pmccntr = 0xD53B9D00u;
constexpr std::uint32_t cntvct = 0xD53BE040u;
inline std::uint32_t replacement(std::uint32_t insn) {
    return (insn & ~31u) == pmccntr ? cntvct | (insn & 31u) : insn;
}

// Find exact aligned MRS instructions in executable code only. Conservatively
// skip instruction words that are also possible PC-relative literal data,
// rather than altering a word loaded by another instruction as data.
inline std::vector<std::size_t> sites(const std::uint32_t* words, std::size_t count) {
    std::vector<std::size_t> result;
    for (std::size_t i = 0; i < count; ++i)
        if (replacement(words[i]) != words[i]) result.push_back(i);
    if (result.empty()) return result;
    std::vector<bool> literal(count, false);
    for (std::size_t i = 0; i < count; ++i) {
        const auto insn = words[i];
        if ((insn & 0x3B000000u) != 0x18000000u) continue;  // A64 literal load
        auto imm = static_cast<std::int64_t>((insn >> 5) & 0x7FFFFu);
        if (imm & 0x40000) imm -= 0x80000;
        auto target = static_cast<std::int64_t>(i) + imm;
        for (int j = 0; j < 4; ++j)
            if (target + j >= 0 && static_cast<std::uint64_t>(target + j) < count)
                literal[static_cast<std::size_t>(target + j)] = true;
    }
    std::vector<std::size_t> safe;
    for (auto i : result) if (!literal[i]) safe.push_back(i);
    return safe;
}
} // namespace pn::emulator_counter
