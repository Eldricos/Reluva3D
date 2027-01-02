// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/area_play.h"

#include "engines/odyssey/kotor/chargen.h"
#include "engines/odyssey/kotor/controls.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/game/equipment.h"
#include "engines/odyssey/world/animations.h"
#include "engines/odyssey/world/module_save.h"
#include "engines/odyssey/world/objects.h"

#include "audio/mixer.h"
#include "audio/sound.h"
#include "common/fs.h"
#include "common/log.h"

#include "common/maths.h"
#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

namespace reluva::odyssey {

namespace {

constexpr float kRadiansPerDegree = 3.14159265f / 180;

// What the camera turns about stands this far above the player's feet,
// before the style's HEIGHT (guessed: the program's own part, the
// camera's +0x6c at 0x6324ee, isn't traced).
constexpr float kPivotHeight = 1.0f;
constexpr uint32_t kLevelString = 32154; // dialog.tlk's "Level", by 0x6b9b13
constexpr int kPartyTutorial = 41;       // tutorial.2da's Party_Selection

float number(const std::string &text, float otherwise) {
    float f = 0;
    return std::from_chars(text.data(), text.data() + text.size(), f).ec == std::errc() ? f : otherwise;
}

} // namespace

CameraPlace followCamera(const Area::CameraStyle &style, const gfx::Vec3 &feet, float yaw) {
    const float pitch = style.pitch * kRadiansPerDegree;
    CameraPlace c;
    const float across = maths::sin(pitch);
    c.forward = {maths::cos(yaw) * across, maths::sin(yaw) * across, -maths::cos(pitch)};
    const gfx::Vec3 pivot{feet[0], feet[1], feet[2] + kPivotHeight + style.height};
    for (size_t k = 0; k < 3; ++k)
        c.eye[k] = pivot[k] - c.forward[k] * style.distance;
    return c;
}

// By 0x633850, from the follow camera's update (0x6346c0): the lines go
// from the point the camera turns about, left and right of the eye across
// the way it looks and above and below it by 0.35 (0x7991cc, a constant),
// and it comes up along the player's up by what it came in over its
// distance times 0.35 + 0.15 (0x63416e). The scene's test it asks
// (0x456840) meets its models; the area's one before it (0x4ae430, at
// 0x633a06) isn't tried here.
gfx::Vec3 keptOut(const gfx::Vec3 &feet, const gfx::Vec3 &eye,
                  const std::function<std::optional<float>(const gfx::Vec3 &, const gfx::Vec3 &)> &hit) {
    constexpr float kReach = 0.35f;
    const gfx::Vec3 from{feet[0], feet[1], feet[2] + kPivotHeight};
    const gfx::Vec3 back{eye[0] - from[0], eye[1] - from[1], eye[2] - from[2]};
    const float length = std::sqrt(back[0] * back[0] + back[1] * back[1] + back[2] * back[2]);
    const float level = std::sqrt(back[0] * back[0] + back[1] * back[1]);
    if (length <= 0)
        return eye;
    gfx::Vec3 side{0, 0, 0};
    if (level > 0)
        side = {-back[1] / level * kReach, back[0] / level * kReach, 0};
    const std::array<gfx::Vec3, 4> ends{{{eye[0] + side[0], eye[1] + side[1], eye[2]},
                                         {eye[0] - side[0], eye[1] - side[1], eye[2]},
                                         {eye[0], eye[1], eye[2] + kReach},
                                         {eye[0], eye[1], eye[2] - kReach}}};
    float shortfall = 0;
    for (const gfx::Vec3 &end : ends) {
        const std::optional<float> along = hit(from, end);
        if (!along)
            continue;
        const float dx = end[0] - from[0];
        const float dy = end[1] - from[1];
        const float dz = end[2] - from[2];
        shortfall = std::max(shortfall, (1 - *along) * std::sqrt(dx * dx + dy * dy + dz * dz));
    }
    if (shortfall <= 0)
        return eye;
    const float rise = shortfall / length * (kReach + 0.15f);
    return {eye[0] - back[0] / length * shortfall, eye[1] - back[1] / length * shortfall,
            eye[2] - back[2] / length * shortfall + rise};
}

// Orientation turns about z only, its first and last parts set: taken as
// w and z, turning anticlockwise a camera that looks north at rest
// (inferred: so the Endar Spire's cameras 17 and 1 frame the player at
// Trask's door and Carth before the bridge's window, as a recording of
// the game shows).
std::vector<PlacedCamera> readPlacedCameras(const GFFStruct &git) {
    std::vector<PlacedCamera> cameras;
    for (const GFFStruct &s : git.getList("CameraList")) {
        PlacedCamera c;
        c.id = s.getInt("CameraID", -1);
        c.position = s.getFloat3("Position");
        c.height = s.getFloat("Height");
        const std::array<float, 4> q = s.getFloat4("Orientation", {1, 0, 0, 0});
        c.yaw = 2 * maths::atan2(q[3], q[0]) + 3.14159265f / 2;
        c.pitch = s.getFloat("Pitch", 90);
        c.viewAngle = s.getFloat("FieldOfView", 55);
        cameras.push_back(c);
    }
    return cameras;
}

CameraPlace placedView(const PlacedCamera &c) {
    const float pitch = c.pitch * kRadiansPerDegree;
    const float across = maths::sin(pitch);
    return {{c.position[0], c.position[1], c.position[2] + c.height},
            {maths::cos(c.yaw) * across, maths::sin(c.yaw) * across, -maths::cos(pitch)}};
}

namespace {

gfx::Vec3 unit(const gfx::Vec3 &v) {
    const float r = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return r > 0 ? gfx::Vec3{v[0] / r, v[1] / r, v[2] / r} : v;
}

// Anticlockwise about z, seen from above.
gfx::Vec3 turned(const gfx::Vec3 &v, float degrees) {
    const float a = degrees * kRadiansPerDegree;
    const float c = maths::cos(a);
    const float s = maths::sin(a);
    return {c * v[0] - s * v[1], s * v[0] + c * v[1], v[2]};
}

} // namespace

// The shot's own numbers, by angle (0x6b5bc1), as 0x6b5b10 places them
// on its path for conversations that don't set OldHitCheck. Its turns
// are clockwise: the side 0x6b6960 chooses for a pair unless that side's
// sight lines are the more blocked, which isn't tried here.
CameraPlace dialogShot(uint32_t angle, const gfx::Vec3 &speaker, const gfx::Vec3 &listener, const gfx::Vec3 &eye,
                       float camHeight, float targetHeight, float pullBack) {
    gfx::Vec3 a = speaker;
    gfx::Vec3 b = listener;
    // One on the other: the listener is taken as off to one side, and the
    // face's shot used without its pull back.
    if (a == b) {
        b = {a[0] + 1.5f, a[1] + 1.5f, a[2] + 0.1f};
        angle = 1;
        pullBack = 0;
    }
    gfx::Vec3 aim;
    gfx::Vec3 from;
    if (angle == 1) {
        // Just before the speaker's face, toward the listener, and looked at
        // from 0.5 m back past it, plus the pull back, a little from above.
        const gfx::Vec3 flat{a[0] - b[0], a[1] - b[1], 0};
        const gfx::Vec3 n = unit(flat);
        const float face = a[2] - 0.04f + targetHeight;
        aim = {a[0] - 0.2f * n[0], a[1] - 0.2f * n[1], face - 0.2f * pullBack};
        const gfx::Vec3 r = unit(turned(flat, -30));
        const float back = pullBack + 0.5f;
        from = {aim[0] - back * r[0], aim[1] - back * r[1], face + camHeight};
    } else {
        // How far between the two the camera looks (from the listener), how
        // far back it stands for each metre between them, its turn off their
        // line, and heights for each metre.
        float between = 1;
        float back = 0.5f;
        float turn = -30;
        float aimUp = 0;
        float eyeUp = 0;
        float speakerUp = 0;
        float listenerUp = 0;
        if (angle == 2) {
            between = 0.3f;
            back = 0.8f;
            speakerUp = -0.1f;
            listenerUp = -0.05f;
        } else if (angle == 3) {
            between = 0.5f;
            back = 1.5f;
            turn = -90;
            aimUp = -0.2f;
            eyeUp = 0.3f;
        }
        const gfx::Vec3 d{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        a[2] += speakerUp * length;
        b[2] += listenerUp * length;
        const gfx::Vec3 e{a[0] - b[0], a[1] - b[1], a[2] - b[2]};
        aim = {b[0] + between * e[0], b[1] + between * e[1], b[2] + between * e[2] + aimUp * length + targetHeight};
        const gfx::Vec3 r = turned(e, turn);
        // 0 and 4 keep where the camera stands (0x6b6682).
        from = eye;
        if (angle == 2 || angle == 3) {
            const gfx::Vec3 n = angle == 2 ? unit(r) : gfx::Vec3{};
            for (int i = 0; i < 3; ++i)
                from[size_t(i)] = aim[size_t(i)] - back * r[size_t(i)] - 0.15f * n[size_t(i)];
        }
        from[2] += eyeUp * length + camHeight;
    }
    return {from, unit({aim[0] - from[0], aim[1] - from[1], aim[2] - from[2]})};
}

Error AreaPlay::open(kotor::Resources &resources, const TalkTable *talk, gfx::Renderer3D &renderer,
                     const std::string &module, int width, int height, std::vector<int> keys, PlayerLook look,
                     const std::string &arriving) {
    close();
    _look = std::move(look);
    _resources = &resources;
    _talk = talk;
    _renderer = &renderer;
    _width = width;
    _height = height;
    _keys = std::move(keys);
    _module = fs::toLower(module);
    _textures = std::make_unique<TextureCache>(resources, renderer);
    _area = std::make_unique<Area>(resources, talk);
    _area->load(module, renderer, *_textures);
    if (!_area->error().empty()) {
        const std::string why = module + ": " + _area->error();
        close();
        return Error::fail(why);
    }
    _view = std::make_unique<AreaView>(renderer);
    _feet = _area->entry();
    std::array<float, 2> facing = _area->entryFacing();
    // On the ground at the link's target, as it faces (guessed).
    if (const std::optional<Area::Waypoint> to = arriving.empty() ? std::nullopt : _area->linkTarget(arriving)) {
        const std::optional<float> z = _area->groundAt(to->position[0], to->position[1], to->position[2] + 0.5f, 1.0f);
        _feet = {to->position[0], to->position[1], z ? *z : to->position[2]};
        if (to->facing[0] != 0 || to->facing[1] != 0)
            facing = to->facing;
    }
    _yaw = facing[0] == 0 && facing[1] == 0 ? 0.0f : maths::atan2(facing[1], facing[0]);
    _time = 0;
    _camera = followCamera(_area->cameraStyle(), _feet, _yaw);
    // The player in nothing but the body's first variation, as the Endar
    // Spire starts them (guessed until equipment is worn: phase 10).
    _player[0] = {};
    _controlled = kInvalidObject;
    _playerAppearance = -1;
    _facing = _yaw;
    // creaturespeed.2da's PLAYER row, the first (inferred: by its name; a
    // creature's MOVERATE names its row, 0x5a5100).
    _runRate = number(_area->cell("creaturespeed", 0, "runrate"), 5.4f);
    _runDistance = 0;
    _rest = _run = -1;
    _door = -1;
    _used = -1;
    _going = false;
    _route.clear();
    _paths = PathPoints();
    if (GFF pth; _area->readPathPoints(pth))
        _paths.read(pth.root());
    if (_look.portrait >= 0) {
        const std::string row = _area->cell("portraits", _look.portrait, kotor::appearanceColumn(_look.classRow));
        if (!row.empty()) {
            const int appearance = std::atoi(row.c_str());
            _playerAppearance = appearance;
            _player[0] = _area->creature(appearance, 1, 1, _feet, _facing);
            _runDistance = number(_area->cell("appearance", appearance, "rundist"), 0);
        }
        if (_player[0].model) {
            _rest = _player[0].model->findAnimation("pause1");
            _run = _player[0].model->findAnimation("run");
        }
        placePlayer();
    }
    startWorld(resources);
    dress();
    GFF git;
    std::vector<uint8_t> bytes;
    _placedCameras.clear();
    if (!resources.read(_area->area(), resourceTypeOf("git"), bytes) && !git.read(bytes)) {
        _placedCameras = readPlacedCameras(git.root());
        if (_mixer)
            _sounds.start(*_mixer, resources, git, _camera.eye, _camera.forward);
    }
    _interface.reset();
    _map.reset();
    GFF are;
    bytes.clear();
    if (AreaMap m;
        !resources.read(_area->area(), resourceTypeOf("are"), bytes) && !are.read(bytes) && m.read(are.root()))
        _map = m;
    _leaderPortrait = _look.portrait >= 0 ? _area->cell("portraits", _look.portrait, "baseresref") : std::string();
    if (_painter) {
        auto ui = std::make_unique<MainInterface>();
        if (Error err = ui->open(resources, *_painter, width, height))
            log::warning("the main interface can't be shown: %s", err.message.c_str());
        else
            _interface = std::move(ui);
        auto tutorials = std::make_unique<TutorialWindows>();
        if (Error err = tutorials->open(resources, *_painter, width, height)) {
            log::warning("No tutorial windows: %s", err.message.c_str());
        } else {
            tutorials->setPopups(_tutorialPopups);
            tutorials->setShownRows(std::move(_tutorialsShown));
            _tutorials = std::move(tutorials);
        }
    }
    _tutorialsShown.clear();
    return Error::success();
}

// The module's objects and their start-up scripts, as `reluva-tool odyssey
// startup` runs them; the area plays on without them if they don't load.
void AreaPlay::startWorld(kotor::Resources &resources) {
    _world.reset();
    _doorIds.clear();
    std::vector<uint8_t> bytes;
    _routines = std::make_unique<NWScript>();
    if (resources.read("nwscript", resourceTypeOf("nss"), bytes) ||
        _routines->parse(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()))) {
        log::warning("nwscript.nss doesn't read: no scripts run");
        return;
    }
    const auto readGFF = [&resources](const std::string &resref, uint16_t type, GFF &out) {
        std::vector<uint8_t> b;
        return !resources.read(resref, type, b) && !out.read(b);
    };
    GFF ifo;
    ModuleObjects objects;
    if (Error err = objects.loadModule(readGFF, ifo)) {
        log::warning("The module's objects don't load: %s", err.message.c_str());
        return;
    }
    _world = std::make_unique<World>(*_routines, [&resources](const std::string &resref) {
        std::vector<uint8_t> code;
        auto script = std::make_shared<NCSScript>();
        if (resources.read(resref, resourceTypeOf("ncs"), code) || script->parse(code))
            return std::shared_ptr<const NCSScript>();
        return std::shared_ptr<const NCSScript>(std::move(script));
    });
    TwoDA globals;
    if (!resources.read("globalcat", resourceTypeOf("2da"), bytes) && !globals.parse(bytes))
        _world->setGlobals(globals);
    _world->load(objects);
    const std::array<float, 2> &facing = _area->entryFacing();
    _world->addPlayer(_feet, {facing[0], facing[1], 0});
    // portraits.2da's sex is the scripts' GENDER_ number: 1 for the female faces.
    const int gender = _look.portrait >= 0
                           ? int(std::strtol(_area->cell("portraits", _look.portrait, "sex").c_str(), nullptr, 10))
                           : 0;
    _world->describePlayer(_look.classRow, _look.skills, gender);
    // The area's doors are the GIT's it could place, in its order, so each
    // is the world's door at its place (inferred: both read the same list).
    for (const Area::Door &d : _area->doors()) {
        ObjectId id = kInvalidObject;
        for (const auto &o : _world->objects())
            if (o->info.kind == ObjectKind::kDoor && o->info.position == d.position && o->info.tag == d.tag)
                id = o->info.id;
        _doorIds.push_back(id);
    }
    // The area's creatures the same way, by their place (inferred).
    _creatureIds.clear();
    for (const Area::Creature &c : _area->creatures())
        for (const auto &o : _world->objects())
            if (o->info.kind == ObjectKind::kCreature && o->info.position == c.position)
                _creatureIds.emplace_back(o->info.id, c.placed);
    _world->setBlueprints(readGFF);
    _scriptPlays.clear();
    _walkers.clear();
    _world->setMovesShown(true);
    _world->setAnimationLength([this](ObjectId object, int number) { return animationLength(object, number); });
    if (_carried) {
        _tutorialsShown = _carried->tutorialsShown;
        _world->restore(*_carried);
        _modules = std::move(_carried->modules);
        _carried.reset();
    }
    // Entering drops its save group's kept modules, which may be this
    // one's own; which goes first, that or finding this one kept, isn't
    // traced (0x4ba546).
    TwoDA saves;
    bytes.clear();
    const bool savesRead = !resources.read("modulesave", resourceTypeOf("2da"), bytes) && !saves.parse(bytes);
    const ModuleSaveRow row = savesRead ? moduleSaveRow(saves, _module) : ModuleSaveRow{};
    if (row.dropsGroup)
        dropSaveGroup(saves, *row.dropsGroup, _modules);
    _keepsModule = row.include;
    const auto kept = _modules.find(_module);
    const bool returning = kept != _modules.end();
    if (returning)
        _world->restoreModule(kept->second);
    _world->start(returning);
    for (size_t i = 0; _area && i < _doorIds.size(); ++i)
        if (const GameObject *o = _world->find(_doorIds[i])) {
            if (returning && o->open)
                _area->setOpened(int(i));
            _area->setLocked(int(i), o->info.locked);
        }
    _world->takeDoorChanges();
    if (_area)
        spawnFollowers();
}

bool AreaPlay::runScript(const std::string &resref, const std::string &self) {
    if (!_world)
        return false;
    ObjectId as = _world->player();
    if (!self.empty()) {
        as = kInvalidObject;
        for (const auto &o : _world->objects())
            if (!o->destroyed && fs::toLower(o->info.tag) == fs::toLower(self))
                as = o->info.id;
    }
    return as != kInvalidObject && _world->runScript(resref, as);
}

bool AreaPlay::startConversation(const std::string &resref, const std::string &owner) {
    if (!_world)
        return false;
    ObjectId as = _world->player();
    if (!owner.empty()) {
        as = kInvalidObject;
        for (const auto &o : _world->objects())
            if (!o->destroyed && fs::toLower(o->info.tag) == fs::toLower(owner))
                as = o->info.id;
    }
    return as != kInvalidObject && _world->startConversation(as, _world->player(), resref);
}

// With a painter the screen is shown, and the world waits for it; without,
// the members it forces join, and its exit script runs as the player
// (guessed).
void AreaPlay::takeParty() {
    if (!_world || _partyScreen)
        return;
    while (const std::optional<World::PartySelection> pick = _world->takePartySelection()) {
        if (_painter && _resources) {
            auto screen = std::make_unique<PartyScreen>();
            if (Error err = screen->open(*_resources, *_painter, partySlots(pick->forced), _width, _height)) {
                log::warning("the party selection can't be shown: %s", err.message.c_str());
            } else {
                _partyScreen = std::move(screen);
                // Its tutorial, as the screen opens (0x6b95e4).
                _tutorialsWaiting.push_back(kPartyTutorial);
                showTutorials();
                _partyExit = pick->exitScript;
                return;
            }
        }
        for (const int npc : pick->forced)
            if (npc >= 0)
                _world->addPartyMember(npc);
        if (!pick->exitScript.empty())
            _world->runScript(pick->exitScript, _world->player());
    }
    spawnFollowers();
}

// The UTC kept as they were made available, else this module's (guessed:
// the program keeps a member as a creature, not as its template).
bool AreaPlay::memberTemplate(int npc, GFF &out) const {
    if (const GFF *kept = _world->availableBlueprint(npc)) {
        out = *kept;
        return true;
    }
    std::vector<uint8_t> bytes;
    return _resources && !_resources->read(_world->availableTemplate(npc), resourceTypeOf("utc"), bytes) &&
           !out.read(bytes);
}

// <FullName> is the player's, as the Endar Spire's switch back to them
// names them (inferred from the line).
std::string AreaPlay::talkText(const GFFLocString &s) const {
    std::string text;
    if (_talk && s.strRef < _talk->size())
        text = std::string(_talk->entry(s.strRef).text);
    else if (!s.substrings.empty())
        text = s.substrings[0].text;
    for (size_t at = text.find("<FullName>"); at != std::string::npos;
         at = text.find("<FullName>", at + _look.name.size()))
        text.replace(at, 10, _look.name);
    return text;
}

// Each NPC's portrait, name and level, from the template a script made
// them available by.
std::array<PartySlot, 9> AreaPlay::partySlots(const std::array<int, 2> &forced) const {
    std::array<PartySlot, 9> slots;
    for (int npc = 0; npc < World::kNPCs; ++npc) {
        PartySlot &slot = slots[size_t(npc)];
        slot.available = _world->available(npc);
        slot.forced = npc == forced[0] || npc == forced[1];
        for (const auto &[n, id] : _world->party())
            slot.chosen = slot.chosen || n == npc;
        GFF utc;
        if (!slot.available || !memberTemplate(npc, utc))
            continue;
        slot.portrait = _area->cell("portraits", utc.root().getInt("PortraitId", -1), "baseresref");
        slot.name = talkText(utc.root().getLocString("FirstName"));
        if (const std::string last = talkText(utc.root().getLocString("LastName")); !last.empty())
            slot.name += " " + last;
        // "Level", the levels of all its classes, its last class's name,
        // by 0x74e810's "%s %d %s" (the sum inferred).
        int level = 0;
        int64_t classRow = -1;
        for (const GFFStruct &c : utc.root().getList("ClassList")) {
            level += int(c.getInt("ClassLevel", 0));
            classRow = c.getInt("Class", -1);
        }
        GFFLocString word;
        word.strRef = kLevelString;
        GFFLocString className;
        className.strRef = uint32_t(number(_area->cell("classes", classRow, "name"), -1));
        slot.level = talkText(word) + " " + std::to_string(level) + " " + talkText(className);
    }
    return slots;
}

// Back leaves the party as it was; either way the exit script runs
// (guessed for Back).
void AreaPlay::finishParty(bool chosen) {
    if (chosen) {
        const std::vector<int> in = _partyScreen->chosen();
        const std::vector<std::pair<int, ObjectId>> party = _world->party();
        for (const auto &[npc, id] : party) {
            if (std::find(in.begin(), in.end(), npc) != in.end())
                continue;
            _world->removePartyMember(npc);
            takeLead();
            for (size_t i = 0; i < _followers.size(); ++i)
                if (_followers[i].id == id) {
                    _followers.erase(_followers.begin() + std::ptrdiff_t(i));
                    _player.erase(_player.begin() + std::ptrdiff_t(1 + i));
                    break;
                }
        }
        for (const int npc : in)
            _world->addPartyMember(npc);
    }
    _partyScreen.reset();
    if (!_partyExit.empty())
        _world->runScript(_partyExit, _world->player());
    _partyExit.clear();
    spawnFollowers();
}

void AreaPlay::spawnFollowers() {
    for (const auto &[npc, id] : _world->party()) {
        if (id == controlled() ||
            std::any_of(_followers.begin(), _followers.end(), [&](const Follower &f) { return f.id == id; }))
            continue;
        const GameObject *o = _world->find(id);
        GFF utc;
        if (!o || !memberTemplate(npc, utc))
            continue;
        Follower f;
        f.id = id;
        // Where the world put them, unless no one can stand there, as behind
        // the player at the Endar Spire's footlocker (guessed: how the
        // program places a member joining isn't traced).
        const std::optional<float> z = _area->groundAt(o->info.position[0], o->info.position[1], _feet[2]);
        const gfx::Vec3 there{o->info.position[0], o->info.position[1], z ? *z : _feet[2]};
        f.feet = z && !_area->blocked(there, there) ? there : _feet;
        f.facing = _facing;
        const int64_t appearance = utc.root().getInt("Appearance_Type", -1);
        Area::Placed p = _area->creature(appearance, int(utc.root().getInt("BodyVariation", 1)),
                                         int(utc.root().getInt("TextureVar", 1)), f.feet, f.facing);
        if (p.model) {
            f.rest = p.model->findAnimation("pause1");
            f.run = p.model->findAnimation("run");
        }
        f.runDistance = number(_area->cell("appearance", appearance, "rundist"), 0);
        f.portrait = _area->cell("portraits", utc.root().getInt("PortraitId", -1), "baseresref");
        _followers.push_back(f);
        _player.push_back(std::move(p));
    }
}

// A member more than 2.5 metres from the player runs to them at the
// player's rate, stopping at 1.5 (guessed: the program's following isn't
// traced). In a conversation they keep the place, turn and animation it
// gives them, as the player does.
void AreaPlay::follow(float seconds) {
    for (size_t i = 0; i < _followers.size(); ++i) {
        Follower &f = _followers[i];
        Area::Placed &p = _player[1 + i];
        if (_dialog) {
            if (p.animation == f.run && f.run >= 0)
                rest(p, f.rest);
            p.animationTime += seconds;
            continue;
        }
        const float dx = _feet[0] - f.feet[0];
        const float dy = _feet[1] - f.feet[1];
        const float away = std::sqrt(dx * dx + dy * dy);
        const bool running = away > 2.5f || (p.animation == f.run && f.run >= 0 && away > 1.5f);
        if (running && stepOn(f.feet, dx, dy, std::min(away - 1.5f, _runRate * seconds)))
            f.facing = maths::atan2(dy, dx);
        const int want = running ? f.run : f.rest;
        if (p.animation != want) {
            p.animation = want;
            p.animationTime = 0;
        }
        const float loop = want >= 0 && p.model ? p.model->animations()[size_t(want)].animation->length : 0;
        p.animationTime +=
            running && f.runDistance > 0 && loop > 0 ? seconds * _runRate * loop / f.runDistance : seconds;
        if (p.model) {
            p.place = placement(f.feet, f.facing - 3.14159265f / 2);
            p.lighting = _area->lightingAt({f.feet[0], f.feet[1], f.feet[2] + 1});
        }
        if (_world) {
            _world->moveTo(f.id, f.feet);
            _world->face(f.id, {maths::cos(f.facing), maths::sin(f.facing), 0});
        }
    }
}

// The one played, jumped, stands on the ground there and stops going
// anywhere; a member following is put there to follow from. The rest are
// placed as a script's turn places them (showAnimations).
void AreaPlay::showJumps() {
    for (const ObjectId id : _world->takeJumped()) {
        const GameObject *o = _world->find(id);
        if (!o)
            continue;
        const std::optional<float> z = _area->groundAt(o->info.position[0], o->info.position[1], o->info.position[2]);
        const gfx::Vec3 feet{o->info.position[0], o->info.position[1], z ? *z : o->info.position[2]};
        const float facing = maths::atan2(o->info.orientation[1], o->info.orientation[0]);
        if (id == controlled()) {
            _feet = feet;
            _facing = facing;
            _going = false;
            _route.clear();
            _door = -1;
            _used = -1;
            placePlayer();
            continue;
        }
        for (Follower &f : _followers)
            if (f.id == id) {
                f.feet = feet;
                f.facing = facing;
            }
    }
}

// A creature a script makes stands on the ground where it's put.
void AreaPlay::showCreated() {
    for (const ObjectId id : _world->takeCreated()) {
        const GameObject *o = _world->find(id);
        std::vector<uint8_t> bytes;
        GFF utc;
        if (!o || !_resources || _resources->read(o->info.blueprint, resourceTypeOf("utc"), bytes) || utc.read(bytes))
            continue;
        const std::array<float, 3> &at = o->info.position;
        const std::optional<float> z = _area->groundAt(at[0], at[1], at[2]);
        const std::optional<size_t> placed = _area->addCreature(
            utc.root(), {at[0], at[1], z ? *z : at[2]}, maths::atan2(o->info.orientation[1], o->info.orientation[0]));
        if (placed)
            _creatureIds.emplace_back(id, *placed);
    }
}

ObjectId AreaPlay::controlled() const {
    return _controlled != kInvalidObject ? _controlled : _world ? _world->player() : kInvalidObject;
}

// The one played before takes the member's place among the followers,
// and follows from where they stood (guessed: how the program hands over
// isn't traced).
void AreaPlay::takeLead() {
    if (!_world || _world->leader() == controlled())
        return;
    for (size_t i = 0; i < _followers.size(); ++i) {
        Follower &f = _followers[i];
        if (f.id != _world->leader())
            continue;
        const Follower was{controlled(), _feet, _facing, _rest, _run, _runDistance, _leaderPortrait};
        _controlled = f.id == _world->player() ? kInvalidObject : f.id;
        _feet = f.feet;
        _facing = f.facing;
        _rest = f.rest;
        _run = f.run;
        _runDistance = f.runDistance;
        _leaderPortrait = f.portrait;
        std::swap(_player[0], _player[1 + i]);
        f = was;
        _going = false;
        _route.clear();
        _door = -1;
        _used = -1;
        placePlayer();
        return;
    }
}

void AreaPlay::clickPortrait(int place) {
    if (!_world || place < 2 || size_t(place - 1) > _followers.size())
        return;
    const ObjectId id = _followers[size_t(place - 2)].id;
    if (id == _world->player()) {
        _world->setLeader(-1);
        return;
    }
    for (const auto &[npc, member] : _world->party())
        if (member == id)
            _world->setLeader(npc);
}

void AreaPlay::removeDestroyed() {
    if (!_world)
        return;
    for (auto it = _creatureIds.begin(); it != _creatureIds.end();) {
        if (_world->find(it->first)) {
            ++it;
            continue;
        }
        _area->remove(it->second);
        _scriptPlays.erase(it->first);
        _walkers.erase(it->first);
        it = _creatureIds.erase(it);
    }
}

// Full within 3 metres of the camera and silent past 30, panned by how far
// it lies across the view (guessed: the program plays it at the object,
// 0x67fee7, through its 3D sound, not traced).
void AreaPlay::playAt(const std::string &sound, const std::array<float, 3> &at) {
    if (!_mixer || !_resources || sound.empty())
        return;
    std::vector<uint8_t> bytes;
    auto decoded = std::make_shared<audio::Sound>();
    if (_resources->read(fs::toLower(sound), resourceTypeOf("wav"), bytes) || decodeGameSound(bytes, *decoded))
        return;
    const std::array<float, 3> to{at[0] - _camera.eye[0], at[1] - _camera.eye[1], at[2] - _camera.eye[2]};
    const float away = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    const float loud = std::clamp((30 - away) / 27, 0.0f, 1.0f);
    const float r = std::sqrt(_camera.forward[0] * _camera.forward[0] + _camera.forward[1] * _camera.forward[1]);
    const float across = away > 0 && r > 0 ? (to[0] * _camera.forward[1] - to[1] * _camera.forward[0]) / (r * away) : 0;
    _mixer->play(std::move(decoded), audio::SoundType::kEffects, int(loud * float(audio::kMaxVolume)),
                 int(across * float(audio::kMaxPan)));
}

// The door's opening sound, then its OnOpen, the one played its opener.
void AreaPlay::opened(int door) {
    if (_world && door >= 0 && size_t(door) < _doorIds.size())
        _world->setOpen(_doorIds[size_t(door)], controlled());
    if (door >= 0 && size_t(door) < _area->doors().size()) {
        const Area::Door &d = _area->doors()[size_t(door)];
        playAt(d.openSound, d.position);
        // A door to another module takes the player there once open
        // (guessed: the program's transition isn't traced).
        if (!d.linkedModule.empty())
            _transition = Transition{d.linkedModule, d.linkedTo};
    }
    if (!_world || door < 0 || size_t(door) >= _doorIds.size() || _doorIds[size_t(door)] == kInvalidObject)
        return;
    GameObject *o = _world->find(_doorIds[size_t(door)]);
    if (!o)
        return;
    const std::string script = o->info.script("OnOpen");
    if (!script.empty())
        _world->runScript(script, o->info.id, controlled());
}

// A locked door's OnFailToOpen, the one played its opener, as the Endar
// Spire's bunk room opens only for Trask leading (k_pend_door01; inferred:
// so a recording of the game has it).
void AreaPlay::failedToOpen(int door) {
    if (!_world || door < 0 || size_t(door) >= _doorIds.size())
        return;
    if (const GameObject *o = _world->find(_doorIds[size_t(door)]))
        if (const std::string script = o->info.script("OnFailToOpen"); !script.empty())
            _world->runScript(script, o->info.id, controlled());
}

int AreaPlay::openDoor(const std::string &tag) {
    int opened = 0;
    for (size_t i = 0; _area && i < _area->doors().size(); ++i) {
        if (fs::toLower(_area->doors()[i].tag) != fs::toLower(tag) || !_area->openDoor(int(i), true))
            continue;
        this->opened(int(i));
        ++opened;
    }
    return opened;
}

int AreaPlay::tryDoor(const std::string &tag) {
    int opened = 0;
    for (size_t i = 0; _area && i < _area->doors().size(); ++i) {
        if (fs::toLower(_area->doors()[i].tag) != fs::toLower(tag) || _area->doors()[i].open)
            continue;
        if (_area->openDoor(int(i), false)) {
            this->opened(int(i));
            ++opened;
        } else {
            failedToOpen(int(i));
        }
    }
    return opened;
}

int AreaPlay::kill(const std::string &tag) {
    std::vector<ObjectId> tagged;
    for (const auto &o : _world->objects())
        if (o->info.kind == ObjectKind::kCreature && !o->destroyed && !o->dead &&
            fs::toLower(o->info.tag) == fs::toLower(tag))
            tagged.push_back(o->info.id);
    for (const ObjectId id : tagged)
        if (const GameObject *o = _world->find(id))
            _world->damage(id, std::max(1, o->info.hitPoints));
    return int(tagged.size());
}

void AreaPlay::close() {
    _interface.reset();
    _partyScreen.reset();
    _container.reset();
    _menu.reset();
    _containerId = kInvalidObject;
    _containerPlaceable = -1;
    _tutorials.reset();
    _tutorialsWaiting.clear();
    _partyExit.clear();
    _followers.clear();
    _creatureIds.clear();
    _player.resize(1);
    _sounds.stop();
    _transition.reset();
    _world.reset();
    _routines.reset();
    _doorIds.clear();
    _view.reset();
    _area.reset();
    _textures.reset();
    _down.clear();
}

bool AreaPlay::held(const char *action) const {
    const std::vector<kotor::ControlAction> &table = kotor::controlTable();
    for (size_t i = 0; i < table.size() && i < _keys.size(); ++i)
        if (std::strcmp(table[i].id, action) == 0 && std::strcmp(table[i].context, "play") == 0)
            return std::find(_down.begin(), _down.end(), _keys[i]) != _down.end();
    return false;
}

void AreaPlay::event(const Event &ev) {
    if (_tutorials && _tutorials->isOpen()) {
        _tutorials->event(ev);
        showTutorials();
        return;
    }
    if (_menu) {
        const MenuResult r = _menu->event(ev);
        if (r == MenuResult::kClosed)
            _menu.reset();
        else if (r == MenuResult::kEquip)
            equip();
        return;
    }
    if (_dialog) {
        if (const DialogResult r = _dialog->event(ev); r == DialogResult::kSkip)
            skipLine();
        else if (r == DialogResult::kChosen)
            _world->chooseReply(size_t(_dialog->chosen()));
        return;
    }
    if (_container) {
        if (const ContainerResult r = _container->event(ev); r != ContainerResult::kOpen)
            closeContainer(r == ContainerResult::kTake);
        return;
    }
    if (_partyScreen) {
        if (const PartyScreenResult r = _partyScreen->event(ev); r != PartyScreenResult::kOpen)
            finishParty(r == PartyScreenResult::kDone);
        return;
    }
    // A click on the interface's buttons isn't one on the area.
    if (_interface && _interface->event(ev) && ev.type != EventType::kMouseMove) {
        // The map's button and the minimap open the map (guessed: the
        // minimap's button isn't traced); the other menus aren't made yet.
        if (const std::string clicked = _interface->takeClicked(); clicked == "btn_map" || clicked == "btn_minimap")
            openMenu(MenuPage::kMap);
        else if (clicked == "btn_inv")
            openMenu(MenuPage::kInventory);
        else if (clicked == "btn_equ")
            openMenu(MenuPage::kEquipment);
        else if (clicked == "btn_msg")
            openMenu(MenuPage::kMessages);
        else if (clicked == "btn_jou")
            openMenu(MenuPage::kJournal);
        else if (clicked == "btn_char2" || clicked == "btn_char3")
            clickPortrait(clicked.back() - '0');
        return;
    }
    if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        click(ev.mouseX, ev.mouseY);
        return;
    }
    const int code = ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp ? kotor::eventKey(ev.key) : -1;
    if (code < 0)
        return;
    if (ev.type == EventType::kKeyDown && std::find(_down.begin(), _down.end(), code) == _down.end())
        _down.push_back(code);
    else if (ev.type == EventType::kKeyUp)
        _down.erase(std::remove(_down.begin(), _down.end(), code), _down.end());
}

