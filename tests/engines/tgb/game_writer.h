// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Writes made-up files of The Haunting of Majesty Manor's kinds, for the
// tests: scripts, encrypted pictures, fonts, an effect, and a small game
// of them (docs/engines/tgb/games/majestymanor/formats/).

#pragma once

#include "common/bytes.h"
#include "common/crypto.h"
#include "common/stream.h"
#include "engines/tgb/formats/script.h"
#include "image/image.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tgb::test {

using Bytes = std::vector<uint8_t>;

/** A compiled script's file. */
inline Bytes compiledFile(const ScriptParts &parts) {
    MemoryWriteStream out;
    out.writeUint32LE(0x24);
    for (const std::string *texts : {&parts.texts, &parts.functionTexts}) {
        out.writeUint32LE(uint32_t(texts->size()));
        out.writeString(*texts);
    }
    for (const std::vector<double> *numbers : {&parts.numbers, &parts.functionNumbers}) {
        out.writeUint32LE(uint32_t(numbers->size()));
        for (const double number : *numbers) {
            const auto bits = std::bit_cast<uint64_t>(number);
            out.writeUint32LE(uint32_t(bits));
            out.writeUint32LE(uint32_t(bits >> 32));
        }
    }
    out.writeUint32LE(uint32_t(parts.code.size()));
    out.writeUint32LE(uint32_t(parts.lineMarks.size()));
    for (const uint32_t code : parts.code) {
        out.writeByte(uint8_t(std::min<uint32_t>(code, 0xff)));
        if (code >= 0xff)
            out.writeUint32LE(code);
    }
    for (const ScriptParts::LineMark &mark : parts.lineMarks) {
        out.writeUint32LE(mark.line);
        out.writeUint32LE(mark.place);
    }
    std::map<uint32_t, std::vector<uint32_t>> places; // by the offset of the name that goes there
    for (const auto &[place, offset] : parts.names)
        places[offset].push_back(place);
    out.writeUint32LE(uint32_t(places.size()));
    for (const auto &[offset, all] : places) {
        out.writeUint32LE(offset);
        out.writeUint32LE(uint32_t(all.size()));
        for (const uint32_t place : all)
            out.writeUint32LE(place);
    }
    return out.data();
}

/** Makes a compiled script, an operation at a time. */
class ScriptWriter {
public:
    using Fields = std::vector<std::pair<std::string, std::string>>;

    /** An operation, and codes after it. */
    ScriptWriter &op(Op op, const std::vector<uint32_t> &codes = {}) {
        _code.push_back(uint32_t(op));
        _code.insert(_code.end(), codes.begin(), codes.end());
        return *this;
    }
    /** A name, after an operation. */
    ScriptWriter &name(const std::string &name) {
        if (!name.empty())
            _names[add(_texts, name)].push_back(here());
        _code.push_back(0);
        return *this;
    }
    /** A name that isn't in the texts, as the compiler leaves an argument nothing uses. */
    ScriptWriter &missingName() {
        _missing.push_back(here());
        _code.push_back(0);
        return *this;
    }
    /** A code as it is, after an operation. */
    ScriptWriter &code(uint32_t code) {
        _code.push_back(code);
        return *this;
    }
    /** Puts a text on the stack. */
    ScriptWriter &text(const std::string &text) {
        return op(Op::kText, {add(_inFunction ? _functionTexts : _texts, text)});
    }
    /** Puts a number on the stack. */
    ScriptWriter &number(double value) {
        std::vector<double> &numbers = _inFunction ? _functionNumbers : _numbers;
        numbers.push_back(value);
        return op(Op::kNumber, {uint32_t(numbers.size() - 1)});
    }
    /** Starts a function: its end is set by endFunction. An empty argument is one with a missing name. */
    ScriptWriter &function(const std::string &function, const std::string &space,
                           const std::vector<std::string> &arguments) {
        op(Op::kDeclareFunction).name(function).name(space).name("");
        _code.push_back(1);
        _end = here();
        _code.push_back(0);
        _code.push_back(uint32_t(arguments.size()));
        for (const std::string &argument : arguments)
            argument.empty() ? missingName() : name(argument);
        _inFunction = true;
        return *this;
    }
    ScriptWriter &endFunction() {
        op(Op::kReturn);
        _code[_end] = here();
        _inFunction = false;
        return *this;
    }
    /** Calls a function with a text. */
    ScriptWriter &call(const std::string &function, const std::string &argument) {
        op(Op::kStartCall).text(argument).op(Op::kEndArgument);
        op(Op::kFindAndCall).name(function).name("");
        _code.push_back(0);
        return op(Op::kDropText);
    }
    /** Makes an object with its fields. */
    ScriptWriter &object(const std::string &className, const std::string &objectName, const Fields &fields) {
        op(Op::kStartCall).op(Op::kName).name(className).op(Op::kEndArgument);
        op(Op::kName).name(objectName).op(Op::kEndArgument);
        op(Op::kCreateObject).name("");
        _code.push_back(0);
        const uint32_t otherwise = here();
        _code.push_back(0);
        for (const auto &[field, value] : fields)
            text(value)
                .op(Op::kNextText)
                .op(Op::kNewObject)
                .op(Op::kField)
                .name(field)
                .op(Op::kPreviousText)
                .op(Op::kTextToField)
                .op(Op::kDropText);
        op(Op::kRegisterObject, {1}).op(Op::kFinishObject, {1});
        _code[otherwise] = here();
        return op(Op::kDropInteger);
    }
    /** The place of the next code. */
    uint32_t here() const { return uint32_t(_code.size()); }

