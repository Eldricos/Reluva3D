// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The saved state's stream (src/common/state.cpp) and the scheduler's
// events through it: each kind of value written and read back by the
// same calls, memory's zeros kept short, a file sealed and refused when
// cut short, changed or of another kind, and events at one cycle put
// back in the order they ran.
//
//   reluva-tests common.unit.saved_state

#include "common/state.h"
#include "emulation/pc/clock.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;

enum class Colour : uint8_t { kRed = 3, kBlue = 200 };

// One of each kind a part holds, synced in one list.
struct Values {
    int8_t small = 0;
    uint16_t word = 0;
    int32_t negative = 0;
    uint64_t large = 0;
    bool flag = false;
    Colour colour = Colour::kRed;
    double real = 0;
    float single = 0;
    std::string text;
    std::array<int16_t, 3> three{};
    std::vector<int32_t> list;
    std::vector<uint8_t> raw;
    std::vector<bool> bits;
    std::map<std::string, int> named;
    std::set<uint16_t> kept;
    std::optional<std::pair<int, std::string>> maybe;
    std::optional<int> none;

    void sync(SavedState &s) {
        s.part("values");
        s.io(small);
        s.io(word);
        s.io(negative);
        s.io(large);
        s.io(flag);
        s.io(colour);
        s.io(real);
        s.io(single);
        s.io(text);
        s.io(three);
        s.io(list);
        s.io(raw);
        s.io(bits);
        s.io(named);
        s.io(kept);
        s.io(maybe);
        s.io(none);
    }
};

void testValues(const std::filesystem::path & /*tmp*/) {
    Values a;
    a.small = -100;
    a.word = 0xbeef;
    a.negative = -123456789;
    a.large = 0xfedcba9876543210u;
    a.flag = true;
    a.colour = Colour::kBlue;
    a.real = -0.0;
    a.single = std::numeric_limits<float>::quiet_NaN();
    a.text = std::string("with a\0zero", 11);
    a.three = {-1, 2, -3};
    a.list = {7, -8, 9};
    a.raw = {1, 0, 255};
    a.bits = {true, false, true, true, false, false, false, false, true};
    a.named = {{"b", 2}, {"a", 1}};
    a.kept = {5, 1, 9};
    a.maybe = std::pair{4, std::string("four")};
    SavedState out = SavedState::saving();
    a.sync(out);
    CHECK(!out.error());
    const std::vector<uint8_t> bytes = out.take();
    // Little-endian, after the part's name: its length, then itself.
    CHECK(bytes.size() > 10 && bytes[0] == 6 && bytes[1] == 0 && bytes[4] == 'v' && bytes[10] == 0x9c);
    CHECK(bytes[11] == 0xef && bytes[12] == 0xbe);

    Values b;
    b.none = 3;
    SavedState in = SavedState::loading(bytes);
    b.sync(in);
    CHECK(!in.error() && in.remaining() == 0);
    CHECK(b.small == a.small && b.word == a.word && b.negative == a.negative && b.large == a.large);
    CHECK(b.flag && b.colour == Colour::kBlue && std::signbit(b.real) && b.real == 0 && std::isnan(b.single));
    CHECK(b.text == a.text && b.three == a.three && b.list == a.list && b.raw == a.raw && b.bits == a.bits);
    CHECK(b.named == a.named && b.kept == a.kept && b.maybe == a.maybe && !b.none);
}

// Cut short, every later read gives nothing and the first failure is kept;
// another part's name, or a list longer than the state, fails as well.
void testShort(const std::filesystem::path & /*tmp*/) {
    Values a;
    a.list = {1, 2, 3};
    a.text = "text";
    SavedState out = SavedState::saving();
    a.sync(out);
    std::vector<uint8_t> bytes = out.take();
    bytes.resize(bytes.size() / 2);
    Values b;
    SavedState in = SavedState::loading(bytes);
    b.sync(in);
    CHECK(in.error() && b.list.empty() && b.named.empty());

    SavedState other = SavedState::saving();
    other.part("another");
    const std::vector<uint8_t> otherBytes = other.take();
    SavedState wrong = SavedState::loading(otherBytes);
    wrong.part("values");
    CHECK(wrong.error());

    // A count of a billion elements, with a few bytes after it.
    const std::vector<uint8_t> huge = {0x00, 0xca, 0x9a, 0x3b, 0, 0, 0, 0, 1, 2, 3};
    SavedState tooLong = SavedState::loading(huge);
    std::vector<uint32_t> list;
    tooLong.io(list);
    CHECK(tooLong.error() && list.empty());
}

