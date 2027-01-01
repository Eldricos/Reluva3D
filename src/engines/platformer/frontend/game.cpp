// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/frontend/game.h"

#include "common/cheats.h"
#include "common/developer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/text.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/editor_built.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/render/art.h"
#include "engines/platformer/render/canvas.h"
#include "graphics/font.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <span>
#include <utility>

namespace reluva::platformer {

namespace {

enum MenuId {
    kNewGame = 1,
    kResume,
    kLoad,
    kSave,
    kOptions,
    kStory,
    kScores,
    kEditor,
    kQuit,
    kEndGame,
    kSkillEasy,
    kSkillNormal,
    kSkillHard,
    kSound,
    kMusic,
    kScoreBox,
    kTryAgain,
    kToMap,
    kYes,
    kNo,
    kControls,
    kSpeed,
    kEndless,
    kKeySymbols,
    kFades,
    kTimer,
    kEffects,
    kShake,
    kOnePlayer,
    kTwoPlayers,
    kLanguage,
    kSoundEffects,
    kSlot = 100,    // + the slot's number
    kEpisode = 200, // + the episode's place in game.ini's
    kLevel = 1000,  // + the level's place in the debug keys' Go to Level
};

enum MenuKind {
    kMainMenu = 1,
    kSkillMenu,
    kOptionsMenu,
    kLoadMenu,
    kSaveMenu,
    kDiedMenu,
    kQuitMenu,
    kEndMenu,
    kSaveOverMenu,
    kLoadOverMenu,
    kPlayersMenu,
    kEpisodeMenu,
    kLevelsMenu
};
enum NamePurpose { kForSave = 1, kForScore };

constexpr int kCardTicks = 90;
// A level's end shows this long, or till a key after the first half second: with a tally, long enough to read it.
constexpr int kTallyTicks = 300;
constexpr int kDoneTicks = 120;
constexpr int kTallyWait = 30;
// The old screen darkens over the first half of a fade, the new one brightens over the second.
constexpr int kFadeTicks = 16;
// A tick of Game::_behind's time: a millisecond adds kTicksPerSecond times the game speed's percent.
constexpr uint64_t kTickTime = 1000 * 100;
// Options' Effects, as settings.ini names them, in the order of Effects.
const char *const kEffectsNames[] = {"off", "reduced", "on"};
const char *const kEffectsLabels[] = {"options.off", "options.reduced", "options.on"};
// Options' Sound and Music, in percent: Off, then quarters.
constexpr int kVolumes[] = {0, 25, 50, 75, 100};
constexpr int kOffOn[] = {0, 1};
constexpr int kEffectsSteps[] = {int(Effects::kOff), int(Effects::kReduced), int(Effects::kOn)};
// The Controls page's columns: the action's name, then its inputs, to the widest line the screen's window takes. The
// inputs start further in for longer names.
constexpr size_t kControlColumn = 17;
constexpr size_t kControlWidth = 48;
constexpr size_t kNameLength = 16;
// The widest menu panel leaves this much of the screen, and its detail lines start this far into it and stop this
// far short of its right edge.
constexpr int kMenuMargin = 8;
constexpr int kDetailLeft = 30;
constexpr int kDetailRight = 10;

// A debug key's or a cheat's note shows this long over the play, in milliseconds.
constexpr uint64_t kNoteMillis = 2000;
// The debug keys: F2 to F7.
enum DebugKey { kGodKey = 2, kNoClipKey, kGiveKey, kLevelsKey, kBoxesKey, kSkipKey };
// The players' cheats, typed in a level: the engine's own words, of letters no default control has, so that typing
// one doesn't also play. Each is at most kCodeLength letters.
enum class Cheat { kSupplies, kLives, kSkip };
struct CheatCode {
    const char *letters;
    Cheat cheat;
};
constexpr CheatCode kCheatCodes[] = {
    {"plenty", Cheat::kSupplies}, {"lively", Cheat::kLives}, {"jumpover", Cheat::kSkip}};
constexpr size_t kCodeLength = 8;
// What the lives cheat gives, and the debug keys' and the supplies cheat's shots.
constexpr int kCheatLives = 5;
constexpr int kMaxLives = 99;
constexpr int kMaxAmmo = 99;

const Color kWhite = {255, 255, 255};
const Color kYellow = {255, 255, 85};
const Color kGrey = {170, 170, 170};
const Color kDim = {85, 85, 255};

// A long menu's sign of more items above (`up`) or below: a small triangle, its middle at x, in the text line at y.
void drawMoreMark(Surface &s, int x, int y, bool up) {
    for (int row = 0; row < 4; ++row)
        canvas::fill(s, x - row, y + 2 + (up ? row : 3 - row), 2 * row + 1, 1, kYellow);
}

} // namespace

std::vector<std::string> wrapWords(const std::string &text, size_t columns) {
    columns = std::max<size_t>(columns, 1);
    std::vector<std::string> lines;
    // Counted in characters, as the font draws them, not bytes.
    for (const std::string &paragraph : text::split(text, '\n')) {
        std::string line;
        size_t length = 0;
        for (std::string word : text::split(paragraph, ' ')) {
            if (word.empty())
                continue;
            size_t wordLength = font::length(word);
            if (!line.empty() && length + 1 + wordLength > columns) {
                lines.push_back(line);
                line.clear();
                length = 0;
            }
            // One too long for any line fills lines of its own, its last part going on as a word.
            while (line.empty() && wordLength > columns) {
                const size_t cut = text::utf8PrefixBytes(word, columns);
                lines.push_back(word.substr(0, cut));
                word.erase(0, cut);
                wordLength -= columns;
            }
            line += (line.empty() ? "" : " ") + word;
            length += (length == 0 ? 0 : 1) + wordLength;
        }
        lines.push_back(line);
    }
    while (!lines.empty() && lines.back().empty())
        lines.pop_back();
    return lines;
}

int messagePages(size_t lines) {
    return std::max(1, int((lines + kMessageLines - 1) / kMessageLines));
}

std::vector<std::string> messagePage(const std::vector<std::string> &lines, int page, const Words &words) {
    const size_t from = size_t(std::max(0, page)) * kMessageLines;
    std::vector<std::string> shown;
    for (size_t i = from; i < lines.size() && i < from + kMessageLines; ++i)
        shown.push_back(lines[i]);
    if (page + 1 < messagePages(lines.size()))
        shown.push_back(words.say("message.more", {{"page", std::to_string(page + 1)},
                                                   {"pages", std::to_string(messagePages(lines.size()))}}));
    return shown;
}

namespace {

// An Options item's value after `value`, of `values`: by -1 or 1 (Left or Right) a step down or up, stopping at the
// ends; by 0 (Enter) a step up, from the last round to the first.
int stepped(int value, std::span<const int> values, int by) {
    const int n = int(values.size());
    const int at = std::min(int(std::ranges::find(values, value) - values.begin()), n - 1);
    return values[size_t(by == 0 ? (at + 1) % n : std::clamp(at + by, 0, n - 1))];
}

// A saved game's date, in the player's time: "2026-12-25 14:03"; empty when it isn't known.
std::string savedDate(int64_t saved) {
    char text[32] = {};
    const auto when = std::time_t(saved);
    if (const std::tm *tm = saved > 0 ? std::localtime(&when) : nullptr)
        std::strftime(text, sizeof text, "%Y-%m-%d %H:%M", tm);
    return text;
}

// The first `count` letters of a line of UTF-8, each letter whole, counted as font::length counts them.
std::string firstLetters(const std::string &line, size_t count) {
    return line.substr(0, text::utf8PrefixBytes(line, count));
}

void centred(Surface &s, int y, const std::string &text, Color c, int scale = 1) {
    canvas::shadowText(s, (s.w - canvas::textWidth(text, scale)) / 2, y, text, c, scale);
}

// Whether the player's feet at (x, y), in units, would be inside the map and out of its walls (tiles solid all
// round, which can't be walked into): a spot saved before the map was edited may not be.
bool roomOnMap(const World &map, int x, int y) {
    for (int ty = (y - kMapHeight) >> 8; ty <= (y - 1) >> 8; ++ty)
        for (int tx = (x - kMapHalfWidth) >> 8; tx <= (x + kMapHalfWidth - 1) >> 8; ++tx)
            if (map.tileAt(tx, ty).solid == side::kAll)
                return false;
    return true;
}

} // namespace

PageLayout storyPageLayout(int screenW, int screenH, const Art &art, const std::string &title, const StoryPage *page) {
    PageLayout l;
    l.areaW = screenW;
    l.areaH = screenH;
    l.picture = page ? art.backdrop(page->picture) : nullptr;
    if (!l.picture)
        return l;
    constexpr int kMargin = 4;
    const bool text = !page->text.empty();
    // A window's height for so many rows of text, with its title and the line saying there's more.
    const int titleRows = title.empty() ? 0 : 2;
    const auto windowH = [&](int rows) { return (rows + titleRows + 1) * font::kLineHeight + 16; };
    const image::Image &p = *l.picture;
    switch (page->place) {
    case PicturePlace::kAbove:
        l.w = std::min(p.w, screenW - 2 * kMargin);
        l.h = std::min(p.h, text ? screenH - windowH(3) - 3 * kMargin : screenH - 2 * kMargin);
        l.x = (screenW - l.w) / 2;
        l.y = text ? kMargin : (screenH - l.h) / 2;
        l.areaY = l.y + l.h + kMargin;
        l.areaH = screenH - l.areaY;
        l.rows = std::clamp((l.areaH - 16) / font::kLineHeight - titleRows - 1, 1, kTextLines);
        break;
    case PicturePlace::kLeft:
    case PicturePlace::kRight:
        l.w = std::min(p.w, text ? screenW / 2 : screenW - 2 * kMargin);
        l.h = std::min(p.h, screenH - 2 * kMargin);
        l.y = (screenH - l.h) / 2;
        l.x = !text ? (screenW - l.w) / 2 : page->place == PicturePlace::kLeft ? kMargin : screenW - kMargin - l.w;
        l.areaW = screenW - l.w - kMargin;
        l.areaX = page->place == PicturePlace::kLeft ? l.x + l.w : 0;
        l.columns = std::max(8, (l.areaW - 8 - 20) / font::kAdvance);
        break;
    case PicturePlace::kFull:
        l.w = std::min(p.w, screenW);
        l.h = std::min(p.h, screenH);
        l.x = (screenW - l.w) / 2;
        l.y = (screenH - l.h) / 2;
        // The text kept to the screen's foot, leaving the picture to be seen.
        l.rows = 4;
        l.areaH = windowH(l.rows) + 2 * kMargin;
        l.areaY = screenH - l.areaH;
        break;
    }
    // The middle of a picture larger than its place.
    l.fromX = (p.w - l.w) / 2;
    l.fromY = (p.h - l.h) / 2;
    return l;
}

std::string endingText(const std::string &text, const std::string &title, const Words &words) {
    return text::trim(text).empty() ? words.say("ending.done", {{"title", title}}) : text;
}

bool plainStory(const std::vector<StoryPage> &pages) {
    return pages.size() <= 1 && (pages.empty() || (pages[0].picture.empty() && pages[0].cues.empty()));
}

int typedLetters(const std::vector<std::string> &lines) {
    int letters = 0;
    for (const std::string &line : lines)
        letters += int(font::length(line));
    return letters;
}

void drawTextWindow(Surface &s, const std::string &title, const std::vector<std::string> &lines, int width, int ax,
                    int ay, int aw, int ah) {
    int columns = width;
    for (const std::string &line : lines)
        columns = std::max(columns, int(font::length(line)));
    columns = std::max(columns, int(font::length(title)));
    const int w = std::min(aw - 8, columns * font::kAdvance + 20);
    const int rows = int(lines.size()) + (title.empty() ? 0 : 2);
    const int h = rows * font::kLineHeight + 16;
    const int x = ax + (aw - w) / 2;
    const int y = ay + (ah - h) / 2;
    canvas::panel(s, x, y, w, h);
    int ty = y + 9;
    if (!title.empty()) {
        canvas::text(s, x + (w - canvas::textWidth(title)) / 2, ty, title, kYellow);
        ty += 2 * font::kLineHeight;
    }
    for (const std::string &line : lines) {
        canvas::text(s, x + 10, ty, line, kWhite);
        ty += font::kLineHeight;
    }
}

void drawTextScreen(Surface &s, const Art &art, const std::string &title, const std::vector<StoryPage> &pages, int page,
                    const std::vector<std::string> &lines, int top, int ticks, const Words &words) {
    const int count = int(pages.size());
    page = std::clamp(page, 0, std::max(0, count - 1));
    const StoryPage *shownPage = pages.empty() ? nullptr : &pages[size_t(page)];
    const PageLayout l = storyPageLayout(s.w, s.h, art, title, shownPage);
    const StoryScene scene = shownPage ? storyScene(*shownPage, ticks, l.fromX, l.fromY) : StoryScene{};
    if (l.picture) {
        // Sliding in, it starts just off the screen at its side.
        int dx = 0;
        int dy = 0;
        if (scene.slideLeft > 0) {
            const int part = std::max(1, scene.slideTicks);
            const int left = scene.slideLeft;
            switch (scene.slideFrom) {
            case SlideFrom::kLeft:
                dx = -(l.x + l.w) * left / part;
                break;
            case SlideFrom::kRight:
                dx = (s.w - l.x) * left / part;
                break;
            case SlideFrom::kTop:
                dy = -(l.y + l.h) * left / part;
                break;
            case SlideFrom::kBottom:
                dy = (s.h - l.y) * left / part;
                break;
            }
        }
        const int fromX = std::clamp(scene.panX, 0, l.picture->w - l.w);
        const int fromY = std::clamp(scene.panY, 0, l.picture->h - l.h);
        canvas::picture(s, *l.picture, fromX, fromY, l.w, l.h, l.x + dx, l.y + dy);
    }
    // Placed for the genre's screen, in the middle of a wider one.
    const int across = (s.w - kScreenW) / 2;
    for (const StorySprite &sprite : scene.sprites)
        drawSprite(s, art, sprite.frame, sprite.x + across, sprite.y, sprite.flip);
    // A page of a picture or motion alone is that; one whose picture can't be shown still says which page it is.
    if (lines.empty() && (l.picture || (shownPage && shownPage->picture.empty() && !shownPage->cues.empty())))
        return;
    std::vector<std::string> shown;
    // Typing, the lines not yet reached are there but blank, so that the window doesn't grow.
    int typed = scene.typed;
    for (int i = 0; i < top && typed >= 0; ++i)
        typed = std::max(0, typed - int(font::length(lines[size_t(i)])));
    for (int i = top; i < std::min(int(lines.size()), top + l.rows); ++i) {
        const std::string &line = lines[size_t(i)];
        shown.push_back(typed < 0 ? line : firstLetters(line, size_t(typed)));
        if (typed >= 0)
            typed = std::max(0, typed - int(font::length(line)));
    }
    const bool more = int(lines.size()) > l.rows;
    // What else there is to read, as short as the window needs it.
    const std::string pageNumber = std::to_string(page + 1);
    const std::string pageCount = std::to_string(count);
    if (count > 1 && l.columns >= 38)
        shown.push_back(
            words.say(more ? "text.pages_more" : "text.pages", {{"page", pageNumber}, {"pages", pageCount}}));
    else if (count > 1)
        shown.push_back(words.say("text.pages_short", {{"page", pageNumber}, {"pages", pageCount}}));
    else if (more)
        shown.push_back(
            words.say("text.lines_more", {{"line", std::to_string(std::min(top + l.rows, int(lines.size())))},
                                          {"lines", std::to_string(lines.size())}}));
    drawTextWindow(s, title, shown, l.columns, l.areaX, l.areaY, l.areaW, l.areaH);
}

void drawTitleScreen(Surface &s, const Art &art, const std::filesystem::path &dir, const Project &project,
                     const Words &words) {
    // Bands of the sky, darker as they go up; then the game's name and the hero.
    const Color bands[] = {{0, 0, 85}, {0, 0, 170}, {85, 85, 255}, {85, 170, 255}};
    for (int i = 0; i < 4; ++i)
        canvas::fill(s, 0, i * 40, s.w, 40, bands[i]);
    for (int x = 0; x < s.w; x += kTileSize) {
        drawTile(s, builtinTiles(), 1, x, 160);
        drawTile(s, builtinTiles(), 2, x, 176);
        drawTile(s, builtinTiles(), 2, x, 192);
    }
    // A picture made for one shape of screen, in the middle of another.
    if (const auto path = fs::findFile(dir, "title.png")) {
        if (const image::Image *picture = art.backdrop(path->filename().string())) {
            const int w = std::min(picture->w, s.w);
            canvas::picture(s, *picture, (picture->w - w) / 2, 0, w, std::min(picture->h, s.h), (s.w - w) / 2, 0);
        }
    }
    const std::vector<std::string> title = wrapWords(project.title, 17);
    int y = 30;
    for (const std::string &line : title) {
        centred(s, y, line, kYellow, 3);
        y += 30;
    }
    if (!project.author.empty())
        centred(s, y + 4, words.say("title.by", {{"author", project.author}}), kWhite);
    drawSprite(s, art, "player.stand", s.w / 2 - 100, 160, false, 2);
    drawSprite(s, art, "walker0", s.w / 2 + 100, 160, true, 2);
}

int screenWidth(const GameTarget &target) {
    const auto shape = target.settings.find(kScreenShapeSetting);
    return shape != target.settings.end() && shape->second == kWideScreenShape ? kWideScreenW : kScreenW;
}

void loadPreferences(const std::filesystem::path &savePath, Preferences &out) {
    std::string text;
    if (savePath.empty() || !readText(savePath / "settings.ini", text))
        return;
    std::vector<TextSection> sections;
    if (splitSections(text, sections))
        return;
    // Sound's and music's volumes; the old keys, on or off, count only where there's no volume.
    std::optional<int> volumes[2];
    std::optional<int> onOff[2];
    for (const TextSection &section : sections) {
        if (section.name != "preferences")
            continue;
        for (const std::string &line : section.lines) {
            std::string key;
            std::string value;
            int number = 0;
            if (!keyValue(line, key, value))
                continue;
            const int which = key == "sound" || key == "sound_volume" ? 0 : 1;
            if ((key == "sound" || key == "music") && (value == "0" || value == "1"))
                onOff[which] = value == "1" ? 100 : 0;
            // One between Options' levels is taken as the nearest.
            if ((key == "sound_volume" || key == "music_volume") && parseNumber(value, number, 0, 100))
                volumes[which] = (number + 12) / 25 * 25;
            if (key == "game_speed" && parseNumber(value, number, 0, 100) && std::ranges::count(kGameSpeeds, number))
                out.speed = number;
            bool *flag = key == "score_box"       ? &out.scoreBox
                         : key == "endless_lives" ? &out.endlessLives
                         : key == "key_symbols"   ? &out.keySymbols
                         : key == "fades"         ? &out.fades
                         : key == "level_timer"   ? &out.levelTimer
                         : key == "screen_shake"  ? &out.shake
                                                  : nullptr;
            if (flag && (value == "0" || value == "1"))
                *flag = value == "1";
            for (int e = 0; e < 3 && key == "effects"; ++e)
                if (value == kEffectsNames[e])
                    out.effects = Effects(e);
            if (key == "language")
                out.language = value == kEnglish ? std::string() : value;
            if (key == "sound_effects" && (value == "card" || value == "speaker"))
                out.speaker = value == "speaker";
        }
    }
    int *const outs[2] = {&out.soundVolume, &out.musicVolume};
    for (int i = 0; i < 2; ++i)
        if (const std::optional<int> v = volumes[i] ? volumes[i] : onOff[i])
            *outs[i] = *v;
}

void savePreferences(const std::filesystem::path &savePath, const Preferences &prefs) {
    if (savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(savePath, ec);
    const std::string text =
        text::format("[preferences]\nsound_volume=%d\nmusic_volume=%d\nscore_box=%d\ngame_speed=%d\nendless_lives=%d\n"
                     "key_symbols=%d\nfades=%d\nlevel_timer=%d\neffects=%s\n",
                     prefs.soundVolume, prefs.musicVolume, int(prefs.scoreBox), prefs.speed, int(prefs.endlessLives),
                     int(prefs.keySymbols), int(prefs.fades), int(prefs.levelTimer),
                     kEffectsNames[std::clamp(int(prefs.effects), 0, 2)]) +
        // English, the language at first, isn't written: a player who never chose one has no language in the file.
        (prefs.language.empty() ? std::string() : "language=" + prefs.language + "\n") +
        // Off alone, so that a file of a game without shakes is as it was.
        (prefs.shake ? std::string() : "screen_shake=0\n") +
        // Only once chosen otherwise than the game has it, for the same reason.
        (prefs.speaker ? std::string("sound_effects=") + (*prefs.speaker ? "speaker" : "card") + "\n" : std::string());
    if (const Error e = writeText(savePath / "settings.ini", text))
        log::warning("Platformer: %s", e.message.c_str());
}

Game::Game(System &sys, const GameTarget &target, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth instruments)
    : _sys(sys), _target(target), _dir(target.path), _sounds(mixer, target.path, std::move(instruments)) {
    _screen.create(screenWidth(target), kScreenH, PixelFormat::kRGBA32);
}

Error Game::open() {
    if (const Error e = loadProject(_dir, _game))
        return e;
    _project = _game;
    for (const std::string &problem : _art.load(_dir))
        log::warning("Platformer: %s; the engine's own art is used for it", problem.c_str());
    _art.setEnemyTypes(_project.enemies);
    loadPreferences(_target.savePath, _prefs);
    _languages = gameLanguages(_dir);
    chooseLanguage();
    applyPreferences();
    _input.configure(_target.settings);
    std::string finished;
    if (!_target.savePath.empty() && readText(_target.savePath / kFinishedFile, finished, 1u << 16))
        _finished = parseFinished(finished);
    // A game of episodes is at its first until one is chosen.
    useEpisode(_game.episodes.empty() ? -1 : 0);
    _sys.setWindowTitle(_project.title);
    if (!_target.resumeSave.empty()) {
        int slot = 0;
        if (_target.resumeSave.rfind("slot", 0) != 0 ||
            !parseNumber(_target.resumeSave.substr(4), slot, 1, kSaveSlots) || !loadSlot(slot))
            return Error::fail("the saved game " + _target.resumeSave + " can't be loaded");
        return Error::success();
    }
    _sounds.music(_project.titleMusic);
    return Error::success();
}

Game::Result Game::run() {
    while (step()) {}
    _sounds.music("");
    return _editor ? Result::kEditor : Result::kQuit;
}

bool Game::step() {
    Event ev;
    while (_sys.pollEvent(ev)) {
        if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
            return false;
        // Typing, the keys are the name's, not the controls'.
        if (_screenNow == Screen::kNameEntry) {
            // The name offered goes at the first key, as a selected one would.
            if (ev.type == EventType::kTextInput) {
                if (_nameOffered)
                    _name.clear();
                _nameOffered = false;
                for (const char *c = ev.text; *c; ++c)
                    if (uint8_t(*c) >= 32 && uint8_t(*c) < 127 && _name.size() < kNameLength)
                        _name += *c;
            } else if (ev.type == EventType::kKeyDown) {
                if (ev.key == key::kBackspace && _nameOffered)
                    _name.clear();
                else if (ev.key == key::kBackspace && !_name.empty())
                    _name.pop_back();
                if (ev.key == key::kBackspace)
                    _nameOffered = false;
                if (ev.key == key::kReturn || ev.key == key::kKpEnter)
                    _nameAccepted = true;
                else if (ev.key == key::kEscape)
                    _nameCancelled = true;
            }
            continue;
        }
        if (developerKey(ev))
            continue;
        typed(ev);
        _input.event(ev);
    }
    const uint64_t now = _sys.getMillis();
    if (_last == 0)
        _last = now;
    // The game speed slows the ticks and nothing else, so that the same presses play the same.
    _behind += (now - _last) * kTicksPerSecond * uint64_t(_prefs.speed);
    _last = now;
    _millis = now;
    _input.frame(_sys, now);
    update();
    if (_quit)
        return false;
    draw();
    _sys.updateScreen(_screen);
    if (_behind < kTickTime)
        _sys.delayMillis(2);
    return true;
}

void Game::update() {
    // Only the picture fades, so a key ends it at once and does what it does as well. Checked before this frame's
    // work, so that the key that starts a fade doesn't end it.
    if (_input.anyPressed())
        _fadeTicks = 0;
    _input.setPlaying(_screenNow == Screen::kPlay);
    // At most five ticks a frame: after a long wait (the window moved, say), the game goes on from where it was.
    int ticks = 0;
    const bool ticking = _screenNow == Screen::kPlay || _screenNow == Screen::kCard || _screenNow == Screen::kTitle ||
                         _screenNow == Screen::kTally || _screenNow == Screen::kDemo;
    if (_screenNow != Screen::kTitle)
        _titleTicks = 0;
    while (_behind >= kTickTime && ticks < 5) {
        _behind -= kTickTime;
        ++ticks;
        _fadeTicks = std::max(0, _fadeTicks - 1);
        if (_screenNow == Screen::kText && !_pages.empty())
            tickStory();
        if (!ticking)
            continue;
        if (_screenNow == Screen::kPlay)
            tickPlay();
        else if (_screenNow == Screen::kCard && --_cardTicks <= 0)
            _screenNow = Screen::kPlay;
        else if (_screenNow == Screen::kTally && --_cardTicks <= 0)
            levelDone();
        else if (_screenNow == Screen::kTitle && _project.demoWait > 0 &&
                 ++_titleTicks >= _project.demoWait * kTicksPerSecond)
            startDemo();
        else if (_screenNow == Screen::kDemo && _demo) {
            const bool going = _demo->tick();
            playSounds(_demo->world());
            _camera.follow(_demo->world(), _screen.w, _screen.h, false);
            if (!going)
                endDemo();
        }
    }
    if (_behind >= 5 * kTickTime)
        _behind = 0;

    switch (_screenNow) {
    case Screen::kTitle:
        if (_input.anyPressed())
            openMainMenu();
        break;
    case Screen::kDemo:
        // Back to the title, not on to the menu: the key was for leaving the demo.
        if (_input.anyPressed())
            endDemo();
        break;
    case Screen::kPlay:
        if (_input.menuPressed()) {
            openMainMenu();
        } else if (_input.statusPressed()) {
            _screenNow = Screen::kStatus;
            _sounds.play(Sfx::kMenuPick);
        }
        break;
    case Screen::kCard:
        if (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kBack))
            _screenNow = Screen::kPlay;
        break;
    case Screen::kTally:
        // Not at once: a key still held from the last of the level would pass it unread.
        if (_cardTicks < _cardLength - kTallyWait &&
            (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kBack)))
            levelDone();
        break;
    case Screen::kStatus:
    case Screen::kMessage:
        if (_input.anyPressed()) {
            _input.clear();
            if (_screenNow == Screen::kMessage && _messagePage + 1 < messagePages(_lines.size())) {
                ++_messagePage;
                break;
            }
            if (!_menus.empty())
                _screenNow = Screen::kMenu;
            else
                _screenNow = _world ? Screen::kPlay : Screen::kTitle;
        }
        break;
    case Screen::kText: {
        const int rows = _pages.empty() ? kTextLines : pageLayout().rows;
        // A story's pages turn with Accept, or Right and Left; Back leaves them at once. A page still moving is
        // first brought to its motion's end, its sounds on the way left out.
        const bool turn =
            int(_pages.size()) > 1 && (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kRight));
        const int end = _pages.empty() ? 0 : storyEnd(_pages[size_t(_page)], typedLetters(_lines));
        if (_storyTicks < end && (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kRight))) {
            for (const StoryCue &cue : _pages[size_t(_page)].cues)
                if (cue.kind == CueKind::kMusic && cue.at > _storyTicks) {
                    _sounds.music(cue.name);
                    _storyMusic = true;
                }
            _storyTicks = end;
            _storySkipped = true;
        } else if (_input.pressed(MenuKey::kDown)) {
            _textTop = std::min(_textTop + 1, std::max(0, int(_lines.size()) - rows));
        } else if (_input.pressed(MenuKey::kUp)) {
            _textTop = std::max(_textTop - 1, 0);
        } else if (turn && _page + 1 < int(_pages.size())) {
            showPage(_page + 1);
            _sounds.play(Sfx::kMenuMove);
        } else if (_input.pressed(MenuKey::kLeft) && _page > 0 && !_pages.empty()) {
            showPage(_page - 1);
            _sounds.play(Sfx::kMenuMove);
        } else if (_input.pressed(MenuKey::kAccept) || _input.pressed(MenuKey::kBack)) {
            leaveText();
        }
        break;
    }
    case Screen::kScores:
        // In a game of episodes, Left and Right show the others' tables; any other key leaves.
        if (const bool left = _input.pressed(MenuKey::kLeft);
            _game.episodes.size() > 1 && (left || _input.pressed(MenuKey::kRight))) {
            const int n = int(_game.episodes.size());
            _scoresShown = (std::max(0, _scoresShown) + (left ? n - 1 : 1)) % n;
            _shownScores = _scoresShown == _episode ? _scores : readScores(_scoresShown);
            _scorePlace = -1;
            _sounds.play(Sfx::kMenuMove);
        } else if (_input.anyPressed()) {
            _scorePlace = -1;
            if (_menus.empty())
                openMainMenu();
            else
                _screenNow = Screen::kMenu;
        }
        break;
    case Screen::kNameEntry:
        if (_nameAccepted && !_name.empty()) {
            _sys.setTextInput(false);
            finishName();
        } else if (_nameCancelled) {
            _sys.setTextInput(false);
            if (_namePurpose == kForScore) {
                const std::string player = _words.say("name.player");
                _name = player.substr(0, text::utf8PrefixBytes(player, kNameLength));
                finishName();
            } else {
                _screenNow = Screen::kMenu;
            }
        }
        // Enter on no name does nothing, and isn't kept to end the name at the first letter typed.
        _nameAccepted = false;
        break;
    case Screen::kMenu: {
        if (_menus.empty()) {
            openMainMenu();
            break;
        }
        Menu &menu = _menus.back();
        const int count = int(menu.items.size());
        const auto move = [&](int by) {
            for (int i = 0; i < count; ++i) {
                menu.selected = (menu.selected + by + count) % count;
                if (menu.items[size_t(menu.selected)].enabled)
                    break;
            }
            _sounds.play(Sfx::kMenuMove);
        };
        const bool left = _input.pressed(MenuKey::kLeft);
        if (_input.pressed(MenuKey::kUp))
            move(-1);
        else if (_input.pressed(MenuKey::kDown))
            move(1);
        else if ((left || _input.pressed(MenuKey::kRight)) && menu.kind == kOptionsMenu) {
            if (changeOption(menu.items[size_t(menu.selected)].id, left ? -1 : 1)) {
                menu = optionsMenu(menu.selected);
                _sounds.play(Sfx::kMenuMove);
            }
        } else if (_input.pressed(MenuKey::kAccept)) {
            const Menu chosen = menu;
            const MenuItem &item = chosen.items[size_t(chosen.selected)];
            if (item.enabled && !item.locked) {
                _sounds.play(Sfx::kMenuPick);
                choose(chosen, item);
            }
        } else if (_input.pressed(MenuKey::kBack)) {
            const int kind = menu.kind;
            if (kind == kDiedMenu)
                break;
            _menus.pop_back();
            if (_menus.empty())
                _screenNow = _inGame && _world ? Screen::kPlay : Screen::kTitle;
            _sounds.play(Sfx::kMenuMove);
        }
        break;
    }
    }
}

