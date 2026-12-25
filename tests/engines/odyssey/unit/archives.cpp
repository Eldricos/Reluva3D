// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey's unit tests: the resource types, and the key with its BIFs, ERF
// and RIM archives, each built here and read back, and each reject.

#include "common/archive.h"
#include "common/bytes.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"

#include "tests/support/test.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::odyssey;

namespace {

using Bytes = std::vector<uint8_t>;

// A resource to put in an archive.
struct Res {
    std::string resref;
    uint16_t type = 0;
    Bytes data;
};

Bytes text(const std::string &s) {
    return Bytes(s.begin(), s.end());
}

void put(Bytes &b, size_t at, const char *s, size_t n) {
    if (b.size() < at + n)
        b.resize(at + n);
    std::memcpy(b.data() + at, s, n);
}

void put32(Bytes &b, size_t at, uint32_t v) {
    if (b.size() < at + 4)
        b.resize(at + 4);
    writeLE32(&b[at], v);
}

void put16(Bytes &b, size_t at, uint16_t v) {
    if (b.size() < at + 2)
        b.resize(at + 2);
    writeLE16(&b[at], v);
}

void putResRef(Bytes &b, size_t at, const std::string &resref) {
    if (b.size() < at + kResRefSize)
        b.resize(at + kResRefSize);
    std::memcpy(&b[at], resref.data(), std::min(resref.size(), kResRefSize));
}

void writeFile(const std::filesystem::path &path, const Bytes &b) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
}

Bytes readBack(const Archive &a, const std::string &name) {
    Bytes out;
    if (Error err = a.read(name, out)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return {};
    }
    return out;
}

// A failure that names the file and says why.
bool failsWith(const Error &err, const std::filesystem::path &path, const std::string &why) {
    const bool ok = err && err.message.find(path.generic_string()) != std::string::npos &&
                    err.message.find(why) != std::string::npos;
    if (!ok)
        std::fprintf(stderr, "expected \"%s\" for %s, got \"%s\"\n", why.c_str(), path.generic_string().c_str(),
                     err.message.c_str());
    return ok;
}

// A BIF as the game's are: the table at 20, or `gap` bytes later, the bytes
// after it in its order.
Bytes makeBIF(const std::vector<Res> &res, uint32_t bifIndex, size_t gap = 0) {
    Bytes b;
    put(b, 0, "BIFFV1  ", 8);
    put32(b, 8, uint32_t(res.size()));
    put32(b, 12, 0);
    const size_t tableAt = kBIFHeaderSize + gap;
    put32(b, 16, uint32_t(tableAt));
    size_t at = tableAt + res.size() * kBIFResourceSize;
    b.resize(at);
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t e = tableAt + i * kBIFResourceSize;
        put32(b, e, bifIndex << 20 | uint32_t(i));
        put32(b, e + 4, uint32_t(at));
        put32(b, e + 8, uint32_t(res[i].data.size()));
        put32(b, e + 12, res[i].type);
        b.resize(at + res[i].data.size());
        std::copy(res[i].data.begin(), res[i].data.end(), b.begin() + std::ptrdiff_t(at));
        at += res[i].data.size();
    }
    return b;
}

// A key for BIFs of those names (as stored) and resources; its BIF table at
// 64, or `gap` bytes later.
Bytes makeKey(const std::vector<std::pair<std::string, std::vector<Res>>> &bifs, size_t gap = 0) {
    Bytes b;
    put(b, 0, "KEY V1  ", 8);
    size_t resourceCount = 0;
    for (const auto &[name, res] : bifs)
        resourceCount += res.size();
    const size_t bifsAt = kKeyHeaderSize + gap;
    put32(b, 8, uint32_t(bifs.size()));
    put32(b, 12, uint32_t(resourceCount));
    put32(b, 16, uint32_t(bifsAt));
    put32(b, 24, 103);
    put32(b, 28, 309);
    b.resize(bifsAt);
    size_t nameAt = bifsAt + bifs.size() * kKeyBIFSize;
    for (size_t i = 0; i < bifs.size(); ++i) {
        const size_t e = bifsAt + i * kKeyBIFSize;
        put32(b, e, uint32_t(makeBIF(bifs[i].second, uint32_t(i)).size()));
        put32(b, e + 4, uint32_t(nameAt));
        put16(b, e + 8, uint16_t(bifs[i].first.size() + 1));
        put16(b, e + 10, 1);
        put(b, nameAt, bifs[i].first.c_str(), bifs[i].first.size() + 1);
        nameAt += bifs[i].first.size() + 1;
    }
    put32(b, 20, uint32_t(nameAt));
    size_t at = nameAt;
    for (size_t i = 0; i < bifs.size(); ++i)
        for (size_t j = 0; j < bifs[i].second.size(); ++j) {
            putResRef(b, at, bifs[i].second[j].resref);
            put16(b, at + 16, bifs[i].second[j].type);
            put32(b, at + 18, uint32_t(i) << 20 | uint32_t(j));
            at += kKeyResourceSize;
        }
    return b;
}

