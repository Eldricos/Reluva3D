// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's resource files: the container, the texts and the
// places in them, and the game's files opened together.

#include "engines/carmen/formats/place.h"
#include "engines/carmen/formats/resources.h"
#include "engines/carmen/formats/text.h"
#include "engines/carmen/game_data.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::carmen;

namespace {

void testContainer() {
    const std::vector<uint8_t> file = test::makeResourceFile({{5, {1, 2, 3}}, {9, {4}}, {500, {5, 6}}});
    ResourceFile read;
    CHECK(!read.parse(file) && read.entries().size() == 3);
    CHECK(read.get(5).size() == 3 && read.get(9).size() == 1 && read.get(9)[0] == 4 && read.get(500)[1] == 6);
    CHECK(read.get(4).empty() && read.get(6).empty() && read.get(501).empty());

    // Any one byte wrong is noticed, but for an id's, and so is any part missing.
    const size_t index = file.size() - 2 - size_t(3) * 8;
    for (size_t i = 0; i < file.size(); ++i) {
        std::vector<uint8_t> bad = file;
        bad[i] ^= 0x40;
        const bool id = i >= index + 2 && (i - index - 2) % 8 < 2;
        CHECK(id || read.parse(bad));
    }
    for (size_t size = 0; size < file.size(); ++size)
        CHECK(read.parse({file.begin(), file.begin() + ptrdiff_t(size)}));
    // The ids have to be in order.
    std::vector<uint8_t> bad = file;
    bad[index + 2] = 9;
    CHECK(read.parse(bad));
    test::eachDamaged(file, 2000, [](const std::vector<uint8_t> &damaged) {
        ResourceFile any;
        (void)any.parse(damaged); // either will do, as long as it ends
    });
}

void testTexts() {
    TextList list;
    // The count is of those to choose from: there can be more.
    CHECK(!readTexts(test::joined({{1}, test::textBytes("one"), test::textBytes(""), test::textBytes("three")}), list));
    CHECK(list.count == 1 && list.strings == std::vector<std::string>({"one", "", "three"}));
    CHECK(readTexts(std::vector<uint8_t>{1}, list) && readTexts(std::vector<uint8_t>{1, 'a'}, list));

    const TextList dictionary{3, {"", " the ", "ing", "never"}};
    CHECK(writeOut("Look\xfd at\xfe"
                   "door",
                   dictionary) == "Looking at the door");
    // Past its count, or its strings, there's nothing.
    CHECK(writeOut("a\xfc"
                   "b\x80"
                   "c",
                   dictionary) == "abc");
    CHECK(writeOut("a\xfe"
                   "b",
                   {100, {}}) == "ab");
    CHECK(writeOut("To\xfe\xff\x0b!", dictionary, {{11, "sea\xfd"}}) == "To the seaing!");
    CHECK(writeOut("a\xff\x02"
                   "b\xff",
                   dictionary) == "ab");
    // A name in a name, and one that holds itself, which ends.
    CHECK(writeOut("\xff\x01", dictionary, {{1, "<\xff\x02>"}, {2, "x"}}) == "<x>");
    CHECK(writeOut("\xff\x01", dictionary, {{1, "o\xff\x01"}}).size() < 20);

    CHECK(fillIn("%s of %s, %d", {"one", "two", "3"}) == "one of two, 3" &&
          fillIn("50% of %s%", {"it"}) == "50% of it%");
    CHECK(fillIn("%s%s", {"one"}) == "one" && fillIn("", {"one"}).empty());
}

void testPlaces(const std::filesystem::path &tmp) {
    test::makeCarmen(tmp);
    ResourceFile file;
    CHECK(!file.open(tmp / "COUNTRY.DAT"));
    Place place;
    CHECK(!readPlace(file, 7, place));
    CHECK(place.era == 3 && place.objectPalette == 1 && place.country == "Country 7");
    CHECK(place.picture.width == 4 && place.colors[2].g == (7 << 2) && place.descriptions.strings.size() == 1);
    CHECK(place.treasures.size() == 1 && place.treasures[0].year == 1500 && place.treasures[0].words == "a crown");
    CHECK(place.clues[0].size() == 1 && place.clues[1].size() == 2 && place.clues[1][1].words == "had gone");
    CHECK(place.objects.size() == 1 && place.objects[0].year == 1505 && place.objects[0].words == "a map");
    CHECK(place.shown.year == 1504 && place.shown.name == "a lamp" && place.shown.where == "Where" &&
          place.shown.when == "When" && place.shown.picture.height == 2);
    CHECK(readPlace(file, kPlaces, place));

    // Each part wrong in its own way, or missing.
    std::map<uint16_t, std::vector<uint8_t>> parts;
    for (int i = 0; i < 9; ++i) {
        const auto bytes = file.get(uint16_t(placeId(0) + i));
        parts[uint16_t(placeId(0) + i)].assign(bytes.begin(), bytes.end());
    }
    const auto fails = [&](int part, const std::vector<uint8_t> &bytes) {
        auto wrong = parts;
        wrong[uint16_t(placeId(0) + part)] = bytes;
        ResourceFile bad;
        return !bad.parse(test::makeResourceFile(wrong)) && readPlace(bad, 0, place);
    };
    for (int i = 0; i < 9; ++i)
        CHECK(fails(i, {}));
    CHECK(fails(0, test::joined({{4, 0}, test::textBytes("Nowhere")})));     // a fifth era
    CHECK(fails(5, test::joined({{1}, test::textBytes("150 a crown")})));    // no year
    CHECK(fails(6, test::joined({{2}, test::textBytes("1500one of two")}))); // fewer than its count
    CHECK(fails(8, test::joined({{2}, test::textBytes("1504"), test::textBytes("1505a map")})));
    // One that can't be read leaves the last as it was.
    CHECK(place.country == "Country 7");
}

void testGame(const std::filesystem::path &tmp) {
    const std::vector<Release> known = {test::makeCarmen(tmp / "game")};
    GameData data;
    CHECK(!data.open(known, tmp / "game"));
    CHECK(data.program().text(Text::kAbout) == "Made up\rVersion test" && data.program().font().characters.size() == 3);
    CHECK(data.resources().size() == 11 + size_t(kPlaces) * 9 + 1 + 2 + 4);
    CHECK(data.writeOut("Look\xfd") == "Looking");

    // Each kind, by its file and id; and each picture's colours, told apart by their green.
    std::map<std::pair<DataFile, uint16_t>, Resource> all;
    for (const Resource &resource : data.resources())
        all[{resource.file, resource.id}] = resource;
    const auto is = [&](DataFile file, uint16_t id, ResourceKind kind, uint16_t set = 0) {
        const Resource &resource = all[{file, id}];
        return resource.kind == kind && resource.set == set && !data.bytes(resource).empty();
    };
    CHECK(is(DataFile::kInterface, 1, ResourceKind::kInstruments));
    CHECK(is(DataFile::kInterface, 40, ResourceKind::kPictureSet));
    CHECK(is(DataFile::kInterface, 42, ResourceKind::kPicture, 40));
    CHECK(is(DataFile::kInterface, 71, ResourceKind::kPicture));
    CHECK(is(DataFile::kInterface, 6500, ResourceKind::kPalettes));
    CHECK(is(DataFile::kInterface, 7001, ResourceKind::kDictionary));
    CHECK(is(DataFile::kInterface, 7050, ResourceKind::kTexts));
    CHECK(is(DataFile::kPlaces, 1000, ResourceKind::kPlace) && is(DataFile::kPlaces, 1101, ResourceKind::kPalettes));
    CHECK(is(DataFile::kPlaces, 1103, ResourceKind::kPicture) && is(DataFile::kPlaces, 1104, ResourceKind::kTexts));
    CHECK(is(DataFile::kBubbles, 65477, ResourceKind::kPicture, 65476));
    CHECK(is(DataFile::kSpeaker, 10005, ResourceKind::kSpeakerSound));
    CHECK(is(DataFile::kDigitised2, 10260, ResourceKind::kDigitisedSound));
    CHECK(is(DataFile::kTunes, 11000, ResourceKind::kTune));
    const auto green = [&](DataFile file, uint16_t id) { return data.colorsOf(all[{file, id}])[0].g >> 2; };
    CHECK(green(DataFile::kInterface, 41) == 2);                                           // its set's
    CHECK(green(DataFile::kInterface, 71) == 10 && green(DataFile::kInterface, 72) == 11); // the staff's own
    CHECK(green(DataFile::kSuspects, 850) == 15);                                          // the suspects'
    CHECK(green(DataFile::kPlaces, 1302) == 3 && green(DataFile::kPlaces, 1303) == 21);    // the place's, the object's
    CHECK(green(DataFile::kBubbles, 65477) == 1);                                          // the program's

    // Another release, or none.
    CHECK(data.open(releases(), tmp / "game") && data.open(known, tmp / "nowhere"));
    // A set without its last picture.
    std::vector<Release> lacking = known;
    writeFile(tmp / "game" / "BUBBLE.DAT", test::makeResourceFile({{65476, {2, 1}}, {65477, test::makePicture()}}));
    for (ReleaseFile &file : lacking[0].files)
        if (file.name == "BUBBLE.DAT") {
            file.size = int64_t(std::filesystem::file_size(tmp / "game" / file.name));
            file.startMd5 = fs::md5File(tmp / "game" / file.name, kDetectionHashBytes).value_or("");
        }
    const Error err = data.open(lacking, tmp / "game");
    CHECK(err && err.message == "BUBBLE.DAT: The set of pictures 65476 lacks some");
}

} // namespace

static const test::Suite kSuite("carmen.unit.resources",
                                {{"container", [](const std::filesystem::path &) { testContainer(); }},
                                 {"texts", [](const std::filesystem::path &) { testTexts(); }},
                                 {"places", testPlaces},
                                 {"game", testGame}});