void Game::openMainMenu() {
    _menus.clear();
    pushMenu(mainMenu());
}

Game::Menu Game::mainMenu() const {
    const Words &w = _words;
    Menu menu;
    menu.kind = kMainMenu;
    menu.title = w.say("menu.main");
    if (_inGame && _world)
        menu.items.push_back({w.say("menu.resume"), kResume});
    menu.items.push_back({w.say("menu.new_game"), kNewGame});
    menu.items.push_back({w.say("menu.load"), kLoad, !_target.savePath.empty()});
    menu.items.push_back({w.say("menu.save"), kSave, _inGame && _world && !_target.savePath.empty()});
    menu.items.push_back({w.say("menu.options"), kOptions});
    menu.items.push_back({w.say("menu.controls"), kControls});
    if (_hasStory)
        menu.items.push_back({w.say("menu.story"), kStory});
    menu.items.push_back({w.say("menu.scores"), kScores});
    if (kEditorBuilt && _project.editor)
        menu.items.push_back({w.say("menu.editor"), kEditor});
    if (_inGame)
        menu.items.push_back({w.say("menu.end_game"), kEndGame});
    menu.items.push_back({w.say("menu.quit"), kQuit});
    return menu;
}

void Game::chooseLanguage() {
    const Language &language = _languages[size_t(languageAt())];
    std::vector<std::string> problems;
    _words = loadWords(_dir, language.code, engineLanguages(), &problems);
    for (const std::string &problem : problems)
        log::warning("Platformer: %s", problem.c_str());
    // Only the main menu is under Options, and Options itself is made again by its caller.
    for (Menu &menu : _menus)
        if (menu.kind == kMainMenu) {
            const int selected = menu.selected;
            menu = mainMenu();
            menu.selected = selected;
        }
}

