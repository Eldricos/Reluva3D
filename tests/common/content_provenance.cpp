// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_provenance.h"

#include "common/content_read.h"
#include "common/content_manager.h"
#include "tests/support/content_fixture.h"
#include "tests/support/zip_writer.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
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
    ContentProvenance none{{}, "kept", {}};
    CHECK(succeeded(loadContentProvenance(file, none)) && none == ContentProvenance{});

    const std::string digest(64, 'a');
    ContentProvenance provenance;
    provenance.packages.push_back({digest, 12, "car pack.zip", 1700000000, std::nullopt, std::nullopt, false});
    provenance.packages.push_back(
        {std::string(64, 'b'), 0, "", -5, mark("XDG", "https://a.example/x y", ""), std::nullopt, false});
    provenance.packages.push_back(
        {digest, 12, "Ünï.zip", 0, mark("macOS", "", "https://r.example/"), std::nullopt, false});
    provenance.note = "From a forum post.\n\tThe author's own upload.";
    provenance.packages[0].signature = ContentSignatureCheck{{"minisign", "B2FF1E45E6228E8A", "RWSKji"}, "Mod 1.0", ""};
    provenance.packages[1].signature = ContentSignatureCheck{{"SSH", "SHA256:x", ""}, "", "Reluva checks only Ed25519"};
    provenance.packages[1].signerChanged = true;
    provenance.packages[2].signerChanged = true;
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
    refused.packages[0].signature->signer.key.clear(); // checked, yet no key
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[0].signature->signer.format = "PGP";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages[0].signature->comment = "two\nlines";
    CHECK(saveContentProvenance(file, refused));
    refused = provenance;
    refused.packages.resize(kMaxContentPackageSources + 1, provenance.packages[0]);
    CHECK(saveContentProvenance(file, refused));
    CHECK(succeeded(loadContentProvenance(file, read)) && read == provenance);

    // A file that isn't one, or that was edited by hand into something else, isn't read.
    const auto broken = [&](const std::string &text) {
        writeFile(file, text);
        ContentProvenance out{{}, "untouched", {}};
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
    const std::string signature = "signature SSH 78 79 7a \n";
    CHECK(!broken("reluva-provenance 1\n" + good + signature + "signer-changed\n"));
    CHECK(broken("reluva-provenance 1\n" + signature + good));             // before its package
    CHECK(broken("reluva-provenance 1\n" + good + signature + signature)); // twice
    CHECK(broken("reluva-provenance 1\n" + good + "signer-changed\nsigner-changed\n"));
    CHECK(broken("reluva-provenance 1\nsigner-changed\n" + good));
    CHECK(broken("reluva-provenance 1\n" + good + "signature SSH 78   \n")); // checked, yet no key
    CHECK(broken("reluva-provenance 1\n" + good + "signature SSH  79 7a \n"));
    CHECK(broken("reluva-provenance 1\n" + good + "signature PGP 78 79 7a \n"));
    CHECK(broken("reluva-provenance 1\n" + good + "signature SSH 78 79 0a \n"));
    CHECK(broken("reluva-provenance 1\n" + good + "signature SSH 78 79 7a\n"));
    std::string many = "reluva-provenance 1\n";
    for (size_t i = 0; i <= kMaxContentPackageSources; ++i)
        many += good;
    CHECK(broken(many));
}

