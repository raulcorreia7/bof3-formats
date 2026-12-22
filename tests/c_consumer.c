#include "formats/area/abi.h"
#include "formats/audio/abi.h"
#include "formats/character/abi.h"
#include "formats/disc/abi.h"
#include "formats/emi/abi.h"
#include "formats/exe/abi.h"
#include "formats/font/abi.h"
#include "formats/lzss/abi.h"
#include "formats/memcard/abi.h"
#include "formats/pk4/abi.h"
#include "formats/script/abi.h"
#include "formats/sprite/abi.h"
#include "formats/str/abi.h"
#include "formats/tables/abi.h"
#include "formats/text/abi.h"
#include "formats/tim/abi.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void check_header(const abi_header_t* header, uint32_t version, size_t size)
{
    assert(header != NULL);
    assert(abi_header_compatible(header, version, (uint32_t)size));
}

static void smoke_memcard(void)
{
    const formats_memcard_api_t* api = formats_memcard_api();
    check_header(&api->header, FORMATS_MEMCARD_API_VERSION, sizeof(*api));
    uint8_t card[FORMATS_MEMCARD_CARD_BYTES];
    formats_memcard_format_request_t req = {0};
    req.header.abi_version = FORMATS_MEMCARD_API_VERSION;
    req.header.struct_size = (uint32_t)sizeof(req);
    req.card = card;
    req.card_size = sizeof(card);
    assert(api->format_blank(&req) == ABI_STATUS_OK);
    assert(card[0] == 'M' && card[1] == 'C');
}

static void smoke_emi_lzss_tim(void)
{
    const formats_emi_api_t* emi = formats_emi_api();
    check_header(&emi->header, FORMATS_EMI_API_VERSION, sizeof(*emi));
    uint8_t emi_buf[FORMATS_EMI_SECTOR_BYTES];
    formats_emi_pack_request_t pack = {0};
    pack.header.abi_version = FORMATS_EMI_API_VERSION;
    pack.header.struct_size = (uint32_t)sizeof(pack);
    pack.kind = FORMATS_EMI_KIND_EMI;
    pack.version = 1U;
    pack.out_data = emi_buf;
    pack.out_capacity = sizeof(emi_buf);
    formats_emi_pack_result_t pack_res = {0};
    assert(emi->pack(&pack, &pack_res) == ABI_STATUS_OK);
    assert(pack_res.bytes_written == FORMATS_EMI_SECTOR_BYTES);

    const formats_lzss_api_t* lzss = formats_lzss_api();
    check_header(&lzss->header, FORMATS_LZSS_API_VERSION, sizeof(*lzss));
    const uint8_t src[8] = {1U, 1U, 1U, 1U, 2U, 3U, 4U, 5U};
    uint8_t enc[32];
    uint8_t dec[8];
    formats_lzss_encode_request_t ereq = {0};
    ereq.header.abi_version = FORMATS_LZSS_API_VERSION;
    ereq.header.struct_size = (uint32_t)sizeof(ereq);
    ereq.input = src;
    ereq.input_size = sizeof(src);
    ereq.output = enc;
    ereq.output_capacity = sizeof(enc);
    formats_lzss_encode_result_t eres = {0};
    assert(lzss->compress_lzss(&ereq, &eres) == ABI_STATUS_OK);
    formats_lzss_decode_request_t dreq = {0};
    dreq.header.abi_version = FORMATS_LZSS_API_VERSION;
    dreq.header.struct_size = (uint32_t)sizeof(dreq);
    dreq.input = enc;
    dreq.input_size = eres.bytes_written;
    dreq.output = dec;
    dreq.output_size = sizeof(dec);
    formats_lzss_decode_result_t dres = {0};
    assert(lzss->decompress_lzss(&dreq, &dres) == ABI_STATUS_OK);
    assert(memcmp(src, dec, sizeof(src)) == 0);

    const formats_tim_api_t* tim = formats_tim_api();
    check_header(&tim->header, FORMATS_TIM_API_VERSION, sizeof(*tim));
    const uint16_t px = 0x001FU;
    uint8_t rgba[4] = {0};
    formats_tim_rgb555_to_rgba_request_t treq = {0};
    treq.header.abi_version = FORMATS_TIM_API_VERSION;
    treq.header.struct_size = (uint32_t)sizeof(treq);
    treq.src_rgb555 = &px;
    treq.pixel_count = 1U;
    treq.color_mode = FORMATS_TIM_COLOR_EXPAND;
    treq.out_rgba = rgba;
    treq.out_capacity = sizeof(rgba);
    formats_tim_convert_result_t tres = {0};
    assert(tim->rgb555_to_rgba8888(&treq, &tres) == ABI_STATUS_OK);
    assert(rgba[0] == 255U && rgba[1] == 0U && rgba[2] == 0U && rgba[3] == 255U);
}

