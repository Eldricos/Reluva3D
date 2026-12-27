// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Microsoft cabinets (common/cabinet.h), built by the test.

#include "common/bytes.h"
#include "common/cabinet.h"
#include "common/iso9660.h"

#include "tests/support/cabinet_writer.h"
#include "tests/support/damage.h"
#include "tests/support/iso_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using test::CabCut;
using test::CabFile;
using test::CabFolder;
using test::CabLayout;

// Text that repeats, so that MSZIP's blocks copy from those before them.
std::vector<uint8_t> text(size_t n, int seed) {
    std::string out;
    for (int i = 0; out.size() < n; ++i)
        out += "line " + std::to_string((i * seed) % 37) + " of file " + std::to_string(seed) + "\n";
    out.resize(n);
    return {out.begin(), out.end()};
}

std::vector<CabFolder> sample() {
    return {{{{"a.txt", text(2500, 1)}, {"empty.txt", {}}, {"b.txt", text(4100, 2)}}, 1},
            {{{"c.txt", text(300, 3)}, {"d.txt", text(7000, 4)}}, 1},
            {{{"plain\\e.bin", text(1500, 5)}}, 0},
            {{{"f.txt", text(9000, 6)}, {"g.txt", text(800, 7)}}, 1},
            // Past MSZIP's 32 KiB of history.
            {{{"big.txt", text(100000, 8)}, {"after.txt", text(5000, 9)}}, 1}};
}

std::vector<CabinetVolume> write(const std::filesystem::path &dir, const std::vector<std::vector<uint8_t>> &cabs,
                                 const CabLayout &layout) {
    std::filesystem::create_directories(dir);
    std::vector<CabinetVolume> volumes;
    for (size_t i = 0; i < cabs.size(); ++i) {
        test::writeFile(dir / layout.names[i], cabs[i]);
        volumes.push_back({layout.names[i], dir / layout.names[i], std::nullopt, 0, cabs[i].size(), nullptr});
    }
    return volumes;
}

// Every file of `folders` read back from `set`: in order with one reader,
// then each alone, then backwards with one reader.
void checkFiles(const std::shared_ptr<const CabinetSet> &set, const std::vector<CabFolder> &folders) {
    std::vector<const CabFile *> files;
    for (const CabFolder &f : folders)
        for (const CabFile &file : f.files)
            files.push_back(&file);
    CHECK(set->files.size() == files.size());
    if (set->files.size() != files.size())
        return;
    CabinetReader reader(set);
    for (size_t i = 0; i < files.size(); ++i) {
        CHECK(set->files[i].name == files[i]->name && set->find(files[i]->name) == long(i));
        std::vector<uint8_t> out;
        CHECK(!reader.extract(i, [&](const uint8_t *d, size_t n) {
            out.insert(out.end(), d, d + n);
            return Error::success();
        }));
        CHECK(out == files[i]->data);
        CHECK(!extractCabinetFile(set, i, out) && out == files[i]->data);
    }
    for (size_t i = files.size(); i-- > 0;) {
        std::vector<uint8_t> out;
        CHECK(!reader.extract(i, [&](const uint8_t *d, size_t n) {
            out.insert(out.end(), d, d + n);
            return Error::success();
        }) && out == files[i]->data);
    }
}

// LZX folders: x86 calls translated, blocks of each type, a smaller
// window, and one beside an MSZIP folder.
std::vector<CabFolder> lzxSample() {
    std::vector<CabFolder> folders = {
        {{{"program.exe", text(90000, 11)}, {"empty.dat", {}}, {"c.txt", text(5000, 12)}}, 0x1503},
        {{{"d.txt", text(40000, 13)}}, 0x1003},
        {{{"e.txt", text(3000, 14)}}, 1},
        {{{"f.txt", text(70000, 15)}, {"g.txt", text(100, 16)}}, 0x1503}};
    for (size_t at = 50; at + 5 < 90000; at += 333)
        folders[0].files[0].data[at] = 0xe8;
    return folders;
}

