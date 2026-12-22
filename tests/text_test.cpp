#include "formats/text/abi.h"
#include "formats/text/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
void TestCAbi()
{
    static_assert(offsetof(formats_text_api_t, header) == 0);
    static_assert(offsetof(formats_text_decode_request_t, header) == 0);
    static_assert(offsetof(formats_text_encode_request_t, header) == 0);
    static_assert(offsetof(formats_text_table_lookup_request_t, header) == 0);
    assert(formats::text::api_compatible(formats_text_api()));
}

void TestRoundTripAllMessageBytes()
{
    const formats::text::Codec codec(formats_text_api());
    for (std::uint32_t b = 0U; b <= 0xFFU; ++b)
    {
        const std::array<std::uint8_t, 3> raw = {static_cast<std::uint8_t>(b), 0x41U, 0x00U};
        auto decoded = codec.decode(formats::text::Encoding::Message, raw);
        assert(decoded.has_value());
        auto encoded = codec.encode(formats::text::Encoding::Message, *decoded);
        assert(encoded.has_value());
        assert(encoded->size() == raw.size());
        assert((*encoded)[0] == raw[0] && (*encoded)[1] == raw[1] && (*encoded)[2] == raw[2]);
    }
}

void TestPunctuationTagsAndAscii()
{
    const formats::text::Codec codec(formats_text_api());
    const std::array<std::uint8_t, 3> parens = {0x3AU, 0x73U, 0x3BU};
    auto p_text = codec.decode(formats::text::Encoding::Message, parens);
    assert(p_text.has_value() && *p_text == "(s)");
    assert(!codec.encode(formats::text::Encoding::Message, ":").has_value());

    const std::array<std::uint8_t, 2> fullwidth = {0x8DU, 0x8FU};
    auto fw_text = codec.decode(formats::text::Encoding::Message, fullwidth);
    assert(fw_text.has_value() && *fw_text == "\xEF\xBC\x8C\xEF\xBC\x9A");

    const std::array<std::uint8_t, 4> ascii_brace = {'A', '{', 'B', 0x00U};
    auto a_text = codec.decode(formats::text::Encoding::Ascii, ascii_brace);
    assert(a_text.has_value() && *a_text == "A{RAW:7b}B{END}");
    auto a_back = codec.encode(formats::text::Encoding::Ascii, *a_text);
    assert(a_back.has_value() && a_back->size() == ascii_brace.size());
    assert((*a_back)[1] == '{');

    // Name field preserves trailing zero padding.
    auto field = codec.encode_name_field("Ryu{COLOR:02}", 8U);
    assert(field.has_value() && field->size() == 8U);
    assert((*field)[3] == 0x05U && (*field)[4] == 0x02U && (*field)[7] == 0x00U);
    auto name = codec.decode_name_field(*field);
    assert(name.has_value() && *name == "Ryu{COLOR:02}");
}

void TestStringTableLookup()
{
    const formats::text::Codec codec(formats_text_api());
    // Two u16 LE offsets: [4, 7], strings: "Hi\0", "Bye\0".
    const std::array<std::uint8_t, 11> table = {
        0x04U, 0x00U, 0x07U, 0x00U, 'H', 'i', 0x00U, 'B', 'y', 'e', 0x00U};
    auto s0 = codec.lookup_table_entry(table, 2U, 0U, FORMATS_TEXT_TABLE_OFFSET_U16, true);
    assert(s0.has_value() && s0->offset == 4U && s0->length == 2U);
    auto s1 = codec.lookup_table_entry(table, 2U, 1U, FORMATS_TEXT_TABLE_OFFSET_U16, true);
    assert(s1.has_value() && s1->offset == 7U && s1->length == 3U);
    assert(codec.lookup_table_entry(table, 2U, 2U).error().status == ABI_STATUS_NOT_FOUND);
}
} // namespace

int main()
{
    TestCAbi();
    TestRoundTripAllMessageBytes();
    TestPunctuationTagsAndAscii();
    TestStringTableLookup();
    std::printf("FORMATS_TEXT_TEST_OK\n");
    return 0;
}
