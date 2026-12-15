// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mod scripts (P6.8): the header, what each level lets a script do, the
// libraries it hasn't got, the engine's limits, and its kept data.

#include "common/content_code.h"
#include "common/content_script.h"
#include "common/mod_directory_archive.h"
#include "common/zip.h"
#include "common/sha256.h"

#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <map>
#include <memory>
#include <optional>

using namespace reluva;
using namespace reluva::test;

namespace {

std::vector<uint8_t> bytes(std::string_view text) {
    return {text.begin(), text.end()};
}

std::string text(const std::vector<uint8_t> &data) {
    return {data.begin(), data.end()};
}

ContentScriptLimits limits() {
    ContentScriptLimits out;
    out.scriptBytes = 64 * 1024;
    out.memoryBytes = 4 * 1024 * 1024;
    out.steps = 2'000'000;
    out.readBytes = 1024;
    out.readFiles = 8;
    out.writeBytes = 1024;
    out.writeFiles = 4;
    out.options = 4;
    out.storedBytes = 64;
    out.writable = [](std::string_view name) { return !name.ends_with(".exe"); };
    return out;
}

// A game's files, as a script reads them.
struct Files {
    std::map<std::string, std::string> files{
        {"data/cars.txt", "speed=10\n"},
        {"data/track.txt", "laps=3\n"},
        {"readme.txt", "hello"},
        {"reluva.mod.lua", "-- another mod's script"},
    };
    ContentScriptFiles view() const {
        return {[this](const std::string &name, uint64_t limit, std::optional<std::vector<uint8_t>> &out) {
                    const auto it = files.find(name);
                    if (it == files.end()) {
                        out.reset();
                        return Error::success();
                    }
                    if (it->second.size() > limit)
                        return Error::fail("too large");
                    out = bytes(it->second);
                    return Error::success();
                },
                [this](const std::string &folder) {
                    std::vector<std::string> out;
                    for (const auto &[name, data] : files)
                        if (name.starts_with(folder)) {
                            const std::string rest = name.substr(folder.size());
                            const size_t slash = rest.find('/');
                            out.push_back(slash == std::string::npos ? rest : rest.substr(0, slash + 1));
                        }
                    return out;
                }};
    }
};

const std::string kHeader = "-- reluva-script 1\n-- level settings\n";

Error run(const std::string &body, ContentScriptResult &out, ContentScriptLevel level = ContentScriptLevel::kSettings,
          bool start = true, ContentScriptData data = {}, ContentScriptLimits given = limits()) {
    static const Files kFiles;
    const auto view = kFiles.view();
    ContentScriptRun request{level, std::move(given), start ? &view : nullptr, std::move(data)};
    return runContentScript(bytes(kHeader + body), "reluva.mod.lua", request, out);
}

// The script's error, or "" if it ran.
std::string failure(const std::string &body, ContentScriptLevel level = ContentScriptLevel::kSettings,
                    ContentScriptLimits given = limits()) {
    ContentScriptResult out;
    out.problem = "unchanged";
    const Error e = run(body, out, level, true, {}, std::move(given));
    if (e && out.problem != "unchanged")
        return "the result changed";
    return e ? e.message : std::string();
}

void testHeader(const std::filesystem::path &) {
    ContentScriptLevel wants = ContentScriptLevel::kNone;
    CHECK(succeeded(parseContentScriptHeader(bytes("-- reluva-script 1\r\n-- level content\r\nx = 1"), wants)));
    CHECK(wants == ContentScriptLevel::kContent);
    CHECK(succeeded(parseContentScriptHeader(bytes(kHeader), wants)));
    CHECK(wants == ContentScriptLevel::kSettings);
    for (const char *header : {"", "-- reluva-script 2\n-- level content\n", "-- reluva-script 1\n-- level game\n",
                               "-- reluva-script 1\n\n-- level content\n", " -- reluva-script 1\n-- level content\n",
                               "-- reluva-script 1\n-- level none\n"}) {
        wants = ContentScriptLevel::kSettings;
        CHECK(parseContentScriptHeader(bytes(header), wants));
        CHECK(wants == ContentScriptLevel::kSettings);
    }
}

void testBuild(const std::filesystem::path &) {
    ContentScriptResult out;
    CHECK(
        succeeded(run(R"(
local fast = reluva.option{id = "fast", label = "Faster cars", kind = "toggle", default = false}
local laps = reluva.option{id = "laps", kind = "number", default = 3, min = 1, max = 9}
local tyres = reluva.option{id = "tyres", kind = "choice", default = "soft", choices = {"soft", "hard"}}
function build()
    local cars = reluva.read("DATA\\Cars.txt")
    if fast then cars = cars:gsub("speed=10", "speed=20") end
    reluva.write("data/cars.txt", cars)
    reluva.write("Data/Extra/Laps.txt", tostring(laps) .. " " .. tyres)
    print("built", #reluva.list("data"), reluva.exists("data/track.txt"), reluva.exists("data/none.txt"),
          reluva.read("data/none.txt"), reluva.level)
end
)",
                      out, ContentScriptLevel::kSettings, true, {{{"fast", "1"}, {"laps", "5"}, {"tyres", "x"}}, {}})));
    CHECK(text(out.files["data/cars.txt"]) == "speed=20\n");
    CHECK(text(out.files["data/extra/laps.txt"]) == "5 soft");
    CHECK(out.files.size() == 2);
    CHECK(out.log == std::vector<std::string>{"built\t2\ttrue\tfalse\tnil\tsettings"});
    CHECK(out.options.size() == 3);
    CHECK((out.options[0] ==
           ContentScriptOption{"fast", "Faster cars", ContentScriptOption::Kind::kToggle, "0", 0, 0, {}}));
    CHECK(out.options[1].label == "laps" && out.options[1].defaultValue == "3" && out.options[1].max == 9);
    CHECK((out.options[2].choices == std::vector<std::string>{"soft", "hard"}));

