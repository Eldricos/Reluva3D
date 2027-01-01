// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/native_game.h"

#include "engines/gamepp/world/known_land.h"

#include "engines/gamepp/formats/script_libraries.h"

#include "common/log.h"
#include "common/stream.h"
#include "common/zip.h"
#include <algorithm>

namespace reluva::gamepp {

namespace {

// The object that Focom.ini's Run line names by its numbers, 2 1 6.
constexpr const char *kFirstObject = "Force Commander/Game/GameLoader";

// Longer than this without a picture, time is let go rather than caught up with.
constexpr uint32_t kMostTime = 250;
constexpr uint32_t kStepsASecond = ScriptMachine::kFramesASecond * ScriptMachine::kStepsAFrame;

// The events' values, by the numbers scripts ask for them by.
enum : uint32_t {
    kKeyCode = 10,
    kKeyDown = 15,
    kKeyShift = 20,
    kKeyControl = 30,
    kKeyAlt = 40,
    kMouseMoved = 10,
    kMousePoint = 20,
    kMousePast = 25, ///< How far past the picture's edge it was pushed, in points.
    kMouseCounts = 30,
    kMouseWheel = 35,
    kMouseLeft = 40,
    kMouseMiddle = 45,
    kMouseRight = 50,
};
// A button's: ButtonState's values, by their names in the program (0x851d50).
enum : uint32_t { kUp = 0, kPressed = 1, kHeld = 2, kReleased = 3 };
// The mouse's own counts go from 0 to 800 and to 600 (0x6797a0).
constexpr int32_t kPointsACount = 4;

} // namespace

Error NativeGame::start(const std::filesystem::path &saveFolder) {
    if (Error err = begin(saveFolder))
        return err;
    const ScriptTemplate *first = _templates->find(kFirstObject);
    if (!first)
        return Error::fail(std::string("The game has no ") + kFirstObject);
    _machine->boot(*first);
    return Error::success();
}

Error NativeGame::begin(const std::filesystem::path &saveFolder) {
    _saveFolder = saveFolder;
    _templates = std::make_unique<ScriptTemplates>();
    if (Error err = _templates->open(_files->main()))
        return err;
    _machine = std::make_unique<ScriptMachine>(*_templates);
    _settings = std::make_unique<SettingsCommands>(*_machine, *_files, saveFolder);
    _saved = std::make_unique<SavedGameCommands>(*_machine, savedGamesIn(saveFolder));
    _session = std::make_unique<SessionCommands>(*_machine);
    _scene = std::make_unique<Scene>(*_files);
    _pictures = std::make_unique<PictureCommands>(*_machine, *_scene);
    _models = std::make_unique<ModelCommands>(*_machine, *_scene);
    _landscapes = std::make_unique<Landscapes>(*_files);
    _landscape = std::make_unique<LandscapeCommands>(*_machine, *_scene, *_landscapes);
    _units = std::make_unique<UnitCommands>(*_machine, *_landscapes);
    _trees = std::make_unique<TreeCommands>(*_machine, *_scene, _units->units());
    _radar = std::make_unique<RadarCommands>(*_machine, *_scene, _units->units());
    _shadows = std::make_unique<ShadowCommands>(*_machine, *_scene, *_landscapes);
    _particles = std::make_unique<ParticleCommands>(*_machine, *_scene);
    _sounds = std::make_unique<SoundCommands>(*_machine, *_files, *_settings);
    _music = std::make_unique<MusicCommands>(*_machine, *_files, *_settings);
    _movies = std::make_unique<MovieCommands>(
        *_machine, [files = _files](const std::string &name, auto &data) { return files->readMovie(name, data); },
        *_settings);
    return Error::success();
}

void NativeGame::keep(Snapshot &s) {
    s(*_templates, *_machine, *_session, *_scene, *_models, *_landscape, *_units, *_trees, *_radar, *_shadows,
      *_particles, *_sounds, *_music);
}

std::vector<uint8_t> NativeGame::save() {
    MemoryWriteStream out;
    Serializer to(nullptr, &out);
    Snapshot s(to);
    keep(s);
    return out.data();
}

Error NativeGame::load(const std::vector<uint8_t> &game) {
    NativeGame loaded(*_files);
    if (Error err = loaded.begin(_saveFolder))
        return err;
    MemoryReadStream in(game);
    Serializer from(&in, nullptr);
    Snapshot s(from);
    loaded.keep(s);
    if (s.failed() || in.pos() != in.size())
        return Error::fail("The saved game is damaged, or from another version of the game");
    // What the player has chosen isn't the saved game's.
    loaded._settings->takeChoices(*_settings);
    loaded._session->setAccess(_session->access(), _session->data());
    loaded._movies->setShown(_movies->isShown());
    loaded._owed = _owed;
    loaded._point = _point;
    loaded._pushed = _pushed;
    loaded._buttons = _buttons;
    audio::Mixer *mixer = _mixer;
    setMixer(nullptr);
    *this = std::move(loaded);
    setMixer(mixer);
    _machine->event(kEventLoad);
    return Error::success();
}

Error NativeGame::resume(int32_t slot) {
    std::vector<uint8_t> game;
    if (Error err = _saved->read(slot, game))
        return err;
    // The first screen's scripts read the player's options, about a second in.
    constexpr int32_t kMostSteps = 320;
    for (int32_t i = 0; i < kMostSteps && !_settings->optionsAreRead(); ++i) {
        draw();
        step();
    }
    return load(game);
}

void NativeGame::saveOrLoad() {
    Error err = Error::success();
    const auto request = _saved->takeSave();
    const auto slot = _saved->takeLoad();
    if (request || slot)
        if (isBetweenPeople())
            return log::warning("A game between players can't be saved or loaded");
    if (request)
        err = _saved->write(*request, save());
    if (slot) {
        std::vector<uint8_t> game;
        err = _saved->read(*slot, game);
        if (!err)
            err = load(game);
    }
    if (err)
        log::warning("%s", err.message.c_str());
}

void NativeGame::setNetwork(const NetAccess &access) {
    // The names and sizes of its files: with others, its scripts run otherwise.
    uint32_t data = 0;
    for (const RpkArchive::Entry &e : _files->main().entries()) {
        data = crc32(reinterpret_cast<const uint8_t *>(e.name.data()), e.name.size(), data);
        data = (data << 1 | data >> 31) ^ e.size;
    }
    _session->setAccess(access, data);
}

void NativeGame::leaveOthers() {
    _session->leave();
}

void NativeGame::setMixer(audio::Mixer *mixer) {
    _mixer = mixer;
    _sounds->setMixer(mixer);
    _music->setMixer(mixer);
    _movies->setMixer(mixer);
}

std::vector<SceneView> NativeGame::views() const {
    if (_movies->isPlaying())
        return {_movies->view()};
    return _scene->views();
}

void NativeGame::run(uint32_t milliseconds) {
    constexpr uint32_t kStep = 1000; // of what's owed
    _owed += std::min(milliseconds, kMostTime) * kStepsASecond;
    for (; _owed >= kStep && !ended(); _owed -= kStep)
        step();
    // A PC that's late, as after loading, hurries until it's where the others are.
    constexpr size_t kInTime = 2;
    constexpr int kMostHurried = 8 * ScriptMachine::kStepsAFrame;
    for (int i = 0; i < kMostHurried && _session->behind() > kInTime && !ended(); ++i)
        step();
    draw();
}

void NativeGame::step() {
    _session->update();
    _machine->step();
    _trees->clean();
    _pictures->clearUnused(_trees->instances());
    _particles->clearUnused();
    _units->clean();
    _movies->step();
    saveOrLoad();
}

void NativeGame::draw() {
    if (_movies->isPlaying())
        return;
    constexpr auto kSteps = uint32_t(ScriptMachine::kStepsAFrame);
    const auto inFrame = float(_machine->steps() % kSteps);
    _machine->draw((inFrame + float(_owed) / 1000) / float(kSteps));
    _models->drawShapes();
    _landscape->drawSky();
    _scene->clearDrawn();
    _shadows->draw();
    _particles->draw();
    _radar->draw(_shadows->ground());
    _scene->setShade(shadeOf(_units->units()));
}

void NativeGame::moveMouse(float x, float y) {
    const std::array<int32_t, 2> to = {int32_t(std::clamp(x, 0.0f, 1.0f) * kPointsAcross),
                                       int32_t(std::clamp(y, 0.0f, 1.0f) * kPointsDown)};
    if (to == _point)
        return;
    std::array<int32_t, 2> counts{};
    for (size_t i = 0; i < counts.size(); ++i)
        counts[i] = to[i] / kPointsACount - _point[i] / kPointsACount;
    _point = to;
    sendMouse({.moved = true, .counts = counts});
}

// 0x6794f0
void NativeGame::pushMouse(float right, float down) {
    const std::array<float, 2> by = {right, down};
    constexpr std::array<int32_t, 2> kMost = {int32_t(kPointsAcross), int32_t(kPointsDown)};
    std::array<int32_t, 2> counts{};
    std::array<int32_t, 2> past{};
    for (size_t i = 0; i < counts.size(); ++i) {
        _pushed[i] += by[i];
        counts[i] = int32_t(_pushed[i]);
        _pushed[i] -= float(counts[i]);
        const int32_t to = _point[i] + counts[i] * kPointsACount;
        _point[i] = std::clamp(to, 0, kMost[i]);
        past[i] = to - _point[i];
    }
    if (counts[0] || counts[1])
        sendMouse({.moved = true, .counts = counts, .past = past});
}

void NativeGame::pressMouse(Button button, bool down) {
    uint32_t &state = _buttons[size_t(button)];
    state = down ? kPressed : kReleased;
    sendMouse({});
    state = down ? kHeld : kUp;
}

void NativeGame::turnWheel(int32_t clicks) {
    sendMouse({.clicks = clicks});
}

// 0x59cde0
void NativeGame::sendMouse(const MouseMove &move) {
    if (!_settings->mouseIsOn())
        return;
    const auto pair = [](const std::array<int32_t, 2> &v) { return ScriptValue{uint32_t(v[0]), uint32_t(v[1])}; };
    _machine->event(kEventMouse, {{kMouseMoved, {kBool, {move.moved}}},
                                  {kMousePoint, {kPoint, pair(_point)}},
                                  {kMousePast, {kSize, pair(move.past)}},
                                  {kMouseCounts, {kSize, pair(move.counts)}},
                                  {kMouseWheel, {kInt, {uint32_t(move.clicks)}}},
                                  {kMouseLeft, {kInt, {_buttons[0]}}},
                                  {kMouseMiddle, {kInt, {_buttons[2]}}},
                                  {kMouseRight, {kInt, {_buttons[1]}}}});
}

void NativeGame::pressKey(uint32_t virtualKey, bool down, Modifiers with) {
    if (!_settings->keyboardIsOn())
        return;
    _machine->event(kEventKey, {{kKeyCode, {kInt, {virtualKey}}},
                                {kKeyDown, {kBool, {down}}},
                                {kKeyShift, {kBool, {with.shift}}},
                                {kKeyControl, {kBool, {with.control}}},
                                {kKeyAlt, {kBool, {with.alt}}}});
}

void NativeGame::type(uint8_t character) {
    _machine->event(kEventKeyAscii, {{kKeyCode, {kChar, {character}}}});
}

} // namespace reluva::gamepp
