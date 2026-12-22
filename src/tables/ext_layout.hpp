#pragma once

#include "wire.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace formats::tables::detail
{
// Shared versioned header offsets for extended record codecs.
constexpr std::size_t kExtMagicOffset = 0x00U;
constexpr std::size_t kExtVersionOffset = 0x04U;
constexpr std::size_t kExtIdOffset = 0x06U;
constexpr std::size_t kExtNameOffset = 0x08U;

// Enemy field offsets (total 0x34 bytes).
constexpr std::size_t kEnemyHpOffset = 0x14U;
constexpr std::size_t kEnemyApOffset = 0x18U;
constexpr std::size_t kEnemyPowerOffset = 0x1AU;
constexpr std::size_t kEnemyDefenseOffset = 0x1CU;
constexpr std::size_t kEnemyAgilityOffset = 0x1EU;
constexpr std::size_t kEnemyIntellectOffset = 0x20U;
constexpr std::size_t kEnemyExpOffset = 0x22U;
constexpr std::size_t kEnemyZennyOffset = 0x26U;
constexpr std::size_t kEnemyDropItemOffset = 0x2AU;
constexpr std::size_t kEnemyDropRateOffset = 0x2CU;
constexpr std::size_t kEnemyLevelOffset = 0x2DU;
constexpr std::size_t kEnemyElementOffset = 0x2EU;
constexpr std::size_t kEnemyStealItemOffset = 0x30U;
constexpr std::size_t kEnemyStealRateOffset = 0x32U;
constexpr std::size_t kEnemyFlagsOffset = 0x33U;

// Encounter field offsets (total 0x28 bytes).
constexpr std::size_t kEncAreaOffset = 0x08U;
constexpr std::size_t kEncBgOffset = 0x0AU;
constexpr std::size_t kEncFlagsOffset = 0x0BU;
constexpr std::size_t kEncSlotCountOffset = 0x0CU;
constexpr std::size_t kEncMusicOffset = 0x0DU;
constexpr std::size_t kEncEscapeOffset = 0x0EU;
constexpr std::size_t kEncSlotsOffset = 0x10U;
constexpr std::size_t kEncSlotStrideBytes = 4U;

// Master field offsets (total 0x24 bytes).
constexpr std::size_t kMasterHpDeltaOffset = 0x14U;
constexpr std::size_t kMasterApDeltaOffset = 0x15U;
constexpr std::size_t kMasterPowerDeltaOffset = 0x16U;
constexpr std::size_t kMasterDefenseDeltaOffset = 0x17U;
constexpr std::size_t kMasterAgilityDeltaOffset = 0x18U;
constexpr std::size_t kMasterIntellectDeltaOffset = 0x19U;
constexpr std::size_t kMasterSkillCountOffset = 0x1AU;
constexpr std::size_t kMasterFlagsOffset = 0x1BU;
constexpr std::size_t kMasterSkillsOffset = 0x1CU;
constexpr std::size_t kMasterSkillStrideBytes = 2U;

// Dragon gene field offsets (total 0x1C bytes).
constexpr std::size_t kGeneElementOffset = 0x14U;
constexpr std::size_t kGeneCategoryOffset = 0x15U;
constexpr std::size_t kGeneApCostOffset = 0x16U;
constexpr std::size_t kGenePowerBonusOffset = 0x17U;
constexpr std::size_t kGeneDefenseBonusOffset = 0x18U;
constexpr std::size_t kGeneFlagsOffset = 0x19U;
constexpr std::size_t kGeneFormSkillOffset = 0x1AU;

// Actor field offsets (total 0x28 bytes).
constexpr std::size_t kActorHpOffset = 0x14U;
constexpr std::size_t kActorApOffset = 0x16U;
constexpr std::size_t kActorPowerOffset = 0x18U;
constexpr std::size_t kActorDefenseOffset = 0x1AU;
constexpr std::size_t kActorAgilityOffset = 0x1CU;
constexpr std::size_t kActorIntellectOffset = 0x1EU;
constexpr std::size_t kActorStartLevelOffset = 0x20U;
constexpr std::size_t kActorEquipMaskOffset = 0x21U;
constexpr std::size_t kActorGrowthOffset = 0x22U;
constexpr std::size_t kActorWeaponOffset = 0x24U;
constexpr std::size_t kActorArmorOffset = 0x26U;

inline abi_status_t check_ext_header(const std::uint8_t* bytes, std::size_t byte_size,
                                     std::size_t needed, std::uint32_t expected_magic) noexcept
{
    if (byte_size < needed)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (read_le32(bytes + kExtMagicOffset) != expected_magic)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le16(bytes + kExtVersionOffset) != FORMATS_TABLES_EXT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    return ABI_STATUS_OK;
}

inline void write_ext_header(std::uint8_t* out, std::size_t bytes, std::uint32_t magic,
                             std::uint16_t id) noexcept
{
    std::memset(out, 0, bytes);
    write_le32(out + kExtMagicOffset, magic);
    write_le16(out + kExtVersionOffset, static_cast<std::uint16_t>(FORMATS_TABLES_EXT_VERSION));
    write_le16(out + kExtIdOffset, id);
}
} // namespace formats::tables::detail
