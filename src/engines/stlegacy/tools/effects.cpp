// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Star Trek: Legacy command for the game's effects: every
// .fx file in Shaders\ and Shaders\PostProcess\ read as the program's D3DX
// would take it (Reluva's reader of effect text), the technique each
// Graphics Detail picks of each worked out as 0x567050 does, on cards with
// ps_2_b and with ps_2_0 (and below, for the post-process effects), and
// those held against Reluva's table of them (render/effects.h): the
// techniques, their annotations, passes, profiles, the states the table
// keeps and the textures their pixel shaders read. A line a file (-q: only
// those that differ), then summary lines that name nothing of the game's.

#include "common/text.h"
#include "devtools/tool.h"
#include "emulation/x86/directx/effect_text.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/render/effects.h"
#include "engines/stlegacy/tools/listing.h"

#include <array>
#include <cctype>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::stlegacy::listing;
using reluva::Error;
namespace stl = reluva::stlegacy;
namespace text = reluva::text;
namespace fx = reluva::x86::fx;
namespace gfx = reluva::gfx;

std::string folderOf(const std::string &path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

std::string stemOf(const std::string &path) {
    std::string name = path.substr(folderOf(path).size());
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

// An effect file: Shaders/<name>.fx, or Shaders/PostProcess/<name>.fx.
bool isEffect(const std::string &path, bool &postProcess) {
    const std::string lower = text::toLower(path);
    if (lower.size() < 3 || lower.compare(lower.size() - 3, 3, ".fx") != 0)
        return false;
    const std::string folder = folderOf(lower);
    postProcess = folder == "shaders/postprocess/";
    return folder == "shaders/" || postProcess;
}

const fx::Variable *annotation(const std::vector<fx::Variable> &list, std::string_view name) {
    for (const fx::Variable &v : list)
        if (text::equalsIgnoreCase(v.name, name))
            return &v;
    return nullptr;
}

std::optional<int> intAnnotation(const std::vector<fx::Variable> &list, std::string_view name) {
    const fx::Variable *v = annotation(list, name);
    if (!v || v->value.empty())
        return std::nullopt;
    return int(v->value[0]);
}

// Whether a card takes every pass's pixel shader (D3DX's ValidateTechnique,
// as 0x568b97 calls it; the vertex shaders are all within every card's).
bool validated(const fx::Technique &t, stl::PixelShaders shaders) {
    for (const fx::Pass &p : t.passes) {
        const std::string ps = text::toLower(p.pixelProfile);
        if ((ps == "ps_2_b" && shaders < stl::PixelShaders::kPs2b) ||
            (ps == "ps_2_0" && shaders < stl::PixelShaders::kPs20))
            return false;
        if (!ps.empty() && ps != "ps_1_1" && ps != "ps_2_0" && ps != "ps_2_b")
            return false;
    }
    return true;
}

// 0x567050's choice among the techniques the card validates: the highest
// quality at most the level's cap, the first of those on a tie; with
// none, the first validated; null where none is.
const fx::Technique *pickTechnique(const fx::Effect &e, stl::GraphicsDetail detail, stl::PixelShaders shaders) {
    const int cap = stl::detailQuality(detail);
    const fx::Technique *first = nullptr;
    const fx::Technique *best = nullptr;
    int bestQuality = -1;
    for (const fx::Technique &t : e.techniques) {
        if (!validated(t, shaders))
            continue;
        if (!first)
            first = &t;
        const std::optional<int> q = intAnnotation(t.annotations, "Quality");
        const int quality = q.value_or(0);
        if (quality <= cap && quality > bestQuality) {
            best = &t;
            bestQuality = quality;
        }
    }
    return best ? best : first;
}

std::optional<bool> boolValue(const std::string &v) {
    const std::string s = text::toLower(text::trim(v));
    if (s == "true" || s == "1")
        return true;
    if (s == "false" || s == "0")
        return false;
    return std::nullopt;
}

std::optional<int> intValue(const std::string &v) {
    const std::string s = text::trim(v);
    if (s.empty() || s.size() > 9)
        return std::nullopt;
    int n = 0;
    for (const char c : s) {
        if (!std::isdigit(uint8_t(c)))
            return std::nullopt;
        n = n * 10 + (c - '0');
    }
    return n;
}

std::optional<gfx::Blend> blendValue(const std::string &v) {
    static const std::map<std::string, gfx::Blend> kNames = {
        {"zero", gfx::Blend::kZero},          {"one", gfx::Blend::kOne},
        {"srcalpha", gfx::Blend::kSrcAlpha},  {"invsrcalpha", gfx::Blend::kOneMinusSrcAlpha},
        {"srccolor", gfx::Blend::kSrcColor},  {"invsrccolor", gfx::Blend::kOneMinusSrcColor},
        {"destcolor", gfx::Blend::kDstColor}, {"invdestcolor", gfx::Blend::kOneMinusDstColor},
        {"destalpha", gfx::Blend::kDstAlpha}, {"invdestalpha", gfx::Blend::kOneMinusDstAlpha},
    };
    const auto it = kNames.find(text::toLower(text::trim(v)));
    return it == kNames.end() ? std::nullopt : std::optional(it->second);
}

std::optional<gfx::Compare> compareValue(const std::string &v) {
    static const char *const kNames[] = {"never",   "less",     "equal",        "lessequal",
                                         "greater", "notequal", "greaterequal", "always"};
    const std::string s = text::toLower(text::trim(v));
    for (size_t i = 0; i < 8; ++i)
        if (s == kNames[i])
            return gfx::Compare(i);
    return std::nullopt;
}

// Direct3D's CW culls the faces it takes as front ones, which are
// Reluva's back ones seen the other way: kFront.
std::optional<gfx::Cull> cullValue(const std::string &v) {
    const std::string s = text::toLower(text::trim(v));
    if (s == "none")
        return gfx::Cull::kNone;
    if (s == "cw")
        return gfx::Cull::kFront;
    if (s == "ccw")
        return gfx::Cull::kBack;
    return std::nullopt;
}

std::optional<gfx::StencilOp> stencilOpValue(const std::string &v) {
    const std::string s = text::toLower(text::trim(v));
    if (s == "keep")
        return gfx::StencilOp::kKeep;
    if (s == "replace")
        return gfx::StencilOp::kReplace;
    if (s == "zero")
        return gfx::StencilOp::kZero;
    return std::nullopt;
}

// The states a pass's block sets, of those the table keeps; false, with
// `odd` naming it, for a value the table can't hold.
bool readStates(const fx::Pass &p, stl::PassStates &out, std::string &odd) {
    for (const fx::State &s : p.states) {
        const std::string n = text::toLower(s.name);
        bool ok = true;
        if (n == "alphablendenable")
            ok = bool(out.blend = boolValue(s.value));
        else if (n == "srcblend")
            ok = bool(out.src = blendValue(s.value));
        else if (n == "destblend")
            ok = bool(out.dst = blendValue(s.value));
        else if (n == "zenable")
            ok = bool(out.depthTest = boolValue(s.value));
        else if (n == "zwriteenable")
            ok = bool(out.depthWrite = boolValue(s.value));
        else if (n == "zfunc")
            ok = bool(out.depthFunc = compareValue(s.value));
        else if (n == "cullmode")
            ok = bool(out.cull = cullValue(s.value));
        else if (n == "alphatestenable")
            ok = bool(out.alphaTest = boolValue(s.value));
        else if (n == "alphafunc")
            ok = bool(out.alphaFunc = compareValue(s.value));
        else if (n == "alpharef") {
            const std::optional<int> v = intValue(s.value);
            ok = v && *v >= 0 && *v <= 255;
            if (ok)
                out.alphaRef = uint8_t(*v);
        } else if (n == "stencilenable") {
            const std::optional<bool> v = boolValue(s.value);
            ok = bool(v);
            out.stencil.enabled = v.value_or(false);
            out.stencilSets |= stl::kSetsStencilEnable;
        } else if (n == "stencilfunc") {
            const std::optional<gfx::Compare> v = compareValue(s.value);
            ok = bool(v);
            out.stencil.compare = v.value_or(gfx::Compare::kAlways);
            out.stencilSets |= stl::kSetsStencilFunc;
        } else if (n == "stencilref" || n == "stencilmask") {
            const std::optional<int> v = intValue(s.value);
            ok = v && *v >= 0 && *v <= 255;
            (n == "stencilref" ? out.stencil.ref : out.stencil.readMask) = uint8_t(v.value_or(0));
            out.stencilSets |= n == "stencilref" ? stl::kSetsStencilRef : stl::kSetsStencilMask;
        } else if (n == "stencilpass") {
            const std::optional<gfx::StencilOp> v = stencilOpValue(s.value);
            ok = bool(v);
            out.stencil.pass = v.value_or(gfx::StencilOp::kKeep);
            out.stencilSets |= stl::kSetsStencilPass;
        }
        if (!ok) {
            odd = s.name;
            return false;
        }
    }
    return true;
}

bool sameStates(const stl::PassStates &a, const stl::PassStates &b) {
    const gfx::StencilFunc &s = a.stencil;
    const gfx::StencilFunc &t = b.stencil;
    return a.blend == b.blend && a.src == b.src && a.dst == b.dst && a.depthTest == b.depthTest &&
           a.depthWrite == b.depthWrite && a.depthFunc == b.depthFunc && a.cull == b.cull &&
           a.alphaTest == b.alphaTest && a.alphaFunc == b.alphaFunc && a.alphaRef == b.alphaRef &&
           s.enabled == t.enabled && s.compare == t.compare && s.ref == t.ref && s.readMask == t.readMask &&
           s.pass == t.pass && a.stencilSets == b.stencilSets;
}

stl::PassRole roleOf(const fx::Pass &p) {
    auto set = [&](const char *name) {
        const std::optional<int> v = intAnnotation(p.annotations, name);
        return v && *v != 0;
    };
    if (set("bShadowPass"))
        return stl::PassRole::kShadow;
    if (set("bBasePass"))
        return stl::PassRole::kBase;
    if (set("bPerLightPass"))
        return stl::PassRole::kPerLight;
    return stl::PassRole::kPlain;
}

bool isWordChar(char c) {
    return std::isalnum(uint8_t(c)) || c == '_';
}

// The text between the brace at `open` and its match.
std::string_view braced(std::string_view t, size_t open, size_t &end) {
    int depth = 0;
    for (size_t i = open; i < t.size(); ++i) {
        depth += t[i] == '{' ? 1 : t[i] == '}' ? -1 : 0;
        if (depth == 0) {
            end = i + 1;
            return t.substr(open + 1, i - open - 1);
        }
    }
    end = t.size();
    return t.substr(open + 1);
}

// Each word of a text followed by an opening bracket, and where.
std::vector<std::pair<std::string, size_t>> calls(std::string_view t) {
    std::vector<std::pair<std::string, size_t>> out;
    for (size_t i = 0; i < t.size();) {
        if (!isWordChar(t[i]) || (i > 0 && isWordChar(t[i - 1]))) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < t.size() && isWordChar(t[j]))
            ++j;
        size_t k = j;
        while (k < t.size() && std::isspace(uint8_t(t[k])))
            ++k;
        if (k < t.size() && t[k] == '(')
            out.emplace_back(std::string(t.substr(i, j - i)), k);
        i = j;
    }
    return out;
}

struct Function {
    std::string params;
    std::string body;
};

// The functions of preprocessed text, by name: a type, a name, its
// parameters and a body, outside any braces.
std::map<std::string, Function> functionsOf(std::string_view t) {
    std::map<std::string, Function> out;
    int depth = 0;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '{') {
            size_t end = 0;
            braced(t, i, end);
            i = end - 1;
            continue;
        }
        if (t[i] != '(' || depth != 0)
            continue;
        // The name before it, and a type before that.
        size_t e = i;
        while (e > 0 && std::isspace(uint8_t(t[e - 1])))
            --e;
        size_t b = e;
        while (b > 0 && isWordChar(t[b - 1]))
            --b;
        if (b == e)
            continue;
        const std::string name(t.substr(b, e - b));
        size_t close = t.find(')', i);
        if (close == std::string_view::npos)
            break;
        size_t k = close + 1;
        while (k < t.size() && t[k] != '{' && t[k] != ';' && t[k] != '=' && t[k] != '(')
            ++k;
        if (k >= t.size() || t[k] != '{' || name == "compile")
            continue;
        size_t end = 0;
        const std::string_view body = braced(t, k, end);
        out[name] = {std::string(t.substr(i + 1, close - i - 1)), std::string(body)};
        i = end - 1;
    }
    return out;
}