    /** The file, its code ending with a return. */
    Bytes build() {
        op(Op::kReturn);
        ScriptParts parts = {_texts, _functionTexts, _numbers, _functionNumbers, _code, {{0, 1}}, {}};
        for (const auto &[offset, places] : _names)
            for (const uint32_t place : places)
                parts.names[place] = offset;
        for (const uint32_t place : _missing)
            parts.names[place] = uint32_t(_texts.size()) + 10;
        return compiledFile(parts);
    }

private:
    static uint32_t add(std::string &texts, const std::string &text) {
        const auto offset = uint32_t(texts.size());
        texts += text + '\0';
        return offset;
    }

    std::string _texts;
    std::string _functionTexts;
    std::vector<double> _numbers;
    std::vector<double> _functionNumbers;
    std::vector<uint32_t> _code;
    std::map<uint32_t, std::vector<uint32_t>> _names;
    std::vector<uint32_t> _missing;
    uint32_t _end = 0;
    bool _inFunction = false;
};

/** A program with only the text of its pictures' key, where the game's has it. */
inline Bytes writeProgram(const std::string &keyText) {
    constexpr uint32_t kHeader = 0x40;
    constexpr uint32_t kOptional = kHeader + 24;
    constexpr uint32_t kOptionalSize = 224;
    constexpr uint32_t kSection = kOptional + kOptionalSize;
    constexpr uint32_t kData = 0x200;
    Bytes file(kData + 0x400);
    file[0] = 'M';
    file[1] = 'Z';
    writeLE32(&file[0x3c], kHeader);
    writeLE32(&file[kHeader], tagLE('P', 'E', 0, 0));
    writeLE16(&file[kHeader + 4], 0x14c);
    writeLE16(&file[kHeader + 6], 1); // sections
    writeLE16(&file[kHeader + 20], kOptionalSize);
    writeLE16(&file[kOptional], 0x10b);
    writeLE32(&file[kOptional + 28], 0x400000);
    const std::string sectionName = ".rdata";
    std::copy(sectionName.begin(), sectionName.end(), file.begin() + kSection);
    writeLE32(&file[kSection + 8], 0x400);
    writeLE32(&file[kSection + 12], 0x283000);
    writeLE32(&file[kSection + 16], 0x400);
    writeLE32(&file[kSection + 20], kData);
    std::copy(keyText.begin(), keyText.end(), file.begin() + kData + 0x344);
    return file;
}

