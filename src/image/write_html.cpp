// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "image/write_html.h"

#include "common/text.h"
#include "common/winhelp.h"
#include "image/bmp.h"
#include "image/image.h"
#include "image/metafile.h"

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace reluva::image {

namespace {

using winwrite::Document;
using winwrite::Font;
using winwrite::Paragraph;
using winwrite::Picture;
using winwrite::Run;

constexpr int kTwipsPerInch = 1440;

std::string escaped(const std::string &s) {
    std::string out;
    for (const char c : s) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        case winwrite::kPageBreak:
            out += "<span class=\"page\"></span>";
            break;
        default:
            out += c;
        }
    }
    return out;
}

std::string base64(const std::vector<uint8_t> &data) {
    static constexpr char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (size_t i = 0; i < data.size(); i += 3) {
        const size_t left = data.size() - i;
        const uint32_t v =
            uint32_t(data[i]) << 16 | (left > 1 ? uint32_t(data[i + 1]) << 8 : 0) | (left > 2 ? data[i + 2] : 0u);
        out += kDigits[v >> 18];
        out += kDigits[v >> 12 & 63];
        out += left > 1 ? kDigits[v >> 6 & 63] : '=';
        out += left > 2 ? kDigits[v & 63] : '=';
    }
    return out;
}

std::string points(int twips) {
    return text::format("%gpt", twips / 20.0);
}

// The font by name, then as near as any computer has.
std::string fontFamily(const Document &document, int index) {
    if (index < 0 || size_t(index) >= document.fonts.size())
        return "serif";
    const Font &font = document.fonts[size_t(index)];
    // It goes inside quotes, in an attribute.
    std::string name = font.name;
    std::erase_if(name, [](char c) {
        return uint8_t(c) < ' ' || std::string_view("\"'\\<>&;").find(c) != std::string_view::npos;
    });
    const char *likeIt = "serif";
    if (font.family == Font::Family::kSwiss)
        likeIt = "Arial, sans-serif";
    else if (font.family == Font::Family::kModern)
        likeIt = "'Courier New', monospace";
    else if (font.family == Font::Family::kScript)
        likeIt = "cursive";
    return name.empty() ? likeIt : "'" + name + "', " + likeIt;
}

// The picture's pixels; none for one that can't be shown.
Image drawn(const Picture &picture) {
    Image out;
    if (picture.kind == Picture::Kind::kDib) {
        Bitmap bitmap;
        if (decodeDib(picture.data.data(), picture.data.size(), bitmap))
            return {};
        const Surface &s = bitmap.surface;
        out = {s.w, s.h, s.pixels};
        if (!bitmap.indexed())
            return out;
        out.rgba.clear();
        for (const uint8_t index : s.pixels) {
            const uint8_t *c = bitmap.palette.data() + size_t(index) * 3;
            out.rgba.insert(out.rgba.end(), {c[0], c[1], c[2], 255});
        }
        return out;
    }
    if (picture.kind != Picture::Kind::kMetafile)
        return {};
    constexpr int kPixelsPerInch = 192;
    constexpr int kMaxPixels = 4096;
    out.w = std::min(picture.width * kPixelsPerInch / kTwipsPerInch, kMaxPixels);
    out.h = std::min(picture.height * kPixelsPerInch / kTwipsPerInch, kMaxPixels);
    if (out.w <= 0 || out.h <= 0)
        return {};
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 255);
    if (drawMetafile(picture.data, out))
        return {};
    return out;
}

std::string pictureHtml(const Picture &picture) {
    const Image image = drawn(picture);
    if (image.rgba.empty())
        return "[A picture Reluva can't show]";
    std::string size;
    if (picture.width > 0 && picture.height > 0)
        size = " style=\"width:" + points(picture.width) + ";height:" + points(picture.height) + "\"";
    return "<img alt=\"Picture\"" + size + " src=\"data:image/png;base64," + base64(encodePng(image)) + "\">";
}

std::string runHtml(const Document &document, const Run &run) {
    std::string style =
        "font-family:" + fontFamily(document, run.font) + text::format(";font-size:%gpt", run.halfPoints / 2.0);
    if (run.bold)
        style += ";font-weight:bold";
    if (run.italic)
        style += ";font-style:italic";
    if (run.underline)
        style += ";text-decoration:underline";
    if (run.raised)
        style += text::format(";line-height:0;vertical-align:%gpt", run.raised / 2.0);
    return "<span style=\"" + style + "\">" + escaped(run.text) + "</span>";
}

