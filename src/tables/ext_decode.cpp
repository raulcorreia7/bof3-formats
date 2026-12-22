#include "ext_layout.hpp"

namespace formats::tables::detail
{
abi_status_t decode_ext_record(std::uint32_t kind, const std::uint8_t* bytes, std::size_t byte_size,
                               formats_tables_record_t* out) noexcept
{
    abi_status_t st = ABI_STATUS_OK;
    switch (static_cast<formats_tables_kind_t>(kind))
    {
    case FORMATS_TABLES_KIND_ENEMIES:
        st = check_ext_header(bytes, byte_size, FORMATS_TABLES_ENEMY_BYTES,
                              FORMATS_TABLES_ENEMY_MAGIC);
        if (st != ABI_STATUS_OK) return st;
        if (bytes[kEnemyDropRateOffset] > FORMATS_TABLES_MAX_PERCENT ||
            bytes[kEnemyStealRateOffset] > FORMATS_TABLES_MAX_PERCENT)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out->data.enemy.enemy_id = read_le16(bytes + kExtIdOffset);
        copy_name(out->data.enemy.name, bytes + kExtNameOffset);
        out->data.enemy.hp = read_le32(bytes + kEnemyHpOffset);
        out->data.enemy.ap = read_le16(bytes + kEnemyApOffset);
        out->data.enemy.power = read_le16(bytes + kEnemyPowerOffset);
        out->data.enemy.defense = read_le16(bytes + kEnemyDefenseOffset);
        out->data.enemy.agility = read_le16(bytes + kEnemyAgilityOffset);
        out->data.enemy.intellect = read_le16(bytes + kEnemyIntellectOffset);
        out->data.enemy.exp = read_le32(bytes + kEnemyExpOffset);
        out->data.enemy.zenny = read_le32(bytes + kEnemyZennyOffset);
        out->data.enemy.drop_item_id = read_le16(bytes + kEnemyDropItemOffset);
        out->data.enemy.drop_rate = bytes[kEnemyDropRateOffset];
        out->data.enemy.level = bytes[kEnemyLevelOffset];
        out->data.enemy.element_flags = read_le16(bytes + kEnemyElementOffset);
        out->data.enemy.steal_item_id = read_le16(bytes + kEnemyStealItemOffset);
        out->data.enemy.steal_rate = bytes[kEnemyStealRateOffset];
        out->data.enemy.flags = bytes[kEnemyFlagsOffset];
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_ENCOUNTERS:
        st = check_ext_header(bytes, byte_size, FORMATS_TABLES_ENCOUNTER_BYTES,
                              FORMATS_TABLES_ENCOUNTER_MAGIC);
        if (st != ABI_STATUS_OK) return st;
        if (bytes[kEncSlotCountOffset] > FORMATS_TABLES_ENCOUNTER_SLOTS)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out->data.encounter.encounter_id = read_le16(bytes + kExtIdOffset);
        out->data.encounter.area_id = read_le16(bytes + kEncAreaOffset);
        out->data.encounter.bg_id = bytes[kEncBgOffset];
        out->data.encounter.flags = bytes[kEncFlagsOffset];
        out->data.encounter.slot_count = bytes[kEncSlotCountOffset];
        out->data.encounter.music_id = bytes[kEncMusicOffset];
        out->data.encounter.escape_rate = read_le16(bytes + kEncEscapeOffset);
        for (std::size_t i = 0U; i < FORMATS_TABLES_ENCOUNTER_SLOTS; ++i)
        {
            const std::size_t off = kEncSlotsOffset + (i * kEncSlotStrideBytes);
            out->data.encounter.slots[i] = {read_le16(bytes + off), bytes[off + 2U],
                                            bytes[off + 3U]};
        }
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_MASTERS:
        st = check_ext_header(bytes, byte_size, FORMATS_TABLES_MASTER_BYTES,
                              FORMATS_TABLES_MASTER_MAGIC);
        if (st != ABI_STATUS_OK) return st;
        if (bytes[kMasterSkillCountOffset] > FORMATS_TABLES_MASTER_SKILLS)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out->data.master.master_id = read_le16(bytes + kExtIdOffset);
        copy_name(out->data.master.name, bytes + kExtNameOffset);
        out->data.master.hp_delta = static_cast<std::int8_t>(bytes[kMasterHpDeltaOffset]);
        out->data.master.ap_delta = static_cast<std::int8_t>(bytes[kMasterApDeltaOffset]);
        out->data.master.power_delta = static_cast<std::int8_t>(bytes[kMasterPowerDeltaOffset]);
        out->data.master.defense_delta = static_cast<std::int8_t>(bytes[kMasterDefenseDeltaOffset]);
        out->data.master.agility_delta = static_cast<std::int8_t>(bytes[kMasterAgilityDeltaOffset]);
        out->data.master.intellect_delta =
            static_cast<std::int8_t>(bytes[kMasterIntellectDeltaOffset]);
        out->data.master.skill_count = bytes[kMasterSkillCountOffset];
        out->data.master.flags = bytes[kMasterFlagsOffset];
        for (std::size_t i = 0U; i < FORMATS_TABLES_MASTER_SKILLS; ++i)
        {
            const std::size_t off = kMasterSkillsOffset + (i * kMasterSkillStrideBytes);
            out->data.master.skills[i] = {bytes[off], bytes[off + 1U]};
        }
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_DRAGON_GENES:
        st = check_ext_header(bytes, byte_size, FORMATS_TABLES_DRAGON_GENE_BYTES,
                              FORMATS_TABLES_DRAGON_GENE_MAGIC);
        if (st != ABI_STATUS_OK) return st;
        out->data.dragon_gene.gene_id = read_le16(bytes + kExtIdOffset);
        copy_name(out->data.dragon_gene.name, bytes + kExtNameOffset);
        out->data.dragon_gene.element = bytes[kGeneElementOffset];
        out->data.dragon_gene.category = bytes[kGeneCategoryOffset];
        out->data.dragon_gene.ap_cost = bytes[kGeneApCostOffset];
        out->data.dragon_gene.power_bonus = bytes[kGenePowerBonusOffset];
        out->data.dragon_gene.defense_bonus = bytes[kGeneDefenseBonusOffset];
        out->data.dragon_gene.flags = bytes[kGeneFlagsOffset];
        out->data.dragon_gene.form_skill_id = read_le16(bytes + kGeneFormSkillOffset);
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_ACTORS:
        st = check_ext_header(bytes, byte_size, FORMATS_TABLES_ACTOR_BYTES,
                              FORMATS_TABLES_ACTOR_MAGIC);
        if (st != ABI_STATUS_OK) return st;
        if (bytes[kActorStartLevelOffset] < 1U ||
            bytes[kActorStartLevelOffset] > FORMATS_TABLES_MAX_LEVEL)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out->data.actor.actor_id = read_le16(bytes + kExtIdOffset);
        copy_name(out->data.actor.name, bytes + kExtNameOffset);
        out->data.actor.base_hp = read_le16(bytes + kActorHpOffset);
        out->data.actor.base_ap = read_le16(bytes + kActorApOffset);
        out->data.actor.base_power = read_le16(bytes + kActorPowerOffset);
        out->data.actor.base_defense = read_le16(bytes + kActorDefenseOffset);
        out->data.actor.base_agility = read_le16(bytes + kActorAgilityOffset);
        out->data.actor.base_intellect = read_le16(bytes + kActorIntellectOffset);
        out->data.actor.starting_level = bytes[kActorStartLevelOffset];
        out->data.actor.equip_mask = bytes[kActorEquipMaskOffset];
        out->data.actor.growth_table_offset = read_le16(bytes + kActorGrowthOffset);
        out->data.actor.weapon_id = read_le16(bytes + kActorWeaponOffset);
        out->data.actor.armor_id = read_le16(bytes + kActorArmorOffset);
        return ABI_STATUS_OK;

    default:
        return ABI_STATUS_INVALID_ARGUMENT;
    }
}
} // namespace formats::tables::detail
