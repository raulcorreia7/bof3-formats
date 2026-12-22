#include "internal.hpp"

#include <array>
#include <cstring>

namespace formats::disc::detail
{
namespace
{
constexpr std::uint32_t kEdcPolyReflected = 0xD8018001U;
constexpr std::uint32_t kGfPoly = 0x11DU;
constexpr std::uint32_t kMode2 = 2U;
constexpr std::size_t kEccFrom = 12U;
constexpr std::size_t kAddrBytes = 4U;
constexpr std::size_t kPMajors = 86U;
constexpr std::size_t kPMinors = 24U;
constexpr std::size_t kPMult = 2U;
constexpr std::size_t kPStep = 86U;
constexpr std::size_t kQMajors = 52U;
constexpr std::size_t kQMinors = 43U;
constexpr std::size_t kQMult = 86U;
constexpr std::size_t kQStep = 88U;
constexpr std::array<std::uint8_t, FORMATS_DISC_SYNC_BYTES> kSyncPattern = {
    0x00U, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x00U};

constexpr std::array<std::uint32_t, 256> MakeEdcTable() noexcept
{
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256U; ++i)
    {
        std::uint32_t v = i;
        for (int bit = 0; bit < 8; ++bit)
        {
            v = (v & 1U) != 0U ? ((v >> 1U) ^ kEdcPolyReflected) : (v >> 1U);
        }
        table[i] = v;
    }
    return table;
}

struct GfTables
{
    std::array<std::uint8_t, 256> forward{};
    std::array<std::uint8_t, 256> back{};
};

constexpr GfTables MakeGfTables() noexcept
{
    GfTables t{};
    for (std::uint32_t i = 0; i < 256U; ++i)
    {
        const auto d = static_cast<std::uint8_t>((i << 1U) ^ ((i & 0x80U) != 0U ? kGfPoly : 0U));
        t.forward[i] = d;
        t.back[static_cast<std::uint8_t>(i) ^ d] = static_cast<std::uint8_t>(i);
    }
    return t;
}

constexpr auto kEdcTable = MakeEdcTable();
constexpr auto kGfTables = MakeGfTables();

std::uint32_t ComputeEdc(const std::uint8_t* sector) noexcept
{
    std::uint32_t edc = 0U;
    for (std::size_t i = FORMATS_DISC_RAW_SUBHEADER_OFFSET; i < FORMATS_DISC_EDC_OFFSET; ++i)
    {
        edc = (edc >> 8U) ^ kEdcTable[(edc ^ sector[i]) & 0xFFU];
    }
    return edc;
}

void ComputeParity(const std::uint8_t* sector, std::size_t majors, std::size_t minors,
                   std::size_t mult, std::size_t step, std::uint8_t* out) noexcept
{
    const std::size_t length = majors * minors;
    for (std::size_t major = 0; major < majors; ++major)
    {
        std::size_t index = ((major >> 1U) * mult) + (major & 1U);
        std::uint8_t a = 0U;
        std::uint8_t b = 0U;
        for (std::size_t minor = 0; minor < minors; ++minor)
        {
            const std::uint8_t byte = index < kAddrBytes ? 0U : sector[kEccFrom + index];
            index += step;
            if (index >= length)
            {
                index -= length;
            }
            a ^= byte;
            b ^= byte;
            a = kGfTables.forward[a];
        }
        const std::uint8_t pa = kGfTables.back[kGfTables.forward[a] ^ b];
        out[major] = pa;
        out[majors + major] = static_cast<std::uint8_t>(pa ^ b);
    }
}

bool HasSync(const std::uint8_t* sector) noexcept
{
    return std::memcmp(sector, kSyncPattern.data(), kSyncPattern.size()) == 0;
}
} // namespace

