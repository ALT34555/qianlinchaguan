#ifndef QLCG_EDITOR_BUILDINGS_H
#define QLCG_EDITOR_BUILDINGS_H
#include "systems/world/settlement/world_lot.h"
#include "systems/model/buildings/items/items.h"

enum {
    LOT_EXCHANGE_UNIT_BASE=320, LOT_EXCHANGE_UNIT_STRIDE=64,
    LOT_EXCHANGE_UNIT_END=LOT_EXCHANGE_UNIT_BASE+10*LOT_EXCHANGE_UNIT_STRIDE,
    LOT_EXT_BASE=1000, LOT_CANAL_MANOR_LOW=8192, LOT_CANAL_MANOR_LOW_END=10240,
    LOT_PALACE_UNIT_BASE=10300, LOT_KILN_UNIT_BASE=10700, LOT_KILN_UNIT_STRIDE=64,
    LOT_SITE_BASE=11000, LOT_SYLVAN_UNIT_BASE=11400, LOT_SYLVAN_UNIT_STRIDE=64,
    LOT_SYLVAN_UNIT_END=LOT_SYLVAN_UNIT_BASE+4*LOT_SYLVAN_UNIT_STRIDE,
    LOT_AETHER_UNIT_BASE=LOT_SYLVAN_UNIT_END, LOT_AETHER_UNIT_STRIDE=64,
    LOT_AETHER_UNIT_END=LOT_AETHER_UNIT_BASE+4*LOT_AETHER_UNIT_STRIDE,
    LOT_WATERFRONT_MANOR_BASE=12288, LOT_MANOR_BASE=16384,
    LOT_CANAL_MANOR_HIGH=30720, LOT_PALACE_MANOR_BASE=QLCG_BUILDING_ITEM_FIXED_LIMIT,
    LOT_PALACE_MANOR_END=0xb000, LOT_KILN_MANOR_BASE=LOT_PALACE_MANOR_END, LOT_KILN_MANOR_END=0xc000,
    LOT_SYLVAN_MANOR_BASE=LOT_KILN_MANOR_END, LOT_SYLVAN_MANOR_END=0xd000,
    LOT_AETHER_MANOR_BASE=LOT_SYLVAN_MANOR_END, LOT_AETHER_MANOR_END=0xe000,
    LOT_EXCHANGE_MANOR_BASE=LOT_AETHER_MANOR_END, LOT_EXCHANGE_MANOR_END=0xfe80,
    LOT_UPLAND_UNIT_BASE=0x10000, LOT_UPLAND_UNIT_STRIDE=64,
    LOT_UPLAND_SITE_BASE=LOT_UPLAND_UNIT_BASE+10*LOT_UPLAND_UNIT_STRIDE,
    LOT_UPLAND_MANOR_BASE=LOT_UPLAND_SITE_BASE+64, LOT_UPLAND_MANOR_END=LOT_UPLAND_MANOR_BASE+10*1024,
    LOT_VILLA_UNIT_BASE=LOT_UPLAND_MANOR_END, LOT_VILLA_UNIT_STRIDE=64,
    LOT_VILLA_SITE_BASE=LOT_VILLA_UNIT_BASE+4*LOT_VILLA_UNIT_STRIDE,
    LOT_VILLA_MANOR_BASE=LOT_VILLA_SITE_BASE+64, LOT_VILLA_MANOR_END=LOT_VILLA_MANOR_BASE+4*1024,
    LOT_FUQIN_UNIT_BASE=LOT_VILLA_MANOR_END, LOT_FUQIN_UNIT_STRIDE=64,
    LOT_FUQIN_SITE_BASE=LOT_FUQIN_UNIT_BASE+10*LOT_FUQIN_UNIT_STRIDE,
    LOT_FUQIN_MANOR_BASE=LOT_FUQIN_SITE_BASE+64, LOT_FUQIN_MANOR_END=LOT_FUQIN_MANOR_BASE+10*1024,
    LOT_EARLY_MANOR_BASE=LOT_FUQIN_MANOR_END,
    LOT_EARLY_MANOR_WIDE=LOT_EARLY_MANOR_BASE+14*16*12,
    LOT_EARLY_MANOR_END=LOT_EARLY_MANOR_WIDE+7*16*28
};
static inline bool qlcg_palace_manor_id(int model) {
    return model >= LOT_PALACE_MANOR_BASE && model < LOT_PALACE_MANOR_END;
}
static inline bool qlcg_kiln_manor_id(int model) {
    return model >= LOT_KILN_MANOR_BASE && model < LOT_KILN_MANOR_END;
}
static inline bool qlcg_sylvan_manor_id(int model) {
    return model >= LOT_SYLVAN_MANOR_BASE && model < LOT_SYLVAN_MANOR_END;
}
static inline bool qlcg_aether_manor_id(int model) {
    return model >= LOT_AETHER_MANOR_BASE && model < LOT_AETHER_MANOR_END;
}
static inline bool qlcg_exchange_manor_id(int model) {
    return model >= LOT_EXCHANGE_MANOR_BASE && model < LOT_EXCHANGE_MANOR_END;
}
static inline bool qlcg_upland_model_id(int model) {
    return (unsigned)(model-LOT_UPLAND_UNIT_BASE)<LOT_UPLAND_MANOR_END-LOT_UPLAND_UNIT_BASE;
}
static inline bool qlcg_extended_model_id(int model) {
    return (unsigned)(model-LOT_UPLAND_UNIT_BASE)<LOT_EARLY_MANOR_END-LOT_UPLAND_UNIT_BASE;
}
static inline bool qlcg_high_manor_id(int model) {
    return (model >= LOT_PALACE_MANOR_BASE && model < LOT_EXCHANGE_MANOR_END) ||
        (model >= LOT_UPLAND_MANOR_BASE && model < LOT_UPLAND_MANOR_END) ||
        (model >= LOT_VILLA_MANOR_BASE && model < LOT_VILLA_MANOR_END) ||
        (model >= LOT_FUQIN_MANOR_BASE && model < LOT_EARLY_MANOR_END);
}
static inline bool qlcg_lot_reserved_editor_id(int model) {
    return (model>=LOT_FUQIN_SITE_BASE && model<LOT_FUQIN_MANOR_BASE) ||
        (model>=LOT_VILLA_SITE_BASE && model<LOT_VILLA_MANOR_BASE) ||
        (model>=LOT_UPLAND_SITE_BASE && model<LOT_UPLAND_MANOR_BASE) ||
        (model>=LOT_SITE_BASE && model<LOT_WATERFRONT_MANOR_BASE &&
        (model<LOT_SYLVAN_UNIT_BASE || model>=LOT_AETHER_UNIT_END));
}
static inline bool qlcg_canal_manor_id(int model) {
    return (model >= LOT_CANAL_MANOR_LOW && model < LOT_CANAL_MANOR_LOW_END) ||
        (model >= LOT_CANAL_MANOR_HIGH && model < QLCG_BUILDING_ITEM_BASE);
}
static inline bool qlcg_lot_manor_id(int model) {
    return qlcg_high_manor_id(model) || qlcg_canal_manor_id(model) ||
        (model >= LOT_WATERFRONT_MANOR_BASE && model < LOT_CANAL_MANOR_HIGH);
}
static inline bool qlcg_compound_manor_id(int model) {
    return qlcg_high_manor_id(model) || qlcg_canal_manor_id(model) ||
        (model >= LOT_WATERFRONT_MANOR_BASE && model < LOT_MANOR_BASE);
}
bool qlcg_compound_manor_offset(const QlcgSettlementPart *part,float *x,float *z);
int qlcg_manor_source_model(int model);
int qlcg_lot_manor_grid(int style);
bool qlcg_lot_manor_has_rooms(int style,int rooms);
bool qlcg_lot_style_available(int style,int territory_level);
bool qlcg_manor_preset(QlcgLot *lot,int style,uint32_t seed,int turn,int rooms);
int qlcg_lot_style_count(void);
float qlcg_lot_tent_half(int style);
bool qlcg_lot_tent_for(int style,bool military);
bool qlcg_lot_style_is_altar(int style);
int qlcg_lot_style_find(const char *id);
int qlcg_lot_style_level(int style);
int qlcg_lot_tent_upgrade(int style);
const char *qlcg_lot_style_id(int style);
const char *qlcg_lot_style_name(int style);
int qlcg_lot_style_unit(int style,int ordinal);
int qlcg_lot_default_door(int room);
const QlcgBuildingModel *qlcg_extra_model(int id);
int qlcg_construction_model(int finished);
bool qlcg_extra_load(int id);
bool qlcg_building_item_variant_load(const QlcgBuildingItem *item);
void qlcg_extra_free(void);
bool qlcg_extra_preset(QlcgLot *lot,int style,uint32_t seed,int turn);
#endif
