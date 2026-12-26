// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The .inf's settings made into machines (0x1638d).

#include "common/text.h"
#include "engines/jedi/world/machinery.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <string_view>

namespace reluva::jedi {

namespace {

constexpr double kTicksPerSecond = 145.65; // not quite the clock's rate
constexpr double kAngleOfDegree = 45.5111;

// How long an elevator waits at a stop that doesn't say: 4 seconds.
constexpr int kUsualDelay = 0x246;

constexpr const char *kCeilingSounds[] = {"door2-1.voc", "door2-2.voc", "door2-3.voc"};
constexpr const char *kFloorSounds[] = {"elev2-1.voc", "elev2-2.voc", "elev2-3.voc"};
constexpr const char *kDoorSound = "door.voc";
constexpr const char *kSwitchSound = "switch3.voc";

// Whom the machines a level has ready-made are for.
constexpr uint32_t kAnyoneSmart = SceneObject::kPlayer | SceneObject::kSmart;

double toNumber(const std::string &word) {
    float value = 0;
    LineScan(word).number(value);
    return value;
}

int toWholeNumber(const std::string &word) {
    int value = 0;
    LineScan(word).number(value);
    return value;
}

int toAngle(const std::string &word) {
    return int16_t(int(toNumber(word) * kAngleOfDegree));
}

Fixed toFixed(const std::string &word) {
    Fixed value = 0;
    LineScan(word).exact(value);
    return value;
}

bool startsNumber(const std::string &word) {
    return !word.empty() && ((word[0] >= '0' && word[0] <= '9') || word[0] == '-');
}

bool startsDigit(const std::string &word) {
    return startsNumber(word) && word[0] != '-';
}

std::string soundOf(const std::string &word) {
    return startsDigit(word) ? "" : word;
}

// A mask of events or of entities, `*` for all. The player's bit is the highest, so a whole mask may not fit an int.
uint32_t toMask(const std::string &word) {
    if (!word.empty() && word[0] == '*')
        return 0xffffffff;
    int64_t mask = 0;
    std::from_chars(word.data(), word.data() + word.size(), mask);
    return uint32_t(mask);
}

struct Word {
    std::string_view word;
    MachineMessage message;
};

constexpr Word kMessages[] = {
    {"NEXT_STOP", MachineMessage::kNextStop},   {"PREV_STOP", MachineMessage::kPreviousStop},
    {"GOTO_STOP", MachineMessage::kGoToStop},   {"MASTER_ON", MachineMessage::kMasterOn},
    {"MASTER_OFF", MachineMessage::kMasterOff}, {"DONE", MachineMessage::kDone},
    {"SET_BITS", MachineMessage::kSetBits},     {"CLEAR_BITS", MachineMessage::kClearBits},
    {"COMPLETE", MachineMessage::kComplete},    {"LIGHTS", MachineMessage::kLights},
    {"WAKEUP", MachineMessage::kWakeUp},
};

MachineMessage messageOf(const std::string &word) {
    const auto found = std::ranges::find(kMessages, word, &Word::word);
    return found == std::end(kMessages) ? MachineMessage::kTrigger : found->message;
}

} // namespace

/** Reads a script's settings into a Machinery. */
struct Machinery::Builder {
    explicit Builder(Machinery &to) : machinery(to) {}

    void item(const LevelScript::Item &item);
    void elevator(int sector, const LevelScript::Part &part);
    void setElevator(Elevator &elevator, Link &link, const Setting &setting);
    void addNote(Elevator &elevator, const Setting &setting) const;
    void addMachineStop(Elevator &elevator, const Setting &setting);
    void trigger(const WallPlace &wall, const LevelScript::Part &part);
    void setTrigger(Trigger &trigger, Link &link, const Setting &setting) const;
    void chute(int sector, const LevelScript::Part &part);

