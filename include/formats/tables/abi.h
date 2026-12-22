#pragma once

/* Game-data tables format leaf ABI. Covers all 11 BoF3 record families:
 * items, weapons, armor, accessories, skills (abilities), shops, enemies,
 * encounters, masters, dragon genes, and actors (plus vital items and native
 * level growth metadata). Boundary records start with abi_header_t; callers
 * own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_TABLES_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_TABLES_MODULE_ID 0x100CU
#define FORMATS_TABLES_PAYLOAD_START_BYTES 0x800U
#define FORMATS_TABLES_NAME_BYTES 12U
#define FORMATS_TABLES_SHOP_SLOTS 11U
#define FORMATS_TABLES_ENCOUNTER_SLOTS 6U
#define FORMATS_TABLES_MASTER_SKILLS 4U
#define FORMATS_TABLES_MAX_GROWTH_NIBBLE 15U
#define FORMATS_TABLES_MAX_LEVEL 99U
#define FORMATS_TABLES_MAX_PERCENT 100U
#define FORMATS_TABLES_EXT_VERSION 1U

/* Native GAME.EMI entry-0 archive offsets, counts, and record byte sizes. */
#define FORMATS_TABLES_ITEMS_OFFSET 0x33964U
#define FORMATS_TABLES_ITEMS_COUNT 92U
#define FORMATS_TABLES_ITEMS_BYTES 0x12U
#define FORMATS_TABLES_VITAL_ITEMS_OFFSET 0x33FDCU
#define FORMATS_TABLES_VITAL_ITEMS_COUNT 16U
#define FORMATS_TABLES_VITAL_ITEMS_BYTES 0x10U
#define FORMATS_TABLES_WEAPONS_OFFSET 0x340DCU
#define FORMATS_TABLES_WEAPONS_COUNT 83U
#define FORMATS_TABLES_WEAPONS_BYTES 0x18U
#define FORMATS_TABLES_ARMOR_OFFSET 0x348A4U
#define FORMATS_TABLES_ARMOR_COUNT 68U
#define FORMATS_TABLES_ARMOR_BYTES 0x16U
#define FORMATS_TABLES_ACCESSORIES_OFFSET 0x34E7CU
#define FORMATS_TABLES_ACCESSORIES_COUNT 52U
#define FORMATS_TABLES_ACCESSORIES_BYTES 0x14U
#define FORMATS_TABLES_SHOPS_OFFSET 0x3528CU
#define FORMATS_TABLES_SHOPS_COUNT 40U
#define FORMATS_TABLES_SHOPS_BYTES 0x17U
#define FORMATS_TABLES_SKILLS_OFFSET 0x3570CU
#define FORMATS_TABLES_SKILLS_COUNT 228U
#define FORMATS_TABLES_SKILLS_BYTES 0x14U
#define FORMATS_TABLES_GROWTH_OFFSET 0x368DCU
#define FORMATS_TABLES_GROWTH_COUNT 693U
#define FORMATS_TABLES_GROWTH_BYTES 0x08U

/* Versioned fixed-width binary codec magics and byte sizes. */
#define FORMATS_TABLES_ENEMY_MAGIC 0x4E453342U
#define FORMATS_TABLES_ENEMY_BYTES 0x34U
#define FORMATS_TABLES_ENCOUNTER_MAGIC 0x43453342U
#define FORMATS_TABLES_ENCOUNTER_BYTES 0x28U
#define FORMATS_TABLES_MASTER_MAGIC 0x534D3342U
#define FORMATS_TABLES_MASTER_BYTES 0x24U
#define FORMATS_TABLES_DRAGON_GENE_MAGIC 0x47443342U
#define FORMATS_TABLES_DRAGON_GENE_BYTES 0x1CU
#define FORMATS_TABLES_ACTOR_MAGIC 0x43413342U
#define FORMATS_TABLES_ACTOR_BYTES 0x28U

#if defined(_WIN32)
#define FORMATS_TABLES_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_TABLES_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_TABLES_PUBLIC
#endif

