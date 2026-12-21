#include "formats/memcard/abi.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    const formats_memcard_api_t* api = formats_memcard_api();
    assert(api != NULL);
    assert(abi_header_compatible(&api->header, FORMATS_MEMCARD_API_VERSION,
                                 (uint32_t)sizeof(*api)));
    uint8_t card[FORMATS_MEMCARD_CARD_BYTES];
    formats_memcard_format_request_t request = {0};
    request.header.abi_version = FORMATS_MEMCARD_API_VERSION;
    request.header.struct_size = (uint32_t)sizeof(request);
    request.card = card;
    request.card_size = sizeof(card);
    assert(api->format_blank(&request) == ABI_STATUS_OK);
    assert(card[0] == 'M' && card[1] == 'C');
    formats_memcard_validate_request_t validate = {0};
    validate.header = request.header;
    validate.card = card;
    validate.card_size = sizeof(card);
    formats_memcard_validate_result_t result = {0};
    assert(api->validate_image(&validate, &result) == ABI_STATUS_OK);
    assert(result.valid == 1U);
    printf("FORMATS_MEMCARD_C_CONSUMER_OK header=%zu\n", sizeof(card));
    return 0;
}
