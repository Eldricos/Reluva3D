// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for what comes with Windows 3.1's games:
// setup disks' compressed files and Windows Write documents
// (common/ms_compress.h, common/winwrite.h).

#include "common/ms_compress.h"
#include "common/stream.h"
#include "common/winwrite.h"
#include "devtools/tool.h"
#include "image/help_html.h"
#include "image/write_html.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;

int cmdExpand(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool expand <file> [output]\n");
        return 2;
    }
    const std::filesystem::path from = argv[2];
    Bytes file;
    if (!readFile(argv[2], file))
        return 1;
    Bytes out;
    if (const reluva::Error e = reluva::expandFile(file, out)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    const std::string name = reluva::expandedName(from.filename().string(), file);
    std::printf("%s: %zu bytes, from %zu\n", name.c_str(), out.size(), file.size());
    if (argc > 3 && !reluva::writeFile(argv[3], out)) {
        std::fprintf(stderr, "can't write %s\n", argv[3]);
        return 1;
    }
    return 0;
}

int cmdWriteHtml(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool wri-html <file.wri> <out.html>\n");
        return 2;
    }
    Bytes file;
    if (!readFile(argv[2], file))
        return 1;
    reluva::winwrite::Document document;
    if (const reluva::Error e = reluva::winwrite::readDocument(file, document)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    int pictures = 0;
    int unread = 0;
    for (const auto &p : document.paragraphs) {
        pictures += p.isPicture;
        unread += p.isPicture && p.picture.kind == reluva::winwrite::Picture::Kind::kUnknown;
    }
    std::printf("%zu paragraphs, %d pictures (%d of a kind not read)\n", document.paragraphs.size(), pictures, unread);
    const std::string html =
        reluva::image::writeDocumentHtml(document, std::filesystem::path(argv[2]).filename().string());
    if (!reluva::writeFile(argv[3], {html.begin(), html.end()})) {
        std::fprintf(stderr, "can't write %s\n", argv[3]);
        return 1;
    }
    return 0;
}

int cmdHelpHtml(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool help-html <file.hlp or .mvb> <out.html>\n");
        return 2;
    }
    Bytes file;
    if (!readFile(argv[2], file))
        return 1;
    std::string html;
    if (const reluva::Error e =
            reluva::image::writeHelpHtml(file, std::filesystem::path(argv[2]).filename().string(), html)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    if (!reluva::writeFile(argv[3], {html.begin(), html.end()})) {
        std::fprintf(stderr, "can't write %s\n", argv[3]);
        return 1;
    }
    return 0;
}

const Commands kCommands(
    "",
    {
        {"expand", "<file> [output]",
         "unpack a setup disk's compressed file (SZDD or KWAJ: SETUP.EX_), and what it was called", cmdExpand},
        {"help-html", "<file.hlp or .mvb> <out.html>", "a Windows Help file or Viewer book as one web page",
         cmdHelpHtml},
        {"wri-html", "<file.wri> <out.html>", "a Windows Write document as a web page, pictures and all", cmdWriteHtml},
    });

} // namespace