void AreaPlay::update(float seconds) {
    if (!_area)
        return;
    // The creatures stand still behind the party selection, a container, the
    // menus and a tutorial window, but a container's opening goes on behind
    // its screen (guessed).
    _area->update(seconds);
    if (_partyScreen || _container || _menu || (_tutorials && _tutorials->isOpen()))
        return;
    _time += seconds;
    // The player doesn't walk while spoken to, and one running stops to
    // stand (guessed: a recording of the game has the Endar Spire's Carth
    // call, which starts on the run, show them upright).
    takeLead();
    // Before a click, as the portraits it may fall on show only with
    // someone in them.
    if (_interface) {
        std::vector<InterfaceMember> party{{_leaderPortrait}};
        for (const Follower &f : _followers)
            party.push_back({f.portrait});
        _interface->setParty(std::move(party));
    }
    if (!_dialog)
        walk(seconds);
    else if (_player[0].animation == _run && _run >= 0)
        rest(_player[0], _rest);
    if (_world) {
        // Facing as well, as a member joins behind the player (World::addPartyMember).
        _world->moveTo(controlled(), _feet);
        _world->face(controlled(), {maths::cos(_facing), maths::sin(_facing), 0});
        _world->advance(seconds);
        takeParty();
        for (const int row : _world->takeTutorials())
            if (_world->tutorialsEnabled())
                _tutorialsWaiting.push_back(row);
        showTutorials();
        removeDestroyed();
        showDoorChanges();
        showFeedback();
        showConversation(seconds);
        showAnimations();
        showJumps();
        showCreated();
        startWalks();
        if (_world->takeWornChanged())
            dress();
    }
    follow(seconds);
    walkCreatures(seconds);
    look();
    playAnimations(seconds);
    playCut(seconds);
    moveLips(seconds);
    // Pan Camera Left and Right turn it about the player at the style's
    // ROTATION a second (guessed).
    const float turn = float(int(held("camera_left")) - int(held("camera_right")));
    _yaw += turn * _area->cameraStyle().rotation * kRadiansPerDegree * seconds;
    _camera = followCamera(_area->cameraStyle(), _feet, _yaw);
    _camera.eye = keptOut(_feet, _camera.eye,
                          [&](const gfx::Vec3 &from, const gfx::Vec3 &to) { return _area->lineHit(from, to); });
    lineCamera();
    _sounds.update(seconds, _camera.eye, _camera.forward);
}

