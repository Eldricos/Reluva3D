// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the scripts' operators work out: docs/engines/gamepp/systems/scripts.md.

#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/script/easing.h"
#include "engines/gamepp/script/machine.h"

#include "common/random.h"
#include "common/text.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>

namespace reluva::gamepp {

namespace {

// Operators most types have, by their numbers.
enum : uint32_t {
    kClear = 0x0,
    kAssign = 0x5,
    kEnd = 0xa,
    kNegate = 0x14,
    kAssignNegated = 0x15,
    kNegated = 0x16,
    kMakeAbsolute = 0x1e,
    kAssignAbsolute = 0x1f,
    kAbsolute = 0x20,
    kInverse = 0x2a,
    kAddTo = 0x32,
    kAdd = 0x33,
    kSubtractFrom = 0x3c,
    kSubtract = 0x3d,
    kMultiplyBy = 0x46,
    kMultiply = 0x47,
    kDivideBy = 0x50,
    kDivide = 0x51,
    kReduceModulo = 0x5a,
    kModulo = 0x5b,
    kMultiplyByFloat = 0x64,
    kTimesFloat = 0x65,
    kDivideByFloat = 0x6e,
    kOverFloat = 0x6f,
    kTimeInterpolate = 0x79,
    kRandomBelow = 0x82,
    kRandomEitherSide = 0x83,
    kRandomBetween = 0x84,
    kUpTo = 0x8c,
    kWithin = 0x8e,
    kLimitTo = 0x91,
    kLimitBetween = 0x93,
    kLimitToPositive = 0x94, ///< A limit below 0 is as 0.
    kApproach = 0x96,
    kApproachDirectly = 0x98,
    kSmoothApproach = 0x9b,
    kSmoothApproachDirectly = 0x9d,
    kIsZero = 0xc8,
    kIsNotZero = 0xc9,
    kIsZeroOrMore = 0xd2,
    kIsNegative = 0xd3,
    kIsZeroOrLess = 0xd4,
    kIsPositive = 0xd5,
    kIsEqual = 0xdc,
    kIsNotEqual = 0xdd,
    kIsGreater = 0xe6,
    kIsLess = 0xe7,
    kIsAtLeast = 0xe8,
    kIsAtMost = 0xe9,
    kIsBetween = 0xf2,
};

constexpr size_t kAssignedAt = 4; // where what's assigned, or a second part, starts

float asFloat(uint32_t bits) {
    return std::bit_cast<float>(bits);
}
uint32_t bitsOf(float f) {
    return std::bit_cast<uint32_t>(f);
}
uint32_t bitsOf(int32_t i) {
    return uint32_t(i);
}
// As the program's compiler does it, towards zero, and safe for numbers past an int's.
int32_t whole(double d) {
    return d > INT_MIN && d < 2147483648.0 ? int32_t(d) : INT_MIN;
}

/** One operator and the parts it's given. */
class Operation {
public:
    Operation(ScriptMachine &machine, const ScriptFrame &frame, std::span<const uint32_t> words)
        : _machine(machine), _frame(frame), _words(words), type(words[3] >> 16), which(words[3] & 0xffff) {}

    /** What it's done to: the part before it. */
    uint32_t *target() { return _machine.part(_frame, _words); }
    /** The parts after it, from 0. */
    uint32_t *given(size_t index) {
        const size_t at = kAssignedAt + 3 * index;
        return at < _words.size() ? _machine.part(_frame, _words.subspan(at)) : _machine.scratch();
    }
    /** What all that follows works out as: an assignment's right side. */
    const uint32_t *rest() {
        return kAssignedAt < _words.size() ? _machine.evaluate(_frame, _words.subspan(kAssignedAt))
                                           : _machine.scratch();
    }
    const uint32_t *is(bool b) {
        uint32_t *out = _machine.scratch();
        *out = b;
        return out;
    }
    const uint32_t *value(uint32_t bits) {
        uint32_t *out = _machine.scratch();
        *out = bits;
        return out;
    }

    const uint32_t *work();

private:
    const uint32_t *workBool();
    const uint32_t *workString();
    const uint32_t *workObject();
    const uint32_t *workAngle();
    const uint32_t *workConversion();
    const uint32_t *workVector();
    const uint32_t *workMatrix();
    const uint32_t *workTransformation();
    const uint32_t *workPoint();
    const uint32_t *workRect();
    const uint32_t *workColor();
    const uint32_t *workPosition();
    const uint32_t *workFlags();
    template<typename Number>
    const uint32_t *workNumber();
    std::string joined();
    template<typename Number>
    Number randomBetween(Number low, Number high);
    template<typename Number>
    static Number approach(Number from, Number to, Number step);

