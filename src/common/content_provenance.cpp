// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_provenance.h"

#include "common/content_path_checks.h"
#include "common/content_read.h"
#include "common/content_write.h"
#include "common/text.h"

#include <algorithm>
#include <charconv>

#if defined(_WIN32)
#include <fstream>
#include <iterator>
#elif defined(__linux__) || defined(__APPLE__)
#include <sys/types.h>
#include <sys/xattr.h>
#endif

namespace reluva {

namespace {

constexpr std::string_view kHeader = "reluva-provenance 1";
// Sixty-four sources with every text at its longest, in hex, and the note.
constexpr uint64_t kFileLimit = 4ull * 1024 * 1024;
// A property list of two addresses is far smaller; a stream of two lines too.
constexpr size_t kMarkLimit = 64 * 1024;

std::string hex(std::string_view bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const char c : bytes) {
        const auto b = static_cast<uint8_t>(c);
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

bool unhex(std::string_view text, std::string &out) {
    if (text.size() % 2)
        return false;
    out.clear();
    for (size_t i = 0; i < text.size(); i += 2) {
        uint8_t b = 0;
        const auto [end, ec] = std::from_chars(text.data() + i, text.data() + i + 2, b, 16);
        if (ec != std::errc() || end != text.data() + i + 2)
            return false;
        out += static_cast<char>(b);
    }
    return true;
}

template<typename T>
bool number(std::string_view text, T &out) {
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
    return ec == std::errc() && end == text.data() + text.size() && !text.empty();
}

bool validDigest(std::string_view text) {
    return text.size() == 64 && text.find_first_not_of("0123456789abcdef") == text.npos;
}

bool validSystem(std::string_view system) {
    return system == "Windows" || system == "macOS" || system == "XDG";
}

// A signature as checkContentSignature leaves it: a key whenever it was checked.
bool validSignature(const ContentSignatureCheck &check) {
    return (check.signer.format == "minisign" || check.signer.format == "SSH") && !check.signer.id.empty() &&
           validContentProvenanceText(check.signer.id, false) && validContentProvenanceText(check.signer.key, false) &&
           validContentProvenanceText(check.comment, false) && validContentProvenanceText(check.unchecked, false) &&
           (!check.unchecked.empty() || !check.signer.key.empty());
}

// Every field between spaces, empty ones included.
std::vector<std::string_view> fields(std::string_view line) {
    std::vector<std::string_view> out;
    for (;;) {
        const size_t space = line.find(' ');
        out.push_back(line.substr(0, space));
        if (space == line.npos)
            return out;
        line.remove_prefix(space + 1);
    }
}

// The mark as kept: addresses that aren't text dropped, and "about:" ones,
// which a browser writes when it had none.
std::optional<ContentDownloadMark> keptMark(std::string system, std::string url, std::string referrer) {
    const auto usable = [](const std::string &text) {
        return validContentProvenanceText(text, false) && !text.starts_with("about:");
    };
    ContentDownloadMark mark{std::move(system), usable(url) ? std::move(url) : "",
                             usable(referrer) ? std::move(referrer) : ""};
    if (mark.url.empty() && mark.referrer.empty())
        return std::nullopt;
    return mark;
}

// A binary property list (bplist00) read only as far as a top-level string,
// or an array of them, which is all a WhereFroms value holds.
class PropertyList {
public:
    explicit PropertyList(std::span<const uint8_t> bytes) : _bytes(bytes) {}

    bool strings(std::vector<std::string> &out, size_t most) {
        if (_bytes.size() < 8 + 32 || !std::equal(_bytes.begin(), _bytes.begin() + 8, "bplist00"))
            return false;
        const size_t trailer = _bytes.size() - 32;
        _offsetSize = _bytes[trailer + 6];
        _refSize = _bytes[trailer + 7];
        if (_offsetSize < 1 || _offsetSize > 8 || _refSize < 1 || _refSize > 8)
            return false;
        uint64_t top = 0;
        if (!read(trailer + 8, 8, _objects) || !read(trailer + 16, 8, top) || !read(trailer + 24, 8, _table) ||
            _table > trailer || (trailer - _table) / _offsetSize < _objects)
            return false;
        uint64_t at = 0;
        if (!object(top, at))
            return false;
        std::string one;
        if (string(at, one)) {
            out = {std::move(one)};
            return true;
        }
        uint64_t count = 0;
        uint64_t next = 0;
        if (_bytes[at] >> 4 != 0xA || !length(at, count, next) || count > trailer / _refSize ||
            next + count * _refSize > trailer)
            return false;
        out.clear();
        for (uint64_t i = 0; i < count && out.size() < most; ++i) {
            uint64_t ref = 0;
            uint64_t item = 0;
            if (!read(next + i * _refSize, _refSize, ref) || !object(ref, item) || !string(item, one))
                return false;
            out.push_back(std::move(one));
        }
        return true;
    }

private:
    bool read(uint64_t at, unsigned size, uint64_t &out) const {
        if (at > _bytes.size() || _bytes.size() - at < size)
            return false;
        out = 0;
        for (unsigned i = 0; i < size; ++i)
            out = out << 8 | _bytes[at + i];
        return true;
    }

    bool object(uint64_t index, uint64_t &at) const {
        return index < _objects && read(_table + index * _offsetSize, _offsetSize, at) && at >= 8 &&
               at < _bytes.size() - 32;
    }

    // An object's count: in its marker's low four bits, or after it as an integer object.
    bool length(uint64_t at, uint64_t &count, uint64_t &next) const {
        const unsigned low = _bytes[at] & 15;
        if (low != 15) {
            count = low;
            next = at + 1;
            return true;
        }
        if (at + 1 >= _bytes.size() || _bytes[at + 1] >> 4 != 1 || (_bytes[at + 1] & 15) > 3)
            return false;
        const unsigned size = 1u << (_bytes[at + 1] & 15);
        next = at + 2 + size;
        return read(at + 2, size, count);
    }

    bool string(uint64_t at, std::string &out) const {
        const unsigned kind = _bytes[at] >> 4;
        uint64_t count = 0;
        uint64_t next = 0;
        if ((kind != 5 && kind != 6) || !length(at, count, next))
            return false;
        const uint64_t size = kind == 5 ? count : count * 2;
        if (count > kMaxContentProvenanceText || next > _bytes.size() || _bytes.size() - next < size)
            return false;
        if (kind == 5) {
            out.assign(reinterpret_cast<const char *>(_bytes.data() + next), size);
            return true;
        }
        std::vector<uint16_t> units(count);
        for (uint64_t i = 0; i < count; ++i)
            units[i] = static_cast<uint16_t>(_bytes[next + 2 * i] << 8 | _bytes[next + 2 * i + 1]);
        out = text::utf16leToUtf8(units.data(), units.size());
        return true;
    }

    std::span<const uint8_t> _bytes;
    unsigned _offsetSize = 0;
    unsigned _refSize = 0;
    uint64_t _objects = 0;
    uint64_t _table = 0;
};

#if defined(__linux__) || defined(__APPLE__)
// An extended attribute's value, if it has one no longer than `limit`.
std::optional<std::string> attribute(const std::filesystem::path &file, const char *name, size_t limit) {
#if defined(__APPLE__)
    const auto get = [&](void *into, size_t size) { return ::getxattr(file.c_str(), name, into, size, 0, 0); };
#else
    const auto get = [&](void *into, size_t size) { return ::getxattr(file.c_str(), name, into, size); };
#endif
    const ssize_t size = get(nullptr, 0);
    if (size <= 0 || static_cast<size_t>(size) > limit)
        return std::nullopt;
    std::string value(static_cast<size_t>(size), '\0');
    const ssize_t got = get(value.data(), value.size());
    if (got < 0)
        return std::nullopt;
    value.resize(static_cast<size_t>(got));
    return value;
}
#endif

} // namespace

bool validContentProvenanceText(std::string_view text, bool lines) {
    if (text.size() > kMaxContentProvenanceText)
        return false;
    for (size_t i = 0; i < text.size();) {
        // nextUtf8 gives U+FFFD for a bad sequence, so the character itself is refused too.
        const uint32_t c = text::nextUtf8(text, i);
        const bool control = c < 0x20 || (c >= 0x7F && c < 0xA0);
        if (c == 0xFFFD || (control && !(lines && (c == '\n' || c == '\t'))))
            return false;
    }
    return true;
}

std::optional<ContentDownloadMark> parseZoneIdentifier(std::string_view text) {
    std::string url;
    std::string referrer;
    bool zone = false;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        if (line.starts_with('[')) {
            zone = line == "[ZoneTransfer]";
            continue;
        }
        const size_t equals = line.find('=');
        if (!zone || equals == line.npos)
            continue;
        const std::string_view key = line.substr(0, equals);
        if (key == "HostUrl")
            url = line.substr(equals + 1);
        else if (key == "ReferrerUrl")
            referrer = line.substr(equals + 1);
    }
    return keptMark("Windows", std::move(url), std::move(referrer));
}

std::optional<ContentDownloadMark> parseWhereFroms(std::span<const uint8_t> bytes) {
    std::vector<std::string> strings;
    PropertyList list(bytes);
    if (!list.strings(strings, 2) || strings.empty())
        return std::nullopt;
    strings.resize(2);
    return keptMark("macOS", std::move(strings[0]), std::move(strings[1]));
}

std::optional<ContentDownloadMark> readContentDownloadMark(const std::filesystem::path &file) {
#if defined(_WIN32)
    auto stream = contentLongPath(file);
    stream += L":Zone.Identifier";
    std::ifstream in(stream, std::ios::binary);
    if (!in)
        return std::nullopt;
    std::string text;
    text.resize(kMarkLimit + 1);
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (static_cast<size_t>(in.gcount()) > kMarkLimit)
        return std::nullopt;
    text.resize(static_cast<size_t>(in.gcount()));
    return parseZoneIdentifier(text);
#elif defined(__APPLE__)
    const auto value = attribute(file, "com.apple.metadata:kMDItemWhereFroms", kMarkLimit);
    if (!value)
        return std::nullopt;
    return parseWhereFroms({reinterpret_cast<const uint8_t *>(value->data()), value->size()});
#elif defined(__linux__)
    const auto url = attribute(file, "user.xdg.origin.url", kMaxContentProvenanceText);
    const auto referrer = attribute(file, "user.xdg.referrer.url", kMaxContentProvenanceText);
    return keptMark("XDG", url.value_or(""), referrer.value_or(""));
#else
    (void)file;
    return std::nullopt;
#endif
}

bool addContentPackageSource(ContentProvenance &provenance, ContentPackageSource source) {
    const auto same = [&](const ContentPackageSource &known) {
        return known.sha256 == source.sha256 && known.fileName == source.fileName && known.mark == source.mark &&
               known.signature == source.signature;
    };
    if (std::any_of(provenance.packages.begin(), provenance.packages.end(), same))
        return false;
    provenance.packages.push_back(std::move(source));
    if (provenance.packages.size() > kMaxContentPackageSources)
        provenance.packages.erase(provenance.packages.begin());
    return true;
}

std::string shareableContentLink(std::string_view url) {
    std::string_view scheme;
    for (const std::string_view known : {"https://", "http://"})
        if (url.starts_with(known))
            scheme = known;
    if (scheme.empty())
        return {};
    std::string_view rest = url.substr(scheme.size());
    rest = rest.substr(0, rest.find_first_of("?#"));
    const size_t slash = rest.find('/');
    std::string_view host = rest.substr(0, slash);
    const std::string_view path = slash == rest.npos ? std::string_view() : rest.substr(slash);
    if (const size_t at = host.rfind('@'); at != host.npos)
        host.remove_prefix(at + 1);
    std::string out = std::string(scheme) + std::string(host) + std::string(path);
    if (host.empty() || out.find_first_of(" \"\\<>") != out.npos || out.size() > 2048 ||
        !validContentProvenanceText(out, false))
        return {};
    return out;
}

std::filesystem::path contentProvenancePath(const std::filesystem::path &root, std::string_view localId) {
    return root / (std::string(localId) + ".txt");
}

Error loadContentProvenance(const std::filesystem::path &file, ContentProvenance &out) {
    std::error_code ec;
    if (std::filesystem::symlink_status(contentLongPath(file), ec).type() == std::filesystem::file_type::not_found) {
        out = {};
        return Error::success();
    }
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(file, kFileLimit, bytes))
        return e;
    std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
    const auto bad = [&] { return Error::fail(file.generic_string() + ": not a mod's provenance"); };
    ContentProvenance provenance;
    bool first = true;
    bool note = false;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        if (end == text.npos)
            return bad();
        const auto line = fields(text.substr(0, end));
        text.remove_prefix(end + 1);
        if (first) {
            if (line.size() != 2 || line[0] != "reluva-provenance" || line[1] != "1")
                return bad();
            first = false;
            continue;
        }
        if (line[0] == "capture" && line.size() == 4 && !provenance.capture) {
            ContentCaptureSource capture;
            if (!number(line[1], capture.capturedAt) || !number(line[2], capture.files) ||
                !unhex(line[3], capture.folder) || !validContentProvenanceText(capture.folder, false))
                return bad();
            provenance.capture = std::move(capture);
            continue;
        }
        if (line[0] == "note" && line.size() == 2 && !note) {
            if (!unhex(line[1], provenance.note) || !validContentProvenanceText(provenance.note, true))
                return bad();
            note = true;
            continue;
        }
        // A package's signature and whether its signer changed follow its own line, each once.
        if (line[0] == "signature" && line.size() == 6 && !provenance.packages.empty() &&
            !provenance.packages.back().signature) {
            ContentSignatureCheck check;
            check.signer.format = line[1];
            if (!unhex(line[2], check.signer.id) || !unhex(line[3], check.signer.key) ||
                !unhex(line[4], check.comment) || !unhex(line[5], check.unchecked) || !validSignature(check))
                return bad();
            provenance.packages.back().signature = std::move(check);
            continue;
        }
        if (line[0] == "signer-changed" && line.size() == 1 && !provenance.packages.empty() &&
            !provenance.packages.back().signerChanged) {
            provenance.packages.back().signerChanged = true;
            continue;
        }
        ContentPackageSource source;
        std::string url;
        std::string referrer;
        if (line[0] != "package" || line.size() != 8 || !validDigest(line[1]) || !number(line[2], source.bytes) ||
            !number(line[3], source.importedAt) || !unhex(line[4], source.fileName) ||
            !validContentProvenanceText(source.fileName, false) || !unhex(line[6], url) || !unhex(line[7], referrer) ||
            provenance.packages.size() == kMaxContentPackageSources)
            return bad();
        source.sha256 = line[1];
        if (line[5] != "-") {
            source.mark = keptMark(std::string(line[5]), url, referrer);
            if (!validSystem(line[5]) || !source.mark || source.mark->url != url || source.mark->referrer != referrer)
                return bad();
        } else if (!url.empty() || !referrer.empty()) {
            return bad();
        }
        provenance.packages.push_back(std::move(source));
    }
    if (first)
        return bad();
    out = std::move(provenance);
    return Error::success();
}

