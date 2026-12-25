// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Reluva's MSVCP71.dll: the parts of Visual C++ .NET 2003's C++ library
// that the games we run import: string, the skeleton of locales, and the
// stream classes over FILEs, strings and memory. It's built as a real
// 32-bit DLL (build_msvcp71.sh) and loaded into the emulated process in
// place of Microsoft's, because the games' own code builds some of these
// classes inline, derives from them and reads their fields, so they must be
// laid out as that library's were.
//
// How it was written: each function does what the C++ standard (ISO/IEC
// 14882:2003) says it does. Each class's size, and the places of the fields
// the games' code touches, were measured from that code (Star Trek:
// Legacy's program and network library): the offsets it reads and writes,
// what its inline constructors set up, the order of the vftables it builds.
// They're listed, with the address of each, in docs/common/x86/msvcp71.md.
// The rest of each class is ours. The exported names are the ones the games
// import, mapped to these functions by msvcp71.def. No part of Microsoft's
// library was looked at or used.
//
// Built freestanding: no headers, and no library but MSVCR71, which it
// imports (Reluva's MSVCR71 stands in for that).

typedef unsigned int size_t;

#define THISCALL __attribute__((thiscall))
#define EXPORT extern "C"

// What it imports from MSVCR71.dll.

struct FILE;
extern "C" {
__declspec(dllimport) void free(void *);
__declspec(dllimport) void *memcpy(void *, const void *, size_t);
__declspec(dllimport) void *memmove(void *, const void *, size_t);
__declspec(dllimport) void *memset(void *, int, size_t);
__declspec(dllimport) int memcmp(const void *, const void *, size_t);
__declspec(dllimport) size_t strlen(const char *);
__declspec(dllimport) int sprintf(char *, const char *, ...);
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
}
// The compiler's mark that floating point is used, which the C runtime
// would define.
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
// The emulated process's threads take turns on one processor and none is
// known to share a stream or a locale with another, so the locks lock
// nothing. A _Mutex is a word, inside each stream buffer (+4), which the
// games' inline sentries lock themselves.

struct Mutex {
    int unused;
};
struct Lockit {
    int kind;
};

EXPORT THISCALL Lockit *lockitConstruct(Lockit *self, int kind) {
    self->kind = kind;
    return self;
}
EXPORT THISCALL void lockitDestroy(Lockit *) {
}
EXPORT THISCALL void mutexLock(Mutex *) {
}
EXPORT THISCALL void mutexUnlock(Mutex *) {
}

// Locales.
// Only the "C" locale, with one facet: ctype<char>. A facet is its vftable
// and a reference count; a locale is a pointer to its implementation, also
// a facet. The games' inline use_facet gives a facet's id its number from
// _Id_cnt the first time (if it's still 0), asks _Getfacet, and failing
// that makes the facet with _Getcat; it then reads ctype<char>'s table
// (+0x10) itself.

struct Facet {
    const void *const *vf;
    size_t refs;
};
struct Locale {
    Facet *imp;
};
struct Ctype {
    Facet facet;
    unsigned long handle;
    unsigned page;
    const short *table; // +0x10: each byte's classification, as the C runtime's bits
    int deleteTable;
};
struct LocaleId {
    size_t id;
};
static_assert(__builtin_offsetof(Ctype, table) == 0x10, "ctype layout");

namespace {

// The C runtime's classification bits, which the games test in the table
// (space and blank: 0x48).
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
constexpr size_t kCtypeCategory = 2;                 // ours: _Getcat's answer for ctype<char>

} // namespace

EXPORT int localeIdCount = 1;  // locale::id::_Id_cnt: ctype<char> took 1
EXPORT LocaleId ctypeId = {1}; // ctype<char>::id

EXPORT THISCALL void facetIncref(Facet *self) {
    if (self->refs < size_t(-1))
        ++self->refs;
}
namespace {
Facet *facetDecref(Facet *self) {
    if (self->refs > 0 && self->refs < size_t(-1))
        --self->refs;
    return self->refs == 0 ? self : 0;
}
} // namespace
// _Register would have the facet deleted at exit; ours live on.
EXPORT THISCALL void facetRegister(Facet *) {
}

// _Getcat: makes a ctype<char> for whoever asks, with no references yet.
EXPORT size_t ctypeGetcat(const Facet **made) {
    if (made && !*made) {
        Ctype *c = (Ctype *)operator new(sizeof(Ctype));
        *c = gCtype;
        c->facet.refs = 0;
        *made = &c->facet;
    }
    return kCtypeCategory;
}

