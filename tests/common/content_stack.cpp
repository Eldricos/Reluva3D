// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_stack.h"
#include "common/content_write.h"
#include "common/sha256.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>
#include <map>

using namespace reluva;

namespace {

class MemoryArchive : public Archive {
public:
    explicit MemoryArchive(std::map<std::string, std::string> files) : _files(std::move(files)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> names;
        for (const auto &[name, value] : _files)
            names.push_back(name);
        return names;
    }

    bool has(std::string_view name) const override { return _files.count(normalizeArchiveName(name)) != 0; }

    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        auto it = _files.find(normalizeArchiveName(name));
        if (it == _files.end())
            return Error::fail("Missing test resource");
        out.assign(it->second.begin(), it->second.end());
        return Error::success();
    }

    void remove(std::string_view name) { _files.erase(std::string(name)); }
    void insert(const std::string &name) { _files[name] = "new"; }

    std::string describe() const override { return "Synthetic content"; }

private:
    std::map<std::string, std::string> _files;
};

ContentLayer layer(std::string id, std::map<std::string, std::string> files,
                   std::unordered_set<std::string> deletions = {}) {
    return {std::move(id), ContentKind::kCommunityOverlay, std::make_unique<MemoryArchive>(std::move(files)),
            std::move(deletions)};
}

