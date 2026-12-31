# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Writes files as C++ arrays, to build them into a program:
#
#   cmake -DOUTPUT=<file.cpp> -DNAMESPACE=<a::b> "-DFILES=<name>=<path>,..."
#         -P cmake/EmbedFiles.cmake
#
# For each, the namespace has `const std::uint64_t <name>[]`, the file's
# bytes eight to a word, the first the lowest (with zeros after the last),
# and `const std::size_t <name>Size`, its size in bytes. In words, as a
# compiler's time and memory go by an array's elements: a font of 4.7 MB
# takes a quarter of what it does in bytes.

string(REPLACE "," ";" FILES "${FILES}")
set(text "#include <cstddef>\n#include <cstdint>\n\nnamespace ${NAMESPACE} {\n")
foreach(file IN LISTS FILES)
    string(REGEX MATCH "^([^=]+)=(.+)$" found "${file}")
    set(name "${CMAKE_MATCH_1}")
    file(READ "${CMAKE_MATCH_2}" bytes HEX)
    file(SIZE "${CMAKE_MATCH_2}" size)
    string(APPEND bytes "00000000000000") # the last word whole
    string(REGEX REPLACE "(..)(..)(..)(..)(..)(..)(..)(..)" "0x\\8\\7\\6\\5\\4\\3\\2\\1,\n" bytes "${bytes}")
    string(REGEX REPLACE "\n[0-9a-f]*$" "\n" bytes "${bytes}") # zeros left over
    string(APPEND text "extern const std::uint64_t ${name}[];\nextern const std::size_t ${name}Size;\n"
           "const std::uint64_t ${name}[] = {\n${bytes}};\nconst std::size_t ${name}Size = ${size};\n")
endforeach()
file(WRITE "${OUTPUT}" "${text}} // namespace ${NAMESPACE}\n")
