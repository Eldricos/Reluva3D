// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Guest code patches (P6.7): the patch file, applying one, its review and
// approval as a guest modification, and the x86 cache running the patched
// code at once.

#include "common/content_code.h"
#include "common/content_mount.h"
#include "common/content_patch.h"
#include "common/mod_directory_archive.h"
#include "common/sha256.h"
#include "emulation/x86/cpu.h"

#include "tests/support/content_fixture.h"

#include <algorithm>
#include <map>

using namespace reluva;
using namespace reluva::test;

namespace {

std::vector<uint8_t> bytes(std::string_view text) {
    return {text.begin(), text.end()};
}

std::string digest(std::string_view text) {
    Sha256 hash;
    hash.update(text.data(), text.size());
    return hash.hexDigest();
}

const std::string kProgram = "program bytes";

std::string patchText(const std::string &program = digest(kProgram), const std::string &edits = "401000 01 02\n") {
    return "reluva-patch 1\nprogram " + program + "\n" + edits;
}

bool parses(const std::string &text, ContentCodePatch &out) {
    return succeeded(parseContentCodePatch(bytes(text), out));
}

bool refused(const std::string &text) {
    ContentCodePatch out{"unchanged", {}};
    return static_cast<bool>(parseContentCodePatch(bytes(text), out)) && out.program == "unchanged";
}

void testParse(const std::filesystem::path &) {
    ContentCodePatch patch;
    CHECK(parses("# a mod's fix\r\n\r\nreluva-patch 1\r\nprogram " + digest(kProgram) +
                     "  # nfs3.exe\r\n\t43F43F\t15 35\r\n0043f451 a30cd56f0090 A30CD56F0090 # same\n401000 0102 0304",
                 patch));
    CHECK(patch.program == digest(kProgram));
    CHECK((patch.edits == std::vector<ContentPatchEdit>{
                              {0x43f43f, {0x15}, {0x35}},
                              {0x43f451, {0xa3, 0x0c, 0xd5, 0x6f, 0x00, 0x90}, {0xa3, 0x0c, 0xd5, 0x6f, 0x00, 0x90}},
                              {0x401000, {1, 2}, {3, 4}}}));
    // Edits side by side, and the last bytes below 4 GiB.
    CHECK(parses(patchText(digest(kProgram), "1000 0102 0304\n1002 05 06\nffffffff 07 08\n"), patch));
    CHECK(parses(patchText(digest(kProgram), "1000 " + std::string(2 * kContentPatchEditBytes, '1') + " " +
                                                 std::string(2 * kContentPatchEditBytes, '2') + "\n"),
                 patch) &&
          patch.edits[0].after.size() == kContentPatchEditBytes);

    CHECK(refused(""));
    CHECK(parseContentCodePatch({}, patch).message == "A patch starts with \"reluva-patch 1\"");
    CHECK(refused("program " + digest(kProgram) + "\nreluva-patch 1\n401000 01 02\n"));
    CHECK(refused("reluva-patch 2\nprogram " + digest(kProgram) + "\n401000 01 02\n"));
    CHECK(refused("reluva-patch 1 2\nprogram " + digest(kProgram) + "\n401000 01 02\n"));
    CHECK(refused("reluva-patch 1\n401000 01 02\n"));
    CHECK(refused("reluva-patch 1\nprogram " + digest(kProgram) + "\n"));
    CHECK(refused(patchText(digest(kProgram), "program " + digest(kProgram) + "\n401000 01 02\n")));
    std::string upper = digest(kProgram);
    std::transform(upper.begin(), upper.end(), upper.begin(), [](char c) { return char(std::toupper(c)); });
    for (const std::string &program : {upper, digest(kProgram).substr(1), digest(kProgram) + "0",
                                       digest(kProgram) + " x", std::string(63, '0') + "g"})
        CHECK(refused(patchText(program)));
    for (const char *edit :
         {"401000 01\n", "401000 01 02 03\n", "0x401000 01 02\n", "4010000000 01 02\n", "40100g 01 02\n", "-1 01 02\n",
          "401000 1 2\n", "401000 0g 02\n", "401000 01 0g\n", "401000 0102 03\n", "401000 01 0203\n",
          "ffffffff 0102 0304\n", "1000 0102 0304\n1001 05 06\n", "1001 05 06\n1000 0102 0304\n",
          "1000 01 02\n1000 03 04\n", "unknown 01 02\n"})
        CHECK(refused(patchText(digest(kProgram), edit)));
    CHECK(refused(patchText(digest(kProgram), "1000 " + std::string(2 * kContentPatchEditBytes + 2, '1') + " " +
                                                  std::string(2 * kContentPatchEditBytes + 2, '2') + "\n")));
    // The file's size: the largest, and one byte past.
    std::string padded = patchText();
    padded += std::string(kContentPatchFileBytes - padded.size(), '\n');
    CHECK(parses(padded, patch));
    CHECK(refused(padded + "\n"));

    CHECK(contentPatchTarget("nfs3.exe.rpatch") == "nfs3.exe");
    CHECK(contentPatchTarget("Data/NFS3.EXE.RPatch") == "data/nfs3.exe");
    CHECK(contentPatchTarget(".rpatch").empty() && contentPatchTarget("nfs3.exe").empty());
    CHECK(contentPatchTarget("nfs3.rpatch.txt").empty());
}

// Guest memory from 0x1000, as a map.
struct Memory {
    std::map<uint32_t, uint8_t> bytes;
    int writes = 0;
    ContentPatchMemory reach() {
        return {[this](uint32_t address, size_t size, std::vector<uint8_t> &out) {
                    out.clear();
                    for (size_t i = 0; i < size; ++i) {
                        const auto it = bytes.find(address + uint32_t(i));
                        if (it == bytes.end())
                            return false;
                        out.push_back(it->second);
                    }
                    return true;
                },
                [this](uint32_t address, std::span<const uint8_t> data) {
                    ++writes;
                    for (size_t i = 0; i < data.size(); ++i)
                        bytes[address + uint32_t(i)] = data[i];
                }};
    }
};

void testApply(const std::filesystem::path &) {
    ContentCodePatch patch;
    CHECK(parses(patchText(digest(kProgram), "1000 0102 0304\n1010 05 06\n"), patch));
    Memory memory;
    for (uint32_t a = 0x1000; a < 0x1020; ++a)
        memory.bytes[a] = 0;
    memory.bytes[0x1000] = 1;
    memory.bytes[0x1001] = 2;
    memory.bytes[0x1010] = 5;
    const auto before = memory.bytes;
    // Another program, bytes not as the patch expects, or past memory:
    // nothing written.
    CHECK(applyContentCodePatch(patch, digest("another program"), memory.reach()));
    memory.bytes[0x1010] = 7;
    CHECK(applyContentCodePatch(patch, digest(kProgram), memory.reach()));
    memory.bytes[0x1010] = 5;
    auto outside = patch;
    outside.edits.push_back({0x101f, {0, 0}, {1, 1}});
    CHECK(applyContentCodePatch(outside, digest(kProgram), memory.reach()).message ==
          "The patch changes 0x0000101f, outside the program's memory");
    CHECK(memory.writes == 0 && memory.bytes == before);

    CHECK(succeeded(applyContentCodePatch(patch, digest(kProgram), memory.reach())));
    CHECK(memory.bytes[0x1000] == 3 && memory.bytes[0x1001] == 4 && memory.bytes[0x1010] == 6);
    CHECK(memory.writes == 2);
}

// Code already run, cached and made native, patched from a native in the
// middle of a run, runs patched at once.
void testCachedCode(bool cache, bool jit) {
    x86::Cpu cpu(16u << 20);
    cpu.cacheOn = cache;
    cpu.jitOn = jit;
    cpu.setStack(0x100000);
    // 0x3000: mov eax, 1; ret
    const uint8_t function[] = {0xb8, 1, 0, 0, 0, 0xc3};
    std::copy(std::begin(function), std::end(function), cpu.memory().begin() + 0x3000);
    ContentCodePatch patch{digest(kProgram), {{0x3001, {1}, {2}}}};
    Error applied = Error::fail("not run");
    const uint32_t native = cpu.addNative("patch", [&](x86::Cpu &c) {
        applied = applyContentCodePatch(patch, digest(kProgram),
                                        {[&](uint32_t address, size_t size, std::vector<uint8_t> &out) {
                                             out.clear();
                                             for (size_t i = 0; i < size; ++i)
                                                 out.push_back(c.read8(address + uint32_t(i)));
                                             return true;
                                         },
                                         [&](uint32_t address, std::span<const uint8_t> data) {
                                             for (size_t i = 0; i < data.size(); ++i)
                                                 c.write8(address + uint32_t(i), data[i]);
                                         }});
        return 0u;
    });
    // As a native that writes only through write8 tells the cache.
    cpu.setWritesTracked("patch");
    // 0x2000: call 0x3000 (twice, so its code is made); call [native];
    // mov ebx, eax... : eax = f() before, plus f() after.
    // call 0x3000; call 0x3000; mov ebx, eax; mov ecx, native; call ecx;
    // call 0x3000; add eax, ebx; ret
    std::vector<uint8_t> code{0xe8, 0xfb, 0x0f, 0, 0, 0xe8, 0xf6, 0x0f, 0, 0, 0x89, 0xc3, 0xb9};
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(native >> (8 * i)));
    const uint8_t rest[] = {0xff, 0xd1, 0xe8, 0xe8, 0x0f, 0, 0, 0x01, 0xd8, 0xc3};
    code.insert(code.end(), std::begin(rest), std::end(rest));
    std::copy(code.begin(), code.end(), cpu.memory().begin() + 0x2000);
    uint32_t result = 0;
    CHECK(!cpu.call(0x2000, {}, result));
    CHECK(succeeded(applied) && result == 3);
}