void testCachePublication(const std::filesystem::path &dir) {
    const auto base = std::filesystem::absolute(dir) / "base";
    const auto data = std::filesystem::absolute(dir) / "data";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(data);
    std::ofstream(base / "asset", std::ios::binary) << "abc";
    std::ofstream(base / "unrelated", std::ios::binary) << "old";
    auto archive = std::make_unique<DirectoryArchive>();
    CHECK(!archive->open(base));
    ContentStack stack;
    CHECK(!stack.add({"base", ContentKind::kBase, std::move(archive), {}}));
    const std::vector<ContentCacheInput> inputs{{"source", "asset", "base"}};
    ContentCacheDescriptor descriptor{"target", "release", "adapter", "convert", "1", "image", "", {}};
    CHECK(!stack.resolveCacheDependencies(inputs, {3, 3}, descriptor.dependencies));
    const ContentStorageRoots roots{data, data, data, data};
    const std::vector<ProtectedContentRoot> sources{{base, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), "", "compat", std::string(32, 'b'), false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    const std::vector<uint8_t> bytes{'a', 'b', 'c'};
    const std::string digest = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    std::string key = "unchanged";
    const auto publish = [&](std::string_view expected) {
        return publishDerivedCache(stack, descriptor, inputs, {3, 3}, paths, false, sources, bytes, 3, expected, key);
    };
    CHECK(publish("invalid").state == ContentReplaceState::kRefused);
    CHECK(key == "unchanged");
    CHECK(publish(digest).state == ContentReplaceState::kReplaced);
    const auto published = key;
    const ContentCacheReceipt receipt{key, digest, 3};
    std::vector<uint8_t> encoded;
    CHECK(!encodeContentCacheReceipt(receipt, encoded));
    ContentCacheReceipt decoded;
    CHECK(!decodeContentCacheReceipt(encoded, decoded));
    CHECK(decoded.key == key && decoded.digest == digest && decoded.size == 3);
    auto malformed = encoded;
    malformed.push_back(0);
    CHECK(decodeContentCacheReceipt(malformed, decoded));
    CHECK(decoded.key == key);
    std::vector<uint8_t> verified{42};
    const auto readReceipt = [&](const ContentCacheReceipt &trusted) {
        return readReceiptedCache(stack, descriptor, inputs, {3, 3}, paths, false, sources, 3, trusted, verified);
    };
    CHECK(readReceipt(receipt));
    CHECK(verified == std::vector<uint8_t>{42});
    CHECK(publishCacheReceipt(stack, descriptor, inputs, {3, 3}, paths, false, sources, 3, receipt).state ==
          ContentReplaceState::kReplaced);
    CHECK(!readReceipt(receipt));
    CHECK(verified == bytes);
    auto wrongReceipt = receipt;
    wrongReceipt.digest = std::string(64, '0');
    CHECK(readReceipt(wrongReceipt));
    CHECK(verified == bytes);
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kCache, "receipt-" + key, sources, encoded, malformed,
                             malformed.size())
              .state == ContentReplaceState::kReplaced);
    CHECK(readReceipt(receipt));
    CHECK(verified == bytes);
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kCache, "receipt-" + key, sources, malformed, encoded,
                             malformed.size())
              .state == ContentReplaceState::kReplaced);
    CHECK(!readReceipt(receipt));
    // A fresh stack must independently resolve the same persistent evidence.
    ContentStack reopened;
    auto reopenedArchive = std::make_unique<DirectoryArchive>();
    CHECK(!reopenedArchive->open(base));
    CHECK(!reopened.add({"base", ContentKind::kBase, std::move(reopenedArchive), {}}));
    CHECK(!readReceiptedCache(reopened, descriptor, inputs, {1, 3}, paths, false, sources, 3, receipt, verified));
    CHECK(verified == bytes);
    std::ofstream(base / "unrelated", std::ios::binary) << "new";
    CHECK(!readReceiptedCache(reopened, descriptor, inputs, {3, 3}, paths, false, sources, 3, receipt, verified));
    CHECK(verified == bytes);
    CHECK(readReceiptedCache(reopened, descriptor, inputs, {3, 2}, paths, false, sources, 3, receipt, verified));
    CHECK(verified == bytes);
    auto changedDescriptor = descriptor;
    changedDescriptor.options = "changed";
    CHECK(readReceiptedCache(reopened, changedDescriptor, inputs, {3, 3}, paths, false, sources, 3, receipt, verified));
    changedDescriptor = descriptor;
    changedDescriptor.transformationVersion = "2";
    CHECK(readReceiptedCache(reopened, changedDescriptor, inputs, {3, 3}, paths, false, sources, 3, receipt, verified));
    CHECK(!reopened.add(layer("override", {{"asset", "abc"}})));
    CHECK(readReceiptedCache(reopened, descriptor, inputs, {3, 3}, paths, false, sources, 3, receipt, verified));
    CHECK(verified == bytes);
    auto wrongSize = receipt;
    wrongSize.size = 2;
    CHECK(readReceipt(wrongSize));
    CHECK(verified == bytes);
    CHECK(published.size() == 64);
    CHECK(publish(digest).state != ContentReplaceState::kReplaced);
    CHECK(key == published);
    std::vector<uint8_t> actual;
    CHECK(!readWritableContentFile(paths, false, ContentStoragePurpose::kCache, "derived-" + key, sources, 3, actual));
    CHECK(actual == bytes);
    const auto read = [&](const ContentStack &view, uint64_t limit, std::string_view expected) {
        return readDerivedCache(view, descriptor, inputs, {3, 3}, paths, false, sources, limit, expected, actual);
    };
    actual.clear();
    CHECK(!read(stack, 3, digest));
    CHECK(actual == bytes);
    CHECK(read(stack, 2, digest));
    CHECK(actual == bytes);
    CHECK(read(stack, 3, std::string(64, '0')));
    CHECK(actual == bytes);
    ContentStack disabled;
    CHECK(read(disabled, 3, digest));
    CHECK(actual == bytes);
    const std::vector<uint8_t> tampered{'x', 'y', 'z'};
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kCache, "derived-" + key, sources, bytes, tampered, 3)
              .state == ContentReplaceState::kReplaced);
    CHECK(read(stack, 3, digest));
    CHECK(actual == bytes);
    CHECK(replaceContentFile(paths, false, ContentStoragePurpose::kCache, "derived-" + key, sources, tampered, bytes, 3)
              .state == ContentReplaceState::kReplaced);
    CHECK(!read(stack, 3, digest));
    std::ofstream(base / "asset", std::ios::binary) << "xyz";
    CHECK(read(stack, 3, digest));
    CHECK(actual == bytes);
    CHECK(publish(digest).state == ContentReplaceState::kRefused);
    CHECK(key == published);
    const auto interrupted = publishNewContentFile(paths, false, ContentStoragePurpose::kCache, "interrupted", sources,
                                                   bytes, 3, [] { return true; });
    CHECK(interrupted.state == ContentReplaceState::kStaged);
    CHECK(readWritableContentFile(paths, false, ContentStoragePurpose::kCache, "interrupted", sources, 3, actual));
    CHECK(actual == bytes);
}

