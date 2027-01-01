// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/majestymanor/players.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/program.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string_view>
#include <system_error>

namespace reluva::tgb::majestymanor {

namespace {

const std::string kFolder = "ghost_hunter/data/savefiles/";

// The days come first, then the attic, then its culprit (systems/days.md).
constexpr int kLastDay = 15;

// The game's own file, unless one has been written in the saves folder.
std::optional<std::filesystem::path> findSave(const GameTarget &target, const std::string &name) {
    if (!target.savePath.empty())
        if (auto found = fs::findFile(target.savePath, kFolder + name))
            return found;
    return fs::findFile(target.path, kFolder + name);
}

int64_t timeOf(const std::filesystem::path &file) {
    std::error_code err;
    const std::filesystem::file_time_type written = std::filesystem::last_write_time(file, err);
    if (err)
        return 0;
    const auto now = std::filesystem::file_time_type::clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(
               (std::chrono::system_clock::now() + (written - now)).time_since_epoch())
        .count();
}

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    while (true) {
        const size_t end = text.find(separator);
        parts.push_back(text.substr(0, end));
        if (end == std::string_view::npos)
            return parts;
        text.remove_prefix(end + 1);
    }
}

std::string_view withoutEnd(std::string_view line) {
    return line.substr(0, line.find('\r'));
}

} // namespace

std::vector<SavedGameInfo> savedPlayers(const GameTarget &target) {
    const std::optional<std::filesystem::path> list = findSave(target, "playernames.xav");
    std::vector<uint8_t> data;
    crypto::Key key;
    if (!list || findCipherKey(target.path, key) || !readFile(*list, data) || !decrypt(key, data))
        return {};
    std::string_view text(reinterpret_cast<const char *>(data.data()), data.size());
    text = text.substr(0, text.find('\0'));

    std::string last;
    std::vector<uint8_t> settingsData;
    if (const auto settings = findSave(target, "playersettings.sav"); settings && readFile(*settings, settingsData))
        last = std::string(withoutEnd({reinterpret_cast<const char *>(settingsData.data()), settingsData.size()}));

    std::vector<SavedGameInfo> players;
    std::string lastId;
    const int64_t listTime = timeOf(*list);
    const std::vector<std::string_view> lines = split(text, '\n');
    for (size_t n = 1; n < lines.size(); n++) { // the first is a date's, which stays empty
        const std::vector<std::string_view> fields = split(withoutEnd(lines[n]), '\t');
        // One who's been deleted leaves an empty line.
        int set = 0;
        if (fields.size() != 3 || fields[0].empty() ||
            std::from_chars(fields[2].data(), fields[2].data() + fields[2].size(), set).ec != std::errc())
            continue;
        SavedGameInfo player;
        player.id = std::to_string(n - 1);
        player.label = text::windows1252ToUtf8(fields[0]) +
                       (set <= kLastDay ? ", Day " + std::to_string(set) : std::string(", The Attic"));
        for (const char room : {'A', 'B', 'C', 'D', 'E'})
            if (const auto file = findSave(target, player.id + "R" + room + ".xav"))
                player.modified = std::max(player.modified, timeOf(*file));
        // Between two days, and before the first, they have only the list.
        if (player.modified == 0)
            player.modified = listTime;
        if (fields[0] == last)
            lastId = player.id;
        players.push_back(std::move(player));
    }
    std::stable_sort(players.begin(), players.end(), [&](const SavedGameInfo &a, const SavedGameInfo &b) {
        return a.modified != b.modified ? a.modified > b.modified : a.id == lastId && b.id != lastId;
    });
    return players;
}

bool resume(Program &program, const std::string &id, const std::function<bool()> &goesOn) {
    constexpr uint32_t kStep = 50;
    constexpr uint32_t kPatience = 60000; // of the game's time; the letters are gone in about 5000
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos)
        return false;
    for (uint32_t passed = 0; passed < kPatience && !program.machine().hasQuit(); passed += kStep) {
        program.advance(kStep);
        if (!goesOn())
            return false;
        if (program.machine().evaluate("return isObject(gh_chooseplayergui) && gh_chooseplayergui.isAwake();") == "1")
            // The menu has them last to first, without those who've been deleted.
            return program.machine().evaluate("%place = 0;"
                                              "for (%i = $PlayerCount - 1; %i > " +
                                              id +
                                              "; %i--) if ($player_name[%i] !$= \"\") %place++;"
                                              "if (%i != " +
                                              id + " || $player_name[" + id +
                                              "] $= \"\") return 0;"
                                              "PlayerName_List.setSelected(%place);"
                                              "CP_Accept_button.onClick();"
                                              "return 1;") == "1";
        for (const EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
            Event event;
            event.type = type;
            event.mouseX = kScreenWidth / 2;
            event.mouseY = kScreenHeight / 2;
            event.button = type == EventType::kMouseMove ? MouseButton::kNone : MouseButton::kLeft;
            event.clicks = 1;
            program.handle(event);
        }
    }
    return false;
}

} // namespace reluva::tgb::majestymanor
