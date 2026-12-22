#include "exe_internal.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace formats::exe::detail
{
std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}

void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & 0xFFU);
    data[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data[2] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data[3] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

bool HasPsxMagic(const std::uint8_t* data, std::size_t size) noexcept
{
    if (data == nullptr || size < FORMATS_EXE_HEADER_BYTES)
    {
        return false;
    }
    return std::memcmp(data, kPsxExeMagic, FORMATS_EXE_MAGIC_BYTES) == 0;
}

abi_status_t ParseExeHeader(const std::uint8_t* data, std::size_t size,
                            formats_exe_header_t* out) noexcept
{
    if (data == nullptr || out == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (!HasPsxMagic(data, size))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t text_size = static_cast<std::size_t>(ReadLe32(data + kOffTextSize));
    if (text_size > (size - FORMATS_EXE_HEADER_BYTES))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }

    *out = formats_exe_header_t{};
    out->header.abi_version = FORMATS_EXE_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->initial_pc = ReadLe32(data + kOffInitialPc);
    out->initial_gp = ReadLe32(data + kOffInitialGp);
    out->load_address = ReadLe32(data + kOffLoadAddress);
    out->text_size = static_cast<std::uint32_t>(text_size);
    out->data_address = ReadLe32(data + kOffDataAddress);
    out->data_size = ReadLe32(data + kOffDataSize);
    out->bss_address = ReadLe32(data + kOffBssAddress);
    out->bss_size = ReadLe32(data + kOffBssSize);
    out->sp_base = ReadLe32(data + kOffSpBase);
    out->sp_offset = ReadLe32(data + kOffSpOffset);

    const char* marker_src = reinterpret_cast<const char*>(data + FORMATS_EXE_MARKER_OFFSET);
    const void* nul = std::memchr(marker_src, '\0', FORMATS_EXE_MARKER_CAPACITY);
    const std::size_t marker_len =
        nul != nullptr ? static_cast<std::size_t>(static_cast<const char*>(nul) - marker_src)
                       : std::size_t{FORMATS_EXE_MARKER_CAPACITY};
    std::memcpy(out->marker, marker_src, marker_len);
    out->marker[marker_len] = '\0';
    out->marker_length = static_cast<std::uint32_t>(marker_len);
    return ABI_STATUS_OK;
}

abi_status_t EncodeExeImage(const formats_exe_header_t* header, const std::uint8_t* payload,
                            std::size_t payload_size, std::uint8_t* out_data,
                            std::size_t out_capacity, std::size_t* out_written) noexcept
{
    if (header == nullptr || out_data == nullptr || out_written == nullptr ||
        (payload == nullptr && payload_size > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (payload_size > std::numeric_limits<std::uint32_t>::max())
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (out_capacity < FORMATS_EXE_HEADER_BYTES ||
        payload_size > (out_capacity - FORMATS_EXE_HEADER_BYTES))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (header->marker_length > FORMATS_EXE_MARKER_CAPACITY)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }

    std::memset(out_data, 0, FORMATS_EXE_HEADER_BYTES);
    std::memcpy(out_data, kPsxExeMagic, FORMATS_EXE_MAGIC_BYTES);
    WriteLe32(out_data + kOffInitialPc, header->initial_pc);
    WriteLe32(out_data + kOffInitialGp, header->initial_gp);
    WriteLe32(out_data + kOffLoadAddress, header->load_address);
    WriteLe32(out_data + kOffTextSize, static_cast<std::uint32_t>(payload_size));
    WriteLe32(out_data + kOffDataAddress, header->data_address);
    WriteLe32(out_data + kOffDataSize, header->data_size);
    WriteLe32(out_data + kOffBssAddress, header->bss_address);
    WriteLe32(out_data + kOffBssSize, header->bss_size);
    WriteLe32(out_data + kOffSpBase, header->sp_base);
    WriteLe32(out_data + kOffSpOffset, header->sp_offset);

    if (header->marker_length > 0U)
    {
        std::memcpy(out_data + FORMATS_EXE_MARKER_OFFSET, header->marker, header->marker_length);
    }
    if (payload_size > 0U)
    {
        std::memcpy(out_data + FORMATS_EXE_HEADER_BYTES, payload, payload_size);
    }
    *out_written = FORMATS_EXE_HEADER_BYTES + payload_size;
    return ABI_STATUS_OK;
}

abi_status_t ResolveSlice(const std::uint8_t* data, std::size_t size, std::uint32_t ram_address,
                          std::size_t length, std::size_t* out_offset) noexcept
{
    if (out_offset == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats_exe_header_t hdr{};
    const abi_status_t status = ParseExeHeader(data, size, &hdr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (ram_address < hdr.load_address)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    const std::size_t rel = static_cast<std::size_t>(ram_address - hdr.load_address);
    if (rel > hdr.text_size || length > (static_cast<std::size_t>(hdr.text_size) - rel))
    {
        return ABI_STATUS_NOT_FOUND;
    }
    *out_offset = FORMATS_EXE_HEADER_BYTES + rel;
    return ABI_STATUS_OK;
}

abi_status_t EncodeOverlayHeader(const formats_exe_overlay_header_t* overlay, std::uint8_t* out,
                                 std::size_t capacity, std::size_t* out_written) noexcept
{
    if (overlay == nullptr || out == nullptr || out_written == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (capacity < FORMATS_EXE_OVERLAY_HEADER_BYTES)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (overlay->format_version != FORMATS_EXE_OVERLAY_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    if (overlay->text_size > 0U && overlay->entry_offset >= overlay->text_size)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (overlay->load_address > std::numeric_limits<std::uint32_t>::max() - overlay->text_size)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint32_t text_end = overlay->load_address + overlay->text_size;
    if (text_end > std::numeric_limits<std::uint32_t>::max() - overlay->bss_size)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }

    WriteLe32(out + kOvOffMagic, FORMATS_EXE_OVERLAY_MAGIC);
    WriteLe32(out + kOvOffVersion, overlay->format_version);
    WriteLe32(out + kOvOffId, overlay->overlay_id);
    WriteLe32(out + kOvOffLoadAddress, overlay->load_address);
    WriteLe32(out + kOvOffTextSize, overlay->text_size);
    WriteLe32(out + kOvOffBssSize, overlay->bss_size);
    WriteLe32(out + kOvOffEntryOffset, overlay->entry_offset);
    WriteLe32(out + kOvOffFlags, overlay->flags);
    *out_written = FORMATS_EXE_OVERLAY_HEADER_BYTES;
    return ABI_STATUS_OK;
}

abi_status_t ParseOverlayHeader(const std::uint8_t* data, std::size_t size,
                                formats_exe_overlay_header_t* out) noexcept
{
    if (data == nullptr || out == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (size < FORMATS_EXE_OVERLAY_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t magic = ReadLe32(data + kOvOffMagic);
    const std::uint32_t version = ReadLe32(data + kOvOffVersion);
    if (magic != FORMATS_EXE_OVERLAY_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (version != FORMATS_EXE_OVERLAY_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }

    const std::uint32_t load_addr = ReadLe32(data + kOvOffLoadAddress);
    const std::uint32_t text_size = ReadLe32(data + kOvOffTextSize);
    const std::uint32_t bss_size = ReadLe32(data + kOvOffBssSize);
    const std::uint32_t entry_offset = ReadLe32(data + kOvOffEntryOffset);
    if (text_size > 0U && entry_offset >= text_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (load_addr > std::numeric_limits<std::uint32_t>::max() - text_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if ((load_addr + text_size) > std::numeric_limits<std::uint32_t>::max() - bss_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (text_size > (size - FORMATS_EXE_OVERLAY_HEADER_BYTES))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }

    *out = formats_exe_overlay_header_t{};
    out->header.abi_version = FORMATS_EXE_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->magic = magic;
    out->format_version = version;
    out->overlay_id = ReadLe32(data + kOvOffId);
    out->load_address = load_addr;
    out->text_size = text_size;
    out->bss_size = bss_size;
    out->entry_offset = entry_offset;
    out->flags = ReadLe32(data + kOvOffFlags);
    return ABI_STATUS_OK;
}
} // namespace formats::exe::detail