typedef enum formats_tables_kind
{
    FORMATS_TABLES_KIND_ITEMS = 0,
    FORMATS_TABLES_KIND_WEAPONS = 1,
    FORMATS_TABLES_KIND_ARMOR = 2,
    FORMATS_TABLES_KIND_ACCESSORIES = 3,
    FORMATS_TABLES_KIND_SKILLS = 4,
    FORMATS_TABLES_KIND_SHOPS = 5,
    FORMATS_TABLES_KIND_LEVEL_GROWTH = 6,
    FORMATS_TABLES_KIND_ENEMIES = 7,
    FORMATS_TABLES_KIND_ENCOUNTERS = 8,
    FORMATS_TABLES_KIND_MASTERS = 9,
    FORMATS_TABLES_KIND_DRAGON_GENES = 10,
    FORMATS_TABLES_KIND_ACTORS = 11,
    FORMATS_TABLES_KIND_VITAL_ITEMS = 12,
    FORMATS_TABLES_KIND_COUNT = 13
} formats_tables_kind_t;

typedef struct formats_tables_item { uint8_t name[FORMATS_TABLES_NAME_BYTES]; uint8_t flags; uint8_t reserved; uint16_t price; } formats_tables_item_t;
typedef struct formats_tables_vital_item { uint8_t name[FORMATS_TABLES_NAME_BYTES]; } formats_tables_vital_item_t;
typedef struct formats_tables_weapon { uint8_t name[FORMATS_TABLES_NAME_BYTES]; uint8_t equipability; uint8_t element; uint8_t weight; uint8_t power; uint16_t price; uint16_t reserved; } formats_tables_weapon_t;
typedef struct formats_tables_armor { uint8_t name[FORMATS_TABLES_NAME_BYTES]; uint8_t equipability; uint8_t equip_type; uint8_t weight; uint8_t power; uint16_t price; uint16_t reserved; } formats_tables_armor_t;
typedef struct formats_tables_accessory { uint8_t name[FORMATS_TABLES_NAME_BYTES]; uint8_t equipability; uint8_t weight; uint16_t price; } formats_tables_accessory_t;
typedef struct formats_tables_shop_slot { uint8_t item_type; uint8_t item_index; } formats_tables_shop_slot_t;
typedef struct formats_tables_shop { uint8_t count; uint8_t reserved; formats_tables_shop_slot_t slots[FORMATS_TABLES_SHOP_SLOTS]; } formats_tables_shop_t;
typedef struct formats_tables_skill { uint8_t name[FORMATS_TABLES_NAME_BYTES]; uint8_t flags; uint8_t type; uint8_t cost; uint8_t power; uint8_t element; uint8_t ability_flags; uint16_t reserved; } formats_tables_skill_t;
typedef struct formats_tables_growth { uint16_t exp; uint8_t hp; uint8_t ap; uint8_t power; uint8_t defense; uint8_t agility; uint8_t intellect; uint8_t ability; uint8_t ability_candidate; uint16_t reserved; } formats_tables_growth_t;
typedef struct formats_tables_encounter_slot { uint16_t enemy_id; uint8_t pos_x; uint8_t pos_y; } formats_tables_encounter_slot_t;
typedef struct formats_tables_master_skill { uint8_t levels_required; uint8_t skill_id; } formats_tables_master_skill_t;

typedef struct formats_tables_enemy
{
    uint16_t enemy_id;
    uint8_t name[FORMATS_TABLES_NAME_BYTES];
    uint8_t level;
    uint8_t drop_rate;
    uint32_t hp;
    uint16_t ap, power, defense, agility, intellect, element_flags;
    uint32_t exp, zenny;
    uint16_t drop_item_id, steal_item_id;
    uint8_t steal_rate, flags;
    uint16_t reserved;
} formats_tables_enemy_t;

typedef struct formats_tables_encounter
{
    uint16_t encounter_id, area_id;
    uint8_t bg_id, flags, slot_count, music_id;
    uint16_t escape_rate, reserved;
    formats_tables_encounter_slot_t slots[FORMATS_TABLES_ENCOUNTER_SLOTS];
} formats_tables_encounter_t;

