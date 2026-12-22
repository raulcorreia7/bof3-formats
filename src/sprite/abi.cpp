#include "sprite_internal.hpp"

#include <cstring>

namespace
{
using namespace formats::sprite::internal;

abi_status_t ValidateSheetImpl(const formats_sprite_buffer_request_t* request,
                               formats_sprite_sheet_desc_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_sprite_sheet_desc_t{};
    return validate_sheet_contents(request->data, request->data_size, result);
}

abi_status_t EncodeSheetImpl(const formats_sprite_encode_request_t* request,
                             formats_sprite_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        request->desc == nullptr || !header_ok(&request->desc->header, sizeof(*request->desc)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if ((request->frame_count > 0U && request->frames == nullptr) ||
        (request->clip_count > 0U && request->clips == nullptr) ||
        (request->clip_frame_count > 0U && request->clip_frames == nullptr) ||
        request->frame_count > kMaxUint16 || request->clip_count > kMaxUint16)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }

    std::size_t frames_off = 0U;
    std::size_t clips_off = 0U;
    std::size_t clip_frames_off = 0U;
    std::size_t total = 0U;
    if (!compute_layout(request->frame_count, request->clip_count, request->clip_frame_count,
                        &frames_off, &clips_off, &clip_frames_off, &total))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }

    *result = formats_sprite_encode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->bytes_written = total;
    if (request->out_data == nullptr || request->out_capacity < total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }

    for (std::size_t i = 0U; i < request->frame_count; ++i)
    {
        if (!header_ok(&request->frames[i].header, sizeof(formats_sprite_frame_t)) ||
            !validate_frame_bounds(request->frames[i], request->desc->sheet_width,
                                   request->desc->sheet_height))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < request->clip_count; ++i)
    {
        const auto& clip = request->clips[i];
        const std::uint64_t end =
            static_cast<std::uint64_t>(clip.first_frame_index) + clip.frame_ref_count;
        if (!header_ok(&clip.header, sizeof(formats_sprite_clip_t)) ||
            end > request->clip_frame_count || (clip.flags & ~kKnownClipFlags) != 0U)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < request->clip_frame_count; ++i)
    {
        if (!header_ok(&request->clip_frames[i].header, sizeof(formats_sprite_clip_frame_t)) ||
            request->clip_frames[i].frame_array_index >= request->frame_count)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }

    std::uint8_t* out = request->out_data;
    std::memset(out, 0, FORMATS_SPRITE_HEADER_BYTES);
    write_le32(out + kMagicOffset, FORMATS_SPRITE_MAGIC);
    write_le16(out + kVersionOffset, FORMATS_SPRITE_FORMAT_VERSION);
    write_le16(out + kFlagsOffset, request->desc->flags);
    write_le16(out + kSheetWidthOffset, request->desc->sheet_width);
    write_le16(out + kSheetHeightOffset, request->desc->sheet_height);
    write_le16(out + kFrameCountOffset, static_cast<std::uint16_t>(request->frame_count));
    write_le16(out + kClipCountOffset, static_cast<std::uint16_t>(request->clip_count));
    write_le32(out + kClipFrameCountOffset, static_cast<std::uint32_t>(request->clip_frame_count));
    write_le32(out + kHeaderReservedOffset, 0U);

    for (std::size_t i = 0U; i < request->frame_count; ++i)
    {
        write_frame_record(out + frames_off + (i * FORMATS_SPRITE_FRAME_RECORD_BYTES),
                           request->frames[i]);
    }
    for (std::size_t i = 0U; i < request->clip_count; ++i)
    {
        write_clip_record(out + clips_off + (i * FORMATS_SPRITE_CLIP_RECORD_BYTES),
                          request->clips[i]);
    }
    for (std::size_t i = 0U; i < request->clip_frame_count; ++i)
    {
        write_clip_frame_record(
            out + clip_frames_off + (i * FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES),
            request->clip_frames[i]);
    }
    return ABI_STATUS_OK;
}