std::string paragraphHtml(const Document &document, const Paragraph &p) {
    static constexpr const char *kAligns[] = {"left", "center", "right", "justify"};
    std::string style = std::string("text-align:") + kAligns[size_t(p.align)];
    if (p.leftIndent)
        style += ";margin-left:" + points(p.leftIndent);
    if (p.rightIndent)
        style += ";margin-right:" + points(p.rightIndent);
    if (p.firstIndent)
        style += ";text-indent:" + points(p.firstIndent);
    constexpr int kSingle = 240;
    if (p.lineSpacing > kSingle)
        style += text::format(";line-height:%g", 1.2 * p.lineSpacing / kSingle);
    std::string out = "<p style=\"" + style + "\">";
    if (p.isPicture)
        out += pictureHtml(p.picture);
    for (const Run &run : p.runs)
        out += runHtml(document, run);
    if (!p.isPicture && p.runs.empty())
        out += "<br>"; // or it would have no height
    return out + "</p>\n";
}

std::string pngHtml(int width, int height, std::vector<uint8_t> rgba) {
    return "<img src=\"data:image/png;base64," + base64(encodePng({width, height, std::move(rgba)})) + "\" alt=\"\">";
}

// A topic's text with its marks (winhelp.h) as links to the topics on the page, and pictures.
std::string topicHtml(const std::vector<uint8_t> &file, const std::string &text) {
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        const size_t mark = text.find_first_of("\x01\x02\x03", at);
        out += escaped(text.substr(at, mark - at));
        if (mark == std::string::npos)
            break;
        at = mark + 1;
        if (text[mark] == winhelp::kLinkEnd) {
            out += "</a>";
            continue;
        }
        const size_t close = text.find(text[mark], at);
        if (close == std::string::npos)
            break;
        const int number = std::atoi(text.substr(at, close - at).c_str());
        at = close + 1;
        winhelp::Picture picture;
        if (text[mark] == winhelp::kLinkMark)
            out += "<a href=\"#topic" + std::to_string(number) + "\">";
        else if (!winhelp::readPicture(file, number, picture, drawHelpMetafile))
            out += pngHtml(picture.width, picture.height, std::move(picture.rgba));
    }
    return out;
}

} // namespace

Error writeHelpHtml(const std::vector<uint8_t> &file, std::string_view contents, const std::string &title,
                    std::string &out) {
    std::vector<winhelp::Topic> topics;
    winhelp::Navigation navigation;
    if (Error err = winhelp::readHelp(file, topics, &navigation, contents))
        return err;
    out = "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>" + escaped(title) +
          "</title>\n<style>\nbody { color: black; background: white; font: 12pt/1.4 sans-serif; margin: 2em auto; "
          "padding: 0 1em; max-width: 48em; }\n"
          "div { white-space: pre-wrap; tab-size: 8; }\n"
          "img { max-width: 100%; vertical-align: middle; }\n"
          "h2 { border-top: 1px solid gray; padding-top: 1em; break-after: avoid; }\n"
          "</style>\n</head>\n<body>\n<h1>" +
          escaped(title) + "</h1>\n";
    for (const winhelp::Navigation::Entry &entry : navigation.contents) {
        const std::string label = escaped(entry.label);
        out += "<p style=\"margin: 0 0 0 " + std::to_string(2 * std::max(entry.depth - 1, 0)) + "em\">" +
               (entry.topic < 0 ? "<b>" + label + "</b>"
                                : "<a href=\"#topic" + std::to_string(entry.topic) + "\">" + label + "</a>") +
               "</p>\n";
    }
    for (size_t i = 0; i < topics.size(); ++i) {
        const winhelp::Topic &topic = topics[i];
        if (topic.title.empty() && topic.text.empty())
            continue;
        out += "<h2 id=\"topic" + std::to_string(i) + "\">" + escaped(topic.title) + "</h2>\n<div>" +
               topicHtml(file, topic.text) + "</div>\n";
    }
    out += "</body>\n</html>\n";
    return Error::success();
}

std::string writeDocumentHtml(const Document &document, const std::string &title) {
    std::string out = "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>" + escaped(title) +
                      "</title>\n<style>\nbody { color: black; background: white; margin: 2em auto; padding: 0 1em; "
                      "max-width: " +
                      points(document.textWidth) +
                      "; }\n"
                      "p { margin: 0; line-height: 1.2; white-space: pre-wrap; tab-size: 0.5in; }\n"
                      "img { max-width: 100%; }\n"
                      ".page { display: block; break-after: page; border-top: 1px dashed gray; margin: 1em 0; }\n"
                      "@media print { .page { border: none; } }\n"
                      "</style>\n</head>\n<body>\n";
    // Headers and footers, once each: a web page has no pages to repeat them on.
    for (const Paragraph::Place place : {Paragraph::Place::kHeader, Paragraph::Place::kBody, Paragraph::Place::kFooter})
        for (const Paragraph &p : document.paragraphs)
            if (p.place == place)
                out += paragraphHtml(document, p);
    return out + "</body>\n</html>\n";
}

} // namespace reluva::image
