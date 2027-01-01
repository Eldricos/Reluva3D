// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/subtitle_overlay.h"

#include "common/archive.h"
#include "common/content_session.h"
#include "common/mod_directory_archive.h"
#include "common/system.h"
#include "common/text.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>

namespace reluva {

namespace {

// A system font larger than this isn't the one looked for.
constexpr uintmax_t kFontBytes = 64 * 1024 * 1024;

// The band behind the letters: dark enough to read white on any picture.
constexpr uint8_t kBandAlpha = 170;

} // namespace

std::vector<std::filesystem::path> systemFontPaths() {
    namespace fs = std::filesystem;
    std::vector<fs::path> out;
#if defined(_WIN32)
    const char *windows = std::getenv("WINDIR");
    out.push_back(fs::path(windows && *windows ? windows : "C:\\Windows") / "Fonts" / "arial.ttf");
#elif defined(__APPLE__)
    out.push_back("/System/Library/Fonts/Helvetica.ttc");
    out.push_back("/System/Library/Fonts/Supplemental/Arial.ttf");
    out.push_back("/Library/Fonts/Arial.ttf");
#else
    // Where Debian, Arch, Fedora and the BSDs install them.
    for (const char *root : {"/usr/share/fonts", "/usr/local/share/fonts"})
        for (const char *file : {"truetype/dejavu/DejaVuSans.ttf", "TTF/DejaVuSans.ttf", "dejavu/DejaVuSans.ttf",
                                 "dejavu-sans-fonts/DejaVuSans.ttf", "truetype/noto/NotoSans-Regular.ttf",
                                 "noto/NotoSans-Regular.ttf", "google-noto/NotoSans-Regular.ttf"})
            out.push_back(fs::path(root) / file);
    if (const char *home = std::getenv("HOME"); home && *home)
        for (const char *file : {".local/share/fonts/DejaVuSans.ttf", ".local/share/fonts/NotoSans-Regular.ttf"})
            out.push_back(fs::path(home) / file);
#endif
    return out;
}

Error findSystemFont(const std::vector<std::filesystem::path> &paths, std::vector<uint8_t> &out,
                     std::filesystem::path *found) {
    for (const auto &path : paths) {
        std::error_code ec;
        const auto size = std::filesystem::file_size(path, ec);
        if (ec || size == 0 || size > kFontBytes)
            continue;
        std::ifstream in(path, std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!in.good() && !in.eof())
            continue;
        ttf::Font font;
        if (font.load(bytes))
            continue;
        out = std::move(bytes);
        if (found)
            *found = path;
        return Error::success();
    }
    std::string looked;
    for (const auto &path : paths)
        looked += (looked.empty() ? "" : ", ") + path.string();
    return Error::fail("No font for subtitles: none of " + looked);
}

Error subtitleFont(const Archive *pack, std::vector<uint8_t> &out, std::string &name) {
    if (pack && pack->has(kSubtitleFont)) {
        std::vector<uint8_t> bytes;
        if (Error e = pack->read(kSubtitleFont, bytes))
            return Error::fail(std::string(kSubtitleFont) + ": " + e.message);
        ttf::Font font;
        if (Error e = font.load(bytes))
            return Error::fail(std::string(kSubtitleFont) + ": " + e.message);
        out = std::move(bytes);
        name = "the pack's " + std::string(kSubtitleFont);
        return Error::success();
    }
    std::filesystem::path found;
    if (Error e = findSystemFont(systemFontPaths(), out, &found))
        return e;
    name = found.string();
    return Error::success();
}

int subtitlePixels(int height) {
    return std::max(12, height / 20);
}

std::vector<std::string> subtitleRows(const std::vector<ShownSubtitle> &shown, uint64_t now, SubtitleMode mode,
                                      const std::function<std::vector<std::string>(const std::string &)> &wrap) {
    std::vector<std::string> rows;
    if (mode == SubtitleMode::kOff)
        return rows;
    for (const ShownSubtitle &line : shown) {
        const std::string text =
            mode == SubtitleMode::kSpeaker && !line.speaker.empty() ? line.speaker + ": " + line.text : line.text;
        std::vector<std::string> wrapped = wrap(text);
        if (wrapped.empty())
            continue;
        // Two rows a time through the time it's said, in step with it.
        const size_t pages = (wrapped.size() + 1) / 2;
        size_t page = 0;
        if (pages > 1 && line.to > line.from && now > line.from)
            page = std::min<size_t>(pages - 1, size_t((now - line.from) * pages / (line.to - line.from)));
        const auto first = wrapped.begin() + std::ptrdiff_t(page * 2);
        rows.insert(rows.end(), first, first + std::ptrdiff_t(std::min<size_t>(2, wrapped.end() - first)));
    }
    if (rows.size() > 2)
        rows.erase(rows.begin(), rows.end() - 2);
    return rows;
}

SubtitleOverlay::SubtitleOverlay(std::shared_ptr<const SubtitleTrack> track, SubtitleMode mode,
                                 std::function<uint64_t()> clock)
    : _track(std::move(track)), _mode(mode), _clock(std::move(clock)) {
}

Error SubtitleOverlay::setFont(std::vector<uint8_t> font) {
    return _font.load(std::move(font));
}

std::u32string SubtitleOverlay::missingLetters(std::string_view text) const {
    std::u32string out;
    std::set<uint32_t> seen;
    for (size_t i = 0; i < text.size();) {
        const uint32_t c = text::nextUtf8(text, i);
        // Line ends and spaces aren't drawn.
        if (c == '\n' || c == ' ' || !seen.insert(c).second)
            continue;
        if (!_font.hasLetter(c))
            out += char32_t(c);
    }
    return out;
}

int SubtitleOverlay::rowRoom(int width, int height) {
    return width * 9 / 10 - 2 * std::max(2, subtitlePixels(height) / 6);
}

int SubtitleOverlay::widestRow(std::string_view text, int width, int height) {
    const auto pixels = float(subtitlePixels(height));
    int widest = 0;
    for (const std::string &row : _font.wrap(text, pixels, rowRoom(width, height)))
        widest = std::max(widest, _font.width(row, pixels));
    return widest;
}

bool SubtitleOverlay::draw(Surface &over) {
    if (_mode == SubtitleMode::kOff || !_track || !_font.loaded() || over.format != PixelFormat::kRGBA32 ||
        over.w <= 0 || over.h <= 0)
        return false;
    const uint64_t now = _clock();
    const std::vector<ShownSubtitle> shown = _track->shown(now);
    if (shown.empty())
        return false;
    const auto pixels = float(subtitlePixels(over.h));
    const int pad = std::max(2, subtitlePixels(over.h) / 6);
    const int widest = rowRoom(over.w, over.h);
    const std::vector<std::string> rows =
        subtitleRows(shown, now, _mode, [&](const std::string &text) { return _font.wrap(text, pixels, widest); });
    if (rows.empty())
        return false;
    const int lineHeight = _font.lineHeight(pixels);
    const int bottom = _keepClear > 0 ? over.h - _keepClear - pad : over.h - over.h / 20;
    int y = bottom - int(rows.size()) * lineHeight;
    for (const std::string &row : rows) {
        const int width = _font.width(row, pixels);
        const int x = (over.w - width) / 2;
        for (int by = std::max(0, y); by < std::min(over.h, y + lineHeight); by++) {
            uint8_t *p = over.row(by);
            for (int bx = std::max(0, x - pad); bx < std::min(over.w, x + width + pad); bx++) {
                p[bx * 4 + 0] = p[bx * 4 + 1] = p[bx * 4 + 2] = 0;
                p[bx * 4 + 3] = kBandAlpha;
            }
        }
        _font.draw(over, x, y, row, pixels, {255, 255, 255});
        y += lineHeight;
    }
    return true;
}

void blendOverlay(Surface &frame, const Surface &over) {
    if (frame.format != PixelFormat::kRGBA32 || over.format != PixelFormat::kRGBA32 || frame.w != over.w ||
        frame.h != over.h)
        return;
    for (int y = 0; y < frame.h; y++) {
        uint8_t *d = frame.row(y);
        const uint8_t *o = over.row(y);
        for (int x = 0; x < frame.w * 4; x += 4) {
            const int a = o[x + 3];
            for (int c = 0; c < 3; c++)
                d[x + c] = uint8_t((o[x + c] * a + d[x + c] * (255 - a) + 127) / 255);
        }
    }
}

std::shared_ptr<SubtitleTrack> startSubtitles(System &sys, const std::filesystem::path &packFolder,
                                              std::string_view choice, std::vector<std::string> *log,
                                              const SubtitleStart &start) {
    const auto tell = [&](const std::string &line) {
        if (log)
            log->push_back("Subtitles: " + line);
    };
    std::vector<SubtitleLine> packLines;
    ModDirectoryArchive pack;
    if (!packFolder.empty()) {
        if (Error e = pack.open(packFolder)) {
            tell("the pack can't be read: " + e.message);
            return nullptr;
        }
        if (Error e = readSubtitles(pack, packLines)) {
            tell("none shown: " + e.message);
            return nullptr;
        }
    }
    // The game's own lines, translated where the pack has them; else the pack's.
    std::vector<SubtitleLine> lines = start.game.empty() ? packLines : shownSubtitleLines(start.game, packLines);
    std::erase_if(lines, [](const SubtitleLine &line) { return line.text().empty(); });
    // Places for words not yet written don't make a language one with subtitles.
    const bool packHasThem =
        std::any_of(packLines.begin(), packLines.end(), [](const SubtitleLine &line) { return !line.text().empty(); });
    const SubtitleMode mode = subtitleChoiceMode(choice, packHasThem);
    if (mode == SubtitleMode::kOff || lines.empty()) {
        if (mode != SubtitleMode::kOff)
            tell("on, but the language has none");
        return nullptr;
    }
    std::vector<uint8_t> bytes;
    std::string fontName;
    if (Error e = subtitleFont(&pack, bytes, fontName)) {
        tell("none shown: " + e.message);
        return nullptr;
    }
    auto track = std::make_shared<SubtitleTrack>(lines);
    std::function<uint64_t()> clock = start.clock;
    if (!clock)
        clock = [&sys] { return sys.getMillis(); };
    auto overlay = std::make_shared<SubtitleOverlay>(track, mode, std::move(clock));
    if (Error e = overlay->setFont(std::move(bytes))) {
        tell("none shown: " + fontName + ": " + e.message);
        return nullptr;
    }
    overlay->setKeepClear(start.keepClear);
    std::set<std::string> unwritten; // the game's sounds with no words on file
    for (const SubtitleLine &line : start.game)
        if (line.english.empty() && !line.shownByGame)
            unwritten.insert(line.sound);
    size_t lacking = 0;
    size_t translated = 0;
    size_t written = 0;
    for (const SubtitleLine &line : lines) {
        lacking += !overlay->missingLetters((mode == SubtitleMode::kSpeaker ? line.speaker : "") + line.text()).empty();
        translated += !line.translation.empty();
        written += unwritten.contains(line.sound);
    }
    std::string count = std::to_string(lines.size()) + " lines";
    if (!start.game.empty()) {
        count += " (" + std::to_string(translated) + " translated";
        if (!unwritten.empty())
            count += "; " + std::to_string(written) + " the pack's for sounds whose words aren't on file";
        count += ")";
    }
    tell(count + (mode == SubtitleMode::kSpeaker ? ", with who speaks" : "") + ", in " + fontName);
    if (lacking)
        tell(std::to_string(lacking) + " lines with letters the font lacks");
    sys.setScreenOverlay([overlay](Surface &over) { return overlay->draw(over); });
    return track;
}

std::shared_ptr<SubtitleTrack> startSubtitles(System &sys, const ContentSession &session, std::vector<std::string> *log,
                                              const SubtitleStart &start) {
    const ContentTranslation *translation = session.translation();
    return startSubtitles(sys, translation ? translation->folder : std::filesystem::path(), session.subtitles(), log,
                          start);
}

Error subtitleLettersLacking(const Archive *pack, const std::vector<SubtitleLine> &lines, bool speaker,
                             std::vector<std::pair<std::string, std::u32string>> &out, std::string &fontName) {
    out.clear();
    std::vector<uint8_t> bytes;
    if (Error e = subtitleFont(pack, bytes, fontName))
        return e;
    SubtitleOverlay overlay(nullptr, SubtitleMode::kOn, [] { return uint64_t(0); });
    if (Error e = overlay.setFont(std::move(bytes)))
        return Error::fail(fontName + ": " + e.message);
    for (const SubtitleLine &line : lines)
        if (std::u32string lacks = overlay.missingLetters((speaker ? line.speaker : "") + line.text()); !lacks.empty())
            out.emplace_back(subtitleLineName(line), std::move(lacks));
    return Error::success();
}

Error subtitlesTooWide(const Archive *pack, const std::vector<SubtitleLine> &lines, bool speaker,
                       std::vector<std::pair<std::string, int>> &out, int &room) {
    out.clear();
    // The games the overlay serves show 640 by 480, and the wrap scales with the picture.
    constexpr int kWidth = 640;
    constexpr int kHeight = 480;
    room = SubtitleOverlay::rowRoom(kWidth, kHeight);
    std::vector<uint8_t> bytes;
    std::string fontName;
    if (Error e = subtitleFont(pack, bytes, fontName))
        return e;
    SubtitleOverlay overlay(nullptr, SubtitleMode::kOn, [] { return uint64_t(0); });
    if (Error e = overlay.setFont(std::move(bytes)))
        return Error::fail(fontName + ": " + e.message);
    for (const SubtitleLine &line : lines) {
        const std::string text = speaker && !line.speaker.empty() ? line.speaker + ": " + line.text() : line.text();
        if (const int width = overlay.widestRow(text, kWidth, kHeight); width > room)
            out.emplace_back(subtitleLineName(line), width);
    }
    return Error::success();
}

} // namespace reluva