// The ray from the eye through the pixel, by the view's angle; a closed
// door it meets is run to, to the use point on the player's side, and
// opened there (guessed: the program's clicking isn't traced).
void AreaPlay::click(int x, int y) {
    if (!_area || _width <= 0 || _height <= 0)
        return;
    const gfx::Vec3 &f = _camera.forward;
    gfx::Vec3 right{f[1], -f[0], 0};
    const float r = std::sqrt(right[0] * right[0] + right[1] * right[1]);
    if (r == 0)
        return;
    right = {right[0] / r, right[1] / r, 0};
    const gfx::Vec3 up{right[1] * f[2] - right[2] * f[1], right[2] * f[0] - right[0] * f[2],
                       right[0] * f[1] - right[1] * f[0]};
    const float half = maths::tan(_area->cameraStyle().viewAngle * kRadiansPerDegree / 2);
    const float across = (2.0f * (float(x) + 0.5f) / float(_width) - 1) * half * float(_width) / float(_height);
    const float down = (1 - 2.0f * (float(y) + 0.5f) / float(_height)) * half;
    const gfx::Vec3 ray{f[0] + right[0] * across + up[0] * down, f[1] + right[1] * across + up[1] * down,
                        f[2] + right[2] * across + up[2] * down};
    const int door = _area->doorAt(_camera.eye, ray);
    const int used = door < 0 ? _area->placeableAt(_camera.eye, ray) : -1;
    if (door >= 0 || used >= 0) {
        head(door, used);
    } else if (const std::optional<std::array<float, 3>> floor = floorAt(_camera.eye, ray)) {
        _door = -1;
        _used = -1;
        runTo(*floor);
    }
}

