// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/lists.h"

#include "common/fs.h"
#include "engines/jedi/formats/text.h"

#include <algorithm>

namespace reluva::jedi {

namespace {

/** Whether the next line is "<keyword> 1.0". */
bool isVersion1(TextLines &lines, std::string_view keyword) {
    int major = 0;
    int minor = 0;
    lines.next();
    return LineScan(lines.text()).is(keyword).number(major).is(".").number(minor).ok() && major == 1 && minor == 0;
}

/** The count the next line gives after `keyword`; below 0 if it doesn't. */
int nextCount(TextLines &lines, std::string_view keyword) {
    int count = -1;
    lines.next();
    LineScan(lines.text()).is(keyword).number(count);
    return count;
}

Error wrongCount(const TextLines &lines, size_t is, int shouldBe) {
    return lines.fail(std::to_string(is) + " of them, not " + std::to_string(shouldBe));
}

} // namespace

Error parseMessages(const std::vector<uint8_t> &data, std::vector<Message> &out) {
    out.clear();
    TextLines lines(data, Comments::kHash);
    if (!isVersion1(lines, "MSG"))
        return lines.fail("not MSG 1.0");
    const int count = nextCount(lines, "MSGS");
    if (count < 0)
        return lines.fail("no MSGS");
    while (int(out.size()) < count) {
        Message m;
        lines.next();
        const std::string_view line = lines.text();
        const size_t open = line.find('"');
        const size_t close = open == std::string_view::npos ? open : line.find('"', open + 1);
        if (!LineScan(line).number(m.number).number(m.priority).ok() || close == std::string_view::npos)
            return lines.fail("not a message");
        m.text = line.substr(open + 1, close - open - 1);
        // "\n" is as wide as what the game puts for it (0x21f27).
        for (size_t at = 0; (at = m.text.find("\\n", at)) != std::string::npos;)
            m.text.replace(at, 2, " \n");
        out.push_back(std::move(m));
    }
    lines.next();
    std::string end;
    LineScan(lines.text()).word(end);
    if (fs::toLower(end) != "end")
        return lines.fail("no END: the count of messages is wrong");
    return Error::success();
}

Error parseLevelList(const std::vector<uint8_t> &data, std::vector<LevelEntry> &out) {
    out.clear();
    TextLines lines(data, Comments::kNone);
    const int count = nextCount(lines, "LEVELS");
    if (count < 0)
        return lines.fail("no LEVELS");
    while (int(out.size()) < count) {
        lines.next();
        const std::string_view line = lines.text();
        const size_t comma = line.find(',');
        if (comma == 0 || comma == std::string_view::npos)
            return lines.fail("not a level");
        std::string_view rest = line.substr(comma + 1);
        rest.remove_prefix(std::min(rest.find_first_not_of(", \t"), rest.size()));
        rest = rest.substr(0, rest.find_first_of(", \t"));
        if (rest.empty())
            return lines.fail("no name for the level's files");
        out.push_back({std::string(line.substr(0, comma)), std::string(rest)});
    }
    return Error::success();
}

Error parseCutScenes(const std::vector<uint8_t> &data, std::vector<CutScene> &out) {
    out.clear();
    TextLines lines(data, Comments::kHash);
    if (!isVersion1(lines, "CUT"))
        return lines.fail("not CUT 1.0");
    const int count = nextCount(lines, "CUTS");
    if (count < 0)
        return lines.fail("no CUTS");
    while (int(out.size()) < count && lines.next()) {
        CutScene s;
        LineScan scan(lines.text());
        scan.number(s.number).is(":").word(s.archive).word(s.film).number(s.speed);
        if (!scan.number(s.next).number(s.skip).number(s.music).number(s.volume).ok())
            return lines.fail("not a cut scene");
        out.push_back(std::move(s));
    }
    return int(out.size()) == count ? Error::success() : wrongCount(lines, out.size(), count);
}

Error parseBriefings(const std::vector<uint8_t> &data, std::vector<Briefing> &out) {
    out.clear();
    TextLines lines(data, Comments::kHash);
    if (!isVersion1(lines, "BRF"))
        return lines.fail("not BRF 1.0");
    const int count = nextCount(lines, "BRIEFS");
    if (count < 0)
        return lines.fail("no BRIEFS");
    while (int(out.size()) < count && lines.next()) {
        Briefing b;
        LineScan scan(lines.text());
        scan.is("LEV:").word(b.level).is("LFD:").word(b.archive);
        if (!scan.is("ANI:").word(b.background).is("PAL:").word(b.palette).ok())
            return lines.fail("not a briefing");
        out.push_back(std::move(b));
    }
    return int(out.size()) == count ? Error::success() : wrongCount(lines, out.size(), count);
}

Error parseMusicSequences(const std::vector<uint8_t> &data, std::vector<MusicSequence> &out) {
    // The room the game has (0x25423, 0x2542e).
    constexpr int kMostSequences = 20;
    constexpr size_t kMostCues = 20;
    out.clear();
    TextLines lines(data, Comments::kHash);
    while (lines.next()) {
        int number = 0;
        MusicSequence::Cue cue;
        if (LineScan(lines.text()).is("SEQUENCE:").number(number).ok()) {
            if (number < 1 || number > kMostSequences)
                return lines.fail("sequence " + std::to_string(number));
            out.push_back({number, {}});
        } else if (LineScan(lines.text()).is("CUE:").word(cue.music).ok()) {
            lines.next();
            LineScan scan(lines.text());
            if (!scan.character(cue.fromPart).number(cue.from).blanks().character(cue.toPart).number(cue.to).ok())
                return lines.fail("not where the music goes");
            if (out.empty() || out.back().cues.size() == kMostCues)
                return lines.fail("a cue too many");
            out.back().cues.push_back(std::move(cue));
        }
        // Anything else is passed over, as in the game; its comments, from
        // //, are no more than that.
    }
    return out.empty() ? Error::fail("no sequences") : Error::success();
}

} // namespace reluva::jedi