// Memory's runs of zeros take a few bytes each; what's between them comes
// back as it was, and the zeros over what the memory held before.
void testMemory(const std::filesystem::path & /*tmp*/) {
    std::vector<uint8_t> memory(1 << 20, 0);
    for (size_t i = 0; i < 4096; ++i)
        memory[0x1000 + i] = uint8_t(i * 7 + 1);
    memory[0x80000] = 0x55;
    memory.back() = 0xaa;
    SavedState out = SavedState::saving();
    out.memory(memory.data(), memory.size());
    const std::vector<uint8_t> bytes = out.take();
    CHECK(!bytes.empty() && bytes.size() < 4096 + 256);
    std::vector<uint8_t> back(memory.size(), 0x33);
    SavedState in = SavedState::loading(bytes);
    in.memory(back.data(), back.size());
    CHECK(!in.error() && in.remaining() == 0 && back == memory);
    // Into memory of another size, it fails.
    std::vector<uint8_t> smaller(memory.size() / 2);
    SavedState wrongSize = SavedState::loading(bytes);
    wrongSize.memory(smaller.data(), smaller.size());
    CHECK(wrongSize.error());
}

// A file: its contents back as they were; refused for another kind or
// version, cut short, or with a byte changed anywhere.
void testSeal(const std::filesystem::path & /*tmp*/) {
    const std::vector<uint8_t> contents = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    const std::vector<uint8_t> file = SavedState::seal("test machine", 3, contents);
    std::span<const uint8_t> back;
    CHECK(!SavedState::unseal(file, "test machine", 3, back));
    CHECK(std::vector<uint8_t>(back.begin(), back.end()) == contents);
    CHECK(SavedState::unseal(file, "other machine", 3, back));
    CHECK(SavedState::unseal(file, "test machine", 4, back));
    for (size_t cut = 0; cut < file.size(); ++cut)
        CHECK(SavedState::unseal(std::span(file).first(cut), "test machine", 3, back));
    for (size_t at = 0; at < file.size(); ++at) {
        std::vector<uint8_t> changed = file;
        changed[at] ^= 0x10;
        CHECK(SavedState::unseal(changed, "test machine", 3, back));
    }
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(SavedState::unseal(longer, "test machine", 3, back));
}

// Two devices' events at one cycle, the second scheduled first: put back
// in the order the devices sync them, they still run in the order they
// were scheduled, at their cycles, and the time and count go on from the
// saved ones.
void testEvents(const std::filesystem::path & /*tmp*/) {
    pc::Scheduler before;
    std::vector<std::string> ran;
    const auto event = [&](const char *name) {
        return [&ran, name](uint64_t at) { ran.push_back(name + std::to_string(at)); };
    };
    pc::Scheduler::Id second = before.schedule(500, event("second@"));
    pc::Scheduler::Id first = before.schedule(500, event("first@"));
    pc::Scheduler::Id done = before.schedule(100, event("done@"));
    pc::Scheduler::Id later = before.schedule(900, event("later@"));
    before.advanceTo(200);
    CHECK(ran.size() == 1 && !before.waiting(done));
    SavedState out = SavedState::saving();
    before.sync(out);
    before.sync(out, first, event("first@"));
    before.sync(out, done, event("done@"));
    before.sync(out, later, event("later@"));
    before.sync(out, second, event("second@"));
    const std::vector<uint8_t> bytes = out.take();

    pc::Scheduler after;
    after.schedule(50, event("stale@")); // a new machine's own, cleared by the load
    pc::Scheduler::Id a;
    pc::Scheduler::Id d;
    pc::Scheduler::Id l;
    pc::Scheduler::Id b;
    SavedState in = SavedState::loading(bytes);
    after.sync(in);
    after.sync(in, a, event("first@"));
    after.sync(in, d, event("done@"));
    after.sync(in, l, event("later@"));
    after.sync(in, b, event("second@"));
    CHECK(!in.error() && in.remaining() == 0);
    CHECK(after.now() == 200 && after.order() == before.order() && a == first && b == second);
    CHECK(!after.waiting(d) && after.waiting(l));
    ran.clear();
    after.advanceTo(1000);
    CHECK(ran == std::vector<std::string>({"second@500", "first@500", "later@900"}));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.saved_state", {
                                                                       {"each kind of value", testValues},
                                                                       {"cut short", testShort},
                                                                       {"memory", testMemory},
                                                                       {"a sealed file", testSeal},
                                                                       {"the scheduler's events", testEvents},
                                                                   });
