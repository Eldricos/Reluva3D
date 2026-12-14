// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Read from NSIS's own sources (zlib licence), 2.46 and 3.11, as their
// documentation: exehead/fileform.h (the firstheader, header, section and
// entry layouts, the instructions' numbers, the string codes),
// exehead/fileform.c (how the installer finds and unpacks its data) and
// exehead/exec.c (each instruction's parameters).

#include "common/nsis.h"

#include "common/bzip2.h"
#include "common/inflate.h"
#include "common/text.h"
#include "common/zip.h"

#include <lzma.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <memory>
#include <set>

namespace reluva {

namespace {

constexpr size_t kFirstHeaderSize = 28;
constexpr uint32_t kFlagsMask = 15;
constexpr uint32_t kNoCrc = 4;
constexpr uint32_t kCompressed = 0x80000000;
constexpr uint32_t kMaxHeader = 64 * 1024 * 1024;
constexpr size_t kEntrySize = 28; // the instruction's number and 6 parameters
constexpr size_t kBlocks = 8;     // pages, sections, entries, strings, language tables, colours, font, data
constexpr uint32_t kSelected = 1; // a section's flag: chosen when the installer starts

// The instructions Reluva looks at; their numbers are the same from NSIS 2.0 to 3.11.
enum Op : int32_t {
    kRet = 1,
    kJump = 2,
    kAbort = 3,
    kQuit = 4,
    kCall = 5,
    kCreateDir = 11,
    kIfFileExists = 12,
    kIfFlag = 14,
    kRename = 16,
    kTempFileName = 19,
    kExtractFile = 20,
    kDeleteFile = 21,
    kMessageBox = 22,
    kRemoveDir = 23,
    kAssign = 25,
    kStrCmp = 26,
    kIntCmp = 28,
    kIsWindow = 34,
    kShellExec = 40,
    kExecute = 41,
    kRegisterDll = 44,
    kCopyFiles = 46,
    kWriteIni = 48,
    kFileOpen = 55,
};

// Its variables' numbers: $0 to $9, $R0 to $R9, $CMDLINE, then these.
constexpr int kInstDir = 21;
constexpr int kOutDir = 22;
constexpr int kTemp = 25;
constexpr int kPluginsDir = 26;
constexpr int kSavedOutDir = 31;

constexpr uint32_t kGenericWrite = 0x40000000;

constexpr size_t kMaxCalls = 64;
// Instructions followed, counting each again on each way through: far
// more than a mod's installer needs, few enough to take a moment.
constexpr size_t kMaxSteps = 1000000;

// Plugins that only show pages or ask things, which change no files of the game's.
constexpr std::array<std::string_view, 11> kPagePlugins = {
    "nsdialogs", "system",  "langdll",   "installoptions", "startmenu", "userinfo",
    "banner",    "bgimage", "advsplash", "splash",         "math",
};

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

int32_t le32s(const uint8_t *p) {
    return static_cast<int32_t>(le32(p));
}

bool readAt(std::ifstream &in, uint64_t at, uint8_t *out, size_t size) {
    in.clear();
    in.seekg(static_cast<std::streamoff>(at));
    in.read(reinterpret_cast<char *>(out), static_cast<std::streamsize>(size));
    return static_cast<size_t>(in.gcount()) == size;
}

std::string utf8(const std::filesystem::path &path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

void appendUtf8(std::string &out, uint32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xc0 | c >> 6);
        out += static_cast<char>(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xe0 | c >> 12);
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (c & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | c >> 18);
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (c & 0x3f));
    }
}

