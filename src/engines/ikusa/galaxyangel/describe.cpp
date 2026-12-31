// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/describe.h"

#include "audio/decode.h"
#include "audio/wav.h"
#include "common/code_page.h"
#include "common/text.h"
#include "common/x_file.h"
#include "engines/ikusa/galaxyangel/formats/picture.h"
#include "image/image.h"

namespace reluva::ikusa::galaxyangel {

namespace {

using Lines = std::vector<std::string>;

Lines describeTable(const Table &table) {
    Lines out;
    for (const Table::Section &section : table.sections) {
        if (!out.empty())
            out.emplace_back();
        out.push_back("[" + section.name + "]");
        for (const Table::Value &value : section.values)
            out.push_back(value.key() + " = " + value.text);
    }
    return out;
}

Lines describeScript(const std::vector<uint8_t> &data) {
    const std::string_view bytes(reinterpret_cast<const char *>(data.data()), data.size());
    Lines out = text::split(text::toUtf8(text::CodePage::kJapanese, bytes), '\n');
    for (std::string &line : out)
        if (line.ends_with('\r'))
            line.pop_back();
    return out;
}

Lines describePicture(const Picture &picture) {
    Lines out = {text::format("%s, %d by %d at %d, %d", picture.kind.c_str(), picture.width, picture.height, picture.x,
                              picture.y),
                 text::format("id %x, flags %08x", picture.id, picture.flags)};
    if (picture.frames.size() > 1)
        out.push_back(text::format("%zu frames", picture.frames.size()));
    for (const Picture::Step &step : picture.steps)
        out.push_back(text::format("frame %u for %u ms", step.frame, step.milliseconds));
    return out;
}

Lines describeAnimation(const Animation &animation) {
    Lines out = {text::format("%u frames at %u a second, held at %u, to %u", animation.length,
                              animation.framesPerSecond, animation.hold, animation.last),
                 text::format("id %x, %zu objects", animation.id, animation.objects.size())};
    for (size_t i = 0; i < animation.objects.size(); ++i) {
        const Animation::Object &object = animation.objects[i];
        out.emplace_back();
        std::string line = text::format("%zu: ", i) + object.file;
        if (object.copyOf >= 0)
            line += text::format(", as %d's", object.copyOf);
        if (object.leader >= 0)
            line += text::format(", moves with %d", object.leader);
        if (object.loops())
            line += ", loops";
        line += text::format(", flags %x, centre %d, %d", object.flags, object.centreX, object.centreY);
        if (object.part >= 0)
            line += text::format(", part %d", object.part);
        out.push_back(line);
        for (const Animation::Key &key : object.keys) {
            line = text::format("  %u: at %d, %d, colour %08x", key.frame, key.x, key.y, key.colour);
            if (key.turn[0] || key.turn[1] || key.turn[2])
                line += text::format(", turned %d %d %d", key.turn[0], key.turn[1], key.turn[2]);
            if (key.stretch[0] != 100 || key.stretch[1] != 100)
                line += text::format(", %d%% by %d%%", key.stretch[0], key.stretch[1]);
            if (key.event != -1)
                line += text::format(", event %d", key.event);
            out.push_back(line);
        }
    }
    return out;
}

void describeObject(const xfile::Object &object, int depth, Lines &out) {
    std::string line = std::string(size_t(depth) * 2, ' ') + object.type;
    if (!object.name.empty())
        line += " " + object.name;
    if (!object.numbers.empty())
        line += text::format(", %zu numbers", object.numbers.size());
    for (const std::string &s : object.strings)
        line += " \"" + s + "\"";
    out.push_back(line);
    for (const xfile::Object::Part &part : object.parts) {
        if (part.object && !part.reference)
            describeObject(*part.object, depth + 1, out);
        else
            out.push_back(std::string(size_t(depth + 1) * 2, ' ') + "{ " + part.name + " }");
    }
}

Lines describeModel(const std::vector<uint8_t> &data) {
    std::vector<std::shared_ptr<xfile::Object>> objects;
    if (Error e = xfile::read(data.data(), data.size(), objects))
        return {e.message};
    Lines out;
    for (const std::shared_ptr<xfile::Object> &object : objects)
        describeObject(*object, 0, out);
    return out;
}

Lines describeSound(const std::vector<uint8_t> &data) {
    audio::Sound sound;
    if (Error e = audio::decodeWav(data, sound))
        return {e.message};
    return {text::format("%s, %d Hz, %s, %.2f seconds", audio::formatName(sound.format), sound.rate,
                         sound.channels == 2 ? "stereo" : "mono",
                         double(sound.frames()) / double(sound.rate ? sound.rate : 1))};
}

} // namespace

std::string joined(const std::vector<std::string> &names) {
    std::string out;
    for (const std::string &name : names)
        out += (out.empty() ? "" : ", ") + name;
    return out.empty() ? "none" : out;
}

std::vector<std::string> describe(const std::vector<uint8_t> &data) {
    const auto as = [&](auto read, auto value, auto lines) {
        const Error e = read(data, value);
        return e ? Lines{e.message} : lines(value);
    };
    switch (kindOf(data)) {
    case EntryKind::kTable:
        return as(readTable, Table(), describeTable);
    case EntryKind::kScript:
        return describeScript(data);
    case EntryKind::kPicture:
        return as(readPicture, Picture(), describePicture);
    case EntryKind::kAnimation:
        return as(readAnimation, Animation(), describeAnimation);
    case EntryKind::kSound:
        return describeSound(data);
    case EntryKind::kModel:
        return describeModel(data);
    case EntryKind::kBitmap:
        return as(image::decode, image::Image(),
                  [](const image::Image &image) { return Lines{text::format("BMP, %d by %d", image.w, image.h)}; });
    case EntryKind::kDds:
        return {"A DDS texture, which Reluva can't show yet"};
    case EntryKind::kOther:
        break;
    }
    return {"Not known"};
}

std::vector<std::string> describe(const GameData &data, const GameData::Scene &scene) {
    const GameData::ScriptFile &script = data.scripts()[scene.script];
    Lines out = {scene.block + ", in " + script.name,
                 text::format("%d texts, %d choices, %d voices", scene.texts, scene.choices, scene.voices)};
    for (const int movie : scene.movies)
        out.push_back(text::format("Shows movie %d", movie));
    for (const int battle : scene.battles)
        out.push_back(text::format("Starts battle %x", unsigned(battle)));
    for (const std::string &place : scene.places)
        out.push_back("On the map: " + place);
    out.push_back("Leads to: " + joined(scene.next));
    if (!scene.reached)
        out.push_back("Nothing found leads to it");
    out.emplace_back();
    for (size_t i = scene.first; i < scene.end; ++i) {
        const Statement &statement = script.statements[i];
        if (statement.kind == Statement::Kind::kCommand && statement.name == "speaker")
            out.push_back("Speaker " + joined(statement.values));
        if (statement.kind == Statement::Kind::kText || statement.kind == Statement::Kind::kChoice)
            for (const std::string &line : statement.values)
                out.push_back((statement.kind == Statement::Kind::kChoice ? "  * " : "  ") + line);
    }
    return out;
}

std::vector<std::string> describe(const GameData &, const GameData::Movie &movie) {
    return {text::format("Movie %d, ", movie.number) + movie.file,
            movie.there ? "It's in the install" : "It isn't in the install", "Shown by: " + joined(movie.scenes)};
}

std::vector<std::string> describe(const GameData &data, const GameData::Battle &battle) {
    Lines out = {text::format("Battle %x, ", unsigned(battle.number)) + battle.table,
                 text::format("%d friends, %d enemies, %d others", battle.friends, battle.enemies, battle.others),
                 "Music: " + battle.music, "Started by: " + joined(battle.scenes), "Won by:"};
    for (const std::string &line : battle.toWin)
        out.push_back("  " + line);
    out.emplace_back("Lost by:");
    for (const std::string &line : battle.toLose)
        out.push_back("  " + line);
    out.emplace_back();
    std::vector<uint8_t> table;
    if (Error e = data.read("gadat002.pak+" + battle.table, table))
        out.push_back(e.message);
    else
        for (std::string &line : describe(table))
            out.push_back(std::move(line));
    return out;
}

} // namespace reluva::ikusa::galaxyangel