void testCacheKey() {
    ContentCacheDescriptor descriptor{
        "target", "release", "adapter", "convert",
        "1",      "image",   "",        {{"source", std::string(64, 'a')}, {"palette", std::string(64, 'b')}}};
    std::string original;
    CHECK(!contentCacheKey(descriptor, original));
    CHECK(original.size() == 64);
    std::string result;
    CHECK(!contentCacheKey(descriptor, result));
    CHECK(result == original);
    auto changed = descriptor;
    changed.options = "option";
    CHECK(!contentCacheKey(changed, result));
    CHECK(result != original);
    changed = descriptor;
    changed.transformationVersion = "2";
    CHECK(!contentCacheKey(changed, result));
    CHECK(result != original);
    changed = descriptor;
    changed.dependencies = {descriptor.dependencies[1], descriptor.dependencies[0]};
    CHECK(!contentCacheKey(changed, result));
    CHECK(result != original);
    changed = descriptor;
    changed.dependencies[0].identity = std::string(64, 'c');
    CHECK(!contentCacheKey(changed, result));
    CHECK(result != original);
    changed = descriptor;
    changed.dependencies[0].identity = "invalid";
    result = original;
    CHECK(contentCacheKey(changed, result));
    CHECK(result == original);
    changed = descriptor;
    changed.target.clear();
    CHECK(contentCacheKey(changed, result));
    CHECK(result == original);
    changed = descriptor;
    changed.dependencies.clear();
    CHECK(contentCacheKey(changed, result));
    CHECK(result == original);
}

