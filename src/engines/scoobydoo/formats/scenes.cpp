// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A scene's pictures, read from its records in the scripts, as a still
// (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Drawing a scene).

#include "engines/scoobydoo/formats/scenes.h"

#include <algorithm>
#include <bit>
#include <cstddef>

namespace reluva::scoobydoo {

namespace {

// A CommonInteractionScene's records: a kind, then a number or an entry.
enum SceneRecord : uint16_t {
    kBackground = 0,
    kMusic = 1,
    kExits = 2,
    kCharacters = 3,
    kEntrances = 4,
    kDepartures = 5,
    kFirstArrival = 6,
    kFright = 7,
    kClickables = 8,
    kToolbar = 9,
    kPictureObjects = 10,
    kAnimatingObjects = 11,
    kWrongItemLines = 12,
    kGangIdleLines = 14,
    kGangIdleSequences = 15,
    kIdleLines = 16,
    kIdleSequences = 17,
    kObjectSequences = 18,
    kLogic = 19,
    kStartup = 20,
    kFirstEntrances = 21,
    kFirstDepartures = 22,
    kSequenceSet = 23,
};
// An Avatar's records: who they are, their animation, and their lips
// (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Lips).
constexpr uint16_t kAvatarPerson = 0;
constexpr uint16_t kAvatarAnimation = 1;
constexpr uint16_t kAvatarLipsLayer = 3;
constexpr uint16_t kAvatarLipsEvery = 4;
constexpr uint16_t kAvatarLipsPicture = 6;
constexpr uint16_t kAvatarHelp = 7; // its line and file (0x42eaf4)

uint16_t le16(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] | d[at + 1] << 8);
}
uint32_t le32(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(le16(d, at)) | uint32_t(le16(d, at + 2)) << 16;
}

// Entry `index`'s records, if it's of class `className`.
Error records(const ScriptFile &scripts, size_t index, const char *className, std::vector<uint8_t> &bytes,
              size_t &recordSize) {
    if (index >= scripts.entries().size())
        return Error::fail("No entry " + std::to_string(index));
    const ScriptClass &c = scripts.classOf(index);
    if (c.name != className)
        return Error::fail(scripts.entries()[index].name + " is a " + c.name + ", not a " + className);
    if (Error e = scripts.read(index, bytes))
        return e;
    recordSize = c.recordSize;
    bytes.resize(size_t(scripts.entries()[index].records) * recordSize);
    return {};
}

// A line and its file, or none if the record's are 65535, as the game takes them (0x431735, 0x43f2fd).
std::optional<ResourceRef> line(const std::vector<uint8_t> &bytes, size_t at) {
    if (le32(bytes, at) == 0xffffffffu)
        return std::nullopt;
    return ResourceRef{le16(bytes, at), le16(bytes, at + 2)};
}

// A character's person, animation (or -1 if they have none), lips and help line.
Error character(const ScriptFile &scripts, int avatar, SceneActor &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(avatar), "Avatar", bytes, size))
        return e;
    out.animation = -1;
    for (size_t at = 0; at + size <= bytes.size(); at += size) {
        const uint16_t kind = le16(bytes, at);
        if (kind == kAvatarAnimation) {
            out.animation = scripts.entryNamed(le32(bytes, at + 2));
        } else if (kind == kAvatarPerson) {
            out.person = le16(bytes, at + 2);
        } else if (kind == kAvatarHelp) {
            out.help = line(bytes, at + 2);
        } else if (kind == kAvatarLipsEvery) {
            out.lipsEvery = le16(bytes, at + 2);
        } else if (kind == kAvatarLipsLayer) {
            out.lipsLayer = le16(bytes, at + 2);
        } else if (kind == kAvatarLipsPicture) {
            // A picture, its file, and the value it's shown below, twice over.
            const int entry = scripts.entryNamed(le32(bytes, at + 2));
            std::vector<uint8_t> lips;
            size_t lipsSize = 0;
            if (entry < 0 || records(scripts, size_t(entry), "LipsPicture", lips, lipsSize) || lips.size() < 6)
                continue;
            out.lips.push_back({{le16(lips, 0), le16(lips, 2)}, lips[4]});
        }
    }
    if (out.lipsLayer < 0)
        out.lips.clear();
    return {};
}

// A ToolbarScene's records: a kind, then an entry, or for kind 7 two numbers.
enum ToolbarRecord : uint16_t {
    kToolbarBox = 0,
    kMainMenu = 1,
    kSuspectsAndClues = 2,
    kSlots = 3,
    kMysteryMachine = 4,
    kSnackBox = 5,
    kDigits = 6,
    kCount = 7,
    kScrappy = 8,
    kDiary = 9,
    kItem = 10,
};
// The part the Snack box shows the count at (0x442a97, 0x401e5c), and the Mystery Machine stands at (0x444d53).
constexpr uint16_t kCountMark = 231;
constexpr uint16_t kVanMark = 226;

// An AnimationInstance: its animation, at a point and a depth, from its first frame.
Error toolbarAnimation(const ScriptFile &scripts, int entry, ScreenPoint corner, SceneActor &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(entry), "AnimationInstance", bytes, size))
        return e;
    if (bytes.size() < 10)
        return Error::fail(scripts.entries()[size_t(entry)].name + " has no record");
    out.animation = scripts.entryNamed(le32(bytes, 0));
    if (out.animation < 0)
        return Error::fail(scripts.entries()[size_t(entry)].name + " names no animation");
    out.x = corner.x + int16_t(le16(bytes, 4));
    out.y = corner.y + int16_t(le16(bytes, 6));
    out.depth = le16(bytes, 8);
    out.from = scripts.entries()[size_t(out.animation)].name;
    return {};
}

