# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Writes a code page's table, as the Unicode Consortium publishes Windows'
# (third_party/unicode/), as a C++ array, to build it into a program:
#
#   cmake -DOUTPUT=<file.cpp> -DINPUT=<CP932.TXT> -P cmake/EmbedCodePage.cmake
#
# reluva::text::embedded then has `const CodePageEntry kCodePage932[]`, in
# the order of the codes, and `const std::size_t kCodePage932Count`.

file(STRINGS "${INPUT}" lines REGEX "^0x[0-9A-F]+\t0x[0-9A-F]+\t")
list(LENGTH lines count)
if(count EQUAL 0)
    message(FATAL_ERROR "${INPUT} has no characters")
endif()
string(REGEX REPLACE "(0x[0-9A-F]+)\t(0x[0-9A-F]+)\t[^;]*" "{\\1, \\2}," entries "${lines}")
string(REPLACE ";" "\n" entries "${entries}")
file(WRITE "${OUTPUT}" "#include \"common/code_page_table.h\"\n\nnamespace reluva::text::embedded {\n"
     "const CodePageEntry kCodePage932[] = {\n${entries}\n};\n"
     "const std::size_t kCodePage932Count = ${count};\n} // namespace reluva::text::embedded\n")