/** A program in the install, and a mod "Patching" with a patch to it on top. */
struct PatchFixture : ContentFixture {
    std::string patching;

    explicit PatchFixture(const std::filesystem::path &tmp, const std::string &patch = patchText())
        : ContentFixture(tmp) {
        writeFile(game / "game.exe", kProgram);
        writeFile(mods / "patching" / "reluva.mod.ini", "[mod]\nschema=1\nname=Patching\nversion=2.0\n");
        writeFile(mods / "patching" / "game.exe.rpatch", patch);
        CHECK(succeeded(manager.addModFolder(mods / "patching", patching)));
        CHECK(succeeded(manager.setEnabled(profile, patching, true)));
    }

    std::shared_ptr<const ContentSession> startWithPatches() {
        return start({true, false}, {std::string(kContentPatchCapability)});
    }

    // The session's mods over the install, as an engine mounts them.
    ContentStack stack(const ContentSession &session) const {
        auto base = std::make_unique<ModDirectoryArchive>();
        CHECK(succeeded(base->open(game)));
        ContentStack out;
        CHECK(succeeded(mountLooseContent(session.plan(), std::move(base), out)));
        return out;
    }
};

bool isProgram(std::string_view name) {
    return name == "game.exe" || name == "missing.exe";
}

void testReview(const std::filesystem::path &tmp) {
    PatchFixture fixture(tmp);
    // Not a program the engine runs, and a patch in a folder: left alone.
    writeFile(fixture.mods / "patching" / "other.exe.rpatch", "not looked at");
    writeFile(fixture.mods / "patching" / "data" / "game.exe.rpatch", "not looked at");
    // Nor the install's own: no mod's to review.
    writeFile(fixture.game / "missing.exe.rpatch", patchText());
    const auto session = fixture.startWithPatches();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentPatches(*session, fixture.stack(*session), isProgram, review)));
    CHECK(review.refused().empty() && review.items().size() == 1);
    if (review.items().size() == 1) {
        const auto &item = review.items()[0];
        CHECK(item.localId == fixture.patching && item.mod == "Patching" && item.version == "2.0");
        CHECK(item.name == "game.exe.rpatch" && item.container.empty() && item.digest == digest(patchText()));
        CHECK(item.size == patchText().size() && item.target == "game.exe" && item.targetDigest == digest(kProgram));
    }
    // The patches are one stack's, reviewed once.
    CHECK(reviewContentPatches(*session, fixture.stack(*session), isProgram, review));
    CHECK(review.items().size() == 1);

    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    CHECK(approved.approvedPatches().size() == 1 && approved.hasApprovedCode() && !session->hasApprovedCode());
    if (approved.approvedPatches().size() == 1) {
        const auto &patch = approved.approvedPatches()[0];
        CHECK(patch.mod == "Patching" && patch.name == "game.exe.rpatch" && patch.program == "game.exe");
        CHECK(patch.programDigest == digest(kProgram) && patch.digest == digest(patchText()));
        CHECK((patch.patch.edits == std::vector<ContentPatchEdit>{{0x401000, {1}, {2}}}));
    }
    CHECK(approved.approvedCodeDigests() == std::vector<std::string>{digest(patchText())});
    CHECK(review.items().empty());
}

