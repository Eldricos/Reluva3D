// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/vcdiff.h"

#include "tests/support/test.h"

#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>

using namespace reluva;

namespace {

std::string integer(uint64_t value) {
    std::string out(1, static_cast<char>(value & 0x7f));
    while (value >>= 7)
        out.insert(out.begin(), static_cast<char>(0x80 | (value & 0x7f)));
    return out;
}

// One window, its instructions given as the default code table's indexes.
struct Window {
    uint8_t indicator = 0;
    uint64_t segmentSize = 0;
    uint64_t segmentPosition = 0;
    uint64_t targetSize = 0;
    uint8_t deltaIndicator = 0;
    std::string data;
    std::string instructions;
    std::string addresses;
    std::optional<uint32_t> adler32;
};

std::string encodeWindow(const Window &window) {
    std::string encoding = integer(window.targetSize) + static_cast<char>(window.deltaIndicator) +
                           integer(window.data.size()) + integer(window.instructions.size()) +
                           integer(window.addresses.size());
    if (window.adler32)
        for (int shift = 24; shift >= 0; shift -= 8)
            encoding += static_cast<char>((*window.adler32 >> shift) & 0xff);
    encoding += window.data + window.instructions + window.addresses;
    std::string out(1, static_cast<char>(window.indicator));
    if (window.indicator & 3)
        out += integer(window.segmentSize) + integer(window.segmentPosition);
    return out + integer(encoding.size()) + encoding;
}

std::string delta(const std::vector<Window> &windows, const std::string &header = std::string(1, '\0')) {
    std::string out = "\xd6\xc3\xc4";
    out += '\0';
    out += header;
    for (const auto &window : windows)
        out += encodeWindow(window);
    return out;
}

// The default code table's indexes (RFC 3284 5.6).
std::string add(uint64_t size) {
    return size >= 1 && size <= 17 ? std::string(1, static_cast<char>(1 + size)) : "\x01" + integer(size);
}
std::string run(uint64_t size) {
    return std::string(1, '\0') + integer(size);
}
std::string copy(uint8_t mode, uint64_t size) {
    const int first = 19 + 16 * mode;
    if (size >= 4 && size <= 18)
        return std::string(1, static_cast<char>(first + size - 3));
    return std::string(1, static_cast<char>(first)) + integer(size);
}

struct Result {
    Error error;
    std::string target;
};

Result patch(const std::string &source, const std::string &delta, const VcdiffLimits &limits = {}) {
    std::istringstream sourceStream(source);
    std::istringstream deltaStream(delta);
    std::stringstream target;
    Result result;
    result.error = applyVcdiff(sourceStream, deltaStream, target, limits);
    result.target = target.str();
    return result;
}

bool fails(const Result &result, const std::string &message) {
    if (!result.error) {
        std::printf("    expected failure: %s\n", message.c_str());
        return false;
    }
    if (result.error.message.find(message) == std::string::npos) {
        std::printf("    got: %s\n    expected: %s\n", result.error.message.c_str(), message.c_str());
        return false;
    }
    return true;
}

const std::string kSource = "0123456789abcdef";

// Every instruction, each address mode, and both kinds of segment.
Window everyInstruction() {
    Window window;
    window.indicator = 1;
    window.segmentSize = 16;
    // "0123", "xyz", "rrrrr", then "abcd" by HERE (here 28, back 18),
    // "4567" by near[0] (0, + 4), "abcd" by same (10's), "cdcdcd" from
    // the target over itself, and ADD 1 + COPY 4 in one index: "!0123".
    window.instructions = copy(0, 4) + add(3) + run(5) + copy(1, 4) + copy(2, 4) + copy(6, 4) + copy(0, 6) +
                          std::string(1, static_cast<char>(163));
    window.data = "xyzr!";
    window.addresses = integer(0) + integer(18) + integer(4) + std::string(1, 10) + integer(38) + integer(0);
    window.targetSize = 35;
    return window;
}

void testInstructions(const std::filesystem::path &) {
    const auto result = patch(kSource, delta({everyInstruction()}));
    CHECK(!result.error && result.target == "0123xyzrrrrrabcd4567abcdcdcdcd!0123");

    // From the target written so far, then without a segment, with its checksum.
    Window fromTarget;
    fromTarget.indicator = 2;
    fromTarget.segmentSize = 4;
    fromTarget.segmentPosition = 12;
    fromTarget.instructions = copy(0, 4) + add(1);
    fromTarget.addresses = integer(0);
    fromTarget.data = ".";
    fromTarget.targetSize = 5;
    Window checked;
    checked.indicator = 4;
    checked.instructions = add(20);
    checked.data = "a twenty-byte ending";
    checked.targetSize = 20;
    checked.adler32 = 0x4f1007a3;
    const auto three = patch(kSource, delta({everyInstruction(), fromTarget, checked}));
    CHECK(!three.error && three.target == result.target + "abcd." + checked.data);

    // Sizes given in the instructions, an empty window, and none at all.
    Window sized;
    sized.instructions = add(40) + run(300);
    sized.data = std::string(40, 'a') + "b";
    sized.targetSize = 340;
    const auto big = patch("", delta({sized, Window{}}));
    CHECK(!big.error && big.target == std::string(40, 'a') + std::string(300, 'b'));
    CHECK(!patch(kSource, delta({})).error && patch(kSource, delta({})).target.empty());
    // An application header is skipped.
    const auto header = patch(kSource, delta({sized}, "\x04" + integer(3) + "app"));
    CHECK(!header.error && header.target == big.target);
}

// Made by xdelta3 (-S none -A) from this text: a source and its changes,
// with the window's Adler-32.
void testXdelta3(const std::filesystem::path &) {
    std::string source;
    for (int i = 0; i < 40; ++i) {
        char line[64];
        std::snprintf(line, sizeof(line), "Line %03d: the quick brown fox jumps over the lazy dog.\n", i);
        source += line;
    }
    std::string target = source;
    for (int i = 0, at = 0; i < 5; ++i) {
        at = static_cast<int>(target.find("fox", at));
        target.replace(at, 3, "cat");
    }
    target.replace(target.find("Line 020"), 8, "LINE TWENTY");
    target += "A new last line.\n";
    const uint8_t kDelta[] = {0xd6, 0xc3, 0xc4, 0x00, 0x00, 0x05, 0x91, 0x18, 0x00, 0x52, 0x91, 0x2c, 0x00, 0x1f,
                              0x1a, 0x0f, 0x80, 0x42, 0xf5, 0x96, 0x63, 0x61, 0x74, 0x33, 0x49, 0x4e, 0x45, 0x20,
                              0x54, 0x57, 0x45, 0x4e, 0x54, 0x59, 0x41, 0x20, 0x6e, 0x65, 0x77, 0x20, 0x6c, 0x61,
                              0x73, 0x74, 0x20, 0x6c, 0x69, 0x6e, 0x65, 0x2e, 0x0a, 0x13, 0x1a, 0x04, 0x13, 0x34,
                              0x23, 0x24, 0x23, 0x13, 0x23, 0x24, 0x02, 0x22, 0x23, 0x24, 0x23, 0x13, 0x32, 0x43,
                              0x86, 0x45, 0x0b, 0x43, 0x88, 0x44, 0x12, 0x00, 0x1d, 0x37, 0x84, 0x26, 0x37, 0x3f,
                              0x37, 0x88, 0x4c, 0x37, 0x81, 0x49, 0x86, 0x4c};
    const std::string bytes(reinterpret_cast<const char *>(kDelta), sizeof(kDelta));
    const auto result = patch(source, bytes);
    CHECK(!result.error && result.target == target);
    // A changed byte of the source makes another target, which its checksum catches.
    std::string changed = source;
    changed[20] = 'X';
    CHECK(fails(patch(changed, bytes), "checksum"));
}

void testRefused(const std::filesystem::path &) {
    const auto good = delta({everyInstruction()});
    CHECK(fails(patch(kSource, "not a delta"), "Not a VCDIFF delta"));
    CHECK(fails(patch(kSource, good.substr(0, 4)), "header is cut short"));
    CHECK(fails(patch(kSource, delta({}, "\x01")), "secondary compression"));
    CHECK(fails(patch(kSource, delta({}, "\x02")), "own code table"));
    CHECK(fails(patch(kSource, delta({}, "\x08")), "unknown indicators"));
    CHECK(fails(patch(kSource, delta({}, "\x04" + integer(70000) + std::string(70000, 'a'))), "application header"));
    // A size of more than 64 bits.
    CHECK(fails(patch(kSource, delta({}) + "\x01" + std::string(10, '\xff') + "\x7f" + std::string(1, '\0')),
                "segment is cut short"));
    for (size_t cut = 6; cut < good.size(); cut += 7)
        CHECK(patch(kSource, good.substr(0, cut)).error);

    auto window = everyInstruction();
    window.indicator = 8;
    CHECK(fails(patch(kSource, delta({window})), "unknown indicators"));
    window.indicator = 3;
    CHECK(fails(patch(kSource, delta({window})), "both source and target"));
    window = everyInstruction();
    window.segmentPosition = 1;
    CHECK(fails(patch(kSource, delta({window})), "outside its file"));
    window = everyInstruction();
    window.indicator = 2;
    CHECK(fails(patch(kSource, delta({window})), "outside its file"));
    window = everyInstruction();
    window.deltaIndicator = 1;
    CHECK(fails(patch(kSource, delta({window})), "secondary compression"));
    window = everyInstruction();
    window.addresses = integer(16) + window.addresses.substr(1);
    CHECK(fails(patch(kSource, delta({window})), "COPY's address"));
    window = everyInstruction();
    window.addresses = integer(0) + integer(29) + window.addresses.substr(2);
    CHECK(fails(patch(kSource, delta({window})), "COPY's address"));
    window = everyInstruction();
    window.data = "xyz";
    CHECK(fails(patch(kSource, delta({window})), "RUN runs past"));
    window.data = "xy";
    CHECK(fails(patch(kSource, delta({window})), "ADD runs past"));
    window = everyInstruction();
    window.data += "?";
    CHECK(fails(patch(kSource, delta({window})), "don't make its target"));
    window = everyInstruction();
    window.targetSize = 36;
    CHECK(fails(patch(kSource, delta({window})), "don't make its target"));
    window.targetSize = 34;
    CHECK(fails(patch(kSource, delta({window})), "more than the window's target"));
    window = everyInstruction();
    window.adler32 = 1;
    window.indicator |= 4;
    CHECK(fails(patch(kSource, delta({window})), "checksum"));
    window = everyInstruction();
    window.instructions += std::string(1, static_cast<char>(19));
    CHECK(fails(patch(kSource, delta({window})), "size is cut short"));
    window = everyInstruction();
    window.instructions = std::string(1, '\x01') + std::string(11, '\xff');
    CHECK(fails(patch(kSource, delta({window})), "size is cut short"));
    // The window's encoding longer than its header and sections.
    const auto encodingSize = good.size() - 9;
    const std::string padded = good.substr(0, 8) + integer(encodingSize + 1) + good.substr(9) + "?";
    CHECK(fails(patch(kSource, padded), "don't fill its encoding"));
}

void testLimits(const std::filesystem::path &) {
    const auto good = delta({everyInstruction(), everyInstruction()});
    VcdiffLimits limits;
    limits.window = 34;
    CHECK(fails(patch(kSource, good, limits), "window is larger"));
    limits = {};
    limits.segment = 15;
    CHECK(fails(patch(kSource, good, limits), "segment is larger"));
    limits = {};
    limits.encoding = 20;
    CHECK(fails(patch(kSource, good, limits), "encoding is larger"));
    limits = {};
    limits.target = 69;
    const auto partial = patch(kSource, good, limits);
    CHECK(fails(partial, "target is larger") && partial.target.size() == 35);
    limits.target = 70;
    CHECK(!patch(kSource, good, limits).error);
}

void testFiles(const std::filesystem::path &tmp) {
    std::ofstream(tmp / "source", std::ios::binary) << kSource;
    std::ofstream(tmp / "delta", std::ios::binary) << delta({everyInstruction()});
    std::ofstream(tmp / "target", std::ios::binary) << "old";
    CHECK(!applyVcdiffFile(tmp / "source", tmp / "delta", tmp / "target"));
    {
        // Closed before the target is replaced: Windows won't remove an open file.
        std::ifstream in(tmp / "target", std::ios::binary);
        std::stringstream read;
        read << in.rdbuf();
        CHECK(read.str() == "0123xyzrrrrrabcd4567abcdcdcdcd!0123");
    }

    // A failure leaves no target behind.
    std::ofstream(tmp / "short", std::ios::binary) << kSource.substr(0, 8);
    CHECK(applyVcdiffFile(tmp / "short", tmp / "delta", tmp / "target"));
    CHECK(!std::filesystem::exists(tmp / "target"));
    CHECK(applyVcdiffFile(tmp / "none", tmp / "delta", tmp / "target"));
    CHECK(applyVcdiffFile(tmp / "source", tmp / "none", tmp / "target"));
    CHECK(applyVcdiffFile(tmp / "source", tmp / "delta", tmp / "missing" / "target"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.vcdiff", {
                                                                  {"instructions", testInstructions},
                                                                  {"xdelta3", testXdelta3},
                                                                  {"refused", testRefused},
                                                                  {"limits", testLimits},
                                                                  {"files", testFiles},
                                                              });
