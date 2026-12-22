#include "formats/area/facade.hpp"
#include "formats/audio/facade.hpp"
#include "formats/character/facade.hpp"
#include "formats/disc/facade.hpp"
#include "formats/emi/facade.hpp"
#include "formats/exe/facade.hpp"
#include "formats/font/facade.hpp"
#include "formats/lzss/facade.hpp"
#include "formats/memcard/facade.hpp"
#include "formats/pk4/facade.hpp"
#include "formats/script/facade.hpp"
#include "formats/sprite/facade.hpp"
#include "formats/str/facade.hpp"
#include "formats/tables/facade.hpp"
#include "formats/text/facade.hpp"
#include "formats/tim/facade.hpp"

#include <cstdio>
#include <string_view>
#include <vector>

int main()
{
    if (!formats::memcard::Codec(formats_memcard_api()).valid() ||
        !formats::emi::Codec(formats_emi_api()).valid() ||
        !formats::lzss::Codec(formats_lzss_api()).valid() ||
        !formats::tim::Codec(formats_tim_api()).valid() ||
        !formats::sprite::Codec(formats_sprite_api()).valid() ||
        !formats::character::Codec(formats_character_api()).valid() ||
        !formats::area::Codec(formats_area_api()).valid() ||
        !formats::text::Codec(formats_text_api()).valid() ||
        !formats::font::Codec(formats_font_api()).valid() ||
        !formats::audio::Codec(formats_audio_api()).valid() ||
        !formats::str::Codec(formats_str_api()).valid() ||
        !formats::disc::Codec(formats_disc_api()).valid() ||
        !formats::exe::Codec(formats_exe_api()).valid() ||
        !formats::script::Codec(formats_script_api()).valid() ||
        !formats::tables::Codec(formats_tables_api()).valid() ||
        !formats::pk4::Codec(formats_pk4_api()).valid())
    {
        return 1;
    }

    const formats::memcard::Codec memcard(formats_memcard_api());
    std::vector<std::uint8_t> card(FORMATS_MEMCARD_CARD_BYTES, 0U);
    if (!memcard.format_blank(card).has_value())
    {
        return 2;
    }
    auto valid = memcard.validate_image(card);
    if (!valid.has_value() || !*valid)
    {
        return 3;
    }

    const formats::disc::Codec disc(formats_disc_api());
    auto msf = disc.lba_to_msf(0U);
    if (!msf.has_value() || msf->second != 2U)
    {
        return 4;
    }

    const formats::pk4::Codec pk4(formats_pk4_api());
    constexpr std::string_view kSample = "abc";
    auto digest = pk4.sha256(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(kSample.data()), kSample.size()));
    if (!digest.has_value() || (*digest)[0] != 0xBAU)
    {
        return 5;
    }

    std::printf("FORMATS_ALL_PACKAGE_CONSUMER_OK leaves=16\n");
    return 0;
}
