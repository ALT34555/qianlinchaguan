#ifndef QLCG_DOLL_CARAVAN_H
#define QLCG_DOLL_CARAVAN_H

#include "doll_life.h"
#include "../world/world_lot.h"
typedef enum {
    CARAVAN_SENT, CARAVAN_AWAY, CARAVAN_TOO_FEW, CARAVAN_NO_ROUTE, CARAVAN_UNAVAILABLE, CARAVAN_NO_FOOD
} QlcgCaravanDispatch;

int qlcg_caravan_default_tent(uint32_t seed);
QlcgCaravanDispatch qlcg_caravan_dispatch(MacroWorld *world,int faction,int tent_style);
QlcgCaravanDispatch qlcg_caravan_dispatch_with_food(MacroWorld *world,int faction,int tent_style,int food);
bool qlcg_caravan_plant_flag(MacroWorld *world,int faction,uint32_t leader_id,Inventory *hand_bag,
                             InventorySlot hand,float wx,float wz,QlcgDollRef *out);
int qlcg_caravan_role(const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *resident);
const char *qlcg_caravan_role_key(int role);
bool qlcg_caravan_camp_pose(const MacroWorld *world,const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *resident,
                            const QlcgDollType *type,double unix_ms,QlcgDollAIResult *pose);
void qlcg_caravans_day(MacroWorld *world,int day,int focus);
void qlcg_caravan_follow(MacroWorld *world,int focus,int cx,int cz,bool here);
void qlcg_caravan_remove(MacroWorld *world,QlcgDollLifeCamp *camp,uint32_t slots,bool broken);
void qlcg_caravan_end_for_takeover(MacroWorld *w,QlcgDollLifeCamp *camp);
void qlcg_caravan_recall(MacroWorld *world,QlcgDollLifeCamp *camp);
bool qlcg_caravan_restore_site(MacroWorld *world,const QlcgDollLifeCamp *camp);
void qlcg_caravan_free_sites(MacroWorld *world);
const QlcgLotEntry *qlcg_temporary_site_at(const MacroWorld *world,int cx,int cz,const MacroWorld **owner);
const QlcgLotEntry *qlcg_caravan_flag_at(const MacroWorld *world,int cx,int cz,const MacroWorld **owner);
bool qlcg_caravan_on_border(const MacroWorld *home,const QlcgLotEntry *site);
bool qlcg_caravan_can_build_center(const MacroWorld *world,const QlcgDollLifeCamp *camp);
bool qlcg_caravan_camp_action(MacroWorld *world,int faction,int cx,int cz,QlcgDollRef leader,bool build);
void qlcg_caravan_centers_advance(MacroWorld *world,double game_day);
const QlcgLot *qlcg_caravan_site(const MacroWorld *world,int cx,int cz);
bool qlcg_camp_footprint(const MacroWorld *w,int cx,int cz,int owner,int tent_style,uint32_t expedition);
bool qlcg_caravan_campsite(const MacroWorld *world,int cx,int cz,int owner,int tent_style);
bool qlcg_caravan_passage(const MacroWorld *world,int cx,int cz,unsigned dir,bool detailed);
float qlcg_caravan_road_speed(const QlcgCaravan *party,int tier);
bool qlcg_caravan_road_route(const MacroWorld *world,QlcgCaravan *party,bool choose_site);
bool qlcg_caravan_surface_route(const MacroWorld *w,QlcgCaravan *party);
void qlcg_caravans_revalidate(MacroWorld *w);
bool qlcg_caravan_route(const MacroWorld *world,QlcgCaravan *party,bool choose_site,bool detailed);
bool qlcg_doll_cave_weather(const MacroWorld *world,int cx,int cz,int64_t minute,float *temperature);
bool qlcg_doll_cave_mine_ready(const MacroWorld *world,const QlcgCaveVisit *visit,CavePoint feet);
int qlcg_doll_cave_mine_element(const MacroWorld *world,const QlcgCaveVisit *visit,CavePoint feet);
bool qlcg_doll_cave_mine_depleted(const MacroWorld *world,const QlcgCaveVisit *visit);

#endif