/** A picture of one colour, with a corner of another. */
inline image::Image plainPicture(int width, int height, const std::vector<uint8_t> &color,
                                 const std::vector<uint8_t> &corner) {
    image::Image picture;
    picture.w = width;
    picture.h = height;
    for (int n = 0; n < width * height; n++) {
        const std::vector<uint8_t> &from = n % width < width / 2 && n / width < height / 2 ? corner : color;
        picture.rgba.insert(picture.rgba.end(), from.begin(), from.end());
    }
    return picture;
}

/** An encrypted picture. */
inline Bytes writePicture(const image::Image &picture, const std::string &keyText) {
    Bytes file = image::encodePng(picture);
    file.resize((file.size() + 15) / 16 * 16);
    const crypto::Key key = crypto::sha256(reinterpret_cast<const uint8_t *>(keyText.data()), keyText.size());
    crypto::encryptAes256Cbc(key, {}, file.data(), file.size());
    return file;
}

/** `data` as a zlib stream, stored as it is. */
inline Bytes writeZlib(const Bytes &data) {
    Bytes out = {0x78, 0x01, 1, 0, 0, 0, 0};
    writeLE16(&out[3], uint16_t(data.size()));
    writeLE16(&out[5], uint16_t(~data.size()));
    out.insert(out.end(), data.begin(), data.end());
    uint32_t low = 1;
    uint32_t high = 0;
    for (const uint8_t byte : data) {
        low = (low + byte) % 65521;
        high = (high + low) % 65521;
    }
    out.resize(out.size() + 4);
    writeBE32(&out[out.size() - 4], high << 16 | low);
    return out;
}

/** A font with A and C: squares of 4 x 6, C's a corner lower. */
inline Bytes writeFont(int letterX = 8) {
    MemoryWriteStream out;
    const std::string name = "Test";
    out.writeUint32LE(3);
    out.writeByte(uint8_t(name.size()));
    out.writeString(name);
    for (const uint32_t value : {12, 0, 10, 8, 8, 2, 2})
        out.writeUint32LE(value);
    for (const int x : {0, letterX}) {
        out.writeUint16LE(0);
        for (const int value : {x, 0, 4, 6, 1, 6 - x / 8, 6})
            out.writeUint32LE(uint32_t(value));
    }
    out.writeUint32LE(1);
    const Bytes picture = image::encodePng(plainPicture(16, 16, {255, 255, 255, 255}, {128, 128, 128, 255}));
    out.write(picture.data(), uint32_t(picture.size()));
    for (const uint32_t value : {12u, 0u, 0u, uint32_t('A'), uint32_t('C')})
        out.writeUint32LE(value);
    const Bytes map = writeZlib({0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 0, 0, 0, 1});
    out.writeUint32LE(uint32_t(map.size()));
    out.write(map.data(), uint32_t(map.size()));
    return out.data();
}

/** A graph of an effect: its name, and the time and value of each point. */
using GraphPoints = std::pair<std::string, std::vector<float>>;

/**
 * An effect of one emitter, with a graph for each: one that nothing plays.
 * With graphs of its emitter's, it's one that can be: it never ends, and its
 * particles come from its middle. They show the fourth part of orbImageMap.
 */