    // At the content level the settings are the defaults.
    out = {};
    CHECK(succeeded(run(R"(
local laps = reluva.option{id = "laps", kind = "number", default = 3, min = 1, max = 9}
function check() error("not at this level") end
function build() reluva.write("laps.txt", tostring(laps) .. reluva.level) end
)",
                        out, ContentScriptLevel::kContent, true, {{{"laps", "5"}}, {}})));
    CHECK(text(out.files["laps.txt"]) == "3content");

    // A script's own file, another's, and RMS's are never there.
    CHECK(failure(R"(function build()
        assert(reluva.read("reluva.mod.lua") == nil and not reluva.exists("Reluva.Mod.Lua"))
        assert(reluva.read("reluva.mod.ini") == nil)
        for _, name in ipairs(reluva.list()) do assert(name ~= "reluva.mod.lua") end
        assert(#reluva.list() == 2)
    end)")
              .empty());
}

void testSettings(const std::filesystem::path &) {
    // Showing settings runs the top alone.
    ContentScriptResult out;
    CHECK(succeeded(run(R"(
local laps = reluva.option{id = "laps", kind = "number", default = 3, min = 1, max = 9}
print(laps)
function build() error("not when showing settings") end
)",
                        out, ContentScriptLevel::kSettings, false, {{{"laps", "4"}}, {}})));
    CHECK(out.options.size() == 1 && out.files.empty());
    CHECK(out.log == std::vector<std::string>{"4"});

    // check() stops the start, before build().
    out = {};
    CHECK(succeeded(run(R"(
function check() return "needs the 1.2 patch" end
function build() reluva.write("x.txt", "x") end
)",
                        out)));
    CHECK(out.problem == "needs the 1.2 patch" && out.files.empty());

    // Its kept data.
    out = {};
    CHECK(succeeded(run(R"(
function build()
    local count = tonumber(reluva.stored("runs") or "0") + 1
    reluva.store("runs", tostring(count))
    reluva.store("gone", nil)
end
)",
                        out, ContentScriptLevel::kSettings, true, {{{"laps", "4"}}, {{"runs", "2"}, {"gone", "x"}}})));
    CHECK((out.data == ContentScriptData{{{"laps", "4"}}, {{"runs", "3"}}}));

    CHECK(failure("function build() reluva.store('x', 'y') end", ContentScriptLevel::kContent)
              .find("needs the settings level") != std::string::npos);
    CHECK(failure("function build() reluva.stored('x') end", ContentScriptLevel::kContent)
              .find("needs the settings level") != std::string::npos);
    CHECK(failure("function check() return 1 end").find("check() must give") != std::string::npos);
    CHECK(failure("check = 1").find("check must be a function") != std::string::npos);
    CHECK(failure("function build() reluva.option{id = 'a', kind = 'toggle', default = true} end")
              .find("only at the script's top") != std::string::npos);
    for (const char *bad :
         {"{id = 'A', kind = 'toggle', default = true}", "{id = 'a', kind = 'toggle', default = 1}",
          "{id = 'a', kind = 'slider', default = 1}", "{id = 'a', kind = 'number', default = 0, min = 1, max = 2}",
          "{id = 'a', kind = 'number', default = 1, min = 1}",
          "{id = 'a', kind = 'choice', default = 'c', choices = {'a', 'b'}}",
          "{id = 'a', kind = 'choice', default = 'a', choices = {}}"})
        CHECK(failure(std::string("reluva.option") + bad).find("reluva.option") != std::string::npos);
    CHECK(failure("reluva.option{id = 'a', kind = 'toggle', default = true}\n"
                  "reluva.option{id = 'a', kind = 'toggle', default = true}")
              .find("given twice") != std::string::npos);

    const ContentScriptOption number{"n", "n", ContentScriptOption::Kind::kNumber, "1", 1, 2, {}};
    CHECK(validContentScriptValue(number, "1.5") && !validContentScriptValue(number, "3") &&
          !validContentScriptValue(number, "1.5x") && !validContentScriptValue(number, "nan"));
}

