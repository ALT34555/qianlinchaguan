#ifndef QLCG_WORLD_LOT_INTERNAL_H
#define QLCG_WORLD_LOT_INTERNAL_H

#include "world_lot.h"

/* 地块模块内部共用声明 */
bool qlcg_lot_internal_valid_plantings(const QlcgSettlementPart *part);
bool qlcg_lot_internal_mounted_pillar(const QlcgSettlementPart *part);
bool qlcg_lot_internal_derived_wall_corner(int model);
bool qlcg_lot_internal_pillar_slot_taken(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore);
bool qlcg_lot_internal_valid_ground_part(const QlcgSettlementPart *p,const QlcgBuildingItem *item);
bool qlcg_lot_internal_valid(const QlcgLot *lot);
void qlcg_lot_internal_link_predecessors(MacroWorld *w);
QlcgLotEntry *qlcg_lot_internal_find(const MacroWorld *w,int cx,int cz);
void qlcg_lot_internal_rebuild_factions(MacroWorld *w);

#endif