namespace {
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

// string.
// 28 bytes: the allocator (+0); 16 bytes (+4) that hold the characters
// themselves while the capacity (+0x18) is below 16, and otherwise a
// pointer to them; the length (+0x14). The games' inline c_str() and size()
// read these. The characters always end in a 0.

struct String {
    char allocator;
    union {
        char here[16];
        char *ptr;
    } chars;
    size_t len;
    size_t res;
};
static_assert(sizeof(String) == 0x1c && __builtin_offsetof(String, chars) == 4 &&
                  __builtin_offsetof(String, len) == 0x14 && __builtin_offsetof(String, res) == 0x18,
              "string layout");

namespace {
constexpr size_t kNpos = size_t(-1);
constexpr size_t kHere = 16; // characters held in place, the 0 included
constexpr size_t kMaxSize = size_t(-1) - 1;

inline char *at(String *s) {
    return s->res < kHere ? s->chars.here : s->chars.ptr;
}
inline const char *at(const String *s) {
    return s->res < kHere ? s->chars.here : s->chars.ptr;
}
void stringInit(String *s) {
    s->res = kHere - 1;
    s->len = 0;
    s->chars.here[0] = 0;
}
void stringFree(String *s) {
    if (s->res >= kHere)
        operator delete(s->chars.ptr);
    stringInit(s);
}
[[noreturn]] void tooLong() {
    fail("string too long (length_error)");
}
[[noreturn]] void badPosition() {
    fail("invalid string position (out_of_range)");
}
// Room for n characters besides the 0, keeping those there.
void reserve(String *s, size_t n) {
    if (n > kMaxSize)
        tooLong();
    if (n <= s->res)
        return;
    size_t capacity = s->res + s->res / 2;
    if (capacity < n)
        capacity = n;
    capacity |= 0xf;
    if (capacity > kMaxSize)
        capacity = n;
    char *block = (char *)operator new(capacity + 1);
    memcpy(block, at(s), s->len + 1);
    if (s->res >= kHere)
        operator delete(s->chars.ptr);
    s->chars.ptr = block;
    s->res = capacity;
}
inline void setLength(String *s, size_t n) {
    s->len = n;
    at(s)[n] = 0;
}
// Whether p is among the string's characters, which a change could move.
inline bool inside(const String *s, const char *p) {
    return p >= at(s) && p < at(s) + s->len;
}
} // namespace

EXPORT const size_t stringNpos = kNpos;

EXPORT THISCALL String *stringAssign(String *self, const char *s, size_t n) {
    if (inside(self, s)) {
        memmove(at(self), s, n);
        setLength(self, n);
        return self;
    }
    reserve(self, n);
    memcpy(at(self), s, n);
    setLength(self, n);
    return self;
}
EXPORT THISCALL String *stringAssignChars(String *self, const char *s) {
    return stringAssign(self, s, strlen(s));
}
EXPORT THISCALL String *stringAssignString(String *self, const String *from) {
    return self == from ? self : stringAssign(self, at(from), from->len);
}
EXPORT THISCALL String *stringConstruct(String *self) {
    stringInit(self);
    return self;
}
EXPORT THISCALL String *stringConstructChars(String *self, const char *s) {
    stringInit(self);
    return stringAssignChars(self, s);
}
EXPORT THISCALL String *stringConstructCharsN(String *self, const char *s, size_t n) {
    stringInit(self);
    return stringAssign(self, s, n);
}
EXPORT THISCALL String *stringConstructCopy(String *self, const String *from) {
    stringInit(self);
    return stringAssign(self, at(from), from->len);
}
EXPORT THISCALL String *stringConstructPart(String *self, const String *from, size_t pos, size_t n) {
    if (pos > from->len)
        badPosition();
    stringInit(self);
    return stringAssign(self, at(from) + pos, least(n, from->len - pos));
}
EXPORT THISCALL void stringDestroy(String *self) {
    stringFree(self);
}

EXPORT THISCALL String *stringAppend(String *self, const char *s, size_t n) {
    if (n == 0)
        return self;
    if (kMaxSize - self->len < n)
        tooLong();
    const size_t from = inside(self, s) ? size_t(s - at(self)) : kNpos;
    reserve(self, self->len + n);
    memmove(at(self) + self->len, from == kNpos ? s : at(self) + from, n);
    setLength(self, self->len + n);
    return self;
}
EXPORT THISCALL String *stringAppendChars(String *self, const char *s) {
    return stringAppend(self, s, strlen(s));
}
EXPORT THISCALL String *stringAppendString(String *self, const String *from) {
    return stringAppend(self, at(from), from->len);
}
EXPORT THISCALL String *stringAppendFill(String *self, size_t n, unsigned c) {
    if (n == 0)
        return self;
    if (kMaxSize - self->len < n)
        tooLong();
    reserve(self, self->len + n);
    memset(at(self) + self->len, (unsigned char)byte(c), n);
    setLength(self, self->len + n);
    return self;
}
EXPORT THISCALL String *stringAppendChar(String *self, unsigned c) {
    return stringAppendFill(self, 1, c);
}

EXPORT THISCALL const char *stringCStr(const String *self) {
    return at(self);
}
EXPORT THISCALL size_t stringSize(const String *self) {
    return self->len;
}
EXPORT THISCALL size_t stringMaxSize(const String *) {
    return kMaxSize;
}
EXPORT THISCALL char *stringAt(String *self, size_t i) {
    return at(self) + i;
}
EXPORT THISCALL size_t stringCopyOut(const String *self, char *out, size_t n, size_t pos) {
    if (pos > self->len)
        badPosition();
    const size_t m = least(n, self->len - pos);
    memcpy(out, at(self) + pos, m);
    return m;
}
EXPORT THISCALL String *stringErase(String *self, size_t pos, size_t n) {
    if (pos > self->len)
        badPosition();
    const size_t m = least(n, self->len - pos);
    memmove(at(self) + pos, at(self) + pos + m, self->len - pos - m);
    setLength(self, self->len - m);
    return self;
}
EXPORT THISCALL String *stringSubstr(const String *self, String *out, size_t pos, size_t n) {
    return stringConstructPart(out, self, pos, n);
}

namespace {
inline bool among(char c, const char *set, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (set[i] == c)
            return true;
    return false;
}
} // namespace

EXPORT THISCALL size_t stringFind(const String *self, const char *s, size_t pos, size_t n) {
    if (n == 0)
        return pos <= self->len ? pos : kNpos;
    if (pos >= self->len || n > self->len - pos)
        return kNpos;
    for (size_t i = pos; i + n <= self->len; ++i)
        if (memcmp(at(self) + i, s, n) == 0)
            return i;
    return kNpos;
}
EXPORT THISCALL size_t stringFindChars(const String *self, const char *s, size_t pos) {
    return stringFind(self, s, pos, strlen(s));
}
EXPORT THISCALL size_t stringFindChar(const String *self, unsigned c, size_t pos) {
    const char ch = byte(c);
    return stringFind(self, &ch, pos, 1);
}
EXPORT THISCALL size_t stringFindFirstOf(const String *self, const String *set, size_t pos) {
    if (set->len > 0)
        for (size_t i = pos; i < self->len; ++i)
            if (among(at(self)[i], at(set), set->len))
                return i;
    return kNpos;
}
EXPORT THISCALL size_t stringFindFirstOfChar(const String *self, unsigned c, size_t pos) {
    return stringFindChar(self, c, pos);
}
EXPORT THISCALL size_t stringFindLastOfChar(const String *self, unsigned c, size_t pos) {
    if (self->len > 0)
        for (size_t i = least(pos, self->len - 1) + 1; i-- > 0;)
            if (at(self)[i] == byte(c))
                return i;
    return kNpos;
}

namespace {
int compare(const String *a, const char *b, size_t bn) {
    const int r = memcmp(at(a), b, least(a->len, bn));
    return r ? r : a->len < bn ? -1 : a->len > bn ? 1 : 0;
}
} // namespace

EXPORT bool stringEq(const String *a, const String *b) {
    return compare(a, at(b), b->len) == 0;
}
EXPORT bool stringEqChars(const String *a, const char *b) {
    return compare(a, b, strlen(b)) == 0;
}
EXPORT bool stringNe(const String *a, const String *b) {
    return compare(a, at(b), b->len) != 0;
}
EXPORT bool stringLt(const String *a, const String *b) {
    return compare(a, at(b), b->len) < 0;
}

// char_traits<char> and numeric_limits.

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

namespace {
float floatOf(unsigned bits) {
    return __builtin_bit_cast(float, bits);
}
double doubleOf(unsigned long long bits) {
    return __builtin_bit_cast(double, bits);
}
} // namespace

// IEEE 754's single and double formats: infinity, the largest finite, the
// smallest normal, and NaNs, quiet with the top bit of the fraction and
// signaling with only the lowest.
EXPORT float floatInfinity() {
    return floatOf(0x7f800000u);
}
EXPORT float floatMax() {
    return floatOf(0x7f7fffffu);
}
EXPORT float floatMin() {
    return floatOf(0x00800000u);
}
EXPORT float floatQuietNaN() {
    return floatOf(0x7fc00000u);
}
EXPORT float floatSignalingNaN() {
    return floatOf(0x7f800001u);
}
EXPORT double doubleInfinity() {
    return doubleOf(0x7ff0000000000000ull);
}
EXPORT double doubleMax() {
    return doubleOf(0x7fefffffffffffffull);
}
EXPORT double doubleSignalingNaN() {
    return doubleOf(0x7ff0000000000001ull);
}
EXPORT int intMax() {
    return 0x7fffffff;
}
EXPORT long longMax() {
    return 0x7fffffffL;
}
EXPORT long longMin() {
    return -0x7fffffffL - 1;
}

EXPORT bool uncaughtException() {
    return false;
} // no exception is thrown here

// ios_base and basic_ios.
// ios_base (0x28): vftable, which standard stream it is +4, state +8,
// exceptions +0xc, flags +0x10, precision +0x14, width +0x18, the
// iword/pword array +0x1c, the callbacks +0x20, the locale (one on the
// heap) +0x24. basic_ios (0x34) adds the stream buffer +0x28, the tied
// stream +0x2c and the fill character +0x30. The games' inline code reads
// the state, the width, the buffer and the fill.

struct Streambuf;
struct IosBase {
    const void *const *vf;
    int standard;
    int state;
    int except;
    int flags;
    int precision;
    int width;
    void *words;
    void *callbacks;
    Locale *locale;
};
struct Ios {
    IosBase base;
    Streambuf *buffer;
    void *tie; // an ostream
    char fill;
};
static_assert(__builtin_offsetof(IosBase, state) == 8 && __builtin_offsetof(IosBase, width) == 0x18 &&
                  __builtin_offsetof(Ios, buffer) == 0x28 && __builtin_offsetof(Ios, fill) == 0x30 &&
                  sizeof(Ios) == 0x34,
              "ios layout");

namespace {
enum : int { kGood = 0, kEofBit = 1, kFailBit = 2, kBadBit = 4, kStateMask = 0x17 };
// Those the games pass (fixed and floatfield, hex and basefield, the
// adjustfield they test) are theirs; boolalpha is ours.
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
    kAdjustfield = 0x1c0,
    kDec = 0x200,
    kOct = 0x400,
    kHex = 0x800,
    kBasefield = 0xe00,
    kScientific = 0x1000,
    kFixed = 0x2000,
    kFloatfield = 0x3000,
    kBoolalpha = 0x4000
};
enum : int { kIn = 1, kOut = 2, kAte = 4, kApp = 8, kTrunc = 0x10, kBinary = 0x20 };

THISCALL void *iosDeleting(Ios *self, unsigned flags);
const void *const iosVftable[] = {(const void *)iosDeleting};

inline bool good(const Ios *ios) {
    return ios->base.state == kGood;
}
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
EXPORT THISCALL int iosBasePrecision(IosBase *self, int n) {
    const int old = self->precision;
    self->precision = n;
    return old;
}
EXPORT THISCALL int iosBaseWidth(const IosBase *self) {
    return self->width;
}
EXPORT THISCALL int iosBaseSetWidth(IosBase *self, int n) {
    const int old = self->width;
    self->width = n;
    return old;
}
EXPORT THISCALL bool iosBaseGood(const IosBase *self) {
    return self->state == kGood;
}
// operator void *: null once failed.
EXPORT THISCALL void *iosBaseOk(const IosBase *self) {
    return self->state & (kFailBit | kBadBit) ? 0 : (void *)self;
}
EXPORT THISCALL Locale *iosBaseGetloc(const IosBase *self, Locale *out) {
    localeCopy(out, self->locale);
    return out;
}

EXPORT THISCALL Ios *iosConstruct(Ios *self) {
    self->base.vf = iosVftable;
    self->base.standard = 0;
    self->base.locale = 0;
    return self;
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
void iosClear(Ios *self, int state) {
    iosBaseClear(&self->base, self->buffer ? state : state | kBadBit, 0);
}
void iosSetstate(Ios *self, int state) {
    iosClear(self, self->base.state | state);
}
void iosInit(Ios *self, Streambuf *buffer) {
    Locale *locale = (Locale *)operator new(sizeof(Locale));
    localeConstruct(locale);
    self->base.locale = locale;
    self->base.except = kGood;
    self->base.flags = kSkipws | kDec;
    self->base.precision = 6;
    self->base.width = 0;
    self->base.words = 0;
    self->base.callbacks = 0;
    self->buffer = buffer;
    self->tie = 0;
    self->fill = ' ';
    iosClear(self, kGood);
}
THISCALL void *iosDeleting(Ios *self, unsigned flags) {
    iosDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}
} // namespace

EXPORT THISCALL void iosSetstateExported(Ios *self, int state, unsigned) {
    iosSetstate(self, state);
}
EXPORT THISCALL Streambuf *iosRdbuf(const Ios *self) {
    return self->buffer;
}
EXPORT THISCALL void *iosTie(const Ios *self) {
    return self->tie;
}
EXPORT THISCALL char iosWiden(const Ios *, unsigned c) {
    return byte(c);
}

// basic_streambuf.
// Its mutex is at +4, where the games' inline sentries lock it; the rest is
// ours: the get and put areas, by their start, next and end, and the
// locale (0x24 in all). The vftable is in the order the games' own copies
// have: the destructor, overflow, pbackfail, showmanyc, underflow, uflow,
// xsgetn, xsputn, seekoff, seekpos, setbuf, sync, imbue.

struct Fpos { // fpos<int>: ours, as the games never seek
    long offset;
    long long position;
    int state;
};

struct Streambuf {
    const void *const *vf;
    Mutex mutex; // +4
    char *gfirst, *gnext, *gend;
    char *pfirst, *pnext, *pend;
    Locale locale;
};
static_assert(__builtin_offsetof(Streambuf, mutex) == 4 && sizeof(Streambuf) == 0x24, "streambuf layout");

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
    return b->gnext ? int(b->gend - b->gnext) : 0;
}
inline int pavail(const Streambuf *b) {
    return b->pnext ? int(b->pend - b->pnext) : 0;
}
inline void setg(Streambuf *b, char *first, char *next, char *end) {
    b->gfirst = first;
    b->gnext = next;
    b->gend = end;
}
inline void setp(Streambuf *b, char *first, char *end) {
    b->pfirst = first;
    b->pnext = first;
    b->pend = end;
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
    return gavail(b) > 0 ? (unsigned char)*b->gnext : underflow(b);
}
int sbumpc(Streambuf *b) {
    if (gavail(b) <= 0)
        return uflow(b);
    return (unsigned char)*b->gnext++;
}
int snextc(Streambuf *b) {
    return sbumpc(b) == kEof ? kEof : sgetc(b);
}
int sputc(Streambuf *b, char c) {
    if (pavail(b) <= 0)
        return overflow(b, (unsigned char)c);
    *b->pnext++ = c;
    return (unsigned char)c;
}
int sputn(Streambuf *b, const char *s, int n) {
    return slot<int(THISCALL *)(Streambuf *, const char *, int)>(b, kXsputn)(b, s, n);
}
int pubsync(Streambuf *b) {
    return slot<int(THISCALL *)(Streambuf *)>(b, kSync)(b);
}
Fpos position(long offset) {
    return Fpos{offset, 0, 0};
}

