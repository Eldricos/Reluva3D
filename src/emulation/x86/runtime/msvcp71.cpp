// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reluva's MSVCP71.dll: the parts of Visual C++ .NET 2003's C++ library
// that the games we run import: string, the skeleton of locales, the
// stream classes over FILEs, memory and strings, numbers in and out, and
// the library's locks. It's built as a real 32-bit DLL (build_msvcp71.sh)
// and loaded into the emulated process in place of Microsoft's, because
// the games' own code builds these classes inline and reads their fields,
// so they must be laid out as Visual C++ 7.1's were.
//
// How it was written: each function does what the C++ standard (ISO/IEC
// 14882:2003) says it does. Each class's size, and the places of the fields
// the games' code touches, were measured from that code: the offsets it
// reads and writes, the room its frames keep for each object, what its
// inline constructors set up and the order of the vftables it builds.
// They're listed in docs/common/x86/msvcp71.md. The rest of each class is
// ours. The exported names are the ones the games import, mapped to these
// functions by msvcp71.def. No part of Microsoft's library was looked at
// or used.
//
// Built freestanding: no headers, and no library but MSVCR71 and KERNEL32,
// which it imports (Reluva's stand-ins).

typedef unsigned int size_t;

#define THISCALL __attribute__((thiscall))
#define STDCALL __attribute__((stdcall))
#define EXPORT extern "C"

// What it imports from MSVCR71.dll and KERNEL32.dll.

struct FILE;
extern "C" {
__declspec(dllimport) void free(void *);
__declspec(dllimport) void *memcpy(void *, const void *, size_t);
__declspec(dllimport) void *memmove(void *, const void *, size_t);
__declspec(dllimport) int memcmp(const void *, const void *, size_t);
__declspec(dllimport) size_t strlen(const char *);
__declspec(dllimport) int sprintf(char *, const char *, ...);
__declspec(dllimport) long strtol(const char *, char **, int);
__declspec(dllimport) unsigned long strtoul(const char *, char **, int);
__declspec(dllimport) double strtod(const char *, char **);
__declspec(dllimport) FILE *fopen(const char *, const char *);
__declspec(dllimport) int fclose(FILE *);
__declspec(dllimport) size_t fread(void *, size_t, size_t, FILE *);
__declspec(dllimport) size_t fwrite(const void *, size_t, size_t, FILE *);
__declspec(dllimport) int fseek(FILE *, long, int);
__declspec(dllimport) long ftell(FILE *);
__declspec(dllimport) int fflush(FILE *);
__declspec(dllimport) int fgetc(FILE *);
__declspec(dllimport) int fputc(int, FILE *);
__declspec(dllimport) int ungetc(int, FILE *);
__declspec(dllimport) int fputs(const char *, FILE *);
__declspec(dllimport) void abort();
__declspec(dllimport) extern char _iob[]; // stdin, stdout, stderr: 32 bytes each

struct CriticalSection {
    int words[6];
};
__declspec(dllimport) STDCALL void InitializeCriticalSection(CriticalSection *);
__declspec(dllimport) STDCALL void DeleteCriticalSection(CriticalSection *);
__declspec(dllimport) STDCALL void EnterCriticalSection(CriticalSection *);
__declspec(dllimport) STDCALL void LeaveCriticalSection(CriticalSection *);
}
// The compiler's mark that floating point is used, which MSVCR71 would define.
extern "C" int _fltused = 0;
__declspec(dllimport) void *operator new(size_t);
__declspec(dllimport) void operator delete(void *);

namespace {

constexpr int kEof = -1;
FILE *stdErr() {
    return (FILE *)(_iob + 2 * 32);
}

// Ends the program over a misuse the library would throw an exception for;
// exceptions from here aren't supported.
[[noreturn]] void fail(const char *what) {
    fputs("MSVCP71: ", stdErr());
    fputs(what, stdErr());
    fputs("\n", stdErr());
    abort();
    for (;;) {}
}

// Byte and boolean arguments arrive in a whole stack slot; only the low
// byte is meant.
inline bool flag(unsigned x) {
    return (x & 0xff) != 0;
}
inline char byte(unsigned x) {
    return char(x & 0xff);
}
inline size_t least(size_t a, size_t b) {
    return a < b ? a : b;
}

// The vftable entry `index` of a polymorphic object.
template<class F>
F slot(const void *object, int index) {
    return (F)(*(const void *const *const *)object)[index];
}

} // namespace

// Locks.
// _Lockit(kind) holds one of the library's locks for its lifetime, one per
// kind of shared state; _Mutex is a stream buffer's own. The program's
// threads change over every few thousand instructions, so these are real:
// critical sections, which a thread may enter again.

struct Lockit {
    int kind;
};
struct Mutex {
    CriticalSection *section;
};
static_assert(sizeof(Lockit) == 4 && sizeof(Mutex) == 4, "lock layout");

namespace {
constexpr int kLockKinds = 4;
CriticalSection gLocks[kLockKinds];
} // namespace

EXPORT THISCALL Lockit *lockitConstruct(Lockit *self, int kind) {
    self->kind = kind >= 0 && kind < kLockKinds ? kind : 0;
    EnterCriticalSection(&gLocks[self->kind]);
    return self;
}
EXPORT THISCALL void lockitDestroy(Lockit *self) {
    LeaveCriticalSection(&gLocks[self->kind]);
}

namespace {
void mutexConstruct(Mutex *self) {
    self->section = (CriticalSection *)operator new(sizeof(CriticalSection));
    InitializeCriticalSection(self->section);
}
void mutexDestroy(Mutex *self) {
    if (self->section) {
        DeleteCriticalSection(self->section);
        operator delete(self->section);
        self->section = 0;
    }
}
} // namespace

EXPORT THISCALL void mutexLock(Mutex *self) {
    EnterCriticalSection(self->section);
}
EXPORT THISCALL void mutexUnlock(Mutex *self) {
    LeaveCriticalSection(self->section);
}

// Locales.
// Only the "C" locale, with one facet: ctype<char>. A facet is its vftable
// and a reference count (+4); a locale is a pointer to its implementation,
// also a facet. The games' inline use_facet reads ctype<char>::id, numbers
// it from _Id_cnt if it's 0, asks _Getfacet for it, and failing that makes
// one with _Getcat; it then reads the classification table at +0x10.

struct Facet {
    const void *const *vf;
    size_t refs;
};
struct Locale {
    Facet *imp;
};
struct Ctype { // ctype<char>
    Facet facet;
    unsigned long handle; // +8
    unsigned page;        // +0xc
    const short *table;   // +0x10: each byte's classification
    int deleteTable;      // +0x14: whether to free the table
};
struct LocaleId {
    size_t id;
};
static_assert(sizeof(Ctype) == 0x18 && __builtin_offsetof(Ctype, table) == 0x10, "ctype layout");

namespace {

// The C runtime's classification bits; space is tested as 0x48 (space and
// blank) by the games.
enum : short {
    kUpper = 1,
    kLower = 2,
    kDigit = 4,
    kSpace = 8,
    kPunct = 0x10,
    kControl = 0x20,
    kBlank = 0x40,
    kXdigit = 0x80,
    kAlpha = 0x100
};
short gTable[256]; // the "C" locale's, filled in at start-up

void buildTable() {
    for (int c = 0; c < 256; ++c) {
        short m = 0;
        if (c < 0x20 || c == 0x7f)
            m |= kControl;
        if ((c >= 9 && c <= 13) || c == ' ')
            m |= kSpace;
        if (c == ' ')
            m |= kBlank;
        if (c >= '0' && c <= '9')
            m |= kDigit | kXdigit;
        if (c >= 'A' && c <= 'Z')
            m |= kUpper | kAlpha;
        if (c >= 'a' && c <= 'z')
            m |= kLower | kAlpha;
        if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))
            m |= kXdigit;
        if (c > ' ' && c < 0x7f && !(m & (kDigit | kAlpha)))
            m |= kPunct;
        gTable[c] = m;
    }
}

inline bool isSpace(int c) {
    return c >= 0 && c < 256 && (gTable[c] & kSpace);
}

THISCALL void *ctypeDeleting(Ctype *self, unsigned flags) {
    if (self->deleteTable > 0)
        free((void *)self->table);
    if (flags & 1)
        operator delete(self);
    return self;
}
THISCALL void *locimpDeleting(Facet *self, unsigned) {
    return self;
} // the one there is lives on

const void *const ctypeVftable[] = {(const void *)ctypeDeleting};
const void *const locimpVftable[] = {(const void *)locimpDeleting};
Facet gLocimp = {locimpVftable, 1};                  // the global locale's; its own reference keeps it
Ctype gCtype = {{ctypeVftable, 1}, 0, 0, gTable, 0}; // its ctype<char>

// _Getcat's answer: which category the facet is of. The games only check
// it isn't -1.
constexpr unsigned kCtypeCategory = 2;

} // namespace

EXPORT int localeIdCount = 1;  // locale::id::_Id_cnt: ctype<char> took 1
EXPORT LocaleId ctypeId = {1}; // ctype<char>::id

