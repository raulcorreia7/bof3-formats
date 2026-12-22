#include "character_internal.hpp"

namespace
{
using namespace formats::character::detail;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_CHARACTER_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

abi_status_t ValidateBundleImpl(const formats_character_buffer_request_t* request,
                                formats_character_bundle_desc_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ParseBundleHeader(request->data, request->data_size, result);
}

abi_status_t EncodeBundleImpl(const formats_character_encode_request_t* request,
                              formats_character_encode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    const abi_status_t status = EncodeBundle(request, &written);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_character_encode_result_t{};
    result->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->bytes_written = written;
    return ABI_STATUS_OK;
}

abi_status_t DecodeBundleImpl(const formats_character_decode_request_t* request,
                              formats_character_decode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return DecodeBundle(request, result);
}

abi_status_t LookupAnimImpl(const formats_character_lookup_request_t* request,
                            formats_character_anim_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return LookupAnim(request->data, request->data_size, request->target_id, result);
}

abi_status_t LookupFrameImpl(const formats_character_lookup_request_t* request,
                             formats_character_frame_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return LookupFrame(request->data, request->data_size, request->target_id, result);
}

abi_status_t ComputeVramImpl(const formats_character_vram_query_t* request,
                             formats_character_vram_coords_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ComputeVramCoords(request, result);
}

abi_status_t ComputeWindowImpl(const formats_character_window_query_t* request,
                               formats_character_window_rect_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ComputeWindowRect(request, result);
}

constexpr formats_character_api_t kApi = {
    .header = {.abi_version = FORMATS_CHARACTER_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_character_api_t))},
    .validate_bundle = &ValidateBundleImpl,
    .encode_bundle = &EncodeBundleImpl,
    .decode_bundle = &DecodeBundleImpl,
    .lookup_anim = &LookupAnimImpl,
    .lookup_frame = &LookupFrameImpl,
    .compute_vram_coords = &ComputeVramImpl,
    .compute_window_rect = &ComputeWindowImpl,
};
} // namespace

extern "C" FORMATS_CHARACTER_PUBLIC const formats_character_api_t* formats_character_api(void)
{
    return &kApi;
}
