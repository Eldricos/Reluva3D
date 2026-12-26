// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/dos_program.h"

#include "common/bytes.h"
#include "common/exe_packer.h"
#include "common/le.h"
#include "common/text.h"

#include <algorithm>

namespace reluva {

namespace {

bool contains(std::span<const uint8_t> bytes, std::string_view text) {
    return std::search(bytes.begin(), bytes.end(), text.begin(), text.end()) != bytes.end();
}

bool startsWith(std::span<const uint8_t> bytes, size_t at, std::string_view text) {
    return at <= bytes.size() && text.size() <= bytes.size() - at &&
           std::equal(text.begin(), text.end(), bytes.begin() + ptrdiff_t(at));
}

// The extenders by the text their stubs and loaders show; the first found
// wins, so a name that's part of another comes after it.
struct ExtenderMark {
    std::string_view text;
    const char *name;
};
constexpr ExtenderMark kExtenders[] = {
    {"DOS/32A", "DOS/32A"},     {"PMODE/W", "PMODE/W"}, {"CauseWay", "CauseWay"},        {"WDOSX", "WDOSX"},
    {"DOS/4GW", "DOS/4GW"},     {"DOS/4G", "DOS/4G"},   {"DOS/16M", "Rational DOS/16M"}, {"Phar Lap", "Phar Lap"},
    {"go32stub", "DJGPP go32"}, {"CWSDPMI", "CWSDPMI"},
};

std::string findExtender(std::span<const uint8_t> stub) {
    for (const ExtenderMark &m : kExtenders)
        if (contains(stub, m.text))
            return m.name;
    return {};
}

// A COFF header for the 386 with a.out's ZMAGIC optional header, as DJGPP
// links them.
bool isCoff(std::span<const uint8_t> file, size_t at) {
    return at <= file.size() && file.size() - at >= 22 && readLE16(&file[at]) == 0x014c &&
           readLE16(&file[at + 16]) == 28 && readLE16(&file[at + 20]) == 0x010b;
}

bool isPharLap(std::span<const uint8_t> file, size_t at) {
    return startsWith(file, at, "MP") || startsWith(file, at, "P2") || startsWith(file, at, "P3");
}

} // namespace

std::string DosProgram::describe() const {
    std::string s;
    switch (format) {
    case Format::kNone:
        return "not a program";
    case Format::kCom:
        s = "COM";
        break;
    case Format::kMz:
        s = appended ? "MZ real mode, with data after it" : "MZ real mode";
        break;
    case Format::kNe:
        s = "NE";
        break;
    case Format::kPe:
        s = "PE";
        break;
    case Format::kLe:
        s = "LE";
        break;
    case Format::kLx:
        s = "LX";
        break;
    case Format::kCoff:
        s = "COFF";
        break;
    case Format::kPharLap:
        s = "Phar Lap EXP";
        break;
    case Format::kBw:
        s = "BW";
        break;
    }
    if (!extender.empty())
        s += ", " + extender;
    if (!packer.empty())
        s += ", packed with " + packer;
    return s;
}

DosProgram classifyDosProgram(std::span<const uint8_t> file, std::string_view name) {
    DosProgram p;
    p.packer = findExePacker(file);
    const bool mz = startsWith(file, 0, "MZ");
    if (!mz) {
        // The formats on their own, without a stub.
        uint32_t stub = 0;
        uint32_t header = 0;
        if (isPharLap(file, 0))
            p.format = DosProgram::Format::kPharLap;
        else if (isCoff(file, 0))
            p.format = DosProgram::Format::kCoff;
        else if (startsWith(file, 0, "BW"))
            p.format = DosProgram::Format::kBw;
        else if (findLeHeader(file, stub, header) && header == 0)
            p.format = file[1] == 'X' ? DosProgram::Format::kLx : DosProgram::Format::kLe;
        else if (name.size() > 4 && text::toUpper(std::string(name.substr(name.size() - 4))) == ".COM")
            p.format = DosProgram::Format::kCom;
        return p;
    }

    // Where the stub's own program ends: what's searched for an extender's name.
    size_t stubEnd = mzImageSize(file);
    const uint32_t next = file.size() >= 0x40 ? readLE32(&file[0x3c]) : 0;
    uint32_t leStub = 0;
    uint32_t leHeader = 0;
    if (next >= 0x40 && startsWith(file, next, std::string_view("PE\0\0", 4))) {
        p.format = DosProgram::Format::kPe;
        stubEnd = next;
    } else if (next >= 0x40 && startsWith(file, next, "NE")) {
        p.format = DosProgram::Format::kNe;
        stubEnd = next;
    } else if (findLeHeader(file, leStub, leHeader)) {
        // Its own stub, or a bound extender's program and then the stub.
        p.format = file[leHeader + 1] == 'X' ? DosProgram::Format::kLx : DosProgram::Format::kLe;
        stubEnd = leStub ? leStub : leHeader;
    } else if (isCoff(file, stubEnd)) {
        p.format = DosProgram::Format::kCoff;
    } else if (isPharLap(file, stubEnd)) {
        p.format = DosProgram::Format::kPharLap;
    } else if (startsWith(file, stubEnd, "BW")) {
        p.format = DosProgram::Format::kBw;
    } else {
        p.format = DosProgram::Format::kMz;
        p.appended = stubEnd < file.size();
    }
    p.extender = findExtender(file.first(std::min(stubEnd, file.size())));
    if (p.format == DosProgram::Format::kCoff && p.extender.empty())
        p.extender = "DJGPP go32";
    return p;
}

} // namespace reluva
