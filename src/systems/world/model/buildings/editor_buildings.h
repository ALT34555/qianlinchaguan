#ifndef QLCG_EDITOR_BUILDINGS_H
#define QLCG_EDITOR_BUILDINGS_H
#include "../../world_lot.h"
#include "items/items.h"

enum { LOT_EXT_BASE=1000, LOT_SITE_BASE=11000, LOT_MANOR_BASE=16384, LOT_REASSIGNED_TENT_STYLE=38 };
static inline bool qlcg_lot_manor_id(int model) {
    return model >= LOT_MANOR_BASE && model < QLCG_BUILDING_ITEM_BASE;
}
int qlcg_manor_source_model(int model);
int qlcg_lot_manor_grid(int style);
bool qlcg_lot_style_available(int style,int territory_level);
bool qlcg_manor_preset(QlcgLot *lot,int style,uint32_t seed,int turn,int rooms);
int qlcg_lot_style_count(void);
float qlcg_lot_tent_half(int style);
bool qlcg_lot_style_is_altar(int style);
int qlcg_lot_style_find(const char *id);
int qlcg_lot_style_level(int style);
int qlcg_lot_tent_upgrade(int style);
int qlcg_lot_legacy_style(int style);
int qlcg_lot_legacy_model(int model);
const char *qlcg_lot_style_id(int style);
const char *qlcg_lot_style_name(int style);
int qlcg_lot_style_unit(int style,int ordinal);
int qlcg_lot_default_door(int room);
const QlcgBuildingModel *qlcg_extra_model(int id);
int qlcg_construction_model(int finished);
bool qlcg_extra_load(int id);
void qlcg_extra_free(void);
bool qlcg_extra_preset(QlcgLot *lot,int style,uint32_t seed,int turn);
#endif