// The toolbar entry `index` names. Its records' points are from its box's top left corner, which kind 0 gives
// first.
Error readToolbar(const ScriptFile &scripts, size_t index, Toolbar &out) {
    std::vector<uint8_t> toolbar;
    size_t toolbarSize = 0;
    if (Error e = records(scripts, index, "ToolbarScene", toolbar, toolbarSize))
        return e;
    SceneActor snackBox;
    SceneActor scrappy;
    SceneActor mysteryMachine;
    for (size_t at = 0; at + toolbarSize <= toolbar.size(); at += toolbarSize) {
        const uint16_t kind = le16(toolbar, at);
        if (kind == kCount) {
            out.count = {int16_t(le16(toolbar, at + 2)), int16_t(le16(toolbar, at + 4))};
            continue;
        }
        const int entry = scripts.entryNamed(le32(toolbar, at + 2));
        if (entry < 0)
            continue;
        const std::string &name = scripts.entries()[size_t(entry)].name;
        std::vector<uint8_t> bytes;
        size_t size = 0;
        if (kind == kToolbarBox) {
            // Its box; how far across it is moved to be down, -520; and its slide's milliseconds and
            // pixels a step (0x444f81, 0x444fa6, 0x444fb5).
            if (Error e = records(scripts, size_t(entry), "ToolbarData", bytes, size))
                return e;
            if (bytes.size() < 20)
                return Error::fail(name + " has no record");
            out.corner = {int16_t(le16(bytes, 0)), int16_t(le16(bytes, 2))};
            out.downX = int32_t(le32(bytes, 8));
            out.stepEvery = le32(bytes, 12);
            out.step = int32_t(le32(bytes, 16));
        } else if (kind == kMainMenu || kind == kSuspectsAndClues) {
            // A picture, its file, its point and its depth.
            if (Error e = records(scripts, size_t(entry), "Picture", bytes, size))
                return e;
            if (bytes.size() >= 10)
                (kind == kMainMenu ? out.mainMenu : out.suspectsAndClues) =
                    ScenePiece{{le16(bytes, 0), le16(bytes, 2)},
                               out.corner.x + int16_t(le16(bytes, 4)),
                               out.corner.y + int16_t(le16(bytes, 6)),
                               le16(bytes, 8),
                               name};
        } else if (kind == kSlots) {
            // The empty and full slots' pictures, the four slots' points, the slots' depth and the items'.
            if (Error e = records(scripts, size_t(entry), "InventorySlots", bytes, size))
                return e;
            if (bytes.size() < 28)
                return Error::fail(name + " has no record");
            out.emptySlot = {le16(bytes, 0), le16(bytes, 2)};
            out.fullSlot = {le16(bytes, 4), le16(bytes, 6)};
            for (size_t i = 0; i < out.slots.size(); ++i)
                out.slots[i] = {out.corner.x + int16_t(le16(bytes, 8 + i * 4)),
                                out.corner.y + int16_t(le16(bytes, 10 + i * 4))};
            out.slotDepth = le16(bytes, 24);
            out.itemDepth = le16(bytes, 26);
        } else if (kind == kMysteryMachine || kind == kSnackBox) {
            if (Error e = toolbarAnimation(scripts, entry, out.corner, kind == kSnackBox ? snackBox : mysteryMachine))
                return e;
        } else if (kind == kDigits) {
            // Each a number, a picture and its file, and two numbers not known, 0 to 9 in turn.
            if (Error e = records(scripts, size_t(entry), "RawPictureList", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                out.digits.push_back({le16(bytes, r + 2), le16(bytes, r + 4)});
        } else if (kind == kScrappy) {
            // As a scene's characters: the Avatar, a point and a depth.
            if (Error e = records(scripts, size_t(entry), "AvatarInstance", bytes, size))
                return e;
            const int avatar = bytes.size() >= 10 ? scripts.entryNamed(le32(bytes, 0)) : -1;
            if (avatar < 0)
                return Error::fail(name + " names no Avatar");
            if (Error e = character(scripts, avatar, scrappy))
                return e;
            scrappy.mark = kStandingMark;
            scrappy.character = true;
            scrappy.x = out.corner.x + int16_t(le16(bytes, 4));
            scrappy.y = out.corner.y + int16_t(le16(bytes, 6));
            scrappy.depth = le16(bytes, 8);
            scrappy.from = scripts.entries()[size_t(avatar)].name;
        } else if (kind == kDiary) {
            // A picture, its file and its point, with no depth: drawn at the slots' depth.
            if (Error e = records(scripts, size_t(entry), "PictureWithoutLayer", bytes, size))
                return e;
            if (bytes.size() >= 8)
                out.diary = ScenePiece{{le16(bytes, 0), le16(bytes, 2)},
                                       out.corner.x + int16_t(le16(bytes, 4)),
                                       out.corner.y + int16_t(le16(bytes, 6)),
                                       out.slotDepth,
                                       name};
        } else if (kind == kItem) {
            // The item's number, then its picture and the picture's file.
            if (Error e = records(scripts, size_t(entry), "InventoryData", bytes, size))
                return e;
            if (bytes.size() >= 8)
                out.items[le32(bytes, 0)] = {le16(bytes, 4), le16(bytes, 6)};
        }
    }
    snackBox.mark = kCountMark;
    mysteryMachine.mark = kVanMark;
    for (SceneActor *a : {&mysteryMachine, &snackBox, &scrappy}) {
        if (a->animation < 0)
            continue;
        if (a == &snackBox)
            out.snackBox = int(out.animations.size());
        if (a == &mysteryMachine)
            out.van = int(out.animations.size());
        out.animations.push_back(*a);
    }
    return {};
}

} // namespace

Error animationStill(const ScriptAnimation &animation, uint16_t mark, std::vector<ScenePiece> &out) {
    out.clear();
    size_t first = 0;
    if (mark != 0) {
        while (first < animation.frames.size() && animation.frames[first].mark != mark)
            ++first;
        if (first == animation.frames.size())
            return Error::fail(animation.name + " has no part " + std::to_string(mark));
    }
    struct Layer {
        bool shown = false;
        ScenePiece piece;
    };
    std::vector<Layer> layers(animation.layers);
    for (size_t f = first; f < animation.frames.size(); ++f) {
        const AnimationFrame &frame = animation.frames[f];
        if (f > first && frame.mark != 0)
            break;
        for (const AnimationLayerChange &c : frame.layers) {
            Layer &l = layers[c.layer];
            l.shown = c.shown;
            l.piece.x = c.x;
            l.piece.y = c.y;
            if (c.newPicture)
                l.piece.picture = c.picture;
        }
        // A part may move on from its first picture at once, and end
        // emptied: its first frame that shows anything is the still.
        if (std::any_of(layers.begin(), layers.end(), [](const Layer &l) { return l.shown; }))
            break;
    }
    for (const Layer &l : layers)
        if (l.shown)
            out.push_back(l.piece);
    return {};
}

Error readSceneLayout(const ScriptFile &scripts, size_t index, SceneLayout &out) {
    out = {};
    // A GenericScene, or the camp's GameCenterScene, names its
    // CommonInteractionScene first.
    if (index < scripts.entries().size() && scripts.classOf(index).name != "CommonInteractionScene") {
        std::vector<uint8_t> bytes;
        if (Error e = scripts.read(index, bytes))
            return e;
        const int common = bytes.size() >= 4 ? scripts.entryNamed(le32(bytes, 0)) : -1;
        if (common < 0 || scripts.classOf(size_t(common)).name != "CommonInteractionScene")
            return Error::fail(scripts.entries()[index].name + " is a " + scripts.classOf(index).name +
                               ", which names no CommonInteractionScene first");
        index = size_t(common);
    }
    std::vector<uint8_t> scene;
    size_t sceneSize = 0;
    if (Error e = records(scripts, index, "CommonInteractionScene", scene, sceneSize))
        return e;

    bool hasBackground = false;
    for (size_t at = 0; at + sceneSize <= scene.size(); at += sceneSize) {
        const uint16_t kind = le16(scene, at);
        if (kind == kBackground) {
            out.background = {le16(scene, at + 2), le16(scene, at + 4)};
            hasBackground = true;
            continue;
        }
        if (kind == kMusic) {
            out.music = ResourceRef{le16(scene, at + 2), le16(scene, at + 4)};
            continue;
        }
        if (kind == kToolbar) {
            const int toolbar = scripts.entryNamed(le32(scene, at + 2));
            if (toolbar < 0)
                continue;
            if (Error e = readToolbar(scripts, size_t(toolbar), out.toolbar.emplace()))
                return e;
            continue;
        }
        if (kind == kFirstArrival || kind == kFright) {
            // The game keeps -1 for none (0x437278, 0x43e728).
            const uint32_t number = le32(scene, at + 2);
            if (number != 0xffffffffu)
                (kind == kFirstArrival ? out.firstArrival : out.fright) = number;
            continue;
        }
        if (kind != kCharacters && kind != kClickables && kind != kPictureObjects && kind != kAnimatingObjects &&
            kind != kGangIdleLines && kind != kGangIdleSequences && kind != kIdleLines && kind != kIdleSequences &&
            kind != kWrongItemLines && kind != kSequenceSet && kind != kEntrances && kind != kDepartures &&
            kind != kFirstEntrances && kind != kFirstDepartures && kind != kLogic && kind != kStartup &&
            kind != kExits && kind != kObjectSequences)
            continue;
        const int list = scripts.entryNamed(le32(scene, at + 2));
        if (list < 0)
            continue;
        const std::string &listName = scripts.entries()[size_t(list)].name;
        std::vector<uint8_t> bytes;
        size_t size = 0;
        if (kind == kIdleLines || kind == kGangIdleLines || kind == kWrongItemLines) {
            // Who, then the sound and its file.
            if (Error e = records(scripts, size_t(list), "CharacterWithSound", bytes, size))
                return e;
            std::vector<IdleLine> &lines = kind == kIdleLines       ? out.idleLines
                                           : kind == kGangIdleLines ? out.gangIdleLines
                                                                    : out.wrongItemLines;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                lines.push_back({le16(bytes, r), {le16(bytes, r + 4), le16(bytes, r + 6)}});
        } else if (kind == kIdleSequences || kind == kGangIdleSequences) {
            if (Error e = records(scripts, size_t(list), "SequenceIDs", bytes, size))
                return e;
            std::vector<uint32_t> &numbers = kind == kIdleSequences ? out.idleSequences : out.gangIdleSequences;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                numbers.push_back(le32(bytes, r));
        } else if (kind == kExits) {
            // Its place, its box, its depth, its help line and the cursor over it (0x435701, 0x4316f0).
            if (Error e = records(scripts, size_t(list), "ExitMolecule", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                out.exits.push_back({le32(bytes, r), int16_t(le16(bytes, r + 4)), int16_t(le16(bytes, r + 6)),
                                     int16_t(le16(bytes, r + 8)), int16_t(le16(bytes, r + 10)), le16(bytes, r + 12),
                                     le32(bytes, r + 18), line(bytes, r + 14)});
            }
        } else if (kind == kLogic || kind == kStartup) {
            if (Error e = records(scripts, size_t(list), "LogicStatementPool", bytes, size))
                return e;
            std::vector<LogicStatement> &pool = kind == kLogic ? out.logic : out.startup;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                const int statement = scripts.entryNamed(le32(bytes, r));
                std::vector<uint8_t> terms;
                size_t termSize = 0;
                if (statement < 0)
                    continue;
                if (Error e = records(scripts, size_t(statement), "LogicStatement", terms, termSize))
                    return e;
                LogicStatement &l = pool.emplace_back();
                l.name = scripts.entries()[size_t(statement)].name;
                for (size_t t = 0; t + termSize <= terms.size(); t += termSize)
                    l.terms.push_back({le16(terms, t), le32(terms, t + 2)});
            }
        } else if (kind == kEntrances || kind == kDepartures) {
            // A place, and the sequence's number (0x435b75, 0x435d4d).
            if (Error e = records(scripts, size_t(list), "ExitSequenceSet", bytes, size))
                return e;
            std::vector<PlaceSequence> &by = kind == kEntrances ? out.entrances : out.departures;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                by.push_back({le32(bytes, r), le32(bytes, r + 4)});
        } else if (kind == kFirstEntrances || kind == kFirstDepartures) {
            // A place, and its flag (0x435c15, 0x435cb1).
            if (Error e = records(scripts, size_t(list), "SceneAndGameState", bytes, size))
                return e;
            std::vector<PlaceFlag> &by = kind == kFirstEntrances ? out.firstEntrances : out.firstDepartures;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                by.push_back({le32(bytes, r), le32(bytes, r + 4)});
        } else if (kind == kObjectSequences) {
            // An object's number, and a sequence's (0x436723).
            if (Error e = records(scripts, size_t(list), "ObjectAndSequence", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                out.objectSequences.push_back({le32(bytes, r), le32(bytes, r + 4)});
        } else if (kind == kSequenceSet) {
            if (Error e = records(scripts, size_t(list), "SequenceSet", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size)
                out.sequences.push_back({le32(bytes, r), scripts.entryNamed(le32(bytes, r + 4))});
        } else if (kind == kPictureObjects) {
            // Its number, picture, depth, point, help line and cursor (0x4360b1).
            if (Error e = records(scripts, size_t(list), "PictureObject", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                SceneActor a;
                a.number = le32(bytes, r);
                a.numbered = true;
                a.picture = {le16(bytes, r + 4), le16(bytes, r + 6)};
                a.x = int16_t(le16(bytes, r + 10));
                a.y = int16_t(le16(bytes, r + 12));
                a.depth = le16(bytes, r + 8);
                a.cursor = le32(bytes, r + 18);
                a.help = line(bytes, r + 14);
                a.from = listName + " " + std::to_string(le32(bytes, r));
                out.actors.push_back(a);
            }
        } else if (kind == kAnimatingObjects) {
            // Its number, its depth, its animation, played from its first
            // frame, and its cursor (0x4362a8, 0x436407).
            if (Error e = records(scripts, size_t(list), "AnimationObject", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                SceneActor a;
                a.animation = scripts.entryNamed(le32(bytes, r + 6));
                if (a.animation < 0)
                    continue;
                a.number = le32(bytes, r);
                a.numbered = true;
                a.depth = le16(bytes, r + 4);
                a.cursor = le32(bytes, r + 10);
                a.from = scripts.entries()[size_t(a.animation)].name;
                out.actors.push_back(a);
            }
        } else if (kind == kClickables) {
            // Its number, its depth, how many parts a click plays, and its animation (0x431d30).
            if (Error e = records(scripts, size_t(list), "Clickable", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                SceneActor a;
                a.animation = scripts.entryNamed(le32(bytes, r + 8));
                if (a.animation < 0)
                    continue;
                a.number = le32(bytes, r);
                a.clickable = true;
                a.clickParts = le16(bytes, r + 6);
                a.mark = kClickableStillMark;
                a.cursor = kPawCursor;
                a.depth = le16(bytes, r + 4);
                a.from = scripts.entries()[size_t(a.animation)].name;
                out.actors.push_back(a);
            }
        } else if (kind == kCharacters) {
            // The character, their point and depth, and their dialog.
            if (Error e = records(scripts, size_t(list), "AvatarInstance", bytes, size))
                return e;
            for (size_t r = 0; r + size <= bytes.size(); r += size) {
                const int avatar = scripts.entryNamed(le32(bytes, r));
                if (avatar < 0)
                    continue;
                SceneActor a;
                if (Error e = character(scripts, avatar, a))
                    return e;
                if (a.animation < 0)
                    continue;
                a.mark = kStandingMark;
                a.character = true;
                a.cursor = kPawCursor;
                a.x = int16_t(le16(bytes, r + 4));
                a.y = int16_t(le16(bytes, r + 6));
                a.depth = le16(bytes, r + 8);
                a.from = scripts.entries()[size_t(avatar)].name;
                // What they say when clicked, each with the part they play saying it (0x42ed14, 0x42ed3f).
                const int dialog = scripts.entryNamed(le32(bytes, r + 10));
                std::vector<uint8_t> lines;
                size_t lineSize = 0;
                if (dialog >= 0 && !records(scripts, size_t(dialog), "Dialog", lines, lineSize))
                    for (size_t l = 0; l + 8 <= lines.size(); l += lineSize)
                        if (const std::optional<ResourceRef> said = line(lines, l + 4))
                            a.clickLines.push_back({le16(lines, l), *said});
                out.actors.push_back(a);
            }
        }
    }
    if (!hasBackground)
        return Error::fail(scripts.entries()[index].name + " names no background");
    return {};
}

Error readSequence(const ScriptFile &scripts, size_t index, std::vector<SequenceStep> &out) {
    out.clear();
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, index, "Sequence", bytes, size))
        return e;
    for (size_t at = 0; at + size <= bytes.size(); at += size)
        out.push_back({le16(bytes, at), le16(bytes, at + 2), le16(bytes, at + 4), le32(bytes, at + 2)});
    return {};
}

Error readSceneStill(const ScriptFile &scripts, size_t index, SceneStill &out) {
    out = {};
    SceneLayout layout;
    if (Error e = readSceneLayout(scripts, index, layout))
        return e;
    out.background = layout.background;
    for (const SceneActor &a : layout.actors) {
        if (a.animation < 0) {
            out.pieces.push_back({a.picture, a.x, a.y, a.depth, a.from});
            continue;
        }
        ScriptAnimation animation;
        if (Error e = scripts.readAnimation(size_t(a.animation), animation))
            return e;
        std::vector<ScenePiece> layers;
        if (Error e = animationStill(animation, a.mark, layers))
            return e;
        for (ScenePiece &p : layers)
            out.pieces.push_back({p.picture, p.x + a.x, p.y + a.y, a.depth, a.from});
    }
    std::stable_sort(out.pieces.begin(), out.pieces.end(),
                     [](const ScenePiece &a, const ScenePiece &b) { return a.depth < b.depth; });
    return {};
}

Error readCursors(const ScriptFile &scripts, std::vector<GameCursor> &out) {
    // The game makes the rest still cursors, of their first picture (0x43d2a9, 0x425600).
    constexpr uint32_t kFirstAnimatingCursor = 151;
    out.clear();
    const int set = scripts.find("theGameCursors");
    if (set < 0)
        return Error::fail("no theGameCursors");
    std::vector<uint8_t> refs;
    size_t refSize = 0;
    if (Error e = records(scripts, size_t(set), "CursorSet", refs, refSize))
        return e;
    for (size_t r = 0; r + refSize <= refs.size(); r += refSize) {
        const int entry = scripts.entryNamed(le32(refs, r));
        std::vector<uint8_t> bytes;
        size_t size = 0;
        if (entry < 0)
            continue;
        if (Error e = records(scripts, size_t(entry), "Cursor", bytes, size))
            return e;
        if (bytes.size() < 16)
            return Error::fail(scripts.entries()[size_t(entry)].name + " is too short");
        // Its number, its point, how long each picture shows, its
        // pictures, and a sound or none (the help cursor's).
        GameCursor &c = out.emplace_back();
        c.number = le32(bytes, 0);
        c.hotX = le16(bytes, 4);
        c.hotY = le16(bytes, 6);
        // Only an animating cursor is given its sound (0x43d29c).
        if (c.number >= kFirstAnimatingCursor) {
            c.every = le32(bytes, 8);
            if (bytes.size() >= 20)
                c.sound = line(bytes, 16);
        }
        const int pictures = scripts.entryNamed(le32(bytes, 12));
        std::vector<uint8_t> refBytes;
        size_t pictureSize = 0;
        if (pictures < 0)
            continue;
        if (Error e = records(scripts, size_t(pictures), "RawPicture", refBytes, pictureSize))
            return e;
        for (size_t p = 0; p + pictureSize <= refBytes.size(); p += pictureSize)
            c.pictures.push_back({le16(refBytes, p), le16(refBytes, p + 2)});
    }
    return {};
}

Error readNoSnackLines(const ScriptFile &scripts, std::vector<ResourceRef> &out) {
    out.clear();
    const int index = scripts.find("theCommonApplicationData");
    if (index < 0)
        return Error::fail("no theCommonApplicationData");
    std::vector<uint8_t> bytes;
    if (Error e = scripts.read(size_t(index), bytes))
        return e;
    if (bytes.size() < 4)
        return Error::fail("theCommonApplicationData is too short");
    const int pool = scripts.entryNamed(le32(bytes, 0));
    if (pool < 0)
        return {};
    std::vector<uint8_t> lines;
    size_t size = 0;
    if (Error e = records(scripts, size_t(pool), "Sound", lines, size))
        return e;
    for (size_t r = 0; r + size <= lines.size(); r += size)
        out.push_back({le16(lines, r), le16(lines, r + 2)});
    return {};
}

Error readFrightChances(const ScriptFile &scripts, FrightChances &out) {
    const int index = scripts.find("theCommonApplicationData");
    if (index < 0)
        return Error::fail("no theCommonApplicationData");
    std::vector<uint8_t> bytes;
    if (Error e = scripts.read(size_t(index), bytes))
        return e;
    if (bytes.size() < 16)
        return Error::fail("theCommonApplicationData is too short");
    for (size_t level = 0; level < out.size(); ++level)
        out[level] = le32(bytes, 4 + level * 4);
    return {};
}

Error readMainMenuSound(const ScriptFile &scripts, std::optional<ResourceRef> &out) {
    out.reset();
    const int index = scripts.find("theCommonApplicationData");
    if (index < 0)
        return Error::fail("no theCommonApplicationData");
    std::vector<uint8_t> bytes;
    if (Error e = scripts.read(size_t(index), bytes))
        return e;
    if (bytes.size() < 20)
        return Error::fail("theCommonApplicationData is too short");
    out = line(bytes, 16);
    return {};
}

namespace {

// A `ThreeStateButton` list's buttons: an id, a depth, a point, three
// pictures, and a cursor (0x43871e).
Error screenButtons(const ScriptFile &scripts, int index, std::vector<ScreenButton> &out) {
    if (index < 0)
        return Error::fail("a screen names no buttons");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "ThreeStateButton", bytes, size))
        return e;
    if (size < 26)
        return Error::fail("ThreeStateButton records are too short");
    for (size_t r = 0; r + size <= bytes.size(); r += size) {
        ScreenButton &b = out.emplace_back();
        b.id = le32(bytes, r);
        b.depth = le16(bytes, r + 4);
        b.x = int16_t(le16(bytes, r + 6));
        b.y = int16_t(le16(bytes, r + 8));
        // Normal, pressed, then over it (0x431d30).
        b.normal = line(bytes, r + 10);
        b.pressed = line(bytes, r + 14);
        b.hover = line(bytes, r + 18);
        b.cursor = le32(bytes, r + 22);
    }
    return {};
}

// The entries a `SuspectList` or a `ClueList` names, each at its records' second byte.
Error listed(const ScriptFile &scripts, const char *name, const char *className, std::vector<int> &out) {
    const int index = scripts.find(name);
    if (index < 0)
        return Error::fail(std::string("no ") + name);
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), className, bytes, size))
        return e;
    for (size_t r = 0; r + 6 <= bytes.size() && r + size <= bytes.size(); r += size)
        out.push_back(scripts.entryNamed(le32(bytes, r + 2)));
    return {};
}

Error sounds(const ScriptFile &scripts, int index, std::vector<ResourceRef> &out) {
    if (index < 0)
        return {};
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "Sound", bytes, size))
        return e;
    for (size_t r = 0; r + size <= bytes.size(); r += size)
        out.push_back({le16(bytes, r), le16(bytes, r + 2)});
    return {};
}