void testSandbox(const std::filesystem::path &) {
    CHECK(failure(R"(
for _, name in ipairs{"io", "os", "require", "package", "debug", "load", "loadfile", "dofile", "collectgarbage"} do
    assert(_G[name] == nil, name)
end
assert(string.dump == nil)
assert(math.random(1000) == (function() math.randomseed(0) return math.random(1000) end)())
assert(not pcall(math.randomseed))
)")
              .empty());
    for (const char *function : {"read('a')", "write('a', 'b')", "list()", "exists('a')", "store('a', 'b')"})
        CHECK(failure(std::string("reluva.") + function).find("only in check() and build()") != std::string::npos);

    // Lua's compiled form is refused.
    ContentScriptResult out;
    const auto request = ContentScriptRun{ContentScriptLevel::kContent, limits(), nullptr, {}};
    const Error compiled = runContentScript(bytes("\x1bLua"), "reluva.mod.lua", request, out);
    CHECK(compiled.message.find("attempt to load a binary chunk") != std::string::npos);
    CHECK(runContentScript(bytes("x = 1"), "reluva.mod.lua", {ContentScriptLevel::kNone, limits(), nullptr, {}}, out));

    // A table is walked the same way every time.
    std::string first;
    for (int i = 0; i < 2; ++i) {
        out = {};
        CHECK(succeeded(run(R"(
local t = {}
for i = 1, 50 do t["k" .. i] = i end
local order = {}
for k in pairs(t) do order[#order + 1] = k end
print(table.concat(order, ","))
)",
                            out)));
        CHECK(out.log.size() == 1);
        if (i == 0 && !out.log.empty())
            first = out.log[0];
    }
    CHECK(!out.log.empty() && out.log[0] == first);
}