EXPORT THISCALL void facetIncref(Facet *self) {
    if (self->refs < size_t(-1))
        ++self->refs;
}
// _Register puts a facet on the list freed at exit; ours live on.
EXPORT THISCALL void facetRegister(Facet *) {
}

namespace {
Facet *facetDecref(Facet *self) {
    if (self->refs > 0 && self->refs < size_t(-1))
        --self->refs;
    return self->refs == 0 ? self : 0;
}
void localeConstruct(Locale *self) {
    self->imp = &gLocimp;
    facetIncref(self->imp);
}
void localeCopy(Locale *self, const Locale *from) {
    self->imp = from->imp;
    facetIncref(self->imp);
}
} // namespace

EXPORT THISCALL void localeDestroy(Locale *self) {
    if (self->imp)
        if (Facet *gone = facetDecref(self->imp))
            slot<void *(THISCALL *)(Facet *, unsigned)>(gone, 0)(gone, 1);
}
// _Getfacet: ctype<char> is the one facet there is.
EXPORT THISCALL const Facet *localeGetFacet(const Locale *, size_t id) {
    return id == ctypeId.id ? &gCtype.facet : 0;
}
// _Getcat: makes a ctype<char> for the caller to keep, when asked to.
EXPORT unsigned ctypeGetcat(const Facet **made) {
    if (made && !*made) {
        Ctype *c = (Ctype *)operator new(sizeof(Ctype));
        *c = Ctype{{ctypeVftable, 0}, 0, 0, gTable, 0};
        *made = &c->facet;
    }
    return kCtypeCategory;
}

// string.
// 0x1c bytes, measured from the games' inline c_str() and empty(): the
// characters at +4 while the capacity (+0x18) is below 16, else a pointer
// to them there; the length at +0x14. What's at +0 (the allocator) is ours.
// Nothing is shared between strings, so a copy in memory (as a container
// moving its elements does) is still good.

struct String {
    int allocator;
    union {
        char in[16];
        char *ptr;
    } text;
    size_t len;
    size_t res;
};
static_assert(sizeof(String) == 0x1c && __builtin_offsetof(String, len) == 0x14 &&
                  __builtin_offsetof(String, res) == 0x18,
              "string layout");

namespace {
constexpr size_t kNpos = size_t(-1);
constexpr size_t kInPlace = 15; // the capacity of the characters kept in the string
constexpr size_t kMaxSize = 0x7ffffffe;

inline char *chars(String *s) {
    return s->res > kInPlace ? s->text.ptr : s->text.in;
}
inline const char *chars(const String *s) {
    return s->res > kInPlace ? s->text.ptr : s->text.in;
}
inline void setEnd(String *s, size_t n) {
    s->len = n;
    chars(s)[n] = 0;
}
void makeEmpty(String *s) {
    s->res = kInPlace;
    setEnd(s, 0);
}
void release(String *s) {
    if (s->res > kInPlace)
        operator delete(s->text.ptr);
    makeEmpty(s);
}
// Room for n characters, keeping those there.
void reserve(String *s, size_t n) {
    if (n > kMaxSize)
        fail("string too long (length_error)");
    if (n <= s->res)
        return;
    size_t capacity = n | 0xf;
    if (capacity / 3 < s->res / 2)
        capacity = s->res + s->res / 2; // grows by half again, at least
    if (capacity > kMaxSize)
        capacity = kMaxSize;
    char *block = (char *)operator new(capacity + 1);
    memcpy(block, chars(s), s->len + 1);
    if (s->res > kInPlace)
        operator delete(s->text.ptr);
    s->text.ptr = block;
    s->res = capacity;
}
inline bool inside(const String *s, const char *p) {
    return p >= chars(s) && p < chars(s) + s->len;
}
void checkPosition(const String *s, size_t at) {
    if (at > s->len)
        fail("invalid string position (out_of_range)");
}
} // namespace

EXPORT const size_t stringNpos = kNpos;

EXPORT THISCALL String *stringConstruct(String *self) {
    makeEmpty(self);
    return self;
}
EXPORT THISCALL void stringDestroy(String *self) {
    release(self);
}
EXPORT THISCALL String *stringAssign(String *self, const char *s, size_t n) {
    if (inside(self, s)) {
        memmove(chars(self), s, n);
        setEnd(self, n);
        return self;
    }
    if (n > self->res) {
        self->len = 0;
        reserve(self, n);
    }
    memcpy(chars(self), s, n);
    setEnd(self, n);
    return self;
}
EXPORT THISCALL String *stringAssignChars(String *self, const char *s) {
    return stringAssign(self, s, strlen(s));
}
EXPORT THISCALL String *stringAssignString(String *self, const String *from) {
    return self == from ? self : stringAssign(self, chars(from), from->len);
}
EXPORT THISCALL String *stringConstructCopy(String *self, const String *from) {
    makeEmpty(self);
    return stringAssign(self, chars(from), from->len);
}
EXPORT THISCALL String *stringConstructPart(String *self, const String *from, size_t at, size_t n) {
    makeEmpty(self);
    checkPosition(from, at);
    return stringAssign(self, chars(from) + at, least(n, from->len - at));
}
EXPORT THISCALL String *stringConstructChars(String *self, const char *s) {
    makeEmpty(self);
    return stringAssignChars(self, s);
}
EXPORT THISCALL String *stringConstructCount(String *self, const char *s, size_t n) {
    makeEmpty(self);
    return stringAssign(self, s, n);
}

EXPORT THISCALL String *stringAppend(String *self, const char *s, size_t n) {
    if (kMaxSize - self->len < n)
        fail("string too long (length_error)");
    // Where s is in this string's own characters, it's found again after
    // they move.
    const size_t from = inside(self, s) ? size_t(s - chars(self)) : kNpos;
    reserve(self, self->len + n);
    memmove(chars(self) + self->len, from != kNpos ? chars(self) + from : s, n);
    setEnd(self, self->len + n);
    return self;
}
EXPORT THISCALL String *stringAppendChars(String *self, const char *s) {
    return stringAppend(self, s, strlen(s));
}
EXPORT THISCALL String *stringAppendString(String *self, const String *from) {
    return stringAppend(self, chars(from), from->len);
}
EXPORT THISCALL String *stringAppendFill(String *self, size_t n, unsigned c) {
    if (kMaxSize - self->len < n)
        fail("string too long (length_error)");
    reserve(self, self->len + n);
    char *p = chars(self);
    for (size_t i = self->len; i < self->len + n; ++i)
        p[i] = byte(c);
    setEnd(self, self->len + n);
    return self;
}
EXPORT THISCALL String *stringAppendChar(String *self, unsigned c) {
    return stringAppendFill(self, 1, c);
}
EXPORT THISCALL String *stringErase(String *self, size_t at, size_t n) {
    checkPosition(self, at);
    const size_t m = least(n, self->len - at);
    char *p = chars(self);
    memmove(p + at, p + at + m, self->len - at - m);
    setEnd(self, self->len - m);
    return self;
}
EXPORT THISCALL String *stringSubstr(const String *self, String *out, size_t at, size_t n) {
    return stringConstructPart(out, self, at, n);
}
// copy(): up to n characters from `at`, without a terminator.
EXPORT THISCALL size_t stringCopy(const String *self, char *to, size_t n, size_t at) {
    checkPosition(self, at);
    const size_t m = least(n, self->len - at);
    memcpy(to, chars(self) + at, m);
    return m;
}

EXPORT THISCALL const char *stringChars(const String *self) {
    return chars(self);
} // c_str() and data()
EXPORT THISCALL char *stringAt(String *self, size_t i) {
    return chars(self) + i;
} // operator[], both
EXPORT THISCALL size_t stringSize(const String *self) {
    return self->len;
}
EXPORT THISCALL size_t stringMaxSize(const String *) {
    return kMaxSize;
}

namespace {
inline bool among(char c, const char *set, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (set[i] == c)
            return true;
    return false;
}
} // namespace

EXPORT THISCALL size_t stringFind(const String *self, const char *s, size_t at, size_t n) {
    if (n == 0 && at <= self->len)
        return at;
    if (at >= self->len || n > self->len - at)
        return kNpos;
    const char *p = chars(self);
    for (size_t i = at; i + n <= self->len; ++i)
        if (memcmp(p + i, s, n) == 0)
            return i;
    return kNpos;
}
EXPORT THISCALL size_t stringFindChars(const String *self, const char *s, size_t at) {
    return stringFind(self, s, at, strlen(s));
}
EXPORT THISCALL size_t stringFindChar(const String *self, unsigned c, size_t at) {
    const char ch = byte(c);
    return stringFind(self, &ch, at, 1);
}
EXPORT THISCALL size_t stringFindFirstOf(const String *self, const String *set, size_t at) {
    const char *p = chars(self);
    if (set->len > 0)
        for (size_t i = at; i < self->len; ++i)
            if (among(p[i], chars(set), set->len))
                return i;
    return kNpos;
}
EXPORT THISCALL size_t stringFindFirstOfChar(const String *self, unsigned c, size_t at) {
    return stringFindChar(self, c, at);
}
EXPORT THISCALL size_t stringFindLastOfChar(const String *self, unsigned c, size_t at) {
    const char *p = chars(self);
    if (self->len > 0)
        for (size_t i = least(at, self->len - 1) + 1; i-- > 0;)
            if (p[i] == byte(c))
                return i;
    return kNpos;
}