// A `Picture`: a picture and its file, a point and a depth.
Error picture(const ScriptFile &scripts, int index, ScenePiece &out) {
    if (index < 0)
        return Error::fail("a screen names no picture");
    std::vector<uint8_t> t;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "Picture", t, size))
        return e;
    if (t.size() < 10)
        return Error::fail(scripts.entries()[size_t(index)].name + " is too short");
    out = {{le16(t, 0), le16(t, 2)},
           int16_t(le16(t, 4)),
           int16_t(le16(t, 6)),
           le16(t, 8),
           scripts.entries()[size_t(index)].name};
    return {};
}

} // namespace

Error readSuspectsAndClues(const ScriptFile &scripts, SuspectsAndClues &out) {
    out = {};
    const int index = scripts.find("theSuspectsAndCluesScene");
    if (index < 0)
        return Error::fail("no theSuspectsAndCluesScene");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "SuspectsAndCluesScene", bytes, size))
        return e;
    if (bytes.size() < 32)
        return Error::fail("theSuspectsAndCluesScene is too short");
    // Its background, its music, which the board doesn't play, its two
    // lines on coming in, its buttons, its idle lines, and how long it
    // waits to say one (0x45d621, 0x45e427, 0x45e2c4, 0x45e461, 0x45e4ca).
    out.background = {le16(bytes, 0), le16(bytes, 2)};
    out.enterLine = line(bytes, 8);
    out.finaleLine = line(bytes, 12);
    if (Error e = screenButtons(scripts, scripts.entryNamed(le32(bytes, 16)), out.buttons))
        return e;
    if (Error e = sounds(scripts, scripts.entryNamed(le32(bytes, 20)), out.idleLines))
        return e;
    if (Error e = sounds(scripts, scripts.entryNamed(le32(bytes, 24)), out.finalIdleLines))
        return e;
    out.idleEvery = le32(bytes, 28);

    std::vector<int> entries;
    if (Error e = listed(scripts, "theSuspects", "SuspectList", entries))
        return e;
    for (const int entry : entries) {
        std::vector<uint8_t> s;
        if (entry < 0)
            continue;
        if (Error e = records(scripts, size_t(entry), "SuspectInformation", s, size))
            return e;
        if (s.size() < 12)
            return Error::fail(scripts.entries()[size_t(entry)].name + " is too short");
        out.suspects.push_back({le32(s, 0), le32(s, 4), line(s, 8)});
    }

    entries.clear();
    if (Error e = listed(scripts, "theClues", "ClueList", entries))
        return e;
    for (const int entry : entries) {
        std::vector<uint8_t> c;
        if (entry < 0)
            continue;
        if (Error e = records(scripts, size_t(entry), "ClueInformation", c, size))
            return e;
        if (c.size() < 32)
            return Error::fail(scripts.entries()[size_t(entry)].name + " is too short");
        // Its id, its suspect, its pictures as a button's, its text, its
        // line, and the levels it is given at (0x45daab, 0x45e920,
        // 0x45e851, 0x4015f1).
        Clue &clue = out.clues.emplace_back();
        clue.id = le32(c, 0);
        clue.suspect = le32(c, 4);
        clue.normal = line(c, 8);
        clue.pressed = line(c, 12);
        clue.hover = line(c, 16);
        clue.line = line(c, 24);
        clue.levels = le32(c, 28);
        if (Error e = picture(scripts, scripts.entryNamed(le32(c, 20)), clue.text))
            return e;
    }
    return {};
}

