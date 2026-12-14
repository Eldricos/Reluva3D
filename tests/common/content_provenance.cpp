// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_provenance.h"

#include "common/content_read.h"
#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#if defined(__linux__)
#include <sys/xattr.h>
#endif

using namespace reluva;
using namespace reluva::test;

namespace {

std::optional<ContentDownloadMark> mark(std::string system, std::string url, std::string referrer) {
    return ContentDownloadMark{std::move(system), std::move(url), std::move(referrer)};
}

// A bplist00 of `objects` (each its encoded bytes), the top one `top`,
// with one-byte offsets and references.
std::vector<uint8_t> plist(const std::vector<std::vector<uint8_t>> &objects, uint8_t top) {
    std::vector<uint8_t> out{'b', 'p', 'l', 'i', 's', 't', '0', '0'};
    std::vector<uint8_t> offsets;
    for (const auto &object : objects) {
        offsets.push_back(static_cast<uint8_t>(out.size()));
        out.insert(out.end(), object.begin(), object.end());
    }
    const auto table = static_cast<uint8_t>(out.size());
    out.insert(out.end(), offsets.begin(), offsets.end());
    const std::vector<uint8_t> trailer{
        0, 0, 0, 0, 0, 0, 1, 1,   0, 0, 0, 0, 0, 0, 0, static_cast<uint8_t>(objects.size()),
        0, 0, 0, 0, 0, 0, 0, top, 0, 0, 0, 0, 0, 0, 0, table};
    out.insert(out.end(), trailer.begin(), trailer.end());
    return out;
}

std::vector<uint8_t> ascii(const std::string &text) {
    std::vector<uint8_t> out;
    if (text.size() < 15) {
        out.push_back(static_cast<uint8_t>(0x50 | text.size()));
    } else {
        out = {0x5F, 0x10, static_cast<uint8_t>(text.size())};
    }
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

void testText(const std::filesystem::path &) {
    CHECK(validContentProvenanceText("https://example.com/mods/a car.zip", false));
    CHECK(validContentProvenanceText("Ünïcödé ✓", false));
    CHECK(validContentProvenanceText("", false));
    CHECK(!validContentProvenanceText("two\nlines", false));
    CHECK(validContentProvenanceText("two\nlines\tand a tab", true));
    CHECK(!validContentProvenanceText("a\rcarriage return", true));
    CHECK(!validContentProvenanceText(std::string("a\0nul", 5), true));
    CHECK(!validContentProvenanceText("\x7f", true));
    CHECK(!validContentProvenanceText("\xc2\x85", true)); // U+0085, a C1 control
    CHECK(!validContentProvenanceText("bad \xff byte", false));
    CHECK(!validContentProvenanceText("cut \xe2\x9c", false));
    CHECK(validContentProvenanceText(std::string(kMaxContentProvenanceText, 'a'), false));
    CHECK(!validContentProvenanceText(std::string(kMaxContentProvenanceText + 1, 'a'), false));
}

void testZone(const std::filesystem::path &) {
    CHECK(parseZoneIdentifier("[ZoneTransfer]\r\nZoneId=3\r\nReferrerUrl=https://site.example/page\r\n"
                              "HostUrl=https://cdn.example/file.zip\r\n") ==
          mark("Windows", "https://cdn.example/file.zip", "https://site.example/page"));
    // Only the ZoneTransfer section counts; a browser's placeholder is no address.
    CHECK(parseZoneIdentifier("[Other]\nHostUrl=https://wrong.example/\n[ZoneTransfer]\nHostUrl=about:internet\n"
                              "ReferrerUrl=https://site.example/\n") == mark("Windows", "", "https://site.example/"));
    CHECK(parseZoneIdentifier("[ZoneTransfer]\nZoneId=3\n") == std::nullopt);
    CHECK(parseZoneIdentifier("[Other]\nHostUrl=https://wrong.example/\n") == std::nullopt);
    // An address with a control character in it is left out.
    CHECK(parseZoneIdentifier("[ZoneTransfer]\nHostUrl=https://a.example/\x1b[2J\n") == std::nullopt);
    CHECK(parseZoneIdentifier("") == std::nullopt);
}

void testWhereFroms(const std::filesystem::path &) {
    const std::string longUrl = "https://cdn.example/files/car.zip";
    // [array of 2 refs] [ascii, >14 so counted after] [UTF-16: "é𝄞"]
    const std::vector<uint8_t> utf16{0x63, 0x00, 0xE9, 0xD8, 0x34, 0xDD, 0x1E};
    const auto list = plist({{0xA2, 1, 2}, ascii(longUrl), utf16}, 0);
    CHECK(parseWhereFroms(list) == mark("macOS", longUrl, "é\xF0\x9D\x84\x9E"));
    // One string at the top: the address alone.
    CHECK(parseWhereFroms(plist({ascii("https://a.example/")}, 0)) == mark("macOS", "https://a.example/", ""));
    // Past two strings, the rest is ignored.
    CHECK(parseWhereFroms(plist({{0xA3, 1, 2, 3}, ascii("u"), ascii("r"), ascii("x")}, 0)) == mark("macOS", "u", "r"));
    CHECK(parseWhereFroms(plist({{0xA0}}, 0)) == std::nullopt);

    // Damage of every kind is no mark, never a read past the end.
    CHECK(parseWhereFroms({}) == std::nullopt);
    auto bad = list;
    bad[0] = 'x';
    CHECK(parseWhereFroms(bad) == std::nullopt);
    CHECK(parseWhereFroms(plist({{0xA2, 1, 9}, ascii("u"), ascii("r")}, 0)) == std::nullopt); // a reference past
    CHECK(parseWhereFroms(plist({{0xA2, 1, 2}, ascii("u"), ascii("r")}, 7)) == std::nullopt); // the top past
    CHECK(parseWhereFroms(plist({ascii("u"), ascii("r"), {0xAF, 0x10, 0x40, 0, 1}}, 2)) ==
          std::nullopt);                                           // more references than the list holds
    CHECK(parseWhereFroms(plist({{0x10, 1}}, 0)) == std::nullopt); // not a string
    CHECK(parseWhereFroms(plist({{0x5F, 0x13, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}}, 0)) ==
          std::nullopt); // a length far past the end
    CHECK(parseWhereFroms(plist({{0x58, 'u'}}, 0)) == std::nullopt);
    auto wide = plist({ascii("u")}, 0);
    wide[wide.size() - 26] = 9; // offsets nine bytes wide
    CHECK(parseWhereFroms(wide) == std::nullopt);
    auto table = plist({ascii("u")}, 0);
    table.back() = 0xF0; // the table past the trailer
    CHECK(parseWhereFroms(table) == std::nullopt);
    auto objects = plist({ascii("u")}, 0);
    objects[objects.size() - 17] = 200; // more objects than the table has room for
    CHECK(parseWhereFroms(objects) == std::nullopt);
    auto offset = plist({ascii("u")}, 0);
    offset[offset.size() - 33] = 0; // the object inside the header, which reads as two UTF-16 characters
    CHECK(parseWhereFroms(offset) == std::nullopt);
    // A length's integer is at most eight bytes, whatever its marker says.
    CHECK(parseWhereFroms(plist({{0x5F, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 'u'}}, 0)) ==
          std::nullopt);
    CHECK(parseWhereFroms(plist({{0x5F, 0x13, 0, 0, 0, 0, 0, 0, 0, 1, 'u'}}, 0)) == mark("macOS", "u", ""));
}

void testFile(const std::filesystem::path &tmp) {
    const auto file = contentProvenancePath(tmp / "provenance", "0123456789abcdef0123456789abcdef");
    CHECK(file == tmp / "provenance" / "0123456789abcdef0123456789abcdef.txt");
    ContentProvenance none{{}, "kept"};
    CHECK(succeeded(loadContentProvenance(file, none)) && none == ContentProvenance{});

    const std::string digest(64, 'a');
    ContentProvenance provenance;
    provenance.packages.push_back({digest, 12, "car pack.zip", 1700000000, std::nullopt});
    provenance.packages.push_back({std::string(64, 'b'), 0, "", -5, mark("XDG", "https://a.example/x y", "")});
    provenance.packages.push_back({digest, 12, "Ünï.zip", 0, mark("macOS", "", "https://r.example/")});
    provenance.note = "From a forum post.\n\tThe author's own upload.";
    CHECK(succeeded(saveContentProvenance(file, provenance)));
    ContentProvenance read;
    CHECK(succeeded(loadContentProvenance(file, read)) && read == provenance);

    // Text that can't be shown as it is is never kept.
    auto refused = provenance;
    refused.note = "bell\a";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[0].fileName = "two\nlines";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[0].sha256 = std::string(64, 'A');
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[1].mark->system = "Other";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[1].mark->url = "about:internet";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[1].mark = mark("XDG", "", "");
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages.resize(kMaxContentPackageSources + 1, provenance.packages[0]);
    CHECK(saveContentProvenance(file, refused));
    CHECK(succeeded(loadContentProvenance(file, read)) && read == provenance);

    // A file that isn't one, or that was edited by hand into something else, isn't read.
    const auto broken = [&](const std::string &text) {
        writeFile(file, text);
        ContentProvenance out{{}, "untouched"};
        return loadContentProvenance(file, out) && out.note == "untouched";
    };
    const std::string name = "61"; // "a"
    const std::string good = "package " + digest + " 1 2 " + name + " -  \n";
    CHECK(!broken("reluva-provenance 1\n" + good));
    CHECK(broken(""));
    CHECK(broken("reluva-provenance 2\n" + good));
    CHECK(broken("reluva-provenance 1\n" + good.substr(0, good.size() - 1)));
    CHECK(broken("reluva-provenance 1\npackage " + std::string(63, 'a') + " 1 2 61 -  \n"));
    CHECK(broken("reluva-provenance 1\npackage " + digest + " x 2 61 -  \n"));
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 6 -  \n"));
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 0a -  \n"));   // a line break in the name
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 - 61 \n")); // an address without a system
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 Other 61 \n"));
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 XDG  \n")); // a mark without an address
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 XDG 07 \n"));
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 XDG 61626f75743a78 61\n")); // "about:x"
    CHECK(broken("reluva-provenance 1\npackage " + digest + " 1 2 61 -\n"));
    CHECK(broken("reluva-provenance 1\nnote 61\nnote 62\n"));
    CHECK(broken("reluva-provenance 1\nnote 07\n"));
    CHECK(broken("reluva-provenance 1\nother\n"));
    std::string many = "reluva-provenance 1\n";
    for (size_t i = 0; i <= kMaxContentPackageSources; ++i)
        many += good;
    CHECK(broken(many));
}

void testAdd(const std::filesystem::path &) {
    ContentProvenance provenance;
    const ContentPackageSource first{std::string(64, 'a'), 1, "a.zip", 10, std::nullopt};
    CHECK(addContentPackageSource(provenance, first));
    // The same package again, later: nothing new to say.
    auto later = first;
    later.importedAt = 20;
    CHECK(!addContentPackageSource(provenance, later));
    // Under another name, or with a mark: said.
    auto renamed = first;
    renamed.fileName = "b.zip";
    CHECK(addContentPackageSource(provenance, renamed));
    auto marked = first;
    marked.mark = mark("XDG", "https://a.example/", "");
    CHECK(addContentPackageSource(provenance, marked));
    CHECK(provenance.packages.size() == 3 && provenance.packages[0].importedAt == 10);
    for (size_t i = 0; i < kMaxContentPackageSources; ++i) {
        auto other = first;
        other.fileName = std::to_string(i);
        CHECK(addContentPackageSource(provenance, other));
    }
    CHECK(provenance.packages.size() == kMaxContentPackageSources && provenance.packages.front().fileName == "0" &&
          provenance.packages.back().fileName == std::to_string(kMaxContentPackageSources - 1));
}

// Whether `file` could be given an XDG origin: not every disk keeps user attributes.
bool markFile(const std::filesystem::path &file, const std::string &url, const std::string &referrer) {
#if defined(__linux__)
    if (::setxattr(file.c_str(), "user.xdg.origin.url", url.data(), url.size(), 0) != 0)
        return false;
    if (!referrer.empty())
        return ::setxattr(file.c_str(), "user.xdg.referrer.url", referrer.data(), referrer.size(), 0) == 0;
    return true;
#else
    (void)file;
    (void)url;
    (void)referrer;
    return false;
#endif
}

void testRead(const std::filesystem::path &tmp) {
    const auto file = tmp / "download.zip";
    writeFile(file, "bytes");
    CHECK(readContentDownloadMark(file) == std::nullopt);
    CHECK(readContentDownloadMark(tmp / "missing.zip") == std::nullopt);
    if (!markFile(file, "https://cdn.example/download.zip", "https://site.example/mod")) {
        std::printf("  (this disk keeps no user attributes: the XDG mark isn't read)\n");
        return;
    }
    CHECK(readContentDownloadMark(file) == mark("XDG", "https://cdn.example/download.zip", "https://site.example/mod"));
    const auto bad = tmp / "bad.zip";
    writeFile(bad, "bytes");
    CHECK(markFile(bad, "https://a.example/\x1b", ""));
    CHECK(readContentDownloadMark(bad) == std::nullopt);
}

void testManager(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    const auto bytes = buildZip({{"Pack/asset", toBytes("packed"), {}}});
    const auto pack = tmp / "in" / "pack.zip";
    std::filesystem::create_directories(pack.parent_path());
    std::ofstream(pack, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    const bool marked = markFile(pack, "https://cdn.example/pack.zip", "");
    uint64_t size = 0;
    std::string digest;
    CHECK(succeeded(hashContentFile(pack, size, digest)));

    const auto now = [] {
        return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
            .count();
    };
    const auto before = now();
    std::string id;
    CHECK(succeeded(fixture.manager.importPackage(pack, id)));
    const auto after = now();
    ContentProvenance provenance;
    CHECK(succeeded(fixture.manager.provenance(id, provenance)));
    CHECK(provenance.packages.size() == 1 && provenance.note.empty());
    if (!provenance.packages.empty()) {
        const auto &source = provenance.packages[0];
        CHECK(source.sha256 == digest && source.bytes == size && source.fileName == "pack.zip" &&
              source.importedAt >= before && source.importedAt <= after);
        CHECK(source.mark == (marked ? mark("XDG", "https://cdn.example/pack.zip", "") : std::nullopt));
    }

    // The same package again adds nothing; under another name, it's said.
    std::string again;
    CHECK(succeeded(fixture.manager.importPackage(pack, again)) && again == id);
    std::filesystem::copy_file(pack, tmp / "in" / "copy.zip");
    CHECK(succeeded(fixture.manager.importPackage(tmp / "in" / "copy.zip", again)) && again == id);
    CHECK(succeeded(fixture.manager.provenance(id, provenance)) && provenance.packages.size() == 2 &&
          provenance.packages.back().fileName == "copy.zip" && !provenance.packages.back().mark);

    CHECK(succeeded(fixture.manager.setProvenanceNote(id, "From the author's site.\nVersion 2.")));
    const Error bell = fixture.manager.setProvenanceNote(id, "bell\a");
    CHECK(bell && bell.message.starts_with("A note is text"));
    CHECK(succeeded(fixture.manager.provenance(id, provenance)) && provenance.packages.size() == 2 &&
          provenance.note == "From the author's site.\nVersion 2.");
    const auto file = contentProvenancePath(fixture.data / "rms" / "provenance", id);
    CHECK(std::filesystem::exists(file));

    // A mod added from its folder has none until the player says.
    CHECK(succeeded(fixture.manager.provenance(fixture.unused, provenance)) && provenance == ContentProvenance{});
    CHECK(succeeded(fixture.manager.setProvenanceNote(fixture.unused, "A friend's copy")));
    CHECK(succeeded(fixture.manager.provenance(fixture.unused, provenance)) && provenance.packages.empty() &&
          provenance.note == "A friend's copy");
    CHECK(fixture.manager.provenance("ffffffffffffffffffffffffffffffff", provenance));
    CHECK(fixture.manager.setProvenanceNote("ffffffffffffffffffffffffffffffff", "x"));

    // A damaged record says so rather than showing nothing.
    writeFile(file, "damaged");
    CHECK(fixture.manager.provenance(id, provenance));

    // Removed with its mod.
    CHECK(succeeded(fixture.manager.removeMod(id)));
    CHECK(!std::filesystem::exists(file));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_provenance", {
                                                                              {"text", testText},
                                                                              {"zone", testZone},
                                                                              {"where froms", testWhereFroms},
                                                                              {"file", testFile},
                                                                              {"add", testAdd},
                                                                              {"read", testRead},
                                                                              {"manager", testManager},
                                                                          });
