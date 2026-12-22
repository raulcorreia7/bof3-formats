#include "internal.hpp"

namespace formats::disc::detail
{
namespace
{
constexpr std::uint32_t kMaxBcdDecimal = 99U;

bool EncodeBcd(std::uint32_t value, std::uint8_t& out) noexcept
{
    if (value > kMaxBcdDecimal)
    {
        return false;
    }
    out = static_cast<std::uint8_t>(((value / 10U) << 4U) | (value % 10U));
    return true;
}

bool DecodeBcd(std::uint8_t value, std::uint32_t& out) noexcept
{
    const std::uint32_t hi = value >> 4U;
    const std::uint32_t lo = value & 0x0FU;
    if (hi > 9U || lo > 9U)
    {
        return false;
    }
    out = (hi * 10U) + lo;
    return true;
}
} // namespace

abi_status_t LbaToMsfImpl(const formats_disc_lba_to_msf_request_t* request,
                          formats_disc_lba_to_msf_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    constexpr std::uint32_t kSectorsPerMin =
        FORMATS_DISC_SECONDS_PER_MINUTE * FORMATS_DISC_SECTORS_PER_SECOND;
    if (request->lba > UINT32_MAX - FORMATS_DISC_LEAD_IN_SECTORS)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint32_t total = request->lba + FORMATS_DISC_LEAD_IN_SECTORS;
    const std::uint32_t minutes = total / kSectorsPerMin;
    const std::uint32_t seconds = (total / FORMATS_DISC_SECTORS_PER_SECOND) %
                                  FORMATS_DISC_SECONDS_PER_MINUTE;
    const std::uint32_t frames = total % FORMATS_DISC_SECTORS_PER_SECOND;
    InitResultHeader(result);
    if (request->encode_bcd != 0U)
    {
        if (!EncodeBcd(minutes, result->msf.minute) || !EncodeBcd(seconds, result->msf.second) ||
            !EncodeBcd(frames, result->msf.frame))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        result->msf.is_bcd = 1U;
    }
    else
    {
        if (minutes > UINT8_MAX)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        result->msf.minute = static_cast<std::uint8_t>(minutes);
        result->msf.second = static_cast<std::uint8_t>(seconds);
        result->msf.frame = static_cast<std::uint8_t>(frames);
        result->msf.is_bcd = 0U;
    }
    return ABI_STATUS_OK;
}

abi_status_t MsfToLbaImpl(const formats_disc_msf_to_lba_request_t* request,
                          formats_disc_msf_to_lba_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint32_t minutes = request->msf.minute;
    std::uint32_t seconds = request->msf.second;
    std::uint32_t frames = request->msf.frame;
    if (request->msf.is_bcd != 0U)
    {
        if (!DecodeBcd(request->msf.minute, minutes) || !DecodeBcd(request->msf.second, seconds) ||
            !DecodeBcd(request->msf.frame, frames))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    if (seconds >= FORMATS_DISC_SECONDS_PER_MINUTE || frames >= FORMATS_DISC_SECTORS_PER_SECOND)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint32_t total =
        ((minutes * FORMATS_DISC_SECONDS_PER_MINUTE) + seconds) * FORMATS_DISC_SECTORS_PER_SECOND +
        frames;
    if (total < FORMATS_DISC_LEAD_IN_SECTORS)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitResultHeader(result);
    result->lba = total - FORMATS_DISC_LEAD_IN_SECTORS;
    return ABI_STATUS_OK;
}
} // namespace formats::disc::detail
