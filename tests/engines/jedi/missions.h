// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The made-up level played, with what's heard and said in it, for the Jedi
// engine's tests.

#include "common/text.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/world/mission.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"
#include "tests/engines/jedi/levels.h"
#include "tests/support/test.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** What a mission asks to be heard and read. */
class Told : public jedi::MissionHost {
public:
    int playSound(const std::string &sound) override {
        sounds.push_back(text::toLower(sound));
        return int(sounds.size());
    }
    int playSoundAt(const std::string &sound, const jedi::Vector3 &, bool loops) override {
        sounds.push_back(text::toLower(sound) + (loops ? " on and on" : ""));
        return int(sounds.size());
    }
    void stopSound(int number) override { stopped.push_back(number); }
    void showMessage(int number) override { messages.push_back(number); }

    bool heard(const std::string &sound) const { return std::ranges::find(sounds, sound) != sounds.end(); }

    std::vector<std::string> sounds;
    std::vector<int> stopped;
    std::vector<int> messages;
};

/** Puts a level in a folder and loads it. */
inline Error loadOne(const std::filesystem::path &tmp, const std::vector<Packed> &level, jedi::Scene &scene,
                     jedi::LevelScript &script) {
    makeDarkForces(tmp);
    writeBytes(tmp / "DARK.GOB", makeGob(level));
    jedi::GameFiles files;
    if (Error err = files.open(tmp))
        return err;
    return jedi::loadMission(files, "ONE", 1, scene, script);
}

/** The made-up level with all that a mission needs, one's words and sounds too. */
inline std::vector<Packed> makeMission(const MadeUpLevel &made) {
    std::vector<Packed> files = makeLevel(made);
    std::ranges::move(makeWords(), std::back_inserter(files));
    std::ranges::move(makeDisplay(), std::back_inserter(files));
    files.push_back({"HUM.VOC", makeVoice(0xc0)});
    return files;
}

/** A mission in the made-up level, by hand. */
struct Played {
    static constexpr int kTicks = 4; // to a frame

    /** @param more Files besides the level's. */
    Played(const std::filesystem::path &tmp, const MadeUpLevel &made, const std::vector<Packed> &more = {}) {
        jedi::Scene scene;
        jedi::LevelScript script;
        std::vector<Packed> files = makeLevel(made);
        files.insert(files.end(), more.begin(), more.end());
        const Error err = loadOne(tmp, files, scene, script);
        CHECK(!err);
        mission = std::make_unique<jedi::Mission>(std::move(scene), script, told);
        run(2); // the first don't move anyone
    }

    /** Holds what is set in `hands` for so many frames. */
    void run(int frames) const {
        for (; frames > 0; --frames)
            mission->run(hands, kTicks);
    }
    /** The same, with one of them held as well. */
    void hold(bool jedi::PlayerControls::*control, int frames) {
        hands.*control = true;
        run(frames);
        hands.*control = false;
    }
    /** Presses the button or door ahead. */
    void use() {
        hold(&jedi::PlayerControls::use, 1);
        run(1);
    }
    /** Puts the player on a room's floor, looking some way. */
    void put(double x, double z, int yaw = 0) const {
        const auto toFixed = [](double value) { return jedi::Fixed(value * jedi::kOne); };
        const int sector = z < 16 ? 0 : 1;
        CHECK(mission->putPlayer({toFixed(x), room(sector).floorHeight, toFixed(z)}, yaw));
        run(1);
    }

    const jedi::SceneSector &room(int number) const { return mission->scene().sectors[size_t(number)]; }
    const jedi::SceneObject &body() const { return mission->scene().objects[size_t(mission->state().object)]; }
    double x() const { return double(body().place.x) / jedi::kOne; }
    double y() const { return double(mission->state().feet) / jedi::kOne; }
    double z() const { return double(body().place.z) / jedi::kOne; }

    Told told;
    jedi::PlayerControls hands;
    std::unique_ptr<jedi::Mission> mission;
};

} // namespace reluva::test
