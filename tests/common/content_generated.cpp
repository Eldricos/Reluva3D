// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_generated.h"

#include "tests/support/content_fixture.h"

#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::test;

namespace {

// Files in a given order, as a container lists them.
class ListArchive : public Archive {
public:
    ListArchive(std::vector<std::pair<std::string, std::string>> files) : _files(std::move(files)) {}
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, bytes] : _files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return find(name) != nullptr; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string *bytes = find(name);
        if (!bytes || *bytes == "unreadable")
            return Error::fail("can't read " + std::string(name));
        out.assign(bytes->begin(), bytes->end());
        return Error::success();
    }
    std::string describe() const override { return "list"; }

private:
    const std::string *find(std::string_view name) const {
        for (const auto &[n, bytes] : _files)
            if (normalizeArchiveName(n) == normalizeArchiveName(name))
                return &bytes;
        return nullptr;
    }
    std::vector<std::pair<std::string, std::string>> _files;
};

std::shared_ptr<const Archive> files(std::vector<std::pair<std::string, std::string>> list) {
    return std::make_shared<ListArchive>(std::move(list));
}

// Each member as "name=bytes;", in order.
Error joined(const std::vector<ContentContainerMember> &members, std::vector<uint8_t> &out) {
    std::string text;
    for (const auto &member : members)
        text += member.name + "=" + std::string(member.bytes.begin(), member.bytes.end()) + ";";
    out.assign(text.begin(), text.end());
    return Error::success();
}

std::string text(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Every file under `dir`, relative.
std::vector<std::string> contents(const std::filesystem::path &dir) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto &e : std::filesystem::recursive_directory_iterator(dir, ec))
        if (!e.is_directory())
            out.push_back(e.path().lexically_relative(dir).generic_string());
    std::sort(out.begin(), out.end());
    return out;
}

ContentContainerRequest request() {
    return {"test/game",
            "1.0",
            "joined",
            "1",
            "Data/pack.bin",
            {{"install", files({{"b", "base b"}, {"a", "base a"}, {"c", "base c"}}), {}},
             {"lower", files({{"A", "lower a"}, {"e", "lower e"}, {"d", "lower d"}, {"b", "lower b"}}), {"b"}},
             {"upper", files({{"e", "upper e"}}), {}}},
            1024};
}

// Which member wins, how it's spelled and where it goes.
void testMembers(const std::filesystem::path &tmp) {
    const auto cache = tmp / "cache";
    std::filesystem::path folder;
    CHECK(succeeded(generateContentContainer(request(), joined, cache, folder)));
    CHECK(folder.parent_path() == cache && folder.filename().string().size() == 64);
    // The container's own order first, then the others' by name; b stays
    // the install's, as the layer that has it hides it.
    CHECK(text(folder / "Data" / "pack.bin") == "b=base b;a=lower a;c=base c;d=lower d;e=upper e;");
    CHECK(contents(cache) == std::vector<std::string>{folder.filename().string() + "/Data/pack.bin"});

    // Hidden in the container itself, a member is a newcomer.
    auto hidden = request();
    hidden.sources[0].hidden = {"b"};
    std::filesystem::path other;
    CHECK(succeeded(generateContentContainer(hidden, joined, cache, other)));
    CHECK(text(other / "Data" / "pack.bin") == "a=lower a;c=base c;d=lower d;e=upper e;");
}

