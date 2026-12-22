#include "codec.hpp"

#include <cstring>
#include <limits>

namespace formats::tim::detail
{
namespace
{
constexpr std::uint16_t kChannel5Mask = 0x1FU;
constexpr std::uint16_t kStpBit = 0x8000U;
constexpr std::uint32_t kGreenShift = 5U;
constexpr std::uint32_t kBlueShift = 10U;
constexpr std::uint32_t kChannelShift3 = 3U;
constexpr std::uint32_t kChannelShift2 = 2U;
constexpr std::size_t kRgbaBytesPerPixel = 4U;
constexpr std::size_t kRgb24BytesPerPixel = 3U;
constexpr std::size_t kWordBytes = 2U;
constexpr std::size_t kPixelsPer4BppWord = 4U;
constexpr std::size_t kPixelsPer8BppWord = 2U;
constexpr std::uint8_t kNibbleMask = 0x0FU;
constexpr std::uint32_t kNibbleBits = 4U;
constexpr std::size_t kBlockPosXOffset = 4U;
constexpr std::size_t kBlockPosYOffset = 6U;
constexpr std::size_t kBlockWidthOffset = 8U;
constexpr std::size_t kBlockHeightOffset = 10U;
constexpr std::size_t kHeaderFlagsOffset = 4U;
constexpr std::uint8_t kSemiTransAlpha = 128U;

std::uint8_t Expand5To8(std::uint16_t value, std::uint32_t color_mode) noexcept
{
    const std::uint16_t c = value & kChannel5Mask;
    if (color_mode == FORMATS_TIM_COLOR_SHIFT)
    {
        return static_cast<std::uint8_t>(c << kChannelShift3);
    }
    return static_cast<std::uint8_t>((c << kChannelShift3) | (c >> kChannelShift2));
}

abi_status_t ReadBlock(const std::uint8_t* data, std::size_t size, std::size_t at,
                       formats_tim_block_info_t* out, std::size_t* next_offset) noexcept
{
    if (at > size || size - at < FORMATS_TIM_BLOCK_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t length = ReadLe32(data + at);
    if (length < FORMATS_TIM_BLOCK_HEADER_BYTES || (length % kWordBytes) != 0U ||
        length > size - at)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t w = ReadLe16(data + at + kBlockWidthOffset);
    const std::uint16_t h = ReadLe16(data + at + kBlockHeightOffset);
    const std::size_t payload = static_cast<std::size_t>(length) - FORMATS_TIM_BLOCK_HEADER_BYTES;
    const std::size_t expected_words = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (expected_words > (std::numeric_limits<std::size_t>::max() / kWordBytes) ||
        (expected_words * kWordBytes) != payload)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    out->vram_x = ReadLe16(data + at + kBlockPosXOffset);
    out->vram_y = ReadLe16(data + at + kBlockPosYOffset);
    out->word_width = w;
    out->height = h;
    out->data_offset = at + FORMATS_TIM_BLOCK_HEADER_BYTES;
    out->data_bytes = payload;
    *next_offset = at + length;
    return ABI_STATUS_OK;
}
} // namespace

void DecodeRgb555Pixel(std::uint16_t word, std::uint32_t color_mode, bool zero_transparent,
                       std::uint8_t* dst) noexcept
{
    dst[0] = Expand5To8(word, color_mode);
    dst[1] = Expand5To8(static_cast<std::uint16_t>(word >> kGreenShift), color_mode);
    dst[2] = Expand5To8(static_cast<std::uint16_t>(word >> kBlueShift), color_mode);
    dst[3] = (zero_transparent && word == 0U) ? FORMATS_TIM_ALPHA_TRANSPARENT
                                              : FORMATS_TIM_ALPHA_OPAQUE;
}

std::uint16_t EncodeRgb555Pixel(const std::uint8_t* src, std::uint8_t alpha_threshold,
                                bool stp_for_semi) noexcept
{
    const std::uint8_t a = src[3];
    if (a < alpha_threshold)
    {
        return 0U;
    }
    const std::uint16_t r = static_cast<std::uint16_t>(src[0] >> kChannelShift3);
    const std::uint16_t g = static_cast<std::uint16_t>(src[1] >> kChannelShift3);
    const std::uint16_t b = static_cast<std::uint16_t>(src[2] >> kChannelShift3);
    std::uint16_t word = static_cast<std::uint16_t>(r | (g << kGreenShift) | (b << kBlueShift));
    if (stp_for_semi && a < FORMATS_TIM_ALPHA_OPAQUE && a >= kSemiTransAlpha)
    {
        word = static_cast<std::uint16_t>(word | kStpBit);
    }
    return word;
}

abi_status_t ParseTim(const std::uint8_t* data, std::size_t size,
                      formats_tim_inspect_result_t* out) noexcept
{
    if (data == nullptr || size < FORMATS_TIM_HEADER_BYTES || ReadLe32(data) != FORMATS_TIM_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t flags = ReadLe32(data + kHeaderFlagsOffset);
    const std::uint32_t mode = flags & FORMATS_TIM_FLAG_MODE_MASK;
    if (mode > FORMATS_TIM_MODE_24BPP)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    *out = formats_tim_inspect_result_t{};
    out->mode = mode;
    out->has_clut = (flags & FORMATS_TIM_FLAG_HAS_CLUT) != 0U ? 1U : 0U;
    std::size_t at = FORMATS_TIM_HEADER_BYTES;
    if (out->has_clut != 0U)
    {
        const abi_status_t status = ReadBlock(data, size, at, &out->clut, &at);
        if (status != ABI_STATUS_OK)
        {
            return status;
        }
    }
    const abi_status_t status = ReadBlock(data, size, at, &out->image, &at);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::uint32_t word_w = out->image.word_width;
    if (mode == FORMATS_TIM_MODE_4BPP)
    {
        out->pixel_width = word_w * static_cast<std::uint32_t>(kPixelsPer4BppWord);
    }
    else if (mode == FORMATS_TIM_MODE_8BPP)
    {
        out->pixel_width = word_w * static_cast<std::uint32_t>(kPixelsPer8BppWord);
    }
    else if (mode == FORMATS_TIM_MODE_16BPP)
    {
        out->pixel_width = word_w;
    }
    else
    {
        const std::uint32_t row_bytes = word_w * static_cast<std::uint32_t>(kWordBytes);
        if ((row_bytes % kRgb24BytesPerPixel) != 0U)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out->pixel_width = row_bytes / static_cast<std::uint32_t>(kRgb24BytesPerPixel);
    }
    out->pixel_height = out->image.height;
    return ABI_STATUS_OK;
}

abi_status_t DecodeTimRgba(const formats_tim_decode_request_t* request,
                           const formats_tim_inspect_result_t& info,
                           std::size_t* bytes_written) noexcept
{
    const std::size_t pixels =
        static_cast<std::size_t>(info.pixel_width) * static_cast<std::size_t>(info.pixel_height);
    const bool zero_tp = request->zero_is_transparent != 0U;
    const std::uint8_t* img = request->data + info.image.data_offset;
    if (info.mode == FORMATS_TIM_MODE_4BPP || info.mode == FORMATS_TIM_MODE_8BPP)
    {
        if (info.has_clut == 0U || request->clut_row >= info.clut.height)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        const std::uint8_t* clut = request->data + info.clut.data_offset +
                                   (static_cast<std::size_t>(request->clut_row) *
                                    static_cast<std::size_t>(info.clut.word_width) * kWordBytes);
        const std::size_t colors = info.clut.word_width;
        for (std::size_t i = 0; i < pixels; ++i)
        {
            const std::size_t idx = (info.mode == FORMATS_TIM_MODE_4BPP)
                                        ? ((img[i / 2U] >> ((i & 1U) * kNibbleBits)) & kNibbleMask)
                                        : img[i];
            if (idx >= colors)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            DecodeRgb555Pixel(ReadLe16(clut + (idx * kWordBytes)), request->color_mode, zero_tp,
                              request->out_rgba + (i * kRgbaBytesPerPixel));
        }
    }
    else if (info.mode == FORMATS_TIM_MODE_16BPP)
    {
        for (std::size_t i = 0; i < pixels; ++i)
        {
            DecodeRgb555Pixel(ReadLe16(img + (i * kWordBytes)), request->color_mode, zero_tp,
                              request->out_rgba + (i * kRgbaBytesPerPixel));
        }
    }
    else
    {
        for (std::size_t i = 0; i < pixels; ++i)
        {
            const std::uint8_t* src = img + (i * kRgb24BytesPerPixel);
            std::uint8_t* dst = request->out_rgba + (i * kRgbaBytesPerPixel);
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = FORMATS_TIM_ALPHA_OPAQUE;
        }
    }
    *bytes_written = pixels * kRgbaBytesPerPixel;
    return ABI_STATUS_OK;
}

abi_status_t EncodeTim(const formats_tim_encode_request_t* request,
                       formats_tim_encode_result_t* result) noexcept
{
    if (request->mode > FORMATS_TIM_MODE_24BPP)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const std::size_t img_expected = static_cast<std::size_t>(request->image_word_width) *
                                     static_cast<std::size_t>(request->image_height) * kWordBytes;
    if (request->image_size != img_expected || (img_expected > 0U && request->image_data == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t total = FORMATS_TIM_HEADER_BYTES + FORMATS_TIM_BLOCK_HEADER_BYTES + img_expected;
    std::size_t clut_expected = 0U;
    if (request->has_clut != 0U)
    {
        clut_expected = static_cast<std::size_t>(request->clut_word_width) *
                        static_cast<std::size_t>(request->clut_height) * kWordBytes;
        if (request->clut_size != clut_expected ||
            (clut_expected > 0U && request->clut_data == nullptr))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        total += FORMATS_TIM_BLOCK_HEADER_BYTES + clut_expected;
    }
    result->bytes_needed = total;
    if (request->out_capacity < total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (request->out_data == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint8_t* out = request->out_data;
    WriteLe32(out, FORMATS_TIM_MAGIC);
    WriteLe32(out + kHeaderFlagsOffset,
              request->mode | ((request->has_clut != 0U) ? FORMATS_TIM_FLAG_HAS_CLUT : 0U));
    std::size_t at = FORMATS_TIM_HEADER_BYTES;
    if (request->has_clut != 0U)
    {
        WriteLe32(out + at, static_cast<std::uint32_t>(FORMATS_TIM_BLOCK_HEADER_BYTES + clut_expected));
        WriteLe16(out + at + kBlockPosXOffset, request->clut_x);
        WriteLe16(out + at + kBlockPosYOffset, request->clut_y);
        WriteLe16(out + at + kBlockWidthOffset, request->clut_word_width);
        WriteLe16(out + at + kBlockHeightOffset, request->clut_height);
        at += FORMATS_TIM_BLOCK_HEADER_BYTES;
        if (clut_expected > 0U)
        {
            std::memcpy(out + at, request->clut_data, clut_expected);
        }
        at += clut_expected;
    }
    WriteLe32(out + at, static_cast<std::uint32_t>(FORMATS_TIM_BLOCK_HEADER_BYTES + img_expected));
    WriteLe16(out + at + kBlockPosXOffset, request->image_x);
    WriteLe16(out + at + kBlockPosYOffset, request->image_y);
    WriteLe16(out + at + kBlockWidthOffset, request->image_word_width);
    WriteLe16(out + at + kBlockHeightOffset, request->image_height);
    at += FORMATS_TIM_BLOCK_HEADER_BYTES;
    if (img_expected > 0U)
    {
        std::memcpy(out + at, request->image_data, img_expected);
    }
    result->bytes_written = total;
    return ABI_STATUS_OK;
}
} // namespace formats::tim::detail
