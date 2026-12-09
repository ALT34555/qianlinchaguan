#ifndef QLCG_OPS_ARMY_H
#define QLCG_OPS_ARMY_H

#include "systems/dolls/doll_life.h"
#include "systems/civilization/world_polity.h"

typedef enum {
    ARMY_MARCHING, ARMY_CAMPED, ARMY_CONTESTING, ARMY_VICTORIOUS, ARMY_RETURNING, ARMY_DONE
} QlcgArmyPhase;
typedef enum {
    ARMY_SENT, ARMY_INVALID, ARMY_SHORT_ON_PEOPLE, ARMY_SHORT_ON_FOOD, ARMY_NO_ROUTE, ARMY_NO_AUTHORITY
} QlcgArmyDispatch;

typedef struct QlcgArmy {
    struct QlcgArmy *next;
    uint32_t id,leader,members,original_ruler,officers[2];
    int faction,cx,cz,target_x,target_z,next_x,next_z;
    int food,fed_day;
    int64_t next_minute,leg_start;
    char owner[17],host[17];
    uint8_t phase,tent,steps,retries,profession_degree;
    bool charter,center,moving,returning,exile;
} QlcgArmy;

bool qlcg_army_target(const MacroWorld *w,int faction,int cx,int cz,bool center);
QlcgArmyDispatch qlcg_army_send(MacroWorld *w,int faction,int x,int z,bool center,int tent,int food,bool charter);
QlcgArmyDispatch qlcg_army_dispatch(MacroWorld *w,QlcgDollRef actor,int x,int z,bool center,int tent,int food,bool charter);
bool qlcg_army_camp_action(MacroWorld *w,uint32_t expedition,QlcgDollRef actor,bool pack);
const QlcgArmy *qlcg_army_for_leader(const MacroWorld *w,QlcgDollRef actor);
const QlcgDollType *qlcg_army_member_type(const MacroWorld *w,int faction,const QlcgDollLifeResident *resident);
bool qlcg_army_action(MacroWorld *w,QlcgDollRef actor,bool found);
bool qlcg_army_can_found(MacroWorld *w,const QlcgArmy *army);
int qlcg_army_execution_chance(unsigned mind,unsigned lead,QlcgPolityStatus broken,
                               int breach_side,int friction,int days);
bool qlcg_army_resolve_victory(MacroWorld *w,QlcgArmy *army,bool found,int64_t minute);
void qlcg_armies_revalidate(MacroWorld *w);
void qlcg_armies_day(MacroWorld *w,int day);
void qlcg_army_end_exile(MacroWorld *w,uint32_t resident);
void qlcg_armies_remove_members(MacroWorld *w,int faction,uint32_t removed);
void qlcg_armies_clock(MacroWorld *w,double unix_ms,bool flush);
void qlcg_armies_free(MacroWorld *w);
bool qlcg_armies_restore(MacroWorld *w);
bool qlcg_armies_write(FILE *file,const MacroWorld *w);
bool qlcg_armies_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt,
                      const char owners[MAX_FACTIONS][17]);
bool qlcg_army_restore_camp(MacroWorld *w,const QlcgArmy *army);
void qlcg_army_remove_camp(MacroWorld *w,uint32_t id);
void qlcg_army_return(MacroWorld *w,QlcgArmy *army,int64_t minute);
void qlcg_army_finish(MacroWorld *w,QlcgArmy *army,int recipient);
QlcgArmy *qlcg_army_prepare_exile(MacroWorld *w,const TerritoryFaction *target,uint32_t id,int x,int z);
void qlcg_army_publish_exile(MacroWorld *w,QlcgArmy *exile);
void qlcg_army_stop_faction(MacroWorld *w,int faction,int recipient);
bool qlcg_army_travelling_independent(const MacroWorld *w,uint32_t resident);
void qlcg_armies_move_clock(MacroWorld *w,int64_t minute);

#endif
