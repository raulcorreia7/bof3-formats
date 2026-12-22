#include "formats/tables/abi.h"
#include "wire.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace formats::tables::detail
{
namespace
{
constexpr std::array<TableMeta, FORMATS_TABLES_KIND_COUNT> kTableMeta = {{
    {FORMATS_TABLES_KIND_ITEMS, FORMATS_TABLES_ITEMS_OFFSET, FORMATS_TABLES_ITEMS_COUNT,
     FORMATS_TABLES_ITEMS_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_WEAPONS, FORMATS_TABLES_WEAPONS_OFFSET, FORMATS_TABLES_WEAPONS_COUNT,
     FORMATS_TABLES_WEAPONS_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_ARMOR, FORMATS_TABLES_ARMOR_OFFSET, FORMATS_TABLES_ARMOR_COUNT,
     FORMATS_TABLES_ARMOR_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_ACCESSORIES, FORMATS_TABLES_ACCESSORIES_OFFSET,
     FORMATS_TABLES_ACCESSORIES_COUNT, FORMATS_TABLES_ACCESSORIES_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_SKILLS, FORMATS_TABLES_SKILLS_OFFSET, FORMATS_TABLES_SKILLS_COUNT,
     FORMATS_TABLES_SKILLS_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_SHOPS, FORMATS_TABLES_SHOPS_OFFSET, FORMATS_TABLES_SHOPS_COUNT,
     FORMATS_TABLES_SHOPS_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_LEVEL_GROWTH, FORMATS_TABLES_GROWTH_OFFSET, FORMATS_TABLES_GROWTH_COUNT,
     FORMATS_TABLES_GROWTH_BYTES, true, 0U, 1U},
    {FORMATS_TABLES_KIND_ENEMIES, 0U, 0U, FORMATS_TABLES_ENEMY_BYTES, false,
     FORMATS_TABLES_ENEMY_MAGIC, FORMATS_TABLES_EXT_VERSION},
    {FORMATS_TABLES_KIND_ENCOUNTERS, 0U, 0U, FORMATS_TABLES_ENCOUNTER_BYTES, false,
     FORMATS_TABLES_ENCOUNTER_MAGIC, FORMATS_TABLES_EXT_VERSION},
    {FORMATS_TABLES_KIND_MASTERS, 0U, 0U, FORMATS_TABLES_MASTER_BYTES, false,
     FORMATS_TABLES_MASTER_MAGIC, FORMATS_TABLES_EXT_VERSION},
    {FORMATS_TABLES_KIND_DRAGON_GENES, 0U, 0U, FORMATS_TABLES_DRAGON_GENE_BYTES, false,
     FORMATS_TABLES_DRAGON_GENE_MAGIC, FORMATS_TABLES_EXT_VERSION},
    {FORMATS_TABLES_KIND_ACTORS, 0U, 0U, FORMATS_TABLES_ACTOR_BYTES, false,
     FORMATS_TABLES_ACTOR_MAGIC, FORMATS_TABLES_EXT_VERSION},
    {FORMATS_TABLES_KIND_VITAL_ITEMS, FORMATS_TABLES_VITAL_ITEMS_OFFSET,
     FORMATS_TABLES_VITAL_ITEMS_COUNT, FORMATS_TABLES_VITAL_ITEMS_BYTES, true, 0U, 1U},
}};
} // namespace

const TableMeta* find_meta(std::uint32_t kind) noexcept
{
    if (kind >= kTableMeta.size())
    {
        return nullptr;
    }
    return &kTableMeta[kind];
}
} // namespace formats::tables::detail

namespace
{
using formats::tables::detail::TableMeta;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_TABLES_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

template <typename ResultT> void InitHeader(ResultT* result) noexcept
{
    *result = ResultT{};
    result->header.abi_version = FORMATS_TABLES_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(ResultT));
}

abi_status_t GetTableInfoImpl(const formats_tables_info_request_t* request,
                              formats_tables_info_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const TableMeta* meta = formats::tables::detail::find_meta(request->kind);
    if (meta == nullptr)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    InitHeader(result);
    result->kind = static_cast<std::uint32_t>(meta->kind);
    result->archive_offset = meta->archive_offset;
    result->payload_offset = meta->native_game_emi
                                 ? (meta->archive_offset - FORMATS_TABLES_PAYLOAD_START_BYTES)
                                 : 0U;
    result->record_count = meta->record_count;
    result->record_bytes = meta->record_bytes;
    result->native_game_emi = meta->native_game_emi ? 1U : 0U;
    result->magic = meta->magic;
    result->codec_version = meta->codec_version;
    return ABI_STATUS_OK;
}

abi_status_t ValidatePayloadTableImpl(const formats_tables_validate_request_t* request,
                                      formats_tables_validate_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const TableMeta* meta = formats::tables::detail::find_meta(request->kind);
    if (meta == nullptr || !meta->native_game_emi)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::size_t start = meta->archive_offset - FORMATS_TABLES_PAYLOAD_START_BYTES;
    const std::size_t needed =
        static_cast<std::size_t>(meta->record_count) * static_cast<std::size_t>(meta->record_bytes);
    const std::size_t end = start + needed;
    InitHeader(result);
    result->start_offset = static_cast<std::uint32_t>(start);
    result->required_bytes = static_cast<std::uint32_t>(needed);
    result->record_count = meta->record_count;
    result->valid = (request->payload != nullptr && request->payload_size >= end) ? 1U : 0U;
    return ABI_STATUS_OK;
}

abi_status_t DecodeRecordImpl(const formats_tables_decode_request_t* request,
                              formats_tables_record_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)) || request->bytes == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const TableMeta* meta = formats::tables::detail::find_meta(request->kind);
    if (meta == nullptr)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    InitHeader(result);
    result->kind = request->kind;
    return meta->native_game_emi
               ? formats::tables::detail::decode_native_record(request->kind, request->bytes,
                                                               request->byte_size, result)
               : formats::tables::detail::decode_ext_record(request->kind, request->bytes,
                                                            request->byte_size, result);
}

abi_status_t EncodeRecordImpl(const formats_tables_encode_request_t* request,
                              formats_tables_encode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)) || request->record == nullptr ||
        !RequestValid(&request->record->header, sizeof(*request->record)) ||
        request->out_bytes == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const TableMeta* meta = formats::tables::detail::find_meta(request->record->kind);
    if (meta == nullptr)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    InitHeader(result);
    std::size_t written = 0U;
    const abi_status_t st =
        meta->native_game_emi
            ? formats::tables::detail::encode_native_record(request->record, request->out_bytes,
                                                            request->out_capacity, &written)
            : formats::tables::detail::encode_ext_record(request->record, request->out_bytes,
                                                         request->out_capacity, &written);
    if (st != ABI_STATUS_OK)
    {
        return st;
    }
    result->bytes_written = written;
    return ABI_STATUS_OK;
}

constexpr formats_tables_api_t kApi = {
    .header = {.abi_version = FORMATS_TABLES_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_tables_api_t))},
    .get_table_info = &GetTableInfoImpl,
    .validate_payload_table = &ValidatePayloadTableImpl,
    .decode_record = &DecodeRecordImpl,
    .encode_record = &EncodeRecordImpl,
};
} // namespace

extern "C" FORMATS_TABLES_PUBLIC const formats_tables_api_t* formats_tables_api(void)
{
    return &kApi;
}
