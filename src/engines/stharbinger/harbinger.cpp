// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/harbinger.h"

#include "common/log.h"
#include "common/text.h"
#include "engines/stharbinger/game/game.h"
#include "engines/stharbinger/translation.h"
#include "graphics/subtitle_overlay.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace reluva::stharbinger {

void fatal(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char buf[1024];
    std::vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    throw FatalError(buf);
}

Harbinger::Harbinger(Platform *system, Options options) : _system(system), _options(std::move(options)) {
}

void Harbinger::initResources() {
    for (const std::string &path : _options.paths)
        _resources.addGamePath(path);
    if (_options.content) {
        std::vector<std::string> unmet;
        if (Error e = _resources.mountContent(*_options.content, &unmet, _options.scripts))
            fatal("Cannot start Harbinger with the mod profile: %s", e.message.c_str());
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
    }
    // The profile's language, or a pack the tools name, over its mods.
    if (_options.content || !_options.translation.empty()) {
        const std::filesystem::path folder =
            _options.translationFolder.empty()
                ? std::filesystem::temp_directory_path() / "reluva-stharbinger" / "translation"
                : _options.translationFolder;
        std::vector<std::string> told;
        if (Error e = translateFiles(_resources, _options.content.get(), _options.translation, folder, &told))
            fatal("Cannot start Harbinger with the translation: %s", e.message.c_str());
        for (const std::string &line : told)
            log::warning("%s", line.c_str());
        // A save's name typed in the pack's letters, as its text is given.
        if (const auto codePage = _resources.textCodePage())
            _system->setTypedCodePage(*codePage);
    }
    std::string err;
    if (!_resources.loadScenes(_scenes, err))
        fatal("Cannot start Harbinger: %s", err.c_str());
    startSpokenSubtitles();
}

void Harbinger::startSpokenSubtitles() {
    if (!_options.content && _options.translation.empty() && _options.subtitles.empty())
        return;
    SubtitleStart start;
    start.game = translationAdapter()->subtitles(*textFiles(_resources));
    start.clock = [clock = _subtitleClock] { return uint64_t(clock->load()); };
    std::vector<std::string> told;
    System &sys = _system->getSystem();
    _subtitles = _options.content ? startSubtitles(sys, *_options.content, &told, start)
                                  : startSubtitles(sys, _options.translation, _options.subtitles, &told, start);
    for (const std::string &line : told)
        log::warning("%s", line.c_str());
}

int Harbinger::findScene(const std::string &nameOrSlot) const {
    for (size_t i = 0; i < _scenes.size(); i++)
        if (text::equalsIgnoreCase(_scenes[i].name, nameOrSlot))
            return int(i);
    char *end = nullptr;
    long slot = std::strtol(nameOrSlot.c_str(), &end, 10);
    if (!nameOrSlot.empty() && end && !*end) {
        for (size_t i = 0; i < _scenes.size(); i++)
            if (_scenes[i].slot == slot)
                return int(i);
    }
    return -1;
}

int Harbinger::findSceneByNumber(int number) const {
    for (size_t i = 0; i < _scenes.size(); i++)
        if (_scenes[i].number == number)
            return int(i);
    return -1;
}

void Harbinger::run() {
    initResources();

    int start = -1;
    if (!_options.startScene.empty()) {
        start = findScene(_options.startScene);
        if (start < 0)
            fatal("Unknown scene '%s' (reluva-tool stharbinger info lists them)", _options.startScene.c_str());
    }

    Game game(this);
    game.run(start);
}

void Harbinger::printInfo() {
    initResources();
    for (const std::string &path : _options.paths)
        std::printf("path: %s\n", path.c_str());
    std::printf("\n%-4s %-9s %5s %6s  %-11s %-11s %-11s %4s %4s %4s %4s\n", "slot", "scene", "SCENE", "cmds",
                "backgrounds", "animations", "sounds", "dlg", "tmr", "hot", "var");

    int totals[3][2] = {};
    for (const Scene &scene : _scenes) {
        std::string cols[3];
        const ListKind kinds[3] = {kListBackgrounds, kListAnims, kListSounds};
        for (int k = 0; k < 3; k++) {
            int found = 0;
            int count = int(scene.lists[kinds[k]].size());
            for (const NameEntry &e : scene.lists[kinds[k]])
                found += _resources.hasResource(kinds[k], e.name) ? 1 : 0;
            totals[k][0] += found;
            totals[k][1] += count;
            cols[k] = text::format("%d/%d", found, count);
        }
        std::printf("%4d %-9s %5d %6u  %-11s %-11s %-11s %4u %4u %4u %4u\n", scene.slot, scene.name.c_str(),
                    scene.number, unsigned(scene.script.size()), cols[0].c_str(), cols[1].c_str(), cols[2].c_str(),
                    unsigned(scene.lists[kListDialogues].size()), unsigned(scene.lists[kListTimers].size()),
                    unsigned(scene.lists[kListHotspots].size()), unsigned(scene.lists[kListVariables].size()));
    }
    std::printf("\n%u scenes; files found: backgrounds %d/%d, animations %d/%d, sounds %d/%d\n",
                unsigned(_scenes.size()), totals[0][0], totals[0][1], totals[1][0], totals[1][1], totals[2][0],
                totals[2][1]);
    if (auto ccb = _resources.getArchive("CCB")) {
        int parsed = 0;
        int items = 0;
        int lines = 0;
        for (uint32_t i = 0; i < ccb->size(); i++) {
            Dialogue dialogue;
            std::string err;
            if (!_resources.loadDialogue(int(i), dialogue, err)) {
                std::printf("  dialogue %u (%s): %s\n", i, getDialogueName(int(i)), err.c_str());
                continue;
            }
            parsed++;
            lines += int(dialogue.text.size());
            for (const auto *tree : {&dialogue.npcLines, &dialogue.choices})
                for (const DialogueGroup &g : *tree)
                    items += int(g.size());
        }
        std::printf("%u dialogue scripts in CCB.ALL: %d read, %d items, %d lines of text\n", ccb->size(), parsed, items,
                    lines);
    }
    std::vector<std::string> credits = _resources.loadCredits();
    int headings = 0;
    for (const std::string &line : credits)
        headings += !line.empty() && line[0] == '*';
    std::printf("%u lines of credits in DEEP.EXE (%d headings)\n", unsigned(credits.size()), headings);
}

} // namespace reluva::stharbinger
