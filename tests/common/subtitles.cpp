// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Subtitles over a game's picture (common/subtitles.h,
// graphics/subtitle_overlay.h): a pack's table, when its lines are up,
// the rows drawn, and a pack's lines over a picture in its own font.
//
//   reluva-tests common.unit.subtitles

#include "common/config.h"
#include "common/content_profile.h"
#include "common/headless_system.h"
#include "common/mod_directory_archive.h"
#include "common/subtitles.h"
#include "common/translation.h"
#include "graphics/subtitle_overlay.h"
#include "tests/support/test.h"
#include "tests/support/truetype_writer.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace reluva;

namespace {

class Files : public Archive {
public:
    std::map<std::string, std::string> files;
    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, data] : files)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return files.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto found = files.find(normalizeArchiveName(name));
        if (found == files.end())
            return Error::fail("no " + std::string(name));
        out.assign(found->second.begin(), found->second.end());
        return Error::success();
    }
    std::string describe() const override { return "test files"; }
};

constexpr const char *kHeadings = "sound\tfrom\tto\tspeaker\tenglish\ttranslation\n";

std::vector<SubtitleLine> parsed(const std::string &body, Error *error = nullptr) {
    std::vector<SubtitleLine> lines;
    const Error e = parseSubtitleTable(kHeadings + body, "subtitles.tsv", lines);
    if (error)
        *error = e;
    return lines;
}

bool refused(const std::string &body, const std::string &why) {
    Error e;
    parsed(body, &e);
    if (!e)
        return false;
    if (e.message.find(why) == std::string::npos) {
        std::fprintf(stderr, "    told: %s\n", e.message.c_str());
        return false;
    }
    return true;
}

void testNames() {
    CHECK(subtitleSoundName("Voice\\Turn_MS.WAV") == "voice/turn_ms");
    CHECK(subtitleSoundName("/sound//a.b/clip.mp3") == "sound/a.b/clip");
    // An archive's entry, and a dot that isn't an extension's.
    CHECK(subtitleSoundName("COM02Y/26") == "com02y/26");
    CHECK(subtitleSoundName("take.2") == "take.2");
    CHECK(subtitleSoundName("long.extension") == "long.extension");
    CHECK(subtitleSoundName("a.") == "a.");
}

void testTable() {
    // A cell's escapes are a translation table's: \u isn't one.
    CHECK(refused("a\t\t\t\tx\\u\t\n", "unknown escape"));
    std::vector<SubtitleLine> good;
    CHECK(!parseSubtitleTable(std::string(kHeadings) +
                                  "Turn_MS.wav\t\t\tThe Butler\tIt is your turn.\tA vous.\\nEnfin.\r\n"
                                  "intro\t1500\t3000\t\tFirst\t\n"
                                  "intro\t0\t1500\t\tBefore\tAvant\n",
                              "subtitles.tsv", good));
    CHECK(good.size() == 3);
    CHECK(good[0].sound == "turn_ms" && good[0].from == 0 && good[0].to == 0 && good[0].speaker == "The Butler");
    CHECK(good[0].text() == "A vous.\nEnfin." && good[0].line == 2);
    CHECK(good[1].text() == "First" && good[1].from == 1500 && good[1].to == 3000);
    std::vector<SubtitleLine> again;
    CHECK(!parseSubtitleTable(formatSubtitleTable(good), "again", again));
    for (auto &line : again)
        line.line = 0;
    for (auto &line : good)
        line.line = 0;
    CHECK(again == good);

    CHECK(refused("a\t5\t\t\tx\t\n", "both its from and its to"));
    CHECK(refused("a\t5\t5\t\tx\t\n", "from before to"));
    CHECK(refused("a\t-1\t5\t\tx\t\n", "from before to"));
    CHECK(refused("a\t1.5\t5\t\tx\t\n", "from before to"));
    // A line with no words is a place for them: read, but no line the track holds.
    const std::vector<SubtitleLine> place = parsed("a\t\t\t\t\t\n");
    CHECK(place.size() == 1 && place[0].sound == "a" && place[0].text().empty());
    CHECK(SubtitleTrack(place).size() == 0 && !SubtitleTrack(place).has("a"));
    CHECK(refused("\t\t\t\tx\t\n", "no sound"));
    CHECK(refused("a\t\t\tx\t\n", "5 cells, not 6"));
    CHECK(refused("a\t\t\t\tx\t\na.wav\t0\t10\t\ty\t\n", "said whole"));
    CHECK(refused("a\t0\t100\t\tx\t\nA\t50\t200\t\ty\t\n", "overlaps"));
    // Spans that meet don't overlap; another sound's don't count.
    Error e;
    parsed("a\t0\t100\t\tx\t\na\t100\t200\t\ty\t\nb\t50\t80\t\tz\t\n", &e);
    CHECK(!e);
    std::vector<SubtitleLine> none;
    CHECK(parseSubtitleTable("file\tkey\tcolumn\tenglish\ttranslation\n", "t", none));
    CHECK(parseSubtitleTable("", "t", none));
}

