#pragma once

#include <formats/audio/abi.h>

#include <cstddef>
#include <cstdint>

namespace formats::audio::detail
{
inline bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_AUDIO_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

template <typename Result> void InitResultHeader(Result* result) noexcept
{
    *result = Result{};
    result->header.abi_version = FORMATS_AUDIO_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(Result));
}

inline std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      (static_cast<std::uint16_t>(data[1]) << 8U));
}

inline std::int16_t ReadLeS16(const std::uint8_t* data) noexcept
{
    return static_cast<std::int16_t>(ReadLe16(data));
}

inline std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}

inline std::uint16_t ReadBe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(data[0]) << 8U) |
                                      static_cast<std::uint16_t>(data[1]));
}

inline std::uint32_t ReadBe24(const std::uint8_t* data) noexcept
{
    return (static_cast<std::uint32_t>(data[0]) << 16U) |
           (static_cast<std::uint32_t>(data[1]) << 8U) | static_cast<std::uint32_t>(data[2]);
}

inline std::uint32_t ReadBe32(const std::uint8_t* data) noexcept
{
    return (static_cast<std::uint32_t>(data[0]) << 24U) |
           (static_cast<std::uint32_t>(data[1]) << 16U) |
           (static_cast<std::uint32_t>(data[2]) << 8U) | static_cast<std::uint32_t>(data[3]);
}

std::int16_t StepNibble(std::uint8_t nibble, std::uint8_t shift, std::size_t filter,
                        formats_audio_adpcm_state_t& state, bool round_sum) noexcept;
std::int16_t StepByte(std::uint8_t code, std::uint8_t shift, std::size_t filter,
                      formats_audio_adpcm_state_t& state) noexcept;

abi_status_t DecodeSeqEvent(const std::uint8_t* stream, std::size_t stream_size, std::size_t offset,
                            std::uint8_t running_status,
                            formats_audio_seq_event_result_t& out) noexcept;

abi_status_t DecodeAdpcmBlockImpl(const formats_audio_adpcm_decode_request_t* request,
                                  formats_audio_adpcm_decode_result_t* result) noexcept;
abi_status_t EncodeAdpcmBlockImpl(const formats_audio_adpcm_encode_request_t* request,
                                  formats_audio_adpcm_encode_result_t* result) noexcept;
abi_status_t DecodeXaSectorImpl(const formats_audio_xa_decode_request_t* request,
                                formats_audio_xa_decode_result_t* result) noexcept;
abi_status_t ParseVabHeaderImpl(const formats_audio_vab_parse_request_t* request,
                                formats_audio_vab_parse_result_t* result) noexcept;
abi_status_t ParseSeqHeaderImpl(const formats_audio_seq_parse_request_t* request,
                                formats_audio_seq_parse_result_t* result) noexcept;
abi_status_t ReadSeqEventImpl(const formats_audio_seq_event_request_t* request,
                              formats_audio_seq_event_result_t* result) noexcept;
abi_status_t ValidateSeqImpl(const formats_audio_seq_validate_request_t* request,
                             formats_audio_seq_validate_result_t* result) noexcept;
} // namespace formats::audio::detail