void testLimits(const std::filesystem::path &) {
    CHECK(failure("while true do end").find("ran too long") != std::string::npos);
    CHECK(failure("while true do pcall(function() while true do end end) end").find("ran too long") !=
          std::string::npos);
    CHECK(failure("string.find(string.rep('a', 40), string.rep('a*', 20) .. 'b')").find("ran too long") !=
          std::string::npos);
    CHECK(failure("local t = {} for i = 1, 1e7 do t[i] = i end").find("more than 4194304 bytes of memory") !=
          std::string::npos);
    CHECK(failure("local s = string.rep('x', 8 * 1024 * 1024)").find("of memory") != std::string::npos);
    CHECK(failure(R"(
local t = {} for i = 1, 4 do t[i] = coroutine.wrap(function() while true do end end) end t[1]()
)")
              .find("ran too long") != std::string::npos);

    ContentScriptLimits tight = limits();
    tight.readBytes = 12;
    CHECK(failure("function build() reluva.read('data/cars.txt') reluva.read('readme.txt') end",
                  ContentScriptLevel::kContent, tight)
              .find("too large") != std::string::npos);
    CHECK(failure("function build() for i = 1, 9 do reluva.exists('a') end end").find("more than 8 files") !=
          std::string::npos);
    CHECK(failure("function build() for i = 1, 5 do reluva.write(i .. '.txt', '') end end").find("more than 4 files") !=
          std::string::npos);
    CHECK(failure("function build() reluva.write('a', string.rep('x', 1000)) reluva.write('b', string.rep('x', 25)) "
                  "end")
              .find("more than 1024 bytes") != std::string::npos);
    CHECK(failure("function build() reluva.write('a', string.rep('x', 1000)) reluva.write('a', string.rep('x', 1024)) "
                  "end")
              .empty());
    CHECK(failure("function build() reluva.write('game.exe', '') end").find("can't be given") != std::string::npos);
    for (const char *name : {"'reluva.mod.ini'", "'reluva.mod.lua'", "'a/.rms-stage-x'", "'a/'", "''", "'c:x'"})
        CHECK(!failure(std::string("function build() reluva.write(") + name + ", '') end").empty());
    CHECK(failure("function build() reluva.write('a', '') reluva.write('a/b', '') end").find("can't both") !=
          std::string::npos);
    CHECK(failure("for i = 1, 5 do reluva.option{id = 'o' .. i, kind = 'toggle', default = true} end")
              .find("more than 4 settings") != std::string::npos);
    CHECK(failure("function build() reluva.store('a', string.rep('x', 64)) end").find("keeps more than 64") !=
          std::string::npos);
    CHECK(failure("function build() reluva.store('a', string.rep('x', 63)) end").empty());

    ContentScriptResult out;
    tight = limits();
    tight.scriptBytes = 10;
    CHECK(runContentScript(bytes(kHeader), "reluva.mod.lua", {ContentScriptLevel::kContent, tight, nullptr, {}}, out));
    tight = limits();
    tight.memoryBytes = 1024;
    CHECK(runContentScript(bytes(kHeader), "reluva.mod.lua", {ContentScriptLevel::kContent, tight, nullptr, {}}, out));

    // The log keeps its first lines only.
    out = {};
    CHECK(succeeded(run("for i = 1, 300 do print(string.rep('x', 600)) end", out)));
    CHECK(out.log.size() == 201 && out.log[0].size() == 500 && out.log.back() == "(more left out)");
}

void testData(const std::filesystem::path &dir) {
    const auto file = contentScriptDataPath(dir, "0123456789abcdef0123456789abcdef");
    CHECK(file == dir / "scripts" / "0123456789abcdef0123456789abcdef.txt");
    ContentScriptData data{{{"laps", "5"}}, {{"note", std::string("a\nb\0c", 5)}, {"empty", ""}}};
    ContentScriptData read{{{"x", "y"}}, {}};
    CHECK(succeeded(loadContentScriptData(file, 4096, read)));
    CHECK(read == ContentScriptData{});
    CHECK(succeeded(saveContentScriptData(file, data)));
    CHECK(succeeded(loadContentScriptData(file, 4096, read)));
    CHECK(read == data);
    CHECK(loadContentScriptData(file, 10, read));
    for (const char *bad :
         {"", "reluva-script-data 2\n", "reluva-script-data 1\nsetting a 6\n", "reluva-script-data 1\nother a 61\n",
          "reluva-script-data 1\nsetting A 61\n", "reluva-script-data 1\nsetting a 61\nsetting a 62\n",
          "reluva-script-data 1\nsetting a\n", "reluva-script-data 1"}) {
        writeFile(file, bad);
        read = data;
        CHECK(loadContentScriptData(file, 4096, read));
        CHECK(read == data);
    }
}

std::string digest(std::string_view data) {
    Sha256 hash;
    hash.update(data.data(), data.size());
    return hash.hexDigest();
}

const std::string kScript = kHeader + "function build() end\n";

struct ScriptFixture : ContentFixture {
    std::string scripted;

    explicit ScriptFixture(const std::filesystem::path &tmp) : ContentFixture(tmp, "nfs", "nfs3", "NFS III") {
        writeFile(mods / "scripted" / "reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1.1\n");
        writeFile(mods / "scripted" / "Reluva.Mod.Lua", kScript);
        // Not at the top: an ordinary file.
        writeFile(mods / "scripted" / "data" / "reluva.mod.lua", "not looked at");
        CHECK(succeeded(manager.addModFolder(mods / "scripted", scripted)));
        CHECK(succeeded(manager.setEnabled(profile, scripted, true)));
    }