// An ERF with those resources and descriptions; its key list in the
// resources' order but backwards, each id naming its resource. The game's
// files have the descriptions, the key list and the resource list in that
// order; `reversed` puts them the other way round.
Bytes makeERF(const char *signature, const std::vector<Res> &res,
              const std::vector<std::pair<uint32_t, std::string>> &strings = {}, bool reversed = false) {
    Bytes b(kERFHeaderSize);
    put(b, 0, signature, 4);
    put(b, 4, "V1.0", 4);
    Bytes block;
    for (const auto &[language, s] : strings) {
        const size_t at = block.size();
        put32(block, at, language);
        put32(block, at + 4, uint32_t(s.size()));
        put(block, at + 8, s.data(), s.size());
    }
    const size_t keyBytes = res.size() * kERFKeySize;
    const size_t listBytes = res.size() * kERFResourceSize;
    const size_t stringsAt = reversed ? kERFHeaderSize + listBytes + keyBytes : kERFHeaderSize;
    const size_t keysAt = reversed ? kERFHeaderSize + listBytes : kERFHeaderSize + block.size();
    const size_t resourcesAt = reversed ? kERFHeaderSize : keysAt + keyBytes;
    put32(b, 8, uint32_t(strings.size()));
    put32(b, 12, uint32_t(block.size()));
    put32(b, 16, uint32_t(res.size()));
    put32(b, 20, uint32_t(stringsAt));
    put32(b, 24, uint32_t(keysAt));
    put32(b, 28, uint32_t(resourcesAt));
    put32(b, 32, 103);
    put32(b, 36, 145);
    put32(b, 40, 0xcdcdcdcd);
    b.resize(kERFHeaderSize + block.size() + keyBytes + listBytes);
    std::copy(block.begin(), block.end(), b.begin() + std::ptrdiff_t(stringsAt));
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t k = keysAt + (res.size() - 1 - i) * kERFKeySize;
        putResRef(b, k, res[i].resref);
        put32(b, k + 16, uint32_t(i));
        put16(b, k + 20, res[i].type);
    }
    for (size_t i = 0; i < res.size(); ++i) {
        put32(b, resourcesAt + i * kERFResourceSize, uint32_t(b.size()));
        put32(b, resourcesAt + i * kERFResourceSize + 4, uint32_t(res[i].data.size()));
        b.insert(b.end(), res[i].data.begin(), res[i].data.end());
    }
    return b;
}

// A RIM as a module's: the table at 120, or `gap` bytes later, NULs between
// the resources.
Bytes makeRIM(const std::vector<Res> &res, uint32_t word20 = 0, size_t gap = 0) {
    Bytes b(kRIMHeaderSize);
    put(b, 0, "RIM V1.0", 8);
    const size_t tableAt = kRIMHeaderSize + gap;
    put32(b, 12, uint32_t(res.size()));
    put32(b, 16, uint32_t(tableAt));
    put32(b, 20, word20);
    b.resize(tableAt + res.size() * kRIMEntrySize + 8);
    for (size_t i = 0; i < res.size(); ++i) {
        const size_t e = tableAt + i * kRIMEntrySize;
        putResRef(b, e, res[i].resref);
        put32(b, e + 16, res[i].type);
        put32(b, e + 20, uint32_t(i));
        put32(b, e + 24, uint32_t(b.size()));
        put32(b, e + 28, uint32_t(res[i].data.size()));
        b.insert(b.end(), res[i].data.begin(), res[i].data.end());
        b.resize(b.size() + 16);
    }
    return b;
}

