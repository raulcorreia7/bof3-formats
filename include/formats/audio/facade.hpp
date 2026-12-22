#pragma once

#include <formats/audio/abi.h>
#include <sdk/abi.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace formats::audio
{
inline constexpr std::uint32_t kModuleId = 0x1009U;
inline constexpr std::size_t kAdpcmBlockBytes = FORMATS_AUDIO_ADPCM_BLOCK_BYTES;
inline constexpr std::size_t kAdpcmBlockSamples = FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
inline constexpr std::size_t kXaSectorBytes = FORMATS_AUDIO_XA_SECTOR_BYTES;
inline constexpr std::uint32_t kXaRateHighHz = FORMATS_AUDIO_XA_RATE_HIGH_HZ;
inline constexpr std::uint32_t kXaRateLowHz = FORMATS_AUDIO_XA_RATE_LOW_HZ;
inline constexpr std::size_t kXaMaxSamplesPerSector = FORMATS_AUDIO_XA_MAX_SAMPLES_PER_SECTOR;

inline bool api_compatible(const formats_audio_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_AUDIO_API_VERSION,
                                  sizeof(formats_audio_api_t)) &&
           api->decode_adpcm_block != nullptr && api->encode_adpcm_block != nullptr &&
           api->decode_xa_sector != nullptr && api->parse_vab_header != nullptr &&
           api->parse_seq_header != nullptr && api->read_seq_event != nullptr &&
           api->validate_seq != nullptr;
}

class Codec
{
  public:
    explicit Codec(const formats_audio_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<formats_audio_adpcm_decode_result_t>
    decode_adpcm_block(std::span<const std::uint8_t> block, std::span<std::int16_t> out_samples,
                       formats_audio_adpcm_state_t state = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_adpcm_decode_request_t req{};
        req.header = sdk::header_for<formats_audio_adpcm_decode_request_t>(FORMATS_AUDIO_API_VERSION);
        req.block = block.data();
        req.block_size = block.size();
        req.samples = out_samples.data();
        req.sample_capacity = out_samples.size();
        req.state = state;
        formats_audio_adpcm_decode_result_t res{};
        const abi_status_t status = m_api->decode_adpcm_block(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio decode_adpcm_block failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio adpcm decode result incompatible",
                        __FILE__, __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_adpcm_encode_result_t>
    encode_adpcm_block(std::span<const std::int16_t> samples, std::uint8_t flags,
                       std::span<std::uint8_t> out_block,
                       formats_audio_adpcm_state_t state = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_adpcm_encode_request_t req{};
        req.header = sdk::header_for<formats_audio_adpcm_encode_request_t>(FORMATS_AUDIO_API_VERSION);
        req.samples = samples.data();
        req.sample_count = samples.size();
        req.flags = flags;
        req.block = out_block.data();
        req.block_capacity = out_block.size();
        req.state = state;
        formats_audio_adpcm_encode_result_t res{};
        const abi_status_t status = m_api->encode_adpcm_block(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio encode_adpcm_block failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio adpcm encode result incompatible",
                        __FILE__, __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_xa_decode_result_t>
    decode_xa_sector(std::span<const std::uint8_t> sector, std::span<std::int16_t> out_samples,
                     formats_audio_adpcm_state_t left_state = {},
                     formats_audio_adpcm_state_t right_state = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_xa_decode_request_t req{};
        req.header = sdk::header_for<formats_audio_xa_decode_request_t>(FORMATS_AUDIO_API_VERSION);
        req.sector = sector.data();
        req.sector_size = sector.size();
        req.samples = out_samples.data();
        req.sample_capacity = out_samples.size();
        req.left_state = left_state;
        req.right_state = right_state;
        formats_audio_xa_decode_result_t res{};
        const abi_status_t status = m_api->decode_xa_sector(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio decode_xa_sector failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio xa decode result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_vab_parse_result_t>
    parse_vab_header(std::span<const std::uint8_t> vh, std::span<const std::uint8_t> vb = {},
                     std::span<formats_audio_vab_program_t> programs = {},
                     std::span<formats_audio_vab_tone_t> tones = {},
                     std::span<formats_audio_vab_vag_t> vags = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_vab_parse_request_t req{};
        req.header = sdk::header_for<formats_audio_vab_parse_request_t>(FORMATS_AUDIO_API_VERSION);
        req.vh_data = vh.data();
        req.vh_size = vh.size();
        req.vb_data = vb.data();
        req.vb_size = vb.size();
        req.programs = programs.data();
        req.program_capacity = programs.size();
        req.tones = tones.data();
        req.tone_capacity = tones.size();
        req.vags = vags.data();
        req.vag_capacity = vags.size();
        formats_audio_vab_parse_result_t res{};
        const abi_status_t status = m_api->parse_vab_header(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio parse_vab_header failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio vab parse result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_seq_parse_result_t>
    parse_seq_header(std::span<const std::uint8_t> data,
                     std::uint32_t format_hint = FORMATS_AUDIO_SEQ_FORMAT_AUTO,
                     std::span<formats_audio_seq_info_t> sequences = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_seq_parse_request_t req{};
        req.header = sdk::header_for<formats_audio_seq_parse_request_t>(FORMATS_AUDIO_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.format_hint = format_hint;
        req.sequences = sequences.data();
        req.sequence_capacity = sequences.size();
        formats_audio_seq_parse_result_t res{};
        const abi_status_t status = m_api->parse_seq_header(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio parse_seq_header failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio seq parse result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_seq_event_result_t>
    read_seq_event(std::span<const std::uint8_t> stream, std::size_t offset,
                   std::uint8_t running_status = 0U) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_seq_event_request_t req{};
        req.header = sdk::header_for<formats_audio_seq_event_request_t>(FORMATS_AUDIO_API_VERSION);
        req.stream = stream.data();
        req.stream_size = stream.size();
        req.offset = offset;
        req.running_status = running_status;
        formats_audio_seq_event_result_t res{};
        const abi_status_t status = m_api->read_seq_event(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio read_seq_event failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio seq event result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_audio_seq_validate_result_t>
    validate_seq(std::span<const std::uint8_t> data,
                 std::uint32_t format_hint = FORMATS_AUDIO_SEQ_FORMAT_AUTO) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_audio_seq_validate_request_t req{};
        req.header = sdk::header_for<formats_audio_seq_validate_request_t>(FORMATS_AUDIO_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.format_hint = format_hint;
        formats_audio_seq_validate_result_t res{};
        const abi_status_t status = m_api->validate_seq(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "audio validate_seq failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_AUDIO_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "audio seq validate result incompatible",
                        __FILE__, __LINE__);
        }
        return res;
    }

  private:
    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_audio_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::audio
