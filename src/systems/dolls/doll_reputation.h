#ifndef QLCG_DOLL_REPUTATION_H
#define QLCG_DOLL_REPUTATION_H

#include "../world/planet_macro.h"
#include <stdio.h>

enum { DOLL_REPUTATION_PUBLIC = 7, DOLL_REPUTATION_MAX_XP = 250 };

typedef struct {
    uint32_t fame_xp, infamy_xp;
    uint64_t serial;
    int32_t attempt_day, deed_day;
    bool attempted, engaged;
} QlcgDollReputation;

typedef struct {
    uint8_t influence, fame, infamy;
} QlcgDollLevels;

typedef enum { DOLL_SHARE_FOOD, DOLL_STEAL_FOOD, DOLL_AID_PERSON, DOLL_PROVOKE, DOLL_DEED_COUNT } QlcgDollDeed;

struct QlcgDollLifeResident;

QlcgDollLevels qlcg_doll_levels(const struct QlcgDollLifeResident *r);
bool qlcg_doll_reputation_visible(QlcgDollRef observer,QlcgDollRef target,
    const struct QlcgDollLifeResident *r,bool leisure);
bool qlcg_doll_reputation_active(const struct QlcgDollLifeResident *r,int32_t day);
bool qlcg_doll_reputation_at_war(const MacroWorld *root,const MacroWorld *a_home,int a_faction,
    const MacroWorld *b_home,int b_faction);
bool qlcg_doll_reputation_award(MacroWorld *home,int faction,struct QlcgDollLifeResident *r,
    MacroWorld *target_home,struct QlcgDollLifeResident *target,QlcgDollDeed deed,int64_t minute);
void qlcg_doll_reputation_attack(MacroWorld *home,int faction,struct QlcgDollLifeResident *r,
    MacroWorld *target_home,int target_faction,struct QlcgDollLifeResident *target,int64_t minute);
void qlcg_doll_reputation_free(MacroWorld *world);
bool qlcg_doll_reputation_write(FILE *file,const MacroWorld *world,const uint32_t *retained);
bool qlcg_doll_reputation_read(FILE *file,long limit,MacroWorld *stage,const uint32_t *retained,bool materialized);

#endif
