#include "internal.hpp"

#include <algorithm>
#include <cstring>

namespace formats::audio::detail
{
namespace
{
constexpr std::uint8_t kVabMagic[4] = {'p', 'B', 'A', 'V'};
constexpr std::size_t kProgramTableOffset = 0x20U;
constexpr std::size_t kToneTableOffset = 0x820U;
constexpr std::uint32_t kVagSizeUnitBytes = 8U;
constexpr std::int16_t kProgramLimit = 128;

constexpr std::size_t kOffVersion = 0x04U;
constexpr std::size_t kOffId = 0x08U;
constexpr std::size_t kOffFileSize = 0x0CU;
constexpr std::size_t kOffProgramCount = 0x12U;
constexpr std::size_t kOffDeclaredTones = 0x14U;
constexpr std::size_t kOffVagCount = 0x16U;
constexpr std::size_t kOffMasterVol = 0x18U;
constexpr std::size_t kOffMasterPan = 0x19U;
constexpr std::size_t kOffAttr1 = 0x1AU;
constexpr std::size_t kOffAttr2 = 0x1BU;

std::size_t ToneTableBytes(std::uint16_t program_count) noexcept
{
    return static_cast<std::size_t>(program_count) * FORMATS_AUDIO_VAB_TONES_PER_PROGRAM *
           FORMATS_AUDIO_VAB_TONE_BYTES;
}

formats_audio_vab_program_t ReadProgram(const std::uint8_t* vh, std::size_t slot) noexcept
{
    const std::uint8_t* p = vh + kProgramTableOffset + (slot * FORMATS_AUDIO_VAB_PROGRAM_BYTES);
    formats_audio_vab_program_t out{};
    out.tones = p[0];
    out.vol = p[1];
    out.priority = p[2];
    out.mode = p[3];
    out.pan = p[4];
    out.reserved0 = p[5];
    out.attr = ReadLeS16(p + 6U);
    out.reserved1 = ReadLe32(p + 8U);
    out.reserved2 = ReadLe32(p + 12U);
    return out;
}

formats_audio_vab_tone_t ReadTone(const std::uint8_t* vh, std::size_t block,
                                  std::size_t slot) noexcept
{
    const std::size_t idx = (block * FORMATS_AUDIO_VAB_TONES_PER_PROGRAM) + slot;
    const std::uint8_t* t = vh + kToneTableOffset + (idx * FORMATS_AUDIO_VAB_TONE_BYTES);
    formats_audio_vab_tone_t out{};
    out.storage_block = static_cast<std::uint8_t>(block);
    out.tone_slot = static_cast<std::uint8_t>(slot);
    out.priority = t[0];
    out.mode = t[1];
    out.vol = t[2];
    out.pan = t[3];
    out.center_note = t[4];
    out.shift = t[5];
    out.min_note = t[6];
    out.max_note = t[7];
    out.vibrato_width = t[8];
    out.vibrato_time = t[9];
    out.portamento_width = t[10];
    out.portamento_time = t[11];
    out.pitch_bend_min = t[12];
    out.pitch_bend_max = t[13];
    out.adsr1 = ReadLe16(t + 16U);
    out.adsr2 = ReadLe16(t + 18U);
    out.program = ReadLeS16(t + 20U);
    out.vag = ReadLeS16(t + 22U);
    return out;
}

bool ToneIsUsable(const formats_audio_vab_tone_t& tone, std::uint16_t vag_count) noexcept
{
    return tone.vag >= 1 && tone.vag <= static_cast<std::int16_t>(vag_count) &&
           tone.program >= 0 && tone.program < kProgramLimit;
}

void ScanVagFlags(const std::uint8_t* vb, std::size_t vb_size, formats_audio_vab_vag_t& vag) noexcept
{
    if (vb == nullptr || vag.size < FORMATS_AUDIO_ADPCM_BLOCK_BYTES || vag.offset > vb_size ||
        vag.size > vb_size - vag.offset)
    {
        return;
    }
    const std::uint8_t* region = vb + vag.offset;
    const std::size_t blocks = vag.size / FORMATS_AUDIO_ADPCM_BLOCK_BYTES;
    std::size_t decoded_blocks = blocks;
    std::size_t loop_block = 0U;
    std::size_t end_block = 0U;
    bool has_end = false;
    bool has_loop = false;
    for (std::size_t blk = 0; blk < blocks; ++blk)
    {
        const std::uint8_t flags = region[(blk * FORMATS_AUDIO_ADPCM_BLOCK_BYTES) + 1U];
        if ((flags & FORMATS_AUDIO_ADPCM_FLAG_LOOP_START) != 0U)
        {
            loop_block = blk;
            has_loop = true;
        }
        if ((flags & FORMATS_AUDIO_ADPCM_FLAG_END) != 0U)
        {
            has_end = true;
            decoded_blocks = blk + 1U;
            end_block = blk;
            if ((flags & FORMATS_AUDIO_ADPCM_FLAG_REPEAT) == 0U)
            {
                has_loop = false;
            }
            break;
        }
    }
    if (!has_end)
    {
        has_loop = false;
    }
    vag.has_end = has_end ? 1U : 0U;
    vag.has_loop = has_loop ? 1U : 0U;
    vag.frames = static_cast<std::uint32_t>(decoded_blocks * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES);
    if (has_loop)
    {
        vag.loop_start_frame =
            static_cast<std::uint32_t>(loop_block * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES);
        vag.loop_end_frame =
            static_cast<std::uint32_t>((end_block + 1U) * FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES);
    }
}
} // namespace

abi_status_t ParseVabHeaderImpl(const formats_audio_vab_parse_request_t* request,
                                formats_audio_vab_parse_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->vh_data == nullptr || request->vh_size < FORMATS_AUDIO_VAB_HEADER_MIN_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->vb_data == nullptr && request->vb_size > 0U)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if ((request->programs == nullptr && request->program_capacity > 0U) ||
        (request->tones == nullptr && request->tone_capacity > 0U) ||
        (request->vags == nullptr && request->vag_capacity > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint8_t* vh = request->vh_data;
    if (std::memcmp(vh, kVabMagic, sizeof(kVabMagic)) != 0)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t program_count = ReadLe16(vh + kOffProgramCount);
    const std::size_t tone_bytes = ToneTableBytes(program_count);
    const std::size_t expected_size =
        kToneTableOffset + tone_bytes + (FORMATS_AUDIO_VAB_SIZE_ENTRIES * 2U);
    if (request->vh_size != expected_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t vag_count = ReadLe16(vh + kOffVagCount);
    if (vag_count >= FORMATS_AUDIO_VAB_SIZE_ENTRIES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(result);
    result->version = ReadLe32(vh + kOffVersion);
    result->id = ReadLe32(vh + kOffId);
    result->file_size = ReadLe32(vh + kOffFileSize);
    result->header_size = static_cast<std::uint32_t>(expected_size);
    result->program_count = program_count;
    result->declared_tones = ReadLe16(vh + kOffDeclaredTones);
    result->vag_count = vag_count;
    result->master_vol = vh[kOffMasterVol];
    result->master_pan = vh[kOffMasterPan];
    result->attr1 = vh[kOffAttr1];
    result->attr2 = vh[kOffAttr2];

    const std::size_t prog_to_copy =
        std::min(request->program_capacity, std::size_t{FORMATS_AUDIO_VAB_PROGRAM_COUNT});
    for (std::size_t i = 0; i < prog_to_copy; ++i)
    {
        request->programs[i] = ReadProgram(vh, i);
    }
    result->programs_written = static_cast<std::uint32_t>(prog_to_copy);

    std::uint16_t usable_tones = 0U;
    std::size_t tones_written = 0U;
    for (std::size_t block = 0; block < program_count; ++block)
    {
        for (std::size_t slot = 0; slot < FORMATS_AUDIO_VAB_TONES_PER_PROGRAM; ++slot)
        {
            const formats_audio_vab_tone_t tone = ReadTone(vh, block, slot);
            if (ToneIsUsable(tone, vag_count))
            {
                ++usable_tones;
            }
            if (tones_written < request->tone_capacity)
            {
                request->tones[tones_written++] = tone;
            }
        }
    }
    result->usable_tones = usable_tones;
    result->tones_written = static_cast<std::uint32_t>(tones_written);

    const std::size_t size_table_offset = kToneTableOffset + tone_bytes;
    std::uint32_t cursor = 0U;
    std::size_t vags_written = 0U;
    if (request->vag_capacity > 0U)
    {
        request->vags[vags_written++] = formats_audio_vab_vag_t{};
    }
    for (std::uint32_t index = 1U; index <= vag_count; ++index)
    {
        const std::uint16_t units = ReadLe16(vh + size_table_offset + (index * 2U));
        const std::uint32_t size = static_cast<std::uint32_t>(units) * kVagSizeUnitBytes;
        formats_audio_vab_vag_t vag{};
        vag.index = index;
        vag.offset = cursor;
        vag.size = size;
        ScanVagFlags(request->vb_data, request->vb_size, vag);
        if (vags_written < request->vag_capacity)
        {
            request->vags[vags_written++] = vag;
        }
        const std::uint64_t next = static_cast<std::uint64_t>(cursor) + size;
        cursor = next > UINT32_MAX ? UINT32_MAX : static_cast<std::uint32_t>(next);
    }
    result->vags_written = static_cast<std::uint32_t>(vags_written);
    return ABI_STATUS_OK;
}
} // namespace formats::audio::detail