    std::shared_ptr<const ContentSession> startWithScripts() {
        return start({true, false}, {std::string(kContentScriptCapability)});
    }
};

void testReview(const std::filesystem::path &tmp) {
    ScriptFixture fixture(tmp);
    // A mod without a version can't have code run.
    writeFile(fixture.mods / "alpha" / "reluva.mod.lua", kScript);
    writeFile(fixture.mods / "beta" / "reluva.mod.ini", "[mod]\nschema=1\nname=Beta\nversion=1\n");
    writeFile(fixture.mods / "beta" / "reluva.mod.lua", "print('no header')");
    const auto session = fixture.startWithScripts();
    if (!session)
        return;
    ContentCodeReview review;
    CHECK(succeeded(reviewContentScripts(*session, 4096, review)));
    CHECK(review.items().size() == 1 && review.refused().size() == 2);
    for (const auto &line : review.refused())
        CHECK(line.starts_with("Alpha, reluva.mod.lua: ") || line.starts_with("Beta, reluva.mod.lua: not a Reluva"));
    if (review.items().size() == 1) {
        const auto &item = review.items()[0];
        CHECK(item.localId == fixture.scripted && item.mod == "Scripted" && item.version == "1.1");
        CHECK(item.name == "reluva.mod.lua" && item.digest == digest(kScript) && item.size == kScript.size());
        CHECK(item.wants == ContentScriptLevel::kSettings && item.target.empty());
    }
    CHECK(reviewContentScripts(*session, 4096, review));
    CHECK(review.items().size() == 1);

    // The player chooses less, never more.
    CHECK(review.allowed(0) == ContentScriptLevel::kSettings && review.allowed(1) == ContentScriptLevel::kNone);
    review.allow(0, ContentScriptLevel::kContent);
    CHECK(review.allowed(0) == ContentScriptLevel::kContent);
    review.allow(0, ContentScriptLevel::kSettings);
    CHECK(review.allowed(0) == ContentScriptLevel::kSettings);
    review.allow(0, ContentScriptLevel::kContent);

    ContentSession approved;
    CHECK(succeeded(approveContentCode(review, *session, approved)));
    CHECK(approved.approvedScripts().size() == 1 && approved.hasApprovedCode() && !session->hasApprovedCode());
    if (approved.approvedScripts().size() == 1) {
        const auto &script = approved.approvedScripts()[0];
        CHECK(script.localId == fixture.scripted && script.mod == "Scripted" && script.digest == digest(kScript));
        CHECK(script.level == ContentScriptLevel::kContent && script.bytes && text(*script.bytes) == kScript);
    }
    CHECK(approved.approvedCodeDigests() == std::vector<std::string>{digest(kScript)});

    // A script that asks for its files only can't be given its settings.
    writeFile(fixture.mods / "scripted" / "Reluva.Mod.Lua", "-- reluva-script 1\n-- level content\n");
    if (const auto content = fixture.startWithScripts()) {
        review = {};
        CHECK(succeeded(reviewContentScripts(*content, 4096, review)));
        CHECK(review.items().size() == 1 && review.allowed(0) == ContentScriptLevel::kContent);
        review.allow(0, ContentScriptLevel::kSettings);
        CHECK(review.allowed(0) == ContentScriptLevel::kContent);
    }
    writeFile(fixture.mods / "scripted" / "Reluva.Mod.Lua", kScript);

    // Too large, and the game doesn't run scripts.
    review = {};
    CHECK(succeeded(reviewContentScripts(*session, 10, review)));
    CHECK(review.items().empty() && review.refused().size() == 3);
    const auto without = fixture.start({true, false});
    review = {};
    if (without)
        CHECK(succeeded(reviewContentScripts(*without, 4096, review)));
    CHECK(review.items().empty() && review.refused().size() == 3);
}

void testNotAllowed(const std::filesystem::path &tmp) {
    for (const bool changed : {false, true}) {
        ScriptFixture fixture(tmp / (changed ? "changed" : "none"));
        const auto session = fixture.startWithScripts();
        if (!session)
            return;
        ContentCodeReview review;
        CHECK(succeeded(reviewContentScripts(*session, 4096, review)));
        CHECK(review.items().size() == 1);
        ContentSession approved;
        if (changed) {
            // Changed since the player saw it: nothing is approved.
            writeFile(fixture.mods / "scripted" / "Reluva.Mod.Lua", kScript + "-- more");
            CHECK(approveContentCode(review, *session, approved));
        } else {
            review.allow(0, ContentScriptLevel::kNone);
            CHECK(succeeded(approveContentCode(review, *session, approved)));
        }
        CHECK(approved.approvedScripts().empty() && !approved.hasApprovedCode());
    }
}