THISCALL void *streambufDeleting(Streambuf *self, unsigned flags);
} // namespace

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
EXPORT THISCALL char *streambufGptr(const Streambuf *self) {
    return self->gnext;
}
EXPORT THISCALL void streambufLock(Streambuf *self) {
    mutexLock(&self->mutex);
}
EXPORT THISCALL void streambufUnlock(Streambuf *self) {
    mutexUnlock(&self->mutex);
}

EXPORT THISCALL int streambufOverflow(Streambuf *, int) {
    return kEof;
}
EXPORT THISCALL int streambufPbackfail(Streambuf *, int) {
    return kEof;
}
EXPORT THISCALL int streambufShowmanyc(Streambuf *) {
    return 0;
}
EXPORT THISCALL int streambufUnderflow(Streambuf *) {
    return kEof;
}
EXPORT THISCALL int streambufUflow(Streambuf *self) {
    if (underflow(self) == kEof)
        return kEof;
    return (unsigned char)*self->gnext++;
}
EXPORT THISCALL int streambufXsgetn(Streambuf *self, char *s, int n) {
    int done = 0;
    while (done < n) {
        const int ready = gavail(self);
        if (ready > 0) {
            const int m = ready < n - done ? ready : n - done;
            memcpy(s + done, self->gnext, size_t(m));
            self->gnext += m;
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
            memcpy(self->pnext, s + done, size_t(m));
            self->pnext += m;
            done += m;
        } else {
            if (overflow(self, (unsigned char)s[done]) == kEof)
                break;
            ++done;
        }
    }
    return done;
}
EXPORT THISCALL Fpos *streambufSeekoff(Streambuf *, Fpos *out, long, int, int) {
    *out = position(-1);
    return out;
}
EXPORT THISCALL Fpos *streambufSeekpos(Streambuf *, Fpos *out, Fpos, int) {
    *out = position(-1);
    return out;
}
EXPORT THISCALL Streambuf *streambufSetbuf(Streambuf *self, char *, int) {
    return self;
}
EXPORT THISCALL int streambufSync(Streambuf *) {
    return 0;
}
EXPORT THISCALL void streambufImbue(Streambuf *, const Locale *) {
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
    self->mutex.unused = 0;
    setg(self, 0, 0, 0);
    setp(self, 0, 0);
    localeConstruct(&self->locale);
    return self;
}
EXPORT THISCALL void streambufDestroy(Streambuf *self) {
    self->vf = streambufVftable;
    localeDestroy(&self->locale);
}