Error saveContentProvenance(const std::filesystem::path &file, const ContentProvenance &provenance) {
    if (provenance.packages.size() > kMaxContentPackageSources || !validContentProvenanceText(provenance.note, true) ||
        (provenance.capture && !validContentProvenanceText(provenance.capture->folder, false)))
        return Error::fail("A mod's provenance can't be kept as it is");
    std::string text(kHeader);
    text += '\n';
    for (const auto &source : provenance.packages) {
        const bool markUsable =
            !source.mark || (validSystem(source.mark->system) &&
                             keptMark(source.mark->system, source.mark->url, source.mark->referrer) == source.mark);
        if (!validDigest(source.sha256) || !validContentProvenanceText(source.fileName, false) || !markUsable ||
            (source.signature && !validSignature(*source.signature)))
            return Error::fail("A mod's provenance can't be kept as it is");
        text += "package " + source.sha256 + " " + std::to_string(source.bytes) + " " +
                std::to_string(source.importedAt) + " " + hex(source.fileName) + " ";
        if (source.mark)
            text += source.mark->system + " " + hex(source.mark->url) + " " + hex(source.mark->referrer) + "\n";
        else
            text += "-  \n"; // no system, then an empty address and referrer
        if (const auto &check = source.signature)
            text += "signature " + check->signer.format + " " + hex(check->signer.id) + " " + hex(check->signer.key) +
                    " " + hex(check->comment) + " " + hex(check->unchecked) + "\n";
        if (source.signerChanged)
            text += "signer-changed\n";
    }
    if (const auto &capture = provenance.capture)
        text += "capture " + std::to_string(capture->capturedAt) + " " + std::to_string(capture->files) + " " +
                hex(capture->folder) + "\n";
    if (!provenance.note.empty())
        text += "note " + hex(provenance.note) + "\n";
    return replaceContentRecord(file, text);
}

} // namespace reluva
