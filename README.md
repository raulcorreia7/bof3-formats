# bof3-formats

Shared C++23 format leaves for the BOF3 workspace, exposed through versioned C11 ABI tables and C++23 facades. The first leaf is the PlayStation memory-card codec.

## Build, test and install

Install `core` and `sdk` first, then:

```sh
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH="$PWD/../prefix" -DCMAKE_INSTALL_PREFIX="$PWD/prefix"
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build
```

Consume the installed package with CMake:

```cmake
find_package(Formats CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE formats::memcard)
```

The `examples/consumer` project is a minimal installed-package consumer:

```sh
cmake -S examples/consumer -B build/consumer -G Ninja -DCMAKE_PREFIX_PATH="$PWD/prefix"
cmake --build build/consumer
./build/consumer/formats_memcard_consumer
```

Set `CMAKE_PREFIX_PATH` to the install prefix.
