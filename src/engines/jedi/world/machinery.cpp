// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/machinery.h"

#include "common/text.h"

#include <algorithm>
#include <cstddef>

namespace reluva::jedi {

namespace {

// From the machinery itself, which no key stops.
constexpr uint32_t kNoKeyNeeded = 0x80000000;

// Messages in TEXT.MSG, in the order of the keys.
constexpr int kNeedsKey = 6;
constexpr const char *kLockedSound = "locked-1.voc";

// In the first of a sector's flags: who of the enemies may use its machines.
constexpr int kNotForEnemies = 0x2000;
constexpr int kForEnemies = 0x4000;
constexpr int kCrushes = 0x200;

// In the first of a wall's: cleared by an explosion that opens its sector.
constexpr int kUntilExploded = 0xc00;

// What the wall behind another takes of a change to its flags.
constexpr int kSharedDrawing = 0xec00;

// More rounds than triggers that wait on one another could need, where the game may wait for ever.
constexpr int kMostRounds = 16;

bool minds(uint32_t events, uint32_t event) {
    return int32_t(event) <= 0 || (events & event);
}

} // namespace

Machinery::Machinery(Scene &scene, MissionState &state, MissionHost &host)
    : _scene(scene), _state(state), _host(host), _sectorLinks(scene.sectors.size()) {
}

void Machinery::run() {
    runChutes();
    for (int round = 0; round < kMostRounds; ++round) {
        runElevators();
        if (!_halted)
            break;
        const Halted rest = *_halted;
        _halted.reset();
        runTrigger(rest);
    }
}

void Machinery::runElevators() {
    _isElevatorsTurn = true;
    for (size_t i = 0; i < _elevators.size(); ++i)
        if (!_elevators[i].isGone && _elevators[i].isOn && _elevators[i].next < _clock)
            runElevator(i);
    _isElevatorsTurn = false;
}

// 0x35e70
void Machinery::runElevator(size_t index) {
    Elevator &elevator = _elevators[index];
    setMoving(elevator);
    if (elevator.playing == 0 && !elevator.moveSound.empty())
        elevator.playing = _host.playSoundAt(elevator.moveSound, placeOf(elevator), true);
    if (!step(elevator, elevator.speed))
        return;
    const int stop = elevator.stop;
    const int delay = elevator.stops[size_t(stop)].delay;
    if (delay != 0) // otherwise it goes on without stopping
        setStopped(elevator);
    if (elevator.wasBlocked) {
        elevator.next = _clock + kClockRate;
        elevator.wasBlocked = false;
    } else if (delay == Stop::kHold) {
        elevator.next = Elevator::kNever;
    } else if (delay == Stop::kTerminate || delay == Stop::kCompleteLevel) {
        remove(index);
        if (delay == Stop::kCompleteLevel)
            _state.complete = true;
        return;
    } else {
        elevator.next = _clock + uint32_t(delay);
    }
    atStop(index, stop);
}

void Machinery::atStop(size_t index, int stop) {
    Elevator &elevator = _elevators[index];
    const Stop &at = elevator.stops[size_t(stop)];
    for (const Note &note : at.notes)
        tell(note.to, note.call);
    for (const Opening &opening : at.openings) {
        for (const auto &[here, there] : {std::pair(opening.one, opening.other), {opening.other, opening.one}}) {
            SceneWall &wall = _scene.sectors[size_t(here.sector)].walls[size_t(here.wall)];
            wall.next = there.sector;
            wall.mirror = there.wall;
        }
        for (const int sector : {opening.one.sector, opening.other.sector})
            _scene.setHeights(sector, _scene.sectors[size_t(sector)].floorHeight,
                              _scene.sectors[size_t(sector)].ceilingHeight);
    }
    SceneSector &sector = _scene.sectors[size_t(elevator.sector)];
    if (at.floorTexture >= 0)
        sector.floor.texture = at.floorTexture;
    if (at.ceilingTexture >= 0)
        sector.ceiling.texture = at.ceilingTexture;
    if (!at.page.empty())
        _host.playSound(at.page);
    skipStops(elevator, 1);
}

void Machinery::remove(size_t elevator) {
    _elevators[elevator].isGone = true;
    std::erase_if(_sectorLinks[size_t(_elevators[elevator].sector)], [elevator](const Link &link) {
        return link.kind == Link::Kind::kElevator && link.machine == elevator;
    });
}

bool Machinery::canMove(int sector) const {
    if (_scene.sectors[size_t(sector)].flags[0] & Level::kSectorDoor)
        return true;
    return std::ranges::any_of(_sectorLinks[size_t(sector)], [this](const Link &link) {
        if (link.kind != Link::Kind::kElevator)
            return false;
        const Kind kind = _elevators[link.machine].kind;
        return kind == Kind::kCeiling || kind == Kind::kFloor || kind == Kind::kMoveWalls || kind == Kind::kTurnWalls ||
               kind == Kind::kFloorAndCeiling;
    });
}

void Machinery::startAt(size_t index, int stop) {
    Elevator &elevator = _elevators[index];
    if (stop >= int(elevator.stops.size()))
        return;
    elevator.stop = elevator.counted = std::max(stop, 0);
    step(elevator, 0);
    const int delay = elevator.stops[size_t(elevator.stop)].delay;
    if (delay == Stop::kTerminate) {
        remove(index);
        return;
    }
    elevator.next = delay == Stop::kHold ? Elevator::kNever : _clock + uint32_t(delay);
    skipStops(elevator, 1);
}

// 0x36b60. One that was sent to its last stop goes on from the stop it had
// come to before that: a door that is used while it's open stays so for
// another turn.
void Machinery::skipStops(Elevator &elevator, int steps) {
    const int count = int(elevator.stops.size());
    if (count != 0)
        elevator.stop = elevator.counted = ((elevator.counted + steps) % count + count) % count;
}

Fixed Machinery::valueOf(const Elevator &elevator) const {
    const SceneSector &sector = _scene.sectors[size_t(elevator.sector)];
    switch (elevator.kind) {
    case Kind::kCeiling:
        return sector.ceilingHeight;
    case Kind::kFloor:
    case Kind::kFloorAndCeiling:
        return sector.floorHeight;
    case Kind::kSecond:
        return sector.secondHeight;
    case Kind::kLight:
        return sector.light;
    default:
        return elevator.value;
    }
}

bool Machinery::isAtStop(const Elevator &elevator) const {
    return elevator.stop >= 0 && elevator.stops[size_t(elevator.stop)].value == valueOf(elevator);
}

// 0x36418. One without stops goes on for ever.
bool Machinery::step(Elevator &elevator, Fixed speed) {
    if (isAtStop(elevator))
        return true;
    const Fixed most = multiply(speed, _seconds);
    if (elevator.stop < 0) {
        move(elevator, most);
        return false;
    }
    const Fixed target = elevator.stops[size_t(elevator.stop)].value;
    const Fixed left = subtract(target, valueOf(elevator));
    move(elevator, speed == 0 || (left <= most && left >= -most) ? left : left > most ? most : -most);
    return valueOf(elevator) == target;
}

void Machinery::move(Elevator &elevator, Fixed by) {
    switch (elevator.kind) {
    case Kind::kCeiling:
    case Kind::kFloor:
    case Kind::kSecond:
    case Kind::kFloorAndCeiling:
        moveHeights(elevator, by);
        return;
    case Kind::kMoveWalls:
        moveWalls(elevator, by);
        return;
    case Kind::kTurnWalls:
        turnWalls(elevator, by);
        return;
    default:
        break;
    }
    // A light's value is the sector's own.
    if (elevator.kind != Kind::kLight)
        elevator.value = add(elevator.value, by);
    scroll(elevator, elevator.sector, by);
    for (const Slave &slave : elevator.slaves)
        scroll(elevator, slave.sector, by);
}

// 0x37344
void Machinery::setMoving(Elevator &elevator) {
    if (elevator.isMoving)
        return;
    if (!isAtStop(elevator) && !elevator.startSound.empty())
        _host.playSoundAt(elevator.startSound, placeOf(elevator), false);
    elevator.next = _clock;
    elevator.isMoving = true;
}

// 0x37424
void Machinery::setStopped(Elevator &elevator) {
    if (!elevator.isMoving)
        return;
    if (elevator.playing != 0)
        _host.stopSound(elevator.playing);
    if (!elevator.stopSound.empty())
        _host.playSoundAt(elevator.stopSound, placeOf(elevator), false);
    elevator.playing = 0;
    elevator.isMoving = false;
}

Vector3 Machinery::placeOf(const Elevator &elevator) const {
    const SceneSector &sector = _scene.sectors[size_t(elevator.sector)];
    const Fixed height = add(sector.floorHeight, sector.secondHeight);
    if (elevator.kind == Kind::kTurnWalls || sector.vertices.empty())
        return {elevator.x, height, elevator.z};
    return {sector.vertices.front().x, height, sector.vertices.front().z};
}

// 0x35df4
Level::Vertex Machinery::driftBy(const Elevator &elevator) const {
    const bool goesAlong = elevator.kind == Kind::kMoveWalls || elevator.kind == Kind::kScrollFloor ||
                           elevator.kind == Kind::kScrollCeiling;
    if (!goesAlong || !elevator.isMoving || isAtStop(elevator))
        return {};
    const bool isBack = elevator.stop >= 0 && elevator.stops[size_t(elevator.stop)].value < elevator.value;
    const Fixed speed = isBack ? -elevator.speed : elevator.speed;
    return {multiply(speed, elevator.x), multiply(speed, elevator.z)};
}

Level::Vertex Machinery::drift(int sector, bool onFloor) const {
    Level::Vertex sum;
    bool isFirst = true;
    const int flag = onFloor ? Elevator::kCarriesFloor : Elevator::kCarriesSecond;
    for (const Link &link : _sectorLinks[size_t(sector)]) {
        if (link.kind != Link::Kind::kElevator || !(_elevators[link.machine].flags & flag))
            continue;
        const Level::Vertex one = driftBy(_elevators[link.machine]);
        if (one.x == 0 && one.z == 0)
            continue;
        sum.x = add(sum.x, one.x);
        // The game leaves out the second and later ones' (0x2d4bb).
        if (isFirst)
            sum.z = one.z;
        isFirst = false;
    }
    return sum;
}

std::optional<Level::Vertex> Machinery::driftOf(int sector, Fixed y) const {
    const std::vector<Link> &links = _sectorLinks[size_t(sector)];
    if (links.empty() || links.front().kind != Link::Kind::kElevator)
        return std::nullopt;
    const SceneSector &own = _scene.sectors[size_t(sector)];
    const Elevator &elevator = _elevators[links.front().machine];
    const bool isOnFloor = y == own.floorHeight && (elevator.flags & Elevator::kCarriesFloor);
    const bool isOnSecond = y == add(own.floorHeight, own.secondHeight) && (elevator.flags & Elevator::kCarriesSecond);
    if (!isOnFloor && !isOnSecond)
        return std::nullopt;
    return driftBy(elevator);
}

// 0x37b80
void Machinery::runChutes() {
    if (!_chutesRun)
        return;
    _chutesRun = false;
    for (const Chute &chute : _chutes) {
        const SceneSector &from = _scene.sectors[size_t(chute.from)];
        const std::vector<int> objects = from.objects;
        for (const int object : objects) {
            _chutesRun = true; // until it's empty
            if (_scene.objects[size_t(object)].place.y > subtract(from.floorHeight, kHalf))
                enterSector(object, chute.to);
        }
    }
}

void Machinery::enterSector(int object, int sector) {
    const SceneObject &entering = _scene.objects[size_t(object)];
    const int before = entering.sector;
    if (before == sector)
        return;
    _scene.moveObject(object, sector);
    if ((entering.type & SceneObject::kPlayer) && _state.dead)
        return;
    // A call with no type is one that nobody made, which isn't meant here: nothing heeds an explosion's picture.
    if (entering.type == 0)
        return;
    if (before >= 0)
        tellSector(before, {MachineMessage::kTrigger, kLeave, entering.type, 0, 0});
    if (sector >= 0)
        tellSector(sector, {MachineMessage::kTrigger, kEnter, entering.type, 0, 0});
}

void Machinery::useWall(const WallPlace &place, uint32_t entity, uint32_t event, Fixed along, Fixed height) {
    const auto use = [&](const WallPlace &at, uint32_t how) {
        const SceneSector &own = _scene.sectors[size_t(at.sector)];
        const SceneWall &wall = own.walls[size_t(at.wall)];
        const Bitmap::Part *sign = nullptr;
        if (wall.sign.texture >= 0) {
            const std::vector<Bitmap::Part> &parts = _scene.textures[size_t(wall.sign.texture)].parts;
            if (size_t(wall.signFrame) < parts.size())
                sign = &parts[size_t(wall.signFrame)];
        }
        if (sign) {
            const bool onTop = wall.parts == SceneWall::kHasTop;
            const Covering &under = onTop ? wall.top : wall.parts == 0 ? wall.middle : wall.bottom;
            const Fixed base = onTop ? _scene.sectors[size_t(wall.next)].ceilingHeight : own.floorHeight;
            const Fixed foot = add(base, wall.sign.y >> 3);
            const Fixed left = subtract(wall.sign.x >> 3, under.x >> 3);
            if (height != 0 &&
                (height > add(foot, kHalf) || height < subtract(foot, add(fromWhole(sign->picture.h) >> 3, kHalf))))
                return;
            if (along != 0 &&
                (along < subtract(left, kHalf) || along > add(left, add(fromWhole(sign->picture.w) >> 3, kHalf))))
                return;
        }
        tellWall(at, {MachineMessage::kTrigger, how, entity, 0, 0});
    };
    use(place, event);
    const SceneWall &wall = _scene.sectors[size_t(place.sector)].walls[size_t(place.wall)];
    if (wall.next >= 0)
        use({wall.next, wall.mirror}, event * 2);
}

Machinery::Links *Machinery::linksOf(const Target &to) {
    if (to.wall < 0)
        return &_sectorLinks[size_t(to.sector)];
    const auto found = _wallLinks.find({to.sector, to.wall});
    return found == _wallLinks.end() ? nullptr : &found->second;
}

void Machinery::tell(const Target &to, const Call &call) {
    if (to.sector < 0)
        tellMission(call);
    else if (to.wall >= 0)
        tellWall({to.sector, to.wall}, call);
    else
        tellSector(to.sector, call);
}

void Machinery::tellSector(int sector, const Call &call) {
    if (call.message == MachineMessage::kSetBits || call.message == MachineMessage::kClearBits)
        changeBits(_scene.sectors[size_t(sector)].flags, call);
    const bool isForObjects = call.message == MachineMessage::kWakeUp || call.message == MachineMessage::kMasterOn ||
                              call.message == MachineMessage::kMasterOff;
    if (isForObjects && _tellObjects)
        _tellObjects(sector, call.message);
    const Links links = _sectorLinks[size_t(sector)]; // one may go by what it's told
    for (const Link &link : links)
        if (minds(link.events, call.event) && (call.entity == 0 || (call.entity & link.entities)))
            deliver(link, call);
}

void Machinery::tellWall(const WallPlace &place, const Call &call) {
    if (call.message == MachineMessage::kSetBits || call.message == MachineMessage::kClearBits) {
        SceneWall &wall = _scene.sectors[size_t(place.sector)].walls[size_t(place.wall)];
        changeBits(wall.flags, call);
        const int shared = call.first == 1 ? kSharedDrawing : call.first == 3 ? Passage::kShared : 0;
        if (wall.next >= 0) {
            Call behind = call;
            behind.second &= shared;
            changeBits(_scene.sectors[size_t(wall.next)].walls[size_t(wall.mirror)].flags, behind);
        }
        return;
    }
    if (const Links *links = linksOf({place.sector, place.wall}))
        for (const Link &link : *links)
            if (minds(link.events, call.event) && (call.entity == 0 || (call.entity & link.entities)))
                deliver(link, call);
}

void Machinery::tellNamed(const std::string &name, const Call &call) {
    const auto found = std::ranges::find_if(
        _scene.sectors, [&name](const SceneSector &sector) { return text::equalsIgnoreCase(sector.name, name); });
    if (found != _scene.sectors.end())
        tellSector(int(found - _scene.sectors.begin()), call);
}

void Machinery::changeBits(std::array<int, 3> &flags, const Call &call) {
    if (call.first < 1 || call.first > int(flags.size()))
        return;
    int &word = flags[size_t(call.first) - 1];
    word = call.message == MachineMessage::kSetBits ? word | call.second : word & ~call.second;
}

// 0x17eaf: every sector's third flags word is its light for this.
void Machinery::tellMission(const Call &call) {
    if (call.message != MachineMessage::kLights)
        return;
    for (SceneSector &sector : _scene.sectors) {
        const Fixed other = fromWhole(sector.flags[2]);
        sector.flags[2] = sector.light >> 16;
        sector.light = other;
    }
}

void Machinery::deliver(const Link &link, const Call &call) {
    switch (link.kind) {
    case Link::Kind::kElevator:
        if (_isMoving)
            _queued.emplace_back(link.machine, call);
        else
            tellElevator(link.machine, call);
        break;
    case Link::Kind::kTrigger:
        // One trigger at a time: they are a single task in the game.
        if (!_isTriggerBusy)
            tellTrigger(link.machine, call);
        break;
    case Link::Kind::kChute:
        if (call.message == MachineMessage::kTrigger && call.event == kEnter)
            _chutesRun = true;
        break;
    }
}

// 0x36bf8
void Machinery::tellElevator(size_t index, const Call &call) {
    Elevator &elevator = _elevators[index];
    if (elevator.isGone)
        return;
    const int flags = _scene.sectors[size_t(elevator.sector)].flags[0];
    const bool isEnemy = (call.entity & SceneObject::kSmart) != 0;
    if (isEnemy && ((flags & kNotForEnemies) || (!(flags & kForEnemies) && !(elevator.flags & Elevator::kSmart))))
        return;
    if (!elevator.isOn) {
        elevator.isOn = call.message == MachineMessage::kMasterOn;
        return;
    }
    if (elevator.key != Elevator::Key::kNone && call.event != kNoKeyNeeded) {
        if (isEnemy)
            return;
        const std::array<bool, 3> has = {_state.carried.has(Thing::kRedKey), _state.carried.has(Thing::kYellowKey),
                                         _state.carried.has(Thing::kBlueKey)};
        const int key = int(elevator.key) - int(Elevator::Key::kRed);
        if (!has[size_t(key)]) {
            _host.showMessage(kNeedsKey + key);
            _host.playSound(kLockedSound);
            return;
        }
    }
    const bool isDue = elevator.next < _clock;
    switch (call.message) {
    case MachineMessage::kTrigger:
        if (elevator.action == Elevator::Action::kToLast)
            elevator.stop = int(elevator.stops.size()) - 1;
        else if (elevator.action == Elevator::Action::kToPrevious)
            skipStops(elevator, isDue ? -2 : -1);
        else if (elevator.action == Elevator::Action::kToNext && isDue)
            skipStops(elevator, 1);
        if (elevator.action != Elevator::Action::kToLast || !isAtStop(elevator))
            setMoving(elevator);
        if (call.event == kExplode)
            for (SceneWall &wall : _scene.sectors[size_t(elevator.sector)].walls)
                wall.flags[0] &= ~kUntilExploded;
        break;
    case MachineMessage::kComplete:
        if (call.first >= 0 && call.first < int(_state.triggerGoals.size()))
            _state.triggerGoals[size_t(call.first)] = true;
        [[fallthrough]];
    case MachineMessage::kNextStop:
        if (isDue)
            skipStops(elevator, 1);
        setMoving(elevator);
        break;
    case MachineMessage::kPreviousStop:
        skipStops(elevator, elevator.next > _clock ? -2 : -1);
        setMoving(elevator);
        break;
    case MachineMessage::kGoToStop: {
        const int count = int(elevator.stops.size());
        const int stop = count == 0 ? -1 : call.first < 0 ? count - 1 : call.first % count;
        if (call.first >= 0)
            elevator.counted = stop;
        if (stop < 0 || elevator.stops[size_t(stop)].value == valueOf(elevator))
            break;
        // It's set going and stopped again; its next turn starts it, with the sound a second time.
        elevator.stop = stop;
        setMoving(elevator);
        setStopped(elevator);
        break;
    }
    case MachineMessage::kCrush:
        if (flags & kCrushes)
            break;
        if (elevator.action == Elevator::Action::kStart)
            skipStops(elevator, -1);
        else
            elevator.stop = int(elevator.stops.size()) - 1;
        elevator.wasBlocked = true;
        elevator.next = 0;
        break;
    case MachineMessage::kMasterOff:
        elevator.isOn = false;
        setStopped(elevator);
        break;
    default:
        break;
    }
}

// 0x3776c
void Machinery::tellTrigger(size_t index, const Call &call) {
    Trigger &trigger = _triggers[index];
    SceneWall *switchWall =
        trigger.frames > 0 ? &_scene.sectors[size_t(trigger.wall.sector)].walls[size_t(trigger.wall.wall)] : nullptr;
    switch (call.message) {
    case MachineMessage::kTrigger:
        if (!trigger.isOn)
            break;
        if (!trigger.sound.empty())
            _host.playSound(trigger.sound);
        runTrigger({index, 0, 0, call.event});
        break;
    case MachineMessage::kDone:
        if (trigger.kind != Trigger::Kind::kSwitch)
            break;
        if (switchWall)
            switchWall->signFrame = 0;
        trigger.isOn = true;
        break;
    case MachineMessage::kMasterOn:
        trigger.isOn = true;
        break;
    case MachineMessage::kMasterOff:
        trigger.isOn = false;
        break;
    default:
        break;
    }
}

// What a trigger tells an elevator on the elevators' own turn is lost, and
// the trigger waits till that turn is over to go on with the rest.
void Machinery::runTrigger(Halted at) {
    _isTriggerBusy = true;
    const Trigger &trigger = _triggers[at.trigger];
    for (; at.client < trigger.clients.size(); ++at.client, at.link = 0) {
        const Trigger::Client &client = trigger.clients[at.client];
        if (!(client.events & at.event))
            continue;
        const bool changesBits =
            trigger.call.message == MachineMessage::kSetBits || trigger.call.message == MachineMessage::kClearBits;
        if (client.to.sector < 0 || (client.to.wall >= 0 && changesBits)) {
            tell(client.to, trigger.call);
            continue;
        }
        if (changesBits && at.link == 0)
            changeBits(_scene.sectors[size_t(client.to.sector)].flags, trigger.call);
        const Links *tied = linksOf(client.to);
        const Links links = tied ? *tied : Links();
        for (; at.link < links.size(); ++at.link) {
            const Link &link = links[at.link];
            if (!minds(link.events, trigger.call.event))
                continue;
            if (_isElevatorsTurn && link.kind == Link::Kind::kElevator) {
                ++at.link;
                _halted = at;
                return;
            }
            deliver(link, trigger.call);
        }
    }
    finishTrigger(at.trigger);
}

void Machinery::finishTrigger(size_t index) {
    Trigger &trigger = _triggers[index];
    _isTriggerBusy = false;
    if (trigger.text != 0)
        _host.showMessage(trigger.text);
    SceneWall *wall =
        trigger.frames > 0 ? &_scene.sectors[size_t(trigger.wall.sector)].walls[size_t(trigger.wall.wall)] : nullptr;
    switch (trigger.kind) {
    case Trigger::Kind::kToggle:
        if (wall)
            wall->signFrame = (wall->signFrame + 1) % trigger.frames;
        break;
    case Trigger::Kind::kSwitch:
        if (wall)
            wall->signFrame = 1;
        trigger.isOn = false;
        break;
    case Trigger::Kind::kSingle:
        if (wall) { // one that shows nothing works again and again
            wall->signFrame = 1;
            trigger.isOn = false;
        }
        break;
    default:
        break;
    }
}

} // namespace reluva::jedi