void testRefused(const std::filesystem::path &tmp) {
    PatchFixture fixture(tmp, "not a patch");
    writeFile(fixture.mods / "beta" / "missing.exe.rpatch", patchText());
    // Made for another program than the install's.
    writeFile(fixture.mods / "alpha" / "game.exe.rpatch", patchText(digest("another program")));
    const auto session = fixture.startWithPatches();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentPatches(*session, fixture.stack(*session), isProgram, review)));
    // The highest mod's patch is the one there: Patching's, which isn't one.
    CHECK(review.items().empty() && review.refused().size() == 2);
    for (const auto &line : review.refused())
        CHECK(line.starts_with("Patching, game.exe.rpatch: ") || line.starts_with("Beta, missing.exe.rpatch: "));

    writeFile(fixture.mods / "patching" / "game.exe.rpatch", patchText(digest("another program")));
    ContentCodeReview other;
    CHECK(succeeded(reviewContentPatches(*session, fixture.stack(*session), isProgram, other)));
    CHECK(other.items().empty() && other.refused().size() == 2);
    CHECK(std::count(other.refused().begin(), other.refused().end(),
                     "Patching, game.exe.rpatch: made for another version of game.exe") == 1);

    // A mod with no version can't have its code reviewed, nor an engine
    // that doesn't apply patches.
    writeFile(fixture.mods / "patching" / "game.exe.rpatch", patchText());
    ContentCodeReview unsupported;
    const auto plain = fixture.start({true, false}, {});
    if (!plain)
        return;
    CHECK(succeeded(reviewContentPatches(*plain, fixture.stack(*plain), isProgram, unsupported)));
    CHECK(unsupported.items().empty() && unsupported.refused().size() == 2);
    // Alpha has no version, so its patch can't be told from a changed copy.
    std::filesystem::remove(fixture.mods / "patching" / "game.exe.rpatch");
    writeFile(fixture.mods / "alpha" / "game.exe.rpatch", patchText());
    ContentCodeReview noVersion;
    CHECK(succeeded(reviewContentPatches(*session, fixture.stack(*session), isProgram, noVersion)));
    CHECK(noVersion.items().empty() && noVersion.refused().size() == 2);
    CHECK(std::count_if(noVersion.refused().begin(), noVersion.refused().end(),
                        [](const std::string &line) { return line.starts_with("Alpha, game.exe.rpatch: "); }) == 1);
}

// The patch or the program changed after the review: nothing approved.
void testChanged(const std::filesystem::path &tmp) {
    for (const bool program : {false, true}) {
        PatchFixture fixture(tmp / (program ? "program" : "patch"));
        const auto session = fixture.startWithPatches();
        if (!session)
            return;
        ContentCodeReview review;
        CHECK(succeeded(reviewContentPatches(*session, fixture.stack(*session), isProgram, review)));
        CHECK(review.items().size() == 1);
        if (program)
            writeFile(fixture.game / "game.exe", "another program");
        else
            writeFile(fixture.mods / "patching" / "game.exe.rpatch", patchText(digest(kProgram), "401000 01 03\n"));
        ContentSession approved;
        CHECK(approveContentCode(review, *session, approved));
        CHECK(approved.approvedPatches().empty());
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.content_patch",
           {
               {"parse", testParse},
               {"apply", testApply},
               {"cached code, interpreted", [](const std::filesystem::path &) { testCachedCode(false, false); }},
               {"cached code, cached", [](const std::filesystem::path &) { testCachedCode(true, false); }},
               {"cached code, native", [](const std::filesystem::path &) { testCachedCode(true, true); }},
               {"review", testReview},
               {"refused", testRefused},
               {"changed", testChanged},
           });
