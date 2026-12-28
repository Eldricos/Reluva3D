# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Writes files' bytes as C++ arrays, to build them into a program:
#
#   cmake -DOUTPUT=<file.cpp> -DNAMESPACE=<a::b> "-DFILES=<name>=<path>,..."
#         -P cmake/EmbedFiles.cmake
#
# For each, the namespace has `const unsigned char <name>[]` and
# `const std::size_t <name>Size`.

string(REPLACE "," ";" FILES "${FILES}")
set(text "#include <cstddef>\n\nnamespace ${NAMESPACE} {\n")
foreach(file IN LISTS FILES)
    string(REGEX MATCH "^([^=]+)=(.+)$" found "${file}")
    set(name "${CMAKE_MATCH_1}")
    file(READ "${CMAKE_MATCH_2}" bytes HEX)
    string(REGEX REPLACE "(................................)" "\\1\n" bytes "${bytes}")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
    string(APPEND text "extern const unsigned char ${name}[];\nextern const std::size_t ${name}Size;\n"
           "const unsigned char ${name}[] = {\n${bytes}\n};\nconst std::size_t ${name}Size = sizeof(${name});\n")
endforeach()
file(WRITE "${OUTPUT}" "${text}} // namespace ${NAMESPACE}\n")
