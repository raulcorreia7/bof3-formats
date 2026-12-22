cmake_minimum_required(VERSION 3.24)
project(Formats VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(NOT TARGET sdk::sdk)
    find_package(Sdk CONFIG REQUIRED)
endif()

set(_formats_warning_flags
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<CXX_COMPILER_ID:MSVC>:/WX>
    $<$<CXX_COMPILER_ID:MSVC>:/EHs-c->
    $<$<CXX_COMPILER_ID:MSVC>:/GR->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fno-exceptions>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fno-rtti>
)

set(_formats_test_flags
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<CXX_COMPILER_ID:MSVC>:/WX>
    $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-UNDEBUG>
)

set(_formats_leaf_targets)

function(formats_add_leaf leaf_name)
    set(target_name "formats_${leaf_name}")
    add_library(${target_name} STATIC ${ARGN})
    add_library("formats::${leaf_name}" ALIAS ${target_name})
    set_target_properties(${target_name} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        POSITION_INDEPENDENT_CODE ON
        EXPORT_NAME ${leaf_name})
    target_include_directories(${target_name} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
    target_link_libraries(${target_name} PUBLIC sdk::sdk)
    target_compile_options(${target_name} PRIVATE ${_formats_warning_flags})
    set(_formats_leaf_targets ${_formats_leaf_targets} ${target_name} PARENT_SCOPE)
endfunction()

formats_add_leaf(memcard src/memcard/abi.cpp)
formats_add_leaf(emi src/emi/codec.cpp src/emi/abi.cpp)
formats_add_leaf(lzss src/lzss/lz77.cpp src/lzss/lzss_codec.cpp src/lzss/abi.cpp)
formats_add_leaf(tim src/tim/codec.cpp src/tim/abi.cpp)
formats_add_leaf(sprite src/sprite/codec.cpp src/sprite/abi.cpp)
formats_add_leaf(character
    src/character/records.cpp
    src/character/codec.cpp
    src/character/vram_window.cpp
    src/character/abi.cpp)
formats_add_leaf(area src/area/bundle.cpp src/area/codec.cpp src/area/abi.cpp)
formats_add_leaf(text src/text/codec.cpp src/text/tables.cpp src/text/abi.cpp)
formats_add_leaf(font src/font/codec.cpp src/font/abi.cpp)
formats_add_leaf(audio
    src/audio/adpcm.cpp
    src/audio/xa.cpp
    src/audio/vab.cpp
    src/audio/seq.cpp
    src/audio/seq_event.cpp
    src/audio/abi.cpp)
formats_add_leaf(str src/str/demux.cpp src/str/abi.cpp)
formats_add_leaf(disc
    src/disc/msf.cpp
    src/disc/sector.cpp
    src/disc/cue.cpp
    src/disc/iso_record.cpp
    src/disc/iso9660.cpp
    src/disc/abi.cpp)
formats_add_leaf(exe src/exe/codec.cpp src/exe/abi.cpp)
formats_add_leaf(script src/script/table.cpp src/script/bytecode.cpp src/script/abi.cpp)
formats_add_leaf(tables
    src/tables/native_codec.cpp
    src/tables/ext_decode.cpp
    src/tables/ext_encode.cpp
    src/tables/abi.cpp)
formats_add_leaf(pk4
    src/pk4/sha256.cpp
    src/pk4/zip_build.cpp
    src/pk4/zip_read.cpp
    src/pk4/manifest.cpp
    src/pk4/abi.cpp)

add_library(formats_all INTERFACE)
add_library(formats::all ALIAS formats_all)
set_target_properties(formats_all PROPERTIES EXPORT_NAME all)
target_link_libraries(formats_all INTERFACE
    formats::memcard
    formats::emi
    formats::lzss
    formats::tim
    formats::sprite
    formats::character
    formats::area
    formats::text
    formats::font
    formats::audio
    formats::str
    formats::disc
    formats::exe
    formats::script
    formats::tables
    formats::pk4)

install(TARGETS ${_formats_leaf_targets} formats_all EXPORT FormatsTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT FormatsTargets
    FILE FormatsTargets.cmake
    NAMESPACE formats::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Formats)
configure_package_config_file(
    cmake/FormatsConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/FormatsConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Formats)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/FormatsConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/FormatsConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/FormatsConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Formats)

include(CTest)

if(BUILD_TESTING)
    foreach(leaf_name
            memcard emi lzss tim sprite character area text font
            audio str disc exe script tables pk4)
        set(test_target "formats_${leaf_name}_test")
        add_executable(${test_target} "tests/${leaf_name}_test.cpp")
        target_link_libraries(${test_target} PRIVATE "formats::${leaf_name}")
        set_target_properties(${test_target} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
        target_compile_options(${test_target} PRIVATE ${_formats_test_flags})
        add_test(NAME ${test_target} COMMAND ${test_target})
    endforeach()

    add_executable(formats_memcard_bench benchmarks/memcard_bench.cpp)
    target_link_libraries(formats_memcard_bench PRIVATE formats::memcard)
    set_target_properties(formats_memcard_bench PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
    target_compile_options(formats_memcard_bench PRIVATE ${_formats_test_flags})
    add_test(NAME formats_memcard_bench COMMAND formats_memcard_bench)

    add_executable(formats_c_consumer tests/c_consumer.c)
    target_link_libraries(formats_c_consumer PRIVATE formats::all)
    set_target_properties(formats_c_consumer PROPERTIES
        C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_compile_options(
        formats_c_consumer
        PRIVATE
            $<$<C_COMPILER_ID:MSVC>:/W4>
            $<$<C_COMPILER_ID:MSVC>:/WX>
            $<$<C_COMPILER_ID:MSVC>:/UNDEBUG>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wextra>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Werror>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-pedantic>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-UNDEBUG>)
    add_test(NAME formats_c_consumer COMMAND formats_c_consumer)

    find_program(RUSTC_EXECUTABLE rustc)
    if(RUSTC_EXECUTABLE)
        add_test(
            NAME formats_rust_consumer
            COMMAND ${CMAKE_COMMAND}
                -DRUSTC=${RUSTC_EXECUTABLE}
                -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/rust_consumer/main.rs
                -DLIBDIR=${CMAKE_CURRENT_BINARY_DIR}
                -DOUT=${CMAKE_CURRENT_BINARY_DIR}/formats_rust_consumer_bin
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/rust_consumer/build_and_run.cmake)
    endif()
endif()
