#include "area_internal.hpp"

namespace
{
using namespace formats::area::internal;

abi_status_t ValidateAreaImpl(const formats_area_buffer_request_t* request,
                              formats_area_desc_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_area_desc_t{};
    return validate_area_contents(request->data, request->data_size, result);
}

abi_status_t EncodeAreaImpl(const formats_area_encode_request_t* request,
                            formats_area_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        request->desc == nullptr || !header_ok(&request->desc->header, sizeof(*request->desc)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::size_t expected_cells =
        static_cast<std::size_t>(request->desc->width) * static_cast<std::size_t>(request->desc->height);
    if (request->cell_count != expected_cells || request->exit_count > kMaxUint16 ||
        (request->cell_count > 0U && request->cells == nullptr) ||
        (request->exit_count > 0U && request->exits == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t cells_off = 0U;
    std::size_t exits_off = 0U;
    std::size_t total = 0U;
    if (!compute_area_layout(request->cell_count, request->exit_count, &cells_off, &exits_off,
                             &total))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_area_encode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->bytes_written = total;
    if (request->out_data == nullptr || request->out_capacity < total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    for (std::size_t i = 0U; i < request->cell_count; ++i)
    {
        if (!header_ok(&request->cells[i].header, sizeof(formats_area_cell_t)) ||
            (request->cells[i].flags & ~kKnownCellFlags) != 0U)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < request->exit_count; ++i)
    {
        if (!header_ok(&request->exits[i].header, sizeof(formats_area_exit_t)) ||
            !validate_exit_bounds(request->exits[i], request->desc->width, request->desc->height))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    write_area_header(request->out_data, *request->desc,
                      static_cast<std::uint16_t>(request->exit_count));
    for (std::size_t i = 0U; i < request->cell_count; ++i)
    {
        write_cell(request->out_data + cells_off + (i * FORMATS_AREA_CELL_RECORD_BYTES),
                   request->cells[i]);
    }
    for (std::size_t i = 0U; i < request->exit_count; ++i)
    {
        write_exit(request->out_data + exits_off + (i * FORMATS_AREA_EXIT_RECORD_BYTES),
                   request->exits[i]);
    }
    return ABI_STATUS_OK;
}

abi_status_t DecodeAreaImpl(const formats_area_decode_request_t* request,
                            formats_area_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_area_decode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    const abi_status_t status =
        validate_area_contents(request->data, request->data_size, &result->desc);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::size_t cell_count =
        static_cast<std::size_t>(result->desc.width) * static_cast<std::size_t>(result->desc.height);
    result->cells_written = cell_count;
    result->exits_written = result->desc.exit_count;
    if ((cell_count > 0U && (request->out_cells == nullptr || request->cell_capacity < cell_count)) ||
        (result->desc.exit_count > 0U &&
         (request->out_exits == nullptr || request->exit_capacity < result->desc.exit_count)))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    std::size_t cells_off = 0U;
    std::size_t exits_off = 0U;
    (void)parse_area_header(request->data, request->data_size, nullptr, &cells_off, &exits_off);
    for (std::size_t i = 0U; i < cell_count; ++i)
    {
        read_cell(request->data + cells_off + (i * FORMATS_AREA_CELL_RECORD_BYTES),
                  &request->out_cells[i]);
    }
    for (std::size_t i = 0U; i < result->desc.exit_count; ++i)
    {
        read_exit(request->data + exits_off + (i * FORMATS_AREA_EXIT_RECORD_BYTES),
                  &request->out_exits[i]);
    }
    return ABI_STATUS_OK;
}

abi_status_t InspectMapBundleImpl(const formats_area_buffer_request_t* request,
                                  formats_area_bundle_info_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_area_bundle_info_t{};
    return inspect_bundle_bytes(request->data, request->data_size, result);
}

constexpr formats_area_api_t kApi = {
    .header = {.abi_version = FORMATS_AREA_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_area_api_t))},
    .validate_area = &ValidateAreaImpl,
    .encode_area = &EncodeAreaImpl,
    .decode_area = &DecodeAreaImpl,
    .inspect_map_bundle = &InspectMapBundleImpl,
};
} // namespace

extern "C" FORMATS_AREA_PUBLIC const formats_area_api_t* formats_area_api(void)
{
    return &kApi;
}