void testTypes() {
    const auto types = resourceTypes();
    CHECK(types.size() == 86);
    CHECK(types.front().number == 0 && types.front().extension == "res");
    CHECK(types.back().number == 3011 && types.back().extension == "XBX");
    std::set<uint16_t> numbers;
    std::set<std::string> extensions;
    for (const ResourceType &t : types) {
        numbers.insert(t.number);
        std::string lower(t.extension);
        for (char &c : lower)
            c = char(std::tolower(uint8_t(c)));
        extensions.insert(lower);
        CHECK(resourceTypeOf(t.extension) == t.number);
        CHECK(resourceExtension(t.number) == t.extension);
    }
    CHECK(numbers.size() == 86 && extensions.size() == 86);
    CHECK(numbers.count(kResourceTypeNone) == 0);
    // Places in the program's order, which isn't the numbers'.
    CHECK(types[7].number == 2022 && types[7].extension == "txi");
    CHECK(types[25].number == 6 && types[25].extension == "plt");
    CHECK(types[74].number == 3005 && types[74].extension == "BWM");

    // The 38 the install's archives use, and the archives' own, as
    // resources.md lists them.
    const std::vector<std::pair<uint16_t, std::string>> used = {
        {3, "tga"},    {4, "wav"},    {2002, "mdl"}, {2009, "nss"}, {2010, "ncs"}, {2012, "are"}, {2014, "ifo"},
        {2015, "bic"}, {2016, "wok"}, {2017, "2da"}, {2022, "txi"}, {2023, "git"}, {2024, "bti"}, {2025, "uti"},
        {2026, "btc"}, {2027, "utc"}, {2029, "dlg"}, {2030, "itp"}, {2032, "utt"}, {2035, "uts"}, {2036, "ltr"},
        {2038, "fac"}, {2040, "ute"}, {2042, "utd"}, {2044, "utp"}, {2047, "gui"}, {2051, "utm"}, {2052, "dwk"},
        {2053, "pwk"}, {2056, "jrl"}, {2058, "utw"}, {2060, "ssf"}, {3000, "lyt"}, {3001, "vis"}, {3003, "pth"},
        {3004, "lip"}, {3007, "tpc"}, {3008, "mdx"}, {2011, "mod"}, {2018, "tlk"}, {2057, "sav"}, {2061, "hak"},
        {2062, "nwm"}, {2063, "bik"}, {3002, "rim"}, {9997, "erf"}, {9998, "bif"}, {9999, "key"},
    };
    for (const auto &[number, extension] : used) {
        CHECK(resourceExtension(number) == extension);
        CHECK(resourceTypeOf(extension) == number);
    }

    CHECK(resourceExtension(3) == "tga");
    CHECK(resourceExtension(2017) == "2da");
    CHECK(resourceExtension(3007) == "tpc");
    CHECK(resourceExtension(kResourceTypeNone).empty());
    CHECK(resourceExtension(4000).empty());
    CHECK(resourceTypeOf("TGA") == 3);
    CHECK(resourceTypeOf("bwm") == 3005);
    CHECK(resourceTypeOf("Mdx") == 3008);
    CHECK(resourceTypeOf("xyz") == kResourceTypeNone);
    CHECK(resourceTypeOf("") == kResourceTypeNone);
    CHECK(resourceTypeOf("4000") == 4000);
    CHECK(resourceTypeOf("65536") == kResourceTypeNone);

    CHECK(resourceName("m01aa", 2012) == "m01aa.are");
    CHECK(resourceName("x", 4000) == "x.4000");
    CHECK(resourceName("x", kResourceTypeNone) == "x.65535");

    std::string resref;
    uint16_t type = 0;
    CHECK(parseResourceName("p_hk-47_atk1.MDL", resref, type) && resref == "p_hk-47_atk1" && type == 2002);
    CHECK(parseResourceName("LMA_tech01 copy.tpc", resref, type) && resref == "LMA_tech01 copy" && type == 3007);
    CHECK(parseResourceName("x.4000", resref, type) && resref == "x" && type == 4000);
    CHECK(parseResourceName("x.65535", resref, type) && type == kResourceTypeNone);
    CHECK(parseResourceName("a.b.tga", resref, type) && resref == "a.b" && type == 3);
    CHECK(!parseResourceName("noextension", resref, type));
    CHECK(!parseResourceName(".tga", resref, type));
    CHECK(!parseResourceName("a.xyz", resref, type));
    CHECK(!parseResourceName("a.", resref, type));

    CHECK(resourceKey("FX_droid01", 2002) == resourceKey("fx_droid01", 2002));
    CHECK(resourceKey("fx_droid01", 2002) != resourceKey("fx_droid01", 3008));

    const uint8_t full[16] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p'};
    CHECK(readResRef(full) == "abcdefghijklmnop");
    const uint8_t shortName[16] = {'r'};
    CHECK(readResRef(shortName) == "r");
}

