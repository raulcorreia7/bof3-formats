#include "text_internal.hpp"

#include <cstring>

namespace formats::text::internal
{
namespace
{
constexpr const char* kRawPrefix = "{RAW:";
constexpr std::size_t kRawPrefixBytes = 5U;
constexpr const char* kRawTag = "RAW";
constexpr std::size_t kRawTagBytes = 3U;

class OutWriter
{
  public:
    OutWriter(char* buf, std::size_t cap) noexcept : m_buf(buf), m_cap(cap) {}

    void push(char c) noexcept
    {
        if (m_buf != nullptr && m_len < m_cap)
        {
            m_buf[m_len] = c;
        }
        ++m_len;
    }

    void write(const char* data, std::size_t n) noexcept
    {
        for (std::size_t i = 0U; i < n; ++i)
        {
            push(data[i]);
        }
    }

    void write_hex(std::uint8_t byte) noexcept
    {
        push(hex_digit(static_cast<std::uint8_t>(byte >> kNibbleShift)));
        push(hex_digit(byte));
    }

    std::size_t size() const noexcept { return m_len; }

  private:
    char* m_buf;
    std::size_t m_cap;
    std::size_t m_len = 0U;
};
} // namespace

abi_status_t decode_bytes(std::uint32_t encoding, const std::uint8_t* raw, std::size_t raw_size,
                          char* out_utf8, std::size_t out_capacity,
                          std::size_t* bytes_written) noexcept
{
    const auto singles = singles_for(encoding);
    const auto operands = operands_for(encoding);
    const auto punct = punctuation_table();
    OutWriter out(out_utf8, out_capacity);
    std::size_t at = 0U;
    while (at < raw_size)
    {
        const std::uint8_t code = raw[at];
        if (const char* tag = tag_for(singles, code); tag != nullptr)
        {
            out.push(kOpenBrace);
            out.write(tag, std::strlen(tag));
            out.push(kCloseBrace);
            ++at;
            continue;
        }
        if (const char* tag = tag_for(operands, code); tag != nullptr && (at + 1U) < raw_size)
        {
            out.push(kOpenBrace);
            out.write(tag, std::strlen(tag));
            out.push(kColon);
            out.write_hex(raw[at + 1U]);
            out.push(kCloseBrace);
            at += 2U;
            continue;
        }
        bool emitted = false;
        if (encoding == FORMATS_TEXT_ENCODING_ASCII)
        {
            if (code >= kAsciiSpace && code <= kAsciiTilde && static_cast<char>(code) != kOpenBrace)
            {
                out.push(static_cast<char>(code));
                emitted = true;
            }
        }
        else if (is_ascii_alnum(code))
        {
            out.push(static_cast<char>(code));
            emitted = true;
        }
        else
        {
            for (const auto& p : punct)
            {
                if (p.code == code)
                {
                    out.write(p.utf8, p.utf8_len);
                    emitted = true;
                    break;
                }
            }
        }
        if (!emitted)
        {
            out.write(kRawPrefix, kRawPrefixBytes);
            out.write_hex(code);
            out.push(kCloseBrace);
        }
        ++at;
    }
    *bytes_written = out.size();
    return (out.size() <= out_capacity) ? ABI_STATUS_OK : ABI_STATUS_BUFFER_TOO_SMALL;
}

abi_status_t encode_utf8(std::uint32_t encoding, const char* utf8, std::size_t utf8_size,
                         std::uint8_t* out_raw, std::size_t out_capacity,
                         std::size_t* bytes_written) noexcept
{
    const auto singles = singles_for(encoding);
    const auto operands = operands_for(encoding);
    const auto punct = punctuation_table();
    std::size_t written = 0U;
    bool overflow = false;
    auto push_byte = [&](std::uint8_t b) noexcept
    {
        if (out_raw != nullptr && written < out_capacity)
        {
            out_raw[written] = b;
        }
        else
        {
            overflow = true;
        }
        ++written;
    };

    std::size_t at = 0U;
    while (at < utf8_size)
    {
        if (utf8[at] == kOpenBrace)
        {
            ParsedTag tag{};
            if (try_read_tag(utf8, utf8_size, at, &tag))
            {
                std::uint8_t code = 0U, op = 0U;
                if (tag.operand != nullptr && tag.body_len == kRawTagBytes &&
                    std::memcmp(tag.body, kRawTag, kRawTagBytes) == 0)
                {
                    if (!parse_hex_byte(tag.operand, tag.operand_len, &op))
                    {
                        return ABI_STATUS_INVALID_ARGUMENT;
                    }
                    push_byte(op);
                    at = tag.end;
                    continue;
                }
                if (tag.operand == nullptr && code_for(singles, tag.body, tag.body_len, &code))
                {
                    push_byte(code);
                    at = tag.end;
                    continue;
                }
                if (tag.operand != nullptr && code_for(operands, tag.body, tag.body_len, &code))
                {
                    if (!parse_hex_byte(tag.operand, tag.operand_len, &op))
                    {
                        return ABI_STATUS_INVALID_ARGUMENT;
                    }
                    push_byte(code);
                    push_byte(op);
                    at = tag.end;
                    continue;
                }
            }
        }
        const auto b0 = static_cast<std::uint8_t>(utf8[at]);
        if (encoding == FORMATS_TEXT_ENCODING_ASCII)
        {
            if (b0 < kAsciiSpace || b0 > kAsciiTilde)
            {
                return ABI_STATUS_INVALID_ARGUMENT;
            }
            push_byte(b0);
            ++at;
            continue;
        }
        if (is_ascii_alnum(b0))
        {
            push_byte(b0);
            ++at;
            continue;
        }
        bool matched = false;
        for (const auto& p : punct)
        {
            if ((at + p.utf8_len) <= utf8_size && std::memcmp(utf8 + at, p.utf8, p.utf8_len) == 0)
            {
                push_byte(p.code);
                at += p.utf8_len;
                matched = true;
                break;
            }
        }
        if (!matched)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    *bytes_written = written;
    return overflow ? ABI_STATUS_BUFFER_TOO_SMALL : ABI_STATUS_OK;
}
} // namespace formats::text::internal
