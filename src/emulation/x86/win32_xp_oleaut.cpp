// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OLE Automation's data among the XP-era calls (Win32Process::provideXpCalls):
// OLEAUT32's BSTRs, VARIANTs and safe arrays, as Microsoft documents them
// (each function's page, and the structures' in the SDK's oaidl.h). Its
// functions are exported by ordinal too, as programs mostly import them;
// the ordinals are those of the OLEAUT32.dll that Acrobat Reader 4 put on
// the Scooby-Doo! Jinx at the Sphinx disc, read from its export table.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kOk = 0;
constexpr uint32_t kInvalidArg = 0x80070057u;
constexpr uint32_t kOutOfMemory = 0x8007000eu;
constexpr uint32_t kBadVarType = 0x80020008u;      // DISP_E_BADVARTYPE
constexpr uint32_t kOverflow = 0x8002000au;        // DISP_E_OVERFLOW
constexpr uint32_t kTypeMismatch = 0x80020005u;    // DISP_E_TYPEMISMATCH
constexpr uint32_t kBadIndex = 0x8002000bu;        // DISP_E_BADINDEX
constexpr uint32_t kArrayLocked = 0x8002000du;     // DISP_E_ARRAYISLOCKED
constexpr uint32_t kCantLoadLibrary = 0x80029c4au; // TYPE_E_CANTLOADLIBRARY

// VARTYPEs.
enum : uint16_t {
    kEmpty = 0,
    kNull = 1,
    kI2 = 2,
    kI4 = 3,
    kR4 = 4,
    kR8 = 5,
    kBstr = 8,
    kDispatch = 9,
    kError = 10,
    kBool = 11,
    kVariant = 12,
    kUnknown = 13,
    kI1 = 16,
    kUi1 = 17,
    kUi2 = 18,
    kUi4 = 19,
    kInt = 22,
    kUint = 23,
    kArray = 0x2000,
    kByRef = 0x4000,
};

// SAFEARRAY's fFeatures.
constexpr uint16_t kHaveVarType = 0x80;
constexpr uint16_t kFeatureBstr = 0x100;
constexpr uint16_t kFeatureUnknown = 0x200;
constexpr uint16_t kFeatureDispatch = 0x400;
constexpr uint16_t kFeatureVariant = 0x800;

// VariantChangeType's flags.
constexpr uint32_t kAlphaBool = 0x2; // VARIANT_ALPHABOOL

// The ordinals, of the names they export.
constexpr std::pair<const char *, int> kOrdinals[] = {
    {"SysAllocString", 2},
    {"SysReAllocString", 3},
    {"SysAllocStringLen", 4},
    {"SysReAllocStringLen", 5},
    {"SysFreeString", 6},
    {"SysStringLen", 7},
    {"VariantInit", 8},
    {"VariantClear", 9},
    {"VariantCopy", 10},
    {"VariantChangeType", 12},
    {"SafeArrayCreate", 15},
    {"SafeArrayDestroy", 16},
    {"SafeArrayGetDim", 17},
    {"SafeArrayGetElemsize", 18},
    {"SafeArrayGetUBound", 19},
    {"SafeArrayGetLBound", 20},
    {"SafeArrayLock", 21},
    {"SafeArrayUnlock", 22},
    {"SafeArrayAccessData", 23},
    {"SafeArrayUnaccessData", 24},
    {"SafeArrayGetElement", 25},
    {"SafeArrayPutElement", 26},
    {"SafeArrayCopy", 27},
    {"VariantChangeTypeEx", 147},
    {"SafeArrayPtrOfIndex", 148},
    {"SysStringByteLen", 149},
    {"SysAllocStringByteLen", 150},
    {"LoadTypeLib", 161},
    {"LoadRegTypeLib", 162},
    {"LoadTypeLibEx", 183},
    {"SafeArrayCreateVector", 411},
};

uint32_t oleAutomationOrdinal(const char *name) {
    for (const auto &[each, ordinal] : kOrdinals)
        if (std::string(each) == name)
            return uint32_t(ordinal);
    return 0;
}

// An element's size by its type; 0 for one a safe array can't hold.
uint32_t elementSize(uint16_t vt) {
    switch (vt) {
    case kI1:
    case kUi1:
        return 1;
    case kI2:
    case kUi2:
    case kBool:
        return 2;
    case kI4:
    case kUi4:
    case kInt:
    case kUint:
    case kR4:
    case kError:
    case kBstr:
    case kUnknown:
    case kDispatch:
        return 4;
    case kR8:
        return 8;
    case kVariant:
        return 16;
    default:
        return 0;
    }
}