namespace {
int compare(const char *a, size_t an, const char *b, size_t bn) {
    const int r = memcmp(a, b, least(an, bn));
    return r ? r : an < bn ? -1 : an > bn ? 1 : 0;
}
int compare(const String *a, const String *b) {
    return compare(chars(a), a->len, chars(b), b->len);
}
} // namespace

EXPORT bool stringEq(const String *a, const String *b) {
    return compare(a, b) == 0;
}
EXPORT bool stringEqChars(const String *a, const char *b) {
    return compare(chars(a), a->len, b, strlen(b)) == 0;
}
EXPORT bool stringNe(const String *a, const String *b) {
    return compare(a, b) != 0;
}
EXPORT bool stringLt(const String *a, const String *b) {
    return compare(a, b) < 0;
}

// char_traits<char>: int_type is int, characters read as unsigned.
EXPORT int traitsEof() {
    return kEof;
}
EXPORT bool traitsEqIntType(const int *a, const int *b) {
    return *a == *b;
}
EXPORT char traitsToCharType(const int *c) {
    return char(*c);
}
EXPORT int traitsToIntType(const char *c) {
    return (unsigned char)*c;
}

// numeric_limits: the IEEE 754 single and double formats' values. A
// signalling NaN is quiet by the time it's returned: on the x87 stack.
namespace {
template<class T, class Bits>
T fromBits(Bits b) {
    T value;
    memcpy(&value, &b, sizeof value);
    return value;
}
} // namespace

EXPORT float floatInfinity() {
    return fromBits<float>(0x7f800000u);
}
EXPORT double doubleInfinity() {
    return fromBits<double>(0x7ff0000000000000ull);
}
EXPORT int intMax() {
    return 0x7fffffff;
}
EXPORT long longMax() {
    return 0x7fffffff;
}
EXPORT float floatMax() {
    return fromBits<float>(0x7f7fffffu);
}
EXPORT double doubleMax() {
    return fromBits<double>(0x7fefffffffffffffull);
}
EXPORT long longMin() {
    return long(0x80000000u);
}
EXPORT float floatMin() {
    return fromBits<float>(0x00800000u);
} // the smallest normal number
EXPORT float floatQuietNan() {
    return fromBits<float>(0x7fc00000u);
}
EXPORT float floatSignalingNan() {
    return fromBits<float>(0x7f800001u);
}
EXPORT double doubleSignalingNan() {
    return fromBits<double>(0x7ff0000000000001ull);
}

EXPORT bool uncaughtException() {
    return false;
} // exceptions never leave this library

// ios_base and basic_ios.
// ios_base (0x28) and basic_ios (0x34), measured from the games' inline
// code and the room kept for the streams: the state at +8, the width at
// +0x18; the stream buffer at +0x28 and the fill character at +0x30. The
// rest is ours: the vftable, the exceptions +0xc, flags +0x10, precision
// +0x14, the locale (a pointer to one on the heap) +0x20, the tied stream
// +0x2c.

struct Streambuf;
struct IosBase {
    const void *const *vf;
    int unused;
    int state; // +8
    int except;
    int flags;
    int precision;
    int width; // +0x18
    int unused2;
    Locale *locale;
    int unused3;
};
struct Ios {
    IosBase base;
    Streambuf *buffer; // +0x28
    void *tie;         // an ostream
    char fill;         // +0x30
};
static_assert(sizeof(IosBase) == 0x28 && sizeof(Ios) == 0x34 && __builtin_offsetof(IosBase, state) == 8 &&
                  __builtin_offsetof(IosBase, width) == 0x18 && __builtin_offsetof(Ios, fill) == 0x30,
              "ios layout");

namespace {
enum : int { kGood = 0, kEofBit = 1, kFailBit = 2, kBadBit = 4, kStateMask = 0x17 };
// As the games pass them to setf: fixed 0x2000 with its field 0x3000, hex
// 0x800 with its field 0xe00; left 0x40 with the adjust field 0x1c0.
enum : int {
    kSkipws = 0x1,
    kUnitbuf = 0x2,
    kUppercase = 0x4,
    kShowbase = 0x8,
    kShowpoint = 0x10,
    kShowpos = 0x20,
    kLeft = 0x40,
    kRight = 0x80,
    kInternal = 0x100,
    kDec = 0x200,
    kOct = 0x400,
    kHex = 0x800,
    kScientific = 0x1000,
    kFixed = 0x2000,
    kAdjustfield = 0x1c0,
    kBasefield = 0xe00,
    kFloatfield = 0x3000
};
enum : int { kIn = 1, kOut = 2, kAte = 4, kApp = 8, kTrunc = 0x10, kBinary = 0x20 };
THISCALL void *iosDeleting(Ios *self, unsigned flags);
const void *const iosVftable[] = {(const void *)iosDeleting};
} // namespace

EXPORT THISCALL void iosBaseClear(IosBase *self, int state, unsigned) {
    self->state = state & kStateMask;
    if (self->state & self->except)
        fail("a stream's state raised an exception (ios_base::failure)");
}
EXPORT THISCALL int iosBaseFlags(const IosBase *self) {
    return self->flags;
}
EXPORT THISCALL int iosBaseSetf(IosBase *self, int flags, int mask) {
    const int old = self->flags;
    self->flags = (old & ~mask) | (flags & mask);
    return old;
}
EXPORT THISCALL int iosBasePrecision(IosBase *self, int precision) {
    const int old = self->precision;
    self->precision = precision;
    return old;
}
EXPORT THISCALL int iosBaseWidth(const IosBase *self) {
    return self->width;
}
EXPORT THISCALL int iosBaseSetWidth(IosBase *self, int width) {
    const int old = self->width;
    self->width = width;
    return old;
}
EXPORT THISCALL bool iosBaseGood(const IosBase *self) {
    return self->state == kGood;
}
EXPORT THISCALL const void *iosBaseTest(const IosBase *self) {
    return self->state & (kFailBit | kBadBit) ? 0 : self;
} // operator void *
EXPORT THISCALL Locale *iosBaseGetloc(const IosBase *self, Locale *out) {
    localeCopy(out, self->locale);
    return out;
}

EXPORT THISCALL Ios *iosConstruct(Ios *self) {
    self->base.vf = iosVftable;
    self->base.locale = 0;
    self->buffer = 0;
    return self;
}
EXPORT THISCALL void iosSetstate(Ios *self, int state, unsigned reraise) {
    state |= self->base.state;
    iosBaseClear(&self->base, self->buffer ? state : state | kBadBit, reraise);
}
EXPORT THISCALL char iosWiden(const Ios *, unsigned c) {
    return byte(c);
}
EXPORT THISCALL Streambuf *iosRdbuf(const Ios *self) {
    return self->buffer;
}
EXPORT THISCALL void *iosTie(const Ios *self) {
    return self->tie;
}
EXPORT THISCALL void iosDestroy(Ios *self) {
    self->base.vf = iosVftable;
    if (self->base.locale) {
        localeDestroy(self->base.locale);
        operator delete(self->base.locale);
        self->base.locale = 0;
    }
}

namespace {
void iosInit(Ios *self, Streambuf *buffer) {
    self->buffer = buffer;
    self->tie = 0;
    self->fill = ' ';
    Locale *locale = (Locale *)operator new(sizeof(Locale));
    localeConstruct(locale);
    self->base.locale = locale;
    self->base.except = kGood;
    self->base.flags = kSkipws | kDec;
    self->base.precision = 6;
    self->base.width = 0;
    iosBaseClear(&self->base, buffer ? kGood : kBadBit, 0);
}
THISCALL void *iosDeleting(Ios *self, unsigned flags) {
    iosDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}
} // namespace

// setw: the games call the function the manipulator holds (+0) with the
// stream's ios_base and the width (+4).
struct Smanip {
    void (*fn)(IosBase *, int);
    int arg;
};
namespace {
void setWidth(IosBase *ios, int width) {
    ios->width = width;
}
} // namespace
EXPORT Smanip *setw(Smanip *out, int width) {
    out->fn = setWidth;
    out->arg = width;
    return out;
}

// basic_streambuf.
// 0x3c bytes: its vftable, then its _Mutex (+4), which the games' inline
// sentries lock and unlock. The rest is ours: the get and put areas and the
// locale. The vftable, in the order of the games' own copies: the
// destructor, overflow, pbackfail, showmanyc, underflow, uflow, xsgetn,
// xsputn, seekoff, seekpos, setbuf, sync, imbue.

struct Fpos { // fpos<int>
    long offset;
    long long position;
    int state;
};
static_assert(sizeof(Fpos) == 24 && __builtin_offsetof(Fpos, position) == 8, "fpos layout");

struct Streambuf {
    const void *const *vf;
    Mutex mutex; // +4
    char *getStart;
    char *getNext;
    char *getEnd;
    char *putStart;
    char *putNext;
    char *putEnd;
    Locale locale;
    int unused[6];
};
static_assert(sizeof(Streambuf) == 0x3c && __builtin_offsetof(Streambuf, mutex) == 4, "streambuf layout");