// An archive's files only through readers, or only read whole.
class OneWay : public Archive {
public:
    OneWay(std::unique_ptr<Archive> inner, bool readers) : _inner(std::move(inner)), _readers(readers) {}
    std::vector<std::string> list() const override { return _inner->list(); }
    bool has(std::string_view name) const override { return _inner->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        return _readers ? Error::fail("read whole") : _inner->read(name, out);
    }
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override {
        return _readers ? _inner->openReader(name, budget, out) : Error::fail("no readers");
    }
    std::string describe() const override { return _inner->describe(); }

private:
    std::unique_ptr<Archive> _inner;
    bool _readers;
};

// What a script reads of a search set: through a reader where the archive
// gives one, so a file past the limit isn't read whole, else whole;
// neither past the limit it reads with.
void testSearchFiles(const std::filesystem::path &tmp) {
    for (const bool readers : {true, false}) {
        auto dir = std::make_unique<ModDirectoryArchive>();
        writeFile(tmp / "one" / "big.txt", "12345");
        CHECK(succeeded(dir->open(tmp / "one")));
        auto set = std::make_shared<SearchSet>();
        set->add(std::make_unique<OneWay>(std::move(dir), readers), 1);
        const ContentScriptFiles files = contentScriptFiles(set);
        std::optional<std::vector<uint8_t>> bytes;
        CHECK(succeeded(files.read("big.txt", 5, bytes)) && bytes && *bytes == toBytes("12345"));
        const Error over = files.read("big.txt", 4, bytes);
        CHECK(over && over.message == "big.txt is larger than a script may read");
    }
    writeFile(tmp / "loose" / "maps" / "a.txt", "loose");
    writeFile(tmp / "loose" / "top.txt", "top");
    writeFile(tmp / "pak.zip", buildZip({{"maps/b/c.txt", toBytes("member"), {}}}));
    auto set = std::make_shared<SearchSet>();
    auto loose = std::make_unique<ModDirectoryArchive>();
    auto zip = std::make_unique<ZipArchive>();
    CHECK(succeeded(loose->open(tmp / "loose")) && succeeded(zip->open(tmp / "pak.zip")));
    set->add(std::move(zip), 1);
    set->add(std::move(loose), 2);
    const ContentScriptFiles files = contentScriptFiles(set);
    std::optional<std::vector<uint8_t>> bytes;
    CHECK(succeeded(files.read("maps/a.txt", 5, bytes)) && bytes && *bytes == toBytes("loose"));
    CHECK(files.read("maps/a.txt", 4, bytes));
    CHECK(succeeded(files.read("maps/b/c.txt", 6, bytes)) && bytes && *bytes == toBytes("member"));
    const Error over = files.read("maps/b/c.txt", 5, bytes);
    CHECK(over && over.message == "maps/b/c.txt is larger than a script may read");
    CHECK(succeeded(files.read("none.txt", 5, bytes)) && !bytes);
    CHECK((files.list("") == std::vector<std::string>{"maps/", "top.txt"}));
    CHECK((files.list("maps/") == std::vector<std::string>{"a.txt", "b/"}));
}

// The names a script may write anywhere a player keeps files.
void testPortableNames(const std::filesystem::path &) {
    CHECK(portableContentScriptName("a/b.txt") && portableContentScriptName(std::string(200, 'a')));
    for (const std::string &name :
         {std::string(201, 'a'), std::string("a<b"), std::string("a?"), std::string("a\\b"), std::string("dir./x"),
          std::string("dir /x"), std::string("x."), std::string("a\x01b"), std::string("a\x1f")})
        CHECK(!portableContentScriptName(name));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_script", {
                                                                          {"header", testHeader},
                                                                          {"build", testBuild},
                                                                          {"settings", testSettings},
                                                                          {"sandbox", testSandbox},
                                                                          {"limits", testLimits},
                                                                          {"data", testData},
                                                                          {"review", testReview},
                                                                          {"not allowed", testNotAllowed},
                                                                          {"search files", testSearchFiles},
                                                                          {"portable names", testPortableNames},
                                                                      });
