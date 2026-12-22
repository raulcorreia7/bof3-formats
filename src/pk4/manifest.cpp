#include "manifest_parse.hpp"
#include "sha256.hpp"

namespace formats::pk4::detail
{
namespace
{
constexpr std::uint32_t kKeySeenSchema = 1U << 0U;
constexpr std::uint32_t kKeySeenId = 1U << 1U;
constexpr std::uint32_t kKeySeenName = 1U << 2U;
constexpr std::uint32_t kKeySeenVersion = 1U << 3U;
constexpr std::uint32_t kKeySeenCategory = 1U << 4U;
constexpr std::uint32_t kKeySeenMinEngine = 1U << 5U;
constexpr std::uint32_t kKeySeenDescription = 1U << 6U;
constexpr std::uint32_t kKeySeenAuthor = 1U << 7U;
constexpr std::uint32_t kRequiredKeysMask = kKeySeenSchema | kKeySeenId | kKeySeenName;

constexpr std::size_t kMaxDescriptionBytes = 255U;
constexpr std::size_t kMaxAuthorBytes = 128U;

bool mark_seen(std::uint32_t& mask, std::uint32_t bit) noexcept
{
    if ((mask & bit) != 0U) return false;
    mask |= bit;
    return true;
}

abi_status_t parse_line(const char* text, std::size_t line_begin, std::size_t line_end,
                        std::uint32_t& seen, formats_pk4_manifest_result_t* res) noexcept
{
    std::size_t b = line_begin;
    std::size_t e = line_end;
    trim_range(text, b, e);
    if (b == e || text[b] == '#') return ABI_STATUS_OK;
    if (text[b] == '[') return ABI_STATUS_CORRUPT_DATA;
    std::size_t eq = b;
    while (eq < e && text[eq] != '=') ++eq;
    if (eq == e) return ABI_STATUS_CORRUPT_DATA;
    std::size_t kb = b;
    std::size_t ke = eq;
    trim_range(text, kb, ke);
    std::size_t vb = eq + 1U;
    std::size_t ve = e;
    trim_range(text, vb, ve);
    const char* key = text + kb;
    const std::size_t klen = ke - kb;
    if (klen == 0U || vb == ve) return ABI_STATUS_CORRUPT_DATA;

    char buf[kMaxDescriptionBytes + 1U]{};
    std::size_t vlen = 0U;
    if (key_eq(key, klen, "schema"))
    {
        std::uint32_t schema = 0U;
        if (!mark_seen(seen, kKeySeenSchema) || !parse_uint_value(text, vb, ve, schema) ||
            schema != FORMATS_PK4_MANIFEST_SCHEMA_V2)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        res->schema = schema;
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "id"))
    {
        if (!mark_seen(seen, kKeySeenId) ||
            !parse_quoted_value(text, vb, ve, buf, FORMATS_PK4_MAX_ID_BYTES, vlen) ||
            !is_kebab_case(buf, vlen, FORMATS_PK4_MAX_ID_BYTES))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        std::memcpy(res->id, buf, vlen + 1U);
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "name"))
    {
        if (!mark_seen(seen, kKeySeenName) ||
            !parse_quoted_value(text, vb, ve, buf, FORMATS_PK4_MAX_NAME_BYTES, vlen) ||
            !is_safe_text(buf, vlen, FORMATS_PK4_MAX_NAME_BYTES))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        std::memcpy(res->name, buf, vlen + 1U);
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "version"))
    {
        if (!mark_seen(seen, kKeySeenVersion) ||
            !parse_quoted_value(text, vb, ve, buf, FORMATS_PK4_MAX_META_BYTES, vlen) ||
            !is_safe_token(buf, vlen, FORMATS_PK4_MAX_META_BYTES))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        std::memcpy(res->version, buf, vlen + 1U);
        res->has_version = 1U;
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "category"))
    {
        if (!mark_seen(seen, kKeySeenCategory) ||
            !parse_quoted_value(text, vb, ve, buf, FORMATS_PK4_MAX_META_BYTES, vlen) ||
            !is_kebab_case(buf, vlen, FORMATS_PK4_MAX_META_BYTES))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        std::memcpy(res->category, buf, vlen + 1U);
        res->has_category = 1U;
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "min_engine_version"))
    {
        if (!mark_seen(seen, kKeySeenMinEngine) ||
            !parse_quoted_value(text, vb, ve, buf, FORMATS_PK4_MAX_META_BYTES, vlen) ||
            !is_safe_token(buf, vlen, FORMATS_PK4_MAX_META_BYTES))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        std::memcpy(res->min_engine_version, buf, vlen + 1U);
        res->has_min_engine_version = 1U;
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "description"))
    {
        if (!mark_seen(seen, kKeySeenDescription) ||
            !parse_quoted_value(text, vb, ve, buf, kMaxDescriptionBytes, vlen) ||
            !is_safe_text(buf, vlen, kMaxDescriptionBytes))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        return ABI_STATUS_OK;
    }
    if (key_eq(key, klen, "author"))
    {
        if (!mark_seen(seen, kKeySeenAuthor) ||
            !parse_quoted_value(text, vb, ve, buf, kMaxAuthorBytes, vlen) ||
            !is_safe_text(buf, vlen, kMaxAuthorBytes))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        return ABI_STATUS_OK;
    }
    return ABI_STATUS_UNSUPPORTED;
}
} // namespace

abi_status_t validate_manifest_impl(const formats_pk4_manifest_request_t* req,
                                    formats_pk4_manifest_result_t* res) noexcept
{
    if (req->toml_text == nullptr || req->toml_size == 0U) return ABI_STATUS_INVALID_ARGUMENT;
    std::uint32_t seen = 0U;
    std::size_t line_start = 0U;
    for (std::size_t i = 0U; i <= req->toml_size; ++i)
    {
        if (i == req->toml_size || req->toml_text[i] == '\n')
        {
            const abi_status_t st = parse_line(req->toml_text, line_start, i, seen, res);
            if (st != ABI_STATUS_OK) return st;
            line_start = i + 1U;
        }
    }
    return (seen & kRequiredKeysMask) == kRequiredKeysMask ? ABI_STATUS_OK : ABI_STATUS_CORRUPT_DATA;
}
} // namespace formats::pk4::detail
