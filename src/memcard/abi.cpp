#include "formats/memcard/abi.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace
{
constexpr std::uint32_t kBlockStateInUseFirst = 0x51U;
constexpr std::uint32_t kBlockStateFree = 0xA0U;
constexpr std::uint32_t kBlockStateMask = 0xF0U;
constexpr std::uint32_t kBrokenSectorWord = 0xFFFFFFFFU;
constexpr std::uint16_t kNextBlockEnd = 0xFFFFU;
constexpr std::size_t kBrokenSectorFrameBegin = 16U;
constexpr std::size_t kBrokenSectorFrameEnd = 36U;
constexpr std::size_t kTestSectorFrame = 63U;
constexpr std::size_t kDirSizeOffset = 4U;
constexpr std::size_t kDirNextOffset = 8U;
constexpr std::size_t kDirNameOffset = 0x0AU;
constexpr std::size_t kFrameChecksumOffset = FORMATS_MEMCARD_FRAME_BYTES - 1U;

std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      static_cast<std::uint16_t>(data[1]) << 8U);
}

std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}

void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & 0xFFU);
    data[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
}

void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & 0xFFU);
    data[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data[2] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data[3] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

std::uint8_t FrameChecksum(const std::uint8_t* frame) noexcept
{
    std::uint8_t checksum = 0U;
    for (std::size_t i = 0; i < kFrameChecksumOffset; ++i)
    {
        checksum = static_cast<std::uint8_t>(checksum ^ frame[i]);
    }
    return checksum;
}

void UpdateFrameChecksum(std::uint8_t* frame) noexcept
{
    frame[kFrameChecksumOffset] = FrameChecksum(frame);
}

std::uint8_t* FrameAt(std::uint8_t* card, std::size_t frame) noexcept
{
    return card + (frame * FORMATS_MEMCARD_FRAME_BYTES);
}

const std::uint8_t* FrameAt(const std::uint8_t* card, std::size_t frame) noexcept
{
    return card + (frame * FORMATS_MEMCARD_FRAME_BYTES);
}

void WriteDirFrame(std::uint8_t* frame, std::uint32_t state, std::uint32_t size, std::uint16_t next,
                   const char* name, std::size_t name_size) noexcept
{
    std::memset(frame, 0, FORMATS_MEMCARD_FRAME_BYTES);
    WriteLe32(frame, state);
    WriteLe32(frame + kDirSizeOffset, size);
    WriteLe16(frame + kDirNextOffset, next);
    const std::size_t copy_size = std::min(name_size, std::size_t{FORMATS_MEMCARD_SLOT_NAME_BYTES});
    if (copy_size > 0U && name != nullptr)
    {
        std::memcpy(frame + kDirNameOffset, name, copy_size);
    }
    UpdateFrameChecksum(frame);
}

std::uint8_t* SlotFrame(std::uint8_t* card, std::size_t card_size, std::uint32_t slot) noexcept
{
    if (card == nullptr || card_size != FORMATS_MEMCARD_CARD_BYTES || slot < 1U ||
        slot > FORMATS_MEMCARD_SLOT_COUNT)
    {
        return nullptr;
    }
    return FrameAt(card, static_cast<std::size_t>(slot));
}

const std::uint8_t* SlotFrame(const std::uint8_t* card, std::size_t card_size,
                              std::uint32_t slot) noexcept
{
    if (card == nullptr || card_size != FORMATS_MEMCARD_CARD_BYTES || slot < 1U ||
        slot > FORMATS_MEMCARD_SLOT_COUNT)
    {
        return nullptr;
    }
    return FrameAt(card, static_cast<std::size_t>(slot));
}

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_MEMCARD_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

abi_status_t ChecksumImpl(const formats_memcard_checksum_request_t* request,
                          formats_memcard_checksum_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->frame == nullptr || request->frame_size != FORMATS_MEMCARD_FRAME_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_memcard_checksum_result_t{};
    result->header.abi_version = FORMATS_MEMCARD_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->checksum = FrameChecksum(request->frame);
    return ABI_STATUS_OK;
}

abi_status_t FormatImpl(const formats_memcard_format_request_t* request) noexcept
{
    if (request == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->card == nullptr || request->card_size != FORMATS_MEMCARD_CARD_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint8_t* card = request->card;
    std::memset(card, 0, FORMATS_MEMCARD_CARD_BYTES);
    std::uint8_t* header = FrameAt(card, 0U);
    header[0] = 'M';
    header[1] = 'C';
    UpdateFrameChecksum(header);
    for (std::size_t slot = 0; slot < FORMATS_MEMCARD_SLOT_COUNT; ++slot)
    {
        WriteDirFrame(FrameAt(card, slot + 1U), kBlockStateFree, 0U, kNextBlockEnd, nullptr, 0U);
    }
    for (std::size_t frame = kBrokenSectorFrameBegin; frame < kBrokenSectorFrameEnd; ++frame)
    {
        WriteDirFrame(FrameAt(card, frame), kBrokenSectorWord, 0U, kNextBlockEnd, nullptr, 0U);
    }
    std::memcpy(FrameAt(card, kTestSectorFrame), header, FORMATS_MEMCARD_FRAME_BYTES);
    return ABI_STATUS_OK;
}

abi_status_t ValidateImpl(const formats_memcard_validate_request_t* request,
                          formats_memcard_validate_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_memcard_validate_result_t{};
    result->header.abi_version = FORMATS_MEMCARD_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->valid = (request->card != nullptr && request->card_size == FORMATS_MEMCARD_CARD_BYTES &&
                     request->card[0] == 'M' && request->card[1] == 'C')
                        ? 1U
                        : 0U;
    return ABI_STATUS_OK;
}

abi_status_t ReadSlotImpl(const formats_memcard_slot_request_t* request,
                          formats_memcard_slot_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->card == nullptr || request->card_size != FORMATS_MEMCARD_CARD_BYTES ||
        request->slot < 1U || request->slot > FORMATS_MEMCARD_SLOT_COUNT)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_memcard_slot_result_t{};
    result->header.abi_version = FORMATS_MEMCARD_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    const std::uint8_t* frame =
        SlotFrame(request->card, request->card_size, request->slot);
    const std::uint32_t state = ReadLe32(frame);
    result->occupied = state == kBlockStateInUseFirst ? 1U : 0U;
    const bool free_state = (state & kBlockStateMask) == kBlockStateFree;
    const bool single_block = state == kBlockStateInUseFirst &&
                              ReadLe16(frame + kDirNextOffset) == kNextBlockEnd;
    result->writable_single_block = (free_state || single_block) ? 1U : 0U;
    const char* name = reinterpret_cast<const char*>(frame + kDirNameOffset);
    const void* end = std::memchr(name, '\0', FORMATS_MEMCARD_SLOT_NAME_BYTES);
    const std::size_t length =
        end != nullptr ? static_cast<std::size_t>(static_cast<const char*>(end) - name)
                       : std::size_t{FORMATS_MEMCARD_SLOT_NAME_BYTES};
    std::memcpy(result->filename, name, length);
    result->filename[length] = '\0';
    result->name_length = static_cast<std::uint32_t>(length);
    return ABI_STATUS_OK;
}

abi_status_t WriteSlotImpl(const formats_memcard_write_slot_request_t* request) noexcept
{
    if (request == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->card == nullptr || request->card_size != FORMATS_MEMCARD_CARD_BYTES ||
        request->slot < 1U || request->slot > FORMATS_MEMCARD_SLOT_COUNT ||
        (request->filename == nullptr && request->filename_size > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint8_t* frame = SlotFrame(request->card, request->card_size, request->slot);
    if (frame == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    WriteDirFrame(frame, kBlockStateInUseFirst, FORMATS_MEMCARD_BLOCK_BYTES, kNextBlockEnd,
                  request->filename, request->filename_size);
    return ABI_STATUS_OK;
}

constexpr formats_memcard_api_t kApi = {
    .header = {.abi_version = FORMATS_MEMCARD_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_memcard_api_t))},
    .frame_checksum = &ChecksumImpl,
    .format_blank = &FormatImpl,
    .validate_image = &ValidateImpl,
    .read_slot = &ReadSlotImpl,
    .write_slot_entry = &WriteSlotImpl,
};
} // namespace

extern "C" FORMATS_MEMCARD_PUBLIC const formats_memcard_api_t* formats_memcard_api(void)
{
    return &kApi;
}
