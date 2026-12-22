#include "internal.hpp"

namespace
{
constexpr formats_audio_api_t kApi = {
    .header = {.abi_version = FORMATS_AUDIO_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_audio_api_t))},
    .decode_adpcm_block = &formats::audio::detail::DecodeAdpcmBlockImpl,
    .encode_adpcm_block = &formats::audio::detail::EncodeAdpcmBlockImpl,
    .decode_xa_sector = &formats::audio::detail::DecodeXaSectorImpl,
    .parse_vab_header = &formats::audio::detail::ParseVabHeaderImpl,
    .parse_seq_header = &formats::audio::detail::ParseSeqHeaderImpl,
    .read_seq_event = &formats::audio::detail::ReadSeqEventImpl,
    .validate_seq = &formats::audio::detail::ValidateSeqImpl,
};
} // namespace

extern "C" FORMATS_AUDIO_PUBLIC const formats_audio_api_t* formats_audio_api(void)
{
    return &kApi;
}