namespace {
enum {
    kOverflow = 1,
    kPbackfail,
    kShowmanyc,
    kUnderflow,
    kUflow,
    kXsgetn,
    kXsputn,
    kSeekoff,
    kSeekpos,
    kSetbuf,
    kSync,
    kImbue
};

inline int gavail(const Streambuf *b) {
    return b->getNext ? int(b->getEnd - b->getNext) : 0;
}
inline int pavail(const Streambuf *b) {
    return b->putNext ? int(b->putEnd - b->putNext) : 0;
}
void setg(Streambuf *b, char *start, char *next, char *end) {
    b->getStart = start;
    b->getNext = next;
    b->getEnd = end;
}
void setp(Streambuf *b, char *start, char *end) {
    b->putStart = start;
    b->putNext = start;
    b->putEnd = end;
}

int underflow(Streambuf *b) {
    return slot<int(THISCALL *)(Streambuf *)>(b, kUnderflow)(b);
}
int uflow(Streambuf *b) {
    return slot<int(THISCALL *)(Streambuf *)>(b, kUflow)(b);
}
int overflow(Streambuf *b, int c) {
    return slot<int(THISCALL *)(Streambuf *, int)>(b, kOverflow)(b, c);
}
int sgetc(Streambuf *b) {
    return gavail(b) > 0 ? (unsigned char)*b->getNext : underflow(b);
}
int sbumpc(Streambuf *b) {
    if (gavail(b) <= 0)
        return uflow(b);
    return (unsigned char)*b->getNext++;
}
int snextc(Streambuf *b) {
    return sbumpc(b) == kEof ? kEof : sgetc(b);
}
int sputc(Streambuf *b, char c) {
    if (pavail(b) <= 0)
        return overflow(b, (unsigned char)c);
    *b->putNext++ = c;
    return (unsigned char)c;
}
int sputn(Streambuf *b, const char *s, int n) {
    return slot<int(THISCALL *)(Streambuf *, const char *, int)>(b, kXsputn)(b, s, n);
}
int pubsync(Streambuf *b) {
    return slot<int(THISCALL *)(Streambuf *)>(b, kSync)(b);
}
long offsetOf(const Fpos &p) {
    return p.offset + long(p.position);
}
Fpos position(long offset) {
    return Fpos{offset, 0, 0};
}

THISCALL void *streambufDeleting(Streambuf *self, unsigned flags);
THISCALL int streambufOverflow(Streambuf *, int) {
    return kEof;
}
THISCALL int streambufPbackfail(Streambuf *, int) {
    return kEof;
}
THISCALL int streambufUnderflow(Streambuf *) {
    return kEof;
}
THISCALL Fpos *streambufSeekoff(Streambuf *, Fpos *out, long, int, int) {
    *out = position(-1);
    return out;
}
THISCALL Fpos *streambufSeekpos(Streambuf *, Fpos *out, Fpos, int) {
    *out = position(-1);
    return out;
}
} // namespace

EXPORT THISCALL int streambufShowmanyc(Streambuf *) {
    return 0;
}
EXPORT THISCALL int streambufUflow(Streambuf *self) {
    if (underflow(self) == kEof)
        return kEof;
    return (unsigned char)*self->getNext++;
}
EXPORT THISCALL int streambufXsgetn(Streambuf *self, char *s, int n) {
    int done = 0;
    while (done < n) {
        const int ready = gavail(self);
        if (ready > 0) {
            const int m = ready < n - done ? ready : n - done;
            memcpy(s + done, self->getNext, size_t(m));
            self->getNext += m;
            done += m;
        } else {
            const int c = uflow(self);
            if (c == kEof)
                break;
            s[done++] = char(c);
        }
    }
    return done;
}
EXPORT THISCALL int streambufXsputn(Streambuf *self, const char *s, int n) {
    int done = 0;
    while (done < n) {
        const int room = pavail(self);
        if (room > 0) {
            const int m = room < n - done ? room : n - done;
            memcpy(self->putNext, s + done, size_t(m));
            self->putNext += m;
            done += m;
        } else {
            if (overflow(self, (unsigned char)s[done]) == kEof)
                break;
            ++done;
        }
    }
    return done;
}
EXPORT THISCALL Streambuf *streambufSetbuf(Streambuf *self, char *, int) {
    return self;
}
EXPORT THISCALL int streambufSync(Streambuf *) {
    return 0;
}
EXPORT THISCALL void streambufImbue(Streambuf *, const Locale *) {
}

EXPORT THISCALL void streambufLock(Streambuf *self) {
    mutexLock(&self->mutex);
}
EXPORT THISCALL void streambufUnlock(Streambuf *self) {
    mutexUnlock(&self->mutex);
}
EXPORT THISCALL char *streambufGptr(const Streambuf *self) {
    return self->getNext;
}
EXPORT THISCALL int streambufSgetc(Streambuf *self) {
    return sgetc(self);
}
EXPORT THISCALL int streambufSbumpc(Streambuf *self) {
    return sbumpc(self);
}
EXPORT THISCALL int streambufSnextc(Streambuf *self) {
    return snextc(self);
}
EXPORT THISCALL int streambufSputc(Streambuf *self, unsigned c) {
    return sputc(self, byte(c));
}

namespace {
const void *const streambufVftable[] = {
    (const void *)streambufDeleting,  (const void *)streambufOverflow,  (const void *)streambufPbackfail,
    (const void *)streambufShowmanyc, (const void *)streambufUnderflow, (const void *)streambufUflow,
    (const void *)streambufXsgetn,    (const void *)streambufXsputn,    (const void *)streambufSeekoff,
    (const void *)streambufSeekpos,   (const void *)streambufSetbuf,    (const void *)streambufSync,
    (const void *)streambufImbue};
} // namespace

EXPORT THISCALL Streambuf *streambufConstruct(Streambuf *self) {
    self->vf = streambufVftable;
    mutexConstruct(&self->mutex);
    localeConstruct(&self->locale);
    setp(self, 0, 0);
    setg(self, 0, 0, 0);
    return self;
}
EXPORT THISCALL void streambufDestroy(Streambuf *self) {
    self->vf = streambufVftable;
    localeDestroy(&self->locale);
    mutexDestroy(&self->mutex);
}

namespace {
THISCALL void *streambufDeleting(Streambuf *self, unsigned flags) {
    streambufDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}

// Holds a stream buffer's lock while one of our stream functions uses it,
// as the games' inline sentries do.
struct Held {
    explicit Held(Streambuf *b) : buffer(b) {
        if (buffer)
            streambufLock(buffer);
    }
    ~Held() {
        if (buffer)
            streambufUnlock(buffer);
    }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    Streambuf *buffer;
};
} // namespace

// basic_filebuf.
// 0x5c bytes: a streambuf, then ours up to the FILE (+0x58), which the
// games' inline is_open() reads. It reads and writes the FILE directly,
// keeping no characters of its own, so its get and put areas stay empty.

struct Filebuf {
    Streambuf base;
    int close; // opened by open(), so closed when destroyed
    int unused[6];
    FILE *file; // +0x58
};
static_assert(sizeof(Filebuf) == 0x5c && __builtin_offsetof(Filebuf, file) == 0x58, "filebuf layout");