    /** The first sector with a name; -1 for none. */
    int sectorNamed(const std::string &name) const;
    /** NAME or NAME(wall); the mission itself for any other. */
    Target target(const std::string &word) const;
    /** An elevator's stop, by the number a setting starts with; null for none. */
    static Stop *stopOf(Elevator &elevator, const std::string &word);

    Machinery &machinery;
};

void Machinery::build(const LevelScript &script) {
    // Those a level's own flags ask for come before the script's, and before
    // there's anything in the level to keep them from shutting.
    for (size_t i = 0; i < _scene.sectors.size(); ++i) {
        SceneSector &sector = _scene.sectors[i];
        const int flags = sector.flags[0];
        std::vector<int> objects = std::exchange(sector.objects, {});
        if (flags & Level::kSectorDoor) {
            addSpecial("DOOR", int(i));
            _elevators.back().flags |= Elevator::kSmart;
        }
        if (flags & Level::kSectorBlastDoor)
            addBlastDoor(int(i));
        sector.objects = std::move(objects);
    }
    Builder builder(*this);
    for (const LevelScript::Item &item : script.items)
        builder.item(item);
}

int Machinery::Builder::sectorNamed(const std::string &name) const {
    const std::vector<SceneSector> &sectors = machinery._scene.sectors;
    const auto found = std::ranges::find_if(sectors, [&name](const SceneSector &sector) {
        return !sector.name.empty() && text::equalsIgnoreCase(sector.name, name);
    });
    return found == sectors.end() ? -1 : int(found - sectors.begin());
}

// 0x17f1d
Machinery::Target Machinery::Builder::target(const std::string &word) const {
    const size_t bracket = word.find('(');
    Target to;
    to.sector = sectorNamed(word.substr(0, bracket));
    if (to.sector < 0 || bracket == std::string::npos)
        return to;
    to.wall = toWholeNumber(word.substr(bracket + 1));
    const size_t count = machinery._scene.sectors[size_t(to.sector)].walls.size();
    return to.wall >= 0 && size_t(to.wall) < count ? to : Target();
}

Machinery::Stop *Machinery::Builder::stopOf(Elevator &elevator, const std::string &word) {
    const int number = toWholeNumber(word);
    return number >= 0 && size_t(number) < elevator.stops.size() ? &elevator.stops[size_t(number)] : nullptr;
}

void Machinery::Builder::item(const LevelScript::Item &item) {
    if (item.kind == "LEVEL") {
        for (const Setting &setting : item.settings)
            if (setting.name == "AMB_SOUND:" && setting.values.size() >= 2)
                machinery._ambience.push_back(
                    {setting.values[0], int(toWholeNumber(setting.values[1]) * kTicksPerSecond)});
        return;
    }
    const int sector = sectorNamed(item.name);
    if (sector < 0)
        return;
    const bool isLine = item.kind == "LINE";
    if (isLine && (item.wall < 0 || size_t(item.wall) >= machinery._scene.sectors[size_t(sector)].walls.size()))
        return;
    for (const LevelScript::Part &part : item.parts) {
        if (part.kind == "TRIGGER")
            trigger({sector, isLine ? item.wall : -1}, part);
        else if (!isLine && part.kind == "ELEVATOR")
            elevator(sector, part);
        else if (!isLine && part.kind == "TELEPORTER" && part.type == "CHUTE")
            chute(sector, part);
    }
}

void Machinery::Builder::elevator(int sector, const LevelScript::Part &part) {
    struct Name {
        std::string_view word;
        Kind kind;
    };
    static constexpr Name kKinds[] = {
        {"MOVE_CEILING", Kind::kCeiling},        {"MOVE_FLOOR", Kind::kFloor},
        {"MOVE_OFFSET", Kind::kSecond},          {"MOVE_WALL", Kind::kMoveWalls},
        {"ROTATE_WALL", Kind::kTurnWalls},       {"SCROLL_WALL", Kind::kScrollWalls},
        {"SCROLL_FLOOR", Kind::kScrollFloor},    {"SCROLL_CEILING", Kind::kScrollCeiling},
        {"CHANGE_LIGHT", Kind::kLight},          {"MOVE_FC", Kind::kFloorAndCeiling},
        {"CHANGE_WALL_LIGHT", Kind::kWallLight},
    };
    Links &links = machinery._sectorLinks[size_t(sector)];
    const auto kind = std::ranges::find(kKinds, part.type, &Name::word);
    if (kind != std::end(kKinds))
        machinery.addElevator(kind->kind, sector);
    else if (!machinery.addSpecial(part.type, sector))
        return;

    size_t link = links.size() - 1;
    int start = 0;
    for (const Setting &setting : part.settings) {
        if (setting.values.empty() && setting.name != "MASTER:")
            continue;
        if (setting.name == "START:") {
            start = toWholeNumber(setting.values[0]);
        } else if (setting.name == "ADDON:") {
            // Any of the sector's machines so far, as the game counts them.
            const int other = toWholeNumber(setting.values[0]);
            if (other >= 0 && size_t(other) < links.size() && links[size_t(other)].kind == Link::Kind::kElevator)
                link = size_t(other);
        } else {
            setElevator(machinery._elevators[links[link].machine], links[link], setting);
        }
    }
    machinery.startAt(links[link].machine, start);
}

void Machinery::Builder::setElevator(Elevator &elevator, Link &link, const Setting &setting) {
    const std::string &name = setting.name;
    if (name == "MASTER:") {
        elevator.isOn = false; // whatever it says
        return;
    }
    const std::vector<std::string> &values = setting.values;
    const std::string second = values.size() > 1 ? values[1] : "";
    Stop *stop = stopOf(elevator, values[0]);
    if (name == "STOP:") {
        addMachineStop(elevator, setting);
    } else if (name == "MESSAGE:") {
        addNote(elevator, setting);
    } else if (name == "EVENT_MASK:") {
        link.events = toMask(values[0]);
    } else if (name == "ENTITY_MASK:") {
        // A number goes to the wrong one of the two, in the game too.
        (values[0][0] == '*' ? link.entities : link.events) = toMask(values[0]);
    } else if (name == "SPEED:") {
        elevator.speed = elevator.kind == Kind::kTurnWalls ? fromWhole(toAngle(values[0])) : toFixed(values[0]);
    } else if (name == "ANGLE:") {
        elevator.x = sine(toAngle(values[0]));
        elevator.z = cosine(toAngle(values[0]));
    } else if (name == "CENTER:") {
        elevator.x = toFixed(values[0]);
        elevator.z = toFixed(second);
    } else if (name == "FLAGS:") {
        elevator.flags = toWholeNumber(values[0]);
    } else if (name == "KEY:") {
        using Key = Elevator::Key;
        elevator.key = values[0] == "RED"      ? Key::kRed
                       : values[0] == "YELLOW" ? Key::kYellow
                       : values[0] == "BLUE"   ? Key::kBlue
                                               : elevator.key;
    } else if (name == "SOUND:") {
        const int when = toWholeNumber(values[0]);
        if (when >= 1 && when <= 3)
            (when == 1 ? elevator.startSound : when == 2 ? elevator.moveSound : elevator.stopSound) = soundOf(second);
    } else if (name == "SLAVE:") {
        if (const int slave = sectorNamed(values[0]); slave >= 0)
            elevator.slaves.push_back({slave, second.empty() ? 0 : toAngle(second)});
    } else if (name == "PAGE:" && stop) {
        stop->page = second;
    } else if (name == "TEXTURE:" && stop && values.size() > 2) {
        if (const int from = sectorNamed(values[2]); from >= 0) {
            const SceneSector &like = machinery._scene.sectors[size_t(from)];
            if (second[0] == 'C')
                stop->ceilingTexture = like.ceiling.texture;
            else
                stop->floorTexture = like.floor.texture;
        }
    } else if (name == "ADJOIN:" && stop && values.size() > 4) {
        const Target one = target(values[1] + "(" + values[2] + ")");
        const Target other = target(values[3] + "(" + values[4] + ")");
        if (one.sector >= 0 && other.sector >= 0)
            stop->openings.push_back({{one.sector, one.wall}, {other.sector, other.wall}});
    }
}

void Machinery::Builder::addNote(Elevator &elevator, const Setting &setting) const {
    const std::vector<std::string> &values = setting.values;
    Stop *stop = stopOf(elevator, values[0]);
    if (!stop || values.size() < 2)
        return;
    const auto number = [&values](size_t i) { return i < values.size() ? toWholeNumber(values[i]) : 0; };
    Note note{target(values[1]), {}};
    Call &call = note.call;
    if (values.size() > 2)
        call.message = messageOf(values[2]);
    switch (call.message) {
    case MachineMessage::kGoToStop:
    case MachineMessage::kComplete:
    case MachineMessage::kSetBits:
    case MachineMessage::kClearBits:
        call.first = number(3);
        call.second = number(4);
        break;
    default:
        call.event = uint32_t(number(3));
        break;
    }
    stop->notes.push_back(note);
}

void Machinery::Builder::addMachineStop(Elevator &elevator, const Setting &setting) {
    const std::vector<std::string> &values = setting.values;
    const std::string &where = values[0];
    const bool isHeight =
        elevator.kind == Kind::kCeiling || elevator.kind == Kind::kFloor || elevator.kind == Kind::kFloorAndCeiling;
    Fixed value = 0;
    if (elevator.kind == Kind::kTurnWalls) {
        value = fromWhole(toAngle(where));
    } else if (where[0] == '@') {
        value = toFixed(where.substr(1));
        if (isHeight)
            value = subtract(machinery._scene.sectors[size_t(elevator.sector)].floorHeight, value);
    } else if (startsNumber(where)) {
        value = isHeight ? -toFixed(where) : toFixed(where);
    } else if (const int like = sectorNamed(where); like >= 0) {
        value = machinery._scene.sectors[size_t(like)].floorHeight;
    }
    int delay = kUsualDelay;
    if (values.size() > 1) {
        const std::string &wait = values[1];
        if (startsNumber(wait) || wait[0] == '.')
            delay = int(toNumber(wait) * kTicksPerSecond);
        else if (wait == "HOLD")
            delay = Stop::kHold;
        else if (wait == "TERMINATE")
            delay = Stop::kTerminate;
        else if (wait == "COMPLETE")
            delay = Stop::kCompleteLevel;
    }
    addStop(elevator, value, delay);
}

void Machinery::Builder::trigger(const WallPlace &wall, const LevelScript::Part &part) {
    using Is = Trigger::Kind;
    Scene &scene = machinery._scene;
    Trigger trigger;
    trigger.wall = wall;
    Link link{Link::Kind::kTrigger, machinery._triggers.size(), 0xffffffff, SceneObject::kPlayer};
    if (wall.wall < 0) {
        trigger.kind = Is::kSector;
    } else if (part.type == "SWITCH1" || part.type == "TOGGLE" || part.type == "SINGLE") {
        trigger.kind = part.type == "SWITCH1" ? Is::kSwitch : part.type == "TOGGLE" ? Is::kToggle : Is::kSingle;
        trigger.sound = kSwitchSound;
        const int sign = scene.sectors[size_t(wall.sector)].walls[size_t(wall.wall)].sign.texture;
        // Of several on one wall, the picture is the first one's (0x376ad).
        const bool isFirst = std::ranges::none_of(machinery._triggers, [&wall](const Trigger &other) {
            return other.frames > 0 && other.wall.sector == wall.sector && other.wall.wall == wall.wall;
        });
        if (isFirst && sign >= 0 && scene.textures[size_t(sign)].rate == 0 &&
            scene.textures[size_t(sign)].parts.size() > 1) {
            trigger.frames = int(scene.textures[size_t(sign)].parts.size());
            link.events &= ~uint32_t(kCrossFront | kCrossBack);
        }
    }
    for (const Setting &setting : part.settings)
        if (setting.name == "MASTER:")
            trigger.isOn = false;
        else if (!setting.values.empty())
            setTrigger(trigger, link, setting);
    machinery._triggers.push_back(trigger);
    (wall.wall < 0 ? machinery._sectorLinks[size_t(wall.sector)] : machinery._wallLinks[{wall.sector, wall.wall}])
        .push_back(link);
}

void Machinery::Builder::setTrigger(Trigger &trigger, Link &link, const Setting &setting) const {
    const std::string &name = setting.name;
    const std::vector<std::string> &values = setting.values;
    if (name == "CLIENT:") {
        trigger.clients.push_back(
            {target(values[0]), values.size() > 1 ? uint32_t(toWholeNumber(values[1])) : 0xffffffff});
    } else if (name == "EVENT_MASK:") {
        link.events = toMask(values[0]);
    } else if (name == "ENTITY_MASK:") {
        link.entities = toMask(values[0]);
    } else if (name == "EVENT:") {
        trigger.call.event = uint32_t(toWholeNumber(values[0]));
    } else if (name == "TEXT:") {
        if (startsDigit(values[0]))
            trigger.text = toWholeNumber(values[0]);
    } else if (name == "SOUND:") {
        if (trigger.kind != Trigger::Kind::kSector)
            trigger.sound = soundOf(values[0]);
    } else if (name == "MESSAGE:") {
        const MachineMessage message = messageOf(values[0]);
        // The game has no words here for these two.
        const bool isKnown = message != MachineMessage::kDone && message != MachineMessage::kWakeUp;
        trigger.call.message = isKnown ? message : MachineMessage::kTrigger;
        trigger.call.first = values.size() > 1 ? toWholeNumber(values[1]) : 0;
        trigger.call.second = values.size() > 2 ? toWholeNumber(values[2]) : 0;
    }
}

void Machinery::Builder::chute(int sector, const LevelScript::Part &part) {
    for (const Setting &setting : part.settings) {
        if (setting.name != "TARGET:" || setting.values.empty())
            continue;
        const int to = sectorNamed(setting.values[0]);
        if (to < 0)
            continue;
        machinery._sectorLinks[size_t(sector)].push_back(
            {Link::Kind::kChute, machinery._chutes.size(), kEnter, 0xffffffff});
        machinery._chutes.push_back({sector, to});
        return;
    }
}

void Machinery::addStop(Elevator &elevator, Fixed value, int delay) {
    Stop stop;
    stop.value = value;
    stop.delay = delay;
    elevator.stops.push_back(std::move(stop));
}

// 0x3586c
Machinery::Elevator &Machinery::addElevator(Kind kind, int sector) {
    Elevator elevator;
    elevator.kind = kind;
    elevator.sector = sector;
    elevator.action = kind == Kind::kCeiling                             ? Elevator::Action::kToLast
                      : kind == Kind::kLight || kind == Kind::kWallLight ? Elevator::Action::kToNext
                                                                         : Elevator::Action::kStart;
    const auto sounds = [&elevator](const char *const(&from)[3]) {
        elevator.startSound = from[0];
        elevator.moveSound = from[1];
        elevator.stopSound = from[2];
    };
    switch (kind) {
    case Kind::kFloor:
    case Kind::kSecond:
    case Kind::kFloorAndCeiling:
        elevator.speed = 8 * kOne;
        sounds(kFloorSounds);
        break;
    case Kind::kCeiling:
        elevator.speed = 8 * kOne;
        sounds(kCeilingSounds);
        break;
    case Kind::kMoveWalls:
        elevator.speed = 15 * kOne;
        elevator.z = kOne;
        sounds(kCeilingSounds);
        break;
    case Kind::kTurnWalls:
        elevator.speed = 1024 * kOne;
        sounds(kCeilingSounds);
        break;
    case Kind::kScrollWalls:
        elevator.speed = 4 * kOne;
        break;
    case Kind::kScrollFloor:
    case Kind::kScrollCeiling:
        elevator.speed = 4 * kOne;
        elevator.z = kOne;
        elevator.flags =
            kind == Kind::kScrollFloor ? Elevator::kCarriesFloor | Elevator::kCarriesSecond : Elevator::kCarriesCeiling;
        break;
    case Kind::kLight:
    case Kind::kWallLight:
        elevator.speed = 32 * kOne;
        break;
    }
    _sectorLinks[size_t(sector)].push_back({Link::Kind::kElevator, _elevators.size(), 0, SceneObject::kPlayer});
    _elevators.push_back(std::move(elevator));
    return _elevators.back();
}

// 0x34e40
bool Machinery::addSpecial(const std::string &type, int sector) {
    constexpr uint32_t kTouched = kUseFront | kUseBack | 0xc00;
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const Fixed floor = own.floorHeight;
    const Fixed ceiling = own.ceilingHeight;
    const auto add = [&](Kind kind, uint32_t events) -> Elevator & {
        Elevator &elevator = addElevator(kind, sector);
        _sectorLinks[size_t(sector)].back().events = events;
        _sectorLinks[size_t(sector)].back().entities = kAnyoneSmart;
        return elevator;
    };
    const auto addDoor = [&](Kind kind, Fixed shut, Fixed open, Fixed speed) -> Elevator & {
        Elevator &elevator = add(kind, kTouched);
        addStop(elevator, shut, Stop::kHold);
        addStop(elevator, open, kUsualDelay);
        elevator.action = Elevator::Action::kToLast;
        elevator.speed = speed;
        return elevator;
    };
    if (type == "BASIC" || type == "INV") {
        add(type == "INV" ? Kind::kCeiling : Kind::kFloor, kTouched | kEnter).action = Elevator::Action::kStart;
    } else if (type == "DOOR") {
        Elevator &door = addDoor(Kind::kCeiling, floor, ceiling, 30 * kOne);
        door.startSound = kDoorSound;
        door.moveSound.clear();
        door.stopSound.clear();
    } else if (type == "DOOR_INV") {
        addDoor(Kind::kFloor, ceiling, floor, 15 * kOne);
    } else if (type == "DOOR_MID") {
        const Fixed middle = subtract(floor, std::abs(subtract(ceiling, floor) / 2));
        addDoor(Kind::kCeiling, middle, ceiling, 15 * kOne);
        startAt(_elevators.size() - 1, 0);
        addDoor(Kind::kFloor, middle, floor, 15 * kOne);
    } else if (type == "MORPH_SPIN1" || type == "MORPH_SPIN2") {
        add(Kind::kTurnWalls, 0xffffffff);
    } else if (type == "MORPH_MOVE1" || type == "MORPH_MOVE2") {
        add(Kind::kMoveWalls, 0xffffffff);
    } else {
        return false;
    }
    if (type.ends_with('2'))
        _elevators.back().flags = Elevator::kCarriesFloor | Elevator::kCarriesSecond | Elevator::kCarriesCeiling;
    startAt(_elevators.size() - 1, 0);
    return true;
}

// 0x35178. A wall till it's blown up.
void Machinery::addBlastDoor(int sector) {
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const Fixed open = own.ceilingHeight;
    Elevator &door = addElevator(Kind::kCeiling, sector);
    _sectorLinks[size_t(sector)].back().events = kExplode;
    _sectorLinks[size_t(sector)].back().entities = 0xffffffff;
    addStop(door, own.floorHeight, Stop::kHold);
    addStop(door, open, Stop::kTerminate);
    door.action = Elevator::Action::kToLast;
    door.speed = 0; // at once
    door.startSound.clear();
    door.moveSound.clear();
    door.stopSound.clear();
    startAt(_elevators.size() - 1, 0);
}

} // namespace reluva::jedi
