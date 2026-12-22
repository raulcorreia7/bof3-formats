#include <formats/tables/abi.h>
#include <formats/tables/facade.hpp>

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
constexpr std::size_t kMaxEncodedBytes = 64U;

struct DiagState
{
    int reports = 0;
    abi_status_t status = ABI_STATUS_OK;
    std::uint32_t module = 0U;
};

void RecordDiag(void* userdata, const abi_diagnostic_record_t* record)
{
    auto* state = static_cast<DiagState*>(userdata);
    state->reports++;
    state->status = record->status;
    state->module = record->module_id;
}

void FillName(std::uint8_t* dst, const char* text)
{
    std::memset(dst, 0, FORMATS_TABLES_NAME_BYTES);
    const std::size_t len = std::strlen(text);
    const std::size_t n = len < FORMATS_TABLES_NAME_BYTES ? len : FORMATS_TABLES_NAME_BYTES;
    std::memcpy(dst, text, n);
}

void TestCAbiAndMetadata(const formats::tables::Codec& codec)
{
    static_assert(sizeof(abi_header_t) == 8U);
    static_assert(offsetof(formats_tables_api_t, header) == 0U);
    static_assert(offsetof(formats_tables_record_t, header) == 0U);
    static_assert(offsetof(formats_tables_info_request_t, header) == 0U);
    static_assert(offsetof(formats_tables_info_result_t, header) == 0U);

    const auto* api = formats_tables_api();
    assert(api != nullptr);
    assert(formats::tables::api_compatible(api));

    formats_tables_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2U, 0U, 0U);
    assert(!formats::tables::api_compatible(&bad));

    const auto items = codec.get_table_info(FORMATS_TABLES_KIND_ITEMS);
    assert(items.has_value());
    assert(items->archive_offset == 0x33964U);
    assert(items->payload_offset == 0x33164U);
    assert(items->record_count == 92U);
    assert(items->record_bytes == 0x12U);
    assert(items->native_game_emi);

    const auto weapons = codec.get_table_info(FORMATS_TABLES_KIND_WEAPONS);
    assert(weapons.has_value() && weapons->record_bytes == 0x18U && weapons->record_count == 83U);
    const auto armor = codec.get_table_info(FORMATS_TABLES_KIND_ARMOR);
    assert(armor.has_value() && armor->record_bytes == 0x16U && armor->record_count == 68U);
    const auto acc = codec.get_table_info(FORMATS_TABLES_KIND_ACCESSORIES);
    assert(acc.has_value() && acc->record_bytes == 0x14U && acc->record_count == 52U);
    const auto shops = codec.get_table_info(FORMATS_TABLES_KIND_SHOPS);
    assert(shops.has_value() && shops->record_bytes == 0x17U && shops->record_count == 40U);
    const auto skills = codec.get_table_info(FORMATS_TABLES_KIND_SKILLS);
    assert(skills.has_value() && skills->record_bytes == 0x14U && skills->record_count == 228U);
    const auto growth = codec.get_table_info(FORMATS_TABLES_KIND_LEVEL_GROWTH);
    assert(growth.has_value() && growth->record_bytes == 0x08U && growth->record_count == 693U);

    const std::size_t growth_end = growth->payload_offset + (growth->record_count * growth->record_bytes);
    std::vector<std::uint8_t> payload(growth_end, 0U);
    const auto ok_val = codec.validate_payload_table(payload, FORMATS_TABLES_KIND_LEVEL_GROWTH);
    assert(ok_val.has_value() && ok_val->valid);

    const auto short_val = codec.validate_payload_table(
        std::span<const std::uint8_t>(payload).first(growth_end - 1U),
        FORMATS_TABLES_KIND_LEVEL_GROWTH);
    assert(short_val.has_value() && !short_val->valid);
    assert(!codec.get_table_info(FORMATS_TABLES_KIND_COUNT).has_value());
}