namespace {
THISCALL void *streambufDeleting(Streambuf *self, unsigned flags) {
    streambufDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}
} // namespace

// basic_filebuf.
// 0x5c bytes: a streambuf, then ours up to the FILE (+0x58), which the
// games' inline is_open() reads. It reads and writes the FILE directly,
// keeping no characters of its own, so its get and put areas stay empty.

struct Filebuf {
    Streambuf base;
    int close; // opened by open(), so closed when destroyed
    int unused[12];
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
    const long to = at.offset + long(at.position);
    *out = position(self->file && fseek(self->file, to, 0) == 0 ? ftell(self->file) : -1);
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

void filebufConstruct(Filebuf *self) {
    streambufConstruct(&self->base);
    self->base.vf = filebufVftable;
    self->close = 0;
    self->file = 0;
}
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
    if (self->file && self->close)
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

// basic_stringbuf.
// 0x48 bytes: a streambuf, then ours: the mode, the furthest anything was
// written, and the memory it owns. A string's characters are copied in.

struct Stringbuf {
    Streambuf base;
    int mode;
    char *highest;
    char *memory;
    int unused[6];
};
static_assert(sizeof(Stringbuf) == 0x48, "stringbuf layout");

namespace {

constexpr int kMinGrowth = 32;

void noteHighest(Stringbuf *self) {
    if (self->base.pnext && self->highest < self->base.pnext)
        self->highest = self->base.pnext;
}
THISCALL int stringbufOverflow(Stringbuf *self, int c) {
    Streambuf *b = &self->base;
    if (c == kEof)
        return 0;
    if (!(self->mode & kOut))
        return kEof;
    if (pavail(b) <= 0) {
        // Grows the memory by half again (at least kMinGrowth).
        noteHighest(self);
        char *old = self->memory;
        const int used = old ? int(b->pend - old) : 0;
        const int more = used / 2 > kMinGrowth ? used / 2 : kMinGrowth;
        char *memory = (char *)operator new(size_t(used + more));
        if (used)
            memcpy(memory, old, size_t(used));
        const int written = b->pnext ? int(b->pnext - old) : 0;
        const int read = b->gnext ? int(b->gnext - old) : 0;
        const int high = self->highest ? int(self->highest - old) : 0;
        self->memory = memory;
        self->highest = memory + high;
        setp(b, memory, memory + used + more);
        b->pnext = memory + written;
        if (self->mode & kIn)
            setg(b, memory, memory + read, memory + high);
        operator delete(old);
    }
    *b->pnext++ = char(c);
    noteHighest(self);
    return (unsigned char)c;
}
THISCALL int stringbufPbackfail(Stringbuf *self, int c) {
    Streambuf *b = &self->base;
    if (!b->gnext || b->gnext <= b->gfirst)
        return kEof;
    if (c != kEof && byte(unsigned(c)) != b->gnext[-1] && !(self->mode & kOut))
        return kEof;
    --b->gnext;
    if (c == kEof)
        return 0;
    *b->gnext = char(c);
    return c;
}
THISCALL int stringbufUnderflow(Stringbuf *self) {
    Streambuf *b = &self->base;
    if (!b->gnext || !(self->mode & kIn))
        return kEof;
    if (b->gnext < b->gend)
        return (unsigned char)*b->gnext;
    noteHighest(self);
    if (self->highest <= b->gnext)
        return kEof;
    b->gend = self->highest;
    return (unsigned char)*b->gnext;
}
THISCALL void *stringbufDeleting(Stringbuf *self, unsigned flags);

const void *const stringbufVftable[] = {
    (const void *)stringbufDeleting,  (const void *)stringbufOverflow,  (const void *)stringbufPbackfail,
    (const void *)streambufShowmanyc, (const void *)stringbufUnderflow, (const void *)streambufUflow,
    (const void *)streambufXsgetn,    (const void *)streambufXsputn,    (const void *)streambufSeekoff,
    (const void *)streambufSeekpos,   (const void *)streambufSetbuf,    (const void *)streambufSync,
    (const void *)streambufImbue};

// The characters given, readable from the start; written over from the
// start too, or after them with app or ate.
void stringbufConstruct(Stringbuf *self, const char *s, size_t n, int mode) {
    streambufConstruct(&self->base);
    self->base.vf = stringbufVftable;
    self->mode = mode;
    self->highest = 0;
    self->memory = 0;
    if (n == 0)
        return;
    char *memory = (char *)operator new(n);
    memcpy(memory, s, n);
    self->memory = memory;
    self->highest = memory + n;
    if (mode & kIn)
        setg(&self->base, memory, memory, memory + n);
    if (mode & kOut) {
        setp(&self->base, memory, memory + n);
        if (mode & (kApp | kAte))
            self->base.pnext = memory + n;
    }
}
void stringbufStr(const Stringbuf *self, String *out) {
    const Streambuf *b = &self->base;
    const char *end = self->highest;
    if (b->pnext && b->pnext > end)
        end = b->pnext;
    const char *start = self->memory;
    if (!(self->mode & kOut) && b->gnext) {
        start = b->gfirst;
        end = b->gend;
    }
    stringConstructCharsN(out, start, start ? size_t(end - start) : 0);
}
void stringbufDestroy(Stringbuf *self) {
    self->base.vf = stringbufVftable;
    operator delete(self->memory);
    self->memory = 0;
    streambufDestroy(&self->base);
}
THISCALL void *stringbufDeleting(Stringbuf *self, unsigned flags) {
    stringbufDestroy(self);
    if (flags & 1)
        operator delete(self);
    return self;
}

} // namespace

// strstreambuf.
// 0x54 bytes: a streambuf, then ours. The games build them inline, with
// vftables of their own, and call _Init; so the functions here can't count
// on our vftable. Their inline strstreambuf(const char *, n) passes 2 for
// a buffer it may not write to.

struct Strstreambuf {
    Streambuf base;
    int mode;
    int growBy;
    char *highest; // the furthest anything was written
    int unused[9];
};
static_assert(sizeof(Strstreambuf) == 0x54, "strstreambuf layout");

namespace {
enum { kAllocated = 1, kConstant = 2, kDynamic = 4, kFrozenBuffer = 8 };
void noteHighest(Strstreambuf *self) {
    if (self->base.pnext && self->highest < self->base.pnext)
        self->highest = self->base.pnext;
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
        self->growBy = n > kMinGrowth ? n : kMinGrowth;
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
        *b->pnext++ = char(c);
        return (unsigned char)c;
    }
    if (!(self->mode & kDynamic) || (self->mode & (kConstant | kFrozenBuffer)))
        return kEof;
    // Grows the memory by half again (at least the growth asked for).
    noteHighest(self);
    char *old = b->gfirst;
    const int used = b->pnext ? int(b->pend - old) : 0;
    int more = used / 2;
    if (more < self->growBy)
        more = self->growBy;
    char *memory = (char *)operator new(size_t(used + more));
    if (used)
        memcpy(memory, old, size_t(used));
    if (!used) {
        self->highest = memory;
        setp(b, memory, memory + more);
        setg(b, memory, memory, memory);
    } else {
        self->highest = memory + (self->highest - old);
        const int written = int(b->pnext - old);
        const int read = int(b->gnext - old);
        setp(b, memory + (b->pfirst - old), memory + used + more);
        b->pnext = memory + written;
        setg(b, memory, memory + read, memory + written);
    }
    if (old && (self->mode & kAllocated))
        operator delete(old);
    self->mode |= kAllocated;
    *b->pnext++ = char(c);
    return (unsigned char)c;
}
EXPORT THISCALL int strstreambufPbackfail(Strstreambuf *self, int c) {
    Streambuf *b = &self->base;
    if (!b->gnext || b->gnext <= b->gfirst)
        return kEof;
    if (c != kEof && byte(unsigned(c)) != b->gnext[-1] && (self->mode & kConstant))
        return kEof;
    --b->gnext;
    if (c == kEof)
        return 0;
    *b->gnext = char(c);
    return c;
}
EXPORT THISCALL int strstreambufUnderflow(Strstreambuf *self) {
    Streambuf *b = &self->base;
    if (!b->gnext)
        return kEof;
    if (gavail(b) > 0)
        return (unsigned char)*b->gnext;
    noteHighest(self);
    if (self->highest <= b->gnext)
        return kEof;
    b->gend = self->highest;
    return (unsigned char)*b->gnext;
}
EXPORT THISCALL Fpos *strstreambufSeekoff(Strstreambuf *self, Fpos *out, long offset, int way, int which) {
    Streambuf *b = &self->base;
    noteHighest(self);
    *out = position(-1);
    char *start = b->gfirst;
    if (!start)
        return out;
    long from;
    switch (way) {
    case 0:
        from = 0;
        break;
    case 1:
        if ((which & kIn) && b->gnext)
            from = long(b->gnext - start);
        else if ((which & kOut) && b->pnext)
            from = long(b->pnext - start);
        else
            return out;
        break;
    case 2:
        from = long(self->highest - start);
        break;
    default:
        return out;
    }
    const long to = from + offset;
    if (to < 0 || to > long(self->highest - start))
        return out;
    if ((which & kIn) && b->gnext)
        setg(b, start, start + to, self->highest);
    if ((which & kOut) && b->pnext)
        b->pnext = start + to;
    *out = position(to);
    return out;
}
EXPORT THISCALL Fpos *strstreambufSeekpos(Strstreambuf *self, Fpos *out, Fpos at, int which) {
    return strstreambufSeekoff(self, out, at.offset + long(at.position), 0, which);
}
EXPORT THISCALL void strstreambufFreeze(Strstreambuf *self, unsigned freeze) {
    if (flag(freeze) && (self->mode & kDynamic))
        self->mode |= kFrozenBuffer;
    else if (!flag(freeze))
        self->mode &= ~kFrozenBuffer;
}
// A frozen buffer's memory is the caller's to free, so it's left.
EXPORT THISCALL void strstreambufDestroy(Strstreambuf *self) {
    if ((self->mode & kAllocated) && !(self->mode & kFrozenBuffer))
        operator delete(self->base.gfirst);
    self->mode = 0;
    streambufDestroy(&self->base);
}

// Streams.
// Each stream is a virtual base basic_ios after what's its own, reached by
// the offset in the table its first word points to (its vbtable's second
// entry). istream's own part is that pointer and the count of characters
// last read (8 bytes), ostream's the pointer alone, iostream an istream
// then an ostream. The classes over a buffer put it next: ifstream's
// filebuf at +8 (the ios at +0x64), ofstream's at +4 (+0x60),
// istringstream's stringbuf at +8 (+0x50), ostringstream's at +4 (+0x4c),
// stringstream's at +0xc (+0x54); the games' inline istrstream and
// strstream have their strstreambufs at +8 and +0xc, 0x54 before their ios.
// Constructors take a last, hidden argument: whether to make the virtual
// base (only the most derived class does). Destructors and the vftable
// entries are called with `this` at the ios, and leave it for the caller
// (or the `vbase destructor') to destroy.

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

constexpr int kIstreamIos = 8, kOstreamIos = 4, kIostreamIos = 0xc;
constexpr int kIfstreamIos = 0x64, kOfstreamIos = 0x60;
constexpr int kIstringstreamIos = 0x50, kOstringstreamIos = 0x4c, kStringstreamIos = 0x54;
constexpr int kStrstreambufBeforeIos = 0x54; // istrstream's and strstream's

const int istreamVbtable[2] = {0, kIstreamIos};
const int ostreamVbtable[2] = {0, kOstreamIos};
const int iostreamVbtable[2] = {0, kIostreamIos};
const int iostreamOstreamVbtable[2] = {0, kIostreamIos - 8};
const int ifstreamVbtable[2] = {0, kIfstreamIos};
const int ofstreamVbtable[2] = {0, kOfstreamIos};
const int istringstreamVbtable[2] = {0, kIstringstreamIos};
const int ostringstreamVbtable[2] = {0, kOstringstreamIos};
const int stringstreamVbtable[2] = {0, kStringstreamIos};
const int stringstreamOstreamVbtable[2] = {0, kStringstreamIos - 8};

// What each stream's own destructor undoes, `this` at the ios.
void destroyNothing(Ios *) {
}
void destroyIfstream(Ios *ios) {
    filebufDestroy((Filebuf *)((char *)ios - sizeof(Filebuf)));
}
void destroyStringstream(Ios *ios) {
    stringbufDestroy((Stringbuf *)((char *)ios - sizeof(Stringbuf)));
}

template<int Offset, void (*Destroy)(Ios *)>
THISCALL void *streamDeleting(Ios *ios, unsigned flags) {
    Destroy(ios);
    iosDestroy(ios);
    char *whole = (char *)ios - Offset;
    if (flags & 1)
        operator delete(whole);
    return whole;
}
const void *const istreamVftable[] = {(const void *)streamDeleting<kIstreamIos, destroyNothing>};
const void *const ostreamVftable[] = {(const void *)streamDeleting<kOstreamIos, destroyNothing>};
const void *const iostreamVftable[] = {(const void *)streamDeleting<kIostreamIos, destroyNothing>};
const void *const ifstreamVftable[] = {(const void *)streamDeleting<kIfstreamIos, destroyIfstream>};
const void *const ofstreamVftable[] = {(const void *)streamDeleting<kOfstreamIos, destroyIfstream>};
const void *const istringstreamVftable[] = {(const void *)streamDeleting<kIstringstreamIos, destroyStringstream>};
const void *const ostringstreamVftable[] = {(const void *)streamDeleting<kOstringstreamIos, destroyStringstream>};
const void *const stringstreamVftable[] = {(const void *)streamDeleting<kStringstreamIos, destroyStringstream>};

void makeBase(void *stream, const int *vbtable) {
    *(const int **)stream = vbtable;
    iosConstruct(iosOf(stream));
}
} // namespace

