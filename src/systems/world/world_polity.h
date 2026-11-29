#ifndef QLCG_WORLD_POLITY_H
#define QLCG_WORLD_POLITY_H
#include "planet_macro.h"
#include "core/binary.h"

typedef enum { POLITY_NEUTRAL, POLITY_AT_WAR, POLITY_ALLIED } QlcgPolityStatus;
typedef enum { POLITY_DECLARE_WAR, POLITY_PEACE, POLITY_FORM_ALLIANCE, POLITY_END_ALLIANCE } QlcgPolityEvent;
typedef enum {
    QLCG_FACTION_POLICY_EXCLUSION=1, QLCG_FACTION_POLICY_PRAYER=2,
    QLCG_FACTION_POLICY_MASK=QLCG_FACTION_POLICY_EXCLUSION|QLCG_FACTION_POLICY_PRAYER
} QlcgFactionPolicy;
typedef enum { QLCG_POLICY_INHERIT, QLCG_POLICY_ON, QLCG_POLICY_OFF } QlcgFactionPolicyMode;

QlcgDollRef qlcg_polity_faction_ref(const MacroWorld *w,const TerritoryFaction *f);
const TerritoryFaction *qlcg_polity_find_faction(const MacroWorld *w,const char *uid);
QlcgPolityStatus qlcg_polity_status(const MacroWorld *w,QlcgDollRef a,QlcgDollRef b);
bool qlcg_polity_friendly(const MacroWorld *w,const MacroWorld *a_home,const TerritoryFaction *a,
                         const MacroWorld *b_home,const TerritoryFaction *b);
bool qlcg_polity_event(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,QlcgPolityEvent event);
void qlcg_polity_forget_faction(MacroWorld *w,const char *uid);
void qlcg_polity_ties_write(QlCodec *io,const MacroWorld *w);
bool qlcg_polity_ties_read(QlCodec *io,MacroWorld *w,const WorldCreatorOptions *opt);

bool qlcg_polity_derive(TerritoryFaction *factions,int count);
bool qlcg_polity_stronger(const MacroWorld *w,int a,int b);
int64_t qlcg_polity_distance(const MacroWorld *w,int a,int b);
bool qlcg_polity_contact(const MacroWorld *w,int a,int b,int64_t distance2);
bool qlcg_polity_density(MacroWorld *w,int layers);
bool qlcg_polity_jurisdictions(MacroWorld *w);
bool qlcg_polity_jurisdictions_with_regions(MacroWorld *w,const struct QlcgCivRegions *regions);
bool qlcg_polity_generate(MacroWorld *w,int layers);
void qlcg_polity_disband(MacroWorld *w,const char *uid);
void qlcg_polity_summary(MacroWorld *w);
const TerritoryFaction *qlcg_polity_at_depth(const MacroWorld *w,const TerritoryFaction *flag,int depth);
const TerritoryFaction *qlcg_polity_root(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_faction_policy_set(MacroWorld *w,TerritoryFaction *f,QlcgFactionPolicy policy,QlcgFactionPolicyMode mode);
uint8_t qlcg_faction_policy_effective(const MacroWorld *w,const TerritoryFaction *f);
#endif