    ScriptMachine &_machine;
    const ScriptFrame &_frame;
    std::span<const uint32_t> _words;

public:
    const uint32_t type;
    const uint32_t which;
};

template<typename Number>
Number Operation::randomBetween(Number low, Number high) {
    if (low > high)
        std::swap(low, high);
    if constexpr (std::is_same_v<Number, float>)
        return random::between(_machine.generator(), low, high);
    else
        return low == high
                   ? low
                   : int32_t(uint32_t(low) + random::below(_machine.generator(), uint32_t(high) - uint32_t(low)));
}

template<typename Number>
Number Operation::approach(Number from, Number to, Number step) {
    step = std::abs(step);
    if (step >= std::abs(to - from))
        return to;
    return to > from ? from + step : from - step;
}

template<typename Number>
const uint32_t *Operation::workNumber() {
    constexpr bool kIsFloat = std::is_same_v<Number, float>;
    const auto of = [](const uint32_t *p) { return std::bit_cast<Number>(*p); };
    // Whole numbers wrap, as the processor's do.
    const auto add = [](Number a, Number b) {
        if constexpr (kIsFloat)
            return a + b;
        else
            return int32_t(uint32_t(a) + uint32_t(b));
    };
    const auto subtract = [](Number a, Number b) {
        if constexpr (kIsFloat)
            return a - b;
        else
            return int32_t(uint32_t(a) - uint32_t(b));
    };
    const auto multiply = [](Number a, Number b) {
        if constexpr (kIsFloat)
            return a * b;
        else
            return int32_t(uint32_t(a) * uint32_t(b));
    };
    // By 0 gives 0 (0x64fe80).
    const auto divide = [](Number a, Number b) {
        if constexpr (kIsFloat)
            return b == 0 ? 0.0f : a / b;
        else
            return b == 0 ? 0 : int32_t(int64_t(a) / b);
    };
    const auto modulo = [](Number a, Number b) {
        if constexpr (kIsFloat)
            return b == 0 ? 0.0f : std::fmod(a, b);
        else
            return b == 0 ? 0 : int32_t(int64_t(a) % b);
    };
    const auto absolute = [&](Number a) { return a < 0 ? subtract(0, a) : a; };
    const auto store = [this](Number n) {
        uint32_t *to = target();
        *to = bitsOf(n);
        return to;
    };
    const auto within = [](Number n, Number a, Number b) {
        if (a > b)
            std::swap(a, b);
        return n <= a ? a : n >= b ? b : n;
    };
    const auto here = [&] { return of(target()); };
    switch (which) {
    case kNegate:
        return store(subtract(0, here()));
    case kAssignNegated:
        return store(subtract(0, of(rest())));
    case kNegated:
        return value(bitsOf(subtract(0, here())));
    case kMakeAbsolute:
        return store(absolute(here()));
    case kAssignAbsolute:
        return store(absolute(of(rest())));
    case kAbsolute:
        return value(bitsOf(absolute(here())));
    case kInverse:
        return value(bitsOf(divide(1, here())));
    case kAddTo: {
        const Number by = of(rest());
        return store(add(here(), by));
    }
    case kAdd:
        return value(bitsOf(add(here(), of(given(0)))));
    case kSubtractFrom: {
        const Number by = of(rest());
        return store(subtract(here(), by));
    }
    case kSubtract:
        return value(bitsOf(subtract(here(), of(given(0)))));
    case kMultiplyBy: {
        const Number by = of(rest());
        return store(multiply(here(), by));
    }
    case kMultiply:
        return value(bitsOf(multiply(here(), of(given(0)))));
    case kDivideBy: {
        const Number by = of(rest());
        return store(divide(here(), by));
    }
    case kDivide:
        return value(bitsOf(divide(here(), of(given(0)))));
    case kReduceModulo: {
        const Number by = of(rest());
        return store(modulo(here(), by));
    }
    case kModulo:
        return value(bitsOf(modulo(here(), of(given(0)))));
    case kTimeInterpolate: {
        const Number from = here();
        const Number to = of(given(0));
        const float part = _machine.part();
        if constexpr (kIsFloat)
            return value(bitsOf((to - from) * part + from));
        else
            return value(uint32_t(from) + uint32_t(whole(float(int32_t(uint32_t(to) - uint32_t(from))) * part)));
    }
    case kRandomBelow: {
        const Number below = of(rest());
        return store(below > 0 ? randomBetween<Number>(0, below) : 0);
    }
    case kRandomEitherSide: {
        const Number below = of(rest());
        return store(randomBetween<Number>(subtract(0, below), below));
    }
    case kRandomBetween: {
        const Number low = of(given(0));
        const Number high = of(given(1));
        return store(randomBetween<Number>(low, high));
    }
    case kUpTo:
        return value(bitsOf(within(here(), 0, of(given(0)))));
    case kWithin:
        return value(bitsOf(within(here(), of(given(0)), of(given(1)))));
    case kLimitTo: {
        const Number most = of(rest());
        return store(within(here(), 0, most));
    }
    case kLimitToPositive: {
        const Number most = of(rest());
        return store(most > 0 ? within(here(), 0, most) : 0);
    }
    case kLimitBetween:
        return store(within(here(), of(given(0)), of(given(1))));
    case kApproach:
        return store(approach(here(), of(given(0)), of(given(1))));
    case kSmoothApproach:
        return store(moveSmoothly(here(), of(given(0)), of(given(1))));
    case kIsZero:
        return is(here() == 0);
    case kIsNotZero:
        return is(here() != 0);
    case kIsZeroOrMore:
        return is(here() >= 0);
    case kIsNegative:
        return is(here() < 0);
    case kIsZeroOrLess:
        return is(here() <= 0);
    case kIsPositive:
        return is(here() > 0);
    case kIsEqual:
        return is(here() == of(given(0)));
    case kIsNotEqual:
        return is(here() != of(given(0)));
    case kIsGreater:
        return is(here() > of(given(0)));
    case kIsLess:
        return is(here() < of(given(0)));
    case kIsAtLeast:
        return is(here() >= of(given(0)));
    case kIsAtMost:
        return is(here() <= of(given(0)));
    case kIsBetween: {
        const Number a = of(given(0));
        const Number b = of(given(1));
        return is(here() >= std::min(a, b) && here() <= std::max(a, b));
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workBool() {
    enum : uint32_t {
        kToFalse = 0x100,
        kToTrue = 0x101,
        kNot = 0x10a,
        kAndWith = 0x114,
        kOrWith = 0x115,
        kIsFalse = 0x11e,
        kIsTrue = 0x11f,
        kBoth = 0x128,
        kEither = 0x129,
    };
    uint32_t *to = target();
    switch (which) {
    case kToFalse:
        *to = 0;
        return to;
    case kToTrue:
        *to = 1;
        return to;
    case kNot:
        *to = !*to;
        return to;
    case kAndWith: {
        const bool by = *rest() != 0;
        *to = by && *to;
        return to;
    }
    case kOrWith: {
        const bool by = *rest() != 0;
        *to = by || *to;
        return to;
    }
    case kIsFalse:
        return is(!*to);
    case kIsTrue:
        return is(*to);
    case kBoth:
        return is(*to && *given(0));
    case kEither:
        return is(*to || *given(0));
    case kIsEqual:
        return is(*to == *given(0));
    case kIsNotEqual:
        return is(*to != *given(0));
    default:
        return nullptr;
    }
}

// The texts of up to four things, each after a number for what goes before it
// (0x5f9380); 0 is none left.
std::string Operation::joined() {
    static constexpr std::array<const char *, 8> kBefore = {"", "", " ", ", ", ".  ", ":  ", "; ", "\n"};
    std::string out;
    for (size_t i = 0; i < 4; ++i) {
        const size_t at = kAssignedAt + 4 * i;
        if (at + 4 > _words.size() || !_words[at])
            break;
        if (_words[at] < kBefore.size())
            out += kBefore[_words[at]];
        const std::span<const uint32_t> part = _words.subspan(at + 1);
        const uint32_t *v = _machine.part(_frame, part);
        switch (_machine.typeOf(_frame, part)) {
        case kString:
            out += _machine.string(v);
            break;
        case kChar:
            out += char(*v);
            break;
        case kFloat:
            out += text::format("%f", double(asFloat(*v)));
            break;
        case kBool:
            out += *v ? "TRUE" : "FALSE";
            break;
        default:
            out += text::format("%d", int32_t(*v));
            break;
        }
    }
    return out;
}

const uint32_t *Operation::workString() {
    enum : uint32_t {
        kIsEmpty = 0x105,
        kJoin = 0x114,
        kAppend = 0x119,
        kBackspace = 0x128,
        kIsWhitespace = 0x132,
        kLength = 0x13c,
    };
    uint32_t *to = target();
    const std::string here = _machine.string(to);
    switch (which) {
    case kClear:
        _machine.setString(to, "");
        return to;
    case kAssign:
        _machine.setString(to, _machine.string(rest()));
        return to;
    case kIsEmpty:
        return is(here.empty());
    case kJoin:
        _machine.setString(to, joined());
        return to;
    case kAppend:
        _machine.setString(to, here + joined());
        return to;
    case kBackspace:
        _machine.setString(to, here.substr(0, here.size() - std::min<size_t>(1, here.size())));
        return to;
    case kIsWhitespace:
        return is(here.find_first_not_of(" \t\r\n\v\f") == std::string::npos);
    case kLength:
        return value(uint32_t(here.size()));
    case kIsEqual:
        return is(here == _machine.string(given(0)));
    case kIsNotEqual:
        return is(here != _machine.string(given(0)));
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workObject() {
    enum : uint32_t {
        kIsSelf = 0x10a,
        kIsNotSelf = 0x10b,
        kIsValid = 0x10f,
        kIsInvalid = 0x110,
        kToSelf = 0x11e,
        kToInvalid = 0x11f,
        kTemplateIsBootable = 0x111,
        kTemplateToInvalid = 0x129,
    };
    uint32_t *to = target();
    if (type == kTemplateID && which == kTemplateIsBootable)
        return is(_machine.templates().find(*to));
    if (type == kTemplateID && which == kTemplateToInvalid) {
        *to = ScriptMachine::kNoObject;
        return to;
    }
    switch (which) {
    case kIsSelf:
        return is(*to == _frame.object->id);
    case kIsNotSelf:
        return is(*to != _frame.object->id);
    case kIsValid:
        return is(_machine.object(*to));
    case kIsInvalid:
        return is(!_machine.object(*to));
    case kToSelf:
        *to = _frame.object->id;
        return to;
    case kToInvalid:
        *to = ScriptMachine::kNoObject;
        return to;
    case kIsEqual:
        return is(*to == *given(0));
    case kIsNotEqual:
        return is(*to != *given(0));
    default:
        return nullptr;
    }
}

// An Int's, a Float's or a Char's own, past what all numbers have.
const uint32_t *Operation::workConversion() {
    enum : uint32_t {
        kIncrement = 0x10c,
        kDecrement = 0x10d,
        kBitAnd = 0x114,
        kBitXor = 0x116,
        kFromFloat = 0x11e,
        kAddFloat = 0x11f,
        kSubtractFloat = 0x120,
        kIsEven = 0x13c,
        kIsOdd = 0x13d,
        kEitherBits = 0x147,
        kMakePoint = 0x150,
        kMakeSize = 0x151,
        kSquare = 0x10d,
        kRoot = 0x10e,
        kKeepBetween = 0x114,
        kFromInt = 0x11e,
        kAddInt = 0x11f,
        kSubtractInt = 0x120,
        kMultiplyInt = 0x121,
        kDivideInt = 0x122,
        kIsLetter = 0x128,
        kIsDigit = 0x129,
        kIsSpace = 0x12f,
        kIsEscape = 0x130,
        kIsReturn = 0x131,
        kIsBackspace = 0x134,
    };
    uint32_t *to = target();
    if (type == kChar) {
        const uint32_t lower = *to | 0x20;
        switch (which) {
        case kIsLetter:
            return is(lower >= 'a' && lower <= 'z');
        case kIsDigit:
            return is(*to >= '0' && *to <= '9');
        case kIsSpace:
            return is(*to == ' ');
        case kIsEscape:
            return is(*to == 27);
        case kIsReturn:
            return is(*to == '\r');
        case kIsBackspace:
            return is(*to == '\b');
        default:
            return nullptr;
        }
    }
    if (type == kFloat) {
        const float here = asFloat(*to);
        const auto by = [&] { return float(int32_t(*rest())); };
        const auto store = [&](float f) {
            *to = bitsOf(f);
            return to;
        };
        switch (which) {
        case kSquare: {
            const float f = asFloat(*rest());
            return store(f * f);
        }
        case kRoot:
            return store(std::sqrt(asFloat(*rest())));
        case kKeepBetween: {
            // Which limit is the lower doesn't matter (0x64e3c0).
            const float one = asFloat(*given(0));
            const float other = asFloat(*given(1));
            return store(std::clamp(here, std::min(one, other), std::max(one, other)));
        }
        case kFromInt:
            return store(by());
        case kAddInt:
            return store(here + by());
        case kSubtractInt:
            return store(here - by());
        case kMultiplyInt:
            return store(here * by());
        case kDivideInt:
            return store(here / by());
        default:
            return nullptr;
        }
    }
    switch (which) {
    case kIncrement:
        ++*to;
        return to;
    case kDecrement:
        --*to;
        return to;
    case kBitAnd: {
        const uint32_t by = *rest();
        *to &= by;
        return to;
    }
    case kBitXor: {
        const uint32_t by = *rest();
        *to ^= by;
        return to;
    }
    case kFromFloat:
        *to = uint32_t(whole(double(asFloat(*rest()))));
        return to;
    case kAddFloat:
        *to = uint32_t(whole(double(int32_t(*to)) + double(asFloat(*rest()))));
        return to;
    case kSubtractFloat:
        *to = uint32_t(whole(double(int32_t(*to)) - double(asFloat(*rest()))));
        return to;
    case kIsEven:
        return is(!(*to & 1));
    case kIsOdd:
        return is(*to & 1);
    case kEitherBits:
        return is(int32_t(*to | *given(0)) > 0);
    case kMakePoint:
    case kMakeSize: {
        uint32_t *out = _machine.scratch();
        out[0] = *to;
        out[1] = *given(0);
        return out;
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workAngle() {
    enum : uint32_t {
        kMakeBase = 0x10a,
        kFloatSine = 0x114,
        kFloatCosine = 0x115,
        kFromDegrees = 0x120,
        kFromRadians = 0x121,
        kTimesSine = 0x128,
        kTimesCosine = 0x129,
        kPitchTo = 0x13c,
        kYawTo = 0x13d,
    };
    uint32_t *to = target();
    switch (which) {
    case kMakeBase:
        *to = uint32_t(int32_t(int16_t(*to)));
        return to;
    case kFloatSine:
        *to = bitsOf(sineOf(int32_t(*rest())));
        return to;
    case kFloatCosine:
        *to = bitsOf(cosineOf(int32_t(*rest())));
        return to;
    case kFromDegrees:
        *to = uint32_t(whole(double(asFloat(*rest())) * kAnglesADegree));
        return to;
    case kFromRadians:
        *to = uint32_t(whole(double(asFloat(*rest())) * kAnglesARadian));
        return to;
    case kTimesSine:
        return value(bitsOf(asFloat(*to) * sineOf(int32_t(*given(0)))));
    case kTimesCosine:
        return value(bitsOf(asFloat(*to) * cosineOf(int32_t(*given(0)))));
    case kPitchTo:
    case kYawTo: {
        const uint32_t *a = given(0);
        const uint32_t *b = given(1);
        const float x = asFloat(b[0]) - asFloat(a[0]);
        const float y = asFloat(b[1]) - asFloat(a[1]);
        const float z = asFloat(b[2]) - asFloat(a[2]);
        *to = uint32_t(which == kYawTo ? angleOf(x, z) : angleOf(y, std::sqrt(x * x + z * z)));
        return to;
    }
    case kMultiplyByFloat:
    case kDivideByFloat: {
        const float by = asFloat(*rest());
        const double n = double(int32_t(*to));
        *to = uint32_t(whole(which == kMultiplyByFloat ? n * double(by) : n / double(by)));
        return to;
    }
    case kTimesFloat:
        return value(uint32_t(whole(double(int32_t(*to)) * double(asFloat(*given(0))))));
    case kOverFloat:
        return value(uint32_t(whole(double(int32_t(*to)) / double(asFloat(*given(0))))));
    default:
        return workNumber<int32_t>();
    }
}

const uint32_t *Operation::workVector() {
    enum : uint32_t {
        kNormalize = 0x10a,
        kFromThree = 0x10b,
        kFromVectorAndThree = 0x10c,
        kNormal = 0x11f,
        kSquaredLength = 0x129,
        kLength = 0x12a,
        kInverseLength = 0x12b,
    };
    using Three = std::array<float, 3>;
    const auto of = [](const uint32_t *p) { return Three{asFloat(p[0]), asFloat(p[1]), asFloat(p[2])}; };
    const auto keep = [](uint32_t *p, const Three &v) {
        for (size_t i = 0; i < 3; ++i)
            p[i] = bitsOf(v[i]);
        return p;
    };
    const auto each = [&](const Three &a, const Three &b, auto does) {
        return Three{does(a[0], b[0]), does(a[1], b[1]), does(a[2], b[2])};
    };
    const auto plus = [](float a, float b) { return a + b; };
    const auto minus = [](float a, float b) { return a - b; };
    const auto squared = [](const Three &v) { return v[0] * v[0] + v[2] * v[2] + v[1] * v[1]; };
    const auto scaled = [](const Three &v, float by) { return Three{v[0] * by, v[1] * by, v[2] * by}; };
    const auto normal = [&](const Three &v) {
        const float length = std::sqrt(squared(v));
        return length > 0 ? scaled(v, 1 / length) : v;
    };
    uint32_t *to = target();
    const Three here = of(to);
    switch (which) {
    case kNegate:
        return keep(to, scaled(here, -1));
    case kAssignNegated:
        return keep(to, scaled(of(rest()), -1));
    case kAddTo:
        return keep(to, each(here, of(rest()), plus));
    case kAdd:
        return keep(_machine.scratch(), each(here, of(given(0)), plus));
    case kSubtractFrom:
        return keep(to, each(here, of(rest()), minus));
    case kSubtract:
        return keep(_machine.scratch(), each(here, of(given(0)), minus));
    case kMultiplyByFloat:
        return keep(to, scaled(here, asFloat(*rest())));
    case kTimesFloat:
        return keep(_machine.scratch(), scaled(here, asFloat(*given(0))));
    case kDivideByFloat:
        return keep(to, scaled(here, 1 / asFloat(*rest())));
    case kOverFloat:
        return keep(_machine.scratch(), scaled(here, 1 / asFloat(*given(0))));
    case kTimeInterpolate:
        return keep(_machine.scratch(),
                    each(here, of(given(0)), [&](float a, float b) { return (b - a) * _machine.part() + a; }));
    case kApproachDirectly:
    case kSmoothApproachDirectly: {
        const Three end = of(given(0));
        const Three steps = scaled(normal(each(end, here, minus)), asFloat(*given(1)));
        Three out;
        for (size_t i = 0; i < 3; ++i)
            out[i] = which == kApproachDirectly ? approach(here[i], end[i], steps[i])
                                                : moveSmoothly(here[i], end[i], steps[i]);
        return keep(to, out);
    }
    case kSmoothApproach: {
        const Three steps = of(given(1));
        const Three end = of(given(0));
        return keep(to, {moveSmoothly(here[0], end[0], steps[0]), moveSmoothly(here[1], end[1], steps[1]),
                         moveSmoothly(here[2], end[2], steps[2])});
    }
    case kRandomEitherSide: {
        const Three most = of(rest());
        Three out;
        for (size_t i = 0; i < 3; ++i)
            out[i] = randomBetween(-most[i], most[i]);
        return keep(to, out);
    }
    case kIsZero:
        return is(here == Three{});
    case kIsNotZero:
        return is(here != Three{});
    case kIsEqual:
        return is(here == of(given(0)));
    case kIsNotEqual:
        return is(here != of(given(0)));
    case kNormalize:
        return keep(to, normal(here));
    case kFromThree:
        return keep(to, {asFloat(*given(0)), asFloat(*given(1)), asFloat(*given(2))});
    case kFromVectorAndThree:
        return keep(to, each(of(given(0)), {asFloat(*given(1)), asFloat(*given(2)), asFloat(*given(3))}, plus));
    case kNormal:
        return keep(_machine.scratch(), normal(here));
    case kSquaredLength:
        return value(bitsOf(squared(here)));
    case kLength:
        return value(bitsOf(std::sqrt(squared(here))));
    case kInverseLength:
        return value(bitsOf(1 / std::sqrt(squared(here))));
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workMatrix() {
    enum : uint32_t { kFromAngles = 0x10b, kRotate = 0x11f };
    uint32_t *to = target();
    switch (which) {
    case kMultiplyByFloat: {
        const float by = asFloat(*rest());
        for (size_t i = 0; i < 9; ++i)
            to[i] = bitsOf(asFloat(to[i]) * by);
        return to;
    }
    case kFromAngles: {
        const auto m = turned(int32_t(*given(0)), int32_t(*given(1)), int32_t(*given(2)));
        for (size_t i = 0; i < m.size(); ++i)
            to[i] = bitsOf(m[i]);
        return to;
    }
    case kRotate: {
        const uint32_t *m = given(0);
        uint32_t *out = _machine.scratch();
        for (size_t i = 0; i < 3; ++i)
            out[i] = bitsOf(asFloat(m[i]) * asFloat(to[0]) + asFloat(m[i + 3]) * asFloat(to[1]) +
                            asFloat(m[i + 6]) * asFloat(to[2]));
        return out;
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workTransformation() {
    enum : uint32_t {
        kIdentity = 0x10a,
        kFromPlaceAndAngles = 0x10c,
        kLookAt = 0x10d,
        kMoveAfter = 0x11e,
        kMoveBefore = 0x128,
        kTransform = 0x137,
    };
    constexpr size_t kPlace = 9;
    uint32_t *to = target();
    // Where a vector is once turned and moved.
    const auto placed = [](const uint32_t *t, const uint32_t *v, uint32_t *out) {
        std::array<uint32_t, 3> moved;
        for (size_t i = 0; i < 3; ++i)
            moved[i] = bitsOf(asFloat(t[i]) * asFloat(v[0]) + asFloat(t[i + 3]) * asFloat(v[1]) +
                              asFloat(t[i + 6]) * asFloat(v[2]) + asFloat(t[i + kPlace]));
        std::copy(moved.begin(), moved.end(), out);
    };
    switch (which) {
    case kIdentity: {
        const ScriptValue one = *constantOf(kTransformation, 1);
        std::copy_n(one.begin(), wordsOf(kTransformation), to);
        return to;
    }
    case kFromPlaceAndAngles: {
        const uint32_t *place = given(0);
        const auto m = turned(int32_t(*given(1)), int32_t(*given(2)), int32_t(*given(3)));
        for (size_t i = 0; i < m.size(); ++i)
            to[i] = bitsOf(m[i]);
        std::copy_n(place, 3, to + kPlace);
        return to;
    }
    case kLookAt: {
        // From one place to another, and a roll (0x5fad50).
        std::array<float, 3> from{};
        std::array<float, 3> ahead{};
        const uint32_t *eye = given(0);
        const uint32_t *at = given(1);
        const int32_t roll = int32_t(*given(2));
        for (size_t i = 0; i < 3; ++i) {
            from[i] = asFloat(eye[i]);
            ahead[i] = asFloat(at[i]) - from[i];
        }
        const auto m = facing(ahead, roll);
        for (size_t i = 0; i < m.size(); ++i)
            to[i] = bitsOf(m[i]);
        for (size_t i = 0; i < 3; ++i)
            to[kPlace + i] = bitsOf(from[i]);
        return to;
    }
    case kMoveAfter: {
        const uint32_t *by = given(0);
        uint32_t *out = _machine.scratch();
        std::copy_n(to, kPlace + 3, out);
        for (size_t i = 0; i < 3; ++i)
            out[kPlace + i] = bitsOf(asFloat(out[kPlace + i]) + asFloat(by[i]));
        return out;
    }
    case kMoveBefore: {
        const uint32_t *t = given(0);
        uint32_t *out = _machine.scratch();
        std::copy_n(t, kPlace, out);
        placed(t, to, out + kPlace);
        return out;
    }
    case kTransform: {
        uint32_t *out = _machine.scratch();
        placed(given(0), to, out);
        return out;
    }
    default:
        return nullptr;
    }
}

// A Point's and a Size's.
const uint32_t *Operation::workPoint() {
    enum : uint32_t {
        kPointAddSize = 0x10a,
        kPointSubtractSize = 0x10b,
        kPointPlusSize = 0x114,
        kPointMinusSize = 0x115,
        kPointMinusPoint = 0x116,
        kPointFromTwo = 0x11e,
        kSizeFromTwo = 0x10a,
    };
    uint32_t *to = target();
    const auto sum = [&](uint32_t *out, const uint32_t *by, bool subtract) {
        const uint32_t x = subtract ? to[0] - by[0] : to[0] + by[0];
        const uint32_t y = subtract ? to[1] - by[1] : to[1] + by[1];
        out[0] = x;
        out[1] = y;
        return out;
    };
    if (which == (type == kSize ? uint32_t(kSizeFromTwo) : uint32_t(kPointFromTwo))) {
        const uint32_t x = *given(0);
        const uint32_t y = *given(1);
        to[0] = x;
        to[1] = y;
        return to;
    }
    switch (which) {
    case kAddTo:
    case kPointAddSize:
        return sum(to, rest(), false);
    case kSubtractFrom:
    case kPointSubtractSize:
        return sum(to, rest(), true);
    case kAdd:
    case kPointPlusSize:
        return sum(_machine.scratch(), given(0), false);
    case kSubtract:
    case kPointMinusSize:
    case kPointMinusPoint:
        return sum(_machine.scratch(), given(0), true);
    case kMultiplyByFloat:
    case kTimesFloat:
    case kDivideByFloat:
    case kOverFloat: {
        const bool kept = which == kMultiplyByFloat || which == kDivideByFloat;
        const bool divide = which == kDivideByFloat || which == kOverFloat;
        const double by = asFloat(*(kept ? rest() : given(0)));
        uint32_t *out = kept ? to : _machine.scratch();
        for (size_t i = 0; i < 2; ++i)
            out[i] = uint32_t(whole(int32_t(to[i]) * (divide ? 1 / by : by)));
        return out;
    }
    case kIsZero:
        return is(!to[0] && !to[1]);
    case kIsNotZero:
        return is(to[0] || to[1]);
    case kIsEqual:
    case kIsNotEqual: {
        const uint32_t *other = given(0);
        return is((to[0] == other[0] && to[1] == other[1]) == (which == kIsEqual));
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workRect() {
    enum : uint32_t {
        kFromSides = 0x10a,
        kFromCornerAndSize = 0x10b,
        kFromCorners = 0x10c,
        kFromPointAndSize = 0x10d,
        kMoveBy = 0x120,
        kMoveBack = 0x121,
        kExpandBy = 0x128,
        kExpandByTwo = 0x12c,
        kShrinkByTwo = 0x12d,
        kAddPoint = 0x132,
        kSubtractPoint = 0x133,
        kExpanded = 0x150,
        kIsPositiveRect = 0x164,
        kHasPoint = 0x165,
        kCollides = 0x178,
    };
    uint32_t *to = target();
    // Its left, top, right and bottom sides moved.
    const auto grow = [&](uint32_t *out, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom) {
        const ScriptValue moved = {to[0] + left, to[1] + top, to[2] + right, to[3] + bottom};
        std::copy_n(moved.begin(), 4, out);
        return out;
    };
    const auto side = [](const uint32_t *r, size_t i) { return int32_t(r[i]); };
    switch (which) {
    case kFromSides:
    case kFromCornerAndSize: {
        const bool size = which == kFromCornerAndSize;
        const uint32_t left = *given(0);
        const uint32_t top = *given(1);
        const uint32_t right = *given(2) + (size ? left : 0);
        const uint32_t bottom = *given(3) + (size ? top : 0);
        const ScriptValue sides = {left, top, right, bottom};
        std::copy_n(sides.begin(), 4, to);
        return to;
    }
    case kFromCorners:
    case kFromPointAndSize: {
        const bool size = which == kFromPointAndSize;
        const uint32_t *a = given(0);
        const uint32_t *b = given(1);
        const ScriptValue sides = {a[0], a[1], b[0] + (size ? a[0] : 0), b[1] + (size ? a[1] : 0)};
        std::copy_n(sides.begin(), 4, to);
        return to;
    }
    case kMoveBy:
    case kAddPoint: {
        const uint32_t *by = rest();
        return grow(to, by[0], by[1], by[0], by[1]);
    }
    case kMoveBack:
    case kSubtractPoint: {
        const uint32_t *by = rest();
        return grow(to, 0 - by[0], 0 - by[1], 0 - by[0], 0 - by[1]);
    }
    case kExpandBy: {
        const uint32_t *by = rest();
        return grow(to, 0 - by[0], 0 - by[1], by[0], by[1]);
    }
    case kExpandByTwo:
    case kShrinkByTwo: {
        const uint32_t sign = which == kExpandByTwo ? 1 : UINT32_MAX;
        const uint32_t x = *given(0) * sign;
        const uint32_t y = *given(1) * sign;
        return grow(to, 0 - x, 0 - y, x, y);
    }
    case kExpanded: {
        const uint32_t *by = given(0);
        return grow(_machine.scratch(), 0 - by[0], 0 - by[1], by[0], by[1]);
    }
    case kTimeInterpolate: {
        const uint32_t *end = given(0);
        uint32_t *out = _machine.scratch();
        for (size_t i = 0; i < 4; ++i)
            out[i] = to[i] + uint32_t(whole(float(int32_t(end[i] - to[i])) * _machine.part()));
        return out;
    }
    case kIsZero:
        return is(std::all_of(to, to + 4, [](uint32_t s) { return s == 0; }));
    case kIsNotZero:
        return is(std::any_of(to, to + 4, [](uint32_t s) { return s != 0; }));
    case kIsEqual:
        return is(std::equal(to, to + 4, given(0)));
    case kIsPositiveRect:
        return is(side(to, 0) < side(to, 2) && side(to, 1) < side(to, 3));
    case kHasPoint: {
        // The point is what's before the operator (0x60a470).
        const uint32_t *r = given(0);
        return is(side(to, 0) >= side(r, 0) && side(to, 1) >= side(r, 1) && side(to, 0) < side(r, 2) &&
                  side(to, 1) < side(r, 3));
    }
    case kCollides: {
        const uint32_t *b = given(0);
        return is(side(to, 0) <= side(b, 2) && side(to, 2) >= side(b, 0) && side(to, 1) <= side(b, 3) &&
                  side(to, 3) >= side(b, 1));
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::workColor() {
    constexpr size_t kAlpha = 3;
    enum : uint32_t {
        kTimes = 0x47,
        kTimesNumber = 0x64,
        kFromThree = 0x10a,
        kFromFour = 0x10b,
        kSetRed = 0x114,
        kSetAlpha = 0x117,
    };
    // A share of a hundred: 127 of the colours, 255 of the alpha.
    const auto channel = [](size_t which, uint32_t percent) {
        const double scale = double(which == 3 ? 2.55f : 1.27f);
        return (uint32_t(whole(double(asFloat(percent)) * scale)) & 0xff) << (which * 8);
    };
    uint32_t *to = target();
    // Each of the four on its own.
    const auto four = [](uint32_t a, uint32_t b, auto does) {
        uint32_t out = 0;
        for (size_t i = 0; i < 4; ++i)
            out |= (uint32_t(does(int32_t(a >> (i * 8) & 0xff), int32_t(b >> (i * 8) & 0xff), i)) & 0xff) << (i * 8);
        return out;
    };
    switch (which) {
    case kFromThree:
    case kFromFour: {
        uint32_t c = which == kFromThree ? 0xff000000 : 0;
        for (size_t i = 0; i < (which == kFromThree ? 3u : 4u); ++i)
            c |= channel(i, *given(i));
        *to = c;
        return to;
    }
    case kTimes:
        return value(
            four(*to, *given(0), [](int32_t a, int32_t b, size_t i) { return a * b >> (i == kAlpha ? 8 : 7); }));
    case kTimesNumber: {
        const float by = asFloat(*rest());
        *to = four(*to, 0, [&](int32_t a, int32_t, size_t i) {
            return i == kAlpha ? std::clamp(whole(float(a) * by), 0, 0xff)
                               : std::clamp(whole(float(int8_t(a)) * by), -0x80, 0x7f);
        });
        return to;
    }
    case kTimeInterpolate: {
        const float part = _machine.part();
        return value(
            four(*to, *given(0), [&](int32_t a, int32_t b, size_t) { return a + whole(float(b - a) * part); }));
    }
    case kApproach:
    case kSmoothApproach: {
        const uint32_t by = *given(1);
        *to = four(*to, *given(0), [&](int32_t a, int32_t b, size_t i) {
            const int32_t step = int32_t(by >> (i * 8) & 0xff);
            return which == kApproach ? approach(a, b, step) : moveSmoothly(a, b, step);
        });
        return to;
    }
    case kIsEqual:
        return is(*to == *given(0));
    case kIsNotEqual:
        return is(*to != *given(0));
    default:
        break;
    }
    if (which >= kSetRed && which <= kSetAlpha) {
        const size_t i = which - kSetRed;
        *to = (*to & ~(0xffu << (i * 8))) | channel(i, *rest());
        return to;
    }
    return nullptr;
}

// A place, three angles and two sizes, each four times: as set, at this
// frame, at the last, and between the two for a picture; then what comes of
// the last.
const uint32_t *Operation::workPosition() {
    enum : uint32_t {
        kFromPlace = 0x10a,
        kFromPlaceAndAngles = 0x10b,
        kSnap = 0x10f,
        kUpdate = 0x110,
        kTransform = 0x111
    };
    constexpr size_t kAngles = 9;
    constexpr size_t kScale = 21;
    constexpr size_t kMatrix9 = 30;
    constexpr size_t kPlace = 39;
    uint32_t *p = target();
    // The numbers start four words apart.
    const auto snap = [p] {
        std::copy_n(p, 3, p + 3);
        std::copy_n(p, 3, p + 6);
        for (size_t at = kAngles; at < kMatrix9 - 1; at += 4)
            p[at + 1] = p[at + 2] = p[at];
        return p;
    };
    switch (which) {
    case kFromPlace:
    case kFromPlaceAndAngles: {
        std::array<uint32_t, 3> place{};
        std::copy_n(which == kFromPlace ? rest() : given(0), 3, place.begin());
        std::array<uint32_t, 3> angles{};
        if (which == kFromPlaceAndAngles)
            for (size_t i = 0; i < 3; ++i)
                angles[i] = *given(1 + i);
        std::copy(place.begin(), place.end(), p);
        for (size_t i = 0; i < 3; ++i)
            p[kAngles + 4 * i] = angles[i];
        p[kScale] = bitsOf(1.0f);
        p[kScale + 4] = 0;
        p[kMatrix9 - 1] = 0;
        return snap();
    }
    case kSnap:
        return snap();
    case kUpdate:
        std::copy_n(p + 3, 3, p + 6);
        std::copy_n(p, 3, p + 3);
        for (size_t at = kAngles; at < kMatrix9 - 1; at += 4) {
            p[at + 2] = p[at + 1];
            p[at + 1] = p[at];
        }
        return p;
    case kTransform: {
        const float part = _machine.part();
        const auto between = [part](uint32_t now, uint32_t last) {
            return bitsOf((asFloat(now) - asFloat(last)) * part + asFloat(last));
        };
        for (size_t at = kAngles; at < kScale; at += 4) {
            // The short way round.
            const auto turn = float(int16_t(p[at + 1] - p[at + 2])) * part;
            p[at + 3] =
                p[at + 1] == p[at + 2] ? p[at + 2] : uint32_t(int32_t(int16_t(uint32_t(whole(turn)) + p[at + 2])));
        }
        for (size_t at = kScale; at < kMatrix9 - 1; at += 4)
            p[at + 3] = between(p[at + 1], p[at + 2]);
        const auto m = turned(int32_t(p[kAngles + 3]), int32_t(p[kAngles + 7]), int32_t(p[kAngles + 11]));
        const float scale = asFloat(p[kScale + 3]);
        for (size_t i = 0; i < m.size(); ++i)
            p[kMatrix9 + i] = bitsOf(m[i] * scale);
        for (size_t i = 0; i < 3; ++i)
            p[kPlace + i] = between(p[3 + i], p[6 + i]);
        return p;
    }
    default:
        return nullptr;
    }
}

// Two words of which flags count, then two of what they are.
const uint32_t *Operation::workFlags() {
    enum : uint32_t { kMarkSelf = 0x104, kFromSelf = 0x105, kBecome = 0x114, kJoinTo = 0x115 };
    uint32_t *to = target();
    ScriptObject &self = *_frame.object;
    switch (which) {
    case kMarkSelf:
        std::copy_n(to + 2, 2, self.flags.begin());
        return to;
    case kFromSelf:
        to[0] = to[1] = UINT32_MAX;
        std::copy(self.flags.begin(), self.flags.end(), to + 2);
        return to;
    case kBecome:
    case kJoinTo: {
        const ScriptCall::Flag f = ScriptCall(_machine, _frame, type, which, _words).flag(kAssignedAt, *self.is);
        if (which == kBecome)
            std::fill_n(to, 4, 0u);
        addFlag(to, f);
        return to;
    }
    default:
        return nullptr;
    }
}

const uint32_t *Operation::work() {
    // These two and a clear are the same for all but text.
    if (which == kEnd)
        return target();
    if (type == kString)
        return workString();
    if (which == kAssign || which == kClear) {
        ScriptValue v{};
        const uint32_t words = std::min(wordsOf(type), kMostWords);
        if (which == kAssign)
            std::copy_n(rest(), words, v.begin());
        uint32_t *to = target();
        std::copy_n(v.begin(), words, to);
        return to;
    }
    switch (type) {
    case kVector:
        return workVector();
    case kMatrix:
        return workMatrix();
    case kTransformation:
        return workTransformation();
    case kPoint:
    case kSize:
        return workPoint();
    case kRect:
        return workRect();
    case kColor:
        return workColor();
    case kPosition:
        return workPosition();
    case kTemplateFlags:
        return workFlags();
    case kBool:
        return workBool();
    case kFloat: {
        const uint32_t *v = workNumber<float>();
        return v ? v : workConversion();
    }
    case kChar:
    case kInt: {
        const uint32_t *v = workNumber<int32_t>();
        return v ? v : workConversion();
    }
    case kAngle:
        return workAngle();
    case kObjectID:
    case kTemplateID:
        return workObject();
    default:
        // The types that are only a number: a key, a stage, something drawn.
        if (which == kIsEqual)
            return is(*target() == *given(0));
        return which == kIsNotEqual ? is(*target() != *given(0)) : nullptr;
    }
}

} // namespace

const uint32_t *ScriptMachine::operate(const ScriptFrame &frame, std::span<const uint32_t> words) {
    Operation operation(*this, frame, words);
    if (const uint32_t *v = operation.work())
        return v;
    if (const auto it = _operators.find({operation.type, operation.which}); it != _operators.end()) {
        ScriptCall call(*this, frame, operation.type, operation.which, words);
        if (const uint32_t *v = it->second(call))
            return v;
        return scratch();
    }
    addUnsupported(text::format("operator %x/%x", operation.type, operation.which));
    return scratch();
}

} // namespace reluva::gamepp