void testTransformContract() {
    const std::vector<uint8_t> bytes{'a', 'b', 'c'};
    ContentTransformRequest request{
        {"target", "release", "adapter", "convert", "1", "image", "", {{"source", std::string(64, 'a')}}},
        {{"source", "asset", "base"}},
        {2, 3},
        3,
        3,
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
    CHECK(!validateContentTransformRequest(request));
    auto invalid = request;
    invalid.inputs[0].role = "other";
    CHECK(validateContentTransformRequest(invalid));
    invalid = request;
    invalid.inputs[0].name = "../asset";
    CHECK(validateContentTransformRequest(invalid));
    invalid = request;
    invalid.inputs.clear();
    CHECK(validateContentTransformRequest(invalid));
    invalid = request;
    invalid.inputBudget.perRead = 0;
    CHECK(validateContentTransformRequest(invalid));
    invalid = request;
    invalid.outputLimit = 2;
    CHECK(validateContentTransformRequest(invalid));
    invalid = request;
    invalid.expectedDigest = std::string(64, 'A');
    CHECK(validateContentTransformRequest(invalid));

    ContentTransformOutput output(3);
    CHECK(output.verify(request));
    CHECK(!output.append(std::span(bytes).first(1)));
    CHECK(!output.append(std::span(bytes).subspan(1)));
    CHECK(!output.verify(request));
    CHECK(std::equal(output.bytes().begin(), output.bytes().end(), bytes.begin(), bytes.end()));
    invalid = request;
    invalid.expectedDigest = std::string(64, '0');
    CHECK(output.verify(invalid));
    CHECK(output.append(std::span(bytes).first(1)));
    CHECK(output.append({}));
    CHECK(output.verify(request));
    CHECK(output.bytes().size() == 3);

    ContentTransformOutput oversized(3);
    CHECK(!oversized.append(std::span(bytes).first(1)));
    CHECK(oversized.append(bytes));
    CHECK(oversized.append(std::span(bytes).subspan(1)));
    CHECK(oversized.bytes().size() == 1);

    ContentTransformOutput alias(6);
    CHECK(!alias.append(bytes));
    CHECK(alias.append(alias.bytes()));
    CHECK(alias.bytes().size() == 3);

    auto empty = request;
    empty.outputLimit = 0;
    empty.expectedSize = 0;
    empty.expectedDigest = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    ContentTransformOutput zero(0);
    CHECK(!zero.append({}));
    CHECK(!zero.verify(empty));
    CHECK(zero.append(bytes));
    CHECK(zero.verify(empty));
}

void testShaBoundaries() {
    const std::map<size_t, std::string> vectors{
        {55, "463eb28e72f82e0a96c0a4cc53690c571281131f672aa229e0d45ae59b598b59"},
        {56, "da2ae4d6b36748f2a318f23e7ab1dfdf45acdc9d049bd80e59de82a60895f562"},
        {63, "29af2686fd53374a36b0846694cc342177e428d1647515f078784d69cdb9e488"},
        {64, "fdeab9acf3710362bd2658cdc9a29e8f9c757fcf9811603a8c447cd1d9151108"},
        {65, "4bfd2c8b6f1eec7a2afeb48b934ee4b2694182027e6d0fc075074f2fabb31781"},
        {119, "da18797ed7c3a777f0847f429724a2d8cd5138e6ed2895c3fa1a6d39d18f7ec6"},
        {120, "f52b23db1fbb6ded89ef42a23ce0c8922c45f25c50b568a93bf1c075420bbb7c"},
        {127, "92ca0fa6651ee2f97b884b7246a562fa71250fedefe5ebf270d31c546bfea976"},
        {128, "471fb943aa23c511f6f72f8d1652d9c880cfa392ad80503120547703e56a2be5"},
        {129, "5099c6a56203f9687f7d33f4bfdf576d31dc91f6b695ecea38b2770c87631135"},
    };
    for (const auto &[length, expected] : vectors) {
        std::vector<uint8_t> bytes(length);
        for (size_t i = 0; i < length; ++i)
            bytes[i] = static_cast<uint8_t>(i);
        Sha256 whole;
        whole.update(bytes.data(), bytes.size());
        CHECK(whole.hexDigest() == expected);
        Sha256 incremental;
        for (const auto byte : bytes) {
            incremental.update(&byte, 1);
            static_cast<void>(incremental.hexDigest());
        }
        CHECK(incremental.hexDigest() == expected);
        Sha256 split;
        split.update(bytes.data(), length / 2);
        split.update(bytes.data() + length / 2, length - length / 2);
        CHECK(split.hexDigest() == expected);
    }
}

void testIntegrity(const std::filesystem::path &dir) {
    Sha256 hash;
    CHECK(hash.hexDigest() == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    hash.update("a", 1);
    hash.update("bc", 2);
    CHECK(hash.hexDigest() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    Sha256 longHash;
    const std::string input(1000000, 'a');
    longHash.update(input.data(), input.size());
    CHECK(longHash.hexDigest() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    const auto path = std::filesystem::absolute(dir);
    std::ofstream(path / "asset", std::ios::binary) << "abc";
    auto archive = std::make_unique<DirectoryArchive>();
    CHECK(!archive->open(path));
    ContentStack stack;
    CHECK(!stack.add({"base", ContentKind::kBase, std::move(archive), {}}));
    std::string first;
    CHECK(!stack.integrityFingerprint("cache", {1, 3}, first));
    std::string second;
    CHECK(!stack.integrityFingerprint("cache", {3, 3}, second));
    CHECK(first == second && first.size() == 64);
    CHECK(stack.integrityFingerprint("cache", {3, 2}, second));
    CHECK(first == second);
    CHECK(!stack.integrityFingerprint("other", {3, 3}, second));
    CHECK(first != second);
    std::ofstream(path / "asset", std::ios::binary) << "abd";
    CHECK(!stack.integrityFingerprint("cache", {3, 3}, second));
    CHECK(first != second);
    CHECK(!stack.add(layer("unsupported", {{"asset", "x"}})));
    CHECK(stack.integrityFingerprint("cache", {3, 100}, second));
}

void testIntegrityLayers(const std::filesystem::path &dir) {
    const auto base = std::filesystem::absolute(dir) / "base";
    const auto mod = std::filesystem::absolute(dir) / "mod";
    std::filesystem::create_directories(base);
    std::filesystem::create_directories(mod);
    std::ofstream(base / "asset", std::ios::binary) << "abc";
    std::ofstream(base / "other", std::ios::binary) << "de";
    std::ofstream(mod / "asset", std::ios::binary) << "xyz";
    const auto mount = [](ContentStack &stack, const std::filesystem::path &path, std::string id,
                          std::unordered_set<std::string> deletions = {}) {
        auto archive = std::make_unique<DirectoryArchive>();
        CHECK(!archive->open(path));
        CHECK(!stack.add({std::move(id), ContentKind::kCommunityOverlay, std::move(archive), std::move(deletions)}));
    };
    ContentStack vanilla;
    mount(vanilla, base, "base");
    std::string original;
    CHECK(!vanilla.integrityFingerprint("cache", {2, 5}, original));
    std::string result = original;
    CHECK(vanilla.integrityFingerprint("cache", {2, 4}, result));
    CHECK(result == original);
    ContentStack enabled;
    mount(enabled, base, "base");
    mount(enabled, mod, "mod");
    std::string active;
    CHECK(!enabled.integrityFingerprint("cache", {2, 8}, active));
    CHECK(active != original);
    std::string member;
    CHECK(!enabled.memberIntegrity("", "asset", "cache", {1, 3}, member));
    std::string explicitMember;
    CHECK(!enabled.memberIntegrity("mod", "ASSET", "cache", {3, 3}, explicitMember));
    CHECK(member == explicitMember);
    CHECK(!enabled.memberIntegrity("base", "asset", "cache", {3, 3}, explicitMember));
    CHECK(member != explicitMember);
    CHECK(!enabled.memberIntegrity("mod", "asset", "save", {3, 3}, explicitMember));
    CHECK(member != explicitMember);
    CHECK(enabled.memberIntegrity("mod", "asset", "cache", {3, 2}, member));
    CHECK(enabled.memberIntegrity("missing", "asset", "cache", {3, 3}, member));
    CHECK(enabled.memberIntegrity("mod", "../asset", "cache", {3, 3}, member));
    CHECK(!enabled.memberIntegrity("mod", "asset", "cache", {3, 3}, explicitMember));
    CHECK(member == explicitMember);
    CHECK(enabled.integrityFingerprint("cache", {2, 7}, result));
    CHECK(result == original);
    ContentStack reversed;
    mount(reversed, mod, "mod");
    mount(reversed, base, "base");
    CHECK(!reversed.integrityFingerprint("cache", {2, 8}, result));
    CHECK(result != active);
    ContentStack hidden;
    mount(hidden, base, "base");
    mount(hidden, mod, "mod", {"other"});
    CHECK(!hidden.integrityFingerprint("cache", {2, 8}, result));
    CHECK(result != active);
    CHECK(hidden.memberIntegrity("", "other", "cache", {2, 2}, explicitMember));
    CHECK(!hidden.memberIntegrity("base", "other", "cache", {2, 2}, explicitMember));
    CHECK(!enabled.memberIntegrity("base", "other", "cache", {2, 2}, result));
    CHECK(result == explicitMember);
    std::ofstream(mod / "asset", std::ios::binary) << "uvw";
    CHECK(!vanilla.integrityFingerprint("cache", {2, 5}, result));
    CHECK(result == original);
    CHECK(!enabled.integrityFingerprint("cache", {2, 8}, result));
    CHECK(result != active);
    const auto changed = result;
    std::ofstream(base / "asset", std::ios::binary) << "def";
    CHECK(!enabled.integrityFingerprint("cache", {2, 8}, result));
    CHECK(result != changed);
    CHECK(!enabled.memberIntegrity("mod", "asset", "cache", {3, 3}, result));
    CHECK(result != member);
    const auto changedMember = result;
    const std::vector<ContentCacheInput> inputs{{"source", "asset", "mod"}, {"palette", "other", "base"}};
    std::vector<ContentCacheDependency> dependencies;
    CHECK(!enabled.resolveCacheDependencies(inputs, {1, 5}, dependencies));
    CHECK(dependencies.size() == 2);
    CHECK(dependencies[0].role == "source");
    const auto resolved = dependencies[0].identity;
    std::vector<ContentTransformInput> snapshots;
    CHECK(!enabled.snapshotTransformInputs(inputs, {1, 5}, snapshots));
    CHECK(snapshots.size() == 2);
    if (snapshots.size() == 2 && dependencies.size() == 2) {
        CHECK(snapshots[0].dependency.identity == dependencies[0].identity);
        CHECK(snapshots[1].dependency.identity == dependencies[1].identity);
        CHECK((snapshots[0].bytes == std::vector<uint8_t>{'u', 'v', 'w'}));
        CHECK((snapshots[1].bytes == std::vector<uint8_t>{'d', 'e'}));
    }
    CHECK(enabled.snapshotTransformInputs(inputs, {2, 4}, snapshots));
    CHECK(vanilla.snapshotTransformInputs(inputs, {2, 5}, snapshots));
    CHECK(hidden.snapshotTransformInputs(inputs, {2, 5}, snapshots));
    CHECK(snapshots.size() == 2);
    if (snapshots.size() == 2)
        CHECK(snapshots[0].dependency.identity == resolved);
    CHECK(enabled.resolveCacheDependencies(inputs, {2, 4}, dependencies));
    CHECK(dependencies.size() == 2 && dependencies[0].identity == resolved);
    CHECK(vanilla.resolveCacheDependencies(inputs, {2, 5}, dependencies));
    CHECK(hidden.resolveCacheDependencies(inputs, {2, 5}, dependencies));
    CHECK(enabled.resolveCacheDependencies({{"source", "asset", "base"}}, {3, 3}, dependencies));
    CHECK(enabled.resolveCacheDependencies({{"source", "missing", "mod"}}, {3, 3}, dependencies));
    CHECK(dependencies.size() == 2 && dependencies[0].identity == resolved);
    std::ofstream(base / "other", std::ios::binary) << "fg";
    CHECK(!enabled.memberIntegrity("mod", "asset", "cache", {3, 3}, result));
    CHECK(result == changedMember);
    CHECK(enabled.memberIntegrity("mod", "asset", "", {3, 3}, result));
    CHECK(result == changedMember);
}

void testLayers() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"data/a", "a"}, {"data/b", "b"}})));
    const auto baseSource = stack.source("data/a");
    CHECK(!stack.add(layer("patch", {{"data/a", "p"}}, {"DATA/B"})));
    CHECK(baseSource == "base");
    CHECK(stack.source("DATA\\A") == "patch");
    CHECK(stack.source("data/b").empty());
    CHECK(stack.list() == std::vector<std::string>{"data/a"});
    std::vector<uint8_t> bytes;
    CHECK(!stack.read("data/a", bytes) && bytes == std::vector<uint8_t>{'p'});
    CHECK(stack.read("data/b", bytes));
    CHECK(!stack.add(layer("mod", {{"data/b", "m"}})));
    CHECK(stack.source("data/b") == "mod");
    CHECK(stack.list().size() == 2);
    CHECK(stack.add(layer("mod", {})));
    CHECK(stack.add(layer("bad", {}, {"../data/a"})));
    CHECK(stack.add(layer("bad", {}, {"DATA/A", "data/a"})));
    CHECK(stack.add(layer("bad", {{"data/a", "x"}}, {"DATA/A"})));
    CHECK(stack.source("../data/a").empty());
    CHECK(stack.source("/data/a").empty());
    CHECK(stack.source("data//a").empty());
    CHECK(stack.source("data/a/").empty());
    CHECK(stack.add(layer("device", {{"con.txt", "x"}})));
    CHECK(stack.add(layer("trailing", {{"asset. ", "x"}})));
    CHECK(stack.add(layer("wildcard", {{"asset?", "x"}})));
    CHECK(stack.add(layer("inconsistent", {{"UPPER", "x"}})));
}

