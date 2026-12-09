#ifndef QLCG_WORLD_CIV_WAREHOUSE_H
#define QLCG_WORLD_CIV_WAREHOUSE_H
#include "systems/world/planet_macro.h"

enum { QLCG_WAREHOUSE_STACK_MAX = 100000000u };

typedef struct {
    char id[INV_ID_BYTES];
    uint32_t count;
    uint32_t player_count;
    uint16_t wear;
    uint16_t flags;
} QlcgWarehouseEntry;

typedef enum {
    CIV_DEFICIT_NONE = 0,
    CIV_DEFICIT_RATION,
    CIV_DEFICIT_EXPAND,
    CIV_DEFICIT_UPGRADE
} QlcgCivDeficitKind;

typedef struct {
    bool pending;
    QlcgCivDeficitKind kind;
    int need_food;
    int need_materials;
    int need_energy;
    int day;
    int declined_day;
} QlcgCivDeficitPrompt;

typedef enum {
    CIV_ATTN_ACTIVE = 0,
    CIV_ATTN_CONCERNED = 1,
    CIV_ATTN_DISTANT = 2
} QlcgFactionAttention;

void qlcg_world_set_active_host(MacroWorld *root, QlcgDollRef host);
bool qlcg_civ_player_is_leader(const MacroWorld *w, const TerritoryFaction *f);
const QlcgWarehouseEntry *qlcg_civ_warehouse_entries(const MacroWorld *w, const TerritoryFaction *f, size_t *count);
uint32_t qlcg_civ_warehouse_count(const MacroWorld *w, const TerritoryFaction *f, const char *id, uint16_t wear, uint32_t *player_out);
bool qlcg_civ_warehouse_add_id(MacroWorld *w, const TerritoryFaction *f, const char *id, uint32_t count, uint16_t wear, bool from_player);
bool qlcg_civ_warehouse_add(MacroWorld *w, const TerritoryFaction *f, InventoryItem item, uint32_t count, uint16_t wear, bool from_player);
unsigned qlcg_civ_warehouse_deposit_slot(MacroWorld *w, const TerritoryFaction *f, Inventory *inv, InventoryPosition position, unsigned max_count, bool from_player);
unsigned qlcg_civ_warehouse_withdraw(MacroWorld *w, const TerritoryFaction *f, Inventory *inv, const char *id, uint16_t wear, unsigned max_count, bool as_leader);
bool qlcg_civ_warehouse_convert_entry(MacroWorld *w, const TerritoryFaction *f, const char *id, uint16_t wear, uint32_t count, bool as_leader);
bool qlcg_civ_warehouse_can_cover(const MacroWorld *w, const TerritoryFaction *f, int need_food, int need_materials, int need_energy, bool allow_player);
bool qlcg_civ_warehouse_convert_deficit(MacroWorld *w, const TerritoryFaction *f, int need_food, int need_materials, int need_energy, bool allow_player);
bool qlcg_civ_leader_logistics(MacroWorld *w, const TerritoryFaction *f, int daily_food, int daily_energy);
bool qlcg_civ_warehouse_reclaim_inventory(MacroWorld *w, const TerritoryFaction *f, Inventory *inv);
bool qlcg_civ_request_deficit(MacroWorld *w, const TerritoryFaction *f, QlcgCivDeficitKind kind, int need_food, int need_materials, int need_energy, int day);
bool qlcg_civ_deficit_pending(const MacroWorld *w, const TerritoryFaction *f, QlcgCivDeficitPrompt *out);
bool qlcg_civ_confirm_deficit(MacroWorld *w, TerritoryFaction *f, bool accept);
void qlcg_civ_touch_faction(MacroWorld *w, const TerritoryFaction *f);
QlcgFactionAttention qlcg_civ_faction_attention(const MacroWorld *w, const TerritoryFaction *f, int player_cx, int player_cz, bool same_plane);
bool qlcg_civ_expand_shortfall(const MacroWorld *w, const TerritoryFaction *f, int *need_food, int *need_materials);
bool qlcg_civ_upgrade_shortfall(const MacroWorld *w, const TerritoryFaction *f, int *need_food, int *need_materials);

typedef struct QlcgCivAnnexLedger QlcgCivAnnexLedger;
QlcgCivAnnexLedger *qlcg_civ_annex_prepare(const MacroWorld *w, const TerritoryFaction *target, const bool *annex_flags, int64_t extra_food);
void qlcg_civ_annex_commit(MacroWorld *w, const TerritoryFaction *target, QlcgCivAnnexLedger *staged);
void qlcg_civ_annex_abort(QlcgCivAnnexLedger *staged);

#endif
