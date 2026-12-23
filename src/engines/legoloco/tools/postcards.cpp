// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LEGO Loco command for postcards
// (docs/engines/legoloco/formats/crd.md).

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/legoloco/formats/postcard.h"
#include "engines/legoloco/formats/resource_file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

void print(const std::string &name, const legoloco::Postcard &card, const legoloco::ResourceFile *rf) {
    // A picture is looked for in the resource file, if there's one to look in.
    auto picture = [&](uint8_t set, uint8_t number) {
        const std::string file = legoloco::clipArtName(set, number);
        return rf && !rf->has("CLIPART/" + file) ? file + " (missing)" : file;
    };
    std::printf("%s: card %07u to \"%s\" from \"%s\", message \"%s\"\n", name.c_str(), unsigned(card.number),
                card.to.c_str(), card.from.c_str(), card.message.c_str());
    std::printf("  stamp %s, background %s, colour #%02x%02x%02x, %zu stickers\n",
                card.stamp ? picture(legoloco::clipArtSet(31, 0), card.stamp).c_str() : "none",
                card.background && card.backgroundSet
                    ? picture(legoloco::clipArtSet(30, card.backgroundSet - 1), card.background).c_str()
                    : "none",
                card.colour[0], card.colour[1], card.colour[2], card.stickers.size());
    for (const legoloco::PostcardSticker &s : card.stickers)
        std::printf("    %-22s at %3d,%3d, %3d by %3d\n", picture(s.set, s.number).c_str(), s.x, s.y, s.width,
                    s.height);
}

std::vector<uint8_t> readFile(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// A file in a folder, whatever its case: the CD's names mix them
// (EASTER.USR, easter.usr).
std::optional<std::filesystem::path> findIn(const std::filesystem::path &folder, const std::string &name) {
    std::error_code ec;
    for (const auto &e : std::filesystem::directory_iterator(folder, ec))
        if (fs::toLower(e.path().filename().string()) == fs::toLower(name))
            return e.path();
    return std::nullopt;
}

// The reply lists are named by a name's place in easter.usr (1.crd);
// the cards by their seven-digit numbers.
bool isReplyListName(const std::filesystem::path &path) {
    const std::string stem = path.stem().string();
    return !stem.empty() && stem.size() < 7 &&
           std::all_of(stem.begin(), stem.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

// A reply list with the name it answers and its messages, each card it
// lists looked for beside it; false if anything's missing or unread.
bool printReplies(const std::filesystem::path &path, const std::vector<uint8_t> &data) {
    legoloco::ReplyList cards;
    if (Error err = legoloco::parseReplyList(data, cards)) {
        std::printf("%s: %s\n", path.string().c_str(), err.message.c_str());
        return false;
    }
    bool ok = true;
    const std::filesystem::path folder = path.parent_path();
    const size_t place = std::stoul(path.stem().string());
    std::string name = "(no easter.usr)";
    if (const auto usr = findIn(folder, "easter.usr")) {
        const std::vector<std::string> names = legoloco::parseReplyNames(readFile(*usr));
        name = place >= 1 && place <= names.size() ? "\"" + names[place - 1] + "\"" : "(not in easter.usr)";
    }
    std::printf("%s: replies for %s, count %d, cards", path.string().c_str(), name.c_str(), cards.count);
    for (const std::string &card : cards.lines) {
        const bool found = findIn(folder, card + ".crd").has_value();
        std::printf(" %s%s", card.c_str(), found ? "" : " (missing)");
        ok = ok && found;
    }
    std::printf("\n");
    const std::string rspName = path.stem().string() + ".rsp";
    legoloco::ReplyList messages;
    const auto rsp = findIn(folder, rspName);
    if (!rsp || legoloco::parseReplyList(readFile(*rsp), messages)) {
        std::printf("  %s missing or unread\n", rspName.c_str());
        return false;
    }
    std::printf("  %s: count %d, %zu messages\n", rspName.c_str(), messages.count, messages.lines.size());
    for (const std::string &m : messages.lines)
        std::printf("    %s\n", m.c_str());
    return ok;
}

// A card, or every card under a game or art-res folder (the CD's in
// POSTBAG\Easter, a player's in the album and the sorting room's
// folders), its pictures looked for in the resource file; and the CD's
// reply lists beside its Easter cards.
int cmdCrd(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool legoloco crd <file.crd | game or art-res folder>\n");
        return 2;
    }
    const std::filesystem::path path = argv[2];
    std::vector<std::filesystem::path> files;
    legoloco::ResourceFile rf;
    bool haveRf = false;
    std::error_code ec;
    if (std::filesystem::is_regular_file(path, ec)) {
        files.push_back(path);
    } else {
        std::filesystem::path folder = path;
        if (const auto found = fs::findDirectory(folder, "art-res"))
            folder = *found;
        haveRf = !rf.open(folder);
        for (auto it = std::filesystem::recursive_directory_iterator(folder, ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
            if (it->is_regular_file() && fs::toLower(it->path().extension().string()) == ".crd")
                files.push_back(it->path());
        std::sort(files.begin(), files.end());
    }
    if (files.empty()) {
        std::fprintf(stderr, "no postcards in %s\n", argv[2]);
        return 1;
    }
    int failed = 0;
    size_t lists = 0;
    for (const auto &f : files) {
        const std::vector<uint8_t> data = readFile(f);
        if (data.size() != legoloco::kPostcardSize && isReplyListName(f)) {
            ++lists;
            if (!printReplies(f, data))
                ++failed;
            continue;
        }
        legoloco::Postcard card;
        if (Error err = legoloco::parsePostcard(data, card)) {
            std::printf("%s: %s\n", f.string().c_str(), err.message.c_str());
            ++failed;
            continue;
        }
        print(f.string(), card, haveRf ? &rf : nullptr);
    }
    if (files.size() > 1)
        std::printf("%zu postcards, %zu reply lists, %d not read\n", files.size() - lists, lists, failed);
    return failed ? 1 : 0;
}

const Commands kCommands(
    "legoloco",
    {
        {"crd", "<file.crd | game or art-res folder>",
         "print a postcard, or every one in a copy, with its pictures, and the replies the game picks from", cmdCrd},
    });

} // namespace