// How lzxSample()'s folders are packed.
CabLayout lzxLayout() {
    CabLayout layout;
    layout.lzx.resize(4);
    layout.lzx[0].translationSize = 12000000;
    layout.lzx[3].blocks = {{2, 20000}, {3, 9001}, {1, 0}};
    return layout;
}

void testLzx(const std::filesystem::path &tmp) {
    CabLayout layout = lzxLayout();
    auto set = std::make_shared<CabinetSet>();
    CHECK(!readCabinetSet(write(tmp, test::makeCabinets(lzxSample(), layout), layout), *set));
    CHECK(set->folders.size() == 4 && set->folders[0].compression == 0x1503);
    checkFiles(set, lzxSample());
    // A set of two cut inside an LZX block, as files and in memory.
    layout.cuts = {{0, 1, 300}};
    layout.names = {"Data1.cab", "Data2.cab"};
    const auto cabs = test::makeCabinets(lzxSample(), layout);
    CHECK(cabs.size() == 2);
    CHECK(!readCabinetSet(write(tmp / "set", cabs, layout), *set));
    checkFiles(set, lzxSample());
    std::vector<CabinetVolume> held;
    for (size_t i = 0; i < cabs.size(); ++i)
        held.push_back({layout.names[i], layout.names[i], std::nullopt, 0, cabs[i].size(),
                        std::make_shared<const std::vector<uint8_t>>(cabs[i])});
    CHECK(!readCabinetSet(held, *set));
    checkFiles(set, lzxSample());
    // Held in memory, but shorter than it says.
    held[1].bytes = std::make_shared<const std::vector<uint8_t>>(cabs[1].begin(), cabs[1].begin() + 100);
    CHECK(readCabinetSet(held, *set));
    // A block of an LZX folder damaged, its checksum with it: its files
    // aren't read, the other folders' are.
    std::vector<uint8_t> bad = test::makeCabinets(lzxSample(), lzxLayout())[0];
    const uint32_t firstBlock = readLE32(bad.data() + 36);
    for (size_t i = 8; i < 40; ++i)
        bad[firstBlock + i] ^= 0x5a;
    writeLE32(bad.data() + firstBlock, 0);
    CHECK(!readCabinetSet(write(tmp / "bad", {bad}, CabLayout{}), *set));
    std::vector<uint8_t> out;
    CHECK(extractCabinetFile(set, 0, out) && !extractCabinetFile(set, 3, out));
}

void testOneCabinet(const std::filesystem::path &tmp) {
    for (const size_t blockSize : {size_t(32768), size_t(1000)}) {
        CabLayout layout;
        layout.blockSize = blockSize;
        const auto cabs = test::makeCabinets(sample(), layout);
        CHECK(cabs.size() == 1);
        auto set = std::make_shared<CabinetSet>();
        CHECK(!readCabinetSet(write(tmp, cabs, layout), *set));
        CHECK(set->folders.size() == 5 && set->folders[2].compression == 0 && set->folders[0].compression == 1);
        CHECK(set->files.size() == 10 && set->files[2].offset == 2500 && set->files[2].folder == 0 &&
              set->files[3].folder == 1 && set->files[0].attributes == 0x20);
        checkFiles(set, sample());
    }
    // Reserved bytes in the header, the folders and the blocks; no checksums.
    CabLayout layout;
    layout.blockSize = 700;
    layout.headerReserve = 6;
    layout.folderReserve = 3;
    layout.blockReserve = 5;
    auto set = std::make_shared<CabinetSet>();
    CHECK(!readCabinetSet(write(tmp / "reserve", test::makeCabinets(sample(), layout), layout), *set));
    CHECK(set->blockReserve == std::vector<uint8_t>{5});
    checkFiles(set, sample());
    layout.checksums = false;
    CHECK(!readCabinetSet(write(tmp / "unchecked", test::makeCabinets(sample(), layout), layout), *set));
    checkFiles(set, sample());
}