const std::vector<Res> kFirstBIF = {
    {"acbonus", 2017, text("2DA V2.b\n")},
    {"chrome1", 3, text("tga bytes")},
    {"empty", 3008, {}},
};
const std::vector<Res> kSecondBIF = {
    {"k_inc_generic", 2010, text("NCS V1.0B")},
    {"k_inc_generic", 2009, text("// source")},
};

void writeInstall(const std::filesystem::path &tmp) {
    // The key's name in other case than the file's, as on a case-blind disc.
    writeFile(tmp / "chitin.key", makeKey({{"data\\First.bif", kFirstBIF}, {"data\\second.bif", kSecondBIF}}));
    writeFile(tmp / "data" / "first.bif", makeBIF(kFirstBIF, 0));
    writeFile(tmp / "data" / "second.bif", makeBIF(kSecondBIF, 1));
}

void testKey(const std::filesystem::path &tmp) {
    writeInstall(tmp);
    KeyArchive key;
    CHECK(!key.open(tmp / "chitin.key"));
    CHECK(key.describe() == (tmp / "chitin.key").generic_string());
    const KeyFile &file = key.key();
    CHECK(file.buildYear() == 103 && file.buildDay() == 309);
    CHECK(file.bifs().size() == 2);
    CHECK(file.bifs()[0].name == "data\\First.bif" && file.bifs()[0].drives == 1);
    CHECK(file.bifs()[1].size == makeBIF(kSecondBIF, 1).size());
    CHECK(file.resources().size() == 5);
    CHECK(file.resources()[3].resref == "k_inc_generic" && file.resources()[3].bif() == 1 &&
          file.resources()[3].index() == 0);
    // 12 bits and 20, as BioWare documents them, where the program keeps 10
    // and 14: the two differ only past 1,024 BIFs or 16,384 resources in one.
    KeyFile::Resource wide;
    wide.id = 0xc0104005;
    CHECK(wide.bif() == 0xc01 && wide.index() == 0x04005);

    const std::vector<std::string> names = key.list();
    CHECK(names.size() == 5);
    CHECK(names.size() == 5 && names[0] == "acbonus.2da" && names[4] == "k_inc_generic.nss");
    CHECK(key.has("ACBONUS.2DA") && key.has("chrome1.tga") && !key.has("chrome1.txi") && !key.has("chrome1"));
    CHECK(readBack(key, "Chrome1.TGA") == text("tga bytes"));
    CHECK(readBack(key, "k_inc_generic.ncs") == text("NCS V1.0B"));
    CHECK(readBack(key, "k_inc_generic.nss") == text("// source"));
    Bytes out = {1, 2, 3};
    CHECK(!key.read("empty.mdx", out) && out.empty());
    CHECK(key.read("missing.2da", out));

    const KeyFile::Resource *r = key.find("CHROME1", 3);
    CHECK(r && r->resref == "chrome1");
    BIFFile::Resource entry;
    CHECK(r && !key.locate(*r, entry));
    CHECK(entry.size == 9 && entry.type == 3 && entry.id == 1);
    CHECK(entry.offset == kBIFHeaderSize + 3 * kBIFResourceSize + 9);
    CHECK(key.bifPath(0) == tmp / "data" / "first.bif");
    Error err;
    const BIFFile *bif = key.bifFile(1, err);
    CHECK(bif && bif->resources().size() == 2 && bif->fixedResources() == 0);
    CHECK(bif && !bif->read(1, out) && out == text("// source"));
    CHECK(bif && bif->read(2, out));

    // The key and BIFs as a SearchSet member.
    SearchSet set;
    auto owned = std::make_unique<KeyArchive>();
    CHECK(!owned->open(tmp / "chitin.key"));
    set.add(std::move(owned), 0);
    CHECK(set.has("acbonus.2da"));
    CHECK(set.read("acbonus.2da", out).ok && out == text("2DA V2.b\n"));
}