inline Bytes writeEffect(const std::vector<GraphPoints> &played = {}) {
    const bool isPlayed = !played.empty();
    const float most = isPlayed ? 1000 : 5;
    MemoryWriteStream out;
    const auto text = [&](const std::string &s) {
        out.writeByte(uint8_t(s.size()));
        out.writeString(s);
    };
    const auto numbers = [&](const std::vector<float> &values) {
        for (const float value : values)
            out.writeUint32LE(std::bit_cast<uint32_t>(value));
    };
    const auto zeros = [&](uint32_t count) { out.write(Bytes(count).data(), count); };
    const auto graph = [&](const std::string &name, const std::vector<float> &points) {
        text(name);
        out.writeString("2DGF");
        out.writeUint32LE(2);
        numbers({1, 1, 1000, -most, most, 2});
        out.writeUint32LE(uint32_t(points.size() / 2));
        numbers(points);
    };
    out.writeUint32LE(1);
    out.writeString("2DSO");
    out.writeUint32LE(11);
    zeros(87);
    out.writeString("2DPM");
    out.writeUint32LE(5);
    out.writeUint32LE(1);
    zeros(141 + 8);
    text("");
    out.writeByte(0);
    out.writeString("2DPF");
    out.writeUint32LE(2);
    out.writeUint32LE(1);
    graph("quantity_scale", {0, 1});
    out.writeByte(1);
    text("quantity_scale");
    out.writeByte(1);
    out.writeUint32LE(1);
    out.writeString("2DPE");
    out.writeUint32LE(3);
    out.writeUint32LE(isPlayed ? uint32_t(played.size()) : 1);
    if (!isPlayed)
        graph("sizex_life", {0, 0.5f, 1, 2});
    for (const auto &[name, points] : played)
        graph(name, points);
    out.writeByte(0);
    text("orbs");
    zeros(37);
    out.writeByte(1);
    numbers({0, 1, 90});
    out.writeUint32LE(1);
    numbers({0});
    out.writeByte(0);
    numbers({0, 360, 0});
    out.writeUint32LE(isPlayed ? 0 : 3);
    numbers({0.5f, isPlayed ? 0.5f : 0.25f});
    out.write((isPlayed ? Bytes{0, 0, 0, 0, 0, 0, 0, 0, 1} : Bytes{0, 0, 1, 0, 0, 0, 1, 0, 1}).data(), 9);
    out.writeUint32LE(770);
    out.writeUint32LE(isPlayed ? 771 : 1);
    out.writeByte(1);
    out.writeByte(0);
    text("orbImageMap");
    out.writeUint32LE(3);
    out.writeUint32LE(0);
    zeros(7);
    out.writeUint32LE(isPlayed ? 0 : 3);
    numbers({1.5f});
    return out.data();
}

/** Some tenths of a second of sound, as a WAV file: a square wave. */
inline Bytes writeSound(uint32_t tenths = 1, uint16_t channels = 1) {
    constexpr uint32_t kRate = 11025;
    const uint32_t frames = tenths * kRate / 10;
    const uint32_t bytes = frames * channels * 2;
    MemoryWriteStream out;
    out.writeString("RIFF");
    out.writeUint32LE(36 + bytes);
    out.writeString("WAVEfmt ");
    out.writeUint32LE(16);
    out.writeUint16LE(1);
    out.writeUint16LE(channels);
    out.writeUint32LE(kRate);
    out.writeUint32LE(kRate * channels * 2);
    out.writeUint16LE(uint16_t(channels * 2));
    out.writeUint16LE(16);
    out.writeString("data");
    out.writeUint32LE(bytes);
    for (uint32_t n = 0; n < frames; n++)
        for (uint16_t side = 0; side < channels; side++)
            out.writeUint16LE(uint16_t(int16_t((n / 25 % 2 ? -1 : 1) * int(n % (kRate / 10) * 20))));
    return out.data();
}

/**
 * A game's folder with a file of each kind, and one room, the shed: its
 * background, a lamp turned over in front of it, a hidden box, and a hat
 * that has no picture.
 */