void testSnapshot() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"asset", "base"}})));
    auto archive = std::make_unique<MemoryArchive>(std::map<std::string, std::string>{{"asset", "mod"}});
    auto *mutableArchive = archive.get();
    CHECK(!stack.add({"mod", ContentKind::kCommunityOverlay, std::move(archive), {}}));
    mutableArchive->remove("asset");
    mutableArchive->insert("new");
    CHECK(stack.source("asset") == "mod");
    CHECK(stack.source("new").empty());
    CHECK(stack.list() == std::vector<std::string>{"asset"});
    std::vector<uint8_t> bytes{'x'};
    CHECK(stack.read("asset", bytes));
    CHECK(bytes == std::vector<uint8_t>{'x'});
    std::string fingerprint = "unchanged";
    CHECK(stack.fingerprint("test", fingerprint));
    CHECK(fingerprint == "unchanged");
    CHECK(stack.conflicts().size() == 1);
}

void testMetadata() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"reluva.mod.ini", "metadata"}, {"data/reluva.mod.ini", "resource"}})));
    CHECK(!stack.add(layer("mod", {{"reluva.mod.ini", "other"}, {"asset", "content"}})));
    CHECK(!stack.add(layer("whiteout", {}, {"RELUVA.MOD.INI"})));
    CHECK(stack.source("RELUVA.MOD.INI").empty());
    CHECK(stack.source("data/reluva.mod.ini") == "base");
    CHECK((stack.list() == std::vector<std::string>{"asset", "data/reluva.mod.ini"}));
    CHECK(stack.conflicts().empty());
    std::vector<uint8_t> bytes{'x'};
    CHECK(stack.read("reluva.mod.ini", bytes));
    CHECK(bytes == std::vector<uint8_t>{'x'});
    CHECK(!stack.read("DATA/RELUVA.MOD.INI", bytes));
    CHECK(std::string(bytes.begin(), bytes.end()) == "resource");
}