void testPack() {
    Files pack;
    pack.files["subtitles.tsv"] = std::string(kHeadings) + "a\t\t\t\tSaid\t\n";
    // Not a text table: a pack of only subtitles has no lines of text.
    std::vector<TranslationLine> text;
    CHECK(!readTranslationPack(pack, text) && text.empty());
    pack.files["menu.tsv"] = "file\tkey\tcolumn\tenglish\ttranslation\nm.txt\t1\t\tPlay\tJouer\n";
    CHECK(!readTranslationPack(pack, text) && text.size() == 1);
    std::vector<SubtitleLine> lines;
    CHECK(!readSubtitles(pack, lines) && lines.size() == 1 && lines[0].english == "Said");
    Files bare;
    CHECK(!readSubtitles(bare, lines) && lines.empty());
    CHECK(readTranslationPack(bare, text));
}

void testChoice() {
    CHECK(validSubtitleChoice("") && validSubtitleChoice("off") && validSubtitleChoice("on") &&
          validSubtitleChoice("speaker"));
    CHECK(!validSubtitleChoice("On") && !validSubtitleChoice("yes"));
    CHECK(subtitleChoiceMode("", true) == SubtitleMode::kOn);
    CHECK(subtitleChoiceMode("", false) == SubtitleMode::kOff);
    CHECK(subtitleChoiceMode("off", true) == SubtitleMode::kOff);
    CHECK(subtitleChoiceMode("on", false) == SubtitleMode::kOn);
    CHECK(subtitleChoiceMode("speaker", false) == SubtitleMode::kSpeaker);
}

SubtitleLine line(const std::string &sound, const std::string &text, uint32_t from = 0, uint32_t to = 0,
                  const std::string &speaker = {}) {
    SubtitleLine out;
    out.sound = sound;
    out.english = text;
    out.from = from;
    out.to = to;
    out.speaker = speaker;
    return out;
}

std::vector<std::string> texts(const SubtitleTrack &track, uint64_t now) {
    std::vector<std::string> out;
    for (const auto &shown : track.shown(now))
        out.push_back(shown.text);
    return out;
}