// Tables where the headers say, not where the game's files have them.
void testMovedTables(const std::filesystem::path &tmp) {
    writeFile(tmp / "chitin.key", makeKey({{"data\\first.bif", kFirstBIF}, {"data\\second.bif", kSecondBIF}}, 12));
    writeFile(tmp / "data" / "first.bif", makeBIF(kFirstBIF, 0, 36));
    writeFile(tmp / "data" / "second.bif", makeBIF(kSecondBIF, 1, 4));
    KeyArchive key;
    CHECK(!key.open(tmp / "chitin.key"));
    CHECK(key.key().bifs().size() == 2 && key.key().bifs()[1].name == "data\\second.bif");
    CHECK(key.list().size() == 5);
    CHECK(readBack(key, "chrome1.tga") == text("tga bytes"));
    CHECK(readBack(key, "k_inc_generic.nss") == text("// source"));

    const std::vector<Res> res = {{"a", 3007, text("aaaa")}, {"b", 2022, text("bb")}};
    writeFile(tmp / "reversed.erf", makeERF("ERF ", res, {{0, "English"}}, true));
    ERFArchive erf;
    CHECK(!erf.open(tmp / "reversed.erf"));
    CHECK(erf.strings().size() == 1 && erf.strings()[0].text == "English");
    CHECK(erf.list() == (std::vector<std::string>{"b.txi", "a.tpc"}));
    CHECK(readBack(erf, "a.tpc") == text("aaaa") && readBack(erf, "b.txi") == text("bb"));

    writeFile(tmp / "moved.rim", makeRIM(res, 0, 40));
    RIMArchive rim;
    CHECK(!rim.open(tmp / "moved.rim"));
    CHECK(rim.list() == (std::vector<std::string>{"a.tpc", "b.txi"}));
    CHECK(readBack(rim, "b.txi") == text("bb"));
}

// A BIF is opened only when one of its resources is read.
void testKeyBIFsOnDemand(const std::filesystem::path &tmp) {
    writeInstall(tmp);
    std::filesystem::remove(tmp / "data" / "second.bif");
    KeyArchive key;
    CHECK(!key.open(tmp / "chitin.key"));
    CHECK(key.has("k_inc_generic.ncs"));
    CHECK(readBack(key, "acbonus.2da") == text("2DA V2.b\n"));
    Bytes out;
    const Error err = key.read("k_inc_generic.ncs", out);
    CHECK(err && err.message.find("data\\second.bif") != std::string::npos);
    // Once it's there, it's read.
    writeFile(tmp / "data" / "second.bif", makeBIF(kSecondBIF, 1));
    CHECK(readBack(key, "k_inc_generic.ncs") == text("NCS V1.0B"));
}

void testERF(const std::filesystem::path &tmp) {
    const std::vector<Res> res = {
        {"lbl_menudarr", 2022, text("mipmap 0\n")},
        {"LMA_tech01 copy", 3007, text("TPC bytes")},
        {"empty", 3004, {}},
    };
    for (const char *signature : {"ERF ", "MOD ", "HAK "}) {
        const std::filesystem::path path = tmp / (std::string(signature, 3) + ".erf");
        writeFile(path, makeERF(signature, res, {{0, "English"}, {2, "Deutsch"}}));
        ERFArchive erf;
        CHECK(!erf.open(path));
        CHECK(erf.signature() == signature);
        CHECK(erf.buildYear() == 103 && erf.buildDay() == 145 && erf.descriptionStrRef() == 0xcdcdcdcd);
        CHECK(erf.strings().size() == 2);
        CHECK(erf.strings().size() == 2 && erf.strings()[1].language == 2 && erf.strings()[1].text == "Deutsch");
        CHECK(erf.entries().size() == 3);
        // In the key list's order, each with the resource its id names.
        CHECK(erf.entries().size() == 3 && erf.entries()[0].resref == "empty" && erf.entries()[0].id == 2);
        CHECK(erf.list() == (std::vector<std::string>{"empty.lip", "LMA_tech01 copy.tpc", "lbl_menudarr.txi"}));
        CHECK(readBack(erf, "lma_tech01 COPY.tpc") == text("TPC bytes"));
        CHECK(readBack(erf, "lbl_menudarr.txi") == text("mipmap 0\n"));
        const ResourceArchive::Entry *e = erf.find("EMPTY", 3004);
        Bytes out = {1};
        CHECK(e && e->size == 0 && !erf.read(*e, out) && out.empty());
        CHECK(!erf.has("empty.tpc"));
    }

    // An empty description, last, ends where the descriptions do.
    writeFile(tmp / "untitled.erf", makeERF("ERF ", res, {{0, "English"}, {1, ""}}));
    ERFArchive untitled;
    CHECK(!untitled.open(tmp / "untitled.erf"));
    CHECK(untitled.strings().size() == 2 && untitled.strings()[1].language == 1 && untitled.strings()[1].text.empty());

    // A header and nothing else, as 14 of the MOD files are.
    writeFile(tmp / "empty.mod", makeERF("MOD ", {}));
    ERFArchive empty;
    CHECK(!empty.open(tmp / "empty.mod") && empty.entries().empty() && empty.list().empty());
}