// Where the ray first comes down to a walkable face, by steps of a tenth
// of a metre for 60 metres; walls aren't looked at (guessed: how the
// program finds the place clicked isn't traced).
std::optional<std::array<float, 3>> AreaPlay::floorAt(const gfx::Vec3 &origin, const gfx::Vec3 &ray) const {
    const float r = std::sqrt(ray[0] * ray[0] + ray[1] * ray[1] + ray[2] * ray[2]);
    if (r == 0 || ray[2] >= 0)
        return std::nullopt;
    for (float t = 0; t < 60; t += 0.1f) {
        const float x = origin[0] + ray[0] / r * t;
        const float y = origin[1] + ray[1] / r * t;
        const float z = origin[2] + ray[2] / r * t;
        if (const std::optional<float> ground = _area->groundAt(x, y, z); ground && *ground >= z - 0.1f)
            return std::array<float, 3>{x, y, *ground};
    }
    return std::nullopt;
}

bool AreaPlay::walkTo(float x, float y) {
    if (!_area)
        return false;
    const std::optional<float> ground = _area->groundAt(x, y, _feet[2]);
    if (!ground)
        return false;
    _door = -1;
    _used = -1;
    runTo({x, y, *ground});
    return true;
}

// Run straight where the way's clear, else by the area's path points; with
// no way by them, straight at it as before (guessed: the program's planning
// isn't traced, only its reading the points, 0x5081a0).
void AreaPlay::runTo(const std::array<float, 3> &goal) {
    _goal = goal;
    _route = _paths.plan(
        {_feet[0], _feet[1]}, {goal[0], goal[1]},
        [this](const PathPoints::Place &a, const PathPoints::Place &b) { return clearWay(a, b, _feet[2]); });
    if (_route.empty())
        _route = {{goal[0], goal[1]}};
    float length = 0;
    PathPoints::Place at{_feet[0], _feet[1]};
    for (const PathPoints::Place &p : _route) {
        length += std::sqrt((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1]));
        at = p;
    }
    // Given up on after as long as the run would take twice over (guessed).
    _goalLeft = 2 * length / std::max(0.1f, _runRate) + 0.5f;
    _going = true;
}

// Whether one could run straight from one place to the other: each
// quarter metre on a walkable face, from the height given, and no step
// into a door or placeable (Reluva's own test).
bool AreaPlay::clearWay(const PathPoints::Place &from, const PathPoints::Place &to, float height) const {
    std::optional<float> z = _area->groundAt(from[0], from[1], height);
    if (!z)
        return false;
    const float x = to[0] - from[0];
    const float y = to[1] - from[1];
    const int steps = std::max(1, int(std::ceil(std::sqrt(x * x + y * y) / 0.25f)));
    std::array<float, 3> at{from[0], from[1], *z};
    for (int i = 1; i <= steps; ++i) {
        const float f = float(i) / float(steps);
        const std::optional<float> ground = _area->groundAt(from[0] + x * f, from[1] + y * f, at[2]);
        if (!ground)
            return false;
        const std::array<float, 3> next{from[0] + x * f, from[1] + y * f, *ground};
        if (_area->blocked(at, next))
            return false;
        at = next;
    }
    return true;
}

// To the use point on the player's side of a door or a placeable.
void AreaPlay::head(int door, int used) {
    if (door < 0 && used < 0)
        return;
    const auto away = [&](const std::array<float, 3> &p) {
        return (p[0] - _feet[0]) * (p[0] - _feet[0]) + (p[1] - _feet[1]) * (p[1] - _feet[1]);
    };
    const std::array<std::array<float, 3>, 2> &uses =
        door >= 0 ? _area->doors()[size_t(door)].uses : _area->placeables()[size_t(used)].uses;
    _door = door;
    _used = used;
    runTo(away(uses[0]) <= away(uses[1]) ? uses[0] : uses[1]);
}

const std::vector<std::string> &AreaPlay::inventory() const {
    static const std::vector<std::string> kNone;
    return _world ? _world->inventory() : kNone;
}

bool AreaPlay::useTagged(const std::string &tag) {
    if (!_area)
        return false;
    const std::string want = fs::toLower(tag);
    for (size_t i = 0; i < _area->placeables().size(); ++i)
        if (_area->placeables()[i].useable && fs::toLower(_area->placeables()[i].tag) == want) {
            head(-1, int(i));
            return true;
        }
    for (size_t i = 0; i < _area->doors().size(); ++i)
        if (fs::toLower(_area->doors()[i].tag) == want) {
            head(int(i), -1);
            return true;
        }
    return false;
}

// Move Forward and Backwards run along the camera's way, Move Left and
// Right across it, the player turned to the way they go, at the run rate;
// with none held, toward a door clicked, opening it once there or once
// they can get no nearer, within a quarter of a metre (guessed).
void AreaPlay::walk(float seconds) {
    Area::Placed &p = _player[0];
    const float ahead = float(int(held("forward")) - int(held("backward")));
    const float across = float(int(held("right")) - int(held("left")));
    if (ahead != 0 || across != 0) {
        _door = -1;
        _used = -1;
        _going = false;
        step(maths::cos(_yaw) * ahead + maths::sin(_yaw) * across, maths::sin(_yaw) * ahead - maths::cos(_yaw) * across,
             seconds);
        return;
    }
    if (_going) {
        // Each place but the last is passed once within a quarter metre.
        const auto near = [&](const PathPoints::Place &p) {
            return (p[0] - _feet[0]) * (p[0] - _feet[0]) + (p[1] - _feet[1]) * (p[1] - _feet[1]) <= 0.0625f;
        };
        while (_route.size() > 1 && near(_route[0]))
            _route.erase(_route.begin());
        const PathPoints::Place next = _route.empty() ? PathPoints::Place{_goal[0], _goal[1]} : _route[0];
        const float x = next[0] - _feet[0];
        const float y = next[1] - _feet[1];
        const float away = std::sqrt(x * x + y * y);
        _goalLeft -= seconds;
        if ((away > 0.25f || _route.size() > 1) && _goalLeft > 0) {
            step(x, y, std::min(seconds, away / std::max(0.1f, _runRate)));
            return;
        }
        _going = false;
        _route.clear();
    }
    if (_door >= 0 || _used >= 0) {
        // Turned to what they use as they use it.
        const std::array<float, 3> &at =
            _door >= 0 ? _area->doors()[size_t(_door)].position : _area->placeables()[size_t(_used)].position;
        if (at[0] != _feet[0] || at[1] != _feet[1])
            _facing = maths::atan2(at[1] - _feet[1], at[0] - _feet[0]);
        if (_door >= 0 && _area->openDoor(_door))
            opened(_door);
        else if (_door >= 0)
            failedToOpen(_door);
        if (_used >= 0)
            use(_used);
        _door = -1;
        _used = -1;
        placePlayer();
    }
    if (p.animation != _rest) {
        p.animation = _rest;
        p.animationTime = 0;
    }
    p.animationTime += seconds;
}