void testTiming() {
    CHECK(subtitleReadingTime("") == 1000);
    CHECK(subtitleReadingTime("abcde") == 1300);
    // Letters, not bytes.
    CHECK(subtitleReadingTime("\u00e9\u00e9") == 1120);

    // 50 letters: up 4 seconds at least.
    const std::string longLine(50, 'x');
    SubtitleTrack track(
        {line("short", "Hi"), line("long", longLine), line("talk", "One", 0, 1000), line("talk", "Two", 1000, 2500)});
    CHECK(track.size() == 4 && track.has("talk") && !track.has("Talk"));
    CHECK(track.started("other", 0) == 0);

    // Its whole length, and a little after.
    const uint64_t a = track.started("short", 1000, 2000);
    CHECK(a != 0);
    CHECK(texts(track, 999).empty());
    CHECK(texts(track, 1000) == std::vector<std::string>{"Hi"});
    CHECK(texts(track, 3299) == std::vector<std::string>{"Hi"});
    CHECK(texts(track, 3300).empty());
    // Stopped at its end, a frame late: its end still.
    track.stopped(a, 3050);
    CHECK(texts(track, 3200) == std::vector<std::string>{"Hi"});

    // A short sound: up its reading time.
    const uint64_t b = track.started("long", 10000, 500);
    CHECK(texts(track, 13999) == std::vector<std::string>{longLine});
    CHECK(texts(track, 14000).empty());
    (void)b;

    // Cut short: gone with it.
    const uint64_t c = track.started("short", 20000, 5000);
    CHECK(texts(track, 20999) == std::vector<std::string>{"Hi"});
    track.stopped(c, 21000);
    CHECK(texts(track, 21000).empty());

    // No length: up until stopped, and its reading time.
    const uint64_t d = track.started("short", 30000);
    CHECK(texts(track, 39000) == std::vector<std::string>{"Hi"});
    track.stopped(d, 40000);
    CHECK(texts(track, 40299) == std::vector<std::string>{"Hi"});
    CHECK(texts(track, 40300).empty());
    // Never stopped: not for ever.
    track.started("short", 50000);
    CHECK(texts(track, 109999) == std::vector<std::string>{"Hi"});
    CHECK(texts(track, 110000).empty());

    // Spans: each in its time, the next taking over; stopped in the first, the second never comes.
    const uint64_t e = track.started("talk", 200000, 2500);
    CHECK(texts(track, 200500) == std::vector<std::string>{"One"});
    // The first up its reading time, a second and 180 ms: with the second a while.
    CHECK((texts(track, 201100) == std::vector<std::string>{"One", "Two"}));
    CHECK(texts(track, 201500) == std::vector<std::string>{"Two"});
    const auto shown = track.shown(201500);
    CHECK(shown.size() == 1 && shown[0].from == 201000 && shown[0].to == 202500);
    track.stopped(e, 202600);
    CHECK(texts(track, 202799) == std::vector<std::string>{"Two"});
    CHECK(texts(track, 202800).empty());
    const uint64_t f = track.started("talk", 300000, 2500);
    CHECK(texts(track, 300400) == std::vector<std::string>{"One"});
    track.stopped(f, 300500);
    CHECK(texts(track, 300500).empty());
    CHECK(texts(track, 301200).empty());

    // Of no known length, stopped in its first span: the second never comes.
    const uint64_t g = track.started("talk", 350000);
    track.stopped(g, 350500);
    CHECK(texts(track, 350500) == std::vector<std::string>{"One"});
    CHECK(texts(track, 351100) == std::vector<std::string>{"One"});
    CHECK(texts(track, 351180).empty());

    // Two at once, in the order said; stopAll takes those still playing.
    track.started("short", 400000);
    track.started("talk", 400100, 2500);
    CHECK((texts(track, 400200) == std::vector<std::string>{"Hi", "One"}));
    track.stopAll(400300);
    CHECK((texts(track, 400350) == std::vector<std::string>{"Hi"}));
    CHECK((texts(track, 401119) == std::vector<std::string>{"Hi"}));
    CHECK(texts(track, 401120).empty());
}

// Words of `width` letters a row at most, one letter a unit.
std::vector<std::string> wrapAt(const std::string &text, size_t width) {
    std::vector<std::string> rows;
    std::string row;
    size_t i = 0;
    while (i <= text.size()) {
        const size_t space = std::min(text.find(' ', i), text.size());
        const std::string word = text.substr(i, space - i);
        if (!row.empty() && row.size() + 1 + word.size() > width) {
            rows.push_back(row);
            row.clear();
        }
        row += (row.empty() ? "" : " ") + word;
        i = space + 1;
    }
    if (!row.empty())
        rows.push_back(row);
    return rows;
}

void testRows() {
    const auto wrap = [](const std::string &text) { return wrapAt(text, 10); };
    const std::vector<ShownSubtitle> one = {{"aaaa bbbb cccc dddd eeee", "Ada", 1000, 3000}};
    // Three rows: two pages through its two seconds.
    CHECK((subtitleRows(one, 1000, SubtitleMode::kOn, wrap) == std::vector<std::string>{"aaaa bbbb", "cccc dddd"}));
    CHECK((subtitleRows(one, 1999, SubtitleMode::kOn, wrap) == std::vector<std::string>{"aaaa bbbb", "cccc dddd"}));
    CHECK((subtitleRows(one, 2000, SubtitleMode::kOn, wrap) == std::vector<std::string>{"eeee"}));
    // Held after it's said: its last page.
    CHECK((subtitleRows(one, 9000, SubtitleMode::kOn, wrap) == std::vector<std::string>{"eeee"}));
    CHECK(subtitleRows(one, 1000, SubtitleMode::kOff, wrap).empty());
    const std::vector<ShownSubtitle> said = {{"Yes", "Ada", 0, 1}};
    CHECK((subtitleRows(said, 0, SubtitleMode::kSpeaker, wrap) == std::vector<std::string>{"Ada: Yes"}));
    const std::vector<ShownSubtitle> unnamed = {{"Yes", "", 0, 1}};
    CHECK((subtitleRows(unnamed, 0, SubtitleMode::kSpeaker, wrap) == std::vector<std::string>{"Yes"}));
    // The last two rows of all.
    const std::vector<ShownSubtitle> three = {{"one", "", 0, 1}, {"two", "", 0, 1}, {"three", "", 0, 1}};
    CHECK((subtitleRows(three, 0, SubtitleMode::kOn, wrap) == std::vector<std::string>{"two", "three"}));
}