int Game::languageAt() const {
    const auto at = std::ranges::find_if(_languages, [&](const Language &l) {
        return l.code == (_prefs.language.empty() ? std::string(kEnglish) : _prefs.language);
    });
    // One no longer offered is English's.
    return at == _languages.end() ? 0 : int(at - _languages.begin());
}

void Game::pushMenu(Menu menu) {
    while (menu.selected < int(menu.items.size()) - 1 && !menu.items[size_t(menu.selected)].enabled)
        ++menu.selected;
    _menus.push_back(std::move(menu));
    _screenNow = Screen::kMenu;
}

Game::Menu Game::optionsMenu(int selected) const {
    const Words &w = _words;
    const auto onOff = [&](bool on) { return w.say(on ? "options.on" : "options.off"); };
    const auto percent = [&](int value) { return w.say("options.percent", {{"percent", std::to_string(value)}}); };
    const auto volume = [&](int value) { return value > 0 ? percent(value) : w.say("options.off"); };
    const auto item = [&](const char *name, const std::string &value, int id) {
        return MenuItem{w.say("options.item", {{"name", w.say(name)}, {"value", value}}), id};
    };
    Menu m;
    m.kind = kOptionsMenu;
    m.title = w.say("menu.options");
    m.items = {item("options.sound", volume(_prefs.soundVolume), kSound),
               item("options.music", volume(_prefs.musicVolume), kMusic)};
    // Only where the game lets the player choose.
    if (_game.soundChoice)
        m.items.push_back(item("options.sound_effects", w.say(speaker() ? "options.pc_speaker" : "options.sound_card"),
                               kSoundEffects));
    m.items.insert(m.items.end(), {item("options.score_box", onOff(_prefs.scoreBox), kScoreBox),
                                   item("options.speed", percent(_prefs.speed), kSpeed),
                                   item("options.endless", onOff(_prefs.endlessLives), kEndless),
                                   item("options.key_symbols", onOff(_prefs.keySymbols), kKeySymbols),
                                   item("options.fades", onOff(_prefs.fades), kFades),
                                   item("options.timer", onOff(_prefs.levelTimer), kTimer),
                                   item("options.effects", w.say(kEffectsLabels[int(_prefs.effects)]), kEffects)});
    // Only in a game whose levels can shake.
    if (_game.objects & kExtraShake)
        m.items.push_back(item("options.shake", onOff(_prefs.shake), kShake));
    // Only where there's a language to choose.
    if (_languages.size() > 1)
        m.items.push_back(item("options.language", _languages[size_t(languageAt())].name, kLanguage));
    m.selected = selected;
    return m;
}

bool Game::changeOption(int id, int by) {
    const Preferences was = _prefs;
    const auto flag = [&](bool &on) { on = stepped(on ? 1 : 0, kOffOn, by) == 1; };
    switch (id) {
    case kSound:
        _prefs.soundVolume = stepped(_prefs.soundVolume, kVolumes, by);
        break;
    case kMusic:
        _prefs.musicVolume = stepped(_prefs.musicVolume, kVolumes, by);
        break;
    case kScoreBox:
        flag(_prefs.scoreBox);
        break;
    case kSpeed:
        _prefs.speed = stepped(_prefs.speed, kGameSpeeds, by);
        break;
    case kEndless:
        flag(_prefs.endlessLives);
        break;
    case kKeySymbols:
        flag(_prefs.keySymbols);
        break;
    case kFades:
        flag(_prefs.fades);
        break;
    case kTimer:
        flag(_prefs.levelTimer);
        break;
    case kShake:
        flag(_prefs.shake);
        break;
    case kSoundEffects: {
        bool on = speaker();
        flag(on);
        // The game's own choice is left unwritten, as the player never chose it.
        _prefs.speaker = on == _game.speaker ? std::nullopt : std::optional<bool>(on);
        break;
    }
    case kEffects:
        _prefs.effects = Effects(stepped(int(_prefs.effects), kEffectsSteps, by));
        break;
    case kLanguage: {
        std::vector<int> places(_languages.size());
        for (size_t i = 0; i < places.size(); ++i)
            places[i] = int(i);
        const std::string &code = _languages[size_t(stepped(languageAt(), places, by))].code;
        _prefs.language = code == kEnglish ? std::string() : code;
        break;
    }
    default:
        return false;
    }
    if (_prefs == was)
        return false;
    if (_prefs.language != was.language)
        chooseLanguage();
    applyPreferences();
    savePreferences(_target.savePath, _prefs);
    return true;
}

