cmake_minimum_required(VERSION 3.24)
project(FormatsMemcardConsumer LANGUAGES C CXX)

find_package(Sdk CONFIG REQUIRED)
find_package(Formats CONFIG REQUIRED)

add_executable(formats_memcard_consumer main.cpp)
target_link_libraries(formats_memcard_consumer PRIVATE formats::memcard)
target_compile_features(formats_memcard_consumer PRIVATE cxx_std_23)
target_compile_options(formats_memcard_consumer PRIVATE -Wall -Wextra -Werror -UNDEBUG)