Error decodeLzma(const uint8_t *data, size_t size, size_t maxSize, std::vector<uint8_t> &out) {
    // NSIS writes the coder's 5 bytes of properties, then the stream to its end marker.
    if (size < 5)
        return Error::fail("Damaged LZMA data");
    lzma_filter filters[2] = {{LZMA_FILTER_LZMA1, nullptr}, {LZMA_VLI_UNKNOWN, nullptr}};
    if (lzma_properties_decode(&filters[0], nullptr, data, 5) != LZMA_OK)
        return Error::fail("Damaged LZMA data");
    lzma_stream stream = LZMA_STREAM_INIT;
    const lzma_ret started = lzma_raw_decoder(&stream, filters);
    free(filters[0].options); // NOLINT(cppcoreguidelines-no-malloc): liblzma allocated it with malloc
    if (started != LZMA_OK)
        return Error::fail("Can't unpack LZMA data");
    std::unique_ptr<lzma_stream, void (*)(lzma_stream *)> end(&stream, lzma_end);
    std::vector<uint8_t> result;
    std::array<uint8_t, 64 * 1024> chunk{};
    stream.next_in = data + 5;
    stream.avail_in = size - 5;
    for (;;) {
        stream.next_out = chunk.data();
        stream.avail_out = chunk.size();
        const lzma_ret got = lzma_code(&stream, LZMA_RUN);
        result.insert(result.end(), chunk.data(), stream.next_out);
        if (result.size() > maxSize)
            return Error::fail("LZMA data comes to more than " + std::to_string(maxSize) + " bytes");
        if (got == LZMA_STREAM_END)
            break;
        // Out of input, liblzma says so itself (LZMA_BUF_ERROR).
        if (got != LZMA_OK)
            return Error::fail("Damaged LZMA data");
    }
    out = std::move(result);
    return Error::success();
}

// Where a path from the script starts: a variable Reluva knows, the
// folder it unpacks to at the time, or anywhere else. kSavedOutDir is
// $_OUTDIR, where `File /r` keeps $OUTDIR while it makes its folders.
enum class Root { kInstDir, kOutDir, kSavedOutDir, kTemp, kPlugins, kOther };

struct ScriptPath {
    Root root = Root::kOther;
    bool computed = false; ///< a variable or language string Reluva can't know decides it
    std::string rest;      ///< under the root, '/' separated
    std::string shown;     ///< as the script has it, for a reason
    int variable = -1;     ///< the variable that is all of it, if one is
};

// The parts of a header that the script is followed through.
class Script {
public:
    Script(const std::vector<uint8_t> &header, const std::string &where) : _h(header), _where(where) {}

    Error parse() {
        if (_h.size() < 4 + kBlocks * 8)
            return damaged();
        for (size_t i = 0; i < kBlocks; ++i) {
            _offsets[i] = le32(&_h[4 + i * 8]);
            _counts[i] = le32(&_h[4 + i * 8 + 4]);
        }
        const uint32_t sections = _offsets[1];
        const uint32_t entries = _offsets[2];
        _strings = _offsets[3];
        _stringsEnd = _offsets[4];
        if (_counts[1] == 0)
            return Error::fail(_where + " is an NSIS installer with nothing to install");
        if (entries <= sections || (entries - sections) % _counts[1] || _strings < entries ||
            uint64_t(entries) + uint64_t(_counts[2]) * kEntrySize > _strings || _stringsEnd < _strings ||
            _stringsEnd > _h.size())
            return damaged();
        _sectionSize = (entries - sections) / _counts[1];
        // A section ends with its name, NSIS_MAX_STRLEN (1024) characters of one or two bytes.
        if (_sectionSize == 24 + 2048)
            _unicode = true;
        else if (_sectionSize != 24 + 1024)
            return Error::fail(_where + " is an NSIS installer of a kind Reluva doesn't read (sections of " +
                               std::to_string(_sectionSize) + " bytes)");
        _sections = sections;
        _entries = entries;
        _ansiCodes = _unicode ? 1 : ansiCodes();
        return Error::success();
    }

    uint32_t sectionCount() const { return _counts[1]; }
    uint32_t entryCount() const { return _counts[2]; }

    // A section's flags, first instruction and how many.
    void section(uint32_t index, uint32_t &flags, int32_t &code, int32_t &size) const {
        const uint8_t *s = &_h[_sections + index * _sectionSize];
        flags = le32(s + 8);
        code = le32s(s + 12);
        size = le32s(s + 16);
    }

    std::array<int32_t, 7> entry(uint32_t index) const {
        std::array<int32_t, 7> out{};
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = le32s(&_h[_entries + index * kEntrySize + i * 4]);
        return out;
    }

