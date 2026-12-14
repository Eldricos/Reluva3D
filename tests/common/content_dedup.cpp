// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_dedup.h"

#include "common/content_path_checks.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

constexpr uint64_t kMin = 1024;

std::string bytes(char fill, size_t size = 2048) {
    return std::string(size, fill);
}

std::string text(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

bool plain(const std::filesystem::path &path) {
    std::error_code ec;
    return plainContentFile(path, std::filesystem::symlink_status(path, ec));
}

// Any staging file or folder left under `dir`.
bool leftovers(const std::filesystem::path &dir) {
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename().string().starts_with(".rms-stage-") &&
            it->path().filename().string() != ".rms-stage-kept")
            return true;
    return false;
}

// A copy standing in for a clone, on any disk: what the rest does with it is the same.
struct CopyCloner {
    std::vector<std::pair<std::filesystem::path, std::filesystem::path>> calls;
    ContentCloneResult operator()(const std::filesystem::path &from, const std::filesystem::path &to) {
        calls.emplace_back(from, to);
        std::error_code ec;
        return std::filesystem::copy_file(from, to, ec) && !ec ? ContentCloneResult::kCloned
                                                               : ContentCloneResult::kFailed;
    }
};

struct Stores {
    std::filesystem::path a;
    std::filesystem::path b;
    explicit Stores(const std::filesystem::path &tmp) : a(tmp / "a"), b(tmp / "b") {
        writeFile(a / "one" / "same", bytes('x'));
        writeFile(a / "two" / "deep" / "same", bytes('x'));
        writeFile(b / "layer" / "files" / "same", bytes('x'));
        // The same size, other bytes.
        writeFile(b / "other", bytes('y'));
        // Too small to bother with.
        writeFile(a / "one" / "small", bytes('x', 100));
        writeFile(b / "small", bytes('x', 100));
        // A write under way.
        writeFile(a / ".rms-stage-kept" / "same", bytes('x'));
    }
    std::vector<std::filesystem::path> all() const { return {a, b}; }
};

void testShares(const std::filesystem::path &tmp) {
    Stores stores(tmp);
#if !defined(_WIN32)
    // Windows has only a read-only flag, and never clones (so never replaces).
    std::filesystem::permissions(stores.b / "layer" / "files" / "same", std::filesystem::perms::owner_read,
                                 std::filesystem::perm_options::replace);
#endif
    // Neither a link nor a file with two names is touched.
    std::error_code ec;
    std::filesystem::create_symlink(stores.a / "one" / "same", stores.b / "link", ec);
    writeFile(tmp / "outside", bytes('x'));
    std::filesystem::create_hard_link(tmp / "outside", stores.b / "named-twice", ec);
    CopyCloner cloner;
    ContentDedupReport report;
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin, std::ref(cloner))));
    CHECK(report.files == 4);
    CHECK(report.shared == 2 && report.bytes == 2 * 2048 && report.unsupported == 0 && report.problems.empty());
    // The first by name is the one cloned.
    CHECK(cloner.calls.size() == 2);
    for (const auto &[from, to] : cloner.calls)
        CHECK(from == stores.a / "one" / "same" && to.filename().string().starts_with(".rms-stage-"));
    for (const auto &path :
         {stores.a / "one" / "same", stores.a / "two" / "deep" / "same", stores.b / "layer" / "files" / "same"})
        CHECK(text(path) == bytes('x') && plain(path));
    CHECK(text(stores.b / "other") == bytes('y'));
#if !defined(_WIN32)
    // Each keeps its permissions.
    CHECK(std::filesystem::status(stores.b / "layer" / "files" / "same").permissions() ==
          std::filesystem::perms::owner_read);
#endif
    CHECK(!leftovers(tmp) && std::filesystem::exists(stores.a / ".rms-stage-kept" / "same"));
    CHECK(text(tmp / "outside") == bytes('x'));

    // Whatever order the stores come in, the first by name is the one cloned.
    CopyCloner reversed;
    CHECK(succeeded(dedupContentStores({stores.b, stores.a}, report, kMin, std::ref(reversed))));
    CHECK(reversed.calls.size() == 2 && report.shared == 2);
    for (const auto &[from, to] : reversed.calls)
        CHECK(from == stores.a / "one" / "same");
    // Missing stores are nothing to share.
    CHECK(succeeded(dedupContentStores({tmp / "missing"}, report, kMin, std::ref(cloner))) && report.files == 0);
    // Smaller files count from the size given.
    CopyCloner smaller;
    CHECK(succeeded(dedupContentStores(stores.all(), report, 100, std::ref(smaller))));
    CHECK(report.files == 6 && report.shared == 3 && report.bytes == 2 * 2048 + 100);
}

void testUnsupported(const std::filesystem::path &tmp) {
    Stores stores(tmp);
    ContentDedupReport report;
    size_t asked = 0;
    const ContentCloner cant = [&](const std::filesystem::path &, const std::filesystem::path &) {
        ++asked;
        return ContentCloneResult::kUnsupported;
    };
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin, cant)));
    CHECK(asked == 2 && report.shared == 0 && report.bytes == 0 && report.unsupported == 2 && report.problems.empty());
    CHECK(text(stores.a / "two" / "deep" / "same") == bytes('x') && !leftovers(tmp));
}