void testManagementNames() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"asset", "base"}, {".rms-stage-a", "stage"}})));
    CHECK(!stack.add(layer("mod",
                           {{"maps/.RMS-STAGE-b/file", "hidden"}, {"maps/one", "mod"}, {".rms-stagex", "ordinary"}},
                           {".rms-stage-c", ".rms-stage-d/"})));
    CHECK((stack.list() == std::vector<std::string>{".rms-stagex", "asset", "maps/one"}));
    CHECK(stack.source(".rms-stage-a").empty() && stack.source("maps/.rms-stage-b/file").empty());
    CHECK(stack.conflicts().empty());
    ContentEntry entry;
    CHECK(stack.attributes(".rms-stage-a", entry));
    CHECK(stack.attributes("maps/.rms-stage-b", entry));
    std::vector<ContentEntry> children;
    CHECK(!stack.listDirectory("maps", children) && children.size() == 1);
    std::vector<ContentHistoryEntry> history;
    CHECK(!stack.history(".rms-stage-a", true, history) && history.empty());
    std::vector<uint8_t> bytes{'x'};
    CHECK(stack.read("maps/.rms-stage-b/file", bytes));
    CHECK(bytes == std::vector<uint8_t>{'x'});
    std::string identity;
    CHECK(stack.memberIntegrity("base", ".rms-stage-a", "test", {4, 16}, identity));
    CHECK(identity.empty());
}