// The player's run of `seconds` the way (x, y), as stepOn() keeps it.
void AreaPlay::step(float x, float y, float seconds) {
    Area::Placed &p = _player[0];
    const float length = std::sqrt(x * x + y * y);
    if (length == 0)
        return;
    _facing = maths::atan2(y, x);
    stepOn(_feet, x, y, _runRate * seconds);
    // The run played a loop each `rundist` gone (guessed).
    if (p.animation != _run) {
        p.animation = _run;
        p.animationTime = 0;
    }
    const float loop = _run >= 0 && p.model ? p.model->animations()[size_t(_run)].animation->length : 0;
    p.animationTime += _runDistance > 0 && loop > 0 ? seconds * _runRate * loop / _runDistance : seconds;
    placePlayer();
}

// `length` metres the way (x, y), kept on the walkmesh and off doors and
// placeables: a step onto no walkable face, or into an obstacle, is tried
// along x and y alone, else not taken (guessed: the program's moving isn't
// traced). False if it wasn't taken.
bool AreaPlay::stepOn(gfx::Vec3 &feet, float x, float y, float length) const {
    const float r = std::sqrt(x * x + y * y);
    if (r == 0 || length <= 0)
        return false;
    const float step = length / r;
    const std::array<std::array<float, 2>, 3> tries{{{x * step, y * step}, {x * step, 0}, {0, y * step}}};
    for (const auto &t : tries) {
        if (t[0] == 0 && t[1] == 0)
            continue;
        const std::optional<float> ground = _area->groundAt(feet[0] + t[0], feet[1] + t[1], feet[2]);
        if (ground && !_area->blocked(feet, {feet[0] + t[0], feet[1] + t[1], *ground})) {
            feet = {feet[0] + t[0], feet[1] + t[1], *ground};
            return true;
        }
    }
    return false;
}

void AreaPlay::placePlayer() {
    Area::Placed &p = _player[0];
    if (!p.model)
        return;
    // The models look along +y at rest (guessed, as Area::creature).
    p.place = placement(_feet, _facing - 3.14159265f / 2);
    p.lighting = _area->lightingAt({_feet[0], _feet[1], _feet[2] + 1});
}

void AreaPlay::drawOverlay(Surface &overlay) {
    // The interface goes while the party is chosen (guessed).
    if (_interface && !_partyScreen && !_container && !_menu && !_dialog) {
        float facing = 0;
        const std::optional<std::array<float, 2>> at = leaderOnMap(facing);
        _interface->setMinimap("lbl_map" + _area->area(), at, facing);
        _interface->draw(overlay);
    }
    if (_partyScreen)
        _partyScreen->draw(overlay);
    if (_container)
        _container->draw(overlay);
    if (_menu)
        _menu->draw(overlay);
    if (_dialog)
        _dialog->draw(overlay);
    // A script's fade over all of it but the tutorials' windows (guessed),
    // laid over what's drawn as one more layer of the overlay's.
    if (const World::Fade f = _world ? _world->fade() : World::Fade{}; f.amount > 0) {
        const float a = std::min(1.0f, f.amount);
        for (size_t i = 0; i + 3 < overlay.pixels.size(); i += 4) {
            uint8_t *px = &overlay.pixels[i];
            const float under = float(px[3]) / 255 * (1 - a);
            const float out = a + under;
            for (int k = 0; k < 3; ++k)
                px[k] = uint8_t((f.colour[size_t(k)] * 255 * a + float(px[k]) * under) / out + 0.5f);
            px[3] = uint8_t(out * 255 + 0.5f);
        }
    }
    if (_tutorials && _tutorials->isOpen())
        _tutorials->draw(overlay);
}

// A line's voice is its Sound, or its VO_ResRef if it has none
// (0x59f3e6), opened as a stream (0x5d95e0). A line lasts its Delay, or
// else as long as its voice or its cut-scene's animations, whichever is
// longer, or with neither 3 seconds and a twentieth of one for each of
// its letters (guessed: the program's reckoning isn't traced).
void AreaPlay::showConversation(float seconds) {
    const Conversation *c = _world->conversation();
    if (_cut && (!c || c->dialog.get() != _cut->dialog))
        endCut();
    if (!c || !_painter) {
        stopVoice();
        stopLooks();
        _dialog.reset();
        return;
    }
    if (!_dialog) {
        auto screen = std::make_unique<DialogScreen>();
        if (Error err = screen->open(*_resources, *_painter, _width, _height)) {
            log::warning("No conversation screen: %s", err.message.c_str());
            return;
        }
        _dialog = std::move(screen);
        _dialogLines = 0;
        _shot.reset();
    }
    if (c->lines != _dialogLines) {
        _dialogLines = c->lines;
        _dialog->setComputer(c->dialog->conversationType() == 1, c->dialog->computerType() == 1);
        const DialogNode &entry = c->dialog->entries()[c->entry];
        std::vector<std::string> replies;
        for (const size_t r : c->replies)
            replies.push_back(std::to_string(replies.size() + 1) + ". " + talkText(c->dialog->replies()[r].text));
        std::string text = talkText(entry.text);
        const std::string &voiceName = entry.sound.empty() ? entry.voice : entry.sound;
        const float voice = startVoice(voiceName);
        if (voice > 0)
            startLips(voiceName, c->speaker);
        if (!_cut && c->dialog->animatedCut())
            startCut(*c);
        const float cut = _cut ? cutLine(entry) : 0;
        turnInLine(c->listener, c->speaker);
        turnInLine(c->speaker, c->listener);
        startShot(c->angle, c->speaker, c->listener, entry);
        if (entry.delay != 0xffffffff)
            _lineLeft = float(entry.delay);
        else if (voice > 0 || cut > 0)
            _lineLeft = std::max(voice, cut);
        else
            _lineLeft = 3 + 0.05f * float(text.size());
        const bool choice = c->replies.size() > 1 ||
                            (c->replies.size() == 1 && !talkText(c->dialog->replies()[c->replies[0]].text).empty());
        _dialog->setLine(subtitle(text, _subtitles, voice > 0), std::move(replies));
        // A computer's screen lists its replies with its line (guessed);
        // one with none to choose waits out its line as the bars do.
        if (_dialog->computer() && choice)
            _dialog->showReplies();
        return;
    }
    // A paused line waits, its time not counted (guessed).
    if (!c->paused && !_dialog->showingReplies() && (_lineLeft -= seconds) <= 0)
        skipLine();
}

// The screen sets the line's words with Subtitles on, or when it's told
// to once (0x6a3eb0); a line whose voice files don't open tells it, but
// for two conditions not traced (0x5a4141 to 0x5a41a7). The replies are
// always shown (inferred: they're in a list of their own).
std::string subtitle(const std::string &words, bool subtitles, bool voiced) {
    return subtitles || !voiced ? words : std::string();
}

// As a line begins its speaker and listener turn to each other (0x628fc8,
// 0x6293a0): one whose orientation a script locked stays, one whose head
// looks (AreaPlay::look) turns only what it can't, by the angle past its
// appearance's head_arc_h, or 40 degrees, and one more (0x60a540,
// 0x6291a1), and the rest face the other. Only creatures turn.
void AreaPlay::turnInLine(ObjectId who, ObjectId toward) {
    const GameObject *o = _world->find(who);
    const GameObject *other = _world->find(toward);
    if (!o || !other || who == toward || o->info.kind != ObjectKind::kCreature || _world->orientationLocked(who))
        return;
    const bool player = who == controlled();
    Area::Placed *p = cutPlaced(who);
    if (!p)
        return;
    const gfx::Vec3 feet = player ? _feet : gfx::Vec3{o->info.position[0], o->info.position[1], o->info.position[2]};
    const float dx = other->info.position[0] - feet[0];
    const float dy = other->info.position[1] - feet[1];
    if (dx * dx + dy * dy <= 0)
        return;
    const float facing = player ? _facing : maths::atan2(o->info.orientation[1], o->info.orientation[0]);
    const float to = maths::atan2(dy, dx);
    // Only a head that tracks, with the other within 10 m, looks
    // (0x610be0, asked so from 0x62930a); else the body turns all the way.
    const bool looks = !_world->headLocked(who) && _area->cell("appearance", o->info.appearance, "headtrack") == "1" &&
                       dx * dx + dy * dy < 100;
    if (looks)
        _looks[who] = toward;
    else
        _looks.erase(who);
    float off = to - facing;
    while (off > 3.14159265f)
        off -= 2 * 3.14159265f;
    while (off < -3.14159265f)
        off += 2 * 3.14159265f;
    float turn = off;
    if (looks) {
        const std::string cell = _area->cell("appearance", o->info.appearance, "head_arc_h");
        const float arc = cell.empty() ? 40 : std::strtof(cell.c_str(), nullptr);
        const float past = std::abs(off) / kRadiansPerDegree - arc - 1;
        if (past <= 0)
            return;
        turn = (off < 0 ? -past : past) * kRadiansPerDegree;
    }
    const float now = facing + turn;
    _world->face(who, {maths::cos(now), maths::sin(now), 0});
    if (player) {
        _facing = now;
        placePlayer();
    } else {
        p->place = placement(feet, now - 3.14159265f / 2);
        for (Follower &f : _followers)
            if (f.id == who)
                f.facing = now;
    }
}

// A looking head's hturn_g, or the appearance's headbone, turns to the
// other's camerahook, no further than head_arc_h across and head_arc_v
// up or down, or 40 and 30 degrees (0x610be0, 0x60a540, 0x60a5f0). The
// program passes 0.25 with them, perhaps a rate; here it turns at once.
void AreaPlay::look() {
    for (auto it = _looks.begin(); it != _looks.end();) {
        Area::Placed *p = cutPlaced(it->first);
        const GameObject *o = _world->find(it->first);
        const std::optional<gfx::Vec3> at = cameraHook(it->second);
        if (!p || !p->model || !o || !at) {
            if (p)
                p->look = {};
            it = _looks.erase(it);
            continue;
        }
        const std::string bone = _area->cell("appearance", o->info.appearance, "headbone");
        const int node = p->model->model().find(bone.empty() ? "hturn_g" : bone);
        NodeTurn t;
        if (node >= 0) {
            p->model->pose(p->animation, p->animationTime >= 0 ? p->animationTime : 0);
            const gfx::Mat4 from = gfx::multiply(p->place, p->model->nodeMatrix(node));
            // Into the model's space: its axes are the placement's columns.
            const float d[3] = {(*at)[0] - from[12], (*at)[1] - from[13], (*at)[2] - from[14]};
            const float x = d[0] * p->place[0] + d[1] * p->place[1] + d[2] * p->place[2];
            const float y = d[0] * p->place[4] + d[1] * p->place[5] + d[2] * p->place[6];
            const float z = d[0] * p->place[8] + d[1] * p->place[9] + d[2] * p->place[10];
            const auto arc = [&](const char *column, float otherwise) {
                const std::string cell = _area->cell("appearance", o->info.appearance, column);
                return (cell.empty() ? otherwise : std::strtof(cell.c_str(), nullptr)) * kRadiansPerDegree;
            };
            const float across = arc("head_arc_h", 40);
            const float upDown = arc("head_arc_v", 30);
            t.node = node;
            t.yaw = std::clamp(maths::atan2(-x, y), -across, across);
            t.pitch = std::clamp(maths::atan2(z, std::sqrt(x * x + y * y)), -upDown, upDown);
        }
        p->look = t;
        ++it;
    }
}

void AreaPlay::stopLooks() {
    for (const auto &[who, toward] : _looks)
        if (Area::Placed *p = cutPlaced(who))
            p->look = {};
    _looks.clear();
}

