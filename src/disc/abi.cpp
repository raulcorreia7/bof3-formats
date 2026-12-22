#include "internal.hpp"

namespace
{
constexpr formats_disc_api_t kApi = {
    .header = {.abi_version = FORMATS_DISC_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_disc_api_t))},
    .lba_to_msf = &formats::disc::detail::LbaToMsfImpl,
    .msf_to_lba = &formats::disc::detail::MsfToLbaImpl,
    .validate_sector = &formats::disc::detail::ValidateSectorImpl,
    .seal_sector = &formats::disc::detail::SealSectorImpl,
    .read_sector = &formats::disc::detail::ReadSectorImpl,
    .parse_cue = &formats::disc::detail::ParseCueImpl,
    .parse_pvd = &formats::disc::detail::ParsePvdImpl,
    .parse_dir_record = &formats::disc::detail::ParseDirRecordImpl,
    .lookup_path = &formats::disc::detail::LookupPathImpl,
};
} // namespace

extern "C" FORMATS_DISC_PUBLIC const formats_disc_api_t* formats_disc_api(void)
{
    return &kApi;
}