// Boxes for the letters, an em apart.
using test::boxFont;

std::vector<uint32_t> letters() {
    return test::asciiLetters();
}

// Pixels of the box with alpha above `least`.
int inked(const Surface &s, int x0, int y0, int x1, int y1, int least = 0) {
    int n = 0;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            n += s.pixels[size_t(y) * size_t(s.pitch) + size_t(x) * 4 + 3] > least;
    return n;
}

// How wide the overlay's rows are wrapped (T63): words break at spaces,
// and a word longer than the band runs past it.
void testWidestRow() {
    auto track = std::make_shared<SubtitleTrack>(std::vector<SubtitleLine>{});
    SubtitleOverlay overlay(track, SubtitleMode::kOn, [] { return uint64_t(0); });
    CHECK(!overlay.setFont(boxFont(letters())));
    const int room = SubtitleOverlay::rowRoom(640, 480);
    CHECK(room == 568);
    const int word = overlay.widestRow("Hello", 640, 480);
    CHECK(word > 0 && overlay.widestRow("Hello Hello", 640, 480) > word);
    // Many words wrap into rows the band holds.
    std::string many;
    for (int i = 0; i < 20; ++i)
        many += "Hello ";
    const int wrapped = overlay.widestRow(many, 640, 480);
    CHECK(wrapped > word && wrapped <= room);
    CHECK(overlay.widestRow(std::string(100, 'W'), 640, 480) > room);
}

void testOverlay() {
    uint64_t now = 0;
    auto track = std::make_shared<SubtitleTrack>(std::vector<SubtitleLine>{line("voice", "Hello")});
    SubtitleOverlay overlay(track, SubtitleMode::kOn, [&] { return now; });
    Surface over;
    over.create(640, 480, PixelFormat::kRGBA32);
    // No font yet, nothing said.
    track->started("voice", 0, 1000);
    CHECK(!overlay.draw(over));
    CHECK(overlay.setFont(std::vector<uint8_t>(10, 0)));
    CHECK(!overlay.setFont(boxFont(letters())));
    CHECK(overlay.missingLetters("Hello \u00e9t\u00e9!\n") == U"\u00e9!");
    CHECK(subtitlePixels(480) == 24 && subtitlePixels(100) == 12);
    CHECK(overlay.draw(over));
    // A band near the bottom, at the middle; above it nothing.
    CHECK(inked(over, 0, 0, 640, 400) == 0);
    CHECK(inked(over, 300, 400, 340, 456) > 0);
    CHECK(inked(over, 0, 400, 200, 480) == 0);
    // White letters on it, fully: their middles.
    int white = 0;
    for (int y = 420; y < 456; y++)
        for (int x = 250; x < 390; x++) {
            const uint8_t *p = over.row(y) + x * 4;
            white += p[0] == 255 && p[3] == 255;
        }
    CHECK(white > 50);
    // Above a bar the game keeps at the bottom: Clue's, from row 413.
    SubtitleOverlay above(track, SubtitleMode::kOn, [&] { return now; });
    CHECK(!above.setFont(boxFont(letters())));
    above.setKeepClear(67);
    Surface clear;
    clear.create(640, 480, PixelFormat::kRGBA32);
    CHECK(above.draw(clear));
    CHECK(inked(clear, 0, 409, 640, 480) == 0 && inked(clear, 300, 385, 340, 409) > 0);
    now = 5000;
    std::fill(over.pixels.begin(), over.pixels.end(), uint8_t(0));
    CHECK(!overlay.draw(over));
    CHECK(inked(over, 0, 0, 640, 480) == 0);
    // Off draws nothing; nor does a surface not RGBA32.
    SubtitleOverlay off(track, SubtitleMode::kOff, [] { return 10; });
    CHECK(!off.setFont(boxFont(letters())));
    track->started("voice", 0, 1000);
    CHECK(!off.draw(over));
    now = 10;
    Surface paletted;
    paletted.create(640, 480, PixelFormat::kCLUT8);
    CHECK(!overlay.draw(paletted));
    CHECK(overlay.draw(over));

    Surface frame;
    frame.create(2, 1, PixelFormat::kRGBA32);
    frame.pixels = {100, 100, 100, 255, 10, 20, 30, 255};
    Surface top;
    top.create(2, 1, PixelFormat::kRGBA32);
    top.pixels = {255, 255, 255, 255, 0, 0, 0, 0};
    blendOverlay(frame, top);
    CHECK((frame.pixels == std::vector<uint8_t>{255, 255, 255, 255, 10, 20, 30, 255}));
    top.pixels = {0, 0, 0, 170, 0, 0, 0, 0};
    blendOverlay(frame, top);
    CHECK(frame.pixels[0] == 85);
}