// The key tells configurations apart; a kept copy is reused only as built.
void testCache(const std::filesystem::path &tmp) {
    const auto cache = tmp / "cache";
    std::filesystem::path first;
    CHECK(succeeded(generateContentContainer(request(), joined, cache, first)));
    const auto file = first / "Data" / "pack.bin";
    const auto written = std::filesystem::last_write_time(file);
    std::filesystem::path again;
    CHECK(succeeded(generateContentContainer(request(), joined, cache, again)) && again == first);
    CHECK(std::filesystem::last_write_time(file) == written);

    const auto differs = [&](const ContentContainerRequest &changed) {
        std::filesystem::path folder;
        CHECK(succeeded(generateContentContainer(changed, joined, cache, folder)));
        return folder != first;
    };
    auto r = request();
    r.sources[2].members = files({{"e", "other e"}});
    CHECK(differs(r));
    r = request();
    r.sources[2].origin = "elsewhere";
    CHECK(differs(r));
    r = request();
    r.sources[2].members = files({{"E", "upper e"}});
    // Written as the lowest spells it, so the same container.
    CHECK(!differs(r));
    r = request();
    r.sources[0].members = files({{"B", "base b"}, {"a", "base a"}, {"c", "base c"}});
    CHECK(differs(r));
    for (auto field :
         {&ContentContainerRequest::game, &ContentContainerRequest::release, &ContentContainerRequest::format,
          &ContentContainerRequest::formatVersion, &ContentContainerRequest::name}) {
        r = request();
        r.*field += "2";
        CHECK(differs(r));
    }
    // The same members in another source order.
    r = request();
    std::swap(r.sources[1], r.sources[2]);
    CHECK(differs(r));

    // A damaged copy is built again, in its place.
    std::ofstream(file, std::ios::binary) << "damaged";
    CHECK(succeeded(generateContentContainer(request(), joined, cache, again)) && again == first);
    CHECK(text(file) == "b=base b;a=lower a;c=base c;d=lower d;e=upper e;");
    std::filesystem::remove(file);
    std::filesystem::create_directories(file);
    CHECK(succeeded(generateContentContainer(request(), joined, cache, again)));
    CHECK(text(file) == "b=base b;a=lower a;c=base c;d=lower d;e=upper e;");
#if !defined(_WIN32)
    std::filesystem::remove(file);
    std::ofstream(tmp / "elsewhere", std::ios::binary) << "b=base b;a=lower a;c=base c;d=lower d;e=upper e;";
    std::filesystem::create_symlink(tmp / "elsewhere", file);
    CHECK(succeeded(generateContentContainer(request(), joined, cache, again)));
    CHECK(!std::filesystem::is_symlink(file) && text(tmp / "elsewhere").size() == 48);
#endif
    for (const auto &name : contents(cache))
        CHECK(name.find(".rms-stage-") == std::string::npos);
}

// Nothing is kept, and the folder isn't set, when anything fails.
void testFailures(const std::filesystem::path &tmp) {
    const auto cache = tmp / "cache";
    const std::filesystem::path unset = tmp / "unset";
    const auto fails = [&](const ContentContainerRequest &r, const ContentContainerWriter &write = joined) {
        std::filesystem::path folder = unset;
        const bool failed = static_cast<bool>(generateContentContainer(r, write, cache, folder));
        return failed && folder == unset && contents(cache).empty();
    };
    auto r = request();
    for (const char *name : {"", "../pack.bin", "Data\\pack.bin", "/pack.bin", "c:pack.bin"}) {
        r = request();
        r.name = name;
        CHECK(fails(r));
    }
    r = request();
    r.sources[1].members = nullptr;
    CHECK(fails(r));
    r = request();
    r.sources[1].origin.clear();
    CHECK(fails(r));
    r = request();
    r.sources = {{"install", files({{"a", "x"}}), {"a"}}};
    CHECK(fails(r));
    r.sources.clear();
    std::filesystem::path folder;
    CHECK(generateContentContainer(r, joined, cache, folder).message == "Data/pack.bin would hold nothing");
    r = request();
    r.sources[2].members = files({{"e", "unreadable"}});
    CHECK(fails(r));
    CHECK(fails(request(), {}));
    // The members' bytes are bounded before a writer is given them, however small it makes them.
    r = request();
    r.limit = std::string("base blower abase clower dupper e").size() - 1;
    CHECK(fails(r, [](const std::vector<ContentContainerMember> &, std::vector<uint8_t> &out) {
        out = {'x'};
        return Error::success();
    }));
    CHECK(fails(request(), [](const std::vector<ContentContainerMember> &, std::vector<uint8_t> &) {
        return Error::fail("can't hold that");
    }));
    CHECK(generateContentContainer(request(), joined, {}, folder));

    // The members together, and the container, within the limit.
    const size_t members = std::string("base blower abase clower dupper e").size();
    const size_t container = std::string("b=base b;a=lower a;c=base c;d=lower d;e=upper e;").size();
    r = request();
    r.limit = members - 1;
    CHECK(fails(r));
    r.limit = container - 1;
    CHECK(fails(r));
    r.limit = container;
    CHECK(succeeded(generateContentContainer(r, joined, cache, folder)));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_generated", {
                                                                             {"members", testMembers},
                                                                             {"cache", testCache},
                                                                             {"failures", testFailures},
                                                                         });