Error readDiary(const ScriptFile &scripts, Diary &out) {
    out = {};
    const int index = scripts.find("theDiaryScene");
    if (index < 0)
        return Error::fail("no theDiaryScene");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "DiaryScene", bytes, size))
        return e;
    if (bytes.size() < 16)
        return Error::fail("theDiaryScene is too short");
    // Its first number isn't read; then its buttons, its book, and its
    // pages (0x449e88, 0x449fd9, 0x449fc5).
    if (Error e = screenButtons(scripts, scripts.entryNamed(le32(bytes, 4)), out.buttons))
        return e;
    SceneActor book;
    const int instance = scripts.entryNamed(le32(bytes, 8));
    if (instance < 0)
        return Error::fail("theDiaryScene names no book");
    if (Error e = toolbarAnimation(scripts, instance, {}, book))
        return e;
    out.animation = book.animation;
    out.x = book.x;
    out.y = book.y;
    out.depth = book.depth;
    const int pages = scripts.entryNamed(le32(bytes, 12));
    std::vector<uint8_t> p;
    if (pages < 0)
        return Error::fail("theDiaryScene names no pages");
    if (Error e = records(scripts, size_t(pages), "PageSetList", p, size))
        return e;
    // Each record's second number is its spread's mark (0x449d55); the rest aren't read.
    for (size_t r = 0; r + size <= p.size(); r += size)
        out.pages.push_back(le16(p, r + 2));
    if (out.pages.empty())
        return Error::fail("theDiaryScene has no pages");
    return {};
}