void testLink(const std::filesystem::path &) {
    CHECK(shareableContentLink("https://mods.example/car/page") == "https://mods.example/car/page");
    CHECK(shareableContentLink("http://mods.example") == "http://mods.example");
    // Parts that may be private are left out.
    CHECK(shareableContentLink("https://mods.example/dl?token=abc#top") == "https://mods.example/dl");
    CHECK(shareableContentLink("https://me:secret@mods.example/x") == "https://mods.example/x");
    CHECK(shareableContentLink("https://mods.example/a@b") == "https://mods.example/a@b");
    CHECK(shareableContentLink("https://x@y@mods.example/") == "https://mods.example/");
    // Only web addresses, and only text.
    for (const std::string bad :
         {"", "ftp://mods.example/", "file:///home/me/x.zip", "about:internet", "HTTPS://mods.example/", "https://",
          "https:///path", "https://me@/x", "https://mods.example/a b", "https://mods.example/\x01",
          "javascript:alert(1)", "https://mods.example/\"x", "https://mods.example/<x>"})
        CHECK(shareableContentLink(bad).empty());
    CHECK(!shareableContentLink("https://a.example/" + std::string(2048 - 18, 'x')).empty());
    CHECK(shareableContentLink("https://a.example/" + std::string(2048 - 17, 'x')).empty());
}

void testAdd(const std::filesystem::path &) {
    ContentProvenance provenance;
    const ContentPackageSource first{std::string(64, 'a'), 1, "a.zip", 10, std::nullopt, std::nullopt, false};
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
    auto signed2 = first;
    signed2.signature = ContentSignatureCheck{{"SSH", "SHA256:x", "ssh-ed25519 A"}, "", ""};
    CHECK(addContentPackageSource(provenance, signed2));
    CHECK(provenance.packages.size() == 4 && provenance.packages[0].importedAt == 10);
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
    std::vector<std::string> warnings;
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
    CHECK(succeeded(fixture.manager.importPackage(pack, id, warnings)));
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
    CHECK(succeeded(fixture.manager.importPackage(pack, again, warnings)) && again == id);
    std::filesystem::copy_file(pack, tmp / "in" / "copy.zip");
    CHECK(succeeded(fixture.manager.importPackage(tmp / "in" / "copy.zip", again, warnings)) && again == id);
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

// One file, `name`, holding `text`, as a package's contents.
std::vector<ZipFile> zipOf(const std::string &name, const std::string &text) {
    std::vector<ZipFile> files(1);
    files[0].name = name;
    files[0].data = toBytes(text);
    return files;
}

// A package of `files` at `path`, signed by `secret` beside it (`as`) unless that's empty.
std::filesystem::path signedZip(const std::filesystem::path &path, const std::vector<ZipFile> &files,
                                const std::string &secret, const std::string &as = ".minisig") {
    const auto bytes = buildZip(files);
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!secret.empty()) {
        std::string signature;
        CHECK(succeeded(signContentFile(path, secret, "signed for a test", signature)));
        writeFile(std::filesystem::path(path) += as, signature);
    }
    return path;
}