// The camerahook of a creature, the player, a door or a placeable where
// the area places it (0x6b7a53); without one, 0.1 m above where it stands
// and a height: a creature's head_g's, if above its feet, or else its
// appearance.2da height (0x693e60, 0x695965), and a door's or
// placeable's 1.5 m (0x613460).
std::optional<gfx::Vec3> AreaPlay::cameraHook(ObjectId id) {
    Area::Placed *p = cutPlaced(id);
    const bool creature = p != nullptr;
    for (size_t i = 0; !p && i < _area->doors().size() && i < _doorIds.size(); ++i)
        if (_doorIds[i] == id)
            p = &_area->placedAt(_area->doors()[i].placed);
    for (size_t i = 0; !p && i < _area->placeables().size(); ++i)
        if (placeableId(int(i)) == id)
            p = &_area->placedAt(_area->placeables()[i].placed);
    if (!p || !p->model)
        return std::nullopt;
    const int hook = p->model->model().find("camerahook");
    if (hook >= 0) {
        const gfx::Mat4 m = gfx::multiply(p->place, p->model->nodeMatrix(hook));
        return gfx::Vec3{m[12], m[13], m[14]};
    }
    if (!creature)
        return gfx::Vec3{p->place[12], p->place[13], p->place[14] + 1.6f};
    const int head = p->model->model().find("head_g");
    float height = head >= 0 ? p->model->nodeMatrix(head)[14] : 0;
    if (height <= 0) {
        const GameObject *o = _world->find(id);
        const std::string cell = o ? _area->cell("appearance", o->info.appearance, "height") : std::string();
        height = cell.empty() ? 0 : std::strtof(cell.c_str(), nullptr);
    }
    return gfx::Vec3{p->place[12], p->place[13], p->place[14] + 0.1f + height};
}

// As a line begins: 5 keeps the last line's shot, of its speaker and
// listener (0x628f77), and 3 after a 3 keeps it too (0x6b75e0); 6 and a
// cut-scene's 4 have their own. A computer's screen takes no shot, only
// a placed camera (0x62a889). Angle 1 pulls back by the speaker's
// animation's cu_pb_range, by its number less 10000, Talk_Normal's if
// the line gives it none (0x6297b6).
void AreaPlay::startShot(uint32_t angle, ObjectId speaker, ObjectId listener, const DialogNode &node) {
    if (_dialog && _dialog->computer()) {
        _shot.reset();
        return;
    }
    if (angle == 5 || (angle == 3 && _shot && _shot->angle == 3))
        return;
    if (angle > 4 || (angle == 4 && _cut && _cut->camera.animation >= 0)) {
        _shot.reset();
        return;
    }
    Shot shot;
    shot.angle = angle;
    shot.speaker = speaker;
    shot.listener = listener;
    shot.eye = _camera.eye;
    shot.camHeight = node.camHeightOffset;
    shot.targetHeight = node.tarHeightOffset;
    if (angle == 1) {
        int number = 10038;
        for (const DialogAnimation &a : node.animations)
            if (_world->participant(a.participant) == speaker)
                number = a.animation;
        const std::string range = _area->cell("dialoganimations", number - 10000, "cu_pb_range");
        const float value = range.empty() ? 0 : std::strtof(range.c_str(), nullptr);
        shot.pullBack = std::abs(value) < 0.001f ? 0 : value;
    }
    // Placed once, then its sight lines tried from the eye: a 3's to where
    // it looks and to both hooks, or only the first when the conversation
    // has OldHitCheck, and the others' to the speaker's. One blocked, and
    // the shot is placed as a 1 without its pull back (0x6b7b16 to
    // 0x6b7c88, read at 0x6b63f8 and 0x6b67ff).
    const std::optional<gfx::Vec3> s = cameraHook(speaker);
    const std::optional<gfx::Vec3> l = cameraHook(listener);
    if ((angle == 2 || angle == 3) && s && l) {
        const gfx::Vec3 eye = dialogShot(angle, *s, *l, shot.eye, shot.camHeight, shot.targetHeight, shot.pullBack).eye;
        const auto blocked = [&](const gfx::Vec3 &to) { return _area->sightBlocked(eye, to); };
        if (angle == 3) {
            const gfx::Vec3 middle{((*s)[0] + (*l)[0]) / 2, ((*s)[1] + (*l)[1]) / 2, ((*s)[2] + (*l)[2]) / 2};
            const Conversation *c = _world->conversation();
            shot.blocked = blocked(middle) || (!(c && c->dialog->oldHitCheck()) && (blocked(*s) || blocked(*l)));
        } else {
            shot.blocked = blocked(*s);
        }
    }
    _shot = shot;
}

