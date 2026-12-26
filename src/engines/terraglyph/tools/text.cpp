// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's TerraGlyph commands for the language file and object.ini
// (docs/engines/terraglyph/formats/strings.md, objects.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/terraglyph/formats/art.h"
#include "engines/terraglyph/formats/objects.h"
#include "engines/terraglyph/formats/strings.h"
#include "common/text.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::terraglyph;
using namespace reluva::tool;

bool readText(const char *path, std::string &out) {
    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes)) {
        std::fprintf(stderr, "can't read %s\n", path);
        return false;
    }
    out.assign(bytes.begin(), bytes.end());
    return true;
}

int cmdStrings(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph eng-strings <file>\n");
        return 2;
    }
    std::string text;
    if (!readText(argv[2], text))
        return 1;
    const auto messages = parseLanguageFile(text);
    for (const auto &[number, message] : messages)
        std::printf("[%04d]\n%s\n\n", number, message.c_str());
    std::printf("%zu messages\n", messages.size());
    return 0;
}

// The art file's names, upper-cased, to check object.ini's against.
std::set<std::string> artNames(const char *path) {
    std::set<std::string> names;
    ArtFile art;
    if (Error err = art.open(path)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return names;
    }
    for (const ArtName &n : art.names())
        names.insert(text::toUpper(n.name));
    return names;
}

int cmdObjects(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool terraglyph ini-objects <object.ini> [art file]\n");
        return 2;
    }
    std::string text;
    if (!readText(argv[2], text))
        return 1;
    ObjectIni ini;
    ini.load(text);
    const std::set<std::string> names = argc > 3 ? artNames(argv[3]) : std::set<std::string>{};
    if (argc > 3 && names.empty())
        return 1;
    // The keys that name something in the art file.
    static const char *const kNamed[] = {"rolloveranim", "destinationroom", "requiredanim",
                                         "toolbaranim",  "usecursor",       "pickupanim"};
    size_t missing = 0;
    for (const ObjectIni::Section &s : ini.sections()) {
        std::printf("%-16s %s\n", objectKindName(ini.kind(s.name)), s.name.c_str());
        for (const auto &[key, value] : s.keys)
            if (!text::equalsIgnoreCase(key, "ID"))
                std::printf("    %s = %s\n", key.c_str(), value.c_str());
        if (names.empty())
            continue;
        if (!names.count(text::toUpper(s.name))) {
            std::printf("    ! not in the art file\n");
            missing++;
        }
        for (const char *key : kNamed) {
            const std::string v = ini.get(s.name, key);
            if (!v.empty() && v != "<none>" && !names.count(text::toUpper(v))) {
                std::printf("    ! %s %s not in the art file\n", key, v.c_str());
                missing++;
            }
        }
    }
    std::printf("%zu objects", ini.sections().size());
    if (!names.empty())
        std::printf(", %zu names not in the art file", missing);
    std::printf("\n");
    return 0;
}

const Commands kCommands("terraglyph",
                         {
                             {"eng-strings", "<file>", "a language file's messages, SCOOBY.ENG's", cmdStrings},
                             {"ini-objects", "<object.ini> [art file]",
                              "what each object does; with the art file, the names it doesn't have", cmdObjects},
                         });

} // namespace
