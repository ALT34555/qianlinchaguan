#ifndef QLCG_DOLL_SOCIAL_H
#define QLCG_DOLL_SOCIAL_H

#include "doll_life.h"

enum { DOLL_SOCIAL_HUNGRY = 400 };

Inventory *qlcg_doll_social_inventory(MacroWorld *home,QlcgDollLifeResident *r);
unsigned qlcg_doll_food_supplies(const Inventory *inv,InventoryPosition *first);
bool qlcg_doll_social_take_turn(QlcgDollLifeResident *r,int32_t day);
int qlcg_doll_social_score(QlcgDollDeed deed,const QlcgDollLifeResident *actor,
    const QlcgDollLifeResident *target,QlcgDollLevels known);
void qlcg_doll_social_step(MacroWorld *place,MacroWorld *home,int faction,QlcgDollLifeResident *r,
    const QlcgDollRef *nearby,size_t count,int64_t minute,double deadline);
int qlcg_doll_apply_strike(MacroWorld *actor_home,int faction,QlcgDollLifeResident *actor,
    MacroWorld *home,int target_faction,QlcgDollLifeResident *target,QlcgDollHitPart part,InventoryItem weapon,
    int power,uint32_t roll,int64_t minute);

#endif
