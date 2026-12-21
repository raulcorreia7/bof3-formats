if(NOT DEFINED RUSTC OR NOT DEFINED SOURCE OR NOT DEFINED LIBDIR OR NOT DEFINED OUT)
    message(FATAL_ERROR "RUSTC, SOURCE, LIBDIR and OUT are required")
endif()

execute_process(
    COMMAND "${RUSTC}" --edition=2024 -O "${SOURCE}"
            -L "native=${LIBDIR}" -l static=formats_memcard -l stdc++
            -o "${OUT}"
    RESULT_VARIABLE compile_result
    OUTPUT_VARIABLE compile_out
    ERROR_VARIABLE compile_err)
if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "rustc failed: ${compile_out}\n${compile_err}")
endif()

execute_process(
    COMMAND "${OUT}"
    RESULT_VARIABLE run_result
    OUTPUT_VARIABLE run_out
    ERROR_VARIABLE run_err)
message(STATUS "${run_out}")
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "rust consumer failed: ${run_out}\n${run_err}")
endif()