void testSigned(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    std::string keyA;
    std::string publicA;
    std::string keyB;
    std::string publicB;
    CHECK(succeeded(makeContentSigningKey(keyA, publicA)));
    CHECK(succeeded(makeContentSigningKey(keyB, publicB)));
    const auto version = [](const std::string &text) { return zipOf("Car/asset", text); };
    const auto latest = [&](const std::string &id) {
        ContentProvenance provenance;
        CHECK(succeeded(fixture.manager.provenance(id, provenance)) && !provenance.packages.empty());
        if (provenance.packages.empty())
            provenance.packages.emplace_back();
        return provenance.packages.back();
    };
    const auto pins = [&] {
        ContentSignerPins out;
        CHECK(succeeded(loadContentSignerPins(fixture.data / "rms" / "signers.txt", out)));
        return out;
    };

    // The first signed package pins its key, by the mod's name: each version is a mod copy of its own.
    std::vector<std::string> warnings;
    std::string v1;
    CHECK(succeeded(
              fixture.manager.importPackage(signedZip(tmp / "in" / "car1.zip", version("1"), keyA), v1, warnings)) &&
          warnings.empty());
    const auto first = latest(v1);
    CHECK(first.signature && first.signature->unchecked.empty() && first.signature->comment == "signed for a test" &&
          publicA.find(first.signature->signer.key) != publicA.npos && !first.signerChanged);
    CHECK(pins().size() == 1 && pins().count("name:Car") && pins().at("name:Car") == first.signature->signer);

    std::string v2;
    CHECK(succeeded(
              fixture.manager.importPackage(signedZip(tmp / "in" / "car2.zip", version("2"), keyA), v2, warnings)) &&
          warnings.empty() && v2 != v1 && !latest(v2).signerChanged);

    // Another key: imported, marked, told; the pin stays.
    std::string v3;
    CHECK(
        succeeded(fixture.manager.importPackage(signedZip(tmp / "in" / "car3.zip", version("3"), keyB), v3, warnings)));
    CHECK(warnings.size() == 1 && warnings[0].find("car3.zip") == 0 &&
          warnings[0].find("is signed by minisign key") != std::string::npos);
    CHECK(latest(v3).signerChanged && pins().at("name:Car") == first.signature->signer);
    // Unsigned, after signed ones: the same.
    warnings.clear();
    std::string v4;
    CHECK(succeeded(fixture.manager.importPackage(signedZip(tmp / "in" / "car4.zip", version("4"), ""), v4, warnings)));
    CHECK(warnings.size() == 1 && warnings[0].find("isn't signed") != std::string::npos && latest(v4).signerChanged &&
          !latest(v4).signature);

    // Accepted: the new key is pinned, the mark gone, and its next package is quiet.
    CHECK(fixture.manager.acceptSigner(v2));
    CHECK(succeeded(fixture.manager.acceptSigner(v3)));
    CHECK(!latest(v3).signerChanged && pins().at("name:Car") == latest(v3).signature->signer);
    CHECK(fixture.manager.acceptSigner(v3));
    // Accepting an unsigned one leaves the pin as it was.
    CHECK(succeeded(fixture.manager.acceptSigner(v4)));
    CHECK(!latest(v4).signerChanged && pins().at("name:Car") == latest(v3).signature->signer);
    warnings.clear();
    std::string v5;
    CHECK(succeeded(
              fixture.manager.importPackage(signedZip(tmp / "in" / "car5.zip", version("5"), keyB), v5, warnings)) &&
          warnings.empty());

    // A signature that doesn't match refuses the package, and registers nothing.
    const auto tampered = signedZip(tmp / "in" / "car6.zip", version("6"), keyB);
    signedZip(tampered, version("6 changed"), "");
    const auto count = fixture.manager.mods().size();
    std::string none;
    const Error refused = fixture.manager.importPackage(tampered, none, warnings);
    CHECK(refused && refused.message.find("move car6.zip.minisig away") != std::string::npos && none.empty() &&
          fixture.manager.mods().size() == count);
    // .minisig comes first; a .sig alone is read as well.
    writeFile(std::filesystem::path(tampered) += ".sig", "untrusted comment: x\n");
    std::filesystem::remove(std::filesystem::path(tampered) += ".minisig");
    CHECK(fixture.manager.importPackage(tampered, none, warnings) && none.empty());
    const auto both = signedZip(tmp / "in" / "car7.zip", version("7"), keyB);
    writeFile(std::filesystem::path(both) += ".sig", "untrusted comment: x\n");
    std::string v7;
    CHECK(succeeded(fixture.manager.importPackage(both, v7, warnings)) && latest(v7).signature);

    // A minisign signature naming its key only by ID: checked with a key file beside it.
    const auto bare = [&](const std::filesystem::path &zip) {
        const auto file = std::filesystem::path(zip) += ".minisig";
        std::ifstream in(file, std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(in), {}};
        in.close();
        writeFile(file, "untrusted comment: signature from minisign secret key" + text.substr(text.find('\n')));
        return zip;
    };
    std::string v8;
    CHECK(succeeded(fixture.manager.importPackage(bare(signedZip(tmp / "keyless" / "car8.zip", version("8"), keyB)), v8,
                                                  warnings)));
    CHECK(latest(v8).signature && !latest(v8).signature->unchecked.empty() && latest(v8).signerChanged);
    // Accepting a signature that wasn't checked leaves the pin.
    const auto pinned = pins().at("name:Car");
    CHECK(succeeded(fixture.manager.acceptSigner(v8)) && pins().at("name:Car") == pinned);
    // Nor is one that wasn't checked ever pinned first: the next checked one is.
    std::string w1;
    warnings.clear();
    CHECK(succeeded(fixture.manager.importPackage(
              bare(signedZip(tmp / "keyless" / "wheel1.zip", zipOf("Wheel/asset", "1"), keyA)), w1, warnings)) &&
          warnings.empty() && !pins().count("name:Wheel"));
    std::string w2;
    CHECK(succeeded(fixture.manager.importPackage(signedZip(tmp / "in" / "wheel2.zip", zipOf("Wheel/asset", "2"), keyB),
                                                  w2, warnings)) &&
          warnings.empty() && pins().at("name:Wheel") == latest(w2).signature->signer);
    writeFile(tmp / "named" / "car9.zip.pub", publicB);
    std::string v9;
    warnings.clear();
    CHECK(succeeded(fixture.manager.importPackage(bare(signedZip(tmp / "named" / "car9.zip", version("9"), keyB)), v9,
                                                  warnings)) &&
          warnings.empty() && latest(v9).signature->unchecked.empty());
    writeFile(tmp / "folder" / "minisign.pub", publicB);
    std::string v10;
    CHECK(succeeded(fixture.manager.importPackage(bare(signedZip(tmp / "folder" / "car10.zip", version("10"), keyB)),
                                                  v10, warnings)) &&
          warnings.empty() && latest(v10).signature->unchecked.empty());

    // By package ID where the manifest gives one, whatever the name.
    std::string idA;
    CHECK(succeeded(fixture.manager.importPackage(
        signedZip(tmp / "in" / "id1.zip", zipOf("One/reluva.mod.ini", "[mod]\nschema=1\nid=same-mod\nname=One\n"),
                  keyA),
        idA, warnings)));
    CHECK(pins().count("id:same-mod"));
    warnings.clear();
    std::string idB;
    CHECK(succeeded(fixture.manager.importPackage(
        signedZip(tmp / "in" / "id2.zip", zipOf("Two/reluva.mod.ini", "[mod]\nschema=1\nid=same-mod\nname=Two\n"),
                  keyB),
        idB, warnings)));
    CHECK(warnings.size() == 1 && latest(idB).signerChanged);
}