void TestNativeRecordsRoundTrip(const formats::tables::Codec& codec)
{
    std::array<std::uint8_t, kMaxEncodedBytes> buf{};

    auto item = codec.make_record(FORMATS_TABLES_KIND_ITEMS);
    FillName(item.data.item.name, "GreenApple");
    item.data.item.flags = 0x21U;
    item.data.item.price = 120U;
    const auto item_n = codec.encode_record(item, buf);
    assert(item_n.has_value() && *item_n == FORMATS_TABLES_ITEMS_BYTES);
    assert(buf[0x0CU] == 0x21U && buf[0x10U] == 120U && buf[0x11U] == 0U);
    const auto item_d = codec.decode_record(FORMATS_TABLES_KIND_ITEMS, std::span(buf).first(*item_n));
    assert(item_d.has_value() && item_d->data.item.price == 120U);

    auto vital = codec.make_record(FORMATS_TABLES_KIND_VITAL_ITEMS);
    FillName(vital.data.vital_item.name, "KeyCard");
    const auto vital_n = codec.encode_record(vital, buf);
    assert(vital_n.has_value() && *vital_n == FORMATS_TABLES_VITAL_ITEMS_BYTES);
    const auto vital_d = codec.decode_record(FORMATS_TABLES_KIND_VITAL_ITEMS, std::span(buf).first(*vital_n));
    assert(vital_d.has_value() && std::memcmp(vital_d->data.vital_item.name, vital.data.vital_item.name, 12U) == 0);

    auto wpn = codec.make_record(FORMATS_TABLES_KIND_WEAPONS);
    FillName(wpn.data.weapon.name, "BronzeSwd");
    wpn.data.weapon.equipability = 0x05U;
    wpn.data.weapon.element = 0x01U;
    wpn.data.weapon.weight = 3U;
    wpn.data.weapon.power = 18U;
    wpn.data.weapon.price = 350U;
    const auto wpn_n = codec.encode_record(wpn, buf);
    assert(wpn_n.has_value() && *wpn_n == FORMATS_TABLES_WEAPONS_BYTES);
    const auto wpn_d = codec.decode_record(FORMATS_TABLES_KIND_WEAPONS, std::span(buf).first(*wpn_n));
    assert(wpn_d.has_value() && wpn_d->data.weapon.power == 18U && wpn_d->data.weapon.price == 350U);

    auto arm = codec.make_record(FORMATS_TABLES_KIND_ARMOR);
    FillName(arm.data.armor.name, "LeatherArm");
    arm.data.armor.equipability = 0x7FU;
    arm.data.armor.equip_type = 4U;
    arm.data.armor.weight = 2U;
    arm.data.armor.power = 12U;
    arm.data.armor.price = 200U;
    const auto arm_n = codec.encode_record(arm, buf);
    assert(arm_n.has_value() && *arm_n == FORMATS_TABLES_ARMOR_BYTES);
    const auto arm_d = codec.decode_record(FORMATS_TABLES_KIND_ARMOR, std::span(buf).first(*arm_n));
    assert(arm_d.has_value() && arm_d->data.armor.equip_type == 4U && arm_d->data.armor.price == 200U);

    auto acc = codec.make_record(FORMATS_TABLES_KIND_ACCESSORIES);
    FillName(acc.data.accessory.name, "SpeedRing");
    acc.data.accessory.equipability = 0xFFU;
    acc.data.accessory.weight = 1U;
    acc.data.accessory.price = 500U;
    const auto acc_n = codec.encode_record(acc, buf);
    assert(acc_n.has_value() && *acc_n == FORMATS_TABLES_ACCESSORIES_BYTES);
    const auto acc_d = codec.decode_record(FORMATS_TABLES_KIND_ACCESSORIES, std::span(buf).first(*acc_n));
    assert(acc_d.has_value() && acc_d->data.accessory.weight == 1U && acc_d->data.accessory.price == 500U);

    auto shop = codec.make_record(FORMATS_TABLES_KIND_SHOPS);
    shop.data.shop.count = 2U;
    shop.data.shop.slots[0] = {0U, 1U};
    shop.data.shop.slots[1] = {1U, 4U};
    const auto shop_n = codec.encode_record(shop, buf);
    assert(shop_n.has_value() && *shop_n == FORMATS_TABLES_SHOPS_BYTES);
    const auto shop_d = codec.decode_record(FORMATS_TABLES_KIND_SHOPS, std::span(buf).first(*shop_n));
    assert(shop_d.has_value() && shop_d->data.shop.count == 2U && shop_d->data.shop.slots[1].item_index == 4U);
    shop.data.shop.count = 12U;
    assert(!codec.encode_record(shop, buf).has_value());

    auto skill = codec.make_record(FORMATS_TABLES_KIND_SKILLS);
    FillName(skill.data.skill.name, "Flare");
    skill.data.skill.flags = 0x20U;
    skill.data.skill.type = 3U;
    skill.data.skill.cost = 4U;
    skill.data.skill.power = 28U;
    skill.data.skill.element = 0x01U;
    skill.data.skill.ability_flags = 0x04U;
    const auto sk_n = codec.encode_record(skill, buf);
    assert(sk_n.has_value() && *sk_n == FORMATS_TABLES_SKILLS_BYTES);
    const auto sk_d = codec.decode_record(FORMATS_TABLES_KIND_SKILLS, std::span(buf).first(*sk_n));
    assert(sk_d.has_value() && sk_d->data.skill.type == 3U && sk_d->data.skill.cost == 4U);

    auto gr = codec.make_record(FORMATS_TABLES_KIND_LEVEL_GROWTH);
    gr.data.growth = {1500U, 9U, 3U, 2U, 1U, 4U, 5U, 12U, 0U, 0U};
    const auto gr_n = codec.encode_record(gr, buf);
    assert(gr_n.has_value() && *gr_n == FORMATS_TABLES_GROWTH_BYTES);
    const auto gr_d = codec.decode_record(FORMATS_TABLES_KIND_LEVEL_GROWTH, std::span(buf).first(*gr_n));
    assert(gr_d.has_value() && gr_d->data.growth.exp == 1500U && gr_d->data.growth.power == 2U &&
           gr_d->data.growth.defense == 1U && gr_d->data.growth.agility == 4U &&
           gr_d->data.growth.intellect == 5U);
    gr.data.growth.power = 16U;
    assert(!codec.encode_record(gr, buf).has_value());
}