// Six cabinets: cut in a block, between blocks of a folder with a file
// over the cut, between folders, and twice more in a folder whose first
// file runs over both.
CabLayout setLayout() {
    CabLayout layout;
    layout.blockSize = 1000;
    layout.cuts = {{0, 3, 20}, {1, 5, 0}, {3, 0, 0}, {3, 4, 17}, {3, 7, 0}};
    layout.names = {"Data1.cab", "Data11.cab", "data12.CAB", "Data13.cab", "Data14.cab", "Data15.cab"};
    return layout;
}

void testSet(const std::filesystem::path &tmp) {
    const CabLayout layout = setLayout();
    const auto cabs = test::makeCabinets(sample(), layout);
    CHECK(cabs.size() == 6);
    std::vector<CabinetVolume> volumes = write(tmp, cabs, layout);
    auto set = std::make_shared<CabinetSet>();
    CHECK(!readCabinetSet(volumes, *set));
    // Folders 0, 1 and 3 run on into the next cabinet, and are one each.
    CHECK(set->folders.size() == 5 && set->folders[0].parts.size() == 2 && set->folders[1].parts.size() == 2 &&
          set->folders[2].parts.size() == 1 && set->folders[3].parts.size() == 3 && set->folders[4].parts.size() == 1);
    checkFiles(set, sample());

    // The same on a disc's image, by Joliet's names.
    std::vector<test::IsoEntry> entries;
    std::vector<std::string> names;
    for (size_t i = 0; i < cabs.size(); ++i) {
        entries.push_back({"DATA" + std::to_string(i) + ".CAB", cabs[i]});
        names.push_back(layout.names[i]);
    }
    test::writeFile(tmp / "disc.iso", test::makeJolietIsoImage(entries, names, "DISC"));
    IsoImage iso;
    CHECK(!iso.openFile(tmp / "disc.iso", IsoImage::Names::kLong));
    std::vector<CabinetVolume> onDisc;
    for (const std::string &name : names)
        if (const IsoFile *f = iso.find(name))
            onDisc.push_back({name, iso.track().file, iso.track(), f->sector, f->size, nullptr});
    auto fromDisc = std::make_shared<CabinetSet>();
    CHECK(onDisc.size() == 6 && !readCabinetSet(onDisc, *fromDisc));
    checkFiles(fromDisc, sample());

    // Not the set, or not all of it, or not in order.
    CHECK(readCabinetSet({volumes[0], volumes[1]}, *set));
    CHECK(readCabinetSet({volumes[1], volumes[2], volumes[3], volumes[4], volumes[5]}, *set));
    CHECK(readCabinetSet({volumes[0], volumes[2], volumes[1], volumes[3], volumes[4], volumes[5]}, *set));
    std::vector<CabinetVolume> renamed = volumes;
    renamed[1].name = "Other.cab";
    CHECK(readCabinetSet(renamed, *set));
    CabLayout other = layout;
    other.set = 2222;
    std::vector<CabinetVolume> mixed = volumes;
    mixed[2] = write(tmp / "other", test::makeCabinets(sample(), other), other)[2];
    CHECK(readCabinetSet(mixed, *set));
    std::vector<std::vector<uint8_t>> moved = cabs;
    moved[3][34] = 7; // its place in the set
    CHECK(readCabinetSet(write(tmp / "moved", moved, layout), *set));
    CHECK(readCabinetSet({}, *set));
}