// ostream.

namespace {
void flush(Ostream *os) {
    Ios *ios = iosOf(os);
    if (ios->buffer && pubsync(ios->buffer) == -1)
        iosSetstate(ios, kBadBit);
}
bool prefix(Ostream *os) { // the sentry's: the tied stream flushed first
    Ios *ios = iosOf(os);
    if (good(ios) && ios->tie)
        flush((Ostream *)ios->tie);
    return good(ios);
}
void suffix(Ostream *os) {
    if (iosOf(os)->base.flags & kUnitbuf)
        flush(os);
}
// Writes n characters padded to the width, then resets the width. With
// internal, the padding goes after the first `lead` (a sign or a base).
Ostream *putField(Ostream *os, const char *s, size_t n, size_t lead = 0) {
    Ios *ios = iosOf(os);
    if (!prefix(os))
        return os;
    int state = kGood;
    const size_t width = ios->base.width > 0 ? size_t(ios->base.width) : 0;
    size_t pad = width > n ? width - n : 0;
    const int adjust = ios->base.flags & kAdjustfield;
    if (adjust != kInternal)
        lead = 0;
    if (lead && sputn(ios->buffer, s, int(lead)) != int(lead))
        state |= kBadBit;
    for (; state == kGood && adjust != kLeft && pad > 0; --pad)
        if (sputc(ios->buffer, ios->fill) == kEof)
            state |= kBadBit;
    if (state == kGood && sputn(ios->buffer, s + lead, int(n - lead)) != int(n - lead))
        state |= kBadBit;
    for (; state == kGood && pad > 0; --pad)
        if (sputc(ios->buffer, ios->fill) == kEof)
            state |= kBadBit;
    ios->base.width = 0;
    if (state)
        iosSetstate(ios, state);
    suffix(os);
    return os;
}
// How many characters of a number lead it: a sign, or 0x.
size_t leadOf(const char *text) {
    if (text[0] == '+' || text[0] == '-')
        return 1;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        return 2;
    return 0;
}
Ostream *putInteger(Ostream *os, long value, bool isUnsigned) {
    const int flags = iosOf(os)->base.flags;
    char format[8], *f = format;
    *f++ = '%';
    const int base = flags & kBasefield;
    const bool decimal = base != kOct && base != kHex;
    if (flags & kShowpos && decimal && !isUnsigned)
        *f++ = '+';
    if (flags & kShowbase && !decimal)
        *f++ = '#';
    *f++ = 'l';
    *f++ = base == kOct ? 'o' : base == kHex ? (flags & kUppercase ? 'X' : 'x') : isUnsigned ? 'u' : 'd';
    *f = 0;
    char text[40];
    const int n = sprintf(text, format, value);
    return putField(os, text, size_t(n), leadOf(text));
}
Ostream *putDouble(Ostream *os, double value) {
    const IosBase &b = iosOf(os)->base;
    const int floatfield = b.flags & kFloatfield;
    // The precision goes in the conversion only if it's above 0 or fixed is
    // set (ISO/IEC 14882:2003 22.2.2.2.2).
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
    return putField(os, text, size_t(n), leadOf(text));
}
void putChar(Ostream *os, char c) {
    Ios *ios = iosOf(os);
    if (prefix(os)) {
        if (sputc(ios->buffer, c) == kEof)
            iosSetstate(ios, kBadBit);
        suffix(os);
    }
}
} // namespace

