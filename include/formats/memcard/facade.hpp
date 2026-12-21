#pragma once

#include "formats/memcard/abi.h"
#include "sdk/abi.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace formats::memcard
{
inline constexpr std::size_t kCardBytes = FORMATS_MEMCARD_CARD_BYTES;
inline constexpr std::size_t kFrameBytes = FORMATS_MEMCARD_FRAME_BYTES;
inline constexpr std::size_t kBlockBytes = FORMATS_MEMCARD_BLOCK_BYTES;
inline constexpr std::uint32_t kSlotCount = FORMATS_MEMCARD_SLOT_COUNT;
inline constexpr std::size_t kSlotNameBytes = FORMATS_MEMCARD_SLOT_NAME_BYTES;
inline constexpr std::uint32_t kModuleId = 0x1001U;

inline bool api_compatible(const formats_memcard_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_MEMCARD_API_VERSION,
                                  sizeof(formats_memcard_api_t)) &&
           api->frame_checksum != nullptr && api->format_blank != nullptr &&
           api->validate_image != nullptr && api->read_slot != nullptr &&
           api->write_slot_entry != nullptr;
}

struct SlotInfo
{
    bool occupied = false;
    bool writable_single_block = false;
    std::string filename;
};

class Codec
{
  public:
    explicit Codec(const formats_memcard_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<std::uint8_t>
    frame_checksum(std::span<const std::uint8_t> frame) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_memcard_checksum_request_t request{};
        request.header = sdk::header_for<formats_memcard_checksum_request_t>(FORMATS_MEMCARD_API_VERSION);
        request.frame = frame.data();
        request.frame_size = frame.size();
        formats_memcard_checksum_result_t result{};
        const abi_status_t status = m_api->frame_checksum(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "memcard frame_checksum failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_MEMCARD_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard checksum result header incompatible",
                        __FILE__, __LINE__);
        }
        return result.checksum;
    }

    [[nodiscard]] sdk::Result<void> format_blank(std::span<std::uint8_t> card) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_memcard_format_request_t request{};
        request.header = sdk::header_for<formats_memcard_format_request_t>(FORMATS_MEMCARD_API_VERSION);
        request.card = card.data();
        request.card_size = card.size();
        const abi_status_t status = m_api->format_blank(&request);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "memcard format_blank failed", __FILE__, __LINE__);
        }
        return {};
    }

    [[nodiscard]] sdk::Result<bool> validate_image(std::span<const std::uint8_t> card) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_memcard_validate_request_t request{};
        request.header = sdk::header_for<formats_memcard_validate_request_t>(FORMATS_MEMCARD_API_VERSION);
        request.card = card.data();
        request.card_size = card.size();
        formats_memcard_validate_result_t result{};
        const abi_status_t status = m_api->validate_image(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "memcard validate_image failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_MEMCARD_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard validate result header incompatible",
                        __FILE__, __LINE__);
        }
        return result.valid != 0U;
    }

    [[nodiscard]] sdk::Result<SlotInfo> read_slot(std::span<const std::uint8_t> card,
                                                  std::uint32_t slot) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_memcard_slot_request_t request{};
        request.header = sdk::header_for<formats_memcard_slot_request_t>(FORMATS_MEMCARD_API_VERSION);
        request.card = card.data();
        request.card_size = card.size();
        request.slot = slot;
        formats_memcard_slot_result_t result{};
        const abi_status_t status = m_api->read_slot(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "memcard read_slot failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_MEMCARD_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard slot result header incompatible",
                        __FILE__, __LINE__);
        }
        SlotInfo info{};
        info.occupied = result.occupied != 0U;
        info.writable_single_block = result.writable_single_block != 0U;
        info.filename.assign(result.filename, result.name_length);
        return info;
    }

    [[nodiscard]] sdk::Result<void> write_slot_entry(std::span<std::uint8_t> card,
                                                     std::uint32_t slot,
                                                     std::string_view filename) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "memcard API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_memcard_write_slot_request_t request{};
        request.header =
            sdk::header_for<formats_memcard_write_slot_request_t>(FORMATS_MEMCARD_API_VERSION);
        request.card = card.data();
        request.card_size = card.size();
        request.slot = slot;
        request.filename = filename.data();
        request.filename_size = filename.size();
        const abi_status_t status = m_api->write_slot_entry(&request);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "memcard write_slot_entry failed", __FILE__, __LINE__);
        }
        return {};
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

    const formats_memcard_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::memcard
