// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/cast.h"

#include "engines/director/formats/chunk_reader.h"

#include <algorithm>

namespace reluva::director {

namespace {

constexpr size_t kSettingsFirst = 12; // in `DRCF`: the number of the first member

bool readMember(std::span<const uint8_t> data, Member &member) {
    ChunkReader reader(data);
    member.kind = MemberKind(reader.u32());
    const uint32_t commonSize = reader.u32();
    const uint32_t detailsSize = reader.u32();
    const std::span<const uint8_t> common = reader.bytes(commonSize);
    const std::span<const uint8_t> details = reader.bytes(detailsSize);
    if (reader.failed())
        return false;
    member.details.assign(details.begin(), details.end());
    if (common.empty())
        return true;
    ChunkReader header(common);
    const uint32_t headerSize = header.u32();
    header.seek(16);
    member.script = header.u32();
    std::vector<std::span<const uint8_t>> pieces;
    if (header.failed() || !readPieces(common, headerSize, pieces))
        return false;
    if (pieces.size() > 1)
        member.name = pieceText(pieces[1]);
    if (member.kind == MemberKind::kDigitalVideo && pieces.size() > 3)
        member.outside = pieceText(pieces[3]);
    return true;
}

bool readLinked(std::span<const uint8_t> data, std::vector<std::string> &out) {
    if (data.empty())
        return true;
    ChunkReader reader(data);
    const uint32_t headerSize = reader.u32();
    std::vector<std::span<const uint8_t>> pieces;
    if (reader.failed() || !readPieces(data, headerSize, pieces))
        return false;
    for (const std::span<const uint8_t> piece : pieces) {
        if (piece.size() < 3)
            return false;
        out.push_back(pieceText(piece.subspan(2)));
    }
    return true;
}

} // namespace

std::string kindName(MemberKind kind) {
    switch (kind) {
    case MemberKind::kBitmap:
        return "bitmap";
    case MemberKind::kFilmLoop:
        return "film loop";
    case MemberKind::kField:
        return "field";
    case MemberKind::kSound:
        return "sound";
    case MemberKind::kDigitalVideo:
        return "digital video";
    case MemberKind::kScript:
        return "script";
    case MemberKind::kTransition:
        return "transition";
    }
    return "kind " + std::to_string(uint32_t(kind));
}

Error Cast::open(const std::filesystem::path &file) {
    _members.clear();
    _linked.clear();
    if (Error err = _file.open(file))
        return err;
    const std::span<const uint8_t> list = _file.data(_file.find("CAS*"));
    ChunkReader settings(_file.data(_file.find("DRCF")));
    settings.seek(kSettingsFirst);
    const int first = settings.s16();
    if (settings.failed())
        return Error::fail("has no settings");
    ChunkReader reader(list);
    for (int number = first; reader.left() >= 4; ++number) {
        const uint32_t chunk = reader.u32();
        if (chunk == 0)
            continue;
        Member member;
        member.number = number;
        member.chunk = chunk;
        if (chunk >= _file.chunks().size() || _file.chunks()[chunk].name != "CASt" ||
            !readMember(_file.data(chunk), member))
            return Error::fail("has a damaged cast member, number " + std::to_string(number));
        _members.push_back(std::move(member));
    }
    return readLinked(_file.data(_file.find("ccl ")), _linked) ? Error::success()
                                                               : Error::fail("has a damaged list of casts");
}

const Member *Cast::find(int number) const {
    const auto found = std::lower_bound(_members.begin(), _members.end(), number,
                                        [](const Member &m, int wanted) { return m.number < wanted; });
    return found == _members.end() || found->number != number ? nullptr : &*found;
}

} // namespace reluva::director
