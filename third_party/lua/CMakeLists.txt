# reluva_lua: Lua 4.0.1 (README.md), with only the parts of its library that
# don't reach outside a script. Its numbers are floats, and its MAXSTACK (by
# which a long list is built 37 items at a time) 150, as in the games whose
# compiled scripts it runs.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/lib/*.c")
add_library(reluva_lua STATIC ${sources})
target_include_directories(reluva_lua SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(reluva_lua PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(reluva_lua PRIVATE LUA_NUM_TYPE=float MAXSTACK=150)
if(MSVC)
    target_compile_options(reluva_lua PRIVATE /W0)
    target_compile_definitions(reluva_lua PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(reluva_lua PRIVATE -w)
endif()
