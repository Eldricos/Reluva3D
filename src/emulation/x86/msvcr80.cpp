// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What Visual C++ 2005's runtime, MSVCR80.dll, has beyond MSVCR71.dll's:
// the secure functions and the invalid parameter handler, as Microsoft
// documents them ("Security Features in the CRT" and each function's
// page). A secure function given a null pointer, a size of 0 or too small
// a buffer sets errno, calls the handler and, if that returns, gives
// EINVAL or ERANGE back, with the buffer emptied where it had room for
// that.

#include "common/text.h"
#include "emulation/x86/crt.h"
#include "emulation/x86/crt7.h"
#include "emulation/x86/wide_text.h"

#include <cstdint>
#include <algorithm>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kTruncate = 0xffffffffu; // _TRUNCATE
constexpr uint32_t kTruncated = 80;         // STRUNCATE
// Reluva's own, for _encode_pointer: Windows draws one per process.
constexpr uint32_t kPointerKey = 0x5a3c96e1u;

// Text of bytes or of UTF-16 units, the secure functions' two kinds.
struct Units {
    Cpu &c;
    uint32_t size; // 1 or 2
    uint32_t at(uint32_t a, uint32_t i) const { return size == 1 ? c.read8(a + i) : c.read16(a + 2 * i); }
    void put(uint32_t a, uint32_t i, uint32_t v) const {
        if (size == 1)
            c.write8(a + i, uint8_t(v));
        else
            c.write16(a + 2 * i, uint16_t(v));
    }
    // The length of the text at `a`, looking at no more than `max` units:
    // `max` if there's no NUL among them.
    uint32_t length(uint32_t a, uint32_t max) const {
        uint32_t n = 0;
        while (n < max && c.valid(a + size * n, size) && at(a, n))
            ++n;
        return n;
    }
};

} // namespace

uint32_t Crt7::invalid(const char *function, uint32_t error) {
    s->setErrno(error);
    if (invalidParameterHandler)
        callBack(invalidParameterHandler, {0, 0, 0, 0, 0}); // no expression, function, file or line
    else
        c.abort(std::string("an invalid parameter to ") + function + ", which ends the program");
    return error;
}