    // A string from the table, its first variable taken as its root.
    ScriptPath path(int32_t offset) const {
        ScriptPath out;
        if (offset < 0) {
            out.shown = "(a string in the installer's language)";
            out.computed = true;
            return out;
        }
        const size_t unit = _unicode ? 2 : 1;
        size_t at = _strings + static_cast<size_t>(offset) * unit;
        bool first = true;
        bool known = true;
        std::string text;
        while (at + unit <= _stringsEnd) {
            const uint32_t c = _unicode ? uint32_t(_h[at]) | uint32_t(_h[at + 1]) << 8 : _h[at];
            at += unit;
            if (c == 0)
                break;
            const int code = codeOf(c);
            if (code == 0) {
                appendChar(text, c, at);
                first = false;
                out.variable = -1;
                continue;
            }
            if (code == 4) { // the next character as it is
                if (at + unit > _stringsEnd)
                    break;
                const uint32_t next = _unicode ? uint32_t(_h[at]) | uint32_t(_h[at + 1]) << 8 : _h[at];
                at += unit;
                appendChar(text, next, at);
                first = false;
                out.variable = -1;
                continue;
            }
            // A variable, a shell folder or a language string: 2 more bytes.
            if (at + 2 > _stringsEnd)
                break;
            const int value = ((_h[at + 1] & 0x7f) << 7) | (_h[at] & 0x7f);
            at += 2;
            out.variable = first && code == 3 ? value : -1;
            if (code == 3 && first &&
                (value == kInstDir || value == kOutDir || value == kSavedOutDir || value == kTemp ||
                 value == kPluginsDir)) {
                out.root = value == kInstDir       ? Root::kInstDir
                           : value == kOutDir      ? Root::kOutDir
                           : value == kSavedOutDir ? Root::kSavedOutDir
                           : value == kTemp        ? Root::kTemp
                                                   : Root::kPlugins;
                text += value == kInstDir       ? "$INSTDIR"
                        : value == kOutDir      ? "$OUTDIR"
                        : value == kSavedOutDir ? "$_OUTDIR"
                        : value == kTemp        ? "$TEMP"
                                                : "$PLUGINSDIR";
            } else {
                known = false;
                out.computed = out.computed || code != 2;
                text += code == 3   ? "$" + std::to_string(value)
                        : code == 2 ? "(a Windows folder)"
                                    : "(a language string)";
            }
            first = false;
        }
        out.shown = text;
        if (!known) {
            out.root = Root::kOther;
            return out;
        }
        std::string rest = text;
        if (out.root != Root::kOther)
            rest =
                text.substr(text.find_first_of("\\/") == std::string::npos ? text.size() : text.find_first_of("\\/"));
        else if (rest.size() >= 2 && (rest[1] == ':' || (rest[0] == '\\' && rest[1] == '\\')))
            return out; // a drive or a network folder
        else
            out.root = Root::kOutDir; // relative: to the folder it unpacks to at the time
        std::replace(rest.begin(), rest.end(), '\\', '/');
        std::string clean;
        for (size_t start = 0; start <= rest.size();) {
            const size_t slash = (std::min)(rest.find('/', start), rest.size());
            const std::string part = rest.substr(start, slash - start);
            start = slash + 1;
            if (part.empty() || part == ".")
                continue;
            if (part == "..") {
                out.root = Root::kOther;
                return out;
            }
            clean += (clean.empty() ? "" : "/") + part;
        }
        out.rest = clean;
        return out;
    }

private:
    Error damaged() const { return Error::fail(_where + " is a damaged NSIS installer"); }

    // 0 for a plain character; else 1 a language string, 2 a shell folder, 3 a variable, 4 skip.
    int codeOf(uint32_t c) const {
        if (_ansiCodes == 1)
            return c >= 1 && c <= 4 ? static_cast<int>(c) : 0;
        // NSIS 2's ANSI installers: 255 a language string, 254 a shell folder, 253 a variable, 252 skip.
        return c >= 252 ? static_cast<int>(256 - c) : 0;
    }

    void appendChar(std::string &text, uint32_t c, size_t &at) const {
        if (_unicode && c >= 0xd800 && c < 0xdc00 && at + 2 <= _stringsEnd) {
            const uint32_t low = uint32_t(_h[at]) | uint32_t(_h[at + 1]) << 8;
            if (low >= 0xdc00 && low < 0xe000) {
                at += 2;
                c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
            }
        }
        appendUtf8(text, c); // an ANSI installer's bytes taken as Latin-1
    }

    // Which codes an ANSI installer's strings use: NSIS 3's 1 to 4, or NSIS
    // 2's 252 to 255, told by which of them comes before a variable's two
    // bytes (both with their top bit set) more often.
    int ansiCodes() const {
        int three = 0;
        int two = 0;
        for (size_t i = _strings; i + 2 < _stringsEnd; ++i) {
            if (!(_h[i + 1] & 0x80) || !(_h[i + 2] & 0x80))
                continue;
            three += _h[i] >= 1 && _h[i] <= 3;
            two += _h[i] >= 253;
        }
        return two > three ? 2 : 1;
    }

