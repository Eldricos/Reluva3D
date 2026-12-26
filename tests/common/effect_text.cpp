// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The reader of effects' text D3DXCreateEffect uses
// (docs/common/x86/d3dx9.md): the preprocessor, and the parameters,
// annotations, techniques and passes read from effects written here.
//
//   reluva-tests common.unit.effect_text

#include "emulation/x86/directx/effect_text.h"

#include "tests/support/test.h"

#include <bit>
#include <filesystem>
#include <map>
#include <string>

using namespace reluva;
using namespace reluva::x86;

namespace {

std::string preprocessed(const std::string &text, const std::map<std::string, std::string> &files = {}) {
    std::string out;
    const fx::Include include = [&](const std::string &name, bool) -> std::optional<std::string> {
        const auto it = files.find(name);
        return it == files.end() ? std::nullopt : std::optional<std::string>(it->second);
    };
    const Error e = fx::preprocess(text, {{"OUTSIDE", "7"}}, include, out);
    CHECK(!e);
    // Without line ends, for comparing.
    std::string flat;
    for (char c : out)
        if (c != '\n')
            flat += c;
    return flat;
}

std::string squeezed(const std::string &s) {
    std::string out;
    for (char c : s)
        if (c != ' ' && c != '\t')
            out += c;
    return out;
}

void testPreprocessor() {
    // Macros with and without arguments, one over lines joined by a
    // backslash, and one used inside another.
    CHECK(squeezed(preprocessed("#define TWO 2\n"
                                "#define ADD(a, b) ((a) + (b))\n"
                                "#define LONG(x) x \\\n  = x\n"
                                "int i = ADD(TWO, OUTSIDE); LONG(y);\n")) == "inti=((2)+(7));y=y;");
    // A macro that names itself isn't expanded again; # and ## work as C's.
    CHECK(squeezed(preprocessed(
              "#define SELF SELF + 1\n#define STR(x) #x\n#define CAT(a, b) a##b\nSELF STR(hi) CAT(ab, cd)\n")) ==
          "SELF+1\"hi\"abcd");
    // Conditions: #ifdef, #ifndef, #if with defined() and arithmetic, #elif, #else.
    CHECK(squeezed(preprocessed("#ifdef OUTSIDE\na\n#else\nb\n#endif\n"
                                "#ifndef NOPE\nc\n#endif\n"
                                "#if defined(NOPE) || OUTSIDE * 2 == 14\nd\n#elif 1\ne\n#else\nf\n#endif\n"
                                "#if 0\n#if 1\ng\n#endif\n#elif OUTSIDE > 8\nh\n#else\ni\n#endif\n")) == "acdi");
    // Comments go, strings stay as they are; an include's text comes in place.
    CHECK(squeezed(preprocessed("/* a\ncomment */ x // the rest\n#include \"Part.fxh\"\nstring s = \"// kept\";\n",
                                {{"Part.fxh", "#define FROM_PART 3\nint p = FROM_PART;\n"}})) ==
          "xintp=3;strings=\"//kept\";");
    std::string out;
    const fx::Include none = [](const std::string &, bool) { return std::nullopt; };
    CHECK(fx::preprocess("#include \"missing.fxh\"\n", {}, none, out).message.find("missing.fxh") != std::string::npos);
    CHECK(fx::preprocess("#if 1\nx\n", {}, none, out));
    CHECK(fx::preprocess("\n#error stop here\n", {}, none, out).message.find("line 2") != std::string::npos);
}

float floatOf(uint32_t w) {
    return std::bit_cast<float>(w);
}

void testDeclarations() {
    const std::string text = R"(
static const int kCount = 3;
float4x4 g_mWorld : World;
row_major float3x4 g_mBones[kCount] : Bones;
float4 g_vColour : Diffuse <string UIName = "Colour"; float UIMin = -1.5;> = {0.5, 1, -2, 3.25f};
float g_fNone;
float g_fExpr = 1.0 / 512;
int g_iLights = 4;
bool g_bOn = true;
DWORD g_dwWord = 0x10;
string g_sName = "named";
static float s_fHidden = 2;
struct Light { float3 position; float4 colour; };
Light g_lights[2] : Lights;
texture g_tDiffuse : DiffuseMap;
sampler2D g_sDiffuse = sampler_state { Texture = <g_tDiffuse>; MinFilter = Linear; AddressU[0] = Wrap; };
float4 Shade(float2 uv : TEXCOORD0) : COLOR { return tex2D(g_sDiffuse, uv) * g_vColour; }
void Move(inout float4 p) { p = mul(p, g_mWorld); }
technique Best <string Mad3D_VertexFormat = "P3N3T2"; int Quality = 2;>
{
    pass First <int Order = 1;> { VertexShader = compile vs_2_0 Move(); PixelShader = compile ps_2_b Shade(); ZEnable = true; }
    pass { ZWriteEnable = false; }
}
technique Plain { pass P0 { PixelShader = compile ps_1_1 Shade(); } }
technique Empty <int Quality = 0;> { }
)";
    fx::Effect e;
    const Error error = fx::parse(text, e);
    CHECK(!error);
    if (error)
        return;
    CHECK(e.parameters.size() == 12 && e.techniques.size() == 3 && e.functions == 2);
    const auto find = [&](const std::string &name) -> const fx::Variable & {
        for (const fx::Variable &v : e.parameters)
            if (v.name == name)
                return v;
        test::fail("no parameter " + name);
        return e.parameters.front();
    };
    const fx::Variable &world = find("g_mWorld");
    CHECK(world.cls == fx::Class::kMatrixColumns && world.rows == 4 && world.columns == 4 && world.semantic == "World");
    const fx::Variable &bones = find("g_mBones");
    CHECK(bones.cls == fx::Class::kMatrixRows && bones.elements == 3 && bones.rows == 3 && bones.columns == 4);
    CHECK(bones.bytes() == 3 * 12 * 4);
    const fx::Variable &colour = find("g_vColour");
    CHECK(colour.cls == fx::Class::kVector && colour.columns == 4 && colour.annotations.size() == 2);
    CHECK(colour.annotations[0].type == fx::Type::kString && colour.annotations[0].text == "Colour");
    CHECK(floatOf(colour.annotations[1].value[0]) == -1.5f);
    CHECK(floatOf(colour.value[0]) == 0.5f && floatOf(colour.value[2]) == -2.0f && floatOf(colour.value[3]) == 3.25f);
    CHECK(find("g_fNone").value.size() == 1 && find("g_fNone").value[0] == 0);
    CHECK(!find("g_fExpr").valueRead); // an expression isn't worked out
    CHECK(find("g_iLights").type == fx::Type::kInt && find("g_iLights").value[0] == 4);
    CHECK(find("g_bOn").type == fx::Type::kBool && find("g_bOn").value[0] == 1);
    CHECK(find("g_dwWord").type == fx::Type::kInt && find("g_dwWord").value[0] == 16);
    CHECK(find("g_sName").text == "named");
    const fx::Variable &lights = find("g_lights");
    CHECK(lights.cls == fx::Class::kStruct && lights.members.size() == 2 && lights.elements == 2);
    CHECK(lights.components() == 7 && lights.bytes() == 56);
    CHECK(find("g_tDiffuse").cls == fx::Class::kObject && find("g_tDiffuse").type == fx::Type::kTexture);
    const fx::Variable &sampler = find("g_sDiffuse");
    CHECK(sampler.type == fx::Type::kSampler2d && sampler.states.size() == 3);
    CHECK(sampler.states[0].name == "Texture" && sampler.states[0].value == "<g_tDiffuse>");
    CHECK(sampler.states[2].index == 0u && sampler.states[2].value == "Wrap");
    for (const fx::Variable &v : e.parameters)
        CHECK(v.name != "s_fHidden" && v.name != "kCount"); // statics aren't parameters

