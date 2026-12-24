// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Missions page: each mission's objects where it puts them, seen from
// above, north up: waypoints blue, constraints and the like grey, the rest yellow.
//   Enter: the map, or the objects and events listed   Left/Right: through the list
//   + and -: nearer or farther

#include "common/events.h"
#include "common/text.h"
#include "engines/starfighter/formats/block_text.h"
#include "engines/starfighter/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <map>

namespace reluva::starfighter {

namespace {

class MissionPage : public Page {
public:
    MissionPage(Surface &screen, const GameData &data) : Page(screen, data) {
        for (const GameData::File *file : data.filesEnding(".wrl")) {
            _files.push_back(file);
            _names.push_back(file->name);
        }
    }

    const char *name() const override { return "Missions"; }

protected:
    Error load(size_t index, uint64_t) override {
        _objects.clear();
        _lines.clear();
        _scene.clear();
        _events = 0;
        _first = 0;
        _zoom = 1;
        std::string text;
        std::vector<Block> blocks;
        if (Error err = data().readText(*_files[index], text))
            return err;
        if (Error err = readBlocks(text, blocks))
            return err;
        for (const Block &block : blocks) {
            if (block.type == "LoadScene") {
                _scene = block.word("filename");
            } else if (block.type == "CreateInstance") {
                Object object{block.word("class"), block.word("name"), 0, 0, false};
                if (const std::vector<float> at = block.numbers("position"); at.size() == 3) {
                    object.x = at[0];
                    object.y = at[1];
                    object.placed = true;
                    _lines.push_back(text::format("%-28s %-28s %8.0f %8.0f %8.0f", object.type.c_str(),
                                                  object.name.c_str(), double(at[0]), double(at[1]), double(at[2])));
                } else {
                    _lines.push_back(text::format("%-28s %-28s", object.type.c_str(), object.name.c_str()));
                }
                _objects.push_back(std::move(object));
            } else {
                ++_events;
                _lines.push_back(block.type + "  " + block.word("name"));
            }
        }
        return Error::success();
    }

    bool pressed(uint32_t key, uint64_t) override {
        if (key == key::kReturn)
            _listed = !_listed;
        else if (key == key::kRight && _first + linesShown() < _lines.size())
            _first += linesShown();
        else if (key == key::kLeft)
            _first = _first > linesShown() ? _first - linesShown() : 0;
        else if (key == '=' || key == '+' || key == key::kKpPlus)
            _zoom *= 1.25f;
        else if (key == '-' || key == key::kKpMinus)
            _zoom /= 1.25f;
        else
            return false;
        return true;
    }

    void draw(Surface &view, uint64_t, std::string &line1, std::string &line2) override {
        line1 = text::format("%s: %zu objects, %zu events", _scene.c_str(), _objects.size(), _events);
        if (_listed) {
            drawLines(view, _lines, _first);
            return;
        }
        // Fitted to nine in ten, so that one far off doesn't make the rest a dot.
        std::vector<float> across;
        std::vector<float> along;
        for (const Object &object : _objects)
            if (object.placed) {
                across.push_back(object.x);
                along.push_back(object.y);
            }
        if (across.empty())
            return;
        std::stable_sort(across.begin(), across.end());
        std::stable_sort(along.begin(), along.end());
        const size_t cut = across.size() / 20;
        const float left = across[cut];
        const float right = across[across.size() - 1 - cut];
        const float bottom = along[cut];
        const float top = along[along.size() - 1 - cut];
        const float scale =
            _zoom * 0.9f *
            std::min(float(view.w) / std::max(1.0f, right - left), float(view.h) / std::max(1.0f, top - bottom));
        for (const Object &object : _objects) {
            if (!object.placed)
                continue;
            const float x = float(view.w) / 2 + (object.x - (left + right) / 2) * scale;
            const float y = float(view.h) / 2 - (object.y - (top + bottom) / 2) * scale;
            if (x < 0 || y < 0 || x >= float(view.w) || y >= float(view.h))
                continue;
            fillRect(view, int(x) - 1, int(y) - 1, 3, 3, colorOf(object.type));
            if (_zoom > 1.5f)
                font::drawText(view, int(x) + 4, int(y) - 4, object.name, {130, 130, 130});
        }
        line2 = text::format("%.0f units across", double(float(view.w) / scale));
    }

private:
    struct Object {
        std::string type;
        std::string name;
        float x = 0;
        float y = 0;
        bool placed = false;
    };

    static Color colorOf(const std::string &type) {
        const std::string lower = text::toLower(type);
        if (lower.find("waypoint") != lower.npos)
            return {90, 150, 255};
        if (lower.starts_with("cconstraint") || lower.starts_with("ctrigger"))
            return {130, 130, 130};
        return {240, 200, 90};
    }

    std::vector<const GameData::File *> _files;
    std::vector<Object> _objects;
    std::vector<std::string> _lines;
    std::string _scene;
    size_t _events = 0;
    size_t _first = 0;
    float _zoom = 1;
    bool _listed = false;
};

} // namespace

std::unique_ptr<Page> makeMissionPage(Surface &screen, const GameData &data) {
    return std::make_unique<MissionPage>(screen, data);
}

} // namespace reluva::starfighter