inline void makeGame(const std::filesystem::path &dir) {
    const std::string keyText = "made up";
    const auto write = [&](const std::string &name, const Bytes &data) {
        std::filesystem::create_directories((dir / name).parent_path());
        writeFile(dir / name, data);
    };
    write("GHOST Hunters.exe", writeProgram(keyText));
    write("ghost_hunter/hand.xpng", writePicture(plainPicture(8, 8, {255, 255, 0, 255}, {0, 0, 0, 0}), keyText));
    // Asks for a name, which it writes down before it ends.
    const std::string start = R"(
        setModPaths("common;ghost_hunter");
        $Gui::fontCacheDirectory = "common/data/fonts";
        createCanvas("A made-up game");
        function keep(%name, %text) {
            %file = new FileObject();
            %file.openForWrite("ghost_hunter/" @ %name @ ".txt");
            %file.writeLine(%text);
            %file.close();
        }
        function onExit() { keep("ended", 1); }
        function windowFocusChanged(%has) { $focus = $focus @ %has; }
        new GuiControlProfile(GuiDefaultProfile) {
            fontType = "Test"; fontSize = 12; opaque = 1; border = 1; fillColor = "90 90 90"; canKeyFocus = 1;
        };
        new GuiCursor(Hand) { hotSpot = "1 1"; bitmapName = "ghost_hunter/hand"; };
        new GuiControl(Screen) {
            new GuiTextEditCtrl(Name) { position = "100 100"; extent = "100 20"; };
            new GuiButtonCtrl(Done) {
                position = "100 200"; extent = "100 20"; text = "A";
                command = "keep(\"name\", Name.getText() SPC $focus SPC getWordCount(getLocalTime())); quit();";
            };
        };
        // And a room of its own, whose lamp goes out when it's clicked.
        exec("ghost_hunter/managed/datablocks.cs");
        exec("ghost_hunter/data/rooms/datablocks/shed_datablock.cs");
        new t2dSceneGraph(Shed) {
            new t2dStaticSprite(Wall) { imageMap = "wallImageMap"; size = "844 768"; layer = 30; };
            new t2dStaticSprite(Lamp) {
                imageMap = "lampImageMap"; size = "161 240"; position = "-100 50"; rotation = 30; flipX = 1;
                layer = 3; useMouseEvents = 1; collisionPolyList = "-1 -1 1 -1 0 1";
            };
        };
        function Lamp::onMouseDown(%this) { %this.setBlendAlpha(0.25); }
        Screen.add(new t2dSceneWindow(Room) { position = "300 100"; extent = "422 384"; useObjectMouseEvents = 1; });
        Room.setSceneGraph(Shed);
        Room.setCurrentCameraPosition("0 0", "844 768");
        Canvas.setContent(Screen);
        Canvas.setCursor(Hand);
    )";
    write("main.cs", Bytes(start.begin(), start.end()));
    write("common/data/fonts/Test 12 (ansi).uft", writeFont());
    write("common/data/audio/test.wav", writeSound());
    write("ghost_hunter/data/particles/orbs.eff", writeEffect());
    write("ghost_hunter/data/images/shed/wall.xpng",
          writePicture(plainPicture(422, 384, {60, 90, 120, 255}, {120, 90, 60, 255}), keyText));
    write("ghost_hunter/data/images/shed/lamp.xpng",
          writePicture(plainPicture(40, 60, {250, 250, 100, 255}, {250, 50, 50, 128}), keyText));
    write("ghost_hunter/main.cs.dso",
          ScriptWriter().function("start", "", {"%room"}).call("echo", "begin").endFunction().build());
    write("ghost_hunter/managed/datablocks.cs.dso",
          ScriptWriter()
              .object("t2dImageMapDatablock", "wallImageMap", {{"imageName", "ghost_hunter/data/images/shed/wall"}})
              .build());
    write("ghost_hunter/data/rooms/datablocks/shed_datablock.cs.dso",
          ScriptWriter()
              .object("t2dImageMapDatablock", "lampImageMap", {{"imageName", "ghost_hunter/data/images/Shed/Lamp"}})
              .build());
    write("ghost_hunter/data/rooms/init_Shed.cs.dso",
          ScriptWriter()
              .object("t2dStaticSprite", "lamp",
                      {{"imageMap", "LampImageMap"},
                       {"class", "clutter"},
                       {"size", "80.5 120"},
                       {"position", "-100.25 50"},
                       {"rotation", "30"},
                       {"flipX", "1"},
                       {"layer", "3"},
                       {"useMouseEvents", "1"},
                       {"collisionPolyList", "-1 -1 1 -1 0 1"}})
              .object("t2dStaticSprite", "wall",
                      {{"imageMap", "wallImageMap"}, {"class", "prop"}, {"size", "844 768"}, {"layer", "30"}})
              .object("t2dStaticSprite", "box",
                      {{"imageMap", "lampImageMap"}, {"class", "clutter"}, {"size", "90 90"}, {"Visible", "0"}})
              .object("t2dStaticSprite", "hat",
                      {{"imageMap", "hatImageMap"}, {"class", "clutter"}, {"size", "20 20"}, {"layer", "3"}})
              .build());
}

} // namespace reluva::tgb::test
