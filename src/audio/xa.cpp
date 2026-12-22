#include "internal.hpp"

#include <array>

namespace formats::audio::detail
{
namespace
{
constexpr std::uint8_t kNibbleMask = 0x0FU;
constexpr std::uint8_t kXaFilterMask = 0x03U;
constexpr std::size_t kXaGroupsPerSector = 18U;
constexpr std::size_t kXaGroupBytes = 128U;
constexpr std::size_t kXaBlocksPerGroup = 4U;
constexpr std::size_t kXaHeaderOffset = 4U;
constexpr std::size_t kXaDataOffset = 16U;
constexpr std::uint8_t kXaCodingStereo = 0x01U;
constexpr std::uint8_t kXaCodingLowRate = 0x04U;
constexpr std::uint8_t kXaCodingBitsMask = 0x30U;
constexpr std::uint8_t kXaCodingBits4 = 0x00U;
constexpr std::uint8_t kXaCodingBits8 = 0x10U;
constexpr std::size_t kMono4FramesPerGroup = kXaBlocksPerGroup * 2U * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
constexpr std::size_t kStereo4FramesPerGroup = kXaBlocksPerGroup * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
constexpr std::size_t kMono8FramesPerGroup = kXaBlocksPerGroup * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
constexpr std::size_t kStereo8FramesPerGroup = (kXaBlocksPerGroup / 2U) * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;

void DecodeXaRun4(const std::uint8_t* group, std::size_t block, std::size_t nibble,
                  std::int16_t* out, formats_audio_adpcm_state_t& state) noexcept
{
    const std::uint8_t header = group[kXaHeaderOffset + (block * 2U) + nibble];
    const std::uint8_t shift = header & kNibbleMask;
    const std::size_t filter = static_cast<std::size_t>((header >> 4U) & kXaFilterMask);
    for (std::size_t j = 0; j < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES; ++j)
    {
        const std::uint8_t byte = group[kXaDataOffset + block + (j * kXaBlocksPerGroup)];
        const std::uint8_t code = static_cast<std::uint8_t>((byte >> (nibble * 4U)) & kNibbleMask);
        out[j] = StepNibble(code, shift, filter, state, true);
    }
}

void DecodeXaRun8(const std::uint8_t* group, std::size_t block, std::int16_t* out,
                  formats_audio_adpcm_state_t& state) noexcept
{
    const std::uint8_t header = group[kXaHeaderOffset + block];
    const std::uint8_t shift = header & kNibbleMask;
    const std::size_t filter = static_cast<std::size_t>((header >> 4U) & kXaFilterMask);
    for (std::size_t j = 0; j < FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES; ++j)
    {
        const std::uint8_t byte = group[kXaDataOffset + block + (j * kXaBlocksPerGroup)];
        out[j] = StepByte(byte, shift, filter, state);
    }
}
} // namespace

abi_status_t DecodeXaSectorImpl(const formats_audio_xa_decode_request_t* request,
                                formats_audio_xa_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->sector == nullptr || request->sector_size != FORMATS_AUDIO_XA_SECTOR_BYTES ||
        request->samples == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint8_t submode = request->sector[2];
    const std::uint8_t coding = request->sector[3];
    if ((submode & FORMATS_AUDIO_XA_SUBMODE_AUDIO) == 0U)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const auto bits_code = static_cast<std::uint8_t>(coding & kXaCodingBitsMask);
    if (bits_code != kXaCodingBits4 && bits_code != kXaCodingBits8)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const bool stereo = (coding & kXaCodingStereo) != 0U;
    const bool is_8bit = bits_code == kXaCodingBits8;
    const std::uint32_t channels = stereo ? 2U : 1U;
    const std::uint32_t rate_hz =
        (coding & kXaCodingLowRate) != 0U ? FORMATS_AUDIO_XA_RATE_LOW_HZ : FORMATS_AUDIO_XA_RATE_HIGH_HZ;
    const std::size_t frames_per_group =
        is_8bit ? (stereo ? kStereo8FramesPerGroup : kMono8FramesPerGroup)
                : (stereo ? kStereo4FramesPerGroup : kMono4FramesPerGroup);
    const std::size_t total_frames = kXaGroupsPerSector * frames_per_group;
    const std::size_t total_samples = total_frames * channels;
    if (request->sample_capacity < total_samples)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    formats_audio_adpcm_state_t left = request->left_state;
    formats_audio_adpcm_state_t right = request->right_state;
    const std::uint8_t* payload = request->sector + FORMATS_AUDIO_XA_SUBHEADER_BYTES;
    std::size_t cursor = 0U;
    for (std::size_t g = 0; g < kXaGroupsPerSector; ++g)
    {
        const std::uint8_t* group = payload + (g * kXaGroupBytes);
        if (!is_8bit && !stereo)
        {
            for (std::size_t blk = 0; blk < kXaBlocksPerGroup; ++blk)
            {
                for (std::size_t nib = 0; nib < 2U; ++nib)
                {
                    DecodeXaRun4(group, blk, nib, request->samples + cursor, left);
                    cursor += FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
                }
            }
        }
        else if (!is_8bit && stereo)
        {
            std::array<std::int16_t, kStereo4FramesPerGroup> lefts{};
            std::array<std::int16_t, kStereo4FramesPerGroup> rights{};
            for (std::size_t blk = 0; blk < kXaBlocksPerGroup; ++blk)
            {
                DecodeXaRun4(group, blk, 0U, lefts.data() + (blk * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES), left);
                DecodeXaRun4(group, blk, 1U, rights.data() + (blk * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES), right);
            }
            for (std::size_t i = 0; i < kStereo4FramesPerGroup; ++i)
            {
                request->samples[cursor++] = lefts[i];
                request->samples[cursor++] = rights[i];
            }
        }
        else if (is_8bit && !stereo)
        {
            for (std::size_t blk = 0; blk < kXaBlocksPerGroup; ++blk)
            {
                DecodeXaRun8(group, blk, request->samples + cursor, left);
                cursor += FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES;
            }
        }
        else
        {
            std::array<std::int16_t, kStereo8FramesPerGroup> lefts{};
            std::array<std::int16_t, kStereo8FramesPerGroup> rights{};
            for (std::size_t pair = 0; pair < kXaBlocksPerGroup / 2U; ++pair)
            {
                DecodeXaRun8(group, pair * 2U, lefts.data() + (pair * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES), left);
                DecodeXaRun8(group, (pair * 2U) + 1U, rights.data() + (pair * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES), right);
            }
            for (std::size_t i = 0; i < kStereo8FramesPerGroup; ++i)
            {
                request->samples[cursor++] = lefts[i];
                request->samples[cursor++] = rights[i];
            }
        }
    }
    InitResultHeader(result);
    result->sample_count = static_cast<std::uint32_t>(total_samples);
    result->frame_count = static_cast<std::uint32_t>(total_frames);
    result->channels = channels;
    result->sample_rate_hz = rate_hz;
    result->bits_per_sample = is_8bit ? 8U : 4U;
    result->file = request->sector[0];
    result->channel = request->sector[1];
    result->submode = submode;
    result->coding = coding;
    result->next_left_state = left;
    result->next_right_state = right;
    return ABI_STATUS_OK;
}
} // namespace formats::audio::detail
