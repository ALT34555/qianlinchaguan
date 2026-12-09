/* 商队模块内部契约 */
#ifndef QLCG_OPS_CARAVAN_INTERNAL_H
#define QLCG_OPS_CARAVAN_INTERNAL_H

#include "ops_caravan.h"

int64_t qlcg_caravan_journey_minute(const MacroWorld *w);
QlcgLotEntry *qlcg_caravan_local_site(const MacroWorld *w, int cx, int cz);
void qlcg_caravan_strike_site(MacroWorld *w, int faction);
void qlcg_caravan_set_goal(QlcgCaravan *g, int phase, const TerritoryFaction *f, int64_t now);
void qlcg_caravan_return_home(MacroWorld *w, QlcgDollLifeCamp *camp, int64_t now);
void qlcg_caravan_position_party(MacroWorld *w, QlcgDollLifeCamp *camp, int64_t now, bool detailed);
void qlcg_caravan_record_visit(MacroWorld *w, const QlcgDollLifeCamp *camp, int64_t at);

void qlcg_caravan_unpack_carried_flag(MacroWorld *w, QlcgDollLifeCamp *camp);
void qlcg_caravan_cancel_center(MacroWorld *w, QlcgDollLifeCamp *camp);
void qlcg_caravan_pack_site(MacroWorld *w, QlcgDollLifeCamp *camp);
const TerritoryFaction *qlcg_caravan_nearest_host(const MacroWorld *w, const QlcgDollLifeCamp *camp);
bool qlcg_caravan_join_faction(MacroWorld *w, QlcgDollLifeCamp *source);
bool qlcg_caravan_found_faction(MacroWorld *w, QlcgDollLifeCamp *source,
                                QlcgDollLifeResident *leader, float wx, float wz);
bool qlcg_caravan_pitch(MacroWorld *w, QlcgDollLifeCamp *camp, int cx, int cz, float x, float z,
                        int resume, int64_t until, Inventory *bag, InventoryPosition flag);
bool qlcg_caravan_pitch_along_route(MacroWorld *w, QlcgDollLifeCamp *camp, int cx, int cz,
                                    bool destination, int64_t at);
void qlcg_caravan_resume_route(MacroWorld *w, QlcgDollLifeCamp *camp, int64_t now);
bool qlcg_caravan_start_center(MacroWorld *w, QlcgDollLifeCamp *camp, double day);
void qlcg_caravan_arrive(MacroWorld *w, QlcgDollLifeCamp *source, QlcgDollLifeCamp *dest,
                         const int *slots, uint32_t controlled);

int qlcg_caravan_member_count(uint32_t members);
bool qlcg_caravan_flag_position(const Inventory *inv, InventoryPosition *position);
bool qlcg_caravan_grant_flag(Inventory *inv);
QlcgDollLifeResident *qlcg_caravan_elect(QlcgDollLifeCamp *camp, uint32_t members, Inventory *prepared);
void qlcg_caravan_appoint(MacroWorld *w, QlcgDollLifeCamp *camp, QlcgDollLifeResident *best);
int qlcg_caravan_begin_leg(const MacroWorld *w, QlcgCaravan *g);
bool qlcg_caravan_seek_mine(const MacroWorld *w, QlcgCaravan *g, int64_t now);
bool qlcg_caravan_start_visit(const MacroWorld *w, QlcgCaravan *g, bool mine, int64_t now);
bool qlcg_caravan_as_cave_party(MacroWorld *w, QlcgDollLifeCamp *camp, int64_t now, bool detailed, bool storm);
QlcgCaravanDispatch qlcg_caravan_form(MacroWorld *w, int id, uint32_t seed, int tent,
                                      int provisions, bool detailed, int64_t now);

#endif