namespace {
THISCALL int filebufOverflow(Filebuf *self, int c) {
    if (c == kEof)
        return 0;
    return self->file && fputc(c, self->file) != kEof ? c : kEof;
}
THISCALL int filebufPbackfail(Filebuf *self, int c) {
    if (!self->file)
        return kEof;
    if (c == kEof)
        return 0;
    return ungetc(c, self->file) != kEof ? c : kEof;
}
THISCALL int filebufUnderflow(Filebuf *self) {
    if (!self->file)
        return kEof;
    const int c = fgetc(self->file);
    if (c != kEof)
        ungetc(c, self->file);
    return c;
}
THISCALL int filebufUflow(Filebuf *self) {
    return self->file ? fgetc(self->file) : kEof;
}
THISCALL int filebufXsgetn(Filebuf *self, char *s, int n) {
    return self->file && n > 0 ? int(fread(s, 1, size_t(n), self->file)) : 0;
}
THISCALL int filebufXsputn(Filebuf *self, const char *s, int n) {
    return self->file && n > 0 ? int(fwrite(s, 1, size_t(n), self->file)) : 0;
}
THISCALL Fpos *filebufSeekoff(Filebuf *self, Fpos *out, long offset, int way, int) {
    // seekdir's beg, cur and end are fseek's 0, 1 and 2.
    *out = position(self->file && fseek(self->file, offset, way) == 0 ? ftell(self->file) : -1);
    return out;
}
THISCALL Fpos *filebufSeekpos(Filebuf *self, Fpos *out, Fpos at, int) {
    *out = position(self->file && fseek(self->file, offsetOf(at), 0) == 0 ? ftell(self->file) : -1);
    return out;
}
THISCALL Streambuf *filebufSetbuf(Filebuf *self, char *, int) {
    return self->file ? &self->base : 0;
}
THISCALL int filebufSync(Filebuf *self) {
    return self->file && fflush(self->file) != 0 ? -1 : 0;
}
THISCALL void *filebufDeleting(Filebuf *self, unsigned flags);

const void *const filebufVftable[] = {
    (const void *)filebufDeleting,    (const void *)filebufOverflow,  (const void *)filebufPbackfail,
    (const void *)streambufShowmanyc, (const void *)filebufUnderflow, (const void *)filebufUflow,
    (const void *)filebufXsgetn,      (const void *)filebufXsputn,    (const void *)filebufSeekoff,
    (const void *)filebufSeekpos,     (const void *)filebufSetbuf,    (const void *)filebufSync,
    (const void *)streambufImbue};

void filebufConstruct(Filebuf *self, FILE *file) {
    streambufConstruct(&self->base);
    self->base.vf = filebufVftable;
    self->close = 0;
    self->file = file;
}
// Opens as fopen's modes say for the open mode; false where there's none.
bool filebufOpen(Filebuf *self, const char *name, int mode) {
    if (self->file)
        return false;
    const char *how;
    switch (mode & ~(kAte | kBinary)) {
    case kIn:
        how = "r";
        break;
    case kOut:
    case kOut | kTrunc:
        how = "w";
        break;
    case kOut | kApp:
        how = "a";
        break;
    case kIn | kOut:
        how = "r+";
        break;
    case kIn | kOut | kTrunc:
        how = "w+";
        break;
    case kIn | kOut | kApp:
        how = "a+";
        break;
    default:
        return false;
    }
    char text[4];
    size_t n = strlen(how);
    memcpy(text, how, n);
    if (mode & kBinary)
        text[n++] = 'b';
    text[n] = 0;
    FILE *file = fopen(name, text);
    if (!file)
        return false;
    if ((mode & kAte) && fseek(file, 0, 2) != 0) {
        fclose(file);
        return false;
    }
    self->file = file;
    self->close = 1;
    return true;
}
void filebufDestroy(Filebuf *self) {
    self->base.vf = filebufVftable;
    if (self->close && self->file)
        fclose(self->file);
    self->file = 0;
    streambufDestroy(&self->base);
}
THISCALL void *filebufDeleting(Filebuf *self, unsigned flags) {
    filebufDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}
} // namespace

// strstreambuf.
// 0x54 bytes: a streambuf, then ours. The games build them inline, with
// vftables of their own, and call _Init; so the functions here can't count
// on our vftable.

struct Strstreambuf {
    Streambuf base;
    int mode;      // +0x3c
    int growBy;    // +0x40
    char *highest; // +0x44: the furthest anything was written
    int unused[3];
};
static_assert(sizeof(Strstreambuf) == 0x54, "strstreambuf layout");

namespace {
enum { kAllocated = 1, kConstant = 2, kDynamic = 4, kFrozenBuffer = 8 };
constexpr int kMinGrowth = 32;
void noteHighest(Strstreambuf *self) {
    if (self->base.putNext && self->highest < self->base.putNext)
        self->highest = self->base.putNext;
}
// Moves the put area to `to` characters from the start.
void seekPut(Streambuf *b, char *start, long to) {
    b->putNext = start + to;
}
} // namespace

// _Init(n, get, put, mode): over n characters at `get` (n 0: up to its
// terminator; below 0: without end), writing from `put` if that's given;
// with no `get`, over memory it allocates as it's written.
EXPORT THISCALL void strstreambufInit(Strstreambuf *self, int n, char *get, char *put, int mode) {
    self->mode = mode;
    self->highest = 0;
    Streambuf *b = &self->base;
    if (!get) {
        self->growBy = kMinGrowth;
        self->mode |= kDynamic;
        return;
    }
    self->growBy = 0;
    const size_t size = n > 0 ? size_t(n) : n == 0 ? strlen(get) : 0x7fffffff;
    char *end = get + size;
    self->highest = end;
    if (!put) {
        setg(b, get, get, end);
    } else {
        if (put < get)
            put = get;
        else if (put > end)
            put = end;
        setp(b, put, end);
        setg(b, get, get, put);
    }
}
EXPORT THISCALL int strstreambufOverflow(Strstreambuf *self, int c) {
    Streambuf *b = &self->base;
    if (c == kEof)
        return 0;
    if (pavail(b) > 0) {
        *b->putNext++ = char(c);
        return (unsigned char)c;
    }
    if (!(self->mode & kDynamic) || (self->mode & (kConstant | kFrozenBuffer)))
        return kEof;
    // Grows the memory by half again (at least the growth asked for).
    char *old = b->getStart;
    const int used = b->putNext ? int(b->putEnd - old) : 0;
    int more = used / 2;
    if (more < self->growBy)
        more = self->growBy;
    if (more < kMinGrowth)
        more = kMinGrowth;
    char *memory = (char *)operator new(size_t(used + more));
    if (used)
        memcpy(memory, old, size_t(used));
    if (!used) {
        self->highest = memory;
        setp(b, memory, memory + more);
        setg(b, memory, memory, memory);
    } else {
        self->highest = memory + (self->highest - old);
        const long written = long(b->putNext - old);
        const long read = long(b->getNext - old);
        setp(b, memory + (b->putStart - old), memory + used + more);
        seekPut(b, memory, written);
        setg(b, memory, memory + read, memory + written);
    }
    if (old && (self->mode & kAllocated))
        operator delete(old);
    self->mode |= kAllocated;
    *b->putNext++ = char(c);
    return (unsigned char)c;
}
EXPORT THISCALL int strstreambufPbackfail(Strstreambuf *self, int c) {
    Streambuf *b = &self->base;
    if (!b->getNext || b->getNext <= b->getStart)
        return kEof;
    if (c != kEof && byte(unsigned(c)) != b->getNext[-1] && (self->mode & kConstant))
        return kEof;
    --b->getNext;
    if (c == kEof)
        return 0;
    *b->getNext = char(c);
    return c;
}
EXPORT THISCALL int strstreambufUnderflow(Strstreambuf *self) {
    Streambuf *b = &self->base;
    if (!b->getNext)
        return kEof;
    if (gavail(b) > 0)
        return (unsigned char)*b->getNext;
    noteHighest(self);
    if (self->highest <= b->getNext)
        return kEof;
    b->getEnd = self->highest;
    return (unsigned char)*b->getNext;
}
EXPORT THISCALL Fpos *strstreambufSeekoff(Strstreambuf *self, Fpos *out, long offset, int way, int which) {
    Streambuf *b = &self->base;
    noteHighest(self);
    *out = position(-1);
    char *start = b->getStart;
    if (!start)
        return out;
    long base;
    switch (way) {
    case 0:
        base = 0;
        break;
    case 1:
        if ((which & kIn) && b->getNext)
            base = long(b->getNext - start);
        else if ((which & kOut) && b->putNext)
            base = long(b->putNext - start);
        else
            return out;
        break;
    case 2:
        base = long(self->highest - start);
        break;
    default:
        return out;
    }
    const long to = base + offset;
    if (to < 0 || to > long(self->highest - start))
        return out;
    if ((which & kIn) && b->getNext)
        setg(b, start, start + to, self->highest);
    if ((which & kOut) && b->putNext)
        seekPut(b, start, to);
    *out = position(to);
    return out;
}
EXPORT THISCALL Fpos *strstreambufSeekpos(Strstreambuf *self, Fpos *out, Fpos at, int which) {
    return strstreambufSeekoff(self, out, offsetOf(at), 0, which);
}
EXPORT THISCALL void strstreambufFreeze(Strstreambuf *self, unsigned freeze) {
    if (flag(freeze) && (self->mode & kDynamic))
        self->mode |= kFrozenBuffer;
    else if (!flag(freeze))
        self->mode &= ~kFrozenBuffer;
}
EXPORT THISCALL void strstreambufDestroy(Strstreambuf *self) {
    if ((self->mode & kAllocated) && !(self->mode & kFrozenBuffer))
        operator delete(self->base.getStart);
    self->mode = 0;
    streambufDestroy(&self->base);
}

// basic_stringbuf.
// 0x48 bytes: a streambuf, then ours: its open mode and the furthest
// anything was written. Its characters are on the heap, growing as they're
// written.

struct Stringbuf {
    Streambuf base;
    int mode;      // +0x3c
    char *highest; // +0x40
    int unused;
};
static_assert(sizeof(Stringbuf) == 0x48, "stringbuf layout");