void testRIM(const std::filesystem::path &tmp) {
    const std::vector<Res> res = {
        {"m12ab", 2012, text("ARE V3.2")},
        {"m12ab", 2023, text("GIT V3.2")},
        {"module", 2014, text("IFO V3.2")},
        {"3", 2058, {}},
    };
    writeFile(tmp / "M12ab.rim", makeRIM(res));
    RIMArchive rim;
    CHECK(!rim.open(tmp / "M12ab.rim"));
    CHECK(rim.word20() == 0);
    CHECK(rim.entries().size() == 4);
    CHECK(rim.list() == (std::vector<std::string>{"m12ab.are", "m12ab.git", "module.ifo", "3.utw"}));
    CHECK(readBack(rim, "M12AB.GIT") == text("GIT V3.2"));
    CHECK(readBack(rim, "module.ifo") == text("IFO V3.2"));
    Bytes out;
    CHECK(!rim.read("3.utw", out) && out.empty());
    CHECK(rim.find("module", 2014) && rim.find("module", 2014)->id == 2);

    writeFile(tmp / "globaldx.rim", makeRIM({{"fx_droid01", 3008, text("mdx")}}, 1));
    CHECK(!rim.open(tmp / "globaldx.rim") && rim.word20() == 1 && rim.entries().size() == 1);
    CHECK(readBack(rim, "FX_droid01.mdx") == text("mdx"));
}

// The names of types the table hasn't, and of a resref and type twice.
void testNames(const std::filesystem::path &tmp) {
    writeFile(tmp / "odd.rim", makeRIM({{"x", 4000, text("first")}, {"X", 4000, text("second")}, {"y", 3, {}}}));
    RIMArchive rim;
    CHECK(!rim.open(tmp / "odd.rim"));
    CHECK(rim.list() == (std::vector<std::string>{"x.4000", "y.tga"}));
    CHECK(readBack(rim, "X.4000") == text("first"));
    CHECK(rim.has("y.3"));

    const std::vector<Res> twice = {{"acbonus", 2017, text("first")}, {"ACBONUS", 2017, text("second")}};
    writeFile(tmp / "chitin.key", makeKey({{"data\\twice.bif", twice}}));
    writeFile(tmp / "data" / "twice.bif", makeBIF(twice, 0));
    KeyArchive key;
    CHECK(!key.open(tmp / "chitin.key"));
    CHECK(key.key().resources().size() == 2);
    CHECK(key.list() == (std::vector<std::string>{"acbonus.2da"}));
    CHECK(readBack(key, "ACBONUS.2da") == text("first"));
}

