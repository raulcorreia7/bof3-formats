cmake_minimum_required(VERSION 3.24)
project(FormatsMemcardConsumer LANGUAGES C CXX)

find_package(Sdk CONFIG REQUIRED)
find_package(Formats CONFIG REQUIRED)

add_executable(formats_memcard_consumer main.cpp)
target_link_libraries(formats_memcard_consumer PRIVATE formats::memcard)
target_compile_features(formats_memcard_consumer PRIVATE cxx_std_23)
target_compile_options(
    formats_memcard_consumer
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W4>
        $<$<CXX_COMPILER_ID:MSVC>:/WX>
        $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wextra>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Werror>
        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-UNDEBUG>
)
