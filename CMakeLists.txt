cmake_minimum_required(VERSION 3.24)
project(Formats VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(NOT TARGET sdk::sdk)
    find_package(Sdk CONFIG REQUIRED)
endif()

add_library(formats_memcard STATIC src/memcard/abi.cpp)
add_library(formats::memcard ALIAS formats_memcard)
set_target_properties(formats_memcard PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    EXPORT_NAME memcard)
target_include_directories(formats_memcard PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(formats_memcard PUBLIC sdk::sdk)
target_compile_options(
    formats_memcard
    PRIVATE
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

install(TARGETS formats_memcard EXPORT FormatsTargets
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
    add_executable(formats_memcard_test tests/memcard_test.cpp)
    target_link_libraries(formats_memcard_test PRIVATE formats::memcard)
    set_target_properties(formats_memcard_test PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
    target_compile_options(
        formats_memcard_test
        PRIVATE
            $<$<CXX_COMPILER_ID:MSVC>:/W4>
            $<$<CXX_COMPILER_ID:MSVC>:/WX>
            $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-UNDEBUG>
    )
    add_test(NAME formats_memcard_test COMMAND formats_memcard_test)

    add_executable(formats_memcard_bench benchmarks/memcard_bench.cpp)
    target_link_libraries(formats_memcard_bench PRIVATE formats::memcard)
    set_target_properties(formats_memcard_bench PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
    target_compile_options(
        formats_memcard_bench
        PRIVATE
            $<$<CXX_COMPILER_ID:MSVC>:/W4>
            $<$<CXX_COMPILER_ID:MSVC>:/WX>
            $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>
            $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-UNDEBUG>
    )
    add_test(NAME formats_memcard_bench COMMAND formats_memcard_bench)

    add_executable(formats_memcard_c_consumer tests/c_consumer.c)
    target_link_libraries(formats_memcard_c_consumer PRIVATE formats::memcard)
    set_target_properties(formats_memcard_c_consumer PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_compile_options(
        formats_memcard_c_consumer
        PRIVATE
            $<$<C_COMPILER_ID:MSVC>:/W4>
            $<$<C_COMPILER_ID:MSVC>:/WX>
            $<$<C_COMPILER_ID:MSVC>:/UNDEBUG>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wextra>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Werror>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-pedantic>
            $<$<NOT:$<C_COMPILER_ID:MSVC>>:-UNDEBUG>
    )
    add_test(NAME formats_memcard_c_consumer COMMAND formats_memcard_c_consumer)

    find_program(RUSTC_EXECUTABLE rustc)
    if(RUSTC_EXECUTABLE)
        add_test(
            NAME formats_memcard_rust_consumer
            COMMAND ${CMAKE_COMMAND}
                -DRUSTC=${RUSTC_EXECUTABLE}
                -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/rust_consumer/main.rs
                -DLIBDIR=${CMAKE_CURRENT_BINARY_DIR}
                -DOUT=${CMAKE_CURRENT_BINARY_DIR}/formats_memcard_rust_consumer_bin
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/rust_consumer/build_and_run.cmake)
    endif()
endif()
