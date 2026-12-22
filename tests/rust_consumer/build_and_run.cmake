if(NOT DEFINED RUSTC OR NOT DEFINED SOURCE OR NOT DEFINED LIBDIR OR NOT DEFINED OUT)
    message(FATAL_ERROR "RUSTC, SOURCE, LIBDIR and OUT are required")
endif()

set(_leaf_libs
    formats_memcard
    formats_emi
    formats_lzss
    formats_tim
    formats_sprite
    formats_character
    formats_area
    formats_text
    formats_font
    formats_audio
    formats_str
    formats_disc
    formats_exe
    formats_script
    formats_tables
    formats_pk4)

set(_link_args)
foreach(_lib ${_leaf_libs})
    list(APPEND _link_args -l "static=${_lib}")
endforeach()

execute_process(
    COMMAND "${RUSTC}" --edition=2024 -O "${SOURCE}"
            -L "native=${LIBDIR}" ${_link_args} -l stdc++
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