abi_status_t DecodeSheetImpl(const formats_sprite_decode_request_t* request,
                             formats_sprite_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_sprite_decode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    const abi_status_t valid_status =
        validate_sheet_contents(request->data, request->data_size, &result->desc);
    if (valid_status != ABI_STATUS_OK)
    {
        return valid_status;
    }
    result->frames_written = result->desc.frame_count;
    result->clips_written = result->desc.clip_count;
    result->clip_frames_written = result->desc.clip_frame_count;
    if ((result->desc.frame_count > 0U &&
         (request->out_frames == nullptr || request->frame_capacity < result->desc.frame_count)) ||
        (result->desc.clip_count > 0U &&
         (request->out_clips == nullptr || request->clip_capacity < result->desc.clip_count)) ||
        (result->desc.clip_frame_count > 0U &&
         (request->out_clip_frames == nullptr ||
          request->clip_frame_capacity < result->desc.clip_frame_count)))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }

    std::size_t frames_off = 0U;
    std::size_t clips_off = 0U;
    std::size_t clip_frames_off = 0U;
    (void)parse_header(request->data, request->data_size, nullptr, &frames_off, &clips_off,
                       &clip_frames_off);
    for (std::size_t i = 0U; i < result->desc.frame_count; ++i)
    {
        read_frame_record(request->data + frames_off + (i * FORMATS_SPRITE_FRAME_RECORD_BYTES),
                          &request->out_frames[i]);
    }
    for (std::size_t i = 0U; i < result->desc.clip_count; ++i)
    {
        read_clip_record(request->data + clips_off + (i * FORMATS_SPRITE_CLIP_RECORD_BYTES),
                         &request->out_clips[i]);
    }
    for (std::size_t i = 0U; i < result->desc.clip_frame_count; ++i)
    {
        read_clip_frame_record(
            request->data + clip_frames_off + (i * FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES),
            &request->out_clip_frames[i]);
    }
    return ABI_STATUS_OK;
}

abi_status_t FindFrameImpl(const formats_sprite_find_frame_request_t* request,
                           formats_sprite_frame_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_sprite_frame_result_t{};
    formats_sprite_sheet_desc_t desc{};
    std::size_t frames_off = 0U;
    const abi_status_t status =
        parse_header(request->data, request->data_size, &desc, &frames_off, nullptr, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    for (std::uint32_t i = 0U; i < desc.frame_count; ++i)
    {
        formats_sprite_frame_t frame{};
        read_frame_record(request->data + frames_off + (i * FORMATS_SPRITE_FRAME_RECORD_BYTES),
                          &frame);
        if (frame.frame_id == request->frame_id)
        {
            stamp_header(&result->header, sizeof(*result));
            result->array_index = i;
            result->frame = frame;
            return ABI_STATUS_OK;
        }
    }
    return ABI_STATUS_NOT_FOUND;
}

abi_status_t GetFrameAtImpl(const formats_sprite_index_request_t* request,
                            formats_sprite_frame_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_sprite_frame_result_t{};
    formats_sprite_sheet_desc_t desc{};
    std::size_t frames_off = 0U;
    const abi_status_t status =
        parse_header(request->data, request->data_size, &desc, &frames_off, nullptr, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (request->index >= desc.frame_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    stamp_header(&result->header, sizeof(*result));
    result->array_index = request->index;
    read_frame_record(
        request->data + frames_off + (static_cast<std::size_t>(request->index) * FORMATS_SPRITE_FRAME_RECORD_BYTES),
        &result->frame);
    return ABI_STATUS_OK;
}

abi_status_t FindClipImpl(const formats_sprite_find_clip_request_t* request,
                          formats_sprite_clip_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_sprite_clip_result_t{};
    formats_sprite_sheet_desc_t desc{};
    std::size_t clips_off = 0U;
    const abi_status_t status =
        parse_header(request->data, request->data_size, &desc, nullptr, &clips_off, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    for (std::uint32_t i = 0U; i < desc.clip_count; ++i)
    {
        formats_sprite_clip_t clip{};
        read_clip_record(request->data + clips_off + (i * FORMATS_SPRITE_CLIP_RECORD_BYTES), &clip);
        if (clip.clip_id == request->clip_id)
        {
            stamp_header(&result->header, sizeof(*result));
            result->array_index = i;
            result->clip = clip;
            return ABI_STATUS_OK;
        }
    }
    return ABI_STATUS_NOT_FOUND;
}

constexpr formats_sprite_api_t kApi = {
    .header = {.abi_version = FORMATS_SPRITE_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_sprite_api_t))},
    .validate_sheet = &ValidateSheetImpl,
    .encode_sheet = &EncodeSheetImpl,
    .decode_sheet = &DecodeSheetImpl,
    .find_frame = &FindFrameImpl,
    .get_frame_at = &GetFrameAtImpl,
    .find_clip = &FindClipImpl,
};
} // namespace

extern "C" FORMATS_SPRITE_PUBLIC const formats_sprite_api_t* formats_sprite_api(void)
{
    return &kApi;
}
