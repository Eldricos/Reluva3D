// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/crypto.h"
#include "engines/tgb/formats/font.h"
#include "engines/tgb/script/files.h"
#include "image/image.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::tgb {

/** The pictures and fonts that the screen is drawn with, each read once and kept until let go. */
class Resources {
public:
    /** `key` opens the encrypted pictures; none are found without it. */
    Resources(const ScriptFiles &files, std::optional<crypto::Key> key) : _files(files), _key(std::move(key)) {}

    /** A picture by its name in full, with or without its extension; null if there's none that can be read. */
    std::shared_ptr<const image::Image> picture(std::string_view name);
    /** A font at a size, from those the game brings; for one it hasn't got, the nearest to it. Null if it has none. */
    const Font *font(const std::string &name, int size);
    /** Lets the pictures go, but for those in use. */
    void forgetPictures() { _pictures.clear(); }

private:
    std::shared_ptr<const image::Image> readPicture(std::string_view name) const;
    std::unique_ptr<Font> readFont(const std::string &name, int size) const;
    /** The sizes that the game brings a font at, the nearest to one first. */
    std::vector<int> sizesOf(const std::string &name, int size) const;

    const ScriptFiles &_files;
    std::optional<crypto::Key> _key;
    std::map<std::string, std::shared_ptr<const image::Image>> _pictures; // null for one there isn't
    std::map<std::pair<std::string, int>, std::unique_ptr<Font>> _fonts;
};

} // namespace reluva::tgb