void testKeyRejects(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "chitin.key";
    const Bytes good = makeKey({{"data\\first.bif", kFirstBIF}, {"data\\second.bif", kSecondBIF}});
    auto rejects = [&](const Bytes &data, const std::string &why) {
        writeFile(path, data);
        KeyArchive key;
        const Error err = key.open(path);
        CHECK(failsWith(err, path, why));
        CHECK(key.key().bifs().empty() && key.key().resources().empty() && key.list().empty());
    };
    rejects(Bytes(good.begin(), good.begin() + 40), "too short");
    Bytes b = good;
    put(b, 0, "KEX ", 4);
    rejects(b, "signature is \"KEX \"");
    b = good;
    put(b, 4, "V1.1", 4);
    rejects(b, "version is \"V1.1\"");
    b = good;
    put32(b, 8, 100000);
    rejects(b, "BIF table runs past the end");
    b = good;
    put32(b, kKeyHeaderSize + kKeyBIFSize + 4, uint32_t(good.size() - 4));
    rejects(b, "BIF 1's name runs past the end");
    // 12 times this is 52 short of 2^32: in 32 bits the table would end at 52.
    b = good;
    put32(b, 8, 0xffffffff);
    rejects(b, "BIF table runs past the end");
    b = good;
    put32(b, kKeyHeaderSize + kKeyBIFSize + 4, 0xffffffff);
    rejects(b, "BIF 1's name runs past the end");
    b = good;
    put32(b, 12, 1000);
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, 12, 0x80000000); // 22 times this is 0 in 32 bits
    rejects(b, "resource table runs past the end");
    rejects(Bytes(good.begin(), good.end() - 1), "resource table runs past the end");
    b = good;
    put32(b, readLE32(&good[20]) + 18, 2u << 20);
    rejects(b, "acbonus.2da's BIF, 2, is past the key's 2");
    CHECK(failsWith(KeyFile().open(tmp / "none.key"), tmp / "none.key", "Can't open"));

    // An index past its BIF's table fails on reading.
    writeInstall(tmp);
    b = good;
    put32(b, readLE32(&good[20]) + 18, 7);
    writeFile(path, b);
    KeyArchive key;
    CHECK(!key.open(path));
    Bytes out;
    CHECK(failsWith(key.read("acbonus.2da", out), path, "acbonus.2da's index, 7, is past the 3 resources of"));
    CHECK(readBack(key, "chrome1.tga") == text("tga bytes"));

    // A BIF with no name, at the end of the key, is found when it's read.
    b = good;
    put32(b, kKeyHeaderSize + kKeyBIFSize + 4, uint32_t(good.size()));
    put16(b, kKeyHeaderSize + kKeyBIFSize + 8, 0);
    writeFile(path, b);
    KeyArchive unnamed;
    CHECK(!unnamed.open(path) && unnamed.key().bifs()[1].name.empty());
    CHECK(failsWith(unnamed.read("k_inc_generic.ncs", out), path, "isn't a file in its folder"));
    CHECK(readBack(unnamed, "chrome1.tga") == text("tga bytes"));

    // A BIF's name that reaches out of the key's folder isn't followed.
    writeFile(tmp / "outside.bif", makeBIF(kFirstBIF, 0));
    writeFile(tmp / "sub" / "chitin.key", makeKey({{"..\\outside.bif", kFirstBIF}}));
    KeyArchive outside;
    CHECK(!outside.open(tmp / "sub" / "chitin.key"));
    CHECK(failsWith(outside.read("acbonus.2da", out), tmp / "sub" / "chitin.key", "isn't a file in its folder"));
}

void testBIFRejects(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "data" / "first.bif";
    const Bytes good = makeBIF(kFirstBIF, 0);
    auto rejects = [&](const Bytes &data, const std::string &why) {
        writeFile(path, data);
        BIFFile bif;
        CHECK(failsWith(bif.open(path), path, why));
        CHECK(bif.resources().empty());
    };
    rejects(Bytes(good.begin(), good.begin() + 12), "too short");
    Bytes b = good;
    put(b, 0, "BIFX", 4);
    rejects(b, "signature is \"BIFX\"");
    b = good;
    put(b, 4, "V1.1", 4);
    rejects(b, "version is \"V1.1\"");
    b = good;
    put32(b, 8, 1000);
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, 8, 0x10000000); // 16 times this is 0 in 32 bits
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, 16, 0xfffffff0); // its 3 entries end at 0x20 in 32 bits
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, kBIFHeaderSize + kBIFResourceSize + 8, 1000);
    rejects(b, "resource 1 runs past the end");
    b = good;
    // Its end, 0x10 in 32 bits, is inside the file.
    put32(b, kBIFHeaderSize + kBIFResourceSize + 4, 0xfffffff0);
    put32(b, kBIFHeaderSize + kBIFResourceSize + 8, 0x20);
    rejects(b, "resource 1 runs past the end");
    rejects(Bytes(good.begin(), good.end() - 1), "resource 1 runs past the end");

    // Through the key, which names the BIF in its message.
    b = good;
    put(b, 0, "\x01\x02\x03\x04", 4);
    writeFile(path, b);
    writeFile(tmp / "chitin.key", makeKey({{"data\\first.bif", kFirstBIF}}));
    KeyArchive key;
    CHECK(!key.open(tmp / "chitin.key"));
    Bytes out;
    const Error err = key.read("acbonus.2da", out);
    CHECK(failsWith(err, path, "signature is 01 02 03 04"));
    CHECK(err.message.find("data\\first.bif") != std::string::npos);
}