Error readLargeMap(const ScriptFile &scripts, LargeMap &out) {
    out = {};
    const int index = scripts.find("theMapScene");
    if (index < 0)
        return Error::fail("no theMapScene");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "MapScene", bytes, size))
        return e;
    if (bytes.size() < 24)
        return Error::fail("theMapScene is too short");
    // Its five maps, then its buttons (0x44a203).
    for (size_t m = 0; m < out.maps.size(); ++m)
        if (Error e = picture(scripts, scripts.entryNamed(le32(bytes, m * 4)), out.maps[m]))
            return e;
    return screenButtons(scripts, scripts.entryNamed(le32(bytes, 20)), out.buttons);
}

namespace {

// A `Location` or `Offset` list: two s16 a row.
Error points(const ScriptFile &scripts, int index, const char *className, std::vector<ScreenPoint> &out) {
    if (index < 0)
        return Error::fail(std::string("no ") + className);
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), className, bytes, size))
        return e;
    for (size_t r = 0; r + 4 <= bytes.size() && r + size <= bytes.size(); r += size)
        out.push_back({int16_t(le16(bytes, r)), int16_t(le16(bytes, r + 2))});
    return {};
}

// An `ActivityScene`'s records: a kind, then its value (0x439010).
Error activity(const ScriptFile &scripts, int index, ActivityScene &out) {
    if (index < 0)
        return Error::fail("a puzzle names no ActivityScene");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "ActivityScene", bytes, size))
        return e;
    for (size_t r = 0; r + 6 <= bytes.size() && r + size <= bytes.size(); r += size) {
        switch (le16(bytes, r)) {
        case 0:
            if (Error e = screenButtons(scripts, scripts.entryNamed(le32(bytes, r + 2)), out.buttons))
                return e;
            break;
        case 1:
            out.background = {le16(bytes, r + 2), le16(bytes, r + 4)};
            break;
        case 2:
            out.music = line(bytes, r + 2);
            break;
        case 3:
            out.backTo = le32(bytes, r + 2);
            break;
        default:
            break;
        }
    }
    return {};
}

ResourceRef ref(const std::vector<uint8_t> &bytes, size_t at) {
    return {le16(bytes, at), le16(bytes, at + 2)};
}

} // namespace

Error readDoorPuzzle(const ScriptFile &scripts, uint32_t level, DoorPuzzle &out) {
    out = {};
    const int index = scripts.find("theSphinxDoorPuzzleScene");
    if (index < 0)
        return Error::fail("no theSphinxDoorPuzzleScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "SphinxDoorPuzzleScene", scene, size))
        return e;
    if (scene.size() < 36)
        return Error::fail("theSphinxDoorPuzzleScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    out.right = line(scene, 8);
    out.wrong = line(scene, 12);
    out.rollover = line(scene, 16);
    out.firstLine = line(scene, 20);
    out.secondLine = line(scene, 24);
    for (size_t at : {28, 32})
        if (const std::optional<ResourceRef> l = line(scene, at))
            out.wrongLines.push_back(*l);

    std::vector<uint8_t> levels;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 4))), "SphinxDoorPuzzleLevel", levels, size))
        return e;
    if ((level + 1) * size > levels.size() || size < 12)
        return Error::fail("sdpLevels has no level " + std::to_string(level));
    const size_t row = level * size;
    std::vector<uint8_t> list;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(levels, row))), "SphinxDoorPuzzleHieroglyphList",
                          list, size))
        return e;
    for (size_t r = 0; r + 4 <= list.size(); r += size) {
        std::vector<uint8_t> h;
        size_t hSize = 0;
        if (Error e =
                records(scripts, size_t(scripts.entryNamed(le32(list, r))), "SphinxDoorPuzzleHieroglyph", h, hSize))
            return e;
        if (h.size() < 20)
            return Error::fail("a SphinxDoorPuzzleHieroglyph is too short");
        // Off it, held down, over it, then on the stone (0x45b450 to 0x45b46c, 0x45b1b6).
        out.hieroglyphs.push_back(
            {le32(h, 0), ref(h, 4), ref(h, 8), ref(h, 12), ref(h, 16), scripts.entryNamed(le32(list, r))});
    }
    if (Error e = points(scripts, scripts.entryNamed(le32(levels, row + 4)), "Location", out.places))
        return e;
    std::vector<uint8_t> stone;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(levels, row + 8))), "SphinxDoorPuzzleRosettaStone",
                          stone, size))
        return e;
    if (stone.size() < 16)
        return Error::fail("a SphinxDoorPuzzleRosettaStone is too short");
    out.stoneShows = le32(stone, 0);
    out.stone = {int16_t(le16(stone, 12)), int16_t(le16(stone, 14))};
    return points(scripts, scripts.entryNamed(le32(stone, 4)), "Offset", out.stoneOffsets);
}

Error readBottleGame(const ScriptFile &scripts, uint32_t level, BottleGame &out) {
    out = {};
    const int index = scripts.find("thePizzeriaFountainScene");
    if (index < 0)
        return Error::fail("no thePizzeriaFountainScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "PizzeriaFountainScene", scene, size))
        return e;
    if (scene.size() < 28)
        return Error::fail("thePizzeriaFountainScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    out.firstLine = line(scene, 8);
    out.wrongLine = line(scene, 12);
    out.winLine = line(scene, 16);
    for (size_t at : {20, 24})
        if (const std::optional<ResourceRef> l = line(scene, at))
            out.leaveLines.push_back(*l);

    std::vector<uint8_t> levels;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 4))), "PizzeriaFountainLevel", levels, size))
        return e;
    if ((level + 1) * size > levels.size() || size < 12)
        return Error::fail("pfLevels has no level " + std::to_string(level));
    const size_t row = level * size;
    out.song = line(levels, row + 8);
    std::vector<uint8_t> list;
    if (Error e =
            records(scripts, size_t(scripts.entryNamed(le32(levels, row))), "PizzeriaFountainBottleList", list, size))
        return e;
    // Six, whatever the list holds (0x45441c).
    for (size_t r = 0; r + 4 <= list.size() && out.bottles.size() < 6; r += size) {
        std::vector<uint8_t> b;
        size_t bSize = 0;
        if (Error e = records(scripts, size_t(scripts.entryNamed(le32(list, r))), "PizzeriaFountainBottle", b, bSize))
            return e;
        if (b.size() < 12)
            return Error::fail("a PizzeriaFountainBottle is too short");
        out.bottles.push_back({le32(b, 0), scripts.entryNamed(le32(b, 4)), line(b, 8)});
    }
    std::vector<uint8_t> tune;
    if (Error e =
            records(scripts, size_t(scripts.entryNamed(le32(levels, row + 4))), "PizzeriaFountainSequence", tune, size))
        return e;
    for (size_t r = 0; r + 4 <= tune.size(); r += size)
        out.tune.push_back(le32(tune, r));
    return {};
}

