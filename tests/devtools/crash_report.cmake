# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Checks what a program that crashes writes of it. ctest itself takes a
# crash for a failure, whatever was written. Given by ctest (-D): PROGRAM
# (reluva-crash-test), HOW it's to crash, and what's EXPECTED in the report.
execute_process(COMMAND "${PROGRAM}" "${HOW}" RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE said)
message("${said}")
if(result EQUAL 0)
    message(FATAL_ERROR "it didn't crash")
endif()
if(NOT said MATCHES "Reluva stopped: " OR NOT said MATCHES "${EXPECTED}")
    message(FATAL_ERROR "the report doesn't say \"${EXPECTED}\"")
endif()