// A value as VariantChangeType works on it.
struct Value {
    enum class Kind { kEmpty, kNull, kInteger, kReal, kBool, kText } kind = Kind::kEmpty;
    int64_t integer = 0;
    double real = 0;
    std::string text;
};

// To the nearest, halves to the even one, as Automation rounds.
std::optional<int64_t> rounded(double x) {
    if (!(x > -9.2e18 && x < 9.2e18))
        return std::nullopt;
    const int64_t whole = int64_t(x); // toward zero
    const double rest = x - double(whole);
    if (rest > 0.5 || (rest == 0.5 && (whole & 1)))
        return whole + 1;
    if (rest < -0.5 || (rest == -0.5 && (whole & 1)))
        return whole - 1;
    return whole;
}

// A number in text as "C" reads one; nothing if it isn't one.
std::optional<double> parseNumber(const std::string &text) {
    size_t start = text.find_first_not_of(" \t");
    size_t end = text.find_last_not_of(" \t");
    if (start == std::string::npos)
        return std::nullopt;
    const std::string trimmed = text.substr(start, end - start + 1);
    char *stop = nullptr;
    const double v = std::strtod(trimmed.c_str(), &stop);
    if (stop != trimmed.c_str() + trimmed.size() ||
        (trimmed[0] == '0' && trimmed.size() > 1 && (trimmed[1] == 'x' || trimmed[1] == 'X')))
        return std::nullopt;
    return v;
}

} // namespace

void Win32Process::addWhenImported(const std::string &dll, const std::string &name, int args,
                                   std::function<uint32_t(Cpu &)> fn, uint32_t ordinal) {
    if (provides(dll, name))
        return;
    const uint32_t pop = 4u * uint32_t(args);
    const Cpu::Native native = [fn = std::move(fn), pop](Cpu &c) {
        c.reg[Cpu::EAX] = fn(c);
        return pop;
    };
    provideWhenImported(dll, name, native);
    if (ordinal)
        provideWhenImported(dll, "#" + std::to_string(ordinal), native);
}