Error readMiniComputer(const ScriptFile &scripts, uint32_t level, MiniComputer &out) {
    out = {};
    const int index = scripts.find("theMiniComputerGameScene");
    if (index < 0)
        return Error::fail("no theMiniComputerGameScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "MiniComputerGameScene", scene, size))
        return e;
    if (scene.size() < 72)
        return Error::fail("theMiniComputerGameScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    out.centre = {int16_t(le16(scene, 4)), int16_t(le16(scene, 6))};
    out.highlight = line(scene, 20);
    // Offset 24, the background again, has no reader.
    out.firstLine = line(scene, 28);
    for (size_t at : {32, 36})
        if (const std::optional<ResourceRef> l = line(scene, at))
            out.idleLines.push_back(*l);
    out.solvedLine = line(scene, 44);
    out.pickUp = line(scene, 48);
    out.putDown = line(scene, 52);
    out.left = line(scene, 56);
    out.right = line(scene, 60);
    out.test = line(scene, 64);
    out.quit = line(scene, 68);

    std::vector<uint8_t> wrong;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 40))), "Sound", wrong, size))
        return e;
    for (size_t r = 0; r + 4 <= wrong.size(); r += size)
        if (const std::optional<ResourceRef> l = line(wrong, r))
            out.wrongLines.push_back(*l);

    std::vector<uint8_t> levels;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 8))), "MiniComputerGameLevel", levels, size))
        return e;
    if ((level + 1) * size > levels.size() || size < 4)
        return Error::fail("mcLevels has no level " + std::to_string(level));
    std::vector<uint8_t> list;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(levels, level * size))),
                          "MiniComputerGameLandmarkList", list, size))
        return e;
    for (size_t r = 0; r + 4 <= list.size(); r += size) {
        std::vector<uint8_t> l;
        size_t lSize = 0;
        if (Error e = records(scripts, size_t(scripts.entryNamed(le32(list, r))), "MiniComputerGameLandmark", l, lSize))
            return e;
        if (l.size() < 16)
            return Error::fail("a MiniComputerGameLandmark is too short");
        out.landmarks.push_back({ref(l, 0), ref(l, 4), le32(l, 8), le32(l, 12)});
    }

    // Every row of the list is a button (0x451cbc to 0x451d82).
    std::vector<uint8_t> buttons;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 12))), "ThreeStateButtonList", buttons, size))
        return e;
    for (size_t r = 0; r + 4 <= buttons.size(); r += size)
        if (Error e = screenButtons(scripts, scripts.entryNamed(le32(buttons, r)), out.gameButtons))
            return e;

    std::vector<uint8_t> boxes;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 16))), "MiniComputerGameSlot", boxes, size))
        return e;
    for (size_t r = 0; r + 8 <= boxes.size(); r += size)
        out.boxes.push_back({{int16_t(le16(boxes, r)), int16_t(le16(boxes, r + 2))},
                             {int16_t(le16(boxes, r + 4)), int16_t(le16(boxes, r + 6))}});
    return {};
}

Error readRugGame(const ScriptFile &scripts, uint32_t level, RugGame &out) {
    out = {};
    const int index = scripts.find("theRugBoothGameScene");
    if (index < 0)
        return Error::fail("no theRugBoothGameScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "RugBoothGameScene", scene, size))
        return e;
    if (scene.size() < 12)
        return Error::fail("theRugBoothGameScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    std::vector<uint8_t> piles;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 4))), "RugBoothGameStack", piles, size))
        return e;
    for (size_t r = 0; r + 8 <= piles.size(); r += size)
        out.piles.push_back({le16(piles, r), {int16_t(le16(piles, r + 4)), int16_t(le16(piles, r + 6))}});

    std::vector<uint8_t> levels;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 8))), "RugBoothGameLevel", levels, size))
        return e;
    if ((level + 1) * size > levels.size() || size < 16)
        return Error::fail("rbgLevels has no level " + std::to_string(level));
    const size_t row = level * size;
    out.ropes = line(levels, row);
    out.ropesAt = {int16_t(le16(levels, row + 4)), int16_t(le16(levels, row + 6))};
    std::vector<uint8_t> list;
    if (Error e =
            records(scripts, size_t(scripts.entryNamed(le32(levels, row + 8))), "RugBoothGameRugList", list, size))
        return e;
    for (size_t r = 0; r + 4 <= list.size(); r += size) {
        std::vector<uint8_t> rug;
        size_t rugSize = 0;
        if (Error e = records(scripts, size_t(scripts.entryNamed(le32(list, r))), "RugBoothGameRug", rug, rugSize))
            return e;
        if (rug.size() < 8)
            return Error::fail("a RugBoothGameRug is too short");
        out.rugs.push_back({le32(rug, 0), scripts.entryNamed(le32(rug, 4))});
    }
    return points(scripts, scripts.entryNamed(le32(levels, row + 12)), "Offset", out.places);
}

namespace {

Error machinePrize(const ScriptFile &scripts, int index, MachinePrize &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (index < 0)
        return Error::fail("the prize machine names no prize");
    if (Error e = records(scripts, size_t(index), "RedemptionGamePrize", bytes, size))
        return e;
    if (bytes.size() < 16)
        return Error::fail("a RedemptionGamePrize is too short");
    out = {le32(bytes, 0),
           ref(bytes, 4),
           {int16_t(le16(bytes, 8)), int16_t(le16(bytes, 10))},
           scripts.entryNamed(le32(bytes, 12))};
    return {};
}

} // namespace