namespace {
void stringbufNoteHighest(Stringbuf *self) {
    if (self->base.putNext && self->highest < self->base.putNext)
        self->highest = self->base.putNext;
}
THISCALL int stringbufOverflow(Stringbuf *self, int c) {
    Streambuf *b = &self->base;
    if (c == kEof)
        return 0;
    if (!(self->mode & kOut))
        return kEof;
    if (pavail(b) <= 0) {
        stringbufNoteHighest(self);
        char *old = b->getStart;
        const int used = old ? int(b->putEnd - old) : 0;
        const int size = used + (used / 2 > kMinGrowth ? used / 2 : kMinGrowth);
        char *memory = (char *)operator new(size_t(size));
        if (used)
            memcpy(memory, old, size_t(used));
        const long written = old ? long(b->putNext - old) : 0;
        const long read = old && b->getNext ? long(b->getNext - old) : 0;
        const long high = old ? long(self->highest - old) : 0;
        operator delete(old);
        setp(b, memory, memory + size);
        b->putNext = memory + written;
        self->highest = memory + high;
        if (self->mode & kIn)
            setg(b, memory, memory + read, memory + high);
        else
            setg(b, memory, 0, 0);
    }
    *b->putNext++ = char(c);
    return (unsigned char)c;
}
THISCALL int stringbufPbackfail(Stringbuf *self, int c) {
    Streambuf *b = &self->base;
    if (!b->getNext || b->getNext <= b->getStart)
        return kEof;
    if (c != kEof && byte(unsigned(c)) != b->getNext[-1] && !(self->mode & kOut))
        return kEof;
    --b->getNext;
    if (c == kEof)
        return 0;
    *b->getNext = char(c);
    return c;
}
THISCALL int stringbufUnderflow(Stringbuf *self) {
    Streambuf *b = &self->base;
    if (!(self->mode & kIn) || !b->getNext)
        return kEof;
    if (gavail(b) > 0)
        return (unsigned char)*b->getNext;
    stringbufNoteHighest(self);
    if (self->highest <= b->getNext)
        return kEof;
    b->getEnd = self->highest;
    return (unsigned char)*b->getNext;
}
THISCALL Fpos *stringbufSeekoff(Stringbuf *self, Fpos *out, long offset, int way, int which) {
    Streambuf *b = &self->base;
    stringbufNoteHighest(self);
    *out = position(-1);
    char *start = b->getStart;
    const long high = start ? long(self->highest - start) : 0;
    long base;
    switch (way) {
    case 0:
        base = 0;
        break;
    case 1:
        if ((which & kIn) && !(which & kOut) && b->getNext)
            base = long(b->getNext - start);
        else if ((which & kOut) && !(which & kIn) && b->putNext)
            base = long(b->putNext - start);
        else
            return out;
        break;
    case 2:
        base = high;
        break;
    default:
        return out;
    }
    const long to = base + offset;
    if (to < 0 || to > high || (to > 0 && !start))
        return out;
    if ((which & kIn) && b->getNext)
        setg(b, start, start + to, self->highest);
    if ((which & kOut) && b->putNext)
        b->putNext = start + to;
    *out = position(to);
    return out;
}
THISCALL Fpos *stringbufSeekpos(Stringbuf *self, Fpos *out, Fpos at, int which) {
    return stringbufSeekoff(self, out, offsetOf(at), 0, which);
}
void stringbufDestroy(Stringbuf *self) {
    operator delete(self->base.getStart);
    self->base.getStart = 0;
    streambufDestroy(&self->base);
}
THISCALL void *stringbufDeleting(Stringbuf *self, unsigned flags) {
    stringbufDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}

const void *const stringbufVftable[] = {
    (const void *)stringbufDeleting,  (const void *)stringbufOverflow,  (const void *)stringbufPbackfail,
    (const void *)streambufShowmanyc, (const void *)stringbufUnderflow, (const void *)streambufUflow,
    (const void *)streambufXsgetn,    (const void *)streambufXsputn,    (const void *)stringbufSeekoff,
    (const void *)stringbufSeekpos,   (const void *)streambufSetbuf,    (const void *)streambufSync,
    (const void *)streambufImbue};

// Over a copy of n characters: read from the start, and written from the
// start, or after them with app or ate.
void stringbufConstruct(Stringbuf *self, const char *s, size_t n, int mode) {
    streambufConstruct(&self->base);
    self->base.vf = stringbufVftable;
    self->mode = mode;
    self->highest = 0;
    if (n == 0)
        return;
    Streambuf *b = &self->base;
    char *memory = (char *)operator new(n);
    memcpy(memory, s, n);
    self->highest = memory + n;
    if (mode & kIn)
        setg(b, memory, memory, memory + n);
    else
        setg(b, memory, 0, 0);
    if (mode & kOut) {
        setp(b, memory, memory + n);
        if (mode & (kApp | kAte))
            b->putNext = memory + n;
    }
}
// str(): the characters written, or read if it's only read.
void stringbufString(const Stringbuf *self, String *out) {
    makeEmpty(out);
    const Streambuf *b = &self->base;
    char *end = self->highest;
    if (b->putNext && b->putNext > end)
        end = b->putNext;
    if (!(self->mode & kOut) && b->getEnd > end)
        end = b->getEnd;
    if (b->getStart && end > b->getStart)
        stringAssign(out, b->getStart, size_t(end - b->getStart));
}
} // namespace

// Streams.
// Each stream is a virtual base basic_ios after what's its own, reached by
// the offset in the table its first word points to (its vbtable's second
// entry). istream's own part is that pointer and the count of characters
// last read (8 bytes), ostream's the pointer alone, iostream's an istream
// then an ostream (0xc). The stream classes add their buffers after those:
// ifstream's filebuf at +8 (the ios at +0x64), ofstream's at +4 (+0x60),
// istringstream's stringbuf at +8 (+0x50), ostringstream's at +4 (+0x4c),
// stringstream's at +0xc (+0x54); the games' own istrstream and strstream
// have their strstreambufs at +8 and +0xc (+0x5c, +0x60). Constructors take
// a last, hidden argument: whether to make the virtual base (only the most
// derived class does). The vftable entries and the classes' destructors
// are called with `this` at the ios, as the class alone would have it; the
// `vbase destructor' with the object.

struct Istream {
    const int *vbtable;
    int count;
};
struct Ostream {
    const int *vbtable;
};

namespace {
inline Ios *iosOf(const void *stream) {
    return (Ios *)((char *)stream + (*(const int *const *)stream)[1]);
}
inline bool good(const Ios *ios) {
    return ios->base.state == kGood;
}

constexpr int kIstreamIos = 8;
constexpr int kIostreamIos = 0xc;
constexpr int kIfstreamIos = 8 + 0x5c;
constexpr int kOfstreamIos = 4 + 0x5c;
constexpr int kIstringstreamIos = 8 + 0x48;
constexpr int kOstringstreamIos = 4 + 0x48;
constexpr int kStringstreamIos = 0xc + 0x48;

const int istreamVbtable[2] = {0, kIstreamIos};
const int iostreamVbtable[2] = {0, kIostreamIos};
const int iostreamOstreamVbtable[2] = {0, kIostreamIos - 8};
const int ifstreamVbtable[2] = {0, kIfstreamIos};
const int ofstreamVbtable[2] = {0, kOfstreamIos};
const int istringstreamVbtable[2] = {0, kIstringstreamIos};
const int ostringstreamVbtable[2] = {0, kOstringstreamIos};
const int stringstreamVbtable[2] = {0, kStringstreamIos};
const int stringstreamOstreamVbtable[2] = {0, kStringstreamIos - 8};

// The deleting destructor behind the ios's vftable entry.
template<int Offset, void (*Destroy)(Ios *)>
THISCALL void *streamDeleting(Ios *ios, unsigned flags) {
    Destroy(ios);
    iosDestroy(ios);
    char *whole = (char *)ios - Offset;
    if (flags & 1)
        operator delete(whole);
    return whole;
}
void destroyPlain(Ios *) {
}
template<class Buffer, void (*DestroyBuffer)(Buffer *)>
void destroyBuffered(Ios *ios) {
    DestroyBuffer((Buffer *)((char *)ios - sizeof(Buffer)));
}

const void *const istreamVftable[] = {(const void *)streamDeleting<kIstreamIos, destroyPlain>};
const void *const iostreamVftable[] = {(const void *)streamDeleting<kIostreamIos, destroyPlain>};
const void *const ifstreamVftable[] = {
    (const void *)streamDeleting<kIfstreamIos, destroyBuffered<Filebuf, filebufDestroy>>};
const void *const ofstreamVftable[] = {
    (const void *)streamDeleting<kOfstreamIos, destroyBuffered<Filebuf, filebufDestroy>>};
const void *const istringstreamVftable[] = {
    (const void *)streamDeleting<kIstringstreamIos, destroyBuffered<Stringbuf, stringbufDestroy>>};
const void *const ostringstreamVftable[] = {
    (const void *)streamDeleting<kOstringstreamIos, destroyBuffered<Stringbuf, stringbufDestroy>>};
const void *const stringstreamVftable[] = {
    (const void *)streamDeleting<kStringstreamIos, destroyBuffered<Stringbuf, stringbufDestroy>>};

// Makes the virtual base where this is the most derived class.
void makeBase(void *self, const int *vbtable, int build) {
    if (build) {
        *(const int **)self = vbtable;
        iosConstruct(iosOf(self));
    }
}
} // namespace

EXPORT THISCALL Ios *iosConstructExported(Ios *self) {
    return iosConstruct(self);
}