bool Game::speaker() const {
    return _game.soundChoice ? _prefs.speaker.value_or(_game.speaker) : _game.speaker;
}

void Game::applyPreferences() {
    _sounds.setSpeaker(speaker());
    _sounds.setSoundVolume(_prefs.soundVolume);
    _sounds.setMusicVolume(_prefs.musicVolume);
}

Game::Menu Game::slotsMenu(int kind) const {
    Menu m;
    m.kind = kind;
    m.title = _words.say(kind == kLoadMenu ? "menu.load" : "menu.save");
    for (int slot = 1; slot <= kSaveSlots; ++slot) {
        const std::optional<Progress> p = readSlot(slot);
        if (!p) {
            m.items.push_back({_words.say("slots.empty"), kSlot + slot, kind == kSaveMenu});
            continue;
        }
        const int room = (_screen.w - kMenuMargin - kDetailLeft - kDetailRight) / font::kAdvance;
        m.items.push_back({p->name.empty() ? _words.say("slots.saved_game") : p->name, kSlot + slot, true,
                           savedDate(p->saved), progressSummary(*p, size_t(room), _words, episodeName(p->episode))});
    }
    return m;
}

void Game::confirm(int kind, const std::string &title) {
    Menu m;
    m.kind = kind;
    m.title = title;
    m.items = {{_words.say("menu.no"), kNo}, {_words.say("menu.yes"), kYes}};
    pushMenu(m);
}

void Game::choose(const Menu &menu, const MenuItem &item) {
    const auto players = [this] {
        Menu m;
        m.kind = kPlayersMenu;
        m.title = _words.say("menu.players");
        m.items = {{_words.say("menu.one_player"), kOnePlayer}, {_words.say("menu.two_players"), kTwoPlayers}};
        pushMenu(m);
    };
    switch (item.id) {
    case kResume:
        _menus.clear();
        _screenNow = Screen::kPlay;
        break;
    case kNewGame: {
        // Which episode first, where there are several to choose between.
        _newEpisode = _episode;
        if (_game.episodes.size() > 1)
            pushMenu(episodesMenu());
        else
            players();
        break;
    }
    case kOnePlayer:
    case kTwoPlayers: {
        _newPlayers = item.id == kTwoPlayers ? 2 : 1;
        Menu m;
        m.kind = kSkillMenu;
        m.title = _words.say("menu.difficulty");
        m.items = {{_words.say("skill.easy"), kSkillEasy},
                   {_words.say("skill.normal"), kSkillNormal},
                   {_words.say("skill.hard"), kSkillHard}};
        m.selected = 1;
        pushMenu(m);
        break;
    }
    case kSkillEasy:
    case kSkillNormal:
    case kSkillHard:
        newGame(item.id - kSkillEasy);
        break;
    case kLoad:
        pushMenu(slotsMenu(kLoadMenu));
        break;
    case kSave:
        // No-Clip isn't saved: loaded, the player would be stuck in the wall.
        if (anyoneInWall())
            showMessage(_words.say("message.in_wall"));
        else
            pushMenu(slotsMenu(kSaveMenu));
        break;
    case kOptions:
        pushMenu(optionsMenu(0));
        break;
    case kSound:
    case kMusic:
    case kScoreBox:
    case kSpeed:
    case kEndless:
    case kKeySymbols:
    case kFades:
    case kTimer:
    case kEffects:
    case kShake:
    case kSoundEffects:
    case kLanguage:
        if (changeOption(item.id, 0))
            _menus.back() = optionsMenu(menu.selected);
        break;
    case kControls:
        showControls();
        break;
    case kStory:
        showStory(_words.say("menu.story"), readGameText(storyFile()));
        break;
    case kScores:
        _scorePlace = -1;
        _scoresShown = _episode;
        _shownScores = _scores;
        _screenNow = Screen::kScores;
        break;
    case kEditor:
        _editor = true;
        _quit = true;
        break;
    case kEndGame:
        confirm(kEndMenu, _words.say("confirm.end"));
        break;
    case kQuit:
        confirm(kQuitMenu, _words.say("confirm.quit"));
        break;
    case kYes:
        switch (menu.kind) {
        case kQuitMenu:
            _quit = true;
            break;
        case kSaveOverMenu:
            // Back to the slots, should the name be left.
            _menus.pop_back();
            nameForSave(_askedSlot);
            break;
        case kLoadOverMenu:
            _menus.pop_back();
            if (!loadSlot(_askedSlot))
                showMessage(_words.say("message.cant_load"));
            break;
        default:
            _inGame = false;
            startFade();
            _world.reset();
            _checkpoint.reset();
            _menus.clear();
            _sounds.music(_project.titleMusic);
            openMainMenu();
            break;
        }
        break;
    case kNo:
        _menus.pop_back();
        if (_menus.empty())
            openMainMenu();
        break;
    case kTryAgain:
        _menus.clear();
        restartLevel();
        break;
    case kToMap:
        _menus.clear();
        backToMap();
        break;
    default:
        if (item.id >= kLevel) {
            const size_t at = size_t(item.id - kLevel);
            _menus.clear();
            if (at >= _jumpFiles.size() || !_world)
                break;
            const std::string file = _jumpFiles[at];
            // As a map's entrance does: where on the map to come back to, and what's carried.
            if (_world->isMap()) {
                _progress.mapX = _world->player().x / kUnit;
                _progress.mapY = _world->player().y / kUnit;
            }
            takeCarried(_world->carried());
            _progress.cheated = true;
            if (!enter(file, false)) {
                _screenNow = Screen::kPlay;
                showMessage(_words.say("message.no_level", {{"level", file}}));
            }
        } else if (item.id >= kEpisode) {
            _newEpisode = item.id - kEpisode;
            players();
        } else if (item.id > kSlot) {
            const int slot = item.id - kSlot;
            const bool used = readSlot(slot).has_value();
            _askedSlot = slot;
            // Asked first, what's there would be lost: the game being played, or the saved game.
            if (menu.kind == kLoadMenu && _inGame && _world)
                confirm(kLoadOverMenu, _words.say("confirm.load_over"));
            else if (menu.kind == kLoadMenu && !loadSlot(slot))
                showMessage(_words.say("message.cant_load"));
            else if (menu.kind == kSaveMenu && used)
                confirm(kSaveOverMenu, _words.say("confirm.save_over"));
            else if (menu.kind == kSaveMenu)
                nameForSave(slot);
        }
        break;
    }
}

void Game::nameForSave(int slot) {
    const std::optional<Progress> p = readSlot(slot);
    _nameSlot = slot;
    typeName(_words.say("prompt.save_name"),
             p ? (p->name.empty() ? _words.say("slots.saved_game") : p->name) : _world->level().name, kForSave);
}

void Game::showMessage(const std::string &text) {
    _lines = wrapWords(text, kMessageColumns);
    _messagePage = 0;
    _screenNow = Screen::kMessage;
    _input.clear();
}

void Game::showText(const std::string &title, const std::string &text) {
    _textTitle = title;
    _lines = wrapWords(text, kTextColumns);
    _textTop = 0;
    _pages.clear();
    _screenNow = Screen::kText;
}

void Game::showStory(const std::string &title, const std::string &text) {
    std::vector<StoryPage> pages = parseStory(text);
    if (plainStory(pages)) {
        showText(title, pages.empty() ? std::string() : pages[0].text);
        return;
    }
    _textTitle = title;
    _pages = std::move(pages);
    showPage(0);
    _screenNow = Screen::kText;
}

void Game::showPage(int page) {
    _page = std::clamp(page, 0, int(_pages.size()) - 1);
    _lines = wrapWords(_pages[size_t(_page)].text, size_t(pageLayout().columns));
    _textTop = 0;
    _storyTicks = 0;
    _storySkipped = false;
    storyCues(-1, 0);
}

void Game::storyCues(int from, int to) {
    for (const StoryCue &cue : _pages[size_t(_page)].cues) {
        if (cue.at <= from || cue.at > to)
            continue;
        if (cue.kind == CueKind::kSound) {
            for (int i = 0; i < int(Sfx::kCount); ++i)
                if (cue.name == sfxName(Sfx(i)))
                    _sounds.play(Sfx(i));
        } else if (cue.kind == CueKind::kMusic) {
            _sounds.music(cue.name);
            _storyMusic = true;
        }
    }
}

void Game::tickStory() {
    const StoryPage &page = _pages[size_t(_page)];
    // Once skipped, the page waits for a key; till then, it goes on to its end, or to its turn past that.
    // A [turn] before anything else on the page turns it on the first tick.
    const int turn = storyTurn(page) == 0 ? 1 : storyTurn(page);
    if (_storySkipped || _storyTicks >= std::max(storyEnd(page, typedLetters(_lines)), turn))
        return;
    ++_storyTicks;
    storyCues(_storyTicks - 1, _storyTicks);
    if (_storyTicks != turn)
        return;
    _sounds.play(Sfx::kMenuMove);
    if (_page + 1 < int(_pages.size()))
        showPage(_page + 1);
    else
        leaveText();
}

void Game::leaveText() {
    _pages.clear();
    if (_storyMusic)
        _sounds.music(_project.titleMusic);
    _storyMusic = false;
    if (_pending == Pending::kAfterText) {
        _pending = Pending::kNone;
        gameOver(true);
    } else if (_menus.empty()) {
        openMainMenu();
    } else {
        _screenNow = Screen::kMenu;
    }
}

PageLayout Game::pageLayout() const {
    return storyPageLayout(_screen.w, _screen.h, _art, _textTitle,
                           _page < int(_pages.size()) ? &_pages[size_t(_page)] : nullptr);
}

void Game::showControls() {
    std::vector<std::string> lines;
    std::string context;
    std::vector<BoundControl> controls = boundControls(_target.settings);
    // Changing weapons only for a game that has some to change to, and items only for one with some.
    controls.erase(std::remove_if(controls.begin(), controls.end(),
                                  [&](const BoundControl &c) {
                                      return (c.name == "weapon" && _project.weapons.empty()) ||
                                             ((c.name == "item" || c.name == "next_item") && _project.items.empty());
                                  }),
                   controls.end());
    size_t column = kControlColumn;
    for (const BoundControl &control : controls)
        column = std::max(column, font::length(_words.say("control." + control.name)) + 2);
    for (const BoundControl &control : controls) {
        if (control.context != context) {
            if (!context.empty())
                lines.emplace_back();
            context = control.context;
            lines.push_back(_words.say(context == "play"            ? "controls.playing"
                                       : context == kPlayer2Context ? "controls.player2"
                                                                    : "controls.menus"));
        }
        // The inputs after the name, as many to a line as fit, then on under them.
        const std::string label = _words.say("control." + control.name);
        std::string line = " " + label;
        line.append(column - std::min(column, font::length(line)), ' ');
        std::string inputs;
        const std::vector<std::string> names =
            control.inputs.empty() ? std::vector<std::string>{_words.say("controls.not_bound")} : control.inputs;
        for (size_t i = 0; i < names.size(); ++i) {
            const std::string name = names[i] + (i + 1 < names.size() ? "," : "");
            if (!inputs.empty() && column + font::length(inputs) + 1 + font::length(name) > kControlWidth) {
                lines.push_back(line + inputs);
                line.assign(column, ' ');
                inputs.clear();
            }
            inputs += (inputs.empty() ? "" : " ") + name;
        }
        lines.push_back(line + inputs);
    }
    _textTitle = _words.say("menu.controls");
    _lines = std::move(lines);
    _textTop = 0;
    _screenNow = Screen::kText;
}

void Game::typeName(const std::string &prompt, const std::string &start, int purpose) {
    _namePrompt = prompt;
    _name = start.substr(0, text::utf8PrefixBytes(start, kNameLength));
    _namePurpose = purpose;
    _nameAccepted = _nameCancelled = false;
    _nameOffered = !_name.empty();
    _screenNow = Screen::kNameEntry;
    _sys.setTextInput(true);
}

void Game::finishName() {
    if (_namePurpose == kForSave) {
        const bool saved = saveSlot(_nameSlot, _name);
        _menus.clear();
        showMessage(_words.say(saved ? "message.saved" : "message.not_saved"));
        return;
    }
    if (_scorePlace >= 0) {
        _scores.insert(_scores.begin() + _scorePlace, {_name, _progress.score, _progress.goals});
        if (_scores.size() > size_t(kHighScores))
            _scores.resize(size_t(kHighScores));
        saveScores();
    }
    _menus.clear();
    _screenNow = Screen::kScores;
}