    const std::vector<uint8_t> &_h;
    const std::string &_where;
    std::array<uint32_t, kBlocks> _offsets{};
    std::array<uint32_t, kBlocks> _counts{};
    uint32_t _sections = 0;
    uint32_t _entries = 0;
    uint32_t _sectionSize = 0;
    size_t _strings = 0;
    size_t _stringsEnd = 0;
    bool _unicode = false;
    int _ansiCodes = 1;
};

std::string listed(const std::vector<std::string> &names) {
    std::string out;
    const size_t shown = std::min<size_t>(names.size(), 3);
    for (size_t i = 0; i < shown; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > shown)
        out += " and " + std::to_string(names.size() - shown) + " more";
    return out;
}

// Where the installer unpacks to at a point in its script, and what's
// called: what one way through the script carries along.
struct WalkState {
    ScriptPath outDir{Root::kOther, true, "", "$OUTDIR"}; // NSIS sets none before its sections run
    std::optional<ScriptPath> savedOutDir;                // unset when it's what Reluva can't know
    // The variable the instruction before named a new temporary file in:
    // NSIS's own start for $PLUGINSDIR deletes that file next, to make a
    // folder there.
    int tempVariable = -1;
    std::vector<int32_t> returns; // where each call returns to

    std::string key() const {
        std::string out = std::to_string(tempVariable);
        for (const ScriptPath *p : {&outDir, savedOutDir ? &*savedOutDir : nullptr}) {
            out += p ? "|" + std::to_string(static_cast<int>(p->root)) + (p->computed ? "c" : "") + p->rest + "|" +
                           p->shown
                     : "|-";
        }
        for (const int32_t at : returns)
            out += "|" + std::to_string(at);
        return out;
    }
};

// What following the script finds: its files under $INSTDIR by data
// offset, and what Reluva can't do. Every way through the sections chosen
// when it starts is followed, whichever way its tests would go: each jump
// and the instruction after it, into each function called and back.
struct Walk {
    explicit Walk(const Script &s) : script(s) {}

    const Script &script;
    std::map<std::string, std::pair<std::string, uint32_t>> files; // normalized name -> name, data offset
    std::vector<std::string> fileOrder;
    std::map<std::string, std::vector<std::string>> refused; // reason -> what it names
    std::vector<std::string> reasons;                        // in the order first found
    size_t steps = 0;

    void refuse(const std::string &reason, const std::string &what) {
        auto &list = refused[reason];
        if (list.empty())
            reasons.push_back(reason);
        if (std::find(list.begin(), list.end(), what) == list.end())
            list.push_back(what);
    }

    // A path as the folder it unpacks to at the time makes it.
    static ScriptPath resolve(ScriptPath p, const WalkState &state) {
        if (p.root == Root::kSavedOutDir && !state.savedOutDir) {
            p.root = Root::kOther;
            p.computed = true;
            return p;
        }
        if (p.root != Root::kOutDir && p.root != Root::kSavedOutDir)
            return p;
        const ScriptPath &dir = p.root == Root::kOutDir ? state.outDir : *state.savedOutDir;
        const std::string_view named = p.root == Root::kOutDir ? "$OUTDIR" : "$_OUTDIR";
        p.shown = p.shown.starts_with(named) ? dir.shown + p.shown.substr(named.size()) : dir.shown + "\\" + p.shown;
        p.root = dir.root;
        p.computed = p.computed || dir.computed;
        p.rest = dir.rest.empty() ? p.rest : p.rest.empty() ? dir.rest : dir.rest + "/" + p.rest;
        return p;
    }

    // A path the installer changes: refused unless it's in its own temporary folders.
    void touches(int32_t offset, const WalkState &state, const std::string &reason) {
        const ScriptPath p = resolve(script.path(offset), state);
        if (p.root == Root::kInstDir || p.root == Root::kOther)
            refuse(reason, p.shown);
    }