// Splits at the commas outside brackets.
std::vector<std::string> splitTop(std::string_view s) {
    std::vector<std::string> out;
    int depth = 0;
    std::string cur;
    for (const char c : s) {
        depth += (c == '(' || c == '[' || c == '{') ? 1 : (c == ')' || c == ']' || c == '}') ? -1 : 0;
        if (c == ',' && depth == 0) {
            out.push_back(text::trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!text::trim(cur).empty())
        out.push_back(text::trim(cur));
    return out;
}

std::string lastWord(std::string_view s) {
    size_t e = s.size();
    while (e > 0 && !isWordChar(s[e - 1]))
        --e;
    size_t b = e;
    while (b > 0 && isWordChar(s[b - 1]))
        --b;
    return std::string(s.substr(b, e - b));
}

bool hasWord(std::string_view s, std::string_view w) {
    for (size_t at = s.find(w); at != std::string_view::npos; at = s.find(w, at + 1)) {
        const bool left = at == 0 || !isWordChar(s[at - 1]);
        const bool right = at + w.size() >= s.size() || !isWordChar(s[at + w.size()]);
        if (left && right)
            return true;
    }
    return false;
}

// Whether a condition of a word set true or false at compile time can't
// hold: one of words joined by && that is false (or, after !, true).
bool deadCondition(std::string_view cond, const std::map<std::string, bool> &consts) {
    if (cond.find("||") != std::string_view::npos)
        return false;
    for (const auto &[name, value] : consts) {
        if (!hasWord(cond, name))
            continue;
        const size_t at = cond.find(name);
        size_t k = at;
        while (k > 0 && std::isspace(uint8_t(cond[k - 1])))
            --k;
        const bool negated = k > 0 && cond[k - 1] == '!';
        if (negated ? value : !value)
            return true;
    }
    return false;
}

// A body with the `if` blocks a compile-time argument rules out taken
// away, their `else` kept.
std::string fold(std::string_view body, const std::map<std::string, bool> &consts) {
    std::string out;
    size_t i = 0;
    while (true) {
        size_t at = std::string_view::npos;
        for (size_t p = body.find("if", i); p != std::string_view::npos; p = body.find("if", p + 1)) {
            if (p > 0 && isWordChar(body[p - 1]))
                continue;
            size_t k = p + 2;
            while (k < body.size() && std::isspace(uint8_t(body[k])))
                ++k;
            if (k < body.size() && body[k] == '(') {
                at = p;
                break;
            }
        }
        if (at == std::string_view::npos) {
            out += body.substr(i);
            return out;
        }
        size_t open = body.find('(', at);
        int depth = 1;
        size_t j = open + 1;
        while (j < body.size() && depth) {
            depth += body[j] == '(' ? 1 : body[j] == ')' ? -1 : 0;
            ++j;
        }
        if (!deadCondition(body.substr(open + 1, j - open - 2), consts)) {
            out += body.substr(i, j - i);
            i = j;
            continue;
        }
        size_t k = j;
        while (k < body.size() && std::isspace(uint8_t(body[k])))
            ++k;
        if (k < body.size() && body[k] == '{')
            braced(body, k, k);
        else
            k = std::min(body.find(';', k), body.size() - 1) + 1;
        out += body.substr(i, at - i);
        out += ' ';
        size_t e = k;
        while (e < body.size() && std::isspace(uint8_t(body[e])))
            ++e;
        i = body.substr(e, 4) == "else" && (e + 4 >= body.size() || !isWordChar(body[e + 4])) ? e + 4 : k;
    }
}

void reach(const std::map<std::string, Function> &funcs, const std::string &body, std::set<std::string> &seen) {
    for (const auto &[name, at] : calls(body)) {
        const auto it = funcs.find(name);
        if (it == funcs.end() || !seen.insert(name).second)
            continue;
        reach(funcs, it->second.body, seen);
    }
}

// The samplers a pass's pixel shader reads (tex2D and its like), from its
// compile state: `compile ps_2_0 Name(args)`, its compile-time bools
// folded away.
std::set<std::string> samplersRead(const fx::Pass &pass, const std::map<std::string, Function> &funcs) {
    std::set<std::string> out;
    std::string compile;
    for (const fx::State &s : pass.states)
        if (text::equalsIgnoreCase(s.name, "PixelShader"))
            compile = s.value;
    const size_t open = compile.find('(');
    if (open == std::string::npos)
        return out;
    const std::string name = lastWord(std::string_view(compile).substr(0, open));
    const size_t close = compile.rfind(')');
    const auto fn = funcs.find(name);
    if (fn == funcs.end())
        return out;
    std::map<std::string, bool> consts;
    std::vector<std::string> uniforms;
    for (const std::string &p : splitTop(fn->second.params))
        if (p.rfind("uniform", 0) == 0)
            uniforms.push_back(lastWord(p));
    const std::vector<std::string> args =
        splitTop(std::string_view(compile).substr(open + 1, close == std::string::npos ? 0 : close - open - 1));
    for (size_t i = 0; i < uniforms.size() && i < args.size(); ++i)
        if (args[i] == "true" || args[i] == "false")
            consts[uniforms[i]] = args[i] == "true";
    const std::string body = fold(fn->second.body, consts);
    std::set<std::string> seen{name};
    reach(funcs, body, seen);
    std::vector<std::string> bodies{body};
    for (const std::string &f : seen)
        if (f != name)
            bodies.push_back(funcs.at(f).body);
    for (const std::string &b : bodies)
        for (const auto &[call, at] : calls(b)) {
            if (call.rfind("tex", 0) != 0 || call == "texture")
                continue;
            size_t k = at + 1;
            while (k < b.size() && std::isspace(uint8_t(b[k])))
                ++k;
            size_t e = k;
            while (e < b.size() && isWordChar(b[e]))
                ++e;
            if (e > k)
                out.insert(b.substr(k, e - k));
        }
    return out;
}

// What the picks of one level on one card add up to.
struct Picked {
    size_t drawing = 0; // effects whose pick has passes
    size_t passes = 0;
    size_t states = 0;
    size_t samplers = 0;
};

struct Totals {
    size_t read = 0;
    size_t postProcess = 0;
    size_t failed = 0;
    size_t differ = 0;
    size_t techniques = 0;
    size_t patched = 0;      // as 1.2 has them
    size_t otherOn20 = 0;    // effects whose pick on ps_2_0 differs from ps_2_b's at some level
    size_t emptyBelow20 = 0; // post-process effects picking an empty technique below ps_2_0
    size_t noneBelow20 = 0;  // and those with none to pick
    std::array<Picked, stl::kGraphicsDetailCount> picked{};
    std::set<std::string> found;
};

const char *roleName(stl::PassRole r) {
    static const char *const kNames[] = {"plain", "base", "per-light", "shadow"};
    return kNames[size_t(r)];
}

// What of a technique the file has differs from the table's, each
// difference prefixed by `where`; its sums added to `sums`.
void compareTechnique(const fx::Technique &t, const stl::EffectTechnique &want, bool patched,
                      const std::map<std::string, Function> &funcs, const std::string &where,
                      std::vector<std::string> &diffs, Picked *sums) {
    const std::optional<int> q = intAnnotation(t.annotations, "Quality");
    if (t.name != want.name)
        diffs.push_back(where + "technique " + t.name + ", not " + want.name);
    if (q.value_or(-1) != stl::techniqueQuality(want, patched))
        diffs.push_back(where +
                        text::format("quality %d, not %d", q.value_or(-1), stl::techniqueQuality(want, patched)));
    const fx::Variable *format = annotation(t.annotations, "Mad3D_VertexFormat");
    if (!format || format->text != want.vertexFormat)
        diffs.push_back(where + "another vertex format");
    if (t.passes.size() != want.passCount)
        diffs.push_back(where + text::format("%zu passes, not %u", t.passes.size(), want.passCount));
    if (sums)
        sums->drawing += !t.passes.empty();
    for (size_t i = 0; i < t.passes.size() && i < want.passCount; ++i) {
        const fx::Pass &p = t.passes[i];
        const stl::EffectPass &pass = want.passes[i];
        const std::string at = where + text::format("pass %zu: ", i);
        if (sums) {
            ++sums->passes;
            sums->states += p.states.size();
        }
        if (p.name != pass.name)
            diffs.push_back(at + "named " + p.name);
        if (roleOf(p) != pass.role)
            diffs.push_back(at + roleName(roleOf(p)) + ", not " + roleName(pass.role));
        if (p.vertexProfile != pass.vertexProfile || p.pixelProfile != pass.pixelProfile)
            diffs.push_back(at + "profiles " + p.vertexProfile + "/" + p.pixelProfile);
        stl::PassStates got;
        std::string odd;
        if (!readStates(p, got, odd))
            diffs.push_back(at + "a value of " + odd + " not read");
        else if (!sameStates(got, pass.states))
            diffs.push_back(at + "other states");
        const size_t n = p.pixelProfile.empty() ? pass.textureCount : samplersRead(p, funcs).size();
        if (sums)
            sums->samplers += n;
        if (n != pass.textureCount)
            diffs.push_back(at + text::format("%zu textures read, not %u", n, pass.textureCount));
    }
}

// What of an effect's picks differs from the table's, at every level on
// every card; empty when nothing does. `picks` gets ps_2_b's, by level.
std::string compare(const fx::Effect &e, const stl::EffectInfo &info, bool postProcess,
                    const std::map<std::string, Function> &funcs, Totals &totals, std::string &picks) {
    std::vector<std::string> diffs;
    // As 1.0's and 1.1's files have it, or as 1.2's: never some of each.
    const bool patched = info.techniques12 && e.techniques.size() == info.techniques12;
    const unsigned techniques = patched ? info.techniques12 : info.techniques;
    totals.patched += patched;
    totals.techniques += e.techniques.size();
    if (e.techniques.size() != techniques)
        diffs.push_back(text::format("%zu techniques, not %u", e.techniques.size(), techniques));
    if (postProcess != info.postProcess)
        diffs.push_back("in the other folder");
    using stl::PixelShaders;
    std::set<const stl::EffectTechnique *> compared;
    bool other20 = false;
    for (const PixelShaders shaders : {PixelShaders::kPs2b, PixelShaders::kPs20, PixelShaders::kPs11}) {
        // Below ps_2_0 the table holds the post-process effects' alone.
        if (shaders == PixelShaders::kPs11 && !info.postProcess)
            continue;
        for (size_t l = 0; l < stl::kGraphicsDetailCount; ++l) {
            const auto detail = stl::GraphicsDetail(l);
            const fx::Technique *got = pickTechnique(e, detail, shaders);
            const stl::EffectTechnique *want = stl::chooseTechnique(info, detail, shaders, patched);
            const char *card = shaders == PixelShaders::kPs2b   ? ""
                               : shaders == PixelShaders::kPs20 ? "ps_2_0 "
                                                                : "ps_1_1 ";
            const std::string where = std::string(card) + stl::graphicsDetailName(detail) + "'s ";
            if (shaders == PixelShaders::kPs2b)
                picks += (l ? ", " : "") + std::string(got ? got->name.c_str() : "none");
            if (shaders == PixelShaders::kPs20 && got != pickTechnique(e, detail, PixelShaders::kPs2b))
                other20 = true;
            if (shaders == PixelShaders::kPs11 && l == 0) {
                totals.noneBelow20 += !got;
                totals.emptyBelow20 += got && got->passes.empty();
            }
            if (!got || !want) {
                if (got || want)
                    diffs.push_back(where + (got ? "technique " + got->name + ", the table none"
                                                 : "none, the table " + std::string(want->name)));
                continue;
            }
            Picked *sums = shaders == PixelShaders::kPs2b ? &totals.picked[l] : nullptr;
            // Each technique held against the file once; the sums at each level.
            std::vector<std::string> d;
            compareTechnique(*got, *want, patched, funcs, where, d, sums);
            if (compared.insert(want).second)
                diffs.insert(diffs.end(), d.begin(), d.end());
        }
    }
    totals.otherOn20 += other20;
    std::string out;
    for (const std::string &d : diffs)
        out += (out.empty() ? "" : "; ") + d;
    return out;
}

int cmdEffects(int argc, char **argv) {
    Options opt;
    if (!parseOptions(argc, argv, "effects <game folder> [effect] [-q]", opt))
        return 2;
    stl::GameFiles files;
    if (!openFiles(opt, files))
        return 1;
    Totals totals;
    for (const std::string &path : files.files()) {
        bool postProcess = false;
        if (!isEffect(path, postProcess) || (opt.name && !text::equalsIgnoreCase(stemOf(path), opt.name)))
            continue;
        std::vector<uint8_t> data;
        Error err = files.read(path, data);
        std::string preprocessed;
        const std::string folder = folderOf(path);
        const fx::Include include = [&](const std::string &name, bool) -> std::optional<std::string> {
            const std::optional<std::string> found = files.find(folder + name);
            std::vector<uint8_t> bytes;
            if (!found || files.read(*found, bytes))
                return std::nullopt;
            return std::string(asText(bytes));
        };
        // The PC's text: _WIN32 set, as the effects' own #ifdefs take it
        // (inferred; their other branch is the Xbox's).
        if (!err)
            err = fx::preprocess(std::string(asText(data)), {{"_WIN32", "1"}}, include, preprocessed);
        fx::Effect effect;
        if (!err)
            err = fx::parse(preprocessed, effect);
        if (err) {
            ++totals.failed;
            report(opt, path, err.message, true);
            continue;
        }
        ++totals.read;
        totals.postProcess += postProcess;
        const std::string name = stemOf(path);
        const stl::EffectInfo *info = stl::findEffect(name);
        if (!info) {
            ++totals.differ;
            report(opt, path, "not in the table", true);
            continue;
        }
        totals.found.insert(info->name);
        std::string picks;
        const std::string diff = compare(effect, *info, postProcess, functionsOf(preprocessed), totals, picks);
        if (!diff.empty())
            ++totals.differ;
        report(
            opt, path,
            diff.empty()
                ? text::format("Low to Very High: %s, as the table%s", picks.c_str(),
                               info->techniques12 && effect.techniques.size() == info->techniques12 ? " (1.2's)" : "")
                : diff,
            !diff.empty());
    }
    size_t missing = 0;
    for (const stl::EffectInfo &e : stl::effects())
        if (!opt.name && !totals.found.count(e.name)) {
            ++missing;
            std::printf("  %s: in the table, not found\n", e.name);
        }
    std::printf("effects: %zu read (%zu post-process), %zu techniques\n", totals.read, totals.postProcess,
                totals.techniques);
    for (size_t l = 0; l < stl::kGraphicsDetailCount; ++l) {
        const Picked &p = totals.picked[l];
        std::printf("effects: %s's: %zu with passes, %zu passes, %zu states, %zu textures read\n",
                    stl::graphicsDetailName(stl::GraphicsDetail(l)), p.drawing, p.passes, p.states, p.samplers);
    }
    std::printf("effects: on ps_2_0, %zu picked otherwise at some level; below it, of the post-process effects, %zu "
                "empty and %zu with none\n",
                totals.otherOn20, totals.emptyBelow20, totals.noneBelow20);
    std::printf("effects: %zu as patch 1.2 has them; %zu differ from the table, %zu of it not found, %zu failed\n",
                totals.patched, totals.differ, missing, totals.failed);
    return totals.failed || totals.differ || missing ? 1 : 0;
}

const Commands kCommands("stlegacy",
                         {
                             {"effects", "<game folder> [effect] [-q]",
                              "read every effect and hold the technique each Graphics Detail picks of each, on cards "
                              "with ps_2_b and ps_2_0, against Reluva's table of them: passes, profiles, states and "
                              "textures read",
                              cmdEffects},
                         });

} // namespace