std::string Game::readGameText(const std::string &file) const {
    std::string text;
    if (const auto path = fs::findFile(_dir, file))
        readText(*path, text, 1u << 20);
    return text;
}

std::filesystem::path Game::levelPath(const std::string &file) const {
    if (!plainFileName(file))
        return {};
    const auto levels = fs::findDirectory(_dir, levelsFolder(_game, _episode));
    const auto path = levels ? fs::findFile(*levels, file) : std::nullopt;
    return path ? *path : std::filesystem::path();
}

bool Game::cheatsOn() const {
    return cheatsAllowed() && _project.cheats;
}

bool Game::anyoneInWall() const {
    // One dying goes through everything, and isn't stuck by it.
    for (int i = 0; _world && i < _world->players(); ++i)
        if (_world->standing(i) && _world->inWall(i))
            return true;
    return false;
}

bool Game::developerKey(const Event &ev) {
    // An F key alone, in play: no F key is a control's by default, and every Shift, Ctrl and Alt is, so a modifier
    // held for one would work its control as well.
    const uint16_t mods = ev.mods & (keymod::kShift | keymod::kCtrl | keymod::kAlt);
    const int which = int(ev.key) - int(key::kF1) + 1;
    if (!developerMode() || ev.type != EventType::kKeyDown || mods != 0 || which < kGodKey || which > kSkipKey ||
        _screenNow != Screen::kPlay || !_world)
        return false;
    if (ev.repeat)
        return true;
    const auto onOff = [this](const char *name, bool on) {
        showNote(_words.say(name, {{"value", _words.say(on ? "options.on" : "options.off")}}));
    };
    switch (which) {
    case kGodKey:
        _powers.god = !_powers.god;
        _progress.cheated = _progress.cheated || _powers.god;
        onOff("debug.god", _powers.god);
        break;
    case kNoClipKey: {
        // Turned off inside a wall, a player would be stuck there.
        if (_powers.noClip && anyoneInWall()) {
            showNote(_words.say("debug.no_clip_wall"));
            break;
        }
        _powers.noClip = !_powers.noClip;
        _progress.cheated = _progress.cheated || _powers.noClip;
        onOff("debug.no_clip", _powers.noClip);
        break;
    }
    case kGiveKey:
        supplies(true);
        showNote(_words.say("debug.give"));
        break;
    case kLevelsKey: {
        Menu menu = levelsMenu();
        if (!menu.items.empty())
            pushMenu(std::move(menu));
        break;
    }
    case kBoxesKey:
        _boxes = !_boxes;
        onOff("debug.boxes", _boxes);
        break;
    case kSkipKey:
        if (!_world->isMap())
            skipLevel();
        break;
    default:
        break;
    }
    // Not given to the controls, so that a key bound to one too is the debug key's alone.
    return true;
}

void Game::typed(const Event &ev) {
    if (ev.type != EventType::kKeyDown || ev.repeat || ev.key < 'a' || ev.key > 'z' ||
        (ev.mods & (keymod::kCtrl | keymod::kAlt)) != 0)
        return;
    if (!cheatsOn() || _screenNow != Screen::kPlay || !_world || _world->isMap()) {
        _typed.clear();
        return;
    }
    _typed += char(ev.key);
    if (_typed.size() > kCodeLength)
        _typed.erase(0, _typed.size() - kCodeLength);
    for (const CheatCode &code : kCheatCodes) {
        const std::string_view letters = code.letters;
        if (!_typed.ends_with(letters))
            continue;
        _typed.clear();
        _progress.cheated = true;
        _sounds.play(Sfx::kMenuPick);
        switch (code.cheat) {
        case Cheat::kSupplies:
            supplies(false);
            showNote(_words.say("cheat.supplies"));
            break;
        case Cheat::kLives:
            addLives(kCheatLives);
            showNote(_words.say("cheat.lives", {{"lives", std::to_string(kCheatLives)}}));
            break;
        case Cheat::kSkip:
            showNote(_words.say("cheat.skip"));
            skipLevel();
            break;
        }
        return;
    }
}

void Game::showNote(const std::string &text) {
    _note = text;
    _noteUntil = _sys.getMillis() + kNoteMillis;
}

void Game::supplies(bool abilities) {
    World &world = *_world;
    _progress.cheated = true;
    world.giveKeys();
    world.carried().ammo = std::max(world.carried().ammo, kMaxAmmo);
    world.giveWeapons();
    if (abilities)
        world.carried().abilities = kAllAbilities;
}

void Game::addLives(int count) {
    // Lost lives are counted from the level's (or its checkpoint's) start, so those are given them too.
    _progress.lives = std::min(_progress.lives + count, kMaxLives);
    _world->carried().lives = std::min(_world->carried().lives + count, kMaxLives);
    if (_checkpoint)
        _checkpoint->carried().lives = std::min(_checkpoint->carried().lives + count, kMaxLives);
}

void Game::skipLevel() {
    // Left as by a plain exit: no tally, no bonus, no time kept; on to where the level leads.
    _progress.cheated = true;
    _menus.clear();
    levelDone();
}

Game::Menu Game::levelsMenu() {
    _jumpFiles.clear();
    const auto folder = fs::findDirectory(_dir, levelsFolder(_game, _episode));
    std::error_code ec;
    if (folder)
        for (const auto &entry : std::filesystem::directory_iterator(*folder, ec)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_regular_file(ec) && text::toLower(entry.path().extension().string()) == ".lvl" &&
                plainFileName(name))
                _jumpFiles.push_back(name);
        }
    std::stable_sort(_jumpFiles.begin(), _jumpFiles.end());
    Menu m;
    m.kind = kLevelsMenu;
    m.title = _words.say("debug.levels");
    for (size_t i = 0; i < _jumpFiles.size(); ++i) {
        const std::string &file = _jumpFiles[i];
        m.items.push_back({levelName(file), kLevel + int(i), true, file});
        if (_world && file == _world->file())
            m.selected = int(i);
    }
    return m;
}

void Game::useEpisode(int episode) {
    _episode = episode;
    // The worlds hold the project by its address, so it's changed in place, between ticks: one still there is
    // replaced at once (newGame, loadSlot), or, that failing, has its episode put back (loadSlot).
    _project = episodeProject(_game, episode);
    _levelNames.clear();
    _hasStory = !text::trim(readGameText(storyFile())).empty();
    loadScores();
    loadTimes();
}

std::string Game::episodeId() const {
    return _episode >= 0 ? _game.episodes[size_t(_episode)].id : std::string();
}

std::string Game::episodeName(const std::string &id) const {
    if (_game.episodes.size() < 2)
        return {};
    const int at = id.empty() ? 0 : episodeIndex(_game, id);
    return at >= 0 ? _game.episodes[size_t(at)].shownName() : id;
}

bool Game::episodeOpen(int episode) const {
    const std::string &needs = _game.episodes[size_t(episode)].needs;
    return needs.empty() || _finished.count(needs) > 0;
}

Game::Menu Game::episodesMenu() const {
    Menu m;
    m.kind = kEpisodeMenu;
    m.title = _words.say("menu.episode");
    for (size_t i = 0; i < _game.episodes.size(); ++i) {
        const Episode &e = _game.episodes[i];
        const bool open = episodeOpen(int(i));
        const int needs = episodeIndex(_game, e.needs);
        const std::string need = needs >= 0 ? _game.episodes[size_t(needs)].shownName() : e.needs;
        MenuItem item{e.shownName(), kEpisode + int(i)};
        item.locked = !open;
        item.right = !open                   ? _words.say("episode.locked")
                     : _finished.count(e.id) ? _words.say("episode.finished")
                                             : std::string();
        // Why it's locked, before what it's about.
        item.detail = open ? e.blurb : text::trim(_words.say("episode.needs", {{"episode", need}}) + " " + e.blurb);
        m.items.push_back(std::move(item));
    }
    m.selected = std::max(0, _newEpisode);
    return m;
}