Error readPrizeMachine(const ScriptFile &scripts, uint32_t level, PrizeMachine &out) {
    out = {};
    const int index = scripts.find("theRedemptionGameScene");
    if (index < 0)
        return Error::fail("no theRedemptionGameScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "RedemptionGameScene", scene, size))
        return e;
    if (scene.size() < 104)
        return Error::fail("theRedemptionGameScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    MachinePrize *const prizes[] = {&out.scarab, &out.burger, &out.snacks, &out.sandburger, &out.statue};
    for (size_t p = 0; p < 5; ++p)
        if (Error e = machinePrize(scripts, scripts.entryNamed(le32(scene, 4 + 4 * p)), *prizes[p]))
            return e;
    std::vector<uint8_t> demos;
    if (Error e = records(scripts, size_t(scripts.entryNamed(le32(scene, 24))), "Label", demos, size))
        return e;
    for (size_t r = 0; r + 2 <= demos.size(); r += size)
        out.demos.push_back(le16(demos, r));
    out.starting = le16(scene, 28);
    out.anticlockwise = le16(scene, 32);
    out.clockwise = le16(scene, 36);
    out.won = le16(scene, 40);
    out.brokenDown = le16(scene, 44);
    out.lights = scripts.entryNamed(le32(scene, 48 + 4 * std::min(level, 2u)));
    out.slotFrom = {int16_t(le16(scene, 60)), int16_t(le16(scene, 62))};
    out.slotTo = {int16_t(le16(scene, 64)), int16_t(le16(scene, 66))};
    out.coinBlinks = le16(scene, 68);
    out.coinIn = le16(scene, 72);
    out.coinSign = scripts.entryNamed(le32(scene, 76));
    // Offset 84, the machine's idle sound, has no reader.
    out.noCoin = line(scene, 80);
    out.instructions = line(scene, 88);
    out.coinDrop = line(scene, 92);
    out.stopHit = line(scene, 96);
    out.lose = line(scene, 100);
    if (out.lights < 0 || out.coinSign < 0 || out.demos.empty())
        return Error::fail("the prize machine names no lights, coin sign or parts to show");
    return {};
}

namespace {

float leFloat(const std::vector<uint8_t> &bytes, size_t at) {
    return std::bit_cast<float>(le32(bytes, at));
}

ScreenPoint point(const std::vector<uint8_t> &bytes, size_t at) {
    return {int16_t(le16(bytes, at)), int16_t(le16(bytes, at + 2))};
}

// The entry `bytes` names at `at`, read as one record of `className`.
Error named(const ScriptFile &scripts, const std::vector<uint8_t> &bytes, size_t at, const char *className,
            std::vector<uint8_t> &out, size_t &size) {
    const int index = scripts.entryNamed(le32(bytes, at));
    if (index < 0)
        return Error::fail(std::string("no ") + className);
    return records(scripts, size_t(index), className, out, size);
}

Error labels(const ScriptFile &scripts, const std::vector<uint8_t> &bytes, size_t at, std::vector<uint16_t> &out) {
    std::vector<uint8_t> list;
    size_t size = 0;
    if (Error e = named(scripts, bytes, at, "Label", list, size))
        return e;
    for (size_t r = 0; r + 2 <= list.size(); r += size)
        out.push_back(le16(list, r));
    return {};
}

} // namespace

Error readPulleyPuzzle(const ScriptFile &scripts, uint32_t level, uint32_t set, PulleyPuzzle &out) {
    out = {};
    const int index = scripts.find("theBoatPuzzleGameScene");
    if (index < 0)
        return Error::fail("no theBoatPuzzleGameScene");
    std::vector<uint8_t> scene;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "BoatPuzzleScene", scene, size))
        return e;
    if (scene.size() < 40)
        return Error::fail("theBoatPuzzleGameScene is too short");
    if (Error e = activity(scripts, scripts.entryNamed(le32(scene, 0)), out.activity))
        return e;
    out.ishmael = scripts.entryNamed(le32(scene, 16));
    out.ropeMask = ref(scene, 20);
    out.ropeMaskAt = point(scene, 24);
    out.cloth = ref(scene, 28);
    out.clothAt = point(scene, 32);
    out.firstLine = line(scene, 36);

    std::vector<uint8_t> levels;
    if (Error e = named(scripts, scene, 4, "BoatPuzzleLevelList", levels, size))
        return e;
    if ((level + 1) * size > levels.size())
        return Error::fail("bpLevels has no level " + std::to_string(level));
    std::vector<uint8_t> sets;
    if (Error e = named(scripts, levels, level * size, "BoatPuzzleLevel", sets, size))
        return e;
    if ((set + 1) * size > sets.size() || size < 12)
        return Error::fail("a BoatPuzzleLevel has no set " + std::to_string(set));
    const size_t row = set * size;
    std::vector<uint8_t> counts;
    size_t countSize = 0;
    if (Error e = named(scripts, sets, row, "BoatPuzzleFishCount", counts, countSize))
        return e;
    std::vector<uint8_t> weights;
    size_t weightSize = 0;
    if (Error e = named(scripts, sets, row + 4, "BoatPuzzleCounterweightList", weights, weightSize))
        return e;
    // Only the first set's rope is read; the three name the same (0x4483c5).
    std::vector<uint8_t> rope;
    if (Error e = named(scripts, sets, 8, "BoatPuzzleRope", rope, size))
        return e;
    if (rope.size() < 16)
        return Error::fail("a BoatPuzzleRope is too short");
    out.rope = scripts.entryNamed(le32(rope, 0));
    if (Error e = labels(scripts, rope, 4, out.ropeUp))
        return e;
    if (Error e = labels(scripts, rope, 8, out.ropeDown))
        return e;
    out.ishmaelBelow = point(rope, 12);

    std::vector<uint8_t> piles;
    if (Error e = named(scripts, scene, 8, "BoatPuzzlePileOfFishList", piles, size))
        return e;
    for (size_t r = 0; r + 4 <= piles.size(); r += size) {
        std::vector<uint8_t> pile;
        size_t pileSize = 0;
        if (Error e = named(scripts, piles, r, "BoatPuzzlePileOfFish", pile, pileSize))
            return e;
        std::vector<uint8_t> fish;
        size_t fishSize = 0;
        if (pile.size() < 40)
            return Error::fail("a BoatPuzzlePileOfFish is too short");
        if (Error e = named(scripts, pile, 12, "BoatPuzzleFish", fish, fishSize))
            return e;
        if (fish.size() < 20)
            return Error::fail("a BoatPuzzleFish is too short");
        FishBasket &b = out.baskets.emplace_back();
        b.weight = leFloat(pile, 0);
        b.first = point(pile, 4);
        b.step = point(pile, 8);
        b.fish = {ref(fish, 0), le32(fish, 4), leFloat(fish, 8), line(fish, 12), line(fish, 16)};
        b.picture = ref(pile, 16);
        b.at = point(pile, 20);
        b.mask = ref(pile, 24);
        b.maskAt = point(pile, 28);
        b.label = ref(pile, 32);
        b.labelAt = point(pile, 36);
        const size_t n = out.baskets.size() - 1;
        b.count = (n + 1) * countSize <= counts.size() ? le32(counts, n * countSize) : 0;
    }

    std::vector<uint8_t> buckets;
    size_t bucketsSize = 0;
    if (Error e = named(scripts, scene, 12, "BoatPuzzleBucketList", buckets, bucketsSize))
        return e;
    // A barrel for each counterweight, row by row (0x44814f to 0x448265).
    for (size_t r = 0; r + 4 <= weights.size(); r += weightSize) {
        const size_t n = r / weightSize;
        if ((n + 1) * bucketsSize > buckets.size())
            return Error::fail("more counterweights than barrels");
        std::vector<uint8_t> bucket;
        std::vector<uint8_t> weight;
        size_t one = 0;
        if (Error e = named(scripts, buckets, n * bucketsSize, "BoatPuzzleBucket", bucket, one))
            return e;
        if (Error e = named(scripts, weights, r, "BoatPuzzleCounterweight", weight, one))
            return e;
        if (bucket.size() < 12 || weight.size() < 8)
            return Error::fail("a barrel or its counterweight is too short");
        out.barrels.push_back({scripts.entryNamed(le32(bucket, 0)), point(bucket, 4), point(bucket, 8), ref(weight, 0),
                               leFloat(weight, 4)});
    }
    if (out.rope < 0 || out.ishmael < 0 || out.barrels.empty())
        return Error::fail("the pulley puzzle names no rope, Ishmael or barrels");
    return {};
}

namespace {

Error placed(const ScriptFile &scripts, int index, PlacedAnimation &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (index < 0)
        return Error::fail("no AnimationInstance");
    if (Error e = records(scripts, size_t(index), "AnimationInstance", bytes, size))
        return e;
    if (bytes.size() < 10)
        return Error::fail("an AnimationInstance is too short");
    out = {scripts.entryNamed(le32(bytes, 0)), point(bytes, 4), le16(bytes, 8)};
    return {};
}

Error thrown(const ScriptFile &scripts, int index, Thrown &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (index < 0)
        return Error::fail("no PhysicsAnimationInstance");
    if (Error e = records(scripts, size_t(index), "PhysicsAnimationInstance", bytes, size))
        return e;
    if (bytes.size() < 28)
        return Error::fail("a PhysicsAnimationInstance is too short");
    out.risingLeast = int32_t(le32(bytes, 4));
    out.risingMost = int32_t(le32(bytes, 8));
    out.boxFrom = point(bytes, 12);
    out.boxTo = point(bytes, 16);
    out.sidewaysLeast = le32(bytes, 20);
    out.sidewaysMost = le32(bytes, 24);
    return placed(scripts, scripts.entryNamed(le32(bytes, 0)), out.look);
}

// The references in a list of kind-and-value rows, each at 2 (0x419e30).
Error keyedRefs(const ScriptFile &scripts, int index, const char *className, std::vector<uint32_t> &out) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (index < 0)
        return Error::fail(std::string("no ") + className);
    if (Error e = records(scripts, size_t(index), className, bytes, size))
        return e;
    for (size_t r = 0; r + 6 <= bytes.size(); r += size)
        out.push_back(le32(bytes, r + 2));
    return {};
}

} // namespace

Error readFruitStall(const ScriptFile &scripts, uint32_t level, FruitStall &out) {
    out = {};
    const int index = scripts.find("theFoodFightScene");
    if (index < 0)
        return Error::fail("no theFoodFightScene");
    std::vector<uint8_t> rows;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "FoodFightScene", rows, size))
        return e;
    const size_t byLevel = 2 + 2 * std::min(level, 2u);
    for (size_t r = 0; r + 10 <= rows.size() && r + size <= rows.size(); r += size) {
        const size_t v = r + 2;
        const int named = scripts.entryNamed(le32(rows, v));
        Error e;
        // Kinds by the constructor's switch (0x44cebc).
        switch (le16(rows, r)) {
        case 0:
            out.background = ref(rows, v);
            break;
        case 1:
            out.music = line(rows, v);
            break;
        case 2:
            e = picture(scripts, named, out.foreground);
            break;
        case 3:
            out.backTo = le32(rows, v);
            break;
        case 4:
            e = thrown(scripts, named, out.scooby);
            break;
        case 5:
            out.speed = leFloat(rows, v);
            break;
        case 6: {
            std::vector<uint32_t> fruit;
            e = keyedRefs(scripts, named, "FruitList", fruit);
            for (const uint32_t f : fruit)
                if (!e)
                    e = thrown(scripts, scripts.entryNamed(f), out.fruit.emplace_back());
            break;
        }
        case 7:
            out.throwRight = point(rows, v);
            break;
        case 8:
            out.throwLeft = point(rows, v);
            break;
        case 9:
            e = placed(scripts, named, out.leftCrow);
            break;
        case 10:
            e = placed(scripts, named, out.rightCrow);
            break;
        case 11: {
            std::vector<uint32_t> crows;
            e = keyedRefs(scripts, named, "TimerBirdList", crows);
            for (const uint32_t c : crows)
                if (!e)
                    e = placed(scripts, scripts.entryNamed(c), out.timerCrows.emplace_back());
            break;
        }
        case 12:
            out.timerMs = le16(rows, r + byLevel);
            break;
        case 13:
            out.gravity = float(le32(rows, v));
            break;
        case 14:
            out.tickMs = le32(rows, v);
            break;
        case 15:
            out.basketFrom = point(rows, v);
            out.basketTo = point(rows, v + 4);
            break;
        case 16: {
            std::vector<uint8_t> digits;
            size_t one = 0;
            if (named < 0)
                return Error::fail("no counter pictures");
            e = records(scripts, size_t(named), "RawPictureList", digits, one);
            for (size_t d = 0; !e && d + 6 <= digits.size(); d += one)
                out.digits.push_back(ref(digits, d + 2));
            break;
        }
        case 17:
            out.tensAt = point(rows, v);
            out.unitsAt = point(rows, v + 4);
            break;
        case 18:
            out.flightGapMs = le16(rows, r + byLevel);
            break;
        case 19:
            e = sounds(scripts, named, out.catchLines);
            break;
        case 20:
            e = sounds(scripts, named, out.catchSounds);
            break;
        case 23:
            out.firstLine = line(rows, v);
            break;
        case 24:
            e = screenButtons(scripts, named, out.buttons);
            break;
        default:
            // 21 and 22, Shaggy's lines and a time, which the scene keeps and never uses.
            break;
        }
        if (e)
            return e;
    }
    if (out.fruit.empty() || out.digits.size() < 10 || out.tickMs == 0 || out.scooby.look.animation < 0)
        return Error::fail("the fruit stall names no fruit, digits, tick or Scooby");
    return {};
}