EXPORT THISCALL Ostream *ostreamPutInt(Ostream *self, int value) {
    return putInteger(self, value, false);
}
EXPORT THISCALL Ostream *ostreamPutUnsigned(Ostream *self, unsigned value) {
    return putInteger(self, long(value), true);
}
EXPORT THISCALL Ostream *ostreamPutLong(Ostream *self, long value) {
    return putInteger(self, value, false);
}
EXPORT THISCALL Ostream *ostreamPutFloat(Ostream *self, float value) {
    return putDouble(self, double(value));
}
EXPORT THISCALL Ostream *ostreamPutDouble(Ostream *self, double value) {
    return putDouble(self, value);
}
EXPORT THISCALL Ostream *ostreamPutBool(Ostream *self, unsigned value) {
    if (!(iosOf(self)->base.flags & kBoolalpha))
        return putInteger(self, flag(value) ? 1 : 0, false);
    return flag(value) ? putField(self, "true", 4) : putField(self, "false", 5);
}
EXPORT THISCALL Ostream *ostreamPutManipulator(Ostream *self, Ostream *(*manipulator)(Ostream *)) {
    return manipulator(self);
}
EXPORT THISCALL Ostream *ostreamPutIosManipulator(Ostream *self, IosBase *(*manipulator)(IosBase *)) {
    manipulator(&iosOf(self)->base);
    return self;
}
EXPORT THISCALL Ostream *ostreamFlush(Ostream *self) {
    flush(self);
    return self;
}
EXPORT THISCALL void ostreamOsfx(Ostream *self) {
    suffix(self);
}
EXPORT Ostream *ostreamPutChars(Ostream *os, const char *s) {
    return putField(os, s, strlen(s));
}
EXPORT Ostream *ostreamPutChar(Ostream *os, unsigned c) {
    const char ch = byte(c);
    return putField(os, &ch, 1);
}
EXPORT Ostream *ostreamEndl(Ostream *os) {
    putChar(os, '\n');
    flush(os);
    return os;
}
EXPORT Ostream *ostreamEnds(Ostream *os) {
    putChar(os, 0);
    return os;
}