static void smoke_media_and_disc(void)
{
    const formats_audio_api_t* audio = formats_audio_api();
    check_header(&audio->header, FORMATS_AUDIO_API_VERSION, sizeof(*audio));
    const formats_str_api_t* str = formats_str_api();
    check_header(&str->header, FORMATS_STR_API_VERSION, sizeof(*str));
    const formats_disc_api_t* disc = formats_disc_api();
    check_header(&disc->header, FORMATS_DISC_API_VERSION, sizeof(*disc));

    formats_disc_lba_to_msf_request_t lreq = {0};
    lreq.header.abi_version = FORMATS_DISC_API_VERSION;
    lreq.header.struct_size = (uint32_t)sizeof(lreq);
    lreq.lba = 0U;
    formats_disc_lba_to_msf_result_t mres = {0};
    assert(disc->lba_to_msf(&lreq, &mres) == ABI_STATUS_OK);
    assert(mres.msf.minute == 0U && mres.msf.second == 2U && mres.msf.frame == 0U);
}

static void smoke_world_text_font_capcom(void)
{
    const formats_sprite_api_t* sprite = formats_sprite_api();
    check_header(&sprite->header, FORMATS_SPRITE_API_VERSION, sizeof(*sprite));
    const formats_character_api_t* character = formats_character_api();
    check_header(&character->header, FORMATS_CHARACTER_API_VERSION, sizeof(*character));
    const formats_area_api_t* area = formats_area_api();
    check_header(&area->header, FORMATS_AREA_API_VERSION, sizeof(*area));
    const formats_text_api_t* text = formats_text_api();
    check_header(&text->header, FORMATS_TEXT_API_VERSION, sizeof(*text));
    const formats_font_api_t* font = formats_font_api();
    check_header(&font->header, FORMATS_FONT_API_VERSION, sizeof(*font));
    const formats_exe_api_t* exe = formats_exe_api();
    check_header(&exe->header, FORMATS_EXE_API_VERSION, sizeof(*exe));
    const formats_script_api_t* script = formats_script_api();
    check_header(&script->header, FORMATS_SCRIPT_API_VERSION, sizeof(*script));
    const formats_tables_api_t* tables = formats_tables_api();
    check_header(&tables->header, FORMATS_TABLES_API_VERSION, sizeof(*tables));
    const formats_pk4_api_t* pk4 = formats_pk4_api();
    check_header(&pk4->header, FORMATS_PK4_API_VERSION, sizeof(*pk4));

    const char* msg = "abc";
    uint8_t digest[FORMATS_PK4_SHA256_BYTES] = {0};
    formats_pk4_sha256_request_t hreq = {0};
    hreq.header.abi_version = FORMATS_PK4_API_VERSION;
    hreq.header.struct_size = (uint32_t)sizeof(hreq);
    hreq.data = (const uint8_t*)msg;
    hreq.data_size = 3U;
    formats_pk4_sha256_result_t hres = {0};
    assert(pk4->sha256(&hreq, &hres) == ABI_STATUS_OK);
    memcpy(digest, hres.digest, sizeof(digest));
    assert(digest[0] == 0xBAU && digest[1] == 0x78U && digest[31] == 0xADU);

    formats_font_cell_request_t freq = {0};
    freq.header.abi_version = FORMATS_FONT_API_VERSION;
    freq.header.struct_size = (uint32_t)sizeof(freq);
    freq.value = (uint8_t)FORMATS_FONT_MESSAGE_FIRST;
    formats_font_cell_result_t fres = {0};
    assert(font->message_cell(&freq, &fres) == ABI_STATUS_OK);
    assert(fres.u == 0U && fres.v == (uint32_t)FORMATS_FONT_MESSAGE_TOP);
}

int main(void)
{
    smoke_memcard();
    smoke_emi_lzss_tim();
    smoke_media_and_disc();
    smoke_world_text_font_capcom();
    printf("FORMATS_ALL_C_CONSUMER_OK leaves=16\n");
    return 0;
}
