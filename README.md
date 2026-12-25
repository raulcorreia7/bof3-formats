# bof3-formats

Shared C++23 format leaves for Breath of Fire III and PlayStation binary data, exposed through versioned C11 ABI tables and thin C++23 `sdk::Result` facades.

## Format Leaves

All targets are exported under the `formats::` namespace, plus `formats::all` aggregating all 16 leaves:

| Target | Purpose |
| --- | --- |
| `formats::memcard` | PlayStation memory card image, directory slot, and XOR checksum codec |
| `formats::emi` | EMI and VEMI archive inspect, lookup, extract, validate, and pack |
| `formats::lzss` | PlayStation / BoF3 ring-buffer LZSS and type-1 LZ77 codecs |
| `formats::tim` | PlayStation TIM 4/8/16/24-bit texture and CLUT codec, RGB555 and RGBA8888 |
| `formats::sprite` | Packed sprite sheet, frame rect, pivot, palette index, and clip codec |
| `formats::character` | Character bundle container, VRAM rects, CLUT banks, window-skin helpers |
| `formats::area` | Area map bundle header, tile/height grid, flags, exits, camera/light metadata |
| `formats::text` | Dialogue/message string table, control codes, glyph encoding and UTF-8 |
| `formats::font` | Bitmap font sheet header, glyph metrics, unpack, and cell coordinate formulas |
| `formats::audio` | VAB header/program/tone, VAG ADPCM, SEP/SEQ parser, XA-ADPCM decoder |
| `formats::str` | PS1 STR MDEC video frame header, reassembly, and XA sector demuxer |
| `formats::disc` | Raw 2352-byte Mode-2 Form-1/2 sector reader, EDC, LBA/MSF, CUE, ISO-9660 |
| `formats::exe` | PS-X EXE header parser/writer and BoF3 overlay header codec |
| `formats::script` | Scenario bytecode header, pointer table, opcode iterator, bounds validator |
| `formats::tables` | Fixed-width codecs for 11 BoF3 game-data table record kinds |
| `formats::pk4` | Deterministic `.pk4` ZIP index, `pack.toml` v2 validator, Save v2, SHA-256 |
| `formats::all` | Interface target linking all 16 format leaves |

## Build, Test, and Install

Install `bof3-core` and `bof3-sdk` into a prefix first, then:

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
target_link_libraries(my_target PRIVATE formats::all)
```

Or select individual leaves:

```cmake
find_package(Formats CONFIG REQUIRED COMPONENTS memcard emi tim)
target_link_libraries(my_target PRIVATE formats::memcard formats::emi formats::tim)
```

## Installed Consumer Example

```sh
cmake -S examples/consumer -B build/consumer -G Ninja -DCMAKE_PREFIX_PATH="$PWD/prefix"
cmake --build build/consumer
./build/consumer/formats_all_consumer
```

## ABI Design

- Every C header (`include/formats/<leaf>/abi.h`) is pure C11 and starts boundary structs with `abi_header_t`.
- Callers own all input and output buffers; every translation unit compiles with `-fno-exceptions -fno-rtti` (MSVC `/EHs-c- /GR-`).
- C++23 facades (`include/formats/<leaf>/facade.hpp`) wrap the C function tables with `sdk::Result` and optional diagnostic sink injection.

## Provenance

This project and the underlying [bof3-decomp](https://github.com/raulcorreia7/bof3-decomp)
decompilation started over from a clean slate and contain no code from `loopyd`. Earlier work by
`loopyd` prior to that restart was limited in scope, consisting mainly of an EMI extractor
(`emi-ex`) alongside early code that required continuous cleanup and removal rather than being
carried forward.

Separately, [loopyd/bof3-decompilation](https://github.com/loopyd/bof3-decompilation) is an
unauthorized external project published from a snapshot of private `rebof3-simple` work (its
earliest 324 commits from April to July 2026 are authored by `raulcorreia7`) without permission. A
pull request to remove that private infrastructure
([loopyd/bof3-decompilation#2](https://github.com/loopyd/bof3-decompilation/pull/2)) was closed
without being merged. That repository is unaffiliated with this project.