// istream(buffer, isStandard, second): both flags are false where the games
// call it; a true second one isn't supported.
EXPORT THISCALL Istream *istreamConstruct(Istream *self, Streambuf *buffer, unsigned, unsigned second, int build) {
    if (flag(second))
        fail("istream's constructor with its second flag set isn't supported");
    makeBase(self, istreamVbtable, build);
    Ios *ios = iosOf(self);
    ios->base.vf = istreamVftable;
    self->count = 0;
    iosInit(ios, buffer);
    return self;
}
EXPORT THISCALL Istream *iostreamConstruct(Istream *self, Streambuf *buffer, int build) {
    Ostream *out = (Ostream *)((char *)self + 8);
    if (build) {
        self->vbtable = iostreamVbtable;
        out->vbtable = iostreamOstreamVbtable;
        iosConstruct(iosOf(self));
    }
    Ios *ios = iosOf(self);
    ios->base.vf = iostreamVftable;
    self->count = 0;
    iosInit(ios, buffer);
    return self;
}

// The games call these from their constructors' unwinding only, with
// `this` where the class alone would have its ios, which needn't be where
// this object's is; so they touch nothing. basic_ios's destructor follows.
EXPORT THISCALL void istreamDestroy(void *) {
}
EXPORT THISCALL void iostreamDestroy(void *) {
}

// ostream.

namespace {
void flush(Ostream *os) {
    Ios *ios = iosOf(os);
    if (ios->buffer && pubsync(ios->buffer) == -1)
        iosSetstate(ios, kBadBit, 0);
}
bool prefix(Ostream *os) { // the sentry: flushes the tied stream first
    Ios *ios = iosOf(os);
    if (good(ios) && ios->tie)
        flush((Ostream *)ios->tie);
    return good(ios);
}
void suffix(Ostream *os) {
    if (iosOf(os)->base.flags & kUnitbuf)
        flush(os);
}
// Writes n characters padded to the width, then resets the width.
Ostream *putField(Ostream *os, const char *s, size_t n) {
    Ios *ios = iosOf(os);
    Held held(ios->buffer);
    if (!prefix(os))
        return os;
    int state = kGood;
    const size_t width = ios->base.width > 0 ? size_t(ios->base.width) : 0;
    size_t pad = width > n ? width - n : 0;
    const bool left = (ios->base.flags & kAdjustfield) == kLeft;
    for (; !left && pad > 0; --pad)
        if (sputc(ios->buffer, ios->fill) == kEof)
            state |= kBadBit;
    if (state == kGood && sputn(ios->buffer, s, int(n)) != int(n))
        state |= kBadBit;
    for (; state == kGood && pad > 0; --pad)
        if (sputc(ios->buffer, ios->fill) == kEof)
            state |= kBadBit;
    ios->base.width = 0;
    if (state)
        iosSetstate(ios, state, 0);
    suffix(os);
    return os;
}
Ostream *putInteger(Ostream *os, long value, bool isUnsigned) {
    const int flags = iosOf(os)->base.flags;
    char format[8], *f = format;
    *f++ = '%';
    const int base = flags & kBasefield;
    if (flags & kShowpos && !isUnsigned && base != kOct && base != kHex)
        *f++ = '+';
    if (flags & kShowbase && (base == kOct || base == kHex))
        *f++ = '#';
    *f++ = 'l';
    *f++ = base == kOct ? 'o' : base == kHex ? (flags & kUppercase ? 'X' : 'x') : isUnsigned ? 'u' : 'd';
    *f = 0;
    char text[40];
    const int n = sprintf(text, format, value);
    return putField(os, text, size_t(n));
}
Ostream *putReal(Ostream *os, double value) {
    const IosBase &b = iosOf(os)->base;
    const int floatfield = b.flags & kFloatfield;
    int precision = b.precision;
    if (precision <= 0 && floatfield != kFixed)
        precision = 6;
    char format[12], *f = format;
    *f++ = '%';
    if (b.flags & kShowpos)
        *f++ = '+';
    if (b.flags & kShowpoint)
        *f++ = '#';
    *f++ = '.';
    *f++ = '*';
    const bool upper = (b.flags & kUppercase) != 0;
    *f++ = floatfield == kFixed ? 'f' : floatfield == kScientific ? (upper ? 'E' : 'e') : (upper ? 'G' : 'g');
    *f = 0;
    char text[400];
    const int n = sprintf(text, format, precision > 100 ? 100 : precision, value);
    return putField(os, text, size_t(n));
}
} // namespace

EXPORT THISCALL Ostream *ostreamPutInt(Ostream *self, int value) {
    return putInteger(self, value, false);
}
EXPORT THISCALL Ostream *ostreamPutUnsigned(Ostream *self, unsigned value) {
    return putInteger(self, long(value), true);
}
EXPORT THISCALL Ostream *ostreamPutFloat(Ostream *self, float value) {
    return putReal(self, double(value));
}
EXPORT THISCALL Ostream *ostreamPutDouble(Ostream *self, double value) {
    return putReal(self, value);
}
// bool as 1 or 0: the games set no boolalpha.
EXPORT THISCALL Ostream *ostreamPutBool(Ostream *self, unsigned value) {
    return putInteger(self, flag(value) ? 1 : 0, false);
}
EXPORT THISCALL Ostream *ostreamPutManipulator(Ostream *self, Ostream *(*fn)(Ostream *)) {
    return fn(self);
}
EXPORT THISCALL Ostream *ostreamPutIosManipulator(Ostream *self, IosBase *(*fn)(IosBase *)) {
    fn(&iosOf(self)->base);
    return self;
}
EXPORT THISCALL Ostream *ostreamFlush(Ostream *self) {
    Held held(iosOf(self)->buffer);
    flush(self);
    return self;
}
EXPORT THISCALL void ostreamOsfx(Ostream *self) {
    suffix(self);
}
EXPORT Ostream *ostreamPutChar(Ostream *os, unsigned c) {
    const char ch = byte(c);
    return putField(os, &ch, 1);
}
EXPORT Ostream *ostreamPutChars(Ostream *os, const char *s) {
    return putField(os, s, strlen(s));
}
EXPORT Ostream *ostreamEndl(Ostream *os) {
    Ios *ios = iosOf(os);
    Held held(ios->buffer);
    if (prefix(os)) {
        if (sputc(ios->buffer, '\n') == kEof)
            iosSetstate(ios, kBadBit, 0);
        suffix(os);
    }
    flush(os);
    return os;
}
EXPORT Ostream *ostreamEnds(Ostream *os) {
    Ios *ios = iosOf(os);
    Held held(ios->buffer);
    if (prefix(os) && sputc(ios->buffer, 0) == kEof)
        iosSetstate(ios, kBadBit, 0);
    return os;
}

// istream.