void TestExtendedRecordsRoundTrip(const formats::tables::Codec& codec)
{
    std::array<std::uint8_t, kMaxEncodedBytes> buf{};

    auto enemy = codec.make_record(FORMATS_TABLES_KIND_ENEMIES);
    enemy.data.enemy.enemy_id = 42U;
    FillName(enemy.data.enemy.name, "EyeGoo");
    enemy.data.enemy.hp = 640U;
    enemy.data.enemy.ap = 30U;
    enemy.data.enemy.power = 24U;
    enemy.data.enemy.defense = 14U;
    enemy.data.enemy.agility = 12U;
    enemy.data.enemy.intellect = 9U;
    enemy.data.enemy.exp = 110U;
    enemy.data.enemy.zenny = 85U;
    enemy.data.enemy.drop_item_id = 3U;
    enemy.data.enemy.drop_rate = 25U;
    enemy.data.enemy.level = 7U;
    enemy.data.enemy.steal_rate = 10U;
    const auto en_n = codec.encode_record(enemy, buf);
    assert(en_n.has_value() && *en_n == FORMATS_TABLES_ENEMY_BYTES);
    const auto en_d = codec.decode_record(FORMATS_TABLES_KIND_ENEMIES, std::span(buf).first(*en_n));
    assert(en_d.has_value() && en_d->data.enemy.enemy_id == 42U && en_d->data.enemy.hp == 640U);
    buf[0] ^= 0xFFU;
    assert(codec.decode_record(FORMATS_TABLES_KIND_ENEMIES, std::span(buf).first(*en_n)).error().status ==
           ABI_STATUS_CORRUPT_DATA);

    auto enc = codec.make_record(FORMATS_TABLES_KIND_ENCOUNTERS);
    enc.data.encounter.encounter_id = 9U;
    enc.data.encounter.area_id = 14U;
    enc.data.encounter.slot_count = 2U;
    enc.data.encounter.slots[0] = {42U, 10U, 20U};
    enc.data.encounter.slots[1] = {43U, 30U, 40U};
    const auto ec_n = codec.encode_record(enc, buf);
    assert(ec_n.has_value() && *ec_n == FORMATS_TABLES_ENCOUNTER_BYTES);
    const auto ec_d = codec.decode_record(FORMATS_TABLES_KIND_ENCOUNTERS, std::span(buf).first(*ec_n));
    assert(ec_d.has_value() && ec_d->data.encounter.slots[1].enemy_id == 43U);

    auto master = codec.make_record(FORMATS_TABLES_KIND_MASTERS);
    master.data.master.master_id = 1U;
    FillName(master.data.master.name, "Mygas");
    master.data.master.hp_delta = -2;
    master.data.master.intellect_delta = 3;
    master.data.master.skill_count = 2U;
    master.data.master.skills[0] = {2U, 15U};
    master.data.master.skills[1] = {5U, 22U};
    const auto ms_n = codec.encode_record(master, buf);
    assert(ms_n.has_value() && *ms_n == FORMATS_TABLES_MASTER_BYTES);
    const auto ms_d = codec.decode_record(FORMATS_TABLES_KIND_MASTERS, std::span(buf).first(*ms_n));
    assert(ms_d.has_value() && ms_d->data.master.hp_delta == -2 && ms_d->data.master.skills[1].skill_id == 22U);

    auto gene = codec.make_record(FORMATS_TABLES_KIND_DRAGON_GENES);
    gene.data.dragon_gene.gene_id = 7U;
    FillName(gene.data.dragon_gene.name, "Flame");
    gene.data.dragon_gene.element = 1U;
    gene.data.dragon_gene.ap_cost = 6U;
    gene.data.dragon_gene.form_skill_id = 99U;
    const auto dg_n = codec.encode_record(gene, buf);
    assert(dg_n.has_value() && *dg_n == FORMATS_TABLES_DRAGON_GENE_BYTES);
    const auto dg_d = codec.decode_record(FORMATS_TABLES_KIND_DRAGON_GENES, std::span(buf).first(*dg_n));
    assert(dg_d.has_value() && dg_d->data.dragon_gene.form_skill_id == 99U);

    auto actor = codec.make_record(FORMATS_TABLES_KIND_ACTORS);
    actor.data.actor.actor_id = 0U;
    FillName(actor.data.actor.name, "Ryu");
    actor.data.actor.base_hp = 50U;
    actor.data.actor.base_ap = 12U;
    actor.data.actor.starting_level = 1U;
    actor.data.actor.weapon_id = 1U;
    const auto ac_n = codec.encode_record(actor, buf);
    assert(ac_n.has_value() && *ac_n == FORMATS_TABLES_ACTOR_BYTES);
    const auto ac_d = codec.decode_record(FORMATS_TABLES_KIND_ACTORS, std::span(buf).first(*ac_n));
    assert(ac_d.has_value() && ac_d->data.actor.base_hp == 50U && ac_d->data.actor.starting_level == 1U);
    buf[4] = 9U;
    assert(codec.decode_record(FORMATS_TABLES_KIND_ACTORS, std::span(buf).first(*ac_n)).error().status ==
           ABI_STATUS_UNSUPPORTED);
}

void TestDiagnostics()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_TABLES_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::tables::Codec codec(formats_tables_api(), &sink);
    const auto res = codec.get_table_info(FORMATS_TABLES_KIND_COUNT);
    assert(!res.has_value());
    assert(state.reports == 1);
    assert(state.module == formats::tables::kModuleId);
}
} // namespace

int main()
{
    const formats::tables::Codec codec(formats_tables_api());
    assert(codec.valid());
    TestCAbiAndMetadata(codec);
    TestNativeRecordsRoundTrip(codec);
    TestExtendedRecordsRoundTrip(codec);
    TestDiagnostics();
    std::printf("FORMATS_TABLES_TEST_OK kinds=%u\n", static_cast<unsigned>(FORMATS_TABLES_KIND_COUNT));
    return 0;
}
