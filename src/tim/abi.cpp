#include "formats/tim/abi.h"
#include "codec.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace
{
constexpr std::size_t kRgbaBytesPerPixel = 4U;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_TIM_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

void InitResultHeader(abi_header_t* header, std::size_t size) noexcept
{
    header->abi_version = FORMATS_TIM_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(size);
}

abi_status_t InspectImpl(const formats_tim_inspect_request_t* request,
                         formats_tim_inspect_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats_tim_inspect_result_t info{};
    const abi_status_t status = formats::tim::detail::ParseTim(request->data, request->size, &info);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = info;
    InitResultHeader(&result->header, sizeof(*result));
    return ABI_STATUS_OK;
}

abi_status_t DecodeRgbaImpl(const formats_tim_decode_request_t* request,
                            formats_tim_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats_tim_inspect_result_t info{};
    const abi_status_t status = formats::tim::detail::ParseTim(request->data, request->size, &info);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::size_t pixels =
        static_cast<std::size_t>(info.pixel_width) * static_cast<std::size_t>(info.pixel_height);
    if (pixels > std::numeric_limits<std::size_t>::max() / kRgbaBytesPerPixel)
    {
        return ABI_STATUS_OUT_OF_MEMORY;
    }
    const std::size_t needed = pixels * kRgbaBytesPerPixel;
    *result = formats_tim_decode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->pixel_width = info.pixel_width;
    result->pixel_height = info.pixel_height;
    result->bytes_needed = needed;
    if (request->out_capacity < needed)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (needed > 0U && request->out_rgba == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return formats::tim::detail::DecodeTimRgba(request, info, &result->bytes_written);
}

abi_status_t EncodeImpl(const formats_tim_encode_request_t* request,
                        formats_tim_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_tim_encode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    return formats::tim::detail::EncodeTim(request, result);
}

abi_status_t Rgb555ToRgbaImpl(const formats_tim_rgb555_to_rgba_request_t* request,
                              formats_tim_convert_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->pixel_count > std::numeric_limits<std::size_t>::max() / kRgbaBytesPerPixel)
    {
        return ABI_STATUS_OUT_OF_MEMORY;
    }
    const std::size_t needed = request->pixel_count * kRgbaBytesPerPixel;
    *result = formats_tim_convert_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->units_needed = needed;
    if (request->out_capacity < needed)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (request->pixel_count > 0U &&
        (request->src_rgb555 == nullptr || request->out_rgba == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const bool zero_tp = request->zero_is_transparent != 0U;
    for (std::size_t i = 0; i < request->pixel_count; ++i)
    {
        formats::tim::detail::DecodeRgb555Pixel(request->src_rgb555[i], request->color_mode,
                                                zero_tp,
                                                request->out_rgba + (i * kRgbaBytesPerPixel));
    }
    result->pixels_written = request->pixel_count;
    return ABI_STATUS_OK;
}

abi_status_t RgbaToRgb555Impl(const formats_tim_rgba_to_rgb555_request_t* request,
                              formats_tim_convert_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_tim_convert_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->units_needed = request->pixel_count;
    if (request->out_capacity_words < request->pixel_count)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (request->pixel_count > 0U &&
        (request->src_rgba == nullptr || request->out_rgb555 == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const bool stp = request->stp_for_semi != 0U;
    for (std::size_t i = 0; i < request->pixel_count; ++i)
    {
        request->out_rgb555[i] = formats::tim::detail::EncodeRgb555Pixel(
            request->src_rgba + (i * kRgbaBytesPerPixel), request->alpha_threshold, stp);
    }
    result->pixels_written = request->pixel_count;
    return ABI_STATUS_OK;
}

constexpr formats_tim_api_t kApi = {
    .header = {.abi_version = FORMATS_TIM_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_tim_api_t))},
    .inspect = &InspectImpl,
    .decode_rgba = &DecodeRgbaImpl,
    .encode = &EncodeImpl,
    .rgb555_to_rgba8888 = &Rgb555ToRgbaImpl,
    .rgba8888_to_rgb555 = &RgbaToRgb555Impl,
};
} // namespace

extern "C" FORMATS_TIM_PUBLIC const formats_tim_api_t* formats_tim_api(void)
{
    return &kApi;
}
