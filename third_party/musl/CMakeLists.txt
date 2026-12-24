# reluva_musl_maths: musl's maths functions (README.md). It needs nothing of
# Reluva's, so tests/common/maths/ can build it alone.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/math/*.c")
add_library(reluva_musl_maths STATIC ${sources})
target_include_directories(reluva_musl_maths SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_include_directories(reluva_musl_maths PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/compat")
endif()
# An undeclared function, which C takes to return an int, is an error: a
# name libm.h lacks would otherwise only show in the results.
# (4116 is about the macros that read a number's bits.)
# As written, whatever the options around it: no fused steps, no liberties.
if(MSVC)
    target_compile_options(reluva_musl_maths PRIVATE /fp:precise /we4013 /wd4116 "/FIlibm.h")
else()
    target_compile_options(reluva_musl_maths PRIVATE -ffp-contract=off -fno-fast-math
        -Werror=implicit-function-declaration -include libm.h)
endif()