void testERFRejects(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "swpc_tex_gui.erf";
    const std::vector<Res> res = {{"a", 3007, text("aaaa")}, {"b", 3007, text("bb")}};
    const Bytes good = makeERF("ERF ", res, {{0, "text"}});
    auto rejects = [&](const Bytes &data, const std::string &why) {
        writeFile(path, data);
        ERFArchive erf;
        CHECK(failsWith(erf.open(path), path, why));
        CHECK(erf.entries().empty() && erf.strings().empty() && erf.signature().empty());
    };
    rejects(Bytes(good.begin(), good.begin() + 100), "too short");
    Bytes b = good;
    put(b, 0, "SAV ", 4);
    rejects(b, "signature is \"SAV \"");
    b = good;
    put(b, 4, "V1.1", 4);
    rejects(b, "version is \"V1.1\"");
    b = good;
    put32(b, 12, 100000);
    rejects(b, "descriptions run past the end");
    b = good;
    put32(b, kERFHeaderSize + 4, 100);
    rejects(b, "descriptions run past their 12 bytes");
    b = good;
    put32(b, kERFHeaderSize + 4, 0xfffffffc);
    rejects(b, "descriptions run past their 12 bytes");
    b = good;
    put32(b, 8, 2);
    rejects(b, "descriptions run past their 12 bytes");
    b = good;
    put32(b, 24, uint32_t(good.size() - 10));
    rejects(b, "key list runs past the end");
    b = good;
    put32(b, 28, uint32_t(good.size() - 10));
    rejects(b, "resource list runs past the end");
    b = good;
    put32(b, 16, 0x20000000); // 24 and 8 times this are 0 in 32 bits
    rejects(b, "key list runs past the end");
    b = good;
    const size_t resourcesAt = readLE32(&good[28]);
    put32(b, resourcesAt + kERFResourceSize + 4, 1000);
    rejects(b, "b.tpc runs past the end");
    b = good;
    put32(b, resourcesAt + kERFResourceSize, 0xfffffff0);
    put32(b, resourcesAt + kERFResourceSize + 4, 0x20);
    rejects(b, "b.tpc runs past the end");
    rejects(Bytes(good.begin(), good.end() - 1), "b.tpc runs past the end");
    b = good;
    put32(b, readLE32(&good[24]) + 16, 2);
    rejects(b, "b.tpc's id, 2, is past the resource list's 2");
}

void testRIMRejects(const std::filesystem::path &tmp) {
    const std::filesystem::path path = tmp / "m12ab_s.rim";
    const Bytes good = makeRIM({{"a", 2010, text("NCS V1.0")}, {"b", 2027, text("UTC V3.2")}});
    auto rejects = [&](const Bytes &data, const std::string &why) {
        writeFile(path, data);
        RIMArchive rim;
        CHECK(failsWith(rim.open(path), path, why));
        CHECK(rim.entries().empty());
    };
    rejects(Bytes(good.begin(), good.begin() + 119), "too short");
    Bytes b = good;
    put(b, 0, "ERF ", 4);
    rejects(b, "signature is \"ERF \"");
    b = good;
    put(b, 4, "V2.0", 4);
    rejects(b, "version is \"V2.0\"");
    b = good;
    put32(b, 12, 1000);
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, 12, 0x08000000); // 32 times this is 0 in 32 bits
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, 16, 0xffffffe0);
    put32(b, 12, 1);
    rejects(b, "resource table runs past the end");
    b = good;
    put32(b, kRIMHeaderSize + kRIMEntrySize + 24, uint32_t(good.size()));
    rejects(b, "b.utc runs past the end");
    b = good;
    put32(b, kRIMHeaderSize + kRIMEntrySize + 24, 0xfffffff0);
    put32(b, kRIMHeaderSize + kRIMEntrySize + 28, 0x20);
    rejects(b, "b.utc runs past the end");
    // The 16 NULs after it, and one of its bytes.
    rejects(Bytes(good.begin(), good.end() - 17), "b.utc runs past the end");
}

} // namespace

static const reluva::test::Suite
    kSuite("odyssey.unit.archives",
           {
               {"types", [](const std::filesystem::path &) { testTypes(); }},
               {"key and BIFs", [](const std::filesystem::path &tmp) { testKey(tmp); }},
               {"BIFs opened on demand", [](const std::filesystem::path &tmp) { testKeyBIFsOnDemand(tmp); }},
               {"tables moved", [](const std::filesystem::path &tmp) { testMovedTables(tmp); }},
               {"ERF, MOD and HAK", [](const std::filesystem::path &tmp) { testERF(tmp); }},
               {"RIM", [](const std::filesystem::path &tmp) { testRIM(tmp); }},
               {"names", [](const std::filesystem::path &tmp) { testNames(tmp); }},
               {"key rejects", [](const std::filesystem::path &tmp) { testKeyRejects(tmp); }},
               {"BIF rejects", [](const std::filesystem::path &tmp) { testBIFRejects(tmp); }},
               {"ERF rejects", [](const std::filesystem::path &tmp) { testERFRejects(tmp); }},
               {"RIM rejects", [](const std::filesystem::path &tmp) { testRIMRejects(tmp); }},
           });