void Crt7::addSecure() {
    // Start-up.
    provideCdecl("_initterm_e", [this](Cpu &cpu) { // the first that fails stops the rest
        for (uint32_t at = cpu.arg(0); at < cpu.arg(1); at += 4)
            if (const uint32_t fn = cpu.read32(at))
                if (const uint32_t r = callBack(fn, {}))
                    return r;
        return 0u;
    });
    provideCdecl("_configthreadlocale", [this](Cpu &cpu) {
        const uint32_t was = threadLocale;
        const uint32_t type = cpu.arg(0);
        if (type > 2 && type != 0xffffffffu)
            return invalid("_configthreadlocale", kErrnoInvalid), 0xffffffffu;
        if (type == 1 || type == 2)
            threadLocale = type;
        else if (type == 0xffffffffu) // -1: back to the default
            threadLocale = 2;
        return was;
    });
    // Encoded pointers: the value with the process's key. Nothing outside
    // the program reads them.
    for (const char *name : {"_encode_pointer", "_decode_pointer"})
        provideCdecl(name, [](Cpu &cpu) { return cpu.arg(0) ^ kPointerKey; });
    provideCdecl("_encoded_null", [](Cpu &) { return kPointerKey; });
    provideCdecl("_set_invalid_parameter_handler", [this](Cpu &cpu) {
        const uint32_t was = invalidParameterHandler;
        invalidParameterHandler = cpu.arg(0);
        return was;
    });
    provideCdecl("_invalid_parameter_noinfo", [this](Cpu &) { return invalid("a secure function", kErrnoInvalid); });
    provideCdecl("_invalid_parameter", [this](Cpu &) { return invalid("a secure function", kErrnoInvalid); });
    provideCdecl("_invoke_watson", [](Cpu &cpu) {
        cpu.abort("the program asked Windows to end it (_invoke_watson)");
        return 0u;
    });
    provideCdecl("_crt_debugger_hook", [](Cpu &) { return 0u; });
    provideCdecl("_set_purecall_handler", [this](Cpu &cpu) {
        const uint32_t was = purecallHandler;
        purecallHandler = cpu.arg(0);
        return was;
    });
    provideCdecl("_get_errno", [this](Cpu &cpu) {
        if (!cpu.arg(0))
            return invalid("_get_errno", kErrnoInvalid);
        cpu.write32(cpu.arg(0), cpu.read32(s->errnoAt));
        return 0u;
    });
    provideCdecl("_set_errno", [this](Cpu &cpu) {
        s->setErrno(cpu.arg(0));
        return 0u;
    });
    provideCdecl("_controlfp_s", [this](Cpu &cpu) {
        // _MCW_EM, _MCW_RC, _MCW_PC, _MCW_IC and _MCW_DN are all it takes.
        if (cpu.arg(2) & ~0x030b031fu)
            return invalid("_controlfp_s", kErrnoInvalid);
        const uint32_t word = floatControl(cpu, cpu.arg(1), cpu.arg(2));
        if (cpu.arg(0))
            cpu.write32(cpu.arg(0), word);
        return 0u;
    });

    // Strings, of bytes and of UTF-16, by the same rules.
    for (const uint32_t unit : {1u, 2u}) {
        const bool wide = unit == 2;
        const auto name = [wide](const char *narrow, const char *w) { return wide ? w : narrow; };
        provideCdecl(name("strnlen", "wcsnlen"),
                     [unit](Cpu &cpu) { return Units{cpu, unit}.length(cpu.arg(0), cpu.arg(1)); });
        // strcpy_s(dest, size, src) and strcat_s: all of it fits, or
        // nothing is left.
        for (const bool append : {false, true}) {
            const char *fn = append ? name("strcat_s", "wcscat_s") : name("strcpy_s", "wcscpy_s");
            provideCdecl(fn, [this, unit, append, fn](Cpu &cpu) {
                const Units u{cpu, unit};
                const uint32_t dest = cpu.arg(0);
                const uint32_t size = cpu.arg(1);
                const uint32_t src = cpu.arg(2);
                if (!dest || !size || !cpu.valid(dest, size * unit))
                    return invalid(fn, kErrnoInvalid);
                const uint32_t start = append ? u.length(dest, size) : 0;
                if (start == size || !src) {
                    u.put(dest, 0, 0);
                    return invalid(fn, kErrnoInvalid);
                }
                const uint32_t n = u.length(src, size - start);
                if (start + n >= size) {
                    u.put(dest, 0, 0);
                    return invalid(fn, kErrnoRange);
                }
                for (uint32_t i = 0; i < n; ++i)
                    u.put(dest, start + i, u.at(src, i));
                u.put(dest, start + n, 0);
                return 0u;
            });
        }
        // strncpy_s(dest, size, src, count) and strncat_s: at most `count`
        // of src, always with a NUL. _TRUNCATE takes what fits, giving
        // STRUNCATE if that isn't all.
        for (const bool append : {false, true}) {
            const char *fn = append ? name("strncat_s", "wcsncat_s") : name("strncpy_s", "wcsncpy_s");
            provideCdecl(fn, [this, unit, append, fn](Cpu &cpu) {
                const Units u{cpu, unit};
                const uint32_t dest = cpu.arg(0);
                const uint32_t size = cpu.arg(1);
                const uint32_t src = cpu.arg(2);
                const uint32_t count = cpu.arg(3);
                if (!count && !dest && !size)
                    return 0u;
                if (!dest || !size || !cpu.valid(dest, size * unit))
                    return invalid(fn, kErrnoInvalid);
                const uint32_t start = append ? u.length(dest, size) : 0;
                if (start == size) {
                    u.put(dest, 0, 0);
                    return invalid(fn, kErrnoInvalid);
                }
                if (!count) {
                    u.put(dest, start, 0);
                    return 0u;
                }
                if (!src) {
                    u.put(dest, 0, 0);
                    return invalid(fn, kErrnoInvalid);
                }
                const uint32_t room = size - start - 1;
                const uint32_t wanted = u.length(src, count == kTruncate ? room + 1 : count);
                const bool cut = count == kTruncate && wanted > room;
                if (wanted > room && !cut) {
                    u.put(dest, 0, 0);
                    return invalid(fn, kErrnoRange);
                }
                const uint32_t n = cut ? room : wanted;
                for (uint32_t i = 0; i < n; ++i)
                    u.put(dest, start + i, u.at(src, i));
                u.put(dest, start + n, 0);
                return cut ? kTruncated : 0u;
            });
        }
        // strtok_s(text, delimiters, context): strtok's, its place kept
        // where the program says.
        const char *tok = name("strtok_s", "wcstok_s");
        provideCdecl(tok, [this, unit, tok](Cpu &cpu) {
            const Units u{cpu, unit};
            const uint32_t context = cpu.arg(2);
            if (!context || !cpu.arg(1) || (!cpu.arg(0) && !cpu.read32(context)))
                return invalid(tok, kErrnoInvalid), 0u;
            uint32_t at = cpu.arg(0) ? cpu.arg(0) : cpu.read32(context);
            const uint32_t delimiters = cpu.arg(1);
            const uint32_t count = u.length(delimiters, 4096);
            const auto isDelimiter = [&](uint32_t ch) {
                for (uint32_t i = 0; i < count; ++i)
                    if (u.at(delimiters, i) == ch)
                        return true;
                return false;
            };
            while (u.at(at, 0) && isDelimiter(u.at(at, 0)))
                at += unit;
            if (!u.at(at, 0)) {
                cpu.write32(context, at);
                return 0u;
            }
            const uint32_t token = at;
            while (u.at(at, 0) && !isDelimiter(u.at(at, 0)))
                at += unit;
            if (u.at(at, 0)) {
                u.put(at, 0, 0);
                at += unit;
            }
            cpu.write32(context, at);
            return token;
        });
        // _strlwr_s(text, size) and its like: in place, if NUL-ended within size.
        for (const bool upper : {false, true}) {
            const char *fn = upper ? name("_strupr_s", "_wcsupr_s") : name("_strlwr_s", "_wcslwr_s");
            provideCdecl(fn, [this, unit, upper, fn](Cpu &cpu) {
                const Units u{cpu, unit};
                const uint32_t text = cpu.arg(0);
                const uint32_t size = cpu.arg(1);
                if (!text || !size)
                    return invalid(fn, kErrnoInvalid);
                const uint32_t n = u.length(text, size);
                if (n == size) {
                    u.put(text, 0, 0);
                    return invalid(fn, kErrnoInvalid);
                }
                for (uint32_t i = 0; i < n; ++i) {
                    const uint32_t ch = u.at(text, i);
                    if (upper && ch >= 'a' && ch <= 'z')
                        u.put(text, i, ch - 32);
                    else if (!upper && ch >= 'A' && ch <= 'Z')
                        u.put(text, i, ch + 32);
                }
                return 0u;
            });
        }
    }

    // memcpy_s(dest, size, src, count) and memmove_s: all of it, or the
    // destination cleared.
    for (const bool move : {false, true}) {
        const char *fn = move ? "memmove_s" : "memcpy_s";
        provideCdecl(fn, [this, fn, move](Cpu &cpu) {
            const uint32_t dest = cpu.arg(0);
            const uint32_t size = cpu.arg(1);
            const uint32_t src = cpu.arg(2);
            const uint32_t count = cpu.arg(3);
            if (!count)
                return 0u;
            if (!dest || !cpu.valid(dest, size))
                return invalid(fn, kErrnoInvalid);
            if (!src || count > size) {
                if (!move) // memmove_s leaves it as it was
                    for (uint32_t i = 0; i < size; ++i)
                        cpu.write8(dest + i, 0);
                return invalid(fn, src ? kErrnoRange : kErrnoInvalid);
            }
            std::vector<uint8_t> bytes(count);
            for (uint32_t i = 0; i < count; ++i)
                bytes[i] = cpu.read8(src + i);
            for (uint32_t i = 0; i < count; ++i)
                cpu.write8(dest + i, bytes[i]);
            return 0u;
        });
    }

    // Formatted text. sprintf_s(buffer, size, format, ...): all of it
    // fits, or the buffer is emptied and -1 given; _snprintf_s(buffer,
    // size, count, format, ...) writes at most `count`, cut to fit with
    // _TRUNCATE.
    for (const uint32_t unit : {1u, 2u}) {
        const bool wide = unit == 2;
        const auto format = [this, wide](uint32_t from, uint32_t args) {
            return formatWideArguments(p, wide ? wideString(c, from, 0x8000) : s->str(from), args, wide);
        };
        // The text, or as much as is asked, with its NUL; false if it can't be.
        const auto put = [unit, wide](Cpu &cpu, uint32_t at, const std::string &out, uint32_t n) {
            const Units u{cpu, unit};
            for (uint32_t i = 0; i < n; ++i)
                u.put(at, i, wide ? text::fromWindows1252(uint8_t(out[i])) : uint8_t(out[i]));
            u.put(at, n, 0);
        };
        const auto whole = [this, put, unit](Cpu &cpu, const char *fn, const std::string &out) {
            const uint32_t buffer = cpu.arg(0);
            const uint32_t size = cpu.arg(1);
            if (!buffer || !size || !cpu.valid(buffer, size * unit))
                return invalid(fn, kErrnoInvalid), 0xffffffffu;
            if (out.size() >= size) {
                Units{cpu, unit}.put(buffer, 0, 0);
                return invalid(fn, kErrnoRange), 0xffffffffu;
            }
            put(cpu, buffer, out, uint32_t(out.size()));
            return uint32_t(out.size());
        };
        const auto counted = [this, put, unit](Cpu &cpu, const char *fn, const std::string &out) {
            const uint32_t buffer = cpu.arg(0);
            const uint32_t size = cpu.arg(1);
            const uint32_t count = cpu.arg(2);
            if (!count && !buffer && !size)
                return 0u;
            if (!buffer || !size || !cpu.valid(buffer, size * unit))
                return invalid(fn, kErrnoInvalid), 0xffffffffu;
            if (count == kTruncate) {
                const bool cut = out.size() >= size;
                put(cpu, buffer, out, cut ? size - 1 : uint32_t(out.size()));
                return cut ? 0xffffffffu : uint32_t(out.size());
            }
            const uint32_t n = std::min<uint32_t>(count, uint32_t(out.size()));
            if (n >= size) {
                Units{cpu, unit}.put(buffer, 0, 0);
                return invalid(fn, kErrnoRange), 0xffffffffu;
            }
            put(cpu, buffer, out, n);
            return n < out.size() ? 0xffffffffu : n;
        };
        const char *plain = wide ? "swprintf_s" : "sprintf_s";
        const char *plainV = wide ? "vswprintf_s" : "vsprintf_s";
        const char *count = wide ? "_snwprintf_s" : "_snprintf_s";
        const char *countV = wide ? "_vsnwprintf_s" : "_vsnprintf_s";
        provideCdecl(plain, [format, whole, plain](Cpu &cpu) {
            return whole(cpu, plain, format(cpu.arg(2), argsAfter(cpu, 3)));
        });
        provideCdecl(plainV,
                     [format, whole, plainV](Cpu &cpu) { return whole(cpu, plainV, format(cpu.arg(2), cpu.arg(3))); });
        provideCdecl(count, [format, counted, count](Cpu &cpu) {
            return counted(cpu, count, format(cpu.arg(3), argsAfter(cpu, 4)));
        });
        provideCdecl(countV, [format, counted, countV](Cpu &cpu) {
            return counted(cpu, countV, format(cpu.arg(3), cpu.arg(4)));
        });
    }
    // The _s forms of printing to a file only check their format, which
    // the plain forms have.
    for (const auto &[secure, plain] :
         {std::pair{"printf_s", "printf"}, std::pair{"fprintf_s", "fprintf"}, std::pair{"vfprintf_s", "vfprintf"},
          std::pair{"wprintf_s", "wprintf"}, std::pair{"fwprintf_s", "fwprintf"}})
        if (p.provides(s->dll, plain))
            alias(secure, plain);

    // A plain function's text, copied to the program's buffer if it fits.
    const auto fit = [this](Cpu &cpu, const char *fn, uint32_t buffer, uint32_t size, const std::string &text) {
        if (!buffer || !size || !cpu.valid(buffer, size))
            return invalid(fn, kErrnoInvalid);
        if (text.size() >= size) {
            cpu.write8(buffer, 0);
            return invalid(fn, kErrnoRange);
        }
        cpu.writeString(buffer, text, size);
        return 0u;
    };
    // _itoa_s(value, buffer, size, radix) and its like, by the plain ones.
    for (const auto &[secure, plain, words] :
         {std::tuple{"_itoa_s", "_itoa", 1}, std::tuple{"_ltoa_s", "_ltoa", 1}, std::tuple{"_ultoa_s", "_ultoa", 1},
          std::tuple{"_i64toa_s", "_i64toa", 2}, std::tuple{"_ui64toa_s", "_ui64toa", 2}}) {
        const char *fn = secure;
        const char *by = plain;
        const int n = words;
        provideCdecl(fn, [this, fit, fn, by, n](Cpu &cpu) {
            const uint32_t radix = cpu.arg(n + 2);
            if (radix < 2 || radix > 36)
                return invalid(fn, kErrnoInvalid);
            Scratch scratch(p);
            const uint32_t out = scratch.block(72);
            std::vector<uint32_t> args;
            for (int i = 0; i < n; ++i)
                args.push_back(cpu.arg(i));
            args.push_back(out);
            args.push_back(radix);
            system(s->dll.c_str(), by, args, 0);
            return fit(cpu, fn, cpu.arg(n), cpu.arg(n + 1), s->str(out));
        });
    }
    // strerror_s(buffer, size, error): cut to fit, as Microsoft's page has it.
    provideCdecl("strerror_s", [this](Cpu &cpu) {
        if (!cpu.arg(0) || !cpu.arg(1))
            return invalid("strerror_s", kErrnoInvalid);
        const std::string text = s->str(system(s->dll.c_str(), "strerror", {cpu.arg(2)}, 0));
        cpu.writeString(cpu.arg(0), text, cpu.arg(1));
        return 0u;
    });
    // fopen_s(FILE **, name, mode): errno's value, the FILE or null stored.
    provideCdecl("fopen_s", [this](Cpu &cpu) {
        if (!cpu.arg(0) || !cpu.arg(1) || !cpu.arg(2))
            return invalid("fopen_s", kErrnoInvalid);
        const uint32_t file = system(s->dll.c_str(), "fopen", {cpu.arg(1), cpu.arg(2)}, 0);
        cpu.write32(cpu.arg(0), file);
        return file ? 0u : cpu.read32(s->errnoAt);
    });
    provideCdecl("_wfopen_s", [this](Cpu &cpu) {
        if (!cpu.arg(0) || !cpu.arg(1) || !cpu.arg(2))
            return invalid("_wfopen_s", kErrnoInvalid);
        const uint32_t file = system(s->dll.c_str(), "_wfopen", {cpu.arg(1), cpu.arg(2)}, 0);
        cpu.write32(cpu.arg(0), file);
        return file ? 0u : cpu.read32(s->errnoAt);
    });
    // getenv_s(length *, buffer, size, name): the length with its NUL,
    // 0 for a variable not set.
    provideCdecl("getenv_s", [this](Cpu &cpu) {
        if (!cpu.arg(0) || !cpu.arg(3) || (!cpu.arg(1) && cpu.arg(2)))
            return invalid("getenv_s", kErrnoInvalid);
        const uint32_t value = system(s->dll.c_str(), "getenv", {cpu.arg(3)}, 0);
        const std::string text = value ? s->str(value) : "";
        cpu.write32(cpu.arg(0), value ? uint32_t(text.size() + 1) : 0);
        if (cpu.arg(1) && cpu.arg(2))
            cpu.write8(cpu.arg(1), 0);
        if (!value)
            return 0u;
        if (text.size() >= cpu.arg(2))
            return cpu.arg(2) ? kErrnoRange : 0u; // with no buffer, the size alone was asked
        cpu.writeString(cpu.arg(1), text, cpu.arg(2));
        return 0u;
    });
    // _dupenv_s(char **, length *, name): a copy the program frees.
    provideCdecl("_dupenv_s", [this](Cpu &cpu) {
        if (!cpu.arg(0) || !cpu.arg(2))
            return invalid("_dupenv_s", kErrnoInvalid);
        const uint32_t value = system(s->dll.c_str(), "getenv", {cpu.arg(2)}, 0);
        const uint32_t copy = value ? system(s->dll.c_str(), "_strdup", {value}, 0) : 0;
        cpu.write32(cpu.arg(0), copy);
        if (cpu.arg(1))
            cpu.write32(cpu.arg(1), copy ? uint32_t(s->str(copy).size() + 1) : 0);
        return 0u;
    });
    // _splitpath_s(path, drive, n, dir, n, name, n, ext, n): each part
    // asked for fits, or all are emptied.
    provideCdecl("_splitpath_s", [this](Cpu &cpu) {
        if (!cpu.arg(0))
            return invalid("_splitpath_s", kErrnoInvalid);
        Scratch scratch(p);
        std::vector<uint32_t> parts;
        for (int i = 0; i < 4; ++i) {
            const uint32_t to = cpu.arg(1 + 2 * i);
            if (!to != !cpu.arg(2 + 2 * i))
                return invalid("_splitpath_s", kErrnoInvalid);
            parts.push_back(to ? scratch.block(260) : 0);
        }
        system(s->dll.c_str(), "_splitpath", {cpu.arg(0), parts[0], parts[1], parts[2], parts[3]}, 0);
        for (int i = 0; i < 4; ++i)
            if (parts[i] && s->str(parts[i]).size() >= cpu.arg(2 + 2 * i)) {
                for (int j = 0; j < 4; ++j)
                    if (cpu.arg(1 + 2 * j))
                        cpu.write8(cpu.arg(1 + 2 * j), 0);
                return invalid("_splitpath_s", kErrnoRange);
            }
        for (int i = 0; i < 4; ++i)
            if (parts[i])
                cpu.writeString(cpu.arg(1 + 2 * i), s->str(parts[i]), cpu.arg(2 + 2 * i));
        return 0u;
    });
    // _makepath_s(path, size, drive, dir, name, ext).
    provideCdecl("_makepath_s", [this, fit](Cpu &cpu) {
        Scratch scratch(p);
        const uint32_t out = scratch.block(1040);
        system(s->dll.c_str(), "_makepath", {out, cpu.arg(2), cpu.arg(3), cpu.arg(4), cpu.arg(5)}, 0);
        return fit(cpu, "_makepath_s", cpu.arg(0), cpu.arg(1), s->str(out));
    });
    // mbstowcs_s(converted *, out, size, text, count) and wcstombs_s: in
    // code page 1252, a unit to a byte; `converted` counts the NUL.
    for (const bool toWide : {true, false}) {
        const char *fn = toWide ? "mbstowcs_s" : "wcstombs_s";
        provideCdecl(fn, [this, fn, toWide](Cpu &cpu) {
            const uint32_t out = cpu.arg(1);
            const uint32_t size = cpu.arg(2);
            const uint32_t in = cpu.arg(3);
            const uint32_t count = cpu.arg(4);
            if ((!out && size) || !in)
                return invalid(fn, kErrnoInvalid);
            const std::string from = toWide ? s->str(in) : wideString(cpu, in, 0x8000);
            const uint32_t n = std::min<uint32_t>(uint32_t(from.size()), count == kTruncate ? size - 1 : count);
            if (out && n >= size && count != kTruncate) {
                if (size)
                    toWide ? cpu.write16(out, 0) : cpu.write8(out, 0);
                return invalid(fn, kErrnoRange);
            }
            const uint32_t kept = out ? std::min(n, size - 1) : n;
            if (out) {
                for (uint32_t i = 0; i < kept; ++i)
                    toWide ? cpu.write16(out + 2 * i, text::fromWindows1252(uint8_t(from[i])))
                           : cpu.write8(out + i, uint8_t(from[i]));
                toWide ? cpu.write16(out + 2 * kept, 0) : cpu.write8(out + kept, 0);
            }
            if (cpu.arg(0))
                cpu.write32(cpu.arg(0), kept + 1);
            return out && kept < from.size() && count == kTruncate ? kTruncated : 0u;
        });
    }

    // Time: time_t is 64 bits in 2005's headers, whose inline functions
    // call the 64-bit ones; the 32-bit ones are the version 7 runtimes'
    // plain ones.
    for (const auto &[name, of] :
         {std::pair{"_time32", "time"}, std::pair{"_localtime32", "localtime"}, std::pair{"_gmtime32", "gmtime"},
          std::pair{"_mktime32", "mktime"}, std::pair{"_ctime32", "ctime"}, std::pair{"_difftime64", "difftime"}})
        if (p.provides(s->dll, of))
            alias(name, of);
    provideCdecl("_difftime32", [](Cpu &cpu) { // as double, on the x87 stack
        cpu.fpuPush(double(int32_t(cpu.arg(0))) - double(int32_t(cpu.arg(1))));
        return 0u;
    });
    // _localtime64_s(tm *, time *) and their like: the plain one's struct tm, copied.
    for (const auto &[secure, plain] :
         {std::pair{"_localtime64_s", "_localtime64"}, std::pair{"_gmtime64_s", "_gmtime64"},
          std::pair{"_localtime32_s", "localtime"}, std::pair{"_gmtime32_s", "gmtime"}}) {
        const char *fn = secure;
        const char *by = plain;
        provideCdecl(fn, [this, fn, by](Cpu &cpu) {
            if (!cpu.arg(0) || !cpu.arg(1))
                return invalid(fn, kErrnoInvalid);
            const uint32_t tm = system(s->dll.c_str(), by, {cpu.arg(1)}, 0);
            if (!tm) {
                for (uint32_t i = 0; i < 36; i += 4)
                    cpu.write32(cpu.arg(0) + i, 0xffffffffu);
                return invalid(fn, kErrnoInvalid);
            }
            for (uint32_t i = 0; i < 36; i += 4)
                cpu.write32(cpu.arg(0) + i, cpu.read32(tm + i));
            return 0u;
        });
    }
    // _ctime64_s(buffer, size, time *), asctime_s(buffer, size, tm *),
    // _strdate_s(buffer, size), _strtime_s: 26 and 9 characters with their NULs.
    for (const auto &[secure, plain, room] :
         {std::tuple{"_ctime64_s", "_ctime64", 26u}, std::tuple{"_ctime32_s", "ctime", 26u},
          std::tuple{"asctime_s", "asctime", 26u}, std::tuple{"_strdate_s", "_strdate", 9u},
          std::tuple{"_strtime_s", "_strtime", 9u}}) {
        const char *fn = secure;
        const char *by = plain;
        const uint32_t needs = room;
        provideCdecl(fn, [this, fn, by, needs](Cpu &cpu) {
            const uint32_t buffer = cpu.arg(0);
            const uint32_t size = cpu.arg(1);
            if (!buffer || !size)
                return invalid(fn, kErrnoInvalid);
            if (size < needs) {
                cpu.write8(buffer, 0);
                return invalid(fn, kErrnoRange);
            }
            Scratch scratch(p);
            const bool into = needs == 9; // _strdate and _strtime fill a buffer of theirs
            const uint32_t out = into ? scratch.block(16) : 0;
            const uint32_t text = system(s->dll.c_str(), by, {into ? out : cpu.arg(2)}, 0);
            if (!text) {
                cpu.write8(buffer, 0);
                return invalid(fn, kErrnoInvalid);
            }
            cpu.writeString(buffer, s->str(text), size);
            return 0u;
        });
    }
}

} // namespace reluva::x86
