#include "sha256.hpp"

#include <cstring>

namespace formats::pk4::detail
{
namespace
{
constexpr std::uint32_t kByteMask = 0xFFU;
constexpr std::uint32_t kWordBits = 32U;
constexpr std::size_t kScheduleWords = 64U;
constexpr std::size_t kPadLengthBytes = 8U;
constexpr std::size_t kPadLengthOffset = kSha256BlockBytes - kPadLengthBytes;
constexpr std::uint8_t kPadMarkerByte = 0x80U;
constexpr std::uint32_t kCrc32Init = 0xFFFFFFFFU;
constexpr std::uint32_t kCrc32Poly = 0xEDB88320U;
constexpr std::size_t kBitsPerByte = 8U;

// FIPS 180-4 SHA-256 initial hash values.
constexpr std::array<std::uint32_t, kSha256StateWords> kInitialHash = {
    0x6A09E667U, 0xBB67AE85U, 0x3C6EF372U, 0xA54FF53AU,
    0x510E527FU, 0x9B05688CU, 0x1F83D9ABU, 0x5BE0CD19U,
};

// FIPS 180-4 SHA-256 round constants.
constexpr std::array<std::uint32_t, kScheduleWords> kRoundConstants = {
    0x428A2F98U, 0x71374491U, 0xB5C0FBCFU, 0xE9B5DBA5U, 0x3956C25BU, 0x59F111F1U, 0x923F82A4U,
    0xAB1C5ED5U, 0xD807AA98U, 0x12835B01U, 0x243185BEU, 0x550C7DC3U, 0x72BE5D74U, 0x80DEB1FEU,
    0x9BDC06A7U, 0xC19BF174U, 0xE49B69C1U, 0xEFBE4786U, 0x0FC19DC6U, 0x240CA1CCU, 0x2DE92C6FU,
    0x4A7484AAU, 0x5CB0A9DCU, 0x76F988DAU, 0x983E5152U, 0xA831C66DU, 0xB00327C8U, 0xBF597FC7U,
    0xC6E00BF3U, 0xD5A79147U, 0x06CA6351U, 0x14292967U, 0x27B70A85U, 0x2E1B2138U, 0x4D2C6DFCU,
    0x53380D13U, 0x650A7354U, 0x766A0ABBU, 0x81C2C92EU, 0x92722C85U, 0xA2BFE8A1U, 0xA81A664BU,
    0xC24B8B70U, 0xC76C51A3U, 0xD192E819U, 0xD6990624U, 0xF40E3585U, 0x106AA070U, 0x19A4C116U,
    0x1E376C08U, 0x2748774CU, 0x34B0BCB5U, 0x391C0CB3U, 0x4ED8AA4AU, 0x5B9CCA4FU, 0x682E6FF3U,
    0x748F82EEU, 0x78A5636FU, 0x84C87814U, 0x8CC70208U, 0x90BEFFFAU, 0xA4506CEBU, 0xBEF9A3F7U,
    0xC67178F2U,
};

constexpr std::uint32_t rotr(std::uint32_t x, std::uint32_t n) noexcept
{
    return (x >> n) | (x << (kWordBits - n));
}

std::uint32_t read_be32(const std::uint8_t* p) noexcept
{
    return (static_cast<std::uint32_t>(p[0]) << 24U) | (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) | static_cast<std::uint32_t>(p[3]);
}

void write_be32(std::uint8_t* p, std::uint32_t v) noexcept
{
    p[0] = static_cast<std::uint8_t>((v >> 24U) & kByteMask);
    p[1] = static_cast<std::uint8_t>((v >> 16U) & kByteMask);
    p[2] = static_cast<std::uint8_t>((v >> 8U) & kByteMask);
    p[3] = static_cast<std::uint8_t>(v & kByteMask);
}

void compress(std::array<std::uint32_t, kSha256StateWords>& state,
              const std::uint8_t* block) noexcept
{
    std::array<std::uint32_t, kScheduleWords> w{};
    for (std::size_t i = 0U; i < 16U; ++i)
    {
        w[i] = read_be32(block + (i * 4U));
    }
    for (std::size_t i = 16U; i < kScheduleWords; ++i)
    {
        const std::uint32_t s0 = rotr(w[i - 15U], 7U) ^ rotr(w[i - 15U], 18U) ^ (w[i - 15U] >> 3U);
        const std::uint32_t s1 = rotr(w[i - 2U], 17U) ^ rotr(w[i - 2U], 19U) ^ (w[i - 2U] >> 10U);
        w[i] = w[i - 16U] + s0 + w[i - 7U] + s1;
    }
    std::uint32_t a = state[0];
    std::uint32_t b = state[1];
    std::uint32_t c = state[2];
    std::uint32_t d = state[3];
    std::uint32_t e = state[4];
    std::uint32_t f = state[5];
    std::uint32_t g = state[6];
    std::uint32_t h = state[7];
    for (std::size_t i = 0U; i < kScheduleWords; ++i)
    {
        const std::uint32_t s1 = rotr(e, 6U) ^ rotr(e, 11U) ^ rotr(e, 25U);
        const std::uint32_t ch = (e & f) ^ ((~e) & g);
        const std::uint32_t t1 = h + s1 + ch + kRoundConstants[i] + w[i];
        const std::uint32_t s0 = rotr(a, 2U) ^ rotr(a, 13U) ^ rotr(a, 22U);
        const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}
} // namespace

void sha256_init(Sha256Context& ctx) noexcept
{
    ctx.state = kInitialHash;
    ctx.bit_count = 0U;
    ctx.buffer_len = 0U;
}

void sha256_update(Sha256Context& ctx, const std::uint8_t* data, std::size_t len) noexcept
{
    if (data == nullptr || len == 0U)
    {
        return;
    }
    ctx.bit_count += static_cast<std::uint64_t>(len) * kBitsPerByte;
    std::size_t offset = 0U;
    if (ctx.buffer_len > 0U)
    {
        const std::size_t need = kSha256BlockBytes - ctx.buffer_len;
        const std::size_t copy = len < need ? len : need;
        std::memcpy(ctx.buffer.data() + ctx.buffer_len, data, copy);
        ctx.buffer_len += copy;
        offset += copy;
        if (ctx.buffer_len == kSha256BlockBytes)
        {
            compress(ctx.state, ctx.buffer.data());
            ctx.buffer_len = 0U;
        }
    }
    while (len - offset >= kSha256BlockBytes)
    {
        compress(ctx.state, data + offset);
        offset += kSha256BlockBytes;
    }
    const std::size_t rem = len - offset;
    if (rem > 0U)
    {
        std::memcpy(ctx.buffer.data(), data + offset, rem);
        ctx.buffer_len = rem;
    }
}

void sha256_final(Sha256Context& ctx, std::uint8_t out[FORMATS_PK4_SHA256_BYTES]) noexcept
{
    ctx.buffer[ctx.buffer_len++] = kPadMarkerByte;
    if (ctx.buffer_len > kPadLengthOffset)
    {
        std::memset(ctx.buffer.data() + ctx.buffer_len, 0, kSha256BlockBytes - ctx.buffer_len);
        compress(ctx.state, ctx.buffer.data());
        ctx.buffer_len = 0U;
    }
    std::memset(ctx.buffer.data() + ctx.buffer_len, 0, kPadLengthOffset - ctx.buffer_len);
    for (std::size_t i = 0U; i < kPadLengthBytes; ++i)
    {
        const std::uint32_t shift = static_cast<std::uint32_t>((kPadLengthBytes - 1U - i) * kBitsPerByte);
        ctx.buffer[kPadLengthOffset + i] = static_cast<std::uint8_t>((ctx.bit_count >> shift) & kByteMask);
    }
    compress(ctx.state, ctx.buffer.data());
    for (std::size_t i = 0U; i < kSha256StateWords; ++i)
    {
        write_be32(out + (i * 4U), ctx.state[i]);
    }
}

void sha256_compute(const std::uint8_t* data, std::size_t len,
                    std::uint8_t out[FORMATS_PK4_SHA256_BYTES]) noexcept
{
    Sha256Context ctx{};
    sha256_init(ctx);
    sha256_update(ctx, data, len);
    sha256_final(ctx, out);
}

std::uint32_t crc32_compute(const std::uint8_t* data, std::size_t len) noexcept
{
    std::uint32_t crc = kCrc32Init;
    for (std::size_t i = 0U; i < len; ++i)
    {
        crc ^= static_cast<std::uint32_t>(data[i]);
        for (std::size_t bit = 0U; bit < kBitsPerByte; ++bit)
        {
            crc = (crc >> 1U) ^ (((crc & 1U) != 0U) ? kCrc32Poly : 0U);
        }
    }
    return ~crc;
}

std::uint16_t read_le16(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[0]) |
                                      (static_cast<std::uint16_t>(p[1]) << 8U));
}

std::uint32_t read_le32(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) | (static_cast<std::uint32_t>(p[3]) << 24U);
}

void write_le16(std::uint8_t* p, std::uint16_t v) noexcept
{
    p[0] = static_cast<std::uint8_t>(v & kByteMask);
    p[1] = static_cast<std::uint8_t>((v >> 8U) & kByteMask);
}

void write_le32(std::uint8_t* p, std::uint32_t v) noexcept
{
    p[0] = static_cast<std::uint8_t>(v & kByteMask);
    p[1] = static_cast<std::uint8_t>((v >> 8U) & kByteMask);
    p[2] = static_cast<std::uint8_t>((v >> 16U) & kByteMask);
    p[3] = static_cast<std::uint8_t>((v >> 24U) & kByteMask);
}
} // namespace formats::pk4::detail