typedef struct formats_tables_master
{
    uint16_t master_id;
    uint8_t name[FORMATS_TABLES_NAME_BYTES];
    int8_t hp_delta, ap_delta, power_delta, defense_delta, agility_delta, intellect_delta;
    uint8_t skill_count, flags;
    formats_tables_master_skill_t skills[FORMATS_TABLES_MASTER_SKILLS];
} formats_tables_master_t;

typedef struct formats_tables_dragon_gene
{
    uint16_t gene_id;
    uint8_t name[FORMATS_TABLES_NAME_BYTES];
    uint8_t element, category, ap_cost, power_bonus, defense_bonus, flags;
    uint16_t form_skill_id;
} formats_tables_dragon_gene_t;

typedef struct formats_tables_actor
{
    uint16_t actor_id;
    uint8_t name[FORMATS_TABLES_NAME_BYTES];
    uint16_t base_hp, base_ap, base_power, base_defense, base_agility, base_intellect;
    uint8_t starting_level, equip_mask;
    uint16_t growth_table_offset, weapon_id, armor_id;
} formats_tables_actor_t;

typedef struct formats_tables_record
{
    abi_header_t header;
    uint32_t kind;
    uint32_t reserved;
    union
    {
        formats_tables_item_t item;
        formats_tables_vital_item_t vital_item;
        formats_tables_weapon_t weapon;
        formats_tables_armor_t armor;
        formats_tables_accessory_t accessory;
        formats_tables_shop_t shop;
        formats_tables_skill_t skill;
        formats_tables_growth_t growth;
        formats_tables_enemy_t enemy;
        formats_tables_encounter_t encounter;
        formats_tables_master_t master;
        formats_tables_dragon_gene_t dragon_gene;
        formats_tables_actor_t actor;
    } data;
} formats_tables_record_t;

typedef struct formats_tables_info_request
{
    abi_header_t header;
    uint32_t kind;
    uint32_t reserved;
} formats_tables_info_request_t;

typedef struct formats_tables_info_result
{
    abi_header_t header;
    uint32_t kind, archive_offset, payload_offset, record_count;
    uint32_t record_bytes, native_game_emi, magic, codec_version;
} formats_tables_info_result_t;

typedef struct formats_tables_validate_request
{
    abi_header_t header;
    const uint8_t* payload;
    size_t payload_size;
    uint32_t kind;
    uint32_t reserved;
} formats_tables_validate_request_t;

typedef struct formats_tables_validate_result
{
    abi_header_t header;
    uint32_t valid, start_offset, required_bytes, record_count;
} formats_tables_validate_result_t;

typedef struct formats_tables_decode_request
{
    abi_header_t header;
    const uint8_t* bytes;
    size_t byte_size;
    uint32_t kind;
    uint32_t reserved;
} formats_tables_decode_request_t;

typedef struct formats_tables_encode_request
{
    abi_header_t header;
    const formats_tables_record_t* record;
    uint8_t* out_bytes;
    size_t out_capacity;
} formats_tables_encode_request_t;

typedef struct formats_tables_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_tables_encode_result_t;

typedef struct formats_tables_api_table
{
    abi_header_t header;
    abi_status_t (*get_table_info)(const formats_tables_info_request_t* request,
                                   formats_tables_info_result_t* result);
    abi_status_t (*validate_payload_table)(const formats_tables_validate_request_t* request,
                                           formats_tables_validate_result_t* result);
    abi_status_t (*decode_record)(const formats_tables_decode_request_t* request,
                                  formats_tables_record_t* result);
    abi_status_t (*encode_record)(const formats_tables_encode_request_t* request,
                                  formats_tables_encode_result_t* result);
} formats_tables_api_t;

FORMATS_TABLES_PUBLIC const formats_tables_api_t* formats_tables_api(void);

#ifdef __cplusplus
}
#endif
