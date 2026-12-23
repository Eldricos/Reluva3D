// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/formats/text.h"

#include <cstdlib>
#include <utility>

namespace reluva::phoenixvr {

std::vector<std::string> parseTextList(const std::vector<uint8_t> &data) {
    std::vector<std::string> lines;
    size_t at = 0;
    while (at < data.size()) {
        std::string line;
        while (at < data.size()) {
            const char c = static_cast<char>(data[at++]);
            if (c == '\r') {
                // The game takes the byte after a CR as its LF, whatever it is.
                ++at;
                break;
            }
            if (c == '\n')
                break;
            line += c;
        }
        // A line with no part between its '&'s, or whose first part starts with the comment mark, adds no entry,
        // so the numbers after it move up; an empty one holds its place (0x42e910, 0x42e9f2, 0x42eabb).
        if (!line.empty()) {
            const size_t first = line.find_first_not_of('&');
            if (first == std::string::npos || line.compare(first, 2, "//") == 0)
                continue;
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

const std::string &textEntry(const std::vector<std::string> &list, int n) {
    static const std::string kNone;
    if (n < 1 || static_cast<size_t>(n) > list.size())
        return kNone;
    return list[static_cast<size_t>(n) - 1];
}

std::vector<Message> parseMessages(const std::vector<uint8_t> &data) {
    std::vector<Message> messages;
    for (const std::string &line : parseTextList(data)) {
        // The parts as strtok gives them: runs of '&' are one break, and
        // none is empty.
        std::vector<std::string> parts;
        size_t at = 0;
        while (at < line.size()) {
            const size_t start = line.find_first_not_of('&', at);
            if (start == std::string::npos)
                break;
            const size_t end = line.find('&', start);
            parts.push_back(line.substr(start, end == std::string::npos ? std::string::npos : end - start));
            at = end == std::string::npos ? line.size() : end;
        }
        Message m;
        if (!parts.empty())
            m.text = parts[0];
        if (parts.size() > 1) {
            m.timesLeft = std::atoi(parts[1].c_str());
            m.counted = true;
        }
        messages.push_back(std::move(m));
    }
    return messages;
}

MessageShown showMessage(std::vector<Message> &messages, int n) {
    MessageShown shown;
    if (n == 0) {
        shown.kind = MessageShown::Kind::kClear;
        return shown;
    }
    if (n < 1 || static_cast<size_t>(n) > messages.size())
        return shown;
    Message &m = messages[static_cast<size_t>(n) - 1];
    if (m.timesLeft < 0)
        return shown;
    // The last showing leaves -1, not 0, which would mean "always".
    if (m.timesLeft > 0)
        m.timesLeft = m.timesLeft == 1 ? -1 : m.timesLeft - 1;
    shown.kind = MessageShown::Kind::kShow;
    shown.text = &m.text;
    return shown;
}

} // namespace reluva::phoenixvr