    // The section starting at `from`, from each of `starts`; the states it can end in.
    std::vector<WalkState> section(int32_t from, const std::vector<WalkState> &starts) {
        std::vector<WalkState> ends;
        std::set<std::string> ended;
        std::set<std::pair<int32_t, std::string>> seen;
        std::vector<std::pair<int32_t, WalkState>> todo;
        for (const auto &start : starts)
            todo.emplace_back(from, start);
        while (!todo.empty()) {
            auto [at, state] = std::move(todo.back());
            todo.pop_back();
            if (!seen.emplace(at, state.key()).second)
                continue;
            if (++steps > kMaxSteps) {
                refuse("has more ways through its script than Reluva follows", "");
                return {};
            }
            if (at < 0 || static_cast<uint32_t>(at) >= script.entryCount()) {
                refuse("jumps outside its script", "");
                continue;
            }
            step(at, std::move(state), todo, ends, ended);
        }
        return ends;
    }

    // Where a jump parameter goes: the next instruction for 0, else its address plus 1.
    void jump(int32_t at, int32_t to, const WalkState &state, std::vector<std::pair<int32_t, WalkState>> &todo) {
        if (to < 0)
            refuse("jumps to code it works out as it runs", "");
        else
            todo.emplace_back(to == 0 ? at + 1 : to - 1, state);
    }

    void step(int32_t at, WalkState state, std::vector<std::pair<int32_t, WalkState>> &todo,
              std::vector<WalkState> &ends, std::set<std::string> &ended) {
        const auto e = script.entry(static_cast<uint32_t>(at));
        const int justNamed = state.tempVariable;
        state.tempVariable = e[0] == kTempFileName ? e[1] : -1;
        switch (e[0]) {
        case kRet:
            if (state.returns.empty()) {
                if (ended.insert(state.key()).second)
                    ends.push_back(std::move(state));
            } else {
                const int32_t back = state.returns.back();
                state.returns.pop_back();
                todo.emplace_back(back, std::move(state));
            }
            return;
        case kAbort:
        case kQuit:
            return; // the installation stops there
        case kCall:
            if (e[1] <= 0)
                return refuse("calls code it works out as it runs", "");
            if (state.returns.size() >= kMaxCalls)
                return refuse("calls code deeper than Reluva follows", "");
            state.returns.push_back(at + 1);
            todo.emplace_back(e[1] - 1, std::move(state));
            return;
        case kJump:
            return jump(at, e[1], state, todo);
        case kIfFileExists:
        case kIsWindow:
            jump(at, e[2], state, todo);
            return jump(at, e[3], state, todo);
        case kIfFlag:
            jump(at, e[1], state, todo);
            return jump(at, e[2], state, todo);
        case kStrCmp:
            jump(at, e[3], state, todo);
            return jump(at, e[4], state, todo);
        case kIntCmp:
            jump(at, e[3], state, todo);
            jump(at, e[4], state, todo);
            return jump(at, e[5], state, todo);
        case kMessageBox: // one jump for each of two answers, the next instruction for any other
            jump(at, e[4], state, todo);
            jump(at, e[6], state, todo);
            return jump(at, 0, state, todo);
        case kAssign:
            if (e[1] == kSavedOutDir) {
                // Whole, as `File /r` copies it; any other value isn't followed.
                const ScriptPath from = script.path(e[2]);
                if (from.variable == kOutDir && !e[3] && !e[4])
                    state.savedOutDir = state.outDir;
                else
                    state.savedOutDir.reset();
            }
            break;
        case kCreateDir:
            if (e[2])
                state.outDir = resolve(script.path(e[1]), state);
            break;
        case kExtractFile: {
            const ScriptPath p = resolve(script.path(e[2]), state);
            if (p.root == Root::kTemp || p.root == Root::kPlugins)
                break; // its own, for while it runs
            if (p.root != Root::kInstDir) {
                refuse(p.computed ? "puts files where it works out as it runs" : "puts files outside the game's folder",
                       p.shown);
                break;
            }
            if (p.rest.empty()) {
                refuse("puts files where it works out as it runs", p.shown);
                break;
            }
            const std::string key = normalizeArchiveName(p.rest);
            const auto [it, added] = files.try_emplace(key, p.rest, static_cast<uint32_t>(e[3]));
            if (added)
                fileOrder.push_back(key);
            else if (it->second.second != static_cast<uint32_t>(e[3]))
                refuse("puts different files in one place, as choices made while it runs decide",
                       "$INSTDIR\\" + p.rest);
            break;
        }
        case kDeleteFile:
            if (justNamed < 0 || script.path(e[1]).variable != justNamed)
                touches(e[1], state, "deletes files");
            break;
        case kRename:
            touches(e[1], state, "moves or renames files");
            break;
        case kRemoveDir:
            touches(e[1], state, "removes folders");
            break;
        case kCopyFiles:
            touches(e[2], state, "copies files");
            break;
        case kWriteIni:
            touches(e[4], state, "writes settings into files");
            break;
        case kFileOpen:
            if (static_cast<uint32_t>(e[2]) & kGenericWrite)
                touches(e[4], state, "writes to files");
            break;
        case kExecute:
            refuse("runs programs as it installs", script.path(e[1]).shown);
            break;
        case kShellExec:
            refuse("runs programs as it installs", script.path(e[2]).shown);
            break;
        case kRegisterDll: {
            const ScriptPath p = resolve(script.path(e[1]), state);
            std::string name = p.rest.substr(p.rest.rfind('/') == std::string::npos ? 0 : p.rest.rfind('/') + 1);
            name = text::toLower(name);
            if (name.ends_with(".dll"))
                name.resize(name.size() - 4);
            if (p.root == Root::kPlugins &&
                std::find(kPagePlugins.begin(), kPagePlugins.end(), name) != kPagePlugins.end())
                break;
            refuse(p.root == Root::kPlugins ? "uses plugins that may change files as it installs"
                                            : "runs programs as it installs",
                   p.root == Root::kPlugins ? name : p.shown);
            break;
        }
        default:
            break;
        }
        todo.emplace_back(at + 1, std::move(state));
    }

