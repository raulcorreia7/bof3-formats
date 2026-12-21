#include "formats/memcard/facade.hpp"

#include <array>
#include <cstdio>
#include <vector>

int main()
{
    const auto* api = formats_memcard_api();
    if (api == nullptr)
    {
        return 1;
    }
    const formats::memcard::Codec codec(api);
    std::vector<std::uint8_t> card(FORMATS_MEMCARD_CARD_BYTES, 0U);
    if (!codec.format_blank(card).has_value())
    {
        return 2;
    }
    auto valid = codec.validate_image(card);
    if (!valid.has_value() || !*valid)
    {
        return 3;
    }
    auto slot = codec.read_slot(card, 1U);
    if (!slot.has_value() || slot->occupied || !slot->writable_single_block)
    {
        return 4;
    }
    std::printf("FORMATS_MEMCARD_PACKAGE_CONSUMER_OK\n");
    return 0;
}
