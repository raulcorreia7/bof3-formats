#include "wire.hpp"

#include <cstring>

namespace formats::tables::detail
{
namespace
{
// Native GAME.EMI field byte offsets.
constexpr std::size_t kItemFlagsOffset = 0x0CU;
constexpr std::size_t kItemPriceOffset = 0x10U;
constexpr std::size_t kWeaponEquipOffset = 0x0CU;
constexpr std::size_t kWeaponElementOffset = 0x0FU;
constexpr std::size_t kWeaponWeightOffset = 0x10U;
constexpr std::size_t kWeaponPowerOffset = 0x12U;
constexpr std::size_t kWeaponPriceOffset = 0x16U;
constexpr std::size_t kArmorEquipOffset = 0x0CU;
constexpr std::size_t kArmorTypeOffset = 0x0EU;
constexpr std::size_t kArmorWeightOffset = 0x0FU;
constexpr std::size_t kArmorPowerOffset = 0x10U;
constexpr std::size_t kArmorPriceOffset = 0x14U;
constexpr std::size_t kAccessoryEquipOffset = 0x0CU;
constexpr std::size_t kAccessoryWeightOffset = 0x0FU;
constexpr std::size_t kAccessoryPriceOffset = 0x12U;
constexpr std::size_t kShopCountOffset = 0x00U;
constexpr std::size_t kShopSlotsOffset = 0x01U;
constexpr std::size_t kShopSlotStrideBytes = 2U;
constexpr std::size_t kSkillFlagsOffset = 0x0CU;
constexpr std::size_t kSkillTypeOffset = 0x0DU;
constexpr std::size_t kSkillCostOffset = 0x0EU;
constexpr std::size_t kSkillPowerOffset = 0x0FU;
constexpr std::size_t kSkillElementOffset = 0x10U;
constexpr std::size_t kSkillAbilityFlagsOffset = 0x11U;
constexpr std::size_t kGrowthExpOffset = 0x00U;
constexpr std::size_t kGrowthHpOffset = 0x02U;
constexpr std::size_t kGrowthApOffset = 0x03U;
constexpr std::size_t kGrowthPowDefOffset = 0x04U;
constexpr std::size_t kGrowthAgiIntOffset = 0x05U;
constexpr std::size_t kGrowthAbilityOffset = 0x06U;
constexpr std::size_t kGrowthCandidateOffset = 0x07U;

bool growth_stats_valid(const formats_tables_growth_t& g) noexcept
{
    return g.power <= FORMATS_TABLES_MAX_GROWTH_NIBBLE &&
           g.defense <= FORMATS_TABLES_MAX_GROWTH_NIBBLE &&
           g.agility <= FORMATS_TABLES_MAX_GROWTH_NIBBLE &&
           g.intellect <= FORMATS_TABLES_MAX_GROWTH_NIBBLE;
}
} // namespace

abi_status_t decode_native_record(std::uint32_t kind, const std::uint8_t* bytes,
                                  std::size_t byte_size, formats_tables_record_t* out) noexcept
{
    switch (static_cast<formats_tables_kind_t>(kind))
    {
    case FORMATS_TABLES_KIND_ITEMS:
        if (byte_size < FORMATS_TABLES_ITEMS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.item.name, bytes);
        out->data.item.flags = bytes[kItemFlagsOffset];
        out->data.item.price = read_le16(bytes + kItemPriceOffset);
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_VITAL_ITEMS:
        if (byte_size < FORMATS_TABLES_VITAL_ITEMS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.vital_item.name, bytes);
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_WEAPONS:
        if (byte_size < FORMATS_TABLES_WEAPONS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.weapon.name, bytes);
        out->data.weapon.equipability = bytes[kWeaponEquipOffset];
        out->data.weapon.element = bytes[kWeaponElementOffset];
        out->data.weapon.weight = bytes[kWeaponWeightOffset];
        out->data.weapon.power = bytes[kWeaponPowerOffset];
        out->data.weapon.price = read_le16(bytes + kWeaponPriceOffset);
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_ARMOR:
        if (byte_size < FORMATS_TABLES_ARMOR_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.armor.name, bytes);
        out->data.armor.equipability = bytes[kArmorEquipOffset];
        out->data.armor.equip_type = bytes[kArmorTypeOffset];
        out->data.armor.weight = bytes[kArmorWeightOffset];
        out->data.armor.power = bytes[kArmorPowerOffset];
        out->data.armor.price = read_le16(bytes + kArmorPriceOffset);
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_ACCESSORIES:
        if (byte_size < FORMATS_TABLES_ACCESSORIES_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.accessory.name, bytes);
        out->data.accessory.equipability = bytes[kAccessoryEquipOffset];
        out->data.accessory.weight = bytes[kAccessoryWeightOffset];
        out->data.accessory.price = read_le16(bytes + kAccessoryPriceOffset);
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_SHOPS:
        if (byte_size < FORMATS_TABLES_SHOPS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (bytes[kShopCountOffset] > FORMATS_TABLES_SHOP_SLOTS) return ABI_STATUS_CORRUPT_DATA;
        out->data.shop.count = bytes[kShopCountOffset];
        for (std::size_t i = 0U; i < FORMATS_TABLES_SHOP_SLOTS; ++i)
        {
            const std::size_t off = kShopSlotsOffset + (i * kShopSlotStrideBytes);
            out->data.shop.slots[i] = {bytes[off], bytes[off + 1U]};
        }
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_SKILLS:
        if (byte_size < FORMATS_TABLES_SKILLS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        copy_name(out->data.skill.name, bytes);
        out->data.skill.flags = bytes[kSkillFlagsOffset];
        out->data.skill.type = bytes[kSkillTypeOffset];
        out->data.skill.cost = bytes[kSkillCostOffset];
        out->data.skill.power = bytes[kSkillPowerOffset];
        out->data.skill.element = bytes[kSkillElementOffset];
        out->data.skill.ability_flags = bytes[kSkillAbilityFlagsOffset];
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_LEVEL_GROWTH:
        if (byte_size < FORMATS_TABLES_GROWTH_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        out->data.growth.exp = read_le16(bytes + kGrowthExpOffset);
        out->data.growth.hp = bytes[kGrowthHpOffset];
        out->data.growth.ap = bytes[kGrowthApOffset];
        out->data.growth.power = static_cast<std::uint8_t>(bytes[kGrowthPowDefOffset] >> kNibbleShift);
        out->data.growth.defense = static_cast<std::uint8_t>(bytes[kGrowthPowDefOffset] & kNibbleMask);
        out->data.growth.agility = static_cast<std::uint8_t>(bytes[kGrowthAgiIntOffset] >> kNibbleShift);
        out->data.growth.intellect = static_cast<std::uint8_t>(bytes[kGrowthAgiIntOffset] & kNibbleMask);
        out->data.growth.ability = bytes[kGrowthAbilityOffset];
        out->data.growth.ability_candidate = bytes[kGrowthCandidateOffset];
        return ABI_STATUS_OK;
    default:
        return ABI_STATUS_INVALID_ARGUMENT;
    }
}

abi_status_t encode_native_record(const formats_tables_record_t* rec, std::uint8_t* out,
                                  std::size_t cap, std::size_t* written) noexcept
{
    switch (static_cast<formats_tables_kind_t>(rec->kind))
    {
    case FORMATS_TABLES_KIND_ITEMS:
        if (cap < FORMATS_TABLES_ITEMS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_ITEMS_BYTES);
        copy_name(out, rec->data.item.name);
        out[kItemFlagsOffset] = rec->data.item.flags;
        write_le16(out + kItemPriceOffset, rec->data.item.price);
        *written = FORMATS_TABLES_ITEMS_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_VITAL_ITEMS:
        if (cap < FORMATS_TABLES_VITAL_ITEMS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_VITAL_ITEMS_BYTES);
        copy_name(out, rec->data.vital_item.name);
        *written = FORMATS_TABLES_VITAL_ITEMS_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_WEAPONS:
        if (cap < FORMATS_TABLES_WEAPONS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_WEAPONS_BYTES);
        copy_name(out, rec->data.weapon.name);
        out[kWeaponEquipOffset] = rec->data.weapon.equipability;
        out[kWeaponElementOffset] = rec->data.weapon.element;
        out[kWeaponWeightOffset] = rec->data.weapon.weight;
        out[kWeaponPowerOffset] = rec->data.weapon.power;
        write_le16(out + kWeaponPriceOffset, rec->data.weapon.price);
        *written = FORMATS_TABLES_WEAPONS_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_ARMOR:
        if (cap < FORMATS_TABLES_ARMOR_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_ARMOR_BYTES);
        copy_name(out, rec->data.armor.name);
        out[kArmorEquipOffset] = rec->data.armor.equipability;
        out[kArmorTypeOffset] = rec->data.armor.equip_type;
        out[kArmorWeightOffset] = rec->data.armor.weight;
        out[kArmorPowerOffset] = rec->data.armor.power;
        write_le16(out + kArmorPriceOffset, rec->data.armor.price);
        *written = FORMATS_TABLES_ARMOR_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_ACCESSORIES:
        if (cap < FORMATS_TABLES_ACCESSORIES_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_ACCESSORIES_BYTES);
        copy_name(out, rec->data.accessory.name);
        out[kAccessoryEquipOffset] = rec->data.accessory.equipability;
        out[kAccessoryWeightOffset] = rec->data.accessory.weight;
        write_le16(out + kAccessoryPriceOffset, rec->data.accessory.price);
        *written = FORMATS_TABLES_ACCESSORIES_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_SHOPS:
        if (cap < FORMATS_TABLES_SHOPS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (rec->data.shop.count > FORMATS_TABLES_SHOP_SLOTS) return ABI_STATUS_INVALID_ARGUMENT;
        std::memset(out, 0, FORMATS_TABLES_SHOPS_BYTES);
        out[kShopCountOffset] = rec->data.shop.count;
        for (std::size_t i = 0U; i < FORMATS_TABLES_SHOP_SLOTS; ++i)
        {
            const std::size_t off = kShopSlotsOffset + (i * kShopSlotStrideBytes);
            out[off] = rec->data.shop.slots[i].item_type;
            out[off + 1U] = rec->data.shop.slots[i].item_index;
        }
        *written = FORMATS_TABLES_SHOPS_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_SKILLS:
        if (cap < FORMATS_TABLES_SKILLS_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        std::memset(out, 0, FORMATS_TABLES_SKILLS_BYTES);
        copy_name(out, rec->data.skill.name);
        out[kSkillFlagsOffset] = rec->data.skill.flags;
        out[kSkillTypeOffset] = rec->data.skill.type;
        out[kSkillCostOffset] = rec->data.skill.cost;
        out[kSkillPowerOffset] = rec->data.skill.power;
        out[kSkillElementOffset] = rec->data.skill.element;
        out[kSkillAbilityFlagsOffset] = rec->data.skill.ability_flags;
        *written = FORMATS_TABLES_SKILLS_BYTES;
        return ABI_STATUS_OK;
    case FORMATS_TABLES_KIND_LEVEL_GROWTH:
        if (cap < FORMATS_TABLES_GROWTH_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (!growth_stats_valid(rec->data.growth)) return ABI_STATUS_INVALID_ARGUMENT;
        write_le16(out + kGrowthExpOffset, rec->data.growth.exp);
        out[kGrowthHpOffset] = rec->data.growth.hp;
        out[kGrowthApOffset] = rec->data.growth.ap;
        out[kGrowthPowDefOffset] = static_cast<std::uint8_t>(
            (rec->data.growth.power << kNibbleShift) | rec->data.growth.defense);
        out[kGrowthAgiIntOffset] = static_cast<std::uint8_t>(
            (rec->data.growth.agility << kNibbleShift) | rec->data.growth.intellect);
        out[kGrowthAbilityOffset] = rec->data.growth.ability;
        out[kGrowthCandidateOffset] = rec->data.growth.ability_candidate;
        *written = FORMATS_TABLES_GROWTH_BYTES;
        return ABI_STATUS_OK;
    default:
        return ABI_STATUS_INVALID_ARGUMENT;
    }
}
} // namespace formats::tables::detail