// CameraAngle 6 looks through the placed camera its CameraID names
// (dlg.md), 4 through an animated cut-scene's camera hook, and the others
// take the line's shot between its speaker and listener.
void AreaPlay::lineCamera() {
    _lineViewAngle.reset();
    const Conversation *c = _world && _dialog ? _world->conversation() : nullptr;
    if (!c)
        return;
    const DialogNode &entry = c->dialog->entries()[c->entry];
    // The hook looks down its -z (inferred: so turned, the opening's
    // looks at the player's bunk); the model stands at the area's origin.
    if (entry.cameraAngle == 4 && _cut && _cut->camera.animation >= 0 && _cut->hook >= 0 && !_dialog->computer()) {
        const gfx::Mat4 m = _cut->camera.model->nodeMatrix(_cut->hook);
        const float r = std::sqrt(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
        if (r > 0)
            _camera = {{m[12], m[13], m[14]}, {-m[8] / r, -m[9] / r, -m[10] / r}};
        return;
    }
    if (entry.cameraAngle != 6) {
        if (!_shot)
            return;
        const std::optional<gfx::Vec3> speaker = cameraHook(_shot->speaker);
        const std::optional<gfx::Vec3> listener = cameraHook(_shot->listener);
        if (speaker && listener)
            _camera = dialogShot(_shot->blocked ? 1 : _shot->angle, *speaker, *listener, _shot->eye, _shot->camHeight,
                                 _shot->targetHeight, _shot->blocked ? 0 : _shot->pullBack);
        return;
    }
    for (const PlacedCamera &p : _placedCameras)
        if (p.id == entry.cameraID) {
            _camera = placedView(p);
            _lineViewAngle = p.viewAngle;
            return;
        }
}

float AreaPlay::startVoice(const std::string &resref) {
    stopVoice();
    if (resref.empty())
        return 0;
    const std::optional<std::filesystem::path> file = _resources->streamFile(kotor::Resources::Stream::kVoice, resref);
    if (!file)
        return 0;
    std::ifstream in(*file, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    auto sound = std::make_shared<audio::Sound>();
    if (bytes.empty() || decodeGameSound(bytes, *sound) || sound->rate <= 0)
        return 0;
    const float length = float(sound->frames()) / float(sound->rate);
    if (_mixer)
        _voice = _mixer->play(std::move(sound), audio::SoundType::kSpeech);
    _voices.push_back({fs::toLower(resref), length});
    return length;
}

void AreaPlay::stopVoice() {
    if (_mixer && _voice)
        _mixer->stop(_voice);
    _voice = 0;
    if (_lipsPlaced != SIZE_MAX && _area)
        _area->placedAt(_lipsPlaced).talk = nullptr;
    _lipsPlaced = SIZE_MAX;
}

// The program asks the creature's models to play "talk" with the LIP
// (0x696140); the shapes are that animation's frames (formats/lip.md). A
// head without one takes its body's, which has the same face's nodes
// (inferred: of the heads, only six of the party's have one).
void AreaPlay::startLips(const std::string &resref, ObjectId speaker) {
    const auto at =
        std::find_if(_creatureIds.begin(), _creatureIds.end(), [&](const auto &c) { return c.first == speaker; });
    std::vector<uint8_t> bytes;
    if (at == _creatureIds.end() || _resources->read(resref, resourceTypeOf("lip"), bytes) ||
        _lips.read(bytes.data(), bytes.size()))
        return;
    Area::Placed &p = _area->placedAt(at->second);
    for (SceneModel *m : {p.head, p.model}) {
        const int talk = m ? m->findAnimation("talk") : -1;
        if (talk >= 0) {
            p.talk = m->animations()[size_t(talk)].animation;
            p.mouth = _lips.at(0);
            if (!_voices.empty()) {
                _voices.back().lipKeys = _lips.keys().size();
                _voices.back().talkFrom = m->animations()[size_t(talk)].owner->name();
            }
            _lipsPlaced = at->second;
            _lipsTime = 0;
            return;
        }
    }
}

void AreaPlay::rest(Area::Placed &p, int animation) {
    p.animation = animation;
    p.animationTime = 0;
}

// The participant's own model, the player's, a follower's or one of the
// area's creatures'; nullptr for any other.
Area::Placed *AreaPlay::cutPlaced(ObjectId id) {
    if (_world && id == controlled())
        return &_player[0];
    for (size_t i = 0; i < _followers.size(); ++i)
        if (_followers[i].id == id)
            return &_player[1 + i];
    const auto at =
        std::find_if(_creatureIds.begin(), _creatureIds.end(), [&](const auto &c) { return c.first == id; });
    return at == _creatureIds.end() ? nullptr : &_area->placedAt(at->second);
}

// The camera model's hook carries the camera (0x639cf4), and a stunt's
// participant plays the stunt model's animations on its own model, by
// its nodes' names: the stunts are skeletons of the bodies' supermodels,
// not drawn, that key cutscenedummy where the body stands in the area
// (inferred). So the body is placed at the area's origin while the
// cut-scene runs.
void AreaPlay::startCut(const Conversation &c) {
    _cut = Cut();
    _cut->dialog = c.dialog.get();
    if (SceneModel *camera = _area->model(c.dialog->cameraModel())) {
        _cut->camera.model = camera;
        _cut->hook = camera->model().find("camerahook");
    }
    for (const DialogStunt &s : c.dialog->stunts()) {
        CutStunt stunt;
        stunt.participant = s.participant;
        stunt.id = _world->participant(s.participant);
        stunt.play.model = _area->model(s.model);
        Area::Placed *p = cutPlaced(stunt.id);
        if (!p || !p->model || !stunt.play.model)
            continue;
        stunt.body = p->model;
        stunt.place = p->place;
        stunt.body->lend(*stunt.play.model);
        _cut->stunts.push_back(std::move(stunt));
    }
}

// The line's CameraAnimation, and its participants' animations on the
// stunts, each named as the program names them; the longest's length, or
// 0 if none plays.
float AreaPlay::cutLine(const DialogNode &entry) {
    float length = 0;
    const auto start = [&](CutPlay &play, SceneModel *on, int number) {
        const int index = on ? on->findAnimation(cutAnimation(number)) : -1;
        if (index < 0)
            return;
        play.animation = index;
        play.time = 0;
        length = std::max(length, on->animations()[size_t(index)].animation->length);
    };
    _cut->camera.animation = -1;
    if (entry.cameraAngle == 4)
        start(_cut->camera, _cut->camera.model, entry.cameraAnimation);
    for (const DialogAnimation &a : entry.animations)
        for (CutStunt &s : _cut->stunts)
            if (text::equalsIgnoreCase(s.participant, a.participant))
                start(s.play, s.body, a.animation);
    return length;
}

// Each plays once and holds its last frame (guessed).
void AreaPlay::playCut(float seconds) {
    if (!_cut)
        return;
    const auto at = [](CutPlay &play, const SceneModel &on, float seconds) {
        play.time += seconds;
        const float length = on.animations()[size_t(play.animation)].animation->length;
        return std::max(0.0f, std::min(play.time, length - 0.001f));
    };
    if (_cut->camera.animation >= 0)
        _cut->camera.model->pose(_cut->camera.animation, at(_cut->camera, *_cut->camera.model, seconds));
    for (CutStunt &s : _cut->stunts) {
        Area::Placed *p = cutPlaced(s.id);
        if (!p || p->model != s.body || s.play.animation < 0)
            continue;
        p->place = gfx::identity();
        p->animation = s.play.animation;
        p->animationTime = at(s.play, *s.body, seconds);
    }
}

void AreaPlay::endCut() {
    for (CutStunt &s : _cut->stunts) {
        s.body->unlend(*s.play.model);
        if (Area::Placed *p = cutPlaced(s.id); p && p->model == s.body) {
            p->place = s.place;
            p->animation = s.body->findAnimation("pause1");
            p->animationTime = -1;
        }
    }
    _cut.reset();
    placePlayer();
}

void AreaPlay::moveLips(float seconds) {
    if (_lipsPlaced == SIZE_MAX)
        return;
    _lipsTime += seconds;
    _area->placedAt(_lipsPlaced).mouth = _lips.at(_lipsTime);
}

std::vector<AreaPlay::Voice> AreaPlay::takeVoices() {
    return std::exchange(_voices, {});
}

// One reply with no words goes on by itself, as the opening's silent
// lines need; none ends the conversation (guessed).
void AreaPlay::skipLine() {
    const Conversation *c = _world ? _world->conversation() : nullptr;
    if (!c || !_dialog || _dialog->showingReplies() || c->paused)
        return;
    // The voice stops with its line (guessed).
    stopVoice();
    if (c->replies.empty())
        _world->endConversation();
    else if (c->replies.size() == 1 && talkText(c->dialog->replies()[c->replies[0]].text).empty())
        _world->chooseReply(0);
    else {
        // The player says the replies, to the line's speaker.
        _dialog->showReplies();
        turnInLine(c->speaker, c->with);
        turnInLine(c->with, c->speaker);
        startShot(c->replyAngle, c->with, c->speaker, c->dialog->replies()[c->replies[0]]);
    }
}

// Each feedback's string, its <CUSTOM0> the item's or the member's name:
// 1449 for an item gained, 1450 lost, 1425 a member joined (0x5f9010's
// cases for 50, 51 and 38).
void AreaPlay::showFeedback() {
    for (const World::Feedback &f : _world->takeFeedback()) {
        const uint32_t strRef = f.kind == 50 ? 1449 : f.kind == 51 ? 1450 : f.kind == 38 ? 1425 : 0;
        if (!strRef || !_talk || strRef >= _talk->size())
            continue;
        std::string name;
        if (f.kind == 38) {
            GFF utc;
            std::vector<uint8_t> bytes;
            const GameObject *member = _world->find(f.member);
            if (member && _resources && !_resources->read(member->info.blueprint, resourceTypeOf("utc"), bytes) &&
                !utc.read(bytes))
                name = talkText(utc.root().getLocString("FirstName"));
            if (name.empty() && member)
                name = member->info.tag;
        } else {
            name = itemRow(f.item).name;
        }
        std::string text(_talk->entry(strRef).text);
        if (const size_t at = text.find("<CUSTOM0>"); at != std::string::npos)
            text.replace(at, 9, name);
        _messages.push_back(std::move(text));
    }
}

std::vector<std::string> AreaPlay::takeFilms() {
    return _world ? _world->takeFilms() : std::vector<std::string>{};
}

// The leader's place in the map's pixels and the way they face, as the
// map's pixels turn it; none off the map.
std::optional<std::array<float, 2>> AreaPlay::leaderOnMap(float &facing) const {
    facing = 0;
    if (!_map || !_map->pixel(_feet[0], _feet[1]))
        return std::nullopt;
    const std::array<float, 2> from = _map->place(_feet[0], _feet[1]);
    const std::array<float, 2> to = _map->place(_feet[0] + maths::cos(_facing), _feet[1] + maths::sin(_facing));
    facing = maths::atan2(to[0] - from[0], from[1] - to[1]);
    return from;
}

// The notes of the area's waypoints that have them, in the GIT's order.
bool AreaPlay::openMenu(MenuPage page) {
    if (!_painter || !_resources || !_area)
        return false;
    MapView view;
    view.picture = "lbl_map" + _area->area();
    view.areaName = _area->name();
    view.leader = leaderOnMap(view.facing);
    for (const Area::Waypoint &w : _area->waypoints())
        if (!w.mapNote.empty() && _map && _map->pixel(w.position[0], w.position[1]))
            view.notes.push_back({w.mapNote, _map->place(w.position[0], w.position[1])});
    InventoryView inventory;
    inventory.portrait = _leaderPortrait;
    for (const std::string &resref : this->inventory())
        inventory.items.push_back(itemRow(resref));
    auto menu = std::make_unique<InGameMenu>();
    if (Error err = menu->open(*_resources, *_painter, std::move(view), std::move(inventory), equipmentView(), page,
                               _width, _height)) {
        log::warning("the menus can't be shown: %s", err.message.c_str());
        return false;
    }
    MessagesView messages;
    messages.feedback = _messages;
    if (_talk && 42143 < _talk->size()) {
        messages.showFeedback = std::string(_talk->entry(42142).text);
        messages.showDialog = std::string(_talk->entry(42143).text);
    }
    menu->setMessages(std::move(messages));
    menu->setJournal(journalView());
    _menu = std::move(menu);
    return true;
}

// Each quest met, named as global.jrl names it, at the entry its state
// names; an entry that's an end finishes it. A quest the journal lacks,
// or a state it has no entry for, is shown by its tag with no text
// (guessed).
JournalView AreaPlay::journalView() {
    if (!_journalRead) {
        _journalRead = true;
        std::vector<uint8_t> bytes;
        GFF gff;
        if (_resources->read("global", resourceTypeOf("jrl"), bytes) || gff.read(bytes) || _journal.read(gff))
            log::warning("the journal's quests can't be read");
    }
    JournalView view;
    if (_talk && 32178 < _talk->size()) {
        view.active = std::string(_talk->entry(32178).text);
        view.completed = std::string(_talk->entry(32177).text);
        for (size_t i = 0; i < view.sorts.size(); ++i)
            view.sorts[i] = std::string(_talk->entry(uint32_t(32173 + i)).text);
    }
    if (!_world)
        return view;
    for (const std::string &tag : _world->journalOrder()) {
        JournalView::Quest q;
        q.name = tag;
        if (const JournalQuest *quest = _journal.find(tag)) {
            q.name = talkText(quest->name);
            q.priority = quest->priority;
            q.planet = quest->planetID;
            if (const JournalEntry *e = quest->entry(_world->journalState(tag))) {
                q.text = talkText(e->text);
                q.finished = e->end;
            }
        }
        view.quests.push_back(std::move(q));
    }
    return view;
}

namespace {

// A humanoid's name first, then any other model's (inferred: the program
// picks by the model, and each model has the one for its kind).
int scriptAnimationOf(const SceneModel &model, int number) {
    const ScriptAnimation *a = scriptAnimation(number);
    if (!a)
        return -1;
    const int humanoid = model.findAnimation(a->humanoid);
    return humanoid >= 0 || !a->creature ? humanoid : model.findAnimation(a->creature);
}

} // namespace

// Only the area's own creatures, not the party, as they move by their own
// rules.
float AreaPlay::animationLength(ObjectId object, int number) {
    for (const auto &[id, placed] : _creatureIds) {
        const Area::Placed &p = _area->placed()[placed];
        if (id != object || !p.model)
            continue;
        const int index = scriptAnimationOf(*p.model, number);
        return index >= 0 ? p.model->animations()[size_t(index)].animation->length : -1;
    }
    return -1;
}

// A creature a script turned stands where the world has it, facing the
// world's way, as the area faces them at first.
void AreaPlay::showAnimations() {
    for (const ObjectId turned : _world->takeTurned()) {
        const auto at =
            std::find_if(_creatureIds.begin(), _creatureIds.end(), [&](const auto &id) { return id.first == turned; });
        if (const GameObject *o = _world->find(turned); o && at != _creatureIds.end())
            _area->placedAt(at->second).place = placement(
                o->info.position, maths::atan2(o->info.orientation[1], o->info.orientation[0]) - 3.14159265f / 2);
    }
    for (const World::AnimationPlay &play : _world->takeAnimations()) {
        if (const char *name = placeableAnimation(play.number)) {
            for (size_t i = 0; i < _area->placeables().size(); ++i)
                if (placeableId(int(i)) == play.object)
                    _area->playPlaceable(int(i), name);
            continue;
        }
        const auto at = std::find_if(_creatureIds.begin(), _creatureIds.end(),
                                     [&](const auto &c) { return c.first == play.object; });
        if (at == _creatureIds.end())
            continue;
        Area::Placed &p = _area->placedAt(at->second);
        const int index = play.number >= 0 && p.model ? scriptAnimationOf(*p.model, play.number) : -1;
        if (index < 0) {
            if (_scriptPlays.erase(play.object) && p.model) {
                p.animation = p.model->findAnimation("pause1");
                p.animationTime = -1;
            }
            continue;
        }
        ScriptPlay &s = _scriptPlays[play.object];
        // The same loop again goes on where it was, as the welders' do.
        if (s.animation != index || s.once)
            s.time = 0;
        s = {at->second, index, s.time, play.speed, play.seconds, !loopingAnimation(play.number)};
        p.animation = index;
        p.animationTime = s.time;
    }
}

// At its creaturespeed.2da row's walk or run rate, playing `walk` or `run`,
// else a beast's or droid's `cwalk` or `crun` (inferred, as the
// animations' rows are named). It gives up after a forced move's timeout,
// else twice the time the way should take and a second more (guessed, as
// the player does).
void AreaPlay::startWalks() {
    for (const World::MoveOrder &m : _world->takeMoves()) {
        const auto at =
            std::find_if(_creatureIds.begin(), _creatureIds.end(), [&](const auto &c) { return c.first == m.object; });
        const GameObject *o = _world->find(m.object);
        if (m.stop || at == _creatureIds.end() || !o) {
            if (const auto w = _walkers.find(m.object); w != _walkers.end()) {
                Area::Placed &p = _area->placedAt(w->second.placed);
                p.animation = p.model ? p.model->findAnimation("pause1") : -1;
                p.animationTime = -1;
                _walkers.erase(w);
            }
            if (!m.stop)
                _world->arrived(m.object);
            continue;
        }
        Walker w;
        w.placed = at->second;
        w.feet = o->info.position;
        const float height = w.feet[2];
        w.route =
            _paths.plan({w.feet[0], w.feet[1]}, {m.to[0], m.to[1]},
                        [&](const PathPoints::Place &a, const PathPoints::Place &b) { return clearWay(a, b, height); });
        if (w.route.empty())
            w.route = {{m.to[0], m.to[1]}};
        w.range = m.range;
        w.speed = moveRate(o->info.walkRate, o->info.appearance, m.run);
        const Area::Placed &p = _area->placed()[w.placed];
        if (p.model) {
            w.animation = p.model->findAnimation(m.run ? "run" : "walk");
            if (w.animation < 0)
                w.animation = p.model->findAnimation(m.run ? "crun" : "cwalk");
        }
        float length = 0;
        PathPoints::Place from{w.feet[0], w.feet[1]};
        for (const PathPoints::Place &p : w.route) {
            length += std::sqrt((p[0] - from[0]) * (p[0] - from[0]) + (p[1] - from[1]) * (p[1] - from[1]));
            from = p;
        }
        w.left = m.timeout >= 0 ? m.timeout : 2 * length / std::max(w.speed, 0.1f) + 1;
        _scriptPlays.erase(m.object);
        _walkers[m.object] = w;
    }
}

// A creature's rate in metres a second: its creaturespeed.2da row, or for
// row 7 the row its appearance's MOVERATE names (0x5a5100), whose names
// are written in either case.
float AreaPlay::moveRate(int walkRate, int appearance, bool run) {
    const char *column = run ? "runrate" : "walkrate";
    int row = walkRate;
    if (row == 7 && appearance >= 0) {
        const std::string name = _area->cell("appearance", appearance, "moverate");
        // Up to the first row without one, past the table's last.
        for (int64_t i = 0; !name.empty(); ++i) {
            const std::string other = _area->cell("creaturespeed", i, "2daname");
            if (other.empty())
                break;
            if (other.size() == name.size() && std::equal(other.begin(), other.end(), name.begin(), [](char a, char b) {
                    return std::tolower(uint8_t(a)) == std::tolower(uint8_t(b));
                })) {
                row = int(i);
                break;
            }
        }
    }
    return number(_area->cell("creaturespeed", row, column), run ? 5.4f : 1.7f);
}

void AreaPlay::walkCreatures(float seconds) {
    for (auto it = _walkers.begin(); it != _walkers.end();) {
        Walker &w = it->second;
        Area::Placed &p = _area->placedAt(w.placed);
        float dx = w.route.front()[0] - w.feet[0];
        float dy = w.route.front()[1] - w.feet[1];
        float away = std::sqrt(dx * dx + dy * dy);
        // Past each point on the way once at it; the range only at the end.
        while (w.route.size() > 1 && away < 0.1f) {
            w.route.erase(w.route.begin());
            dx = w.route.front()[0] - w.feet[0];
            dy = w.route.front()[1] - w.feet[1];
            away = std::sqrt(dx * dx + dy * dy);
        }
        const float range = w.route.size() == 1 ? w.range : 0;
        w.left -= seconds;
        // A centimetre over, as a step to the range's edge can leave it.
        if (away <= range + 0.01f || w.left <= 0 || w.speed <= 0 ||
            !stepOn(w.feet, dx, dy, std::min(away - range, w.speed * seconds))) {
            p.animation = p.model ? p.model->findAnimation("pause1") : -1;
            p.animationTime = -1;
            const ObjectId id = it->first;
            it = _walkers.erase(it);
            _world->arrived(id);
            continue;
        }
        w.time += seconds;
        p.animation = w.animation;
        p.animationTime = w.time;
        p.place = placement(w.feet, maths::atan2(dy, dx) - 3.14159265f / 2);
        p.lighting = _area->lightingAt({w.feet[0], w.feet[1], w.feet[2] + 1});
        _world->face(it->first, {dx, dy, 0});
        _world->moveTo(it->first, w.feet);
        ++it;
    }
}

std::vector<std::pair<std::string, gfx::Vec3>> AreaPlay::walkers() const {
    std::vector<std::pair<std::string, gfx::Vec3>> out;
    for (const auto &[id, w] : _walkers)
        if (const GameObject *o = _world ? _world->find(id) : nullptr)
            out.emplace_back(o->info.tag, w.feet);
    return out;
}

std::vector<std::pair<std::string, std::string>> AreaPlay::scriptAnimations() const {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto &[id, s] : _scriptPlays)
        if (const Area::Placed &p = _area->placed()[s.placed]; p.model && _world && _world->find(id))
            out.emplace_back(_world->find(id)->info.tag, p.model->animations()[size_t(s.animation)].animation->name);
    return out;
}

// A fire-and-forget one holds its last frame until its time is up.
void AreaPlay::playAnimations(float seconds) {
    for (auto it = _scriptPlays.begin(); it != _scriptPlays.end();) {
        ScriptPlay &s = it->second;
        Area::Placed &p = _area->placedAt(s.placed);
        s.time += seconds * s.speed;
        const float length = p.model ? p.model->animations()[size_t(s.animation)].animation->length : 0;
        p.animationTime = s.once ? std::min(s.time, length) : s.time;
        if (s.left >= 0 && (s.left -= seconds) <= 0) {
            p.animation = p.model ? p.model->findAnimation("pause1") : -1;
            p.animationTime = -1;
            it = _scriptPlays.erase(it);
            continue;
        }
        ++it;
    }
}

// The world's door, by its index among the area's, as they're matched.
void AreaPlay::showDoorChanges() {
    using Kind = World::DoorChange::Kind;
    for (const World::DoorChange &change : _world->takeDoorChanges()) {
        const auto at = std::find(_doorIds.begin(), _doorIds.end(), change.door);
        if (at == _doorIds.end())
            continue;
        const int door = int(at - _doorIds.begin());
        if (change.kind == Kind::kOpen)
            _area->openDoor(door, true);
        else if (change.kind == Kind::kClose)
            _area->closeDoor(door);
        else
            _area->setLocked(door, change.kind == Kind::kLock);
    }
}

EquipmentView AreaPlay::equipmentView() const {
    EquipmentView view;
    view.portrait = _leaderPortrait;
    for (const std::string &resref : inventory())
        view.items.push_back(itemRow(resref));
    if (_world)
        for (const auto &[slot, resref] : _world->equipped())
            view.worn[slot] = itemRow(resref);
    for (const EquipmentSlot &s : equipmentSlots())
        if (_talk && s.name < _talk->size())
            view.names[s.slot] = std::string(_talk->entry(s.name).text);
    return view;
}

void AreaPlay::equip() {
    if (!_menu || !_world)
        return;
    if (const auto asked = _menu->equipping(); asked && _world->equip(asked->first, asked->second)) {
        _menu->setEquipment(equipmentView());
        dress();
    }
}

// Body armour, whose base item's modeltype is 1, dresses the player by
// its BodyVariation and TextureVar, as the program keeps those for such
// an item alone (0x55cb12); else the appearance's first, A and 01
// (inferred).
void AreaPlay::dress() {
    if (_playerAppearance < 0 || !_area)
        return;
    int body = 1;
    int texture = 1;
    GFF uti;
    std::vector<uint8_t> bytes;
    const auto worn = _world ? _world->equipped().find(1) : std::map<int, std::string>::const_iterator{};
    if (_world && worn != _world->equipped().end() && _resources &&
        !_resources->read(worn->second, resourceTypeOf("uti"), bytes) && !uti.read(bytes) &&
        number(_area->cell("baseitems", uti.root().getInt("BaseItem", -1), "modeltype"), 0) == 1) {
        body = int(uti.root().getInt("BodyVariation", 1));
        texture = int(uti.root().getInt("TextureVar", 1));
    }
    // The player's model, played or following.
    Follower *f = nullptr;
    for (size_t i = 0; _world && controlled() != _world->player() && i < _followers.size(); ++i)
        if (_followers[i].id == _world->player())
            f = &_followers[i];
    if (_world && controlled() != _world->player() && !f)
        return;
    Area::Placed &p = f ? _player[1 + size_t(f - _followers.data())] : _player[0];
    int &rest = f ? f->rest : _rest;
    int &run = f ? f->run : _run;
    const bool running = run >= 0 && p.animation == run;
    const float time = p.animationTime;
    Area::Placed dressed =
        _area->creature(_playerAppearance, body, texture, f ? f->feet : _feet, f ? f->facing : _facing);
    if (!dressed.model)
        return;
    p = std::move(dressed);
    rest = p.model->findAnimation("pause1");
    run = p.model->findAnimation("run");
    p.animation = running ? run : rest;
    p.animationTime = time;
    if (!f)
        placePlayer();
}

std::optional<World::Kept> AreaPlay::kept() const {
    if (!_world)
        return std::nullopt;
    World::Kept k = _world->kept();
    if (_tutorials)
        k.tutorialsShown = _tutorials->shownRows();
    k.modules = _modules;
    if (_keepsModule)
        k.modules[_module] = _world->moduleState();
    return k;
}

// The first waiting that will show, once none is up (inferred: 0x627c50
// gives way to one already up, which isn't traced).
void AreaPlay::showTutorials() {
    if (!_tutorials) {
        _tutorialsWaiting.clear();
        return;
    }
    while (!_tutorials->isOpen() && !_tutorialsWaiting.empty()) {
        const int row = _tutorialsWaiting.front();
        _tutorialsWaiting.erase(_tutorialsWaiting.begin());
        _tutorials->show(row);
    }
}

// The world's placeable at the area's one's place, as doors are matched (inferred).
ObjectId AreaPlay::placeableId(int placeable) const {
    if (!_world || placeable < 0 || size_t(placeable) >= _area->placeables().size())
        return kInvalidObject;
    const Area::Placeable &p = _area->placeables()[size_t(placeable)];
    for (const auto &o : _world->objects())
        if (o->info.kind == ObjectKind::kPlaceable && o->info.position == p.position && o->info.tag == p.tag)
            return o->info.id;
    return kInvalidObject;
}

// One with an inventory opens its screen, with OnOpen run as it opens;
// any other runs its OnUsed (guessed: the program's using isn't traced).
void AreaPlay::use(int placeable) {
    GameObject *o = _world ? _world->find(placeableId(placeable)) : nullptr;
    if (!o)
        return;
    if (!o->info.hasInventory) {
        _world->runScript(o->info.script("OnUsed"), o->info.id, controlled());
        return;
    }
    o->openedBy = controlled();
    _world->runScript(o->info.script("OnOpen"), o->info.id, controlled());
    // Opened before its screen shows (0x5871b0).
    _area->playPlaceable(placeable, "open");
    _containerPlaceable = placeable;
    if (!_painter || !_resources)
        return;
    std::vector<ContainerItem> items;
    for (const std::string &resref : o->info.items)
        items.push_back(itemRow(resref));
    GFF utp;
    std::vector<uint8_t> bytes;
    std::string title;
    if (!_resources->read(o->info.blueprint, resourceTypeOf("utp"), bytes) && !utp.read(bytes))
        title = talkText(utp.root().getLocString("LocName"));
    auto screen = std::make_unique<ContainerScreen>();
    if (Error err = screen->open(*_resources, *_painter, title, std::move(items), _width, _height)) {
        log::warning("No container screen: %s", err.message.c_str());
        return;
    }
    _container = std::move(screen);
    _containerId = o->info.id;
}

// Its name from its UTI, its icon by its base item's baseitems.2da row.
ContainerItem AreaPlay::itemRow(const std::string &resref) const {
    ContainerItem item;
    item.name = resref;
    GFF uti;
    std::vector<uint8_t> bytes;
    if (!_resources || _resources->read(resref, resourceTypeOf("uti"), bytes) || uti.read(bytes))
        return item;
    const GFFStruct &u = uti.root();
    if (const std::string name = talkText(u.getLocString("LocalizedName")); !name.empty())
        item.name = name;
    // Identified or not, the identified description first (guessed: the
    // party's items here are all unidentified, but described in the game).
    item.description = talkText(u.getLocString("DescIdentified"));
    if (item.description.empty())
        item.description = talkText(u.getLocString("Description"));
    item.slots = _area->cell("baseitems", u.getInt("BaseItem", -1), "equipableslots");
    const int64_t base = u.getInt("BaseItem", -1);
    item.icon = itemIcon(_area->cell("baseitems", base, "itemclass"),
                         int(number(_area->cell("baseitems", base, "modeltype"), 0)),
                         number(_area->cell("baseitems", base, "genderspecific"), 0) != 0,
                         int(u.getInt("ModelVariation", 1)), int(u.getInt("TextureVar", 1)));
    return item;
}

// Taken, the items go to the party's and the container runs OnInvDisturbed;
// either way it runs OnClosed (guessed).
void AreaPlay::closeContainer(bool take) {
    _container.reset();
    // The screen shut closes it (0x4face0).
    _area->playPlaceable(_containerPlaceable, "close");
    _containerPlaceable = -1;
    if (!_world)
        return;
    if (take)
        _world->takeItems(_containerId);
    if (GameObject *o = _world->find(_containerId))
        _world->runScript(o->info.script("OnClosed"), o->info.id, controlled());
    _containerId = kInvalidObject;
}

void AreaPlay::draw() {
    if (!_area || !_view)
        return;
    // VIEWANGLE taken as the height's angle (guessed).
    const float fov = _lineViewAngle.value_or(_area->cameraStyle().viewAngle) * kRadiansPerDegree;
    const gfx::Mat4 viewProj =
        gfx::multiply(gfx::perspective(fov, float(_width) / float(std::max(1, _height)), 0.1f, 2000.0f),
                      gfx::lookAlong(_camera.eye, _camera.forward, {0, 0, 1}));
    _view->draw(*_area, viewProj, _camera.eye, _camera.forward, _time, AreaViewOptions{}, _player);
}

} // namespace reluva::odyssey