namespace {

// The one record of the entry `name`, of class `className`, at least `least` bytes.
Error menuRecord(const ScriptFile &scripts, const char *name, const char *className, size_t least,
                 std::vector<uint8_t> &out) {
    const int index = scripts.find(name);
    if (index < 0)
        return Error::fail(std::string("no ") + name);
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), className, out, size))
        return e;
    if (out.size() < least)
        return Error::fail(std::string(name) + " is too short");
    return {};
}

// A `Letter` list: each letter's number, and its picture.
Error font(const ScriptFile &scripts, int index, std::vector<std::pair<uint32_t, ResourceRef>> &out) {
    if (index < 0)
        return Error::fail("a text names no font");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "Letter", bytes, size))
        return e;
    if (size < 8)
        return Error::fail("Letter records are too short");
    for (size_t r = 0; r + size <= bytes.size(); r += size)
        out.emplace_back(le32(bytes, r), ref(bytes, r + 4));
    return {};
}

Error slider(const ScriptFile &scripts, int index, Slider &out) {
    if (index < 0)
        return Error::fail("the Sound screen names no slider");
    std::vector<uint8_t> bytes;
    size_t size = 0;
    if (Error e = records(scripts, size_t(index), "Slider", bytes, size))
        return e;
    if (bytes.size() < 18)
        return Error::fail("a Slider is too short");
    // The depth at 0 isn't read by the slider's maker (0x433150); its value is the others' depths'.
    out.depth = le16(bytes, 0);
    out.left = int16_t(le16(bytes, 2));
    out.y = int16_t(le16(bytes, 4));
    out.right = int16_t(le16(bytes, 6));
    out.knob = ref(bytes, 10);
    out.cursor = le32(bytes, 14);
    return {};
}

} // namespace

Error readMainMenu(const ScriptFile &scripts, MenuScreen &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = menuRecord(scripts, "theMainMenuScene", "MainMenuScene", 20, bytes))
        return e;
    out.background = ref(bytes, 0);
    // New Mystery's line and Sound's (0x450c31, 0x450c43).
    if (const std::optional<ResourceRef> l = line(bytes, 8))
        out.overLines.emplace_back(2, *l);
    if (const std::optional<ResourceRef> l = line(bytes, 12))
        out.overLines.emplace_back(3, *l);
    return screenButtons(scripts, scripts.entryNamed(le32(bytes, 16)), out.buttons);
}

Error readLevelScreen(const ScriptFile &scripts, MenuScreen &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = menuRecord(scripts, "theLevelScene", "LevelScene", 24, bytes))
        return e;
    out.background = ref(bytes, 0);
    // The music at 4 isn't read (0x44e330).
    for (uint32_t level = 0; level < 3; ++level)
        if (const std::optional<ResourceRef> l = line(bytes, 8 + level * 4))
            out.overLines.emplace_back(level, *l);
    return screenButtons(scripts, scripts.entryNamed(le32(bytes, 20)), out.buttons);
}

Error readSoundScreen(const ScriptFile &scripts, SoundScreen &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = menuRecord(scripts, "theSoundScene", "SoundScene", 32, bytes))
        return e;
    out.background = ref(bytes, 0);
    out.effectsSound = line(bytes, 8);
    out.dialogLine = line(bytes, 12);
    if (Error e = screenButtons(scripts, scripts.entryNamed(le32(bytes, 16)), out.buttons))
        return e;
    for (size_t s = 0; s < out.sliders.size(); ++s)
        if (Error e = slider(scripts, scripts.entryNamed(le32(bytes, 20 + s * 4)), out.sliders[s]))
            return e;
    return {};
}

Error readQuitScreen(const ScriptFile &scripts, QuitScreen &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = menuRecord(scripts, "theQuitScene", "QuitScene", 20, bytes))
        return e;
    out.background = ref(bytes, 0);
    out.animation = scripts.entryNamed(le32(bytes, 12));
    out.exitTo = le32(bytes, 16);
    return screenButtons(scripts, scripts.entryNamed(le32(bytes, 8)), out.buttons);
}

Error readSignInScreen(const ScriptFile &scripts, SignInScreen &out) {
    out = {};
    std::vector<uint8_t> bytes;
    if (Error e = menuRecord(scripts, "theSignInScene", "SignInScene", 56, bytes))
        return e;
    out.background = ref(bytes, 0);
    out.music = line(bytes, 4);
    if (Error e = screenButtons(scripts, scripts.entryNamed(le32(bytes, 8)), out.buttons))
        return e;

    std::vector<uint8_t> t;
    size_t size = 0;
    const int name = scripts.entryNamed(le32(bytes, 12));
    if (name < 0)
        return Error::fail("theSignInScene names no text");
    if (Error e = records(scripts, size_t(name), "TextDisplay", t, size))
        return e;
    if (t.size() < 10)
        return Error::fail("a TextDisplay is too short");
    out.name.depth = le16(t, 0);
    out.name.x = int16_t(le16(t, 2));
    out.name.y = int16_t(le16(t, 4));
    if (Error e = font(scripts, scripts.entryNamed(le32(t, 6)), out.name.font))
        return e;

    const int rows = scripts.entryNamed(le32(bytes, 16));
    if (rows < 0)
        return Error::fail("theSignInScene names no scroll");
    if (Error e = records(scripts, size_t(rows), "SelectableTextDisplay", t, size))
        return e;
    if (size < 22)
        return Error::fail("SelectableTextDisplay records are too short");
    for (size_t r = 0; r + size <= t.size(); r += size) {
        ScrollRow &row = out.rows.emplace_back();
        row.text.depth = le16(t, r);
        row.text.x = int16_t(le16(t, r + 2));
        row.text.y = int16_t(le16(t, r + 4));
        if (Error e = font(scripts, scripts.entryNamed(le32(t, r + 6)), row.text.font))
            return e;
        if (Error e = font(scripts, scripts.entryNamed(le32(t, r + 10)), row.highlightFont))
            return e;
        row.highlight = ref(t, r + 14);
        row.highlightAt = {int16_t(le16(t, r + 18)), int16_t(le16(t, r + 20))};
    }

    const int letters = scripts.entryNamed(le32(bytes, 20));
    if (letters < 0)
        return Error::fail("theSignInScene names no letters");
    if (Error e = records(scripts, size_t(letters), "CharacterToLetterMap", t, size))
        return e;
    if (size < 6)
        return Error::fail("CharacterToLetterMap records are too short");
    // The character is in both bytes of its u16, "aa" for a.
    for (size_t r = 0; r + size <= t.size(); r += size)
        out.letters.emplace_back(char(t[r]), le32(t, r + 2));

    out.clickSound = line(bytes, 24);
    out.introLine = line(bytes, 28);
    out.namePromptLine = line(bytes, 32);
    out.donePromptLine = line(bytes, 36);
    out.savedGameLine = line(bytes, 40);
    out.playLine = line(bytes, 44);
    out.quitLine = line(bytes, 48);
    out.idleMs = le32(bytes, 52);
    return {};
}

} // namespace reluva::scoobydoo