void testDirectoryWhiteouts() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"maps/one", "a"}, {"maps/sub/two", "b"}, {"maps2/one", "c"}})));
    CHECK(stack.add(layer("invalid", {}, {"maps//"})));
    CHECK(stack.add(layer("invalid", {}, {"/"})));
    CHECK(stack.add(layer("invalid", {}, {"maps/", "MAPS/"})));
    CHECK(!stack.add(layer("patch", {{"maps/one", "p"}}, {"MAPS/"})));
    CHECK((stack.list() == std::vector<std::string>{"maps/one", "maps2/one"}));
    CHECK(stack.source("MAPS/ONE") == "patch");
    CHECK(stack.source("maps/sub/two").empty());
    CHECK(stack.source("maps2/one") == "base");
    std::vector<uint8_t> bytes{'x'};
    CHECK(stack.read("maps/sub/two", bytes));
    CHECK(bytes == std::vector<uint8_t>{'x'});
    const auto conflicts = stack.conflicts();
    CHECK(conflicts.size() == 2);
    if (conflicts.size() == 2) {
        CHECK(conflicts[0].layers.size() == 3);
        CHECK(!conflicts[0].layers.back().deleted);
        CHECK(conflicts[1].layers.back().deleted);
    }
    CHECK(stack.add(layer("bad", {{"maps", "file"}})));
    CHECK(!stack.add(layer("replace", {{"maps", "file"}}, {"maps/"})));
    CHECK(stack.source("maps") == "replace");
    CHECK(stack.source("maps/one").empty());
    CHECK(!stack.add(layer("restore", {{"maps/sub/two", "r"}}, {"maps"})));
    CHECK(stack.source("maps/sub/two") == "restore");
    CHECK(stack.source("maps/one").empty());
    CHECK(stack.source("maps").empty());
}

void testVirtualDirectory() {
    ContentStack stack;
    ContentEntry entry;
    std::vector<ContentEntry> children;
    CHECK(!stack.attributes("", entry) && entry.directory && entry.name.empty());
    CHECK(!stack.listDirectory("", children) && children.empty());
    CHECK(!stack.add(layer("base", {{"maps/one", "a"}, {"maps/sub/two", "b"}, {"maps2/one", "c"}})));
    CHECK(!stack.add(layer("patch", {{"maps/one", "p"}, {"lua/script", "s"}}, {"maps/"})));
    CHECK(!stack.attributes("MAPS\\ONE", entry) && !entry.directory && entry.source == "patch");
    CHECK(entry.name == "maps/one");
    CHECK(!stack.attributes("MAPS", entry) && entry.directory && entry.source.empty());
    CHECK(stack.attributes("maps/sub", entry));
    CHECK(entry.name == "maps" && entry.directory);
    CHECK(!stack.listDirectory("", children));
    CHECK(children.size() == 3);
    if (children.size() == 3) {
        CHECK(children[0].name == "lua" && children[0].directory);
        CHECK(children[1].name == "maps" && children[1].directory);
        CHECK(children[2].name == "maps2" && children[2].directory);
    }
    CHECK(!stack.listDirectory("MAPS", children));
    CHECK(children.size() == 1);
    if (children.size() == 1)
        CHECK(children[0].name == "maps/one" && children[0].source == "patch" && !children[0].directory);
    CHECK(stack.listDirectory("maps/one", children));
    CHECK(stack.listDirectory("maps/", children));
    CHECK(stack.listDirectory("../maps", children));
    CHECK(children.size() == 1);
    CHECK(stack.add(layer("bad", {{"maps", "file"}})));
    CHECK(!stack.attributes("maps/one", entry) && entry.source == "patch");
    CHECK(!stack.add(layer("replace", {{"maps", "file"}}, {"maps/"})));
    CHECK(!stack.attributes("maps", entry) && !entry.directory && entry.source == "replace");
    CHECK(stack.attributes("maps/one", entry));
    CHECK(!stack.add(layer("hide", {}, {"maps"})));
    CHECK(stack.attributes("maps", entry));
    CHECK(!stack.listDirectory("", children) && children.size() == 2);
    CHECK(!stack.add(layer("restore", {{"maps/sub/two", "r"}})));
    CHECK(!stack.listDirectory("maps", children) && children.size() == 1);
    if (children.size() == 1)
        CHECK(children[0].name == "maps/sub" && children[0].directory);
}