void testRefused(const std::filesystem::path &tmp) {
    CabLayout layout;
    layout.blockSize = 1000;
    const std::vector<uint8_t> good = test::makeCabinets(sample(), layout)[0];
    auto set = std::make_shared<CabinetSet>();
    CHECK(!readCabinetSet(write(tmp / "good", {good}, layout), *set));
    // A checksum wrong: the files of that block's folder aren't read.
    std::vector<uint8_t> bad = good;
    const uint32_t firstBlock = readLE32(bad.data() + 36);
    bad[firstBlock] ^= 1;
    CHECK(!readCabinetSet(write(tmp / "sum", {bad}, layout), *set));
    std::vector<uint8_t> out;
    CHECK(extractCabinetFile(set, 0, out) && !extractCabinetFile(set, 3, out));
    // A block's packed bytes changed, its checksum with them: not MSZIP.
    bad = good;
    bad[firstBlock + 8] = 'X';
    writeLE32(bad.data() + firstBlock, 0);
    CHECK(!readCabinetSet(write(tmp / "mszip", {bad}, layout), *set) && extractCabinetFile(set, 0, out));
    // A file past its folder's end.
    bad = good;
    writeLE32(bad.data() + readLE32(bad.data() + 16), 999999);
    CHECK(!readCabinetSet(write(tmp / "long", {bad}, layout), *set) && extractCabinetFile(set, 0, out) &&
          !extractCabinetFile(set, 3, out));
    // Quantum isn't read, nor a method cabinets haven't.
    std::vector<CabFolder> quantum = sample();
    quantum[1].compression = 0x0f02;
    CHECK(!readCabinetSet(write(tmp / "quantum", test::makeCabinets(quantum, layout), layout), *set));
    Error e = extractCabinetFile(set, 3, out);
    CHECK(e && e.message.find("Quantum") != std::string::npos && !extractCabinetFile(set, 0, out));
    quantum[1].compression = 7;
    CHECK(!readCabinetSet(write(tmp / "unknown", test::makeCabinets(quantum, layout), layout), *set));
    CHECK(extractCabinetFile(set, 3, out) && !extractCabinetFile(set, 0, out));
    // An LZX folder whose window LZX hasn't (bits 8 to 12 as 22).
    std::vector<CabFolder> lzx = lzxSample();
    lzx[1].compression = 0x1603;
    CHECK(!readCabinetSet(write(tmp / "window", test::makeCabinets(lzx, layout), layout), *set));
    CHECK(extractCabinetFile(set, 3, out) && !extractCabinetFile(set, 0, out));
    // Not a cabinet, a version not read, cut short.
    bad = good;
    bad[0] = 'X';
    CHECK(readCabinetSet(write(tmp / "magic", {bad}, layout), *set));
    bad = good;
    bad[25] = 2;
    CHECK(readCabinetSet(write(tmp / "version", {bad}, layout), *set));
    bad.assign(good.begin(), good.begin() + 300);
    CHECK(readCabinetSet(write(tmp / "short", {bad}, layout), *set));
    // A name in UTF-8, and one in the Windows code page.
    std::vector<CabFolder> names = {{{{"caf\xc3\xa9.txt", {1}, 0xa0}, {"caf\xe9.txt", {2}, 0x20}}, 1}};
    CHECK(!readCabinetSet(write(tmp / "names", test::makeCabinets(names, layout), layout), *set));
    CHECK(set->files.size() == 2 && set->files[0].name == "caf\u00e9.txt" && set->files[1].name == "caf\u00e9.txt");

    // A set's file over the cut in a block, every byte damaged in turn's worth.
    const CabLayout split = setLayout();
    const auto cabs = test::makeCabinets(sample(), split);
    test::eachDamaged(cabs[1], 100, [&](const std::vector<uint8_t> &copy) {
        std::vector<std::vector<uint8_t>> damaged = cabs;
        damaged[1] = copy;
        auto s = std::make_shared<CabinetSet>();
        if (readCabinetSet(write(tmp / "damaged", damaged, split), *s))
            return;
        CabinetReader reader(s);
        for (size_t i = 0; i < s->files.size(); ++i)
            static_cast<void>(reader.extract(i, [](const uint8_t *, size_t) { return Error::success(); }));
    });
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.cabinet", {
                                                                   {"one cabinet", testOneCabinet},
                                                                   {"a set over cabinets", testSet},
                                                                   {"LZX folders", testLzx},
                                                                   {"damaged cabinets refused", testRefused},
                                                               });