    std::string why() const {
        std::string out;
        for (size_t i = 0; i < reasons.size(); ++i) {
            const auto &names = refused.at(reasons[i]);
            std::vector<std::string> shown;
            for (const auto &name : names)
                if (!name.empty())
                    shown.push_back(name);
            out += (i == 0                    ? ""
                    : i + 1 == reasons.size() ? " and "
                                              : ", ") +
                   reasons[i] + (shown.empty() ? "" : " (" + listed(shown) + ")");
        }
        return out;
    }
};

} // namespace

bool isNsisHeader(const uint8_t *head, size_t size) {
    return size >= kFirstHeaderSize && (le32(head) & ~kFlagsMask) == 0 && le32(head + 4) == 0xdeadbeef &&
           std::memcmp(head + 8, "NullsoftInst", 12) == 0;
}

Error NsisInstaller::unpack(const uint8_t *data, size_t size, size_t maxSize, std::vector<uint8_t> &out) const {
    size_t used = 0;
    switch (_method) {
    case Method::kLzma:
        return decodeLzma(data, size, maxSize, out);
    case Method::kBzip2:
        return decodeNsisBzip2(data, size, out, used, maxSize);
    case Method::kDeflate:
        break;
    }
    return inflateStream(data, size, out, used, maxSize);
}

Error NsisInstaller::checkCrc(std::ifstream &in) const {
    if (!_crc)
        return Error::success();
    // NSIS checks from the file's 513th byte to the CRC; the first 512 can
    // change without it (a signature's checksum in the program's header).
    uint32_t sum = 0;
    std::vector<uint8_t> chunk(1024 * 1024);
    for (uint64_t at = std::min<uint64_t>(512, _end); at < _end;) {
        const size_t n = static_cast<size_t>(std::min<uint64_t>(chunk.size(), _end - at));
        if (!readAt(in, at, chunk.data(), n))
            return Error::fail("Can't read " + _where);
        sum = crc32(chunk.data(), n, sum);
        at += n;
    }
    std::array<uint8_t, 4> stored{};
    if (!readAt(in, _end, stored.data(), stored.size()) || le32(stored.data()) != sum)
        return Error::fail("");
    return Error::success();
}

Error NsisInstaller::stream(std::ifstream &in, std::vector<uint8_t> &out) const {
    std::vector<uint8_t> packed(static_cast<size_t>(_end - _headerAt));
    if (!readAt(in, _headerAt, packed.data(), packed.size()))
        return Error::fail("Can't read " + _where);
    if (Error e = unpack(packed.data(), packed.size(), static_cast<size_t>(_maxFileBytes), out))
        return Error::fail("Can't unpack " + _where + ": " + e.message);
    return Error::success();
}