void testHistory() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"maps/asset", "a"}})));
    CHECK(!stack.add(layer("same", {{"maps/asset", "a"}})));
    CHECK(!stack.add(layer("whiteout", {}, {"maps/"})));
    CHECK(!stack.add(layer("restore", {{"maps/asset", "b"}})));
    auto archive = std::make_unique<MemoryArchive>(std::map<std::string, std::string>{{"maps/asset", "b"}});
    auto *mutableArchive = archive.get();
    CHECK(!stack.add({"unreadable", ContentKind::kCommunityOverlay, std::move(archive), {}}));
    mutableArchive->remove("maps/asset");
    std::vector<ContentHistoryEntry> entries;
    CHECK(!stack.history("MAPS\\ASSET", true, entries));
    CHECK(entries.size() == 5);
    if (entries.size() == 5) {
        CHECK(entries[0].comparison == ContentComparison::kFirst);
        CHECK(entries[1].comparison == ContentComparison::kIdentical);
        CHECK(entries[2].deleted && !entries[2].winning);
        CHECK(entries[3].comparison == ContentComparison::kDifferent);
        CHECK(entries[4].comparison == ContentComparison::kUnavailable);
        CHECK(!entries[4].readError.empty() && entries[4].winning);
    }
    CHECK(stack.source("maps/asset") == "unreadable");
    CHECK(!stack.history("maps/asset", false, entries));
    CHECK(entries.size() == 5);
    for (const auto &entry : entries)
        CHECK(entry.comparison == ContentComparison::kNotCompared && entry.readError.empty());
    CHECK(stack.history("../maps/asset", true, entries));
    CHECK(entries.size() == 5);
    CHECK(!stack.add(layer("later", {{"maps/asset", "b"}})));
    CHECK(!stack.history("maps/asset", true, entries));
    CHECK(entries.size() == 6);
    if (entries.size() == 6)
        CHECK(entries.back().winning && entries.back().comparison == ContentComparison::kUnavailable);
    CHECK(!stack.add(layer("hide", {}, {"maps/asset"})));
    CHECK(!stack.history("maps/asset", true, entries));
    CHECK(entries.size() == 7);
    for (const auto &entry : entries)
        CHECK(!entry.winning);
    CHECK(!stack.history("maps/unknown", false, entries));
    CHECK(entries.size() == 1 && entries.front().deleted);
    CHECK(!stack.history("reluva.mod.ini", true, entries) && entries.empty());
}

void testNamespace() {
    ContentStack stack;
    CHECK(!stack.add(layer("base", {{"data", "file"}, {"maps/one", "map"}})));
    CHECK(stack.add(layer("bad", {{"data/asset", "asset"}})));
    CHECK(stack.source("data") == "base");
    CHECK(stack.source("data/asset").empty());
    CHECK(stack.add(layer("bad", {{"maps", "file"}})));
    CHECK(stack.add(layer("bad", {{"other", "file"}, {"other/child", "child"}})));
    CHECK(!stack.add(layer("replace", {{"data/asset", "asset"}, {"maps", "file"}}, {"data", "maps/one"})));
    CHECK(stack.source("data").empty());
    CHECK(stack.source("data/asset") == "replace");
    CHECK(stack.source("maps") == "replace");
    CHECK(stack.source("maps/one").empty());
    CHECK(stack.list().size() == 2);
    CHECK(stack.add(layer("restore", {{"data", "file"}})));
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.content_stack",
           {
               {"verified cache publication", testCachePublication},
               {"bounded transformation contract", [](const std::filesystem::path &) { testTransformContract(); }},
               {"dependency cache keys", [](const std::filesystem::path &) { testCacheKey(); }},
               {"SHA-256 padding boundaries", [](const std::filesystem::path &) { testShaBoundaries(); }},
               {"SHA-256 bounded integrity", testIntegrity},
               {"SHA-256 ordered layer integrity", testIntegrityLayers},
               {"ordered layers and deletions", [](const std::filesystem::path &) { testLayers(); }},
               {"stable indexed namespace", [](const std::filesystem::path &) { testSnapshot(); }},
               {"reserved root metadata", [](const std::filesystem::path &) { testMetadata(); }},
               {"reserved management names", [](const std::filesystem::path &) { testManagementNames(); }},
               {"directory whiteouts", [](const std::filesystem::path &) { testDirectoryWhiteouts(); }},
               {"virtual directory attributes", [](const std::filesystem::path &) { testVirtualDirectory(); }},
               {"resource contribution history", [](const std::filesystem::path &) { testHistory(); }},
               {"file and directory collisions", [](const std::filesystem::path &) { testNamespace(); }},
           });
