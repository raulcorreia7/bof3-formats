#include "internal.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace formats::audio::detail
{
namespace
{
constexpr std::array<std::int32_t, 5> kFilterPos = {0, 60, 115, 98, 122};
constexpr std::array<std::int32_t, 5> kFilterNeg = {0, 0, -52, -55, -60};
constexpr std::uint8_t kMaxShift = 12U;
constexpr std::uint8_t kReservedShift = 9U;
constexpr std::uint8_t kMaxSpuFilter = 4U;
constexpr std::uint8_t kNibbleMask = 0x0FU;
constexpr std::uint32_t kCoefficientBits = 6U;
constexpr std::int32_t kXaRounding = 32;
constexpr std::uint32_t kNibbleAlignBits = 12U;
constexpr std::uint32_t kByteAlignBits = 8U;
constexpr std::int32_t kNibbleMin = -8;
constexpr std::int32_t kNibbleMax = 7;

std::int16_t Clamp16(std::int32_t value) noexcept
{
    constexpr std::int32_t kMin = std::numeric_limits<std::int16_t>::min();
    constexpr std::int32_t kMax = std::numeric_limits<std::int16_t>::max();
    return static_cast<std::int16_t>(std::clamp(value, kMin, kMax));
}

std::int16_t StepAdpcm(std::int16_t raw_aligned, std::uint8_t shift, std::size_t filter,
                       formats_audio_adpcm_state_t& state, bool round_sum) noexcept
{
    const std::uint8_t eff_shift = shift > kMaxShift ? kReservedShift : shift;
    std::int32_t sample = static_cast<std::int32_t>(raw_aligned) >> eff_shift;
    const std::int32_t p1 = state.prev1;
    const std::int32_t p2 = state.prev2;
    if (round_sum)
    {
        sample += ((p1 * kFilterPos[filter]) + (p2 * kFilterNeg[filter]) + kXaRounding) >>
                  kCoefficientBits;
    }
    else
    {
        sample += (p1 * kFilterPos[filter]) >> kCoefficientBits;
        sample += (p2 * kFilterNeg[filter]) >> kCoefficientBits;
    }
    const std::int16_t out = Clamp16(sample);
    state.prev2 = state.prev1;
    state.prev1 = out;
    return out;
}

std::int32_t SpuPrediction(const formats_audio_adpcm_state_t& state, std::size_t filter) noexcept
{
    return ((static_cast<std::int32_t>(state.prev1) * kFilterPos[filter]) >> kCoefficientBits) +
           ((static_cast<std::int32_t>(state.prev2) * kFilterNeg[filter]) >> kCoefficientBits);
}

std::int32_t FloorDiv(std::int32_t num, std::int32_t den) noexcept
{
    const std::int32_t q = num / den;
    const std::int32_t r = num % den;
    return (r != 0 && ((r < 0) != (den < 0))) ? (q - 1) : q;
}

struct QuantizedBlock
{
    std::size_t filter = 0U;
    std::uint8_t shift = 0U;
    std::array<std::int32_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> nibbles{};
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> decoded{};
    std::int64_t error = 0;
};

bool QuantizeBlock(const std::int16_t* samples, formats_audio_adpcm_state_t state,
                   std::size_t filter, std::uint8_t shift, bool exact, QuantizedBlock& out) noexcept
{
    out.filter = filter;
    out.shift = shift;
    out.error = 0;
    const std::int32_t scale = 1 << (kNibbleAlignBits - shift);
    for (std::size_t i = 0; i < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES; ++i)
    {
        const std::int32_t target = samples[i];
        const std::int32_t pred = SpuPrediction(state, filter);
        const std::int32_t below = FloorDiv(target - pred, scale);
        std::int32_t best_n = std::clamp(below, kNibbleMin, kNibbleMax);
        std::int16_t best_sample = Clamp16((best_n * scale) + pred);
        std::int32_t best_diff = std::abs(static_cast<std::int32_t>(best_sample) - target);
        const std::int32_t hi_n = std::clamp(below + 1, kNibbleMin, kNibbleMax);
        const std::int16_t hi_sample = Clamp16((hi_n * scale) + pred);
        const std::int32_t hi_diff = std::abs(static_cast<std::int32_t>(hi_sample) - target);
        if (hi_diff < best_diff)
        {
            best_n = hi_n;
            best_sample = hi_sample;
        }
        if (exact && best_sample != target)
        {
            return false;
        }
        const std::int64_t diff = static_cast<std::int64_t>(best_sample) - target;
        out.error += diff * diff;
        out.nibbles[i] = best_n;
        out.decoded[i] = best_sample;
        state.prev2 = state.prev1;
        state.prev1 = best_sample;
    }
    return true;
}
} // namespace

std::int16_t StepNibble(std::uint8_t nibble, std::uint8_t shift, std::size_t filter,
                        formats_audio_adpcm_state_t& state, bool round_sum) noexcept
{
    const auto raw = static_cast<std::int16_t>(
        static_cast<std::uint16_t>(nibble & kNibbleMask) << kNibbleAlignBits);
    return StepAdpcm(raw, shift, filter, state, round_sum);
}

std::int16_t StepByte(std::uint8_t code, std::uint8_t shift, std::size_t filter,
                      formats_audio_adpcm_state_t& state) noexcept
{
    const auto raw = static_cast<std::int16_t>(static_cast<std::uint16_t>(code) << kByteAlignBits);
    return StepAdpcm(raw, shift, filter, state, true);
}

abi_status_t DecodeAdpcmBlockImpl(const formats_audio_adpcm_decode_request_t* request,
                                  formats_audio_adpcm_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->block == nullptr || request->block_size != FORMATS_AUDIO_ADPCM_BLOCK_BYTES ||
        request->samples == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->sample_capacity < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    const std::uint8_t shift = request->block[0] & kNibbleMask;
    const std::uint8_t raw_filter = static_cast<std::uint8_t>(request->block[0] >> 4U);
    const std::size_t filter = raw_filter > kMaxSpuFilter ? 0U : raw_filter;
    formats_audio_adpcm_state_t state = request->state;
    for (std::size_t i = 0; i < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES; ++i)
    {
        const std::uint8_t byte = request->block[2U + (i / 2U)];
        const std::uint8_t nibble = (i % 2U == 0U) ? (byte & kNibbleMask)
                                                   : static_cast<std::uint8_t>(byte >> 4U);
        request->samples[i] = StepNibble(nibble, shift, filter, state, false);
    }
    InitResultHeader(result);
    result->sample_count = FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
    result->flags = request->block[1];
    result->shift = shift;
    result->filter = static_cast<std::uint8_t>(filter);
    result->next_state = state;
    return ABI_STATUS_OK;
}

abi_status_t EncodeAdpcmBlockImpl(const formats_audio_adpcm_encode_request_t* request,
                                  formats_audio_adpcm_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->samples == nullptr || request->sample_count != FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES ||
        request->block == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->block_capacity < FORMATS_AUDIO_ADPCM_BLOCK_BYTES)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    QuantizedBlock best{};
    bool found_exact = false;
    for (std::size_t filter = 0; filter < kFilterPos.size() && !found_exact; ++filter)
    {
        for (std::uint8_t shift = 0; shift <= kMaxShift; ++shift)
        {
            if (QuantizeBlock(request->samples, request->state, filter, shift, true, best))
            {
                found_exact = true;
                break;
            }
        }
    }
    if (!found_exact)
    {
        QuantizedBlock candidate{};
        best.error = std::numeric_limits<std::int64_t>::max();
        for (std::size_t filter = 0; filter < kFilterPos.size(); ++filter)
        {
            for (std::uint8_t shift = 0; shift <= kMaxShift; ++shift)
            {
                if (QuantizeBlock(request->samples, request->state, filter, shift, false, candidate) &&
                    candidate.error < best.error)
                {
                    best = candidate;
                }
            }
        }
    }
    std::memset(request->block, 0, FORMATS_AUDIO_ADPCM_BLOCK_BYTES);
    request->block[0] = static_cast<std::uint8_t>((best.filter << 4U) | best.shift);
    request->block[1] = request->flags;
    for (std::size_t i = 0; i < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES; ++i)
    {
        const auto nib = static_cast<std::uint8_t>(best.nibbles[i] & kNibbleMask);
        request->block[2U + (i / 2U)] |= static_cast<std::uint8_t>(nib << (4U * (i % 2U)));
    }
    InitResultHeader(result);
    result->bytes_written = FORMATS_AUDIO_ADPCM_BLOCK_BYTES;
    result->next_state.prev1 = best.decoded[FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES - 1U];
    result->next_state.prev2 = best.decoded[FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES - 2U];
    return ABI_STATUS_OK;
}
} // namespace formats::audio::detail
