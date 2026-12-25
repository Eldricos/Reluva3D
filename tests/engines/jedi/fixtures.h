// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files Dark Forces is made of, made up for tests: laid out as the
// game's, holding nothing of it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

inline Bytes bytesOf(std::string_view text) {
    return {text.begin(), text.end()};
}

/** Adds numbers of two or four bytes, the lowest first. */
///@{
inline void put16(Bytes &out, std::initializer_list<int> values) {
    for (const int v : values) {
        out.push_back(uint8_t(v));
        out.push_back(uint8_t(v >> 8));
    }
}
inline void put32(Bytes &out, std::initializer_list<size_t> values) {
    for (const size_t v : values)
        put16(out, {int(v & 0xffff), int(v >> 16 & 0xffff)});
}
///@}

inline void put(Bytes &out, const Bytes &more) {
    out.insert(out.end(), more.begin(), more.end());
}

/** Adds text, with zeros up to `size`. */
inline void putName(Bytes &out, const std::string &text, size_t size) {
    put(out, bytesOf(text));
    out.resize(out.size() + size - std::min(size, text.size()));
}

inline void writeBytes(const std::filesystem::path &file, const Bytes &data) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

/** A file to put in an archive. An .lfd's has its type as its ending: "logo.FILM". */
struct Packed {
    std::string name;
    Bytes data;
};

/** A .gob archive. */
inline Bytes makeGob(const std::vector<Packed> &files) {
    Bytes out = bytesOf("GOB\n");
    size_t at = 8;
    for (const Packed &f : files)
        at += f.data.size();
    put32(out, {at});
    Bytes index;
    put32(index, {files.size()});
    for (const Packed &f : files) {
        put32(index, {out.size(), f.data.size()});
        putName(index, f.name, 13);
        put(out, f.data);
    }
    put(out, index);
    return out;
}

/** An .lfd archive. */
inline Bytes makeLfd(const std::vector<Packed> &files) {
    Bytes out;
    const auto header = [&out](const std::string &type, const std::string &name, size_t size) {
        putName(out, type, 4);
        putName(out, name, 8);
        put32(out, {size});
    };
    const auto headerOf = [&](const Packed &f) {
        const size_t dot = f.name.rfind('.');
        header(f.name.substr(dot + 1), f.name.substr(0, dot), f.data.size());
    };
    header("RMAP", "resource", files.size() * 16);
    for (const Packed &f : files)
        headerOf(f);
    for (const Packed &f : files) {
        headerOf(f);
        put(out, f.data);
    }
    return out;
}

} // namespace reluva::test
