#include "ext_layout.hpp"

namespace formats::tables::detail
{
abi_status_t encode_ext_record(const formats_tables_record_t* rec, std::uint8_t* out,
                               std::size_t cap, std::size_t* written) noexcept
{
    switch (static_cast<formats_tables_kind_t>(rec->kind))
    {
    case FORMATS_TABLES_KIND_ENEMIES:
        if (cap < FORMATS_TABLES_ENEMY_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (rec->data.enemy.drop_rate > FORMATS_TABLES_MAX_PERCENT ||
            rec->data.enemy.steal_rate > FORMATS_TABLES_MAX_PERCENT)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        write_ext_header(out, FORMATS_TABLES_ENEMY_BYTES, FORMATS_TABLES_ENEMY_MAGIC,
                         rec->data.enemy.enemy_id);
        copy_name(out + kExtNameOffset, rec->data.enemy.name);
        write_le32(out + kEnemyHpOffset, rec->data.enemy.hp);
        write_le16(out + kEnemyApOffset, rec->data.enemy.ap);
        write_le16(out + kEnemyPowerOffset, rec->data.enemy.power);
        write_le16(out + kEnemyDefenseOffset, rec->data.enemy.defense);
        write_le16(out + kEnemyAgilityOffset, rec->data.enemy.agility);
        write_le16(out + kEnemyIntellectOffset, rec->data.enemy.intellect);
        write_le32(out + kEnemyExpOffset, rec->data.enemy.exp);
        write_le32(out + kEnemyZennyOffset, rec->data.enemy.zenny);
        write_le16(out + kEnemyDropItemOffset, rec->data.enemy.drop_item_id);
        out[kEnemyDropRateOffset] = rec->data.enemy.drop_rate;
        out[kEnemyLevelOffset] = rec->data.enemy.level;
        write_le16(out + kEnemyElementOffset, rec->data.enemy.element_flags);
        write_le16(out + kEnemyStealItemOffset, rec->data.enemy.steal_item_id);
        out[kEnemyStealRateOffset] = rec->data.enemy.steal_rate;
        out[kEnemyFlagsOffset] = rec->data.enemy.flags;
        *written = FORMATS_TABLES_ENEMY_BYTES;
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_ENCOUNTERS:
        if (cap < FORMATS_TABLES_ENCOUNTER_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (rec->data.encounter.slot_count > FORMATS_TABLES_ENCOUNTER_SLOTS)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        write_ext_header(out, FORMATS_TABLES_ENCOUNTER_BYTES, FORMATS_TABLES_ENCOUNTER_MAGIC,
                         rec->data.encounter.encounter_id);
        write_le16(out + kEncAreaOffset, rec->data.encounter.area_id);
        out[kEncBgOffset] = rec->data.encounter.bg_id;
        out[kEncFlagsOffset] = rec->data.encounter.flags;
        out[kEncSlotCountOffset] = rec->data.encounter.slot_count;
        out[kEncMusicOffset] = rec->data.encounter.music_id;
        write_le16(out + kEncEscapeOffset, rec->data.encounter.escape_rate);
        for (std::size_t i = 0U; i < FORMATS_TABLES_ENCOUNTER_SLOTS; ++i)
        {
            const std::size_t off = kEncSlotsOffset + (i * kEncSlotStrideBytes);
            write_le16(out + off, rec->data.encounter.slots[i].enemy_id);
            out[off + 2U] = rec->data.encounter.slots[i].pos_x;
            out[off + 3U] = rec->data.encounter.slots[i].pos_y;
        }
        *written = FORMATS_TABLES_ENCOUNTER_BYTES;
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_MASTERS:
        if (cap < FORMATS_TABLES_MASTER_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (rec->data.master.skill_count > FORMATS_TABLES_MASTER_SKILLS)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        write_ext_header(out, FORMATS_TABLES_MASTER_BYTES, FORMATS_TABLES_MASTER_MAGIC,
                         rec->data.master.master_id);
        copy_name(out + kExtNameOffset, rec->data.master.name);
        out[kMasterHpDeltaOffset] = static_cast<std::uint8_t>(rec->data.master.hp_delta);
        out[kMasterApDeltaOffset] = static_cast<std::uint8_t>(rec->data.master.ap_delta);
        out[kMasterPowerDeltaOffset] = static_cast<std::uint8_t>(rec->data.master.power_delta);
        out[kMasterDefenseDeltaOffset] = static_cast<std::uint8_t>(rec->data.master.defense_delta);
        out[kMasterAgilityDeltaOffset] = static_cast<std::uint8_t>(rec->data.master.agility_delta);
        out[kMasterIntellectDeltaOffset] =
            static_cast<std::uint8_t>(rec->data.master.intellect_delta);
        out[kMasterSkillCountOffset] = rec->data.master.skill_count;
        out[kMasterFlagsOffset] = rec->data.master.flags;
        for (std::size_t i = 0U; i < FORMATS_TABLES_MASTER_SKILLS; ++i)
        {
            const std::size_t off = kMasterSkillsOffset + (i * kMasterSkillStrideBytes);
            out[off] = rec->data.master.skills[i].levels_required;
            out[off + 1U] = rec->data.master.skills[i].skill_id;
        }
        *written = FORMATS_TABLES_MASTER_BYTES;
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_DRAGON_GENES:
        if (cap < FORMATS_TABLES_DRAGON_GENE_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        write_ext_header(out, FORMATS_TABLES_DRAGON_GENE_BYTES, FORMATS_TABLES_DRAGON_GENE_MAGIC,
                         rec->data.dragon_gene.gene_id);
        copy_name(out + kExtNameOffset, rec->data.dragon_gene.name);
        out[kGeneElementOffset] = rec->data.dragon_gene.element;
        out[kGeneCategoryOffset] = rec->data.dragon_gene.category;
        out[kGeneApCostOffset] = rec->data.dragon_gene.ap_cost;
        out[kGenePowerBonusOffset] = rec->data.dragon_gene.power_bonus;
        out[kGeneDefenseBonusOffset] = rec->data.dragon_gene.defense_bonus;
        out[kGeneFlagsOffset] = rec->data.dragon_gene.flags;
        write_le16(out + kGeneFormSkillOffset, rec->data.dragon_gene.form_skill_id);
        *written = FORMATS_TABLES_DRAGON_GENE_BYTES;
        return ABI_STATUS_OK;

    case FORMATS_TABLES_KIND_ACTORS:
        if (cap < FORMATS_TABLES_ACTOR_BYTES) return ABI_STATUS_BUFFER_TOO_SMALL;
        if (rec->data.actor.starting_level < 1U ||
            rec->data.actor.starting_level > FORMATS_TABLES_MAX_LEVEL)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        write_ext_header(out, FORMATS_TABLES_ACTOR_BYTES, FORMATS_TABLES_ACTOR_MAGIC,
                         rec->data.actor.actor_id);
        copy_name(out + kExtNameOffset, rec->data.actor.name);
        write_le16(out + kActorHpOffset, rec->data.actor.base_hp);
        write_le16(out + kActorApOffset, rec->data.actor.base_ap);
        write_le16(out + kActorPowerOffset, rec->data.actor.base_power);
        write_le16(out + kActorDefenseOffset, rec->data.actor.base_defense);
        write_le16(out + kActorAgilityOffset, rec->data.actor.base_agility);
        write_le16(out + kActorIntellectOffset, rec->data.actor.base_intellect);
        out[kActorStartLevelOffset] = rec->data.actor.starting_level;
        out[kActorEquipMaskOffset] = rec->data.actor.equip_mask;
        write_le16(out + kActorGrowthOffset, rec->data.actor.growth_table_offset);
        write_le16(out + kActorWeaponOffset, rec->data.actor.weapon_id);
        write_le16(out + kActorArmorOffset, rec->data.actor.armor_id);
        *written = FORMATS_TABLES_ACTOR_BYTES;
        return ABI_STATUS_OK;

    default:
        return ABI_STATUS_INVALID_ARGUMENT;
    }
}
} // namespace formats::tables::detail