void testShared(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    std::string key;
    std::string publicKey;
    CHECK(succeeded(makeContentSigningKey(key, publicKey)));
    std::vector<std::string> warnings;
    const auto manifest = [](const std::string &version) {
        return zipOf("Car/reluva.mod.ini", "[mod]\nschema=1\nid=car\nname=Car\nversion=" + version + "\n");
    };
    const auto pack = signedZip(tmp / "in" / "car.zip", manifest("1"), key);
    const bool marked =
        markFile(pack, "https://cdn.example/f/car.zip?expires=1", "https://me:pw@mods.example/car#files");
    std::string car;
    CHECK(succeeded(fixture.manager.importPackage(pack, car, warnings)));
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, car, true)));
    uint64_t size = 0;
    std::string digest;
    CHECK(succeeded(hashContentFile(pack, size, digest)));

    // Exported: the package and its signer always; the page only when asked, and only what may be shared.
    const auto text = [](const std::filesystem::path &path) {
        std::ifstream in(path, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>(in), {}};
    };
    const auto plain = tmp / "plain.ini";
    CHECK(succeeded(fixture.manager.exportProfile(fixture.profile, plain)));
    CHECK(text(plain).find("source.sha256=" + digest) != std::string::npos &&
          text(plain).find("source.file=car.zip") != std::string::npos &&
          text(plain).find("source.signer=minisign") != std::string::npos &&
          text(plain).find("source.link") == std::string::npos);
    const auto linked = tmp / "linked.ini";
    CHECK(succeeded(fixture.manager.exportProfile(fixture.profile, linked, true)));
    if (marked)
        CHECK(text(linked).find("source.link=https://mods.example/car\n") != std::string::npos &&
              text(linked).find("me:pw@") == std::string::npos && text(linked).find("?expires=") == std::string::npos &&
              text(linked).find("#files") == std::string::npos);
    // Mods added from their folders name none.
    const std::string exported = text(plain);
    CHECK(exported.find("source.sha256") == exported.rfind("source.sha256"));

    // Read back here: the copy is the very package.
    ContentProfileImport import;
    CHECK(succeeded(fixture.manager.readProfileImport(plain, import)));
    const auto slot = std::find_if(import.portable.mods.begin(), import.portable.mods.end(),
                                   [](const PortableModReference &mod) { return mod.packageId == "car"; });
    CHECK(slot != import.portable.mods.end());
    if (slot != import.portable.mods.end()) {
        const auto &match = import.matches[static_cast<size_t>(slot - import.portable.mods.begin())];
        CHECK(match.state == PortableMatchState::kUnique && match.candidates == std::vector<std::string>{car} &&
              match.sources.size() == 1 && match.sources[0].package == PortableSourceMatch::kSame &&
              !match.sources[0].otherSigner);
    }
    // Another build of the same version, unsigned: told apart.
    std::string rebuilt;
    auto files = manifest("1");
    files.push_back(zipOf("Car/extra", "x")[0]);
    CHECK(succeeded(fixture.manager.importPackage(signedZip(tmp / "other" / "car.zip", files, ""), rebuilt, warnings)));
    CHECK(succeeded(fixture.manager.rematchImport(import)));
    if (slot != import.portable.mods.end()) {
        const auto &match = import.matches[static_cast<size_t>(slot - import.portable.mods.begin())];
        const PortableCandidateSource same{PortableSourceMatch::kSame, false};
        const PortableCandidateSource different{PortableSourceMatch::kDifferent, true};
        for (size_t i = 0; i < match.candidates.size() && i < match.sources.size(); ++i)
            CHECK(match.sources[i] == (match.candidates[i] == car ? same : different));
    }
    // A copy whose signature couldn't be checked names no signer, so isn't the signer named.
    std::string keyless;
    auto third = manifest("1");
    third.push_back(zipOf("Car/third", "x")[0]);
    const auto unchecked = signedZip(tmp / "keyless" / "car.zip", third, key);
    {
        const auto file = std::filesystem::path(unchecked) += ".minisig";
        const std::string signature = text(file);
        writeFile(file, "untrusted comment: no key here" + signature.substr(signature.find('\n')));
    }
    CHECK(succeeded(fixture.manager.importPackage(unchecked, keyless, warnings)));
    CHECK(succeeded(fixture.manager.rematchImport(import)));
    if (slot != import.portable.mods.end()) {
        const auto &match = import.matches[static_cast<size_t>(slot - import.portable.mods.begin())];
        const auto at = std::find(match.candidates.begin(), match.candidates.end(), keyless);
        CHECK(at != match.candidates.end() && match.sources.size() == match.candidates.size() &&
              match.sources[static_cast<size_t>(at - match.candidates.begin())].otherSigner);
    }
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_provenance", {
                                                                              {"text", testText},
                                                                              {"zone", testZone},
                                                                              {"where froms", testWhereFroms},
                                                                              {"file", testFile},
                                                                              {"link", testLink},
                                                                              {"add", testAdd},
                                                                              {"read", testRead},
                                                                              {"manager", testManager},
                                                                              {"signed", testSigned},
                                                                              {"shared", testShared},
                                                                          });