    const fx::Technique &best = e.techniques[0];
    CHECK(best.name == "Best" && best.annotations.size() == 2 && best.annotations[1].value[0] == 2);
    CHECK(best.passes.size() == 2 && best.passes[0].name == "First" && best.passes[0].annotations.size() == 1);
    CHECK(best.passes[0].vertexProfile == "vs_2_0" && best.passes[0].pixelProfile == "ps_2_b");
    CHECK(best.passes[0].states.size() == 3 && best.passes[0].states[2].value == "true");
    CHECK(best.passes[1].name.empty() && best.passes[1].vertexProfile.empty() && best.passes[1].pixelProfile.empty());
    CHECK(e.techniques[1].passes[0].pixelProfile == "ps_1_1" && e.techniques[2].passes.empty());
}

void testErrors() {
    fx::Effect e;
    const Error unknown = fx::parse("float a;\nwidget b;\n", e);
    CHECK(unknown && unknown.message.find("line 2") != std::string::npos);
    CHECK(fx::parse("technique T { pass P { ZEnable = true; }", e));
    CHECK(fx::parse("float a[n];", e));
    CHECK(fx::parse("technique T { notapass { } }", e));
}

} // namespace

static const test::Suite kSuite("common.unit.effect_text",
                                {
                                    {"preprocessor", [](const std::filesystem::path &) { testPreprocessor(); }},
                                    {"declarations", [](const std::filesystem::path &) { testDeclarations(); }},
                                    {"errors", [](const std::filesystem::path &) { testErrors(); }},
                                });