void testFonts(const std::filesystem::path &tmp) {
    namespace fs = std::filesystem;
    fs::create_directories(tmp);
    const fs::path bad = tmp / "bad.ttf";
    const fs::path good = tmp / "good.ttf";
    std::ofstream(bad, std::ios::binary) << "not a font";
    const auto font = boxFont(letters());
    std::ofstream(good, std::ios::binary)
        .write(reinterpret_cast<const char *>(font.data()), std::streamsize(font.size()));
    std::vector<uint8_t> out;
    fs::path found;
    CHECK(!findSystemFont({tmp / "none.ttf", bad, good}, out, &found));
    CHECK(found == good && out == font);
    const Error none = findSystemFont({tmp / "none.ttf", bad}, out);
    CHECK(none && none.message.find("bad.ttf") != std::string::npos);
    CHECK(!systemFontPaths().empty());

    Files pack;
    pack.files["subtitles.ttf"] = std::string(font.begin(), font.end());
    std::string name;
    CHECK(!subtitleFont(&pack, out, name) && name == "the pack's subtitles.ttf" && out == font);
    pack.files["subtitles.ttf"] = "broken";
    CHECK(subtitleFont(&pack, out, name));
}

void testStart(const std::filesystem::path &tmp) {
    namespace fs = std::filesystem;
    const fs::path packFolder = tmp / "pack";
    fs::create_directories(packFolder);
    const auto font = boxFont(letters());
    std::ofstream(packFolder / "subtitles.ttf", std::ios::binary)
        .write(reinterpret_cast<const char *>(font.data()), std::streamsize(font.size()));
    std::ofstream(packFolder / "subtitles.tsv", std::ios::binary)
        << kHeadings << "turn_ms\t\t\tButler\tYour turn\t\nsecond\t\t\t\tOne \u00e9\t\n";

    HeadlessSystem sys;
    std::vector<std::string> log;
    // The game's way, with a language holding them: on.
    auto track = startSubtitles(sys, packFolder, "", &log);
    CHECK(track && track->size() == 2 && sys.screenOverlay());
    CHECK(log.size() == 2 && log[0] == "Subtitles: 2 lines, in the pack's subtitles.ttf");
    CHECK(log[1] == "Subtitles: 1 lines with letters the font lacks");
    Surface over;
    over.create(320, 240, PixelFormat::kRGBA32);
    CHECK(!sys.screenOverlay()(over));
    track->started(subtitleSoundName("Turn_MS.WAV"), sys.getMillis(), 2000);
    CHECK(sys.screenOverlay()(over));
    sys.delayMillis(3000);
    std::fill(over.pixels.begin(), over.pixels.end(), uint8_t(0));
    CHECK(!sys.screenOverlay()(over));

    // Kept clear of a bar at the bottom, as the engine asks.
    HeadlessSystem barred;
    auto above = startSubtitles(barred, packFolder, "on", nullptr, {.keepClear = 67});
    CHECK(above && barred.screenOverlay());
    above->started("turn_ms", barred.getMillis(), 2000);
    Surface full;
    full.create(640, 480, PixelFormat::kRGBA32);
    CHECK(barred.screenOverlay()(full));
    CHECK(inked(full, 0, 409, 640, 480) == 0 && inked(full, 300, 385, 340, 409) > 0);

    // Off, or no lines: none, nothing set.
    HeadlessSystem quiet;
    log.clear();
    CHECK(!startSubtitles(quiet, packFolder, "off", &log) && !quiet.screenOverlay() && log.empty());
    CHECK(!startSubtitles(quiet, {}, "", &log) && log.empty());
    CHECK(!startSubtitles(quiet, {}, "on", &log) && log.size() == 1 &&
          log[0] == "Subtitles: on, but the language has none");
    log.clear();
    std::ofstream(packFolder / "subtitles.tsv", std::ios::binary) << "sound\n";
    CHECK(!startSubtitles(quiet, packFolder, "on", &log) && !quiet.screenOverlay());
    CHECK(log.size() == 1 && log[0].starts_with("Subtitles: none shown: subtitles.tsv"));
}