abi_status_t ValidateSectorImpl(const formats_disc_sector_validate_request_t* request,
                                formats_disc_sector_validate_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->sector == nullptr || request->sector_size != FORMATS_DISC_RAW_SECTOR_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint8_t* sec = request->sector;
    const std::uint8_t mode = sec[FORMATS_DISC_RAW_MODE_OFFSET];
    const bool form2 =
        mode == kMode2 && (sec[FORMATS_DISC_RAW_SUBMODE_OFFSET] & FORMATS_DISC_SUBMODE_FORM2) != 0U;
    InitResultHeader(result);
    result->has_sync = HasSync(sec) ? 1U : 0U;
    result->mode = mode;
    result->is_form2 = form2 ? 1U : 0U;
    if (mode == kMode2 && !form2)
    {
        const std::uint32_t edc = ComputeEdc(sec);
        result->edc = edc;
        result->edc_valid = edc == ReadLe32(sec + FORMATS_DISC_EDC_OFFSET) ? 1U : 0U;
        std::array<std::uint8_t, FORMATS_DISC_P_PARITY_BYTES> p{};
        std::array<std::uint8_t, FORMATS_DISC_Q_PARITY_BYTES> q{};
        ComputeParity(sec, kPMajors, kPMinors, kPMult, kPStep, p.data());
        std::array<std::uint8_t, FORMATS_DISC_RAW_SECTOR_BYTES> tmp{};
        std::memcpy(tmp.data(), sec, FORMATS_DISC_P_PARITY_OFFSET);
        std::memcpy(tmp.data() + FORMATS_DISC_P_PARITY_OFFSET, p.data(), p.size());
        ComputeParity(tmp.data(), kQMajors, kQMinors, kQMult, kQStep, q.data());
        const bool p_ok =
            std::memcmp(sec + FORMATS_DISC_P_PARITY_OFFSET, p.data(), p.size()) == 0;
        const bool q_ok =
            std::memcmp(sec + FORMATS_DISC_Q_PARITY_OFFSET, q.data(), q.size()) == 0;
        result->ecc_valid = (result->edc_valid != 0U && p_ok && q_ok) ? 1U : 0U;
    }
    return ABI_STATUS_OK;
}

abi_status_t SealSectorImpl(const formats_disc_sector_request_t* request) noexcept
{
    if (request == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->sector == nullptr || request->sector_size != FORMATS_DISC_RAW_SECTOR_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint8_t* sec = request->sector;
    if (sec[FORMATS_DISC_RAW_MODE_OFFSET] != kMode2 ||
        (sec[FORMATS_DISC_RAW_SUBMODE_OFFSET] & FORMATS_DISC_SUBMODE_FORM2) != 0U)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    WriteLe32(sec + FORMATS_DISC_EDC_OFFSET, ComputeEdc(sec));
    ComputeParity(sec, kPMajors, kPMinors, kPMult, kPStep, sec + FORMATS_DISC_P_PARITY_OFFSET);
    ComputeParity(sec, kQMajors, kQMinors, kQMult, kQStep, sec + FORMATS_DISC_Q_PARITY_OFFSET);
    return ABI_STATUS_OK;
}

abi_status_t ReadSectorImpl(const formats_disc_read_sector_request_t* request,
                            formats_disc_read_sector_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->image == nullptr || request->out_data == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::size_t off = static_cast<std::size_t>(request->lba) * FORMATS_DISC_RAW_SECTOR_BYTES;
    if (off > request->image_size || FORMATS_DISC_RAW_SECTOR_BYTES > request->image_size - off)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    const std::uint8_t* sec = request->image + off;
    const std::uint8_t mode = sec[FORMATS_DISC_RAW_MODE_OFFSET];
    const std::uint8_t submode = sec[FORMATS_DISC_RAW_SUBMODE_OFFSET];
    const bool form2 = mode == kMode2 && (submode & FORMATS_DISC_SUBMODE_FORM2) != 0U;
    const std::size_t src_off = request->include_subheader != 0U ? FORMATS_DISC_RAW_SUBHEADER_OFFSET
                                                                 : FORMATS_DISC_RAW_FORM1_DATA_OFFSET;
    const std::size_t payload_bytes =
        request->include_subheader != 0U
            ? FORMATS_DISC_XA_SECTOR_BYTES
            : (form2 ? FORMATS_DISC_FORM2_DATA_BYTES : FORMATS_DISC_ISO_SECTOR_BYTES);
    if (request->out_capacity < payload_bytes)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    std::memcpy(request->out_data, sec + src_off, payload_bytes);
    InitResultHeader(result);
    result->bytes_written = static_cast<std::uint32_t>(payload_bytes);
    result->address_bcd.minute = sec[FORMATS_DISC_RAW_HEADER_OFFSET];
    result->address_bcd.second = sec[FORMATS_DISC_RAW_HEADER_OFFSET + 1U];
    result->address_bcd.frame = sec[FORMATS_DISC_RAW_HEADER_OFFSET + 2U];
    result->address_bcd.is_bcd = 1U;
    result->mode = mode;
    result->file = sec[FORMATS_DISC_RAW_SUBHEADER_OFFSET];
    result->channel = sec[FORMATS_DISC_RAW_SUBHEADER_OFFSET + 1U];
    result->submode = submode;
    result->coding = sec[FORMATS_DISC_RAW_SUBHEADER_OFFSET + 3U];
    result->is_form2 = form2 ? 1U : 0U;
    return ABI_STATUS_OK;
}
} // namespace formats::disc::detail
