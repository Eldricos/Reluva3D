// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The compiler of scripts that are text: that it makes the code the
// program's own does, and comes to no harm with what isn't a script.

#include "common/fs.h"
#include "common/stream.h"
#include "engines/tgb/formats/script.h"
#include "engines/tgb/script/compiler.h"
#include "engines/tgb/script/values.h"

#include "tests/support/damage.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::tgb;

namespace {

std::string dataFile(const std::string &name) {
    std::vector<uint8_t> file;
    CHECK(readFile(std::filesystem::path(RELUVA_SOURCE_DIR "/tests/engines/tgb/data/scripts") / name, file));
    std::string text(file.begin(), file.end());
    std::erase(text, '\r'); // as Git may have added
    return text;
}

std::string listing(const CompiledText &compiled) {
    std::vector<Instruction> code;
    if (Error err = compiled.script.takeApart(code))
        return err.message;
    std::string text;
    for (const std::string &line : listScript(code, compiled.script.lineMarks()))
        text += line + "\n";
    return text;
}

// compiler.txt is the listing of what the original program made of compiler.cs.
void testAsProgram() {
    const CompiledText compiled = compileScript(dataFile("compiler.cs"));
    CHECK(compiled.errorLine == 0);
    // Names have no case, and the program spells one as it first saw it, its own code included.
    const std::string ours = fs::toLower(listing(compiled));
    const std::string theirs = fs::toLower(dataFile("compiler.txt"));
    CHECK(!theirs.empty() && ours == theirs);
    if (ours == theirs)
        return;
    const auto [a, b] = std::mismatch(ours.begin(), ours.end(), theirs.begin(), theirs.end());
    const auto from = size_t(std::max<ptrdiff_t>(a - ours.begin() - 200, 0));
    std::printf("ours:\n%s\nthe program's:\n%s\n", ours.substr(from, 400).c_str(), theirs.substr(from, 400).c_str());
}

void testMessages() {
    const CompiledText odd = compileScript("function f() {\n  $x = \"a\" + 1;\n}\nbreak;\n");
    CHECK(odd.errorLine == 0 && !odd.messages.empty() && odd.messages[0].line == 2);
    CHECK(compileScript("echo(1);\n\nif (").errorLine == 3);
    CHECK(compileScript("echo(\"never ended);\n").errorLine != 0);
    CHECK(compileScript("// only a comment").errorLine == 0);
}

void testDeep() {
    // Far deeper than any script, which mustn't use up the stack.
    constexpr size_t kDepth = 100000;
    const std::string open(kDepth, '(');
    CHECK(compileScript("$a = " + open + "1" + std::string(kDepth, ')') + ";").errorLine != 0);
    CHECK(compileScript("$a = " + std::string(kDepth, '!') + "1;").errorLine != 0);
    CHECK(compileScript(std::string(kDepth, '{')).errorLine != 0);
    std::string sum = "$a = 1";
    for (size_t n = 0; n < kDepth; n++)
        sum += "+1";
    compileScript(sum + ";");
    std::string choices;
    for (size_t n = 0; n < kDepth; n++)
        choices += "if (1) f(); else ";
    compileScript(choices + "f();");
}

void testDamage() {
    const std::string text = dataFile("compiler.cs").substr(0, 4000);
    reluva::test::eachDamaged({text.begin(), text.end()}, 400, [](const std::vector<uint8_t> &file) {
        const CompiledText compiled = compileScript({reinterpret_cast<const char *>(file.data()), file.size()});
        std::vector<Instruction> code;
        CHECK(compiled.errorLine != 0 || !compiled.script.takeApart(code));
    });
}

void testValues() {
    CHECK(numberText(1.0 / 3) == "0.333333" && numberText(1e6) == "1e+006" && numberText(100000) == "100000");
    CHECK(numberText(0.00001) == "1e-005" && numberText(-0.0) == "-0" && numberText(100000.5) == "100001");
    CHECK(fixedText(2.5, 0) == "3" && fixedText(-1.005, 1) == "-1.0");
    CHECK(integerText(0x1ffffffffLL) == "-1");
    CHECK(textNumber(" 12abc") == 12 && textNumber("abc") == 0 && textNumber(".5") == 0.5F);
    CHECK(textInteger("3000000000") == 2147483647 && textInteger("-7.9") == -7);
    CHECK(writtenNumber("TRUE") == 1 && wholeNumber(-2.9) == -2);
    CHECK(wholeNumber(1e30) == std::numeric_limits<int64_t>::min());
}

} // namespace

static const reluva::test::Suite kSuite("tgb.unit.compiler",
                                        {
                                            {"as the program", [](const std::filesystem::path &) { testAsProgram(); }},
                                            {"messages", [](const std::filesystem::path &) { testMessages(); }},
                                            {"deep", [](const std::filesystem::path &) { testDeep(); }},
                                            {"damage", [](const std::filesystem::path &) { testDamage(); }},
                                            {"values", [](const std::filesystem::path &) { testValues(); }},
                                        });