Error NsisInstaller::item(const std::vector<uint8_t> &solid, std::ifstream &in, uint32_t at, uint64_t maxSize,
                          const std::string &name, std::vector<uint8_t> &out) const {
    const std::string damaged = _where + " is a damaged NSIS installer";
    if (_solid) {
        if (uint64_t(at) + 4 > solid.size())
            return Error::fail(damaged);
        const uint32_t size = le32(&solid[at]);
        if (size & kCompressed || uint64_t(size) > solid.size() - at - 4)
            return Error::fail(damaged);
        out.assign(solid.begin() + at + 4, solid.begin() + at + 4 + size);
        return Error::success();
    }
    std::array<uint8_t, 4> head{};
    const uint64_t from = _dataStart + at;
    if (from + 4 > _end || !readAt(in, from, head.data(), head.size()))
        return Error::fail(damaged);
    const uint32_t size = le32(head.data()) & ~kCompressed;
    if (uint64_t(size) > _end - from - 4)
        return Error::fail(damaged);
    const std::string tooLarge = _where + ": " + name + " is too large to unpack";
    if (!(le32(head.data()) & kCompressed) && size > maxSize)
        return Error::fail(tooLarge);
    std::vector<uint8_t> bytes(size);
    if (!readAt(in, from + 4, bytes.data(), size))
        return Error::fail("Can't read " + _where);
    if (!(le32(head.data()) & kCompressed)) {
        out = std::move(bytes);
        return Error::success();
    }
    // A byte more than may be kept, to tell a file too large from damage.
    const size_t cap = static_cast<size_t>(std::min<uint64_t>(maxSize, SIZE_MAX - 1)) + 1;
    if (Error e = unpack(bytes.data(), bytes.size(), cap, out))
        return Error::fail("Can't unpack a file from " + _where + ": " + e.message);
    if (out.size() > maxSize)
        return Error::fail(tooLarge);
    return Error::success();
}

