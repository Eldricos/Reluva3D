// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/code_page.h"
#include "common/iso9660.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace reluva {

/** A file on a game's CD: one in a folder, or part of the CD's image. */
struct GameDiscFile {
    std::filesystem::path path; ///< the file, or the image it's in
    uint64_t size = 0;
    std::optional<IsoTrack> track; ///< in an image: its data track
    uint32_t sector = 0;           ///< in an image: the file's first, there

    /** `n` bytes of it, from `at` on; fails if it hasn't as many. */
    Error read(uint64_t at, void *out, size_t n) const;
};

/**
 * One of a game's CDs, to import from: a folder (the CD itself, a copy of
 * it or a mounted image) or the CD's image, their files found and read
 * alike.
 */
class GameDisc {
public:
    explicit GameDisc(std::filesystem::path folder) : _folder(std::move(folder)) {}
    explicit GameDisc(std::shared_ptr<const IsoImage> image) : _image(std::move(image)) {}

    /** The file at `path` ('/' between folders), in any case; none if it isn't there. */
    std::optional<GameDiscFile> find(std::string_view path) const;

private:
    std::filesystem::path _folder;
    std::shared_ptr<const IsoImage> _image; ///< null: a folder
};

/**
 * The CDs `source` may hold. An image is one. A folder is one itself, as
 * is each folder directly in it and each image, so CDs copied side by side
 * are all found; any other file stands for the folder it's in. Which of
 * them are a game's is for the caller to tell, by their files.
 * @param names,codePage As IsoImage::openFile's.
 */
std::vector<GameDisc> gameDiscsIn(const std::filesystem::path &source,
                                  IsoImage::Names names = IsoImage::Names::kPrimary,
                                  text::CodePage codePage = text::CodePage::kWestern);

} // namespace reluva