// A game's own lines, with a pack's: shown, brought up to date, checked;
// and started over the picture on the engine's clock.
void testGameLines(const std::filesystem::path &tmp) {
    std::vector<SubtitleLine> game(3);
    game[0] = {"com010/0", 0, 0, "Computer", "Hello", "", 0};
    game[1] = {"com010/1", 0, 0, "Bannik", "Yes.", "", 0};
    game[2] = {"com010/3", 0, 0, "Computer", "Bye", "ignored", 0};
    const std::vector<SubtitleLine> pack = parsed("com010/3\t\t\tOrdinateur\tBye\tAu revoir\n"
                                                  "com010/0\t\t\t\tHi\tSalut\n"
                                                  "com010/1\t0\t400\t\tYes.\t\n"
                                                  "com010/9\t0\t500\t\tGone\tParti\n");
    CHECK(pack.size() == 4);
    CHECK(subtitleLineName(pack[3]) == "com010/9 0-500" && subtitleLineName(game[0]) == "com010/0");

    // The translated, current line the pack's, its speaker too; the rest the game's
    // English; then the pack's for a sound the game has no words for.
    const std::vector<SubtitleLine> shown = shownSubtitleLines(game, pack);
    CHECK(shown.size() == 4);
    if (shown.size() == 4) {
        CHECK(shown[0].text() == "Hello" && shown[0].speaker == "Computer" && shown[0].translation.empty());
        CHECK(shown[1].text() == "Yes." && shown[1].speaker == "Bannik");
        CHECK(shown[2].text() == "Au revoir" && shown[2].speaker == "Ordinateur" && shown[2].english == "Bye");
        CHECK(shown[3] == pack[3]);
    }
    CHECK(shownSubtitleLines(game, {})[2].text() == "Bye");

    // Brought up to date: the pack's kept as they are, the game's new ones added untranslated.
    std::vector<SubtitleLine> partial(pack.begin(), pack.begin() + 2);
    const std::vector<SubtitleLine> exported = exportSubtitles(game, partial);
    CHECK(exported.size() == 3);
    if (exported.size() == 3) {
        CHECK(exported[0] == partial[0] && exported[1] == partial[1]);
        CHECK(exported[2].sound == "com010/1" && exported[2].english == "Yes." && exported[2].translation.empty());
    }
    CHECK(exportSubtitles(game, {}).back().translation.empty());
    // A sound the pack has in spans keeps them alone, so the table still reads back.
    const std::vector<SubtitleLine> whole = exportSubtitles(game, pack);
    CHECK(whole == pack);
    std::vector<SubtitleLine> reread;
    CHECK(!parseSubtitleTable(formatSubtitleTable(whole), "subtitles.tsv", reread) && reread == pack);

    const SubtitleCheck check = checkSubtitles(pack, game);
    CHECK(check.translated == 1);
    CHECK(check.untranslated == std::vector<std::string>{"com010/1"});
    CHECK(check.outOfDate == std::vector<std::string>{"com010/0"});
    CHECK(check.unknown == std::vector<std::string>{"com010/1 0-400"});
    CHECK(check.added == std::vector<std::string>{"com010/9 0-500"});

    // Started with the game's lines: no pack's lines, so off by the game's way, on when asked.
    const std::filesystem::path font = tmp / "font";
    std::filesystem::create_directories(font);
    const auto bytes = boxFont(letters());
    std::ofstream(font / "subtitles.ttf", std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    HeadlessSystem sys;
    std::vector<std::string> log;
    CHECK(!startSubtitles(sys, font, "", &log, {.game = game}) && log.empty() && !sys.screenOverlay());
    uint64_t clock = 50000;
    auto track = startSubtitles(sys, font, "on", &log, {.game = game, .clock = [&clock] { return clock; }});
    CHECK(track && track->size() == 3 && track->has("com010/3"));
    // "Yes." has a letter the font lacks.
    CHECK(log.size() == 2 && log[0] == "Subtitles: 3 lines (0 translated), in the pack's subtitles.ttf");
    // Told by the engine's clock, not the System's.
    track->started("com010/0", 50000, 2000);
    Surface over;
    over.create(320, 240, PixelFormat::kRGBA32);
    CHECK(sys.screenOverlay() && sys.screenOverlay()(over));
    clock = 60000;
    std::fill(over.pixels.begin(), over.pixels.end(), uint8_t(0));
    CHECK(!sys.screenOverlay()(over));
    // Cleared: a line up is gone at once.
    clock = 70000;
    track->started("com010/1", 70000, 2000);
    CHECK(track->shown(70000).size() == 1);
    track->clear();
    CHECK(track->shown(70000).empty());

    // A pack's lines, with the game's: the pack's translations counted; on by the game's way.
    std::ofstream(font / "subtitles.tsv", std::ios::binary) << kHeadings << "com010/3\t\t\t\tBye\tAu revoir\n";
    log.clear();
    HeadlessSystem packed;
    auto withPack = startSubtitles(packed, font, "", &log, {.game = game});
    CHECK(withPack && withPack->size() == 3);
    CHECK(log.size() == 2 && log[0] == "Subtitles: 3 lines (1 translated), in the pack's subtitles.ttf");
    // Letters the font lacks, by line.
    std::vector<std::pair<std::string, std::u32string>> lacking;
    std::string fontName;
    ModDirectoryArchive files;
    CHECK(!files.open(font));
    std::vector<SubtitleLine> accented = game;
    accented[1].translation = "Oui \u00e9t\u00e9.";
    CHECK(!subtitleLettersLacking(&files, accented, true, lacking, fontName));
    CHECK(fontName == "the pack's subtitles.ttf" && lacking.size() == 1);
    if (lacking.size() == 1)
        CHECK(lacking[0].first == "com010/1" && lacking[0].second == U"\u00e9.");
}

// T18: a game's sounds whose words aren't on file, and a pack's words for them.
void testUnwritten(const std::filesystem::path &tmp) {
    std::vector<SubtitleLine> game(4);
    game[0] = {"roll", 0, 0, "Butler", "", "", 0, 2000, false};
    game[1] = {"turn", 0, 0, "Butler", "", "", 0, 1500, true};
    game[2] = {"accuse", 0, 0, "Butler", "", "", 0, 3000, false};
    game[3] = {"com/1", 0, 0, "Computer", "Hello", "", 0, 0, false};
    const std::vector<SubtitleLine> pack = parsed("roll\t0\t1000\t\tRoll\tLancez\n"
                                                  "roll\t1000\t2000\tValet\tthe die\t\n"
                                                  "roll\t2000\t2500\t\tlate\t\n"
                                                  "turn\t\t\t\tYour turn\t\n"
                                                  "accuse\t\t\t\t\t\n"
                                                  "com/1\t0\t500\t\tHi\tSalut\n"
                                                  "other\t\t\t\tElse\t\n"
                                                  "elsewhere\t\t\t\t\t\n");
    CHECK(pack.size() == 8);

    // Each span of the pack's for a sound with no words, the game's speaker where it names
    // none; not the place, the line the game shows, nor a span of a line with words.
    const std::vector<SubtitleLine> shown = shownSubtitleLines(game, pack);
    std::vector<std::string> said;
    for (const SubtitleLine &line : shown)
        said.push_back(subtitleLineName(line) + " " + line.speaker + ": " + line.text());
    CHECK(said == std::vector<std::string>({"roll 0-1000 Butler: Lancez", "roll 1000-2000 Valet: the die",
                                            "roll 2000-2500 Butler: late", "com/1 Computer: Hello", "other : Else"}));

    const SubtitleCheck check = checkSubtitles(pack, game);
    CHECK(check.written == 1 && check.unwritten == std::vector<std::string>{"accuse"});
    CHECK(check.englishOnly == std::vector<std::string>({"roll 1000-2000", "roll 2000-2500"}));
    CHECK(check.pastEnd == std::vector<std::string>{"roll 2000-2500"});
    CHECK(check.shownByGame == std::vector<std::string>{"turn"});
    CHECK(check.added == std::vector<std::string>{"other"});
    CHECK(check.unknown == std::vector<std::string>{"com/1 0-500"});
    CHECK(check.translated == 0 && check.untranslated == std::vector<std::string>{"com/1"});

    // Exported: a place with no words for each such sound, not for the line the game shows,
    // and a table that reads back.
    const std::vector<SubtitleLine> fresh = exportSubtitles(game, {});
    CHECK(fresh.size() == 3);
    if (fresh.size() == 3) {
        CHECK(fresh[0].sound == "roll" && fresh[0].text().empty() && fresh[0].speaker == "Butler");
        CHECK(fresh[0].length == 0 && fresh[1].sound == "accuse" && fresh[2].english == "Hello");
    }
    std::vector<SubtitleLine> reread;
    CHECK(!parseSubtitleTable(formatSubtitleTable(fresh), "subtitles.tsv", reread) && reread.size() == 3);
    const SubtitleCheck empty = checkSubtitles(reread, game);
    CHECK(empty.written == 0 && empty.unwritten.size() == 2 && empty.added.empty());

    // Started: places alone don't make the language one with subtitles.
    const std::filesystem::path folder = tmp / "places";
    std::filesystem::create_directories(folder);
    const auto bytes = boxFont(letters());
    std::ofstream(folder / "subtitles.ttf", std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    const std::vector<SubtitleLine> unwritten(game.begin(), game.begin() + 3);
    std::ofstream(folder / "subtitles.tsv", std::ios::binary) << formatSubtitleTable(exportSubtitles(unwritten, {}));
    HeadlessSystem sys;
    std::vector<std::string> log;
    CHECK(!startSubtitles(sys, folder, "", &log, {.game = unwritten}) && log.empty());
    CHECK(!startSubtitles(sys, folder, "on", &log, {.game = unwritten}));
    CHECK(log == std::vector<std::string>{"Subtitles: on, but the language has none"});
    log.clear();
    // A pack's words for one: shown, and counted as the pack's.
    std::ofstream(folder / "subtitles.tsv", std::ios::binary)
        << kHeadings << "roll\t\t\t\tRoll\t\naccuse\t\t\t\t\t\nturn\t\t\t\tYour turn\t\n";
    auto track = startSubtitles(sys, folder, "", &log, {.game = game});
    CHECK(track && track->size() == 2 && track->has("roll") && !track->has("turn") && !track->has("accuse"));
    CHECK(!log.empty() &&
          log[0] == "Subtitles: 2 lines (0 translated; 1 the pack's for sounds whose words aren't on file), in the "
                    "pack's subtitles.ttf");
}

void testProfile(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::absolute(tmp / "profiles");
    StoredContentProfile profile{std::string(32, 'a'), std::string(32, 'b'), "Spoken", {}, {}};
    profile.choices.subtitles = "speaker";
    std::filesystem::path path;
    CHECK(!contentProfilePath(root, profile.targetId, profile.profileId, path));
    std::filesystem::create_directories(path.parent_path());
    CHECK(!writeStoredContentProfile(root, profile));
    StoredContentProfile read;
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, read));
    CHECK(read.choices.subtitles == "speaker");
    read.choices.subtitles = "loud";
    CHECK(writeStoredContentProfile(root, read));
    read.choices.subtitles.clear();
    CHECK(!writeStoredContentProfile(root, read));
    StoredContentProfile cleared;
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, cleared));
    CHECK(cleared.choices.subtitles.empty());
    // Only in a profile's own file.
    Config config;
    config.set("one", "engine", "test");
    ContentProfile inConfig;
    inConfig.subtitles = "on";
    CHECK(storeContentProfile(config, "one", "default", inConfig));
    inConfig.subtitles.clear();
    CHECK(!storeContentProfile(config, "one", "default", inConfig));
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.subtitles",
           {
               {"names", [](const std::filesystem::path &) { testNames(); }},
               {"table", [](const std::filesystem::path &) { testTable(); }},
               {"pack", [](const std::filesystem::path &) { testPack(); }},
               {"choice", [](const std::filesystem::path &) { testChoice(); }},
               {"timing", [](const std::filesystem::path &) { testTiming(); }},
               {"rows", [](const std::filesystem::path &) { testRows(); }},
               {"overlay", [](const std::filesystem::path &) { testOverlay(); }},
               {"widest row", [](const std::filesystem::path &) { testWidestRow(); }},
               {"fonts", [](const std::filesystem::path &tmp) { testFonts(tmp); }},
               {"start", [](const std::filesystem::path &tmp) { testStart(tmp); }},
               {"game's lines", [](const std::filesystem::path &tmp) { testGameLines(tmp); }},
               {"no words on file", [](const std::filesystem::path &tmp) { testUnwritten(tmp); }},
               {"profile", [](const std::filesystem::path &tmp) { testProfile(tmp); }},
           });
