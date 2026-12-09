#include "systems/dolls/doll_life_internal.h"
#include "systems/dolls/doll_family.h"
#include "systems/dolls/doll_ops_hooks.h"
#include "systems/civilization/world_civ_economy.h"
#include "core/math_util.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool copy_name_part(char out[QLCG_DOLL_NAME_BYTES],const char *name) {
    if (!name) return false;
    while (*name) {
        if (isspace((unsigned char)*name)) name++;
        else if (!strncmp(name,"　",3)) name+=3;
        else break;
    }
    size_t length=strlen(name);
    while (length) {
        if (isspace((unsigned char)name[length-1])) length--;
        else if (length>=3 && !memcmp(name+length-3,"　",3)) length-=3;
        else break;
    }
    if (length>=QLCG_DOLL_NAME_BYTES || !qlcg_utf8_valid(name,length)) return false;
    memcpy(out,name,length);
    memset(out+length,0,QLCG_DOLL_NAME_BYTES-length);
    return true;
}

static bool is_leader(const MacroWorld *w,int faction_id,const QlcgDollLifeResident *r) {
    return faction_id>=0 && r->id==w->factions[faction_id].leader_id;
}

static void set_name(MacroWorld *w,int faction_id,QlcgDollLifeResident *r,const char *name) {
    bool leader=is_leader(w,faction_id,r);
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,faction_id);
    if (!*name && (leader || (camp && camp->caravan.leader_id==r->id))) return;
    if (strcmp(r->name,name)) w->doll_importance_revision++;
    if (!r->name[0] && *name && !r->home_bound) r->home_slot=-1;
    if (!*name) r->reputation.fame_xp=r->reputation.infamy_xp=0;
    memcpy(r->name,name,sizeof(r->name));
    if (leader) snprintf(w->factions[faction_id].leader_name,sizeof(r->name),"%s",name);
}

bool qlcg_doll_life_set_name(MacroWorld *w,int faction_id,uint32_t id,const char *name) {
    QlcgDollLifeResident *r=qlcg_doll_member(w,faction_id,id);
    char given[QLCG_DOLL_NAME_BYTES];
    if (!r || !copy_name_part(given,name)) return false;
    set_name(w,faction_id,r,given);
    if (!qlcg_doll_named(r)) {r->home_bound=false;r->home_cx=0;r->home_cz=0;r->home_part=0;}
    qlcg_doll_family_sync(w,r);
    return true;
}

bool qlcg_doll_life_set_identity(MacroWorld *w,int faction_id,uint32_t id,const char *clan_name,const char *name) {
    QlcgDollLifeResident *r=qlcg_doll_member(w,faction_id,id);
    char family[QLCG_DOLL_NAME_BYTES],given[QLCG_DOLL_NAME_BYTES];
    if (!r || !copy_name_part(family,clan_name) || !copy_name_part(given,name)) return false;
    if (strcmp(family,r->clan.name)) {
        if (!*family) r->clan=(QlcgDollClan){0};
        else if (!qlcg_doll_found_clan(w,&r->clan,family)) return false;
    }
    set_name(w,faction_id,r,given);
    if (!qlcg_doll_named(r)) {r->home_bound=false;r->home_cx=0;r->home_cz=0;r->home_part=0;}
    qlcg_doll_family_sync(w,r);
    return true;
}

static bool change_job(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,int role) {
    int job=qlcg_doll_job(role);
    if (!r || r->placed || r->controlled || !qlcg_doll_adult(r)) return false;
    int old=qlcg_doll_job(r->role);
    if (old<0 || !f->occupations[old]) return false;
    f->occupations[old]--;f->occupations[job]++;
    r->role=(uint8_t)role;
    if (r->task==DOLL_LIFE_HARVEST || r->task==DOLL_LIFE_MINISTER) qlcg_life_routine(r);
    camp->revision++;qlcg_civ_population_changed(w,f);
    return true;
}

bool qlcg_doll_assign_job(MacroWorld *w,int faction,uint32_t id,int role) {
    if (!w || qlcg_doll_job(role)<0 || faction<0 || faction>=w->faction_count || !w->factions[faction].is_player) return false;
    TerritoryFaction *f=w->factions+faction;
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    return camp && change_job(w,f,camp,qlcg_life_resident_at(camp,id),role);
}

bool qlcg_doll_appoint_priest(MacroWorld *w,TerritoryFaction *f,double unix_ms) {
    if (f->occupations[DOLL_JOB_PRIEST]) return true;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,f->id,unix_ms);
    if (!camp) return false;
    QlcgDollLifeResident *best=NULL;
    int priority=-1;
    for (uint32_t slots=camp->active_slots&~qlcg_doll_away(camp);slots;slots&=slots-1) { unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || !qlcg_doll_adult(r)) continue;
        int score=2*(r->id!=f->leader_id)+(r->role!=DOLL_ROLE_FORAGER);
        if (score>priority) {best=r;priority=score;}
    }
    return best && change_job(w,f,camp,best,DOLL_ROLE_PRIEST);
}

const QlcgDollType *qlcg_doll_resident_type(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    if (!r) return NULL;
    const QlcgDollOpsHooks *hooks=qlcg_doll_ops_hooks();
    const QlcgDollLifeCamp *camp=f?qlcg_doll_life_camp_at(w,f->id):NULL;
    uint32_t slot=r->slot<QLCG_LIFE_RESIDENTS?1u<<r->slot:0;
    if ((!f && r->placed) || (camp && (camp->army_members&slot))) {
        const QlcgDollType *army=hooks && hooks->army_member_type?
            hooks->army_member_type(w,f?f->id:-1,r):NULL;
        if (army) return army;
    }
    if (camp && (camp->caravan.members&slot)) {
        int role=hooks && hooks->caravan_role?hooks->caravan_role(camp,r):0;
        return qlcg_doll_profession(DOLL_PROFESSION_CARAVAN,qlcg_doll_profession_degree(f),role,9,r->id);
    }
    return qlcg_doll_settlement_type(f,r->role,r->id);
}