Error NsisInstaller::open(const std::filesystem::path &path, uint64_t offset, size_t maxFiles, uint64_t maxFileBytes,
                          uint64_t maxTotalBytes) {
    _path = path;
    _where = utf8(path.filename());
    _maxFileBytes = maxFileBytes;
    _files.clear();
    _items.clear();
    const std::string damaged = _where + " is a damaged NSIS installer";
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Can't read " + _where);
    const uint64_t fileSize = static_cast<uint64_t>(in.tellg());
    std::array<uint8_t, kFirstHeaderSize> first{};
    if (!readAt(in, offset, first.data(), first.size()) || !isNsisHeader(first.data(), first.size()))
        return Error::fail(_where + " isn't an NSIS installer");
    const uint32_t flags = le32(first.data());
    const uint32_t headerSize = le32(&first[20]);
    const uint32_t all = le32(&first[24]);
    const bool crc = !(flags & kNoCrc);
    if (all < kFirstHeaderSize + (crc ? 4 : 0) || offset + all > fileSize || headerSize > kMaxHeader ||
        headerSize < 4 + kBlocks * 8)
        return Error::fail(damaged);
    _headerAt = offset + kFirstHeaderSize;
    _end = offset + all - (crc ? 4 : 0);

    _fileSize = fileSize;
    _crc = crc;
    if (Error e = checkCrc(in))
        return Error::fail(e.message.empty() ? _where + " is a damaged NSIS installer (its CRC doesn't match)"
                                             : e.message);

    // Not solid: the header is one block, a length (its top bit set if
    // compressed) and its bytes. Solid: everything after the firstheader is
    // one stream, holding the header's length and bytes, then the data.
    std::array<uint8_t, 8> start{};
    if (!readAt(in, _headerAt, start.data(), std::min<uint64_t>(start.size(), _end - _headerAt)))
        return Error::fail(damaged);
    // Which compressor isn't kept: NSIS's LZMA properties are always 0x5D and
    // its bzip2 blocks start 0x31, so those are tried first, then the others,
    // as a deflate stream can start with either.
    const auto methodsFor = [](const uint8_t *head) {
        const Method first = head[0] == 0x5d ? Method::kLzma : head[0] == 0x31 ? Method::kBzip2 : Method::kDeflate;
        std::vector<Method> out{first};
        for (const Method m : {Method::kDeflate, Method::kLzma, Method::kBzip2})
            if (m != first)
                out.push_back(m);
        return out;
    };
    std::vector<uint8_t> header;
    std::vector<uint8_t> solid;
    const uint32_t lead = le32(start.data());
    const uint64_t leadSize = lead & ~kCompressed;
    if (lead == headerSize) {
        header.resize(headerSize);
        if (!readAt(in, _headerAt + 4, header.data(), headerSize))
            return Error::fail(damaged);
        _solid = false;
        _dataStart = _headerAt + 4 + headerSize;
    } else if ((lead & kCompressed) && _headerAt + 4 + leadSize <= _end && leadSize > 0) {
        std::vector<uint8_t> packed(static_cast<size_t>(leadSize));
        if (!readAt(in, _headerAt + 4, packed.data(), packed.size()))
            return Error::fail(damaged);
        _solid = true;
        for (const Method method : methodsFor(packed.data())) {
            _method = method;
            if (!unpack(packed.data(), packed.size(), headerSize, header) && header.size() == headerSize) {
                _solid = false;
                break;
            }
        }
        _dataStart = _headerAt + 4 + leadSize;
    } else {
        _solid = true;
    }
    if (_solid) {
        // If none works, what the likeliest says is the most use.
        std::optional<Error> likeliest;
        bool found = false;
        for (const Method method : methodsFor(start.data())) {
            _method = method;
            solid.clear();
            Error e = stream(in, solid);
            if (!e && solid.size() >= 4 + uint64_t(headerSize) && le32(solid.data()) == headerSize) {
                found = true;
                break;
            }
            if (!likeliest)
                likeliest = e ? e : Error::fail(damaged);
        }
        if (!found)
            return *likeliest;
        header.assign(solid.begin() + 4, solid.begin() + 4 + headerSize);
        solid.erase(solid.begin(), solid.begin() + 4 + headerSize);
    }

    Script script(header, _where);
    if (Error e = script.parse())
        return e;
    // The sections run one after another, each from where the one before can end.
    Walk walk(script);
    std::vector<WalkState> states(1);
    for (uint32_t i = 0; i < script.sectionCount() && !states.empty(); ++i) {
        uint32_t sectionFlags = 0;
        int32_t code = 0;
        int32_t size = 0;
        script.section(i, sectionFlags, code, size);
        if (sectionFlags & kSelected)
            states = walk.section(code, states);
    }
    if (!walk.reasons.empty())
        return Error::fail(_where + " is an installer that " + walk.why() + ", which Reluva can't do for it");
    if (walk.fileOrder.empty())
        return Error::fail(_where + " is an installer that puts no files in the game's folder");
    if (walk.fileOrder.size() > maxFiles)
        return Error::fail(_where + " has more than " + std::to_string(maxFiles) + " files");

    uint64_t total = 0;
    for (const auto &key : walk.fileOrder) {
        const auto &[name, at] = walk.files.at(key);
        std::vector<uint8_t> bytes;
        if (Error e = item(solid, in, at, maxFileBytes, name, bytes))
            return e;
        if (bytes.size() > maxTotalBytes - total)
            return Error::fail(_where + " is too large to unpack");
        total += bytes.size();
        _files.push_back({name, bytes.size()});
        _items.push_back(at);
    }
    return Error::success();
}

Error NsisInstaller::read(const std::function<Error(size_t, std::vector<uint8_t> &)> &each) const {
    std::ifstream in(_path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Can't read " + _where);
    const std::string changed = _where + " has changed since it was checked";
    if (static_cast<uint64_t>(in.tellg()) != _fileSize)
        return Error::fail(changed);
    if (Error e = checkCrc(in))
        return Error::fail(e.message.empty() ? changed : e.message);
    std::vector<uint8_t> solid;
    if (_solid) {
        std::vector<uint8_t> whole;
        if (Error e = stream(in, whole))
            return e;
        const uint32_t headerSize = whole.size() >= 4 ? le32(whole.data()) : 0;
        if (whole.size() < 4 + uint64_t(headerSize))
            return Error::fail(changed);
        solid.assign(whole.begin() + 4 + headerSize, whole.end());
    }
    for (size_t i = 0; i < _files.size(); ++i) {
        std::vector<uint8_t> bytes;
        if (Error e = item(solid, in, _items[i], _maxFileBytes, _files[i].name, bytes))
            return e;
        if (bytes.size() != _files[i].size)
            return Error::fail(changed);
        if (Error e = each(i, bytes))
            return e;
    }
    return Error::success();
}

} // namespace reluva