// setw's manipulator: the function the games' inline operator<< calls
// with the stream's ios_base and the number, cdecl.
struct Smanip {
    void (*apply)(IosBase *, int);
    int value;
};
namespace {
void applyWidth(IosBase *ios, int n) {
    ios->width = n;
}
} // namespace
EXPORT Smanip *setw(Smanip *out, int n) {
    out->apply = applyWidth;
    out->value = n;
    return out;
}

// istream.

namespace {
// The sentry's: flushes the tied stream and, unless told not to, skips
// white space.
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
                iosSetstate(ios, kEofBit);
        }
        if (good(ios))
            return true;
    }
    iosSetstate(ios, kFailBit);
    return false;
}

inline bool isDigit(int c, int base) {
    if (base == 16)
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    return c >= '0' && c < '0' + (base == 8 ? 8 : 10);
}

// Takes a number's characters into `text` while they can still form one,
// and says the state to add: eof if the input ended, fail if they're too
// many to keep.
struct Field {
    char text[80];
    int n = 0;
    bool tooLong = false;
    void add(int c) {
        if (n < int(sizeof text) - 1)
            text[n++] = char(c);
        else
            tooLong = true;
    }
};
int scanInteger(Ios *ios, Field &field, int &base) {
    Streambuf *b = ios->buffer;
    const int basefield = ios->base.flags & kBasefield;
    base = basefield == kHex ? 16 : basefield == kOct ? 8 : basefield == kDec ? 10 : 0;
    int c = sgetc(b);
    if (c == '+' || c == '-') {
        field.add(c);
        c = snextc(b);
    }
    if (c == '0' && (base == 16 || base == 0)) {
        field.add(c);
        c = snextc(b);
        if (c == 'x' || c == 'X') {
            field.add(c);
            c = snextc(b);
            base = 16;
        } else if (base == 0) {
            base = 8;
        }
    } else if (base == 0) {
        base = 10;
    }
    while (c != kEof && isDigit(c, base)) {
        field.add(c);
        c = snextc(b);
    }
    field.text[field.n] = 0;
    return c == kEof ? kEofBit : kGood;
}
int scanFloat(Ios *ios, Field &field) {
    Streambuf *b = ios->buffer;
    int c = sgetc(b);
    if (c == '+' || c == '-') {
        field.add(c);
        c = snextc(b);
    }
    while (c >= '0' && c <= '9') {
        field.add(c);
        c = snextc(b);
    }
    if (c == '.') {
        field.add(c);
        c = snextc(b);
        while (c >= '0' && c <= '9') {
            field.add(c);
            c = snextc(b);
        }
    }
    if (c == 'e' || c == 'E') {
        field.add(c);
        c = snextc(b);
        if (c == '+' || c == '-') {
            field.add(c);
            c = snextc(b);
        }
        while (c >= '0' && c <= '9') {
            field.add(c);
            c = snextc(b);
        }
    }
    field.text[field.n] = 0;
    return c == kEof ? kEofBit : kGood;
}

// The number in `text`, in `base`, as strtoul reads one: a minus sign
// negates it. False if it isn't one or is above `most` (a minus sign
// allowed one more, for the lowest signed number).
bool convert(const char *text, int base, unsigned long most, bool isSigned, unsigned long &value) {
    const bool negative = *text == '-';
    if (*text == '+' || *text == '-')
        ++text;
    if (base == 16 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        text += 2;
    if (!*text)
        return false;
    const unsigned long limit = isSigned && negative ? most + 1 : most;
    unsigned long v = 0;
    for (; *text; ++text) {
        const int c = *text;
        const unsigned long d = unsigned(c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10);
        if (v > (limit - d) / unsigned(base))
            return false;
        v = v * unsigned(base) + d;
    }
    value = negative ? 0 - v : v;
    return true;
}

// Reads a whole number into `value`, up to `most` (and down to -most - 1
// if signed); false, with failbit set, if there was none or it didn't fit.
bool getInteger(Istream *is, unsigned long &value, unsigned long most, bool isSigned) {
    Ios *ios = iosOf(is);
    is->count = 0;
    if (!prefix(is, false))
        return false;
    Field field;
    int base = 10;
    int state = scanInteger(ios, field, base);
    if (field.tooLong || !convert(field.text, base, most, isSigned, value))
        state |= kFailBit;
    if (state)
        iosSetstate(ios, state);
    return !(state & kFailBit);
}
bool getDouble(Istream *is, double &value) {
    Ios *ios = iosOf(is);
    is->count = 0;
    if (!prefix(is, false))
        return false;
    Field field;
    int state = scanFloat(ios, field);
    char *end = 0;
    const double v = strtod(field.text, &end);
    if (field.tooLong || field.n == 0 || *end != 0)
        state |= kFailBit;
    else
        value = v;
    if (state)
        iosSetstate(ios, state);
    return !(state & kFailBit);
}
} // namespace

EXPORT THISCALL Istream *istreamGetUnsignedShort(Istream *self, unsigned short *out) {
    unsigned long v;
    if (getInteger(self, v, 0xffff, false))
        *out = (unsigned short)v;
    return self;
}
EXPORT THISCALL Istream *istreamGetInt(Istream *self, int *out) {
    unsigned long v;
    if (getInteger(self, v, 0x7fffffff, true))
        *out = int(v);
    return self;
}
EXPORT THISCALL Istream *istreamGetUnsigned(Istream *self, unsigned *out) {
    unsigned long v;
    if (getInteger(self, v, 0xffffffff, false))
        *out = unsigned(v);
    return self;
}
EXPORT THISCALL Istream *istreamGetLong(Istream *self, long *out) {
    unsigned long v;
    if (getInteger(self, v, 0x7fffffff, true))
        *out = long(v);
    return self;
}
EXPORT THISCALL Istream *istreamGetUnsignedLong(Istream *self, unsigned long *out) {
    unsigned long v;
    if (getInteger(self, v, 0xffffffff, false))
        *out = v;
    return self;
}
EXPORT THISCALL Istream *istreamGetFloat(Istream *self, float *out) {
    double v;
    if (getDouble(self, v))
        *out = float(v);
    return self;
}
// Without boolalpha, a bool is read as 0 or 1.
EXPORT THISCALL Istream *istreamGetBool(Istream *self, bool *out) {
    unsigned long v;
    if (getInteger(self, v, 0x7fffffff, true)) {
        if (v <= 1)
            *out = v == 1;
        else
            iosSetstate(iosOf(self), kFailBit);
    }
    return self;
}
EXPORT Istream *istreamGetUnsignedChar(Istream *is, unsigned char *out) {
    Ios *ios = iosOf(is);
    if (prefix(is, false)) {
        const int c = sbumpc(ios->buffer);
        if (c == kEof)
            iosSetstate(ios, kEofBit | kFailBit);
        else
            *out = (unsigned char)c;
    }
    return is;
}
EXPORT THISCALL bool istreamIpfx(Istream *self, unsigned noskip) {
    return prefix(self, flag(noskip));
}
EXPORT THISCALL Istream *istreamGetline(Istream *self, char *s, int n) {
    self->count = 0;
    Ios *ios = iosOf(self);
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
        iosSetstate(ios, state);
    return self;
}
// ignore(n, delimiter): n of the largest int is no limit.
EXPORT THISCALL Istream *istreamIgnore(Istream *self, int n, int delimiter) {
    self->count = 0;
    Ios *ios = iosOf(self);
    if (n > 0 && prefix(self, true)) {
        while (n == 0x7fffffff || self->count < n) {
            const int c = sbumpc(ios->buffer);
            if (c == kEof) {
                iosSetstate(ios, kEofBit);
                break;
            }
            ++self->count;
            if (c == delimiter)
                break;
        }
    }
    return self;
}