void Win32Process::addXpOleAutomationCalls() {
    const char *o = "OLEAUT32.dll";
    // Only once imported: most programs import none of them.
    const auto add = [this, o](const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
        addWhenImported(o, name, args, std::move(fn), oleAutomationOrdinal(name));
    };
    // BSTRs: a length in bytes before the text, which ends in a 16-bit NUL.
    const auto bstr = [this](Cpu &c, uint32_t from, uint32_t bytes, bool wide) {
        const uint32_t block = _arena->alloc(bytes + 6);
        if (!block)
            return 0u;
        c.write32(block, bytes);
        for (uint32_t i = 0; i < bytes; ++i)
            c.write8(block + 4 + i, from ? c.read8(from + i) : 0);
        c.write16(block + 4 + bytes, 0);
        if (!wide && bytes % 2) // a byte string of odd length: its NUL's second byte too
            c.write8(block + 5 + bytes, 0);
        return block + 4;
    };
    const auto freeBstr = [this](uint32_t text) {
        if (text >= 4 && _arena->size(text - 4))
            _arena->free(text - 4);
    };
    const auto wideLength = [](Cpu &c, uint32_t at) {
        uint32_t n = 0;
        while (c.valid(at + 2 * n, 2) && c.read16(at + 2 * n))
            ++n;
        return n;
    };
    // A BSTR of Windows-1252 text, as UTF-16.
    const auto newText = [this, bstr](Cpu &c, const std::string &text) {
        const uint32_t out = bstr(c, 0, uint32_t(2 * text.size()), true);
        if (out)
            writeWide(c, out, text, uint32_t(text.size() + 1));
        return out;
    };
    add("SysAllocString", 1,
        [bstr, wideLength](Cpu &c) { return c.arg(0) ? bstr(c, c.arg(0), 2 * wideLength(c, c.arg(0)), true) : 0u; });
    add("SysAllocStringLen", 2, [bstr](Cpu &c) { return bstr(c, c.arg(0), 2 * c.arg(1), true); });
    add("SysAllocStringByteLen", 2, [bstr](Cpu &c) { return bstr(c, c.arg(0), c.arg(1), false); });
    add("SysReAllocString", 2, [bstr, freeBstr, wideLength](Cpu &c) {
        if (!c.valid(c.arg(0), 4))
            return 0u;
        const uint32_t made = c.arg(1) ? bstr(c, c.arg(1), 2 * wideLength(c, c.arg(1)), true) : 0u;
        if (c.arg(1) && !made)
            return 0u;
        freeBstr(c.read32(c.arg(0)));
        c.write32(c.arg(0), made);
        return 1u;
    });
    add("SysReAllocStringLen", 3, [bstr, freeBstr](Cpu &c) {
        if (!c.valid(c.arg(0), 4))
            return 0u;
        const uint32_t made = bstr(c, c.arg(1), 2 * c.arg(2), true);
        if (!made)
            return 0u;
        freeBstr(c.read32(c.arg(0)));
        c.write32(c.arg(0), made);
        return 1u;
    });
    add("SysFreeString", 1, [freeBstr](Cpu &c) {
        freeBstr(c.arg(0));
        return 0u;
    });
    add("SysStringLen", 1, [](Cpu &c) { return c.arg(0) >= 4 ? c.read32(c.arg(0) - 4) / 2 : 0u; });
    add("SysStringByteLen", 1, [](Cpu &c) { return c.arg(0) >= 4 ? c.read32(c.arg(0) - 4) : 0u; });

    // An interface's AddRef (1) or Release (2), through its vtable.
    const auto method = [this](Cpu &c, uint32_t object, uint32_t index) {
        if (object && c.valid(object, 4) && c.valid(c.read32(object) + 4 * index, 4))
            callGuest(c.read32(c.read32(object) + 4 * index), {object});
    };

    // Safe arrays: the descriptor (SAFEARRAY, 16 bytes and 8 a dimension),
    // with the element type before it, and the elements in a block of their own.
    struct Array {
        uint32_t at;
        uint16_t dims;
        uint16_t features;
        uint32_t size;
        uint32_t locks;
        uint32_t data;
        uint32_t count(Cpu &c) const {
            uint32_t n = 1;
            for (uint32_t i = 0; i < dims; ++i)
                n *= c.read32(at + 16 + 8 * i);
            return n;
        }
    };
    const auto array = [](Cpu &c, uint32_t at) -> std::optional<Array> {
        if (!at || !c.valid(at, 16) || !c.valid(at + 16, 8u * c.read16(at)))
            return std::nullopt;
        return Array{at, c.read16(at), c.read16(at + 2), c.read32(at + 4), c.read32(at + 8), c.read32(at + 12)};
    };
    auto clearVariant = std::make_shared<std::function<uint32_t(Cpu &, uint32_t)>>();
    auto copyVariant = std::make_shared<std::function<uint32_t(Cpu &, uint32_t, uint32_t)>>();
    // What an element holds let go of: its text, its reference, its variant.
    const auto releaseElement = [freeBstr, method, clearVariant](Cpu &c, uint16_t features, uint32_t at) {
        if (features & kFeatureBstr)
            freeBstr(c.read32(at));
        else if (features & (kFeatureUnknown | kFeatureDispatch))
            method(c, c.read32(at), 2);
        else if (features & kFeatureVariant)
            (*clearVariant)(c, at);
    };
    // A copy of a BSTR, its bytes as they are.
    const auto copyText = [bstr](Cpu &c, uint32_t text) {
        return text ? bstr(c, text, c.read32(text - 4), false) : 0u;
    };
    // An element copied into its place: text copied, references added.
    const auto copyElement = [copyText, method, copyVariant](Cpu &c, uint16_t features, uint32_t size, uint32_t to,
                                                             uint32_t from) {
        if (features & kFeatureBstr) {
            c.write32(to, copyText(c, c.read32(from)));
        } else if (features & kFeatureVariant) {
            c.write16(to, kEmpty);
            (*copyVariant)(c, to, from);
        } else {
            for (uint32_t i = 0; i < size; ++i)
                c.write8(to + i, c.read8(from + i));
            if (features & (kFeatureUnknown | kFeatureDispatch))
                method(c, c.read32(to), 1);
        }
    };
    // SafeArrayCreate(vt, dims, bounds): the bounds as given, left to
    // right; kept the other way round, the rightmost dimension's first.
    const auto create = [this, array](Cpu &c, uint16_t vt, const std::vector<std::pair<uint32_t, int32_t>> &bounds) {
        const uint32_t size = elementSize(vt);
        if (!size || bounds.empty() || bounds.size() > 0xffff)
            return 0u;
        const uint32_t block = _arena->alloc(4 + 16 + 8 * uint32_t(bounds.size()));
        if (!block)
            return 0u;
        const uint32_t at = block + 4;
        c.write32(block, vt); // where FADF_HAVEVARTYPE says the type is
        uint16_t features = kHaveVarType;
        features |= vt == kBstr       ? kFeatureBstr
                    : vt == kUnknown  ? kFeatureUnknown
                    : vt == kDispatch ? kFeatureDispatch
                    : vt == kVariant  ? kFeatureVariant
                                      : 0;
        c.write16(at, uint16_t(bounds.size()));
        c.write16(at + 2, features);
        c.write32(at + 4, size);
        c.write32(at + 8, 0);
        uint64_t count = 1;
        for (size_t i = 0; i < bounds.size(); ++i) {
            const auto &[elements, lower] = bounds[bounds.size() - 1 - i];
            c.write32(at + 16 + 8 * uint32_t(i), elements);
            c.write32(at + 20 + 8 * uint32_t(i), uint32_t(lower));
            count *= elements;
        }
        if (count * size > 0x10000000u) {
            _arena->free(block);
            return 0u;
        }
        const uint32_t data = _arena->alloc(std::max<uint32_t>(uint32_t(count * size), 1));
        if (!data) {
            _arena->free(block);
            return 0u;
        }
        for (uint32_t i = 0; i < uint32_t(count * size); ++i)
            c.write8(data + i, 0);
        c.write32(at + 12, data);
        return array(c, at) ? at : 0u;
    };
    add("SafeArrayCreate", 3, [create](Cpu &c) {
        const uint32_t dims = c.arg(1);
        if (!dims || !c.valid(c.arg(2), 8 * dims))
            return 0u;
        std::vector<std::pair<uint32_t, int32_t>> bounds;
        for (uint32_t i = 0; i < dims; ++i)
            bounds.emplace_back(c.read32(c.arg(2) + 8 * i), int32_t(c.read32(c.arg(2) + 8 * i + 4)));
        return create(c, uint16_t(c.arg(0)), bounds);
    });
    add("SafeArrayCreateVector", 3,
        [create](Cpu &c) { return create(c, uint16_t(c.arg(0)), {{c.arg(2), int32_t(c.arg(1))}}); });
    const auto destroy = [this, array, releaseElement](Cpu &c, uint32_t at) {
        const auto a = array(c, at);
        if (!a)
            return at ? kInvalidArg : kOk;
        if (a->locks)
            return kArrayLocked;
        const uint32_t n = a->count(c);
        for (uint32_t i = 0; i < n && a->data; ++i)
            releaseElement(c, a->features, a->data + i * a->size);
        _arena->free(a->data);
        _arena->free(at - 4);
        return kOk;
    };
    add("SafeArrayDestroy", 1, [destroy](Cpu &c) { return destroy(c, c.arg(0)); });
    add("SafeArrayGetDim", 1, [array](Cpu &c) {
        const auto a = array(c, c.arg(0));
        return a ? uint32_t(a->dims) : 0u;
    });
    add("SafeArrayGetElemsize", 1, [array](Cpu &c) {
        const auto a = array(c, c.arg(0));
        return a ? a->size : 0u;
    });
    // SafeArrayGetUBound(array, dimension, bound *): dimensions count from
    // 1, the leftmost.
    for (const bool upper : {true, false})
        add(upper ? "SafeArrayGetUBound" : "SafeArrayGetLBound", 3, [array, upper](Cpu &c) {
            const auto a = array(c, c.arg(0));
            if (!a || !c.valid(c.arg(2), 4))
                return kInvalidArg;
            if (c.arg(1) < 1 || c.arg(1) > a->dims)
                return kBadIndex;
            const uint32_t bound = a->at + 16 + 8 * (a->dims - c.arg(1));
            const int32_t lower = int32_t(c.read32(bound + 4));
            c.write32(c.arg(2), uint32_t(upper ? lower + int32_t(c.read32(bound)) - 1 : lower));
            return kOk;
        });
    add("SafeArrayLock", 1, [array](Cpu &c) {
        if (!array(c, c.arg(0)))
            return kInvalidArg;
        c.write32(c.arg(0) + 8, c.read32(c.arg(0) + 8) + 1);
        return kOk;
    });
    const auto unlock = [array](Cpu &c, uint32_t at) {
        const auto a = array(c, at);
        if (!a)
            return kInvalidArg;
        if (!a->locks)
            return 0x8000ffffu; // E_UNEXPECTED
        c.write32(at + 8, a->locks - 1);
        return kOk;
    };
    add("SafeArrayUnlock", 1, [unlock](Cpu &c) { return unlock(c, c.arg(0)); });
    add("SafeArrayAccessData", 2, [array](Cpu &c) {
        const auto a = array(c, c.arg(0));
        if (!a || !c.valid(c.arg(1), 4))
            return kInvalidArg;
        c.write32(c.arg(0) + 8, a->locks + 1);
        c.write32(c.arg(1), a->data);
        return kOk;
    });
    add("SafeArrayUnaccessData", 1, [unlock](Cpu &c) { return unlock(c, c.arg(0)); });
    // An element's address by its indexes, rgIndices[0] the rightmost
    // dimension's, as Microsoft's page says.
    const auto element = [array](Cpu &c, uint32_t at, uint32_t indexes) -> std::optional<uint32_t> {
        const auto a = array(c, at);
        if (!a || !a->data || !c.valid(indexes, 4u * a->dims))
            return std::nullopt;
        uint32_t offset = 0;
        uint32_t stride = 1;
        for (uint32_t i = 0; i < a->dims; ++i) {
            const uint32_t elements = c.read32(at + 16 + 8 * i);
            const int64_t index = int64_t(int32_t(c.read32(indexes + 4 * i))) - int32_t(c.read32(at + 20 + 8 * i));
            if (index < 0 || index >= elements)
                return std::nullopt;
            offset += uint32_t(index) * stride;
            stride *= elements;
        }
        return a->data + offset * a->size;
    };
    add("SafeArrayPtrOfIndex", 3, [element](Cpu &c) {
        const auto at = element(c, c.arg(0), c.arg(1));
        if (!at || !c.valid(c.arg(2), 4))
            return at ? kInvalidArg : kBadIndex;
        c.write32(c.arg(2), *at);
        return kOk;
    });
    add("SafeArrayGetElement", 3, [array, element, copyElement](Cpu &c) {
        const auto a = array(c, c.arg(0));
        const auto at = element(c, c.arg(0), c.arg(1));
        if (!a || !at || !c.valid(c.arg(2), a->size))
            return a && !at ? kBadIndex : kInvalidArg;
        copyElement(c, a->features, a->size, c.arg(2), *at);
        return kOk;
    });
    add("SafeArrayPutElement", 3, [this, array, element, copyElement, releaseElement](Cpu &c) {
        const auto a = array(c, c.arg(0));
        const auto at = element(c, c.arg(0), c.arg(1));
        if (!a || !at)
            return a ? kBadIndex : kInvalidArg;
        if (a->locks)
            return kArrayLocked;
        releaseElement(c, a->features, *at);
        // A BSTR or interface is given by its value; any other by where it is.
        const bool byValue = a->features & (kFeatureBstr | kFeatureUnknown | kFeatureDispatch);
        uint32_t from = c.arg(2);
        Scratch scratch(*this);
        if (byValue) {
            from = scratch.block(4);
            c.write32(from, c.arg(2));
        } else if (!c.valid(from, a->size)) {
            return kInvalidArg;
        }
        copyElement(c, a->features, a->size, *at, from);
        return kOk;
    });
    const auto copyArray = [this, array, copyElement](Cpu &c, uint32_t from, uint32_t out) {
        const auto a = array(c, from);
        if (!a || !c.valid(out, 4))
            return kInvalidArg;
        const uint32_t descriptor = 16 + 8 * a->dims;
        const uint32_t block = _arena->alloc(4 + descriptor);
        const uint32_t n = a->count(c);
        const uint32_t data = block ? _arena->alloc(std::max(n * a->size, 1u)) : 0;
        if (!data) {
            if (block)
                _arena->free(block);
            return kOutOfMemory;
        }
        for (uint32_t i = 0; i < 4 + descriptor; ++i)
            c.write8(block + i, c.read8(a->at - 4 + i));
        c.write32(block + 4 + 8, 0); // not locked
        c.write32(block + 4 + 12, data);
        for (uint32_t i = 0; i < n; ++i)
            copyElement(c, a->features, a->size, data + i * a->size, a->data + i * a->size);
        c.write32(out, block + 4);
        return kOk;
    };
    add("SafeArrayCopy", 2, [copyArray](Cpu &c) { return copyArray(c, c.arg(0), c.arg(1)); });

    // VARIANTs: the type at +0, the value at +8.
    *clearVariant = [freeBstr, method, destroy](Cpu &c, uint32_t v) {
        if (!c.valid(v, 16))
            return kInvalidArg;
        const uint16_t vt = c.read16(v);
        if (!(vt & kByRef)) {
            if (vt & kArray)
                destroy(c, c.read32(v + 8));
            else if (vt == kBstr)
                freeBstr(c.read32(v + 8));
            else if (vt == kUnknown || vt == kDispatch)
                method(c, c.read32(v + 8), 2);
            else if ((vt & 0xfff) > kUint && vt != kError)
                return kBadVarType;
        }
        c.write16(v, kEmpty);
        return kOk;
    };
    *copyVariant = [copyText, copyArray, method, clearVariant](Cpu &c, uint32_t to, uint32_t from) {
        if (!c.valid(to, 16) || !c.valid(from, 16))
            return kInvalidArg;
        if (to == from)
            return kOk;
        if (const uint32_t e = (*clearVariant)(c, to))
            return e;
        const uint16_t vt = c.read16(from);
        for (uint32_t i = 0; i < 16; i += 4)
            c.write32(to + i, c.read32(from + i));
        if (vt & kByRef)
            return kOk;
        if (vt & kArray)
            return copyArray(c, c.read32(from + 8), to + 8);
        if (vt == kBstr)
            c.write32(to + 8, copyText(c, c.read32(from + 8)));
        else if (vt == kUnknown || vt == kDispatch) {
            method(c, c.read32(to + 8), 1);
        }
        return kOk;
    };
    add("VariantInit", 1, [](Cpu &c) {
        if (c.valid(c.arg(0), 2))
            c.write16(c.arg(0), kEmpty);
        return 0u;
    });
    add("VariantClear", 1, [clearVariant](Cpu &c) { return (*clearVariant)(c, c.arg(0)); });
    add("VariantCopy", 2, [copyVariant](Cpu &c) { return (*copyVariant)(c, c.arg(0), c.arg(1)); });

    // VariantChangeType(to, from, flags, type): between the numbers,
    // booleans and text, in the "C" locale.
    const auto read = [](Cpu &c, uint32_t v) -> std::optional<Value> {
        Value value;
        const uint32_t at = v + 8;
        switch (c.read16(v)) {
        case kEmpty:
            return value;
        case kNull:
            value.kind = Value::Kind::kNull;
            return value;
        case kI1:
            value.integer = int8_t(c.read8(at));
            break;
        case kUi1:
            value.integer = c.read8(at);
            break;
        case kI2:
            value.integer = int16_t(c.read16(at));
            break;
        case kUi2:
            value.integer = c.read16(at);
            break;
        case kI4:
        case kInt:
            value.integer = int32_t(c.read32(at));
            break;
        case kUi4:
        case kUint:
            value.integer = c.read32(at);
            break;
        case kR4: {
            const uint32_t bits = c.read32(at);
            float f = 0;
            std::memcpy(&f, &bits, 4);
            value.kind = Value::Kind::kReal;
            value.real = f;
            return value;
        }
        case kR8: {
            const uint64_t bits = uint64_t(c.read32(at + 4)) << 32 | c.read32(at);
            std::memcpy(&value.real, &bits, 8);
            value.kind = Value::Kind::kReal;
            return value;
        }
        case kBool:
            value.kind = Value::Kind::kBool;
            value.integer = c.read16(at) ? -1 : 0;
            return value;
        case kBstr:
            value.kind = Value::Kind::kText;
            value.text = c.read32(at) ? wideString(c, c.read32(at), 0x8000) : "";
            return value;
        default:
            return std::nullopt;
        }
        value.kind = Value::Kind::kInteger;
        return value;
    };
    const auto change = [read, newText, clearVariant](Cpu &c, uint32_t to, uint32_t from, uint32_t flags,
                                                      uint16_t vt) -> uint32_t {
        if (!c.valid(to, 16) || !c.valid(from, 16))
            return kInvalidArg;
        const std::optional<Value> got = read(c, from);
        if (!got)
            return kBadVarType;
        Value v = *got;
        if (v.kind == Value::Kind::kNull && vt != kNull)
            return kTypeMismatch;
        // As a number: text read as one ("True" and "False" too), empty as 0.
        std::optional<double> real;
        std::optional<int64_t> integer;
        switch (v.kind) {
        case Value::Kind::kInteger:
        case Value::Kind::kBool:
            integer = v.integer;
            real = double(v.integer);
            break;
        case Value::Kind::kReal:
            real = v.real;
            integer = rounded(v.real);
            break;
        case Value::Kind::kText:
            if (v.text == "True" || v.text == "true" || v.text == "TRUE")
                real = -1;
            else if (v.text == "False" || v.text == "false" || v.text == "FALSE")
                real = 0;
            else
                real = parseNumber(v.text);
            if (real)
                integer = rounded(*real);
            break;
        case Value::Kind::kEmpty:
            integer = 0;
            real = 0;
            break;
        case Value::Kind::kNull:
            break;
        }
        const auto fits = [&](int64_t low, int64_t high) { return integer && *integer >= low && *integer <= high; };
        const uint32_t at = to + 8;
        uint32_t made[2] = {0, 0};
        switch (vt) {
        case kEmpty:
        case kNull:
            break;
        case kI1:
        case kUi1:
        case kI2:
        case kUi2:
        case kI4:
        case kInt:
        case kUi4:
        case kUint: {
            if (!real)
                return kTypeMismatch;
            const bool ok = vt == kI1                   ? fits(-128, 127)
                            : vt == kUi1                ? fits(0, 255)
                            : vt == kI2                 ? fits(-32768, 32767)
                            : vt == kUi2                ? fits(0, 65535)
                            : vt == kUi4 || vt == kUint ? fits(0, 0xffffffffll)
                                                        : fits(INT32_MIN, INT32_MAX);
            if (!ok)
                return kOverflow;
            made[0] = uint32_t(*integer);
            break;
        }
        case kR4:
        case kR8: {
            if (!real)
                return kTypeMismatch;
            if (vt == kR4) {
                if (*real > 3.402823466e38 || *real < -3.402823466e38)
                    return kOverflow;
                const float f = float(*real);
                std::memcpy(&made[0], &f, 4);
            } else {
                std::memcpy(made, &*real, 8);
            }
            break;
        }
        case kBool:
            if (!real)
                return kTypeMismatch;
            made[0] = *real != 0 ? 0xffffu : 0;
            break;
        case kBstr: {
            std::string text;
            if (v.kind == Value::Kind::kText) {
                text = v.text;
            } else if (v.kind == Value::Kind::kBool) {
                text = v.integer ? ((flags & kAlphaBool) ? "True" : "-1") : ((flags & kAlphaBool) ? "False" : "0");
            } else if (v.kind == Value::Kind::kReal) {
                char digits[40];
                std::snprintf(digits, sizeof digits, "%.15G", v.real);
                text = digits;
            } else if (v.kind == Value::Kind::kInteger) {
                text = std::to_string(v.integer);
            }
            made[0] = newText(c, text);
            break;
        }
        default:
            return kBadVarType;
        }
        if (const uint32_t e = (*clearVariant)(c, to))
            return e;
        c.write16(to, vt);
        c.write32(at, made[0]);
        c.write32(at + 4, made[1]);
        return kOk;
    };
    // The source may be the destination; it's read before that's cleared.
    add("VariantChangeType", 4,
        [change](Cpu &c) { return change(c, c.arg(0), c.arg(1), c.arg(2), uint16_t(c.arg(3))); });
    add("VariantChangeTypeEx", 5,
        [change](Cpu &c) { return change(c, c.arg(0), c.arg(1), c.arg(3), uint16_t(c.arg(4))); });

    // Type libraries aren't read: a program asking for one is told it
    // can't be loaded, as where it isn't registered.
    const auto noLibrary = [](Cpu &c, int out) {
        if (c.valid(c.arg(out), 4))
            c.write32(c.arg(out), 0);
        return kCantLoadLibrary;
    };
    add("LoadTypeLib", 2, [noLibrary](Cpu &c) { return noLibrary(c, 1); });
    add("LoadTypeLibEx", 3, [noLibrary](Cpu &c) { return noLibrary(c, 2); });
    add("LoadRegTypeLib", 5, [noLibrary](Cpu &c) { return noLibrary(c, 4); });

    addXpPictureCalls();
}

} // namespace reluva::x86
