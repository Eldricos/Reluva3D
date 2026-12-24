// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every .tga in the packfiles.
//   Space: with its clear parts clear, or not

#include "common/events.h"
#include "common/text.h"
#include "engines/starfighter/pages/pages.h"

namespace reluva::starfighter {

namespace {

class PicturePage : public Page {
public:
    PicturePage(Surface &screen, const GameData &data) : Page(screen, data) {
        // One is named .tga_ in the game's own packfile.
        for (const char *ending : {".tga", ".tga_"})
            for (const GameData::File *file : data.filesEnding(ending)) {
                _files.push_back(file);
                _names.push_back(file->name);
            }
    }

    const char *name() const override { return "Pictures"; }

protected:
    Error load(size_t index, uint64_t) override {
        std::vector<uint8_t> bytes;
        if (Error err = data().read(*_files[index], bytes))
            return err;
        _bits = bytes.size() > 16 ? bytes[16] : 0;
        return image::decode(bytes, _img);
    }

    bool pressed(uint32_t key, uint64_t) override {
        if (key != key::kSpace)
            return false;
        _solid = !_solid;
        return true;
    }

    void draw(Surface &view, uint64_t, std::string &line1, std::string &line2) override {
        drawCheckerboard(view);
        image::Image shown = _img;
        if (_solid)
            for (size_t i = 3; i < shown.rgba.size(); i += 4)
                shown.rgba[i] = 255;
        drawFitted(view, shown);
        line1 = text::format("%d by %d, %d bits", _img.w, _img.h, _bits);
        line2 = _solid ? "its clear parts shown too" : "";
    }

private:
    std::vector<const GameData::File *> _files;
    image::Image _img;
    int _bits = 0;
    bool _solid = false;
};

} // namespace

std::unique_ptr<Page> makePicturePage(Surface &screen, const GameData &data) {
    return std::make_unique<PicturePage>(screen, data);
}

} // namespace reluva::starfighter
