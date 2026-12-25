// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The cut scenes' files: films, and the music.

#include "engines/jedi/formats/film.h"
#include "engines/jedi/formats/music.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/parsers.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::jedi;
using namespace reluva::test;

namespace {

void testFilm(const std::filesystem::path &) {
    const Bytes file = makeFilm(20, {{"untitled.VIEW", {{3, 0}, {18, 12, 4}}},
                                     {"ship.ANIM", {{3, 0}, {4, 10, -5, 0, 0}, {13, 1}, {3, 7}, {8, 0, 128}}},
                                     {"eightlet.DELT", {}},
                                     {"screen.CUST", {{3, 2}, {9, 1}}},
                                     {"ship.PLTT", {{3, 0}, {15}}},
                                     {"boom.VOIC", {{3, 4}, {28, 1, 100, 0, 0, 64, 127, 60}}}});
    Film film;
    CHECK(!parseFilm(file, film));
    CHECK(film.length == 20 && film.parts.size() == 6);
    CHECK(film.parts[1].file == "ship.ANIM" && film.parts[2].file == "eightlet.DELT");
    const Film::Kind kinds[] = {Film::Kind::kView,   Film::Kind::kAnimation, Film::Kind::kPicture,
                                Film::Kind::kCustom, Film::Kind::kPalette,   Film::Kind::kSound};
    for (size_t i = 0; i < film.parts.size(); ++i)
        CHECK(film.parts[i].kind == kinds[i]);
    const auto &commands = film.parts[1].commands;
    CHECK(commands.size() == 3 && commands[0].frame == 0 && commands[2].frame == 7);
    CHECK(commands[0].code == Film::kMove && commands[0].values == std::vector<int>({10, -5, 0, 0}));
    CHECK(film.parts[2].commands.empty() && film.parts[4].commands[0].values.empty());
    checkCutShort(parseFilm, file, 14); // what follows the last part's type isn't read

    // Its commands need all their values, and to come in the order of time.
    CHECK(parseFilm(makeFilm(1, {{"a.ANIM", {{3, 0}, {4, 1, 2, 3}}}}), film));
    CHECK(parseFilm(makeFilm(1, {{"a.ANIM", {{3, 1}, {13, 1}, {3, 1}}}}), film));
    CHECK(parseFilm(makeFilm(1, {{"a.ANIM", {{13, 1}}}}), film));
    // Codes nobody knows are kept, as the game has some.
    CHECK(!parseFilm(makeFilm(1, {{"a.ANIM", {{3, 0}, {-0x7ff3, 1}}}}), film) && film.parts[0].commands.size() == 1);
}

void testMusic(const std::filesystem::path &) {
    const Bytes file = makeMusic({{0, 0xc0, 5, 0, 0x90, 60, 100}, {10, 0xf0, 3, 0x7d, 3, 0xf7}});
    audio::MidiTracks music;
    CHECK(!parseMusic(file, music));
    CHECK(music.format == 2 && music.division == 480 && music.tracks.size() == 2);
    CHECK(music.tracks[0].events.size() == 2 && music.tracks[1].events[0].body == Bytes({0x7d, 3, 0xf7}));
    checkCutShort(parseMusic, file);
    CHECK(parseMusic(bytesOf("MThd and so on"), music));
}

} // namespace

static const test::Suite kSuite("jedi.unit.films", {{"film", testFilm}, {"music", testMusic}});