// The streams' constructors and destructors.

EXPORT THISCALL Istream *istreamConstruct(Istream *self, Streambuf *buffer, unsigned, unsigned, int base) {
    if (base)
        makeBase(self, istreamVbtable);
    Ios *ios = iosOf(self);
    ios->base.vf = istreamVftable;
    self->count = 0;
    iosInit(ios, buffer);
    return self;
}
EXPORT THISCALL void istreamDestroy(Ios *ios) {
    ios->base.vf = istreamVftable;
}

namespace {
void ostreamConstruct(Ostream *self, Streambuf *buffer, bool init, int base) {
    if (base)
        makeBase(self, ostreamVbtable);
    Ios *ios = iosOf(self);
    ios->base.vf = ostreamVftable;
    if (init)
        iosInit(ios, buffer);
}
// An iostream's istream and ostream, the ios set up once.
void iostreamParts(Istream *self, Streambuf *buffer) {
    istreamConstruct(self, buffer, 0, 0, 0);
    ostreamConstruct((Ostream *)(self + 1), buffer, false, 0);
}
} // namespace

EXPORT THISCALL Istream *iostreamConstruct(Istream *self, Streambuf *buffer, int base) {
    if (base) {
        ((Ostream *)(self + 1))->vbtable = iostreamOstreamVbtable;
        makeBase(self, iostreamVbtable);
    }
    iostreamParts(self, buffer);
    iosOf(self)->base.vf = iostreamVftable;
    return self;
}
EXPORT THISCALL void iostreamDestroy(Ios *ios) {
    ios->base.vf = iostreamVftable;
}

EXPORT THISCALL Istream *ifstreamConstruct(Istream *self, const char *name, int mode, int, int base) {
    Filebuf *buffer = (Filebuf *)((char *)self + 8);
    if (base)
        makeBase(self, ifstreamVbtable);
    istreamConstruct(self, &buffer->base, 0, 0, 0);
    filebufConstruct(buffer);
    Ios *ios = iosOf(self);
    ios->base.vf = ifstreamVftable;
    if (!filebufOpen(buffer, name, mode | kIn))
        iosSetstate(ios, kFailBit);
    return self;
}
EXPORT THISCALL void ifstreamVbaseDestroy(Istream *self) {
    Ios *ios = (Ios *)((char *)self + kIfstreamIos);
    destroyIfstream(ios);
    iosDestroy(ios);
}

EXPORT THISCALL Ostream *ofstreamConstruct(Ostream *self, const char *name, int mode, int, int base) {
    Filebuf *buffer = (Filebuf *)((char *)self + 4);
    if (base)
        makeBase(self, ofstreamVbtable);
    ostreamConstruct(self, &buffer->base, true, 0);
    filebufConstruct(buffer);
    Ios *ios = iosOf(self);
    ios->base.vf = ofstreamVftable;
    if (!filebufOpen(buffer, name, mode | kOut))
        iosSetstate(ios, kFailBit);
    return self;
}
EXPORT THISCALL void ofstreamVbaseDestroy(Ostream *self) {
    Ios *ios = (Ios *)((char *)self + kOfstreamIos);
    destroyIfstream(ios);
    iosDestroy(ios);
}

EXPORT THISCALL Istream *istringstreamConstruct(Istream *self, const String *text, int mode, int base) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 8);
    if (base)
        makeBase(self, istringstreamVbtable);
    istreamConstruct(self, &buffer->base, 0, 0, 0);
    stringbufConstruct(buffer, at(text), text->len, mode | kIn);
    iosOf(self)->base.vf = istringstreamVftable;
    return self;
}
EXPORT THISCALL void istringstreamVbaseDestroy(Istream *self) {
    Ios *ios = (Ios *)((char *)self + kIstringstreamIos);
    destroyStringstream(ios);
    iosDestroy(ios);
}

EXPORT THISCALL Ostream *ostringstreamConstruct(Ostream *self, int mode, int base) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 4);
    if (base)
        makeBase(self, ostringstreamVbtable);
    ostreamConstruct(self, &buffer->base, true, 0);
    stringbufConstruct(buffer, 0, 0, mode | kOut);
    iosOf(self)->base.vf = ostringstreamVftable;
    return self;
}
EXPORT THISCALL String *ostringstreamStr(const Ostream *self, String *out) {
    stringbufStr((const Stringbuf *)((const char *)self + 4), out);
    return out;
}
EXPORT THISCALL void ostringstreamVbaseDestroy(Ostream *self) {
    Ios *ios = (Ios *)((char *)self + kOstringstreamIos);
    destroyStringstream(ios);
    iosDestroy(ios);
}

EXPORT THISCALL Istream *stringstreamConstruct(Istream *self, int mode, int base) {
    Stringbuf *buffer = (Stringbuf *)((char *)self + 0xc);
    if (base) {
        ((Ostream *)(self + 1))->vbtable = stringstreamOstreamVbtable;
        makeBase(self, stringstreamVbtable);
    }
    iostreamParts(self, &buffer->base);
    stringbufConstruct(buffer, 0, 0, mode);
    iosOf(self)->base.vf = stringstreamVftable;
    return self;
}
EXPORT THISCALL String *stringstreamStr(const Istream *self, String *out) {
    stringbufStr((const Stringbuf *)((const char *)self + 0xc), out);
    return out;
}
EXPORT THISCALL void stringstreamVbaseDestroy(Istream *self) {
    Ios *ios = (Ios *)((char *)self + kStringstreamIos);
    destroyStringstream(ios);
    iosDestroy(ios);
}

// istrstream and strstream: the games construct them inline; these are
// their destructors.
EXPORT THISCALL void strstreamDestroy(Ios *ios) {
    strstreambufDestroy((Strstreambuf *)((char *)ios - kStrstreambufBeforeIos));
}

extern "C" int __stdcall _DllMainCRTStartup(void *, unsigned reason, void *) {
    if (reason == 1) // DLL_PROCESS_ATTACH
        buildTable();
    return 1;
}
