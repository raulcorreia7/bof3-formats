#pragma once

#include "formats/lzss/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::lzss::detail
{
abi_status_t DecompressLzss(const std::uint8_t* input, std::size_t input_size,
                            std::uint8_t* output, std::size_t output_size,
                            std::size_t* bytes_written, std::size_t* bytes_consumed) noexcept;

abi_status_t CompressLzss(const std::uint8_t* input, std::size_t input_size,
                          std::uint8_t* output, std::size_t output_capacity,
                          std::size_t* bytes_written, std::size_t* bytes_needed) noexcept;

abi_status_t PeekLz77Size(const std::uint8_t* input, std::size_t input_size,
                          std::uint32_t* decoded_size, std::uint16_t* marker) noexcept;

abi_status_t DecompressLz77(const std::uint8_t* input, std::size_t input_size,
                            std::uint8_t* output, std::size_t output_size,
                            std::size_t* bytes_written, std::size_t* bytes_consumed) noexcept;

abi_status_t CompressLz77(const std::uint8_t* input, std::size_t input_size,
                          std::uint8_t* output, std::size_t output_capacity,
                          std::size_t* bytes_written, std::size_t* bytes_needed) noexcept;
} // namespace formats::lzss::detail
