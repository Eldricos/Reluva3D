// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/formats/starter.h"

#include "engines/tilepuzzle/formats/embedded_files.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/formats/text_file.h"

#include <span>
#include <string_view>
#include <system_error>

namespace reluva::tilepuzzle {

namespace {

constexpr std::string_view kFolder = "starter/";

std::string_view nameOf(const EmbeddedFile &file) {
    return std::string_view(file.name).substr(kFolder.size());
}

std::string contents(const EmbeddedFile &file) {
    return {reinterpret_cast<const char *>(file.data), file.size};
}

} // namespace

std::string starterTitle() {
    for (const EmbeddedFile &file : std::span(kEmbeddedFiles, kEmbeddedFileCount)) {
        if (nameOf(file) != kPackFile)
            continue;
        const std::string text = contents(file);
        LineReader in(text);
        std::string_view key;
        std::string_view value;
        while (in.next())
            if (splitKey(in.line(), key, value) && key == "title")
                return std::string(value);
    }
    return {};
}

Error copyStarter(const std::filesystem::path &folder, const std::string &title) {
    std::error_code ec;
    if (std::filesystem::exists(folder / kPackFile, ec))
        return Error::fail("the folder holds a game already");
    for (const EmbeddedFile &file : std::span(kEmbeddedFiles, kEmbeddedFileCount)) {
        const std::filesystem::path to = folder / nameOf(file);
        std::filesystem::create_directories(to.parent_path(), ec);
        if (Error err = writeTextFile(to, contents(file)))
            return err;
    }
    if (title == starterTitle())
        return Error::success();
    Pack pack;
    if (Error err = Pack::load(folder, pack))
        return err;
    pack.title = title;
    return pack.saveList();
}

} // namespace reluva::tilepuzzle