void testFailures(const std::filesystem::path &tmp) {
    Stores stores(tmp);
    ContentDedupReport report;
    // A clone that isn't the same is thrown away.
    const ContentCloner wrong = [](const std::filesystem::path &, const std::filesystem::path &to) {
        writeFile(to, bytes('z'));
        return ContentCloneResult::kCloned;
    };
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin, wrong)));
    CHECK(report.shared == 0 && report.problems.size() == 2 &&
          report.problems[0].find("isn't the same") != std::string::npos);
    CHECK(text(stores.a / "two" / "deep" / "same") == bytes('x') && !leftovers(tmp));
    // One that fails is told of.
    const ContentCloner failing = [](const std::filesystem::path &, const std::filesystem::path &) {
        return ContentCloneResult::kFailed;
    };
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin, failing)));
    CHECK(report.shared == 0 && report.unsupported == 0 && report.problems.size() == 2);
    // A file written while it was being shared keeps what was written.
    const auto target = stores.a / "two" / "deep" / "same";
    const ContentCloner meanwhile = [&](const std::filesystem::path &from, const std::filesystem::path &to) {
        if (to.parent_path() == target.parent_path())
            writeFile(target, bytes('w'));
        std::error_code ec;
        std::filesystem::copy_file(from, to, ec);
        return ContentCloneResult::kCloned;
    };
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin, meanwhile)));
    CHECK(report.shared == 1 && report.problems.size() == 1 &&
          report.problems[0].find("changed while it was read") != std::string::npos);
    CHECK(text(target) == bytes('w') && !leftovers(tmp));
}

void testRealClones(const std::filesystem::path &tmp) {
    // Here, on whatever disk the tests run on: shared if it can, else told so.
    Stores here(tmp);
    ContentDedupReport report;
    CHECK(succeeded(dedupContentStores(here.all(), report, kMin)));
    CHECK(report.shared + report.unsupported == 2 && report.problems.empty() && !leftovers(tmp));
    CHECK(text(here.b / "layer" / "files" / "same") == bytes('x') && plain(here.b / "layer" / "files" / "same"));
    // A folder on a disk that shares blocks (Btrfs, XFS, APFS), when given.
    const char *dir = std::getenv("RELUVA_TEST_CLONE_DIR");
    if (!dir) {
        std::printf("  (RELUVA_TEST_CLONE_DIR not set: cloning on a disk that can isn't checked)\n");
        return;
    }
    const auto root = std::filesystem::path(dir) / "reluva-dedup-test";
    std::filesystem::remove_all(root);
    Stores stores(root);
    CHECK(cloneContentFile(stores.a / "one" / "same", stores.a / "one" / "same") == ContentCloneResult::kFailed);
    CHECK(succeeded(dedupContentStores(stores.all(), report, kMin)));
    CHECK(report.shared == 2 && report.unsupported == 0 && report.problems.empty());
    const auto clone = stores.b / "layer" / "files" / "same";
    CHECK(text(clone) == bytes('x') && plain(clone) && plain(stores.a / "one" / "same"));
    // Copy-on-write: writing one leaves the other.
    writeFile(clone, bytes('q'));
    CHECK(text(stores.a / "one" / "same") == bytes('x') && text(stores.a / "two" / "deep" / "same") == bytes('x'));
    CHECK(!leftovers(root));
    std::filesystem::remove_all(root);
}

void testManager(const std::filesystem::path &tmp) {
    std::vector<std::string> warnings;
    ContentFixture fixture(tmp);
    const std::string big = bytes('m', 100 * 1024);
    auto zip = [&](const std::string &name, const std::string &extra) {
        const auto path = tmp / "in" / (name + ".zip");
        std::filesystem::create_directories(path.parent_path());
        const auto data = buildZip({{name + "/big.pk3", toBytes(big), {}}, {name + "/" + extra, toBytes(extra), {}}});
        std::ofstream(path, std::ios::binary)
            .write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
        return path;
    };
    std::string one;
    std::string two;
    CHECK(succeeded(fixture.manager.importPackage(zip("one", "a"), one, warnings)));
    CHECK(succeeded(fixture.manager.importPackage(zip("two", "b"), two, warnings)));
    // A player's own folder with the same file is theirs, never touched.
    writeFile(fixture.mods / "alpha" / "big.pk3", big);
    ContentDedupReport report;
    CHECK(succeeded(fixture.manager.shareIdenticalFiles(report)));
    CHECK(report.files == 2 && report.shared + report.unsupported == 1 && report.problems.empty());
    const auto *mod = fixture.manager.findMod(two);
    CHECK(mod && text(mod->record.folder / "big.pk3") == big && plain(mod->record.folder / "big.pk3"));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_dedup", {
                                                                         {"shares", testShares},
                                                                         {"unsupported", testUnsupported},
                                                                         {"failures", testFailures},
                                                                         {"real clones", testRealClones},
                                                                         {"manager", testManager},
                                                                     });