void Game::finishEpisode() {
    if (_episode < 0 || !_finished.insert(episodeId()).second || _target.savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(_target.savePath, ec);
    if (const Error e = writeText(_target.savePath / kFinishedFile, writeFinished(_finished)))
        log::warning("Platformer: %s", e.message.c_str());
}

std::string Game::storyFile() const {
    const std::string own = _episode >= 0 ? _game.episodes[size_t(_episode)].story : std::string();
    return own.empty() ? "story.txt" : own;
}

std::string Game::endingFile() const {
    const std::string own = _episode >= 0 ? _game.episodes[size_t(_episode)].ending : std::string();
    return own.empty() ? "ending.txt" : own;
}

Carried Game::carriedFromProgress() const {
    Carried c;
    c.score = _progress.score;
    c.nextLife = _progress.nextLife;
    c.lives = _progress.lives;
    c.ammo = _progress.ammo;
    c.drops = _progress.drops;
    c.goals = _progress.goals;
    c.abilities = (_project.abilities | _progress.abilities) & kAllAbilities;
    c.healthUps = _progress.healthUps;
    // By name, so that a game.ini that makes them in another order, or no longer makes one, still reads.
    for (const auto &[name, shots] : _progress.weapons)
        if (const int i = weaponIndex(_project, name); i >= 0) {
            c.weapons |= 1 << i;
            c.weaponAmmo[size_t(i)] = shots;
        }
    for (size_t i = 0; i < c.weapon.size(); ++i)
        if (const int held = weaponIndex(_project, _progress.weapon[i]); held >= 0 && (c.weapons >> held & 1))
            c.weapon[i] = held;
    // Items by name too, no more than the game now lets be carried.
    for (const auto &[name, count] : _progress.items)
        if (const int i = itemIndex(_project, name); i >= 0)
            c.items[size_t(i)] = std::min(count, _project.items[size_t(i)].max);
    for (size_t i = 0; i < c.item.size(); ++i)
        if (const int chosen = itemIndex(_project, _progress.item[i]); chosen >= 0 && c.items[size_t(chosen)] > 0)
            c.item[i] = chosen;
    return c;
}

void Game::takeCarried(const Carried &c) {
    _progress.score = c.score;
    _progress.nextLife = c.nextLife;
    _progress.lives = c.lives;
    _progress.ammo = c.ammo;
    _progress.drops = c.drops;
    _progress.goals = c.goals;
    _progress.abilities = c.abilities & ~_project.abilities & kAllAbilities;
    _progress.healthUps = c.healthUps;
    _progress.weapons.clear();
    for (size_t i = 0; i < _project.weapons.size(); ++i)
        if (c.weapons >> i & 1)
            _progress.weapons[_project.weapons[i].name] = c.weaponAmmo[i];
    for (size_t i = 0; i < c.weapon.size(); ++i)
        _progress.weapon[i] = c.weapon[i] >= 0 && c.weapon[i] < int(_project.weapons.size())
                                  ? _project.weapons[size_t(c.weapon[i])].name
                                  : std::string();
    _progress.items.clear();
    for (size_t i = 0; i < _project.items.size(); ++i)
        if (c.items[i] > 0)
            _progress.items[_project.items[i].name] = c.items[i];
    for (size_t i = 0; i < c.item.size(); ++i)
        _progress.item[i] = c.item[i] >= 0 && c.item[i] < int(_project.items.size())
                                ? _project.items[size_t(c.item[i])].name
                                : std::string();
}

void Game::newGame(int skill) {
    if (!_game.episodes.empty())
        useEpisode(std::clamp(_newEpisode, 0, int(_game.episodes.size()) - 1));
    _progress = {};
    // The debug keys' powers are the game's being played, not the next one's.
    _powers = {};
    _progress.episode = episodeId();
    _progress.skill = skill;
    _progress.players = _newPlayers;
    _input.setPlayers(_newPlayers);
    const SkillTuning &tuning = skillTuning(_project, skill);
    _progress.lives = std::clamp(_project.lives + tuning.extraLives, 1, 99);
    _progress.ammo = std::clamp(_project.ammo + tuning.extraAmmo, 0, 99);
    _progress.nextLife = _project.extraLife;
    _inGame = true;
    _menus.clear();
    if (!enter(_project.start, false))
        cantRead(_words.say("message.first_level", {{"level", _project.start}}));
}

bool Game::enter(const std::string &file, bool fromMap) {
    Level level;
    const std::filesystem::path path = levelPath(file);
    if (path.empty() || loadLevel(path, level, _art.tiles().count())) {
        log::warning("Platformer: the level %s can't be read", file.c_str());
        return false;
    }
    _checkpoint.reset();
    _resumed = false;
    startFade();
    _world.emplace(level, file, _art.tiles(), _project, _progress.skill, carriedFromProgress(), _progress.taken,
                   _progress.done, _progress.players);
    if (level.kind == LevelKind::kMap) {
        const int x = _progress.mapX * kUnit;
        const int y = _progress.mapY * kUnit;
        if (_progress.map == file && (x != 0 || y != 0) && roomOnMap(*_world, x, y))
            _world->placePlayer(x, y);
        _progress.map = file;
        _progress.level.clear();
        _sounds.music(level.music.empty() ? _project.mapMusic : level.music);
        _screenNow = Screen::kPlay;
    } else {
        _progress.level = file;
        _sounds.music(level.music);
        _cardTicks = kCardTicks;
        _screenNow = Screen::kCard;
        if (fromMap)
            _sounds.play(Sfx::kEnter);
    }
    _camera.follow(*_world, _screen.w, _screen.h, true);
    _input.clear();
    return true;
}

void Game::startFade() {
    if (!_prefs.fades)
        return;
    _fadeFrom = _screen;
    _fadeTicks = kFadeTicks;
}

void Game::drawFade() {
    if (_fadeTicks <= 0 || _fadeFrom.w != _screen.w || _fadeFrom.h != _screen.h)
        return;
    constexpr int kHalf = kFadeTicks / 2;
    const bool old = _fadeTicks > kHalf;
    if (old)
        _screen.pixels = _fadeFrom.pixels;
    const int dark = old ? kFadeTicks - _fadeTicks : _fadeTicks;
    canvas::shade(_screen, 0, 0, _screen.w, _screen.h, {0, 0, 0}, dark * 255 / kHalf);
}

void Game::playSounds(World &world) {
    for (const Sfx sfx : world.takeSounds())
        _sounds.play(sfx);
}

bool Game::readLevel(const std::string &file, Level &out) const {
    const std::filesystem::path path = levelPath(file);
    return !path.empty() && !loadLevel(path, out, _art.tiles().count());
}

void Game::startDemo() {
    _titleTicks = 0;
    // As the editor's try starts a level, which is where a demo is recorded: in its episode, put back after it.
    _demoEpisode = _episode;
    const auto carried = [this] {
        Carried c;
        c.lives = std::max(1, _project.lives);
        c.ammo = std::max(0, _project.ammo);
        c.nextLife = _project.extraLife;
        c.abilities = _project.abilities;
        return c;
    };
    Level level;
    // The game's own demos in turn; else the engine's player in the first level, or the first a map leads to.
    const std::vector<std::string> files = demoFiles(_dir);
    const auto folder = fs::findDirectory(_dir, kDemosFolder);
    for (size_t tries = 0; tries < files.size() && folder; ++tries) {
        const std::string &file = files[_demoTurn++ % files.size()];
        std::string text;
        Demo demo;
        const bool read = readText(*folder / file, text, 1u << 22) && !parseDemo(text, demo);
        const int episode = read ? episodeOf(_game, demo.episode) : kNoEpisode;
        if (episode != kNoEpisode && episode != _episode)
            useEpisode(episode);
        if (episode == kNoEpisode || !readLevel(demo.level, level) || level.kind == LevelKind::kMap ||
            demo.ticks.empty()) {
            log::warning("Platformer: the demo %s can't be played", file.c_str());
            continue;
        }
        World world(level, demo.level, _art.tiles(), _project, demo.skill, carried());
        if (demo.fromSpot)
            world.startAt(demo.startX, demo.startY);
        _demo.emplace(std::move(world), std::move(demo.ticks));
        break;
    }
    if (!_demo) {
        if (!_game.episodes.empty() && _episode != 0)
            useEpisode(0);
        std::string file = _project.start;
        bool playable = readLevel(file, level);
        if (playable && level.kind == LevelKind::kMap) {
            const auto entrance = std::find_if(level.objects.begin(), level.objects.end(), [](const LevelObject &o) {
                return o.type == "entrance" && !objectProp(o, "level").empty();
            });
            playable = entrance != level.objects.end();
            if (playable)
                file = objectProp(*entrance, "level");
            playable = playable && readLevel(file, level) && level.kind != LevelKind::kMap;
        }
        if (!playable) {
            if (_episode != _demoEpisode)
                useEpisode(_demoEpisode);
            return;
        }
        _demo.emplace(World(level, file, _art.tiles(), _project, kNormal, carried()), std::vector<DemoTick>());
    }
    startFade();
    _camera.follow(_demo->world(), _screen.w, _screen.h, true);
    _sounds.music(_demo->world().level().music);
    _screenNow = Screen::kDemo;
    _input.clear();
}

void Game::endDemo() {
    startFade();
    _demo.reset();
    if (_episode != _demoEpisode)
        useEpisode(_demoEpisode);
    _titleTicks = 0;
    _sounds.music(_project.titleMusic);
    _screenNow = Screen::kTitle;
    _input.clear();
}

void Game::tickPlay() {
    World &world = *_world;
    world.setPowers(_powers);
    if (_progress.players == 2)
        world.tick(_input.takeControls(0), _input.takeControls(1));
    else
        world.tick(_input.takeControls());
    playSounds(world);
    if (world.takeCheckpoint())
        _checkpoint = world;
    _camera.follow(world, _screen.w, _screen.h, false);
    const std::string message = world.takeMessage();
    if (!message.empty()) {
        showMessage(message);
        return;
    }
    switch (world.outcome()) {
    case Outcome::kPlaying:
        break;
    case Outcome::kEnter: {
        const std::string level = world.enterLevel();
        _progress.mapX = world.player().x / kUnit;
        _progress.mapY = world.player().y / kUnit;
        takeCarried(world.carried());
        if (!enter(level, true)) {
            enter(_progress.map, false);
            showMessage(_words.say("message.no_level", {{"level", level}}));
        }
        break;
    }
    case Outcome::kExited: {
        // Every level's end is marked; one with something to tally shows it for longer.
        const bool tallied = world.tally().shown();
        recordTime(world);
        world.awardBonus();
        _lines = tallyLines(world.tally());
        _cardLength = _cardTicks = tallied ? kTallyTicks : kDoneTicks;
        _screenNow = Screen::kTally;
        if (tallied)
            _sounds.play(Sfx::kPoints);
        break;
    }
    case Outcome::kDied:
        died();
        break;
    }
}

void Game::levelDone() {
    const World &world = *_world;
    const std::string file = world.file();
    const bool final = world.level().final;
    const std::string next = world.level().next;
    // The exit gone in at can lead somewhere of its own, put the player at a spot on the map, and mark a name done.
    const int door = world.exitObject();
    const LevelObject *exit =
        door >= 0 && door < int(world.level().objects.size()) ? &world.level().objects[size_t(door)] : nullptr;
    const std::string to = exit ? objectProp(*exit, "to") : "";
    const std::string arrive = exit ? objectProp(*exit, "arrive") : "";
    const std::string mark = exit ? objectProp(*exit, "mark") : "";
    takeCarried(world.carried());
    _progress.taken = world.taken();
    _progress.done.insert(file);
    if (markName(mark))
        _progress.done.insert(mark);
    _progress.level.clear();
    const bool allGoals = _project.goalCount > 0 && _progress.goals >= _project.goalCount;
    if (final || allGoals) {
        _won = true;
        finishEpisode();
        _pending = Pending::kAfterText;
        startFade();
        _world.reset();
        _sounds.music(_project.titleMusic);
        showStory(_words.say("ending.title"), endingText(readGameText(endingFile()), _project.title, _words));
        return;
    }
    // The exit's own way on first; else a game with a map goes back to it, one without on to the level's next; with
    // none, it's won. One named that can't be read is the game's fault, and no win.
    const bool toMap = to.empty() && !_progress.map.empty();
    const std::string onTo = !to.empty() ? to : toMap ? _progress.map : next;
    if (!onTo.empty()) {
        if (!enter(onTo, false)) {
            cantRead(toMap ? _words.say("message.no_map", {{"map", onTo}})
                           : _words.say("message.no_level", {{"level", onTo}}));
            return;
        }
        if (_world->isMap() && _world->placeAt(arrive))
            _camera.follow(*_world, _screen.w, _screen.h, true);
        return;
    }
    _won = true;
    finishEpisode();
    _pending = Pending::kAfterText;
    startFade();
    _world.reset();
    showText(_words.say("ending.title"), _words.say("ending.done", {{"title", _project.title}}));
}

void Game::died() {
    const World &dead = *_world;
    // A life is lost from those the level, or its checkpoint, began with, and those lost since by one of two
    // falling while the other played on.
    const int lostSince = dead.lost() - (_checkpoint ? _checkpoint->lost() : 0);
    int lives = (_checkpoint ? _checkpoint->carried().lives : _progress.lives) - lostSince - 1;
    if (lives <= 0 && !_prefs.endlessLives) {
        _progress.lives = 0;
        gameOver(false);
        return;
    }
    // Lives Never Run Out keeps the last, and the game's score out of the high scores from now on.
    if (lives <= 0) {
        lives = 1;
        _progress.assisted = true;
    }
    if (_checkpoint)
        _checkpoint->carried().lives = lives;
    _progress.lives = lives;
    Menu m;
    m.kind = kDiedMenu;
    m.title = _words.say("died.title", {{"level", dead.level().name}});
    m.items.push_back({_words.say("died.try_again"), kTryAgain});
    if (!_progress.map.empty())
        m.items.push_back({_words.say("died.to_map"), kToMap});
    _menus.clear();
    pushMenu(m);
}

void Game::restartLevel() {
    if (_checkpoint) {
        startFade();
        _world = _checkpoint;
        _world->respawn();
        _camera.follow(*_world, _screen.w, _screen.h, true);
        _screenNow = Screen::kPlay;
        _input.clear();
        return;
    }
    const std::string level = _progress.level;
    if (enter(level, false))
        return;
    // Back to the map for another, where there's one.
    _progress.level.clear();
    const std::string message = _words.say("message.no_level", {{"level", level}});
    if (!_progress.map.empty() && enter(_progress.map, false))
        showMessage(message);
    else
        cantRead(message);
}

void Game::backToMap() {
    _progress.level.clear();
    if (!enter(_progress.map, false))
        cantRead(_words.say("message.no_map", {{"map", _progress.map}}));
}

void Game::cantRead(const std::string &message) {
    // The game's fault, not the player's: no game over, and no high score.
    _inGame = false;
    _world.reset();
    _checkpoint.reset();
    _menus.clear();
    _sounds.music(_project.titleMusic);
    showMessage(message);
}

void Game::gameOver(bool won) {
    _scoresShown = _episode;
    startFade();
    _world.reset();
    _checkpoint.reset();
    _inGame = false;
    _sounds.music(_project.titleMusic);
    if (_progress.assisted || _progress.cheated) {
        _scorePlace = -1;
        _menus.clear();
        const char *said = _progress.cheated ? (won ? "message.cheated_won" : "message.cheated_lost")
                                             : (won ? "message.assisted_won" : "message.assisted_lost");
        showMessage(_words.say(said, {{"score", std::to_string(_progress.score)}}));
        return;
    }
    _scorePlace = highScorePlace(_scores, _progress.score);
    if (_scorePlace >= 0) {
        const bool two = _progress.players == 2;
        typeName(_words.say(won ? (two ? "prompt.scores_won" : "prompt.score_won")
                                : (two ? "prompt.scores_lost" : "prompt.score_lost")),
                 "", kForScore);
        return;
    }
    _menus.clear();
    if (!won) {
        showMessage(_words.say("message.game_over"));
        return;
    }
    _screenNow = Screen::kScores;
}

std::optional<Progress> Game::readSlot(int slot) const {
    std::string text;
    Progress p;
    if (_target.savePath.empty() || !readText(saveFile(_target.savePath, slot), text, kMaxSaveBytes) ||
        parseProgress(text, p))
        return std::nullopt;
    return p;
}

bool Game::loadSlot(int slot) {
    std::string text;
    Progress p;
    if (_target.savePath.empty() || !readText(saveFile(_target.savePath, slot), text, kMaxSaveBytes) ||
        parseProgress(text, p))
        return false;
    // Of an episode the game has.
    const int episode = episodeOf(_game, p.episode);
    if (episode == kNoEpisode)
        return false;
    const Progress before = _progress;
    const int episodeBefore = _episode;
    if (episode != _episode)
        useEpisode(episode);
    _progress = p;
    _progress.episode = episodeId();
    _input.setPlayers(p.players);
    // The world holds it from here on, and saves it afresh.
    _progress.levelState.clear();
    _progress.checkpointState.clear();
    _progress.mapState.clear();
    _inGame = true;
    _menus.clear();
    const std::string file = p.level.empty() ? p.map : p.level;
    if (!enter(file, false)) {
        _progress = before;
        if (_episode != episodeBefore)
            useEpisode(episodeBefore);
        _input.setPlayers(before.players);
        _inGame = _world.has_value();
        return false;
    }
    // Only once loaded: a saved game that can't be leaves the game being played its powers.
    _powers = {};
    // A map's wanderers where they were; a map changed since is as it starts, the player where they stood.
    if (_world->isMap()) {
        if (!p.mapState.empty() && _world->loadState(p.mapState))
            _camera.follow(*_world, _screen.w, _screen.h, true);
        return true;
    }
    if (p.levelState.empty())
        return true;
    // Its checkpoint first, on the level as it began, then the level as it was saved.
    const World start = *_world;
    if (!_world->loadState(p.levelState)) {
        log::warning("Platformer: the level %s isn't as it was saved", file.c_str());
        showMessage(_words.say("message.changed"));
        return true;
    }
    if (!p.checkpointState.empty()) {
        World checkpoint = start;
        if (checkpoint.loadState(p.checkpointState))
            _checkpoint = std::move(checkpoint);
    }
    _resumed = true;
    _camera.follow(*_world, _screen.w, _screen.h, true);
    return true;
}

bool Game::saveSlot(int slot, const std::string &name) {
    if (_target.savePath.empty() || !_world || anyoneInWall())
        return false;
    // On the map, from where the player stands; in a level, as it is, with the checkpoint to go back to.
    Progress p = _progress;
    p.name = name;
    p.place = _world->level().name;
    p.saved = int64_t(std::time(nullptr));
    if (_world->isMap()) {
        p.mapX = _world->player().x / kUnit;
        p.mapY = _world->player().y / kUnit;
        if (_world->wanderers())
            p.mapState = _world->saveState();
    } else if (_world->outcome() == Outcome::kPlaying) {
        p.levelState = _world->saveState();
        if (_checkpoint)
            p.checkpointState = _checkpoint->saveState();
    }
    std::error_code ec;
    std::filesystem::create_directories(saveFile(_target.savePath, slot).parent_path(), ec);
    if (const Error e = writeText(saveFile(_target.savePath, slot), writeProgress(p))) {
        log::warning("Platformer: %s", e.message.c_str());
        return false;
    }
    return true;
}

namespace {

// An episode's file of the save folder (episodeFile); the first episode's, while it has none, the game's from
// before it had episodes.
std::optional<std::string> readEpisodeFile(const std::filesystem::path &savePath, const char *name,
                                           const std::string &episode, bool first) {
    std::string text;
    if (savePath.empty())
        return std::nullopt;
    if (readText(episodeFile(savePath, name, episode), text, 1u << 20))
        return text;
    if (first && !episode.empty() && !std::filesystem::exists(episodeFile(savePath, name, episode)) &&
        readText(episodeFile(savePath, name, ""), text, 1u << 20))
        return text;
    return std::nullopt;
}

} // namespace

std::vector<HighScore> Game::readScores(int episode) const {
    const std::string id = episode >= 0 ? _game.episodes[size_t(episode)].id : std::string();
    const std::optional<std::string> text = readEpisodeFile(_target.savePath, "scores", id, episode == 0);
    return text ? parseHighScores(*text) : std::vector<HighScore>();
}

void Game::loadScores() {
    _scores = readScores(_episode);
}

void Game::saveScores() {
    if (_target.savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(_target.savePath, ec);
    if (const Error e = writeText(episodeFile(_target.savePath, "scores", episodeId()), writeHighScores(_scores)))
        log::warning("Platformer: %s", e.message.c_str());
}

void Game::loadTimes() {
    const std::optional<std::string> text = readEpisodeFile(_target.savePath, "times", episodeId(), _episode == 0);
    _times = text ? parseBestTimes(*text) : BestTimes();
}

void Game::saveTimes() {
    if (_target.savePath.empty())
        return;
    std::error_code ec;
    std::filesystem::create_directories(_target.savePath, ec);
    if (const Error e = writeText(episodeFile(_target.savePath, "times", episodeId()), writeBestTimes(_times)))
        log::warning("Platformer: %s", e.message.c_str());
}

void Game::recordTime(const World &world) {
    _doneTicks = world.ticks();
    _doneBest = _times.best(_progress.skill, world.file());
    // As for the high scores: a game Lives Never Run Out has kept going keeps no time, and Game Speed changes none,
    // the time being the game's ticks.
    _newBest = !_progress.assisted && !_progress.cheated && _times.record(_progress.skill, world.file(), _doneTicks);
    if (_newBest)
        saveTimes();
}

Camera Game::shaken(const World &world) const {
    Camera camera = _camera;
    int dx = 0;
    int dy = 0;
    if (_prefs.shake)
        shakeOffset(world, dx, dy);
    camera.x += dx;
    camera.y += dy;
    return camera;
}

void Game::draw() {
    Surface &s = _screen;
    if (_screenNow == Screen::kDemo && _demo) {
        drawWorld(s, _demo->world(), _art, shaken(_demo->world()), _prefs.keySymbols, _prefs.effects);
        if (_prefs.scoreBox)
            drawScoreBox(s, _demo->world(), _art, _words);
        drawBossBar(s, _demo->world(), _camera);
        drawWordStrip(s, _demo->world());
    } else if (_world && _screenNow != Screen::kTitle) {
        drawWorld(s, *_world, _art, shaken(*_world), _prefs.keySymbols, _prefs.effects);
        if (_prefs.scoreBox)
            drawScoreBox(s, *_world, _art, _words);
        if (_prefs.levelTimer && !_world->isMap())
            drawLevelTimer(s, *_world);
        drawBossBar(s, *_world, _camera);
        drawWordStrip(s, *_world);
        if (_boxes)
            drawCollisionBoxes(s, *_world, _camera);
        if (_screenNow == Screen::kPlay)
            drawEntrance();
    } else {
        drawTitle();
    }
    switch (_screenNow) {
    case Screen::kTitle:
        if (_millis / 500 % 2)
            centred(s, 176, _words.say("title.press_key"), kWhite);
        break;
    case Screen::kDemo:
        centred(s, s.h - 24, _words.say("title.demo"), kYellow);
        if (_millis / 500 % 2)
            centred(s, s.h - 12, _words.say("title.press_key"), kWhite);
        break;
    case Screen::kMenu:
        if (!_menus.empty())
            drawMenu(_menus.back());
        break;
    case Screen::kStatus:
        drawStatus();
        break;
    case Screen::kMessage:
        drawWindow("", messagePage(_lines, _messagePage, _words), 0);
        break;
    case Screen::kCard:
        drawWindow("", {_words.say(_resumed ? "card.back_in" : "card.entering"), _world ? _world->level().name : ""},
                   0);
        break;
    case Screen::kTally:
        drawWindow(_world ? _world->level().name : "", _lines, 30);
        break;
    case Screen::kText:
        drawText();
        break;
    case Screen::kScores:
        drawScores();
        break;
    case Screen::kNameEntry:
        drawWindow(_namePrompt, {_name + (_millis / 400 % 2 ? "_" : " ")}, 40);
        break;
    case Screen::kPlay:
        break;
    }
    // Over the card too, as a level skipped goes straight to the next one's.
    if ((_screenNow == Screen::kPlay || _screenNow == Screen::kCard) && _millis < _noteUntil)
        canvas::shadowText(s, (s.w - canvas::textWidth(_note)) / 2, s.h - 20, _note, kYellow);
    drawFade();
}

void Game::drawTitle() {
    drawTitleScreen(_screen, _art, _dir, _project, _words);
}

void Game::drawText() {
    drawTextScreen(_screen, _art, _textTitle, _pages, _page, _lines, _textTop, _storyTicks, _words);
}

void Game::drawWindow(const std::string &title, const std::vector<std::string> &lines, int width) {
    drawTextWindow(_screen, title, lines, width, 0, 0, _screen.w, _screen.h);
}

void Game::drawMenu(const Menu &menu) {
    if (menu.kind == kEpisodeMenu) {
        drawEpisodes(menu);
        return;
    }
    Surface &s = _screen;
    // In characters, as the font draws them, for words of any language.
    int columns = int(font::length(menu.title));
    int rows = 0;
    for (const MenuItem &item : menu.items) {
        columns = std::max(columns, int(font::length(item.label)) + 3);
        if (!item.right.empty())
            columns = std::max(columns, int(font::length(item.label) + font::length(item.right)) + 5);
        if (!item.detail.empty())
            columns = std::max(columns, int(font::length(item.detail)) + 4);
        rows += item.detail.empty() ? 1 : 2;
    }
    // A menu too long for the screen (the debug keys' levels) shows the part round the item chosen, a line an item,
    // and under it a line for the mark of more below; the mark of more above goes in the line under the title.
    const int fit = (s.h - 16) / font::kLineHeight - 2;
    size_t first = 0;
    size_t end = menu.items.size();
    const bool scrolls = rows > fit && rows == int(menu.items.size());
    if (scrolls) {
        const int n = int(menu.items.size());
        const int shown = fit - 1;
        first = size_t(std::clamp(menu.selected - shown / 2, 0, std::max(0, n - shown)));
        end = std::min(menu.items.size(), first + size_t(shown));
        rows = int(end - first) + 1;
    }
    const int w = std::min(s.w - kMenuMargin, columns * font::kAdvance + 24);
    const int h = (rows + 2) * font::kLineHeight + 16;
    const int x = (s.w - w) / 2;
    const int y = (s.h - h) / 2;
    canvas::panel(s, x, y, w, h);
    canvas::text(s, x + (w - canvas::textWidth(menu.title)) / 2, y + 9, menu.title, kYellow);
    int ty = y + 9 + 2 * font::kLineHeight;
    for (size_t i = first; i < end; ++i) {
        const MenuItem &item = menu.items[i];
        const bool here = int(i) == menu.selected;
        if (here)
            drawSprite(s, _art, _millis / 200 % 2 ? "item.drop1" : "item.drop0", x + 14, ty + 9);
        const Color colour = !item.enabled || item.locked ? kDim : here ? kWhite : kGrey;
        canvas::text(s, x + 24, ty, item.label, colour);
        if (!item.right.empty())
            canvas::text(s, x + w - 10 - canvas::textWidth(item.right), ty, item.right, colour);
        ty += font::kLineHeight;
        if (!item.detail.empty()) {
            canvas::text(s, x + kDetailLeft, ty, item.detail, kGrey);
            ty += font::kLineHeight;
        }
    }
    if (scrolls) {
        if (first > 0)
            drawMoreMark(s, x + w / 2, y + 9 + font::kLineHeight, true);
        if (end < menu.items.size())
            drawMoreMark(s, x + w / 2, ty, false);
    }
}

void Game::drawEpisodes(const Menu &menu) {
    Surface &s = _screen;
    // Each episode a line; under them the chosen one's blurb, as many lines as the longest takes (up to
    // kBlurbLines), so that the panel stays put as the choice moves; over it, its picture.
    constexpr int kBlurbLines = 3;
    constexpr int kMargin = 4;
    int columns = std::max(36, int(font::length(menu.title)));
    for (const MenuItem &item : menu.items)
        columns = std::max(columns, int(font::length(item.label) + font::length(item.right)) + 5);
    const int w = std::min(s.w - kMenuMargin, columns * font::kAdvance + 24);
    const size_t wrap = size_t((w - 20) / font::kAdvance);
    int blurbRows = 0;
    for (const MenuItem &item : menu.items)
        blurbRows = std::max(blurbRows, std::min(kBlurbLines, int(wrapWords(item.detail, wrap).size())));
    const int rows = int(menu.items.size()) + 2 + (blurbRows > 0 ? blurbRows + 1 : 0);
    const int h = rows * font::kLineHeight + 16;
    const int x = (s.w - w) / 2;
    const int chosen = std::clamp(menu.selected, 0, std::max(0, int(menu.items.size()) - 1));
    const int episode = menu.items.empty() ? -1 : menu.items[size_t(chosen)].id - kEpisode;
    const image::Image *picture = episode >= 0 && episode < int(_game.episodes.size())
                                      ? _art.backdrop(_game.episodes[size_t(episode)].picture)
                                      : nullptr;
    int y = (s.h - h) / 2;
    if (picture) {
        // The panel at the foot, the picture's middle in the room over it.
        y = s.h - h - kMargin;
        const int pw = std::min(picture->w, s.w - 2 * kMargin);
        const int ph = std::min(picture->h, y - 2 * kMargin);
        if (ph > 0)
            canvas::picture(s, *picture, (picture->w - pw) / 2, (picture->h - ph) / 2, pw, ph, (s.w - pw) / 2,
                            kMargin + (y - 2 * kMargin - ph) / 2);
    }
    canvas::panel(s, x, y, w, h);
    canvas::text(s, x + (w - canvas::textWidth(menu.title)) / 2, y + 9, menu.title, kYellow);
    int ty = y + 9 + 2 * font::kLineHeight;
    for (size_t i = 0; i < menu.items.size(); ++i) {
        const MenuItem &item = menu.items[i];
        const bool here = int(i) == chosen;
        if (here)
            drawSprite(s, _art, _millis / 200 % 2 ? "item.drop1" : "item.drop0", x + 14, ty + 9);
        const Color colour = item.locked ? kDim : here ? kWhite : kGrey;
        canvas::text(s, x + 24, ty, item.label, colour);
        if (!item.right.empty())
            canvas::text(s, x + w - 10 - canvas::textWidth(item.right), ty, item.right, colour);
        ty += font::kLineHeight;
    }
    if (menu.items.empty())
        return;
    ty += font::kLineHeight;
    const std::vector<std::string> blurb = wrapWords(menu.items[size_t(chosen)].detail, wrap);
    for (size_t i = 0; i < blurb.size() && int(i) < blurbRows; ++i) {
        canvas::text(s, x + 10, ty, blurb[i], kGrey);
        ty += font::kLineHeight;
    }
}

std::vector<std::string> Game::menuText() const {
    if (_screenNow != Screen::kMenu || _menus.empty())
        return {};
    const Menu &menu = _menus.back();
    std::vector<std::string> out = {menu.title};
    for (const MenuItem &item : menu.items)
        out.push_back(item.label + (item.right.empty() ? "" : "  " + item.right) +
                      (item.detail.empty() ? "" : "  " + item.detail));
    return out;
}

// The status window's and Level Done's labels, for the width of their column.
const char *const kLabels[] = {"label.score",      "label.extra_life", "label.lives",   "label.shots", "label.drops",
                               "label.keys",       "label.abilities",  "label.secrets", "label.time",  "label.best",
                               "label.difficulty", "label.players",    "label.items",   "label.bonus"};

std::string Game::labelled(const std::string &label, const std::string &value) const {
    // As wide as the widest of the engine's labels, and a space; a longer one, the game's goal's, has the space alone.
    size_t column = font::length(_words.say("label.player", {{"player", "2"}}));
    for (const char *key : kLabels)
        column = std::max(column, font::length(_words.say(key)));
    // Those of health and boosts only in a game that has them, so that another's column is as it was.
    if (_project.health > 0)
        column = std::max({column, font::length(_words.say("label.health")),
                           font::length(_words.say("label.health_of", {{"player", "2"}}))});
    if (_project.boosts != 0)
        column = std::max(column, font::length(_words.say("label.boost")));
    std::string line = label;
    line.append(column + 1 - std::min(column, font::length(line)), ' ');
    return line + value;
}

void Game::drawStatus() {
    drawWindow(_words.say("status.title"), statusText(), 30);
}

std::vector<std::string> Game::statusText() const {
    if (!_world)
        return {};
    const World &world = *_world;
    const Carried &c = world.carried();
    const Words &w = _words;
    const auto of = [&](int count, int total) {
        return w.say("value.of", {{"count", std::to_string(count)}, {"total", std::to_string(total)}});
    };
    std::vector<std::string> lines;
    lines.push_back(w.say(world.isMap() ? "status.on_map" : "status.in", {{"level", world.level().name}}));
    lines.push_back("");
    lines.push_back(labelled(w.say("label.score"), std::to_string(c.score)));
    if (_project.extraLife > 0)
        lines.push_back(labelled(w.say("label.extra_life"), std::to_string(c.nextLife)));
    lines.push_back(labelled(w.say("label.lives"), std::to_string(c.lives)));
    lines.push_back(labelled(w.say("label.shots"), std::to_string(c.ammo)));
    // The game's weapons had, each with its shots; with health, each player's; a boost, and its seconds left.
    for (size_t i = 0; i < _project.weapons.size(); ++i)
        if (c.weapons >> i & 1)
            lines.push_back(labelled(_project.weapons[i].shownName(), _project.weapons[i].unlimited
                                                                          ? w.say("value.unlimited")
                                                                          : std::to_string(c.weaponAmmo[i])));
    for (int i = 0; i < world.players() && world.fullHealth() > 0 && !world.isMap(); ++i)
        lines.push_back(labelled(world.players() == 2 ? w.say("label.health_of", {{"player", std::to_string(i + 1)}})
                                                      : w.say("label.health"),
                                 of(world.player(i).health, world.fullHealth())));
    for (int i = 0; i < world.players(); ++i)
        if (const Player &p = world.player(i); p.boostTicks > 0 && p.boost > kBoostNone && p.boost <= kBoosts)
            lines.push_back(
                labelled(w.say("label.boost"),
                         w.say("value.boost",
                               {{"boost", w.say(std::string("boost.") + kBoostNames[p.boost - 1])},
                                {"seconds", std::to_string((p.boostTicks + kTicksPerSecond - 1) / kTicksPerSecond)}})));
    // The game's items carried, each with how many of the most.
    for (size_t i = 0; i < _project.items.size(); ++i)
        if (c.items[i] > 0)
            lines.push_back(labelled(_project.items[i].shownName(), of(c.items[i], _project.items[i].max)));
    if (_project.dropsForLife > 0)
        lines.push_back(labelled(w.say("label.drops"), of(c.drops, _project.dropsForLife)));
    if (_project.goalCount > 0) {
        std::string name = _project.goalName;
        if (!name.empty())
            name[0] = char(std::toupper(uint8_t(name[0])));
        lines.push_back(labelled(name, of(c.goals, _project.goalCount)));
    }
    // Each key held after the label's column, a space before each.
    std::string keys = labelled(w.say("label.keys"), "");
    keys.pop_back();
    for (int i = 0; i < kKeyColors; ++i)
        if (world.keys()[size_t(i)] > 0)
            keys += " " + w.say(std::string("colour.") + kKeyColorNames[i]);
    lines.push_back(keys);
    // Only in a game that makes some found: in the others the player has them all from the start.
    if (_project.abilities != kAllAbilities) {
        std::string had;
        for (int i = 0; i < kAbilities; ++i)
            if (world.can(1 << i))
                had += (had.empty() ? "" : ", ") + w.say(std::string("ability.") + kAbilityNames[i]);
        lines.push_back(labelled(w.say("label.abilities"), had.empty() ? w.say("ability.none") : had));
    }
    if (const Tally t = world.tally(); t.secrets > 0)
        lines.push_back(labelled(w.say("label.secrets"), of(t.secretsFound, t.secrets)));
    // Each Bonus Word's letters taken, a '_' for each still to take.
    for (const Actor &word : world.actors()) {
        if (!word.alive || word.type != ActorType::kWord || word.text.empty())
            continue;
        const std::vector<bool> taken = world.lettersTaken(word);
        const std::vector<std::string> each = splitLetters(word.text);
        std::string letters;
        for (size_t i = 0; i < each.size(); ++i)
            letters += taken[i] ? each[i] : "_";
        lines.push_back(
            labelled(w.say("label.letters"), word.state != 0 ? w.say("value.letters_broken", {{"letters", letters}})
                                             : !word.on      ? w.say("value.letters_spelt", {{"letters", letters}})
                                                             : letters));
    }
    if (!world.isMap()) {
        lines.push_back(labelled(w.say("label.time"), timeText(world.ticks())));
        if (const std::optional<uint64_t> best = _times.best(_progress.skill, world.file()))
            lines.push_back(labelled(w.say("label.best"), timeText(*best)));
    }
    lines.push_back(labelled(w.say("label.difficulty"), skillWord(_progress.skill, w)));
    if (world.players() == 2) {
        // Who's out, waiting for the other to reach a checkpoint.
        for (int i = 0; i < 2; ++i)
            lines.push_back(labelled(w.say("label.player", {{"player", std::to_string(i + 1)}}),
                                     w.say(!world.player(i).out        ? "status.playing"
                                           : world.carried().lives > 0 ? "status.out_checkpoint"
                                                                       : "status.out_life")));
    } else if (_progress.players == 2) {
        lines.push_back(labelled(w.say("label.players"), w.say("status.two")));
    }
    return lines;
}

std::vector<std::string> Game::tallyLines(const Tally &t) const {
    const Words &w = _words;
    const auto clock = [](int seconds) { return text::format("%d:%02d", seconds / 60, seconds % 60); };
    const auto bonus = [](int64_t points) {
        return points > 0 ? text::format("  +%lld", static_cast<long long>(points)) : std::string();
    };
    const auto of = [&](const std::string &count, const std::string &total) {
        return w.say("value.of", {{"count", count}, {"total", total}});
    };
    std::vector<std::string> lines = {w.say("tally.title"), ""};
    // Against a par, in its whole seconds; else to the hundredth, as the best is.
    lines.push_back(
        labelled(w.say("label.time"),
                 (t.par > 0 ? of(clock(t.seconds), clock(t.par)) : timeText(_doneTicks)) + bonus(t.timeBonus)));
    if (_newBest)
        lines.push_back(labelled(w.say("label.best"), timeText(_doneTicks) + "  " + w.say("tally.new_best")));
    else if (_doneBest)
        lines.push_back(labelled(w.say("label.best"), timeText(*_doneBest)));
    const std::string score = std::to_string(_world->carried().score);
    if (!t.shown()) {
        lines.push_back(labelled(w.say("label.score"), score));
        return lines;
    }
    if (t.secrets > 0)
        lines.push_back(
            labelled(w.say("label.secrets"), of(std::to_string(t.secretsFound), std::to_string(t.secrets))) +
            bonus(t.secretBonus));
    if (t.itemsShown)
        lines.push_back(labelled(w.say("label.items"), of(std::to_string(t.itemsTaken), std::to_string(t.items))) +
                        bonus(t.itemsBonus));
    lines.push_back("");
    lines.push_back(labelled(w.say("label.bonus"), std::to_string(t.total())));
    lines.push_back(labelled(w.say("label.score"), score));
    return lines;
}

const std::string &Game::levelName(const std::string &file) {
    auto it = _levelNames.find(file);
    if (it == _levelNames.end()) {
        Level level;
        const std::filesystem::path path = levelPath(file);
        const bool read = !path.empty() && !loadLevel(path, level, _art.tiles().count());
        it = _levelNames.emplace(file, read ? level.name : file).first;
    }
    return it->second;
}

void Game::drawEntrance() {
    const Actor *entrance = _world->entranceHere();
    if (!entrance)
        return;
    Surface &s = _screen;
    const std::string name = levelName(entrance->text);
    const std::optional<uint64_t> best = _times.best(_progress.skill, entrance->text);
    const std::string done =
        (entrance->on ? std::string() : "  " + _words.say("entrance.done")) + (best ? "  " + timeText(*best) : "");
    const int w = std::min(s.w - 8, canvas::textWidth(name + done) + 16);
    const int x = (s.w - w) / 2;
    const int y = s.h - font::kLineHeight - 14;
    canvas::panel(s, x, y, w, font::kLineHeight + 8);
    const int after = canvas::text(s, x + 8, y + 5, name, kWhite);
    if (!done.empty())
        canvas::text(s, after, y + 5, done, kYellow);
}

void Game::drawScores() {
    const std::string episode =
        _scoresShown >= 0 ? episodeName(_game.episodes[size_t(_scoresShown)].id) : std::string();
    drawWindow(episode.empty() ? _words.say("menu.scores") : _words.say("scores.episode", {{"episode", episode}}),
               scoresText(), 34);
}

std::vector<std::string> Game::scoresText() const {
    std::vector<std::string> lines;
    const std::vector<HighScore> &scores = _scoresShown == _episode ? _scores : _shownScores;
    for (size_t i = 0; i < size_t(kHighScores); ++i) {
        if (i < scores.size()) {
            const HighScore &h = scores[i];
            // In letters: a language's word for a player, the name not typed, may be more bytes than letters.
            std::string name = firstLetters(h.name, kNameLength);
            name.append(kNameLength - std::min(kNameLength, font::length(name)), ' ');
            lines.push_back(text::format("%s %s %9lld  %d", int(i) == _scorePlace ? ">" : " ", name.c_str(),
                                         static_cast<long long>(h.score), h.goals));
        } else {
            lines.push_back(" .");
        }
    }
    if (_game.episodes.size() > 1) {
        lines.push_back("");
        lines.push_back(_words.say("scores.episodes"));
    }
    return lines;
}

} // namespace reluva::platformer
