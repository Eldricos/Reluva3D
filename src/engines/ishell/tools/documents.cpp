// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's iShell commands for a title's documents.

#include "devtools/tool.h"
#include "engines/ishell/formats/document.h"
#include "engines/ishell/formats/media_db.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::ishell;
using namespace reluva::tool;

bool openDb(const char *folder, MediaDb &out) {
    const Error err = out.open(std::filesystem::path(folder) / "Content");
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return !err;
}

bool readParsed(const MediaDb &db, const std::string &name, Document &out) {
    std::string text;
    if (!db.read(name, text)) {
        std::fprintf(stderr, "%s: no such document\n", name.c_str());
        return false;
    }
    if (Error err = parseDocument(text, out)) {
        std::fprintf(stderr, "%s: %s\n", name.c_str(), err.message.c_str());
        return false;
    }
    return true;
}

int cmdDocuments(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ishell documents <game folder> [folder to extract to]\n");
        return 2;
    }
    MediaDb db;
    if (!openDb(argv[2], db))
        return 1;
    for (const MediaDb::Entry &entry : db.entries()) {
        std::printf("%8u  %s\n", entry.size, entry.name.c_str());
        std::string text;
        if (argc < 4 || !db.read(entry.name, text))
            continue;
        std::filesystem::create_directories(argv[3]);
        std::ofstream file(std::filesystem::path(argv[3]) / std::filesystem::path(entry.name).filename(),
                           std::ios::binary);
        file.write(text.data(), std::streamsize(text.size()));
        if (!file) {
            std::fprintf(stderr, "%s: can't be written in %s\n", entry.name.c_str(), argv[3]);
            return 1;
        }
    }
    return 0;
}

std::string quoted(const std::string &text) {
    std::string out = "\"";
    for (const char c : text) {
        char hex[8];
        std::snprintf(hex, sizeof hex, "\\$%02X", unsigned(uint8_t(c)));
        out += c >= ' ' && c < 127 ? std::string(1, c) : hex;
    }
    return out + "\"";
}

void printObject(const Object &object, int depth);

void printValue(const Value &value, int depth) {
    switch (value.kind) {
    case Value::Kind::kInteger:
    case Value::Kind::kReal:
        std::printf("%g", value.number);
        break;
    case Value::Kind::kString:
        std::printf("%s", quoted(value.text).c_str());
        break;
    case Value::Kind::kWord:
        std::printf("%s", value.text.c_str());
        break;
    case Value::Kind::kData:
        std::printf("{%zu numbers}", value.data.size());
        break;
    case Value::Kind::kList:
        for (const Value &item : value.list) {
            std::printf("\n%*s", depth * 2 + 2, "");
            printValue(item, depth + 1);
        }
        break;
    case Value::Kind::kObject:
        printObject(*value.object, depth);
        break;
    case Value::Kind::kNone:
        break;
    }
}

void printObject(const Object &object, int depth) {
    std::printf("%s", object.type.c_str());
    for (const auto &[name, value] : object.properties)
        if (value.kind != Value::Kind::kList && name != "Flags") {
            std::printf(" %s=", name.c_str());
            printValue(value, depth);
        }
    for (const auto &[name, value] : object.properties)
        if (value.kind == Value::Kind::kList) {
            std::printf("\n%*s%s:", depth * 2 + 1, "", name.c_str());
            printValue(value, depth);
        }
}

int cmdDocument(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool ishell document <game folder> <document>\n");
        return 2;
    }
    MediaDb db;
    Document document;
    if (!openDb(argv[2], db) || !readParsed(db, argv[3], document))
        return 1;
    for (const auto &object : document.objects) {
        std::printf("%s ", object->name.c_str());
        printObject(*object, 0);
        std::printf("\n\n");
    }
    return 0;
}

void countTypes(const Object &object, std::map<std::string, int> &counts);

void countTypes(const Value &value, std::map<std::string, int> &counts) {
    if (value.object)
        countTypes(*value.object, counts);
    for (const Value &item : value.list)
        countTypes(item, counts);
}

void countTypes(const Object &object, std::map<std::string, int> &counts) {
    counts[object.type]++;
    for (const auto &[name, value] : object.properties)
        countTypes(value, counts);
}

int cmdTypes(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool ishell types <game folder>\n");
        return 2;
    }
    MediaDb db;
    if (!openDb(argv[2], db))
        return 1;
    std::map<std::string, int> counts;
    int bad = 0;
    for (const MediaDb::Entry &entry : db.entries()) {
        Document document;
        if (!readParsed(db, entry.name, document)) {
            bad++;
            continue;
        }
        for (const auto &object : document.objects)
            countTypes(*object, counts);
    }
    for (const auto &[type, count] : counts)
        std::printf("%6d  %s\n", count, type.c_str());
    std::printf("%zu documents, %d of them can't be read\n", db.entries().size(), bad);
    return bad ? 1 : 0;
}

const Commands kCommands(
    "ishell",
    {
        {"documents", "<game folder> [output folder]", "list a title's documents, and extract them", cmdDocuments},
        {"document", "<game folder> <name>", "print a document as it's parsed", cmdDocument},
        {"types", "<game folder>", "parse every document, and count its elements, events and commands", cmdTypes},
    });

} // namespace