namespace {
// The sentry's work: flushes the tied stream and, unless told not to,
// skips white space.
bool prefix(Istream *is, bool noskip) {
    Ios *ios = iosOf(is);
    if (good(ios)) {
        if (ios->tie)
            flush((Ostream *)ios->tie);
        if (!noskip && (ios->base.flags & kSkipws)) {
            int c = sgetc(ios->buffer);
            while (c != kEof && isSpace(c))
                c = snextc(ios->buffer);
            if (c == kEof)
                iosSetstate(ios, kEofBit, 0);
        }
        if (good(ios))
            return true;
    }
    iosSetstate(ios, kFailBit, 0);
    return false;
}

inline bool isDigitIn(int c, int base) {
    if (c >= '0' && c <= '9')
        return c - '0' < base;
    if (base == 16)
        return (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    return false;
}
// Reads the characters of a number into text, as far as they make one:
// a sign and digits in the base the flags give (or the base its prefix
// gives, with none set); for a real number, a point, more digits and an
// exponent. Returns its base, 0 if no digit was read.
int readNumber(Istream *is, char *text, int room, bool real) {
    Ios *ios = iosOf(is);
    Streambuf *b = ios->buffer;
    int n = 0;
    auto take = [&](int c) {
        if (n < room - 1)
            text[n++] = char(c);
        return snextc(b);
    };
    const int field = ios->base.flags & kBasefield;
    int base = real || field == kDec ? 10 : field == kHex ? 16 : field == kOct ? 8 : 0;
    bool digits = false;
    int c = sgetc(b);
    if (c == '+' || c == '-')
        c = take(c);
    if (base == 0 || base == 16) {
        if (c == '0') {
            digits = true;
            c = take(c);
            if (c == 'x' || c == 'X') {
                digits = false;
                base = 16;
                c = take(c);
            } else if (base == 0) {
                base = 8;
            }
        } else if (base == 0) {
            base = 10;
        }
    }
    for (; c != kEof && isDigitIn(c, base); digits = true)
        c = take(c);
    if (real) {
        if (c == '.') {
            c = take(c);
            for (; c != kEof && isDigitIn(c, 10); digits = true)
                c = take(c);
        }
        if (digits && (c == 'e' || c == 'E')) {
            c = take(c);
            if (c == '+' || c == '-')
                c = take(c);
            while (c != kEof && isDigitIn(c, 10))
                c = take(c);
        }
    }
    text[n] = 0;
    if (c == kEof)
        iosSetstate(ios, kEofBit, 0);
    return digits ? base : 0;
}
// Reads a whole number in [low, high] (as unsigned if `isUnsigned`, where
// a minus sign counts back from the top, as strtoul does).
bool readInteger(Istream *is, long long low, long long high, bool isUnsigned, unsigned long &out) {
    Ios *ios = iosOf(is);
    Held held(ios->buffer);
    if (!prefix(is, false))
        return false;
    char text[64];
    const int base = readNumber(is, text, int(sizeof text), false);
    bool ok = base != 0;
    if (ok) {
        char *end = 0;
        if (isUnsigned) {
            const unsigned long v = strtoul(text, &end, base);
            ok = (long long)v <= high;
            out = v;
        } else {
            const long v = strtol(text, &end, base);
            ok = v >= low && v <= high;
            out = (unsigned long)v;
        }
        ok = ok && end && *end == 0;
    }
    if (!ok)
        iosSetstate(ios, kFailBit, 0);
    return ok;
}
} // namespace

EXPORT THISCALL bool istreamIpfx(Istream *self, unsigned noskip) {
    return prefix(self, flag(noskip));
}
EXPORT THISCALL Istream *istreamGetInt(Istream *self, int *value) {
    unsigned long v;
    if (readInteger(self, -0x7fffffffll - 1, 0x7fffffff, false, v))
        *value = int(v);
    return self;
}
EXPORT THISCALL Istream *istreamGetUnsigned(Istream *self, unsigned *value) {
    unsigned long v;
    if (readInteger(self, 0, 0xffffffffll, true, v))
        *value = unsigned(v);
    return self;
}
EXPORT THISCALL Istream *istreamGetUnsignedShort(Istream *self, unsigned short *value) {
    unsigned long v;
    if (readInteger(self, -0xffff, 0xffff, false, v))
        *value = (unsigned short)v;
    return self;
}
// bool as a number, 0 or 1: the games set no boolalpha.
EXPORT THISCALL Istream *istreamGetBool(Istream *self, bool *value) {
    unsigned long v;
    if (readInteger(self, 0, 1, false, v))
        *value = v != 0;
    return self;
}
EXPORT THISCALL Istream *istreamGetFloat(Istream *self, float *value) {
    Ios *ios = iosOf(self);
    Held held(ios->buffer);
    if (!prefix(self, false))
        return self;
    char text[128];
    bool ok = readNumber(self, text, int(sizeof text), true) != 0;
    if (ok) {
        char *end = 0;
        const double v = strtod(text, &end);
        ok = end && *end == 0;
        if (ok)
            *value = float(v);
    }
    if (!ok)
        iosSetstate(ios, kFailBit, 0);
    return self;
}
EXPORT Istream *istreamGetByte(Istream *is, unsigned char *value) {
    Ios *ios = iosOf(is);
    Held held(ios->buffer);
    if (prefix(is, false)) {
        const int c = sbumpc(ios->buffer);
        if (c == kEof)
            iosSetstate(ios, kEofBit | kFailBit, 0);
        else
            *value = (unsigned char)c;
    }
    return is;
}
// getline(s, n): up to the end of the line, which is read but not kept.
EXPORT THISCALL Istream *istreamGetline(Istream *self, char *s, int n) {
    self->count = 0;
    Ios *ios = iosOf(self);
    Held held(ios->buffer);
    int state = kGood;
    if (n > 0 && prefix(self, true)) {
        char *out = s;
        for (int c = sgetc(ios->buffer);; c = snextc(ios->buffer)) {
            if (c == kEof) {
                state |= kEofBit;
                break;
            }
            if (c == '\n') {
                ++self->count;
                sbumpc(ios->buffer);
                break;
            }
            if (out - s >= n - 1) {
                state |= kFailBit;
                break;
            }
            *out++ = char(c);
            ++self->count;
        }
        *out = 0;
    } else if (n > 0) {
        *s = 0;
    }
    if (self->count == 0)
        state |= kFailBit;
    if (state)
        iosSetstate(ios, state, 0);
    return self;
}
// ignore(n, delimiter): skips n characters, or to the delimiter and it.
EXPORT THISCALL Istream *istreamIgnore(Istream *self, int n, int delimiter) {
    self->count = 0;
    Ios *ios = iosOf(self);
    Held held(ios->buffer);
    if (n > 0 && prefix(self, true)) {
        const bool endless = n == 0x7fffffff;
        while (endless || self->count < n) {
            const int c = sbumpc(ios->buffer);
            if (c == kEof) {
                iosSetstate(ios, kEofBit, 0);
                break;
            }
            ++self->count;
            if (c == delimiter)
                break;
        }
    }
    return self;
}

// File streams.

EXPORT THISCALL Istream *ifstreamConstruct(Istream *self, const char *name, int mode, int, int build) {
    Filebuf *buffer = (Filebuf *)((char *)self + 8);
    makeBase(self, ifstreamVbtable, build);
    istreamConstruct(self, &buffer->base, 0, 0, 0);
    filebufConstruct(buffer, 0);
    Ios *ios = iosOf(self);
    ios->base.vf = ifstreamVftable;
    if (!filebufOpen(buffer, name, mode | kIn))
        iosSetstate(ios, kFailBit, 0);
    return self;
}
EXPORT THISCALL void ifstreamVbaseDestroy(Istream *self) {
    Ios *ios = (Ios *)((char *)self + kIfstreamIos);
    filebufDestroy((Filebuf *)((char *)self + 8));
    iosDestroy(ios);
}
EXPORT THISCALL Ostream *ofstreamConstruct(Ostream *self, const char *name, int mode, int, int build) {
    Filebuf *buffer = (Filebuf *)((char *)self + 4);
    makeBase(self, ofstreamVbtable, build);
    Ios *ios = iosOf(self);
    iosInit(ios, &buffer->base);
    filebufConstruct(buffer, 0);
    ios->base.vf = ofstreamVftable;
    if (!filebufOpen(buffer, name, mode | kOut))
        iosSetstate(ios, kFailBit, 0);
    return self;
}
EXPORT THISCALL void ofstreamVbaseDestroy(Ostream *self) {
    Ios *ios = (Ios *)((char *)self + kOfstreamIos);
    filebufDestroy((Filebuf *)((char *)self + 4));
    iosDestroy(ios);
}

// String streams.

EXPORT THISCALL Istream *istringstreamConstruct(Istream *self, const String *s, int mode, int build) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 8);
    makeBase(self, istringstreamVbtable, build);
    istreamConstruct(self, &buffer->base, 0, 0, 0);
    stringbufConstruct(buffer, chars(s), s->len, mode | kIn);
    iosOf(self)->base.vf = istringstreamVftable;
    return self;
}
EXPORT THISCALL void istringstreamVbaseDestroy(Istream *self) {
    stringbufDestroy((Stringbuf *)((char *)self + 8));
    iosDestroy((Ios *)((char *)self + kIstringstreamIos));
}
EXPORT THISCALL Ostream *ostringstreamConstruct(Ostream *self, int mode, int build) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 4);
    makeBase(self, ostringstreamVbtable, build);
    Ios *ios = iosOf(self);
    iosInit(ios, &buffer->base);
    stringbufConstruct(buffer, 0, 0, mode | kOut);
    ios->base.vf = ostringstreamVftable;
    return self;
}
EXPORT THISCALL String *ostringstreamStr(const Ostream *self, String *out) {
    stringbufString((const Stringbuf *)((const char *)self + 4), out);
    return out;
}
EXPORT THISCALL void ostringstreamVbaseDestroy(Ostream *self) {
    stringbufDestroy((Stringbuf *)((char *)self + 4));
    iosDestroy((Ios *)((char *)self + kOstringstreamIos));
}
EXPORT THISCALL Istream *stringstreamConstruct(Istream *self, int mode, int build) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 0xc);
    if (build) {
        self->vbtable = stringstreamVbtable;
        ((Ostream *)((char *)self + 8))->vbtable = stringstreamOstreamVbtable;
        iosConstruct(iosOf(self));
    }
    iostreamConstruct(self, &buffer->base, 0);
    stringbufConstruct(buffer, 0, 0, mode);
    iosOf(self)->base.vf = stringstreamVftable;
    return self;
}
EXPORT THISCALL String *stringstreamStr(const Istream *self, String *out) {
    stringbufString((const Stringbuf *)((const char *)self + 0xc), out);
    return out;
}
EXPORT THISCALL void stringstreamVbaseDestroy(Istream *self) {
    stringbufDestroy((Stringbuf *)((char *)self + 0xc));
    iosDestroy((Ios *)((char *)self + kStringstreamIos));
}

// The games' istrstream and strstream, built inline: their destructors,
// with the strstreambuf just before the ios.
EXPORT THISCALL void istrstreamDestroy(Ios *ios) {
    strstreambufDestroy((Strstreambuf *)((char *)ios - sizeof(Strstreambuf)));
}
EXPORT THISCALL void strstreamDestroy(Ios *ios) {
    strstreambufDestroy((Strstreambuf *)((char *)ios - sizeof(Strstreambuf)));
}

extern "C" int STDCALL _DllMainCRTStartup(void *, unsigned reason, void *) {
    if (reason == 1) { // DLL_PROCESS_ATTACH
        buildTable();
        for (CriticalSection &lock : gLocks)
            InitializeCriticalSection(&lock);
    }
    return 1;
}
