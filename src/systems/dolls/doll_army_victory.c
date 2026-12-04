#include "doll_army.h"
#include "doll_caravan.h"
#include "doll_population.h"
#include "systems/world/faction_naming.h"
#include "systems/world/world_chronicle.h"
#include "systems/world/world_claims.h"
#include "systems/world/world_civ_internal.h"
#include "systems/world/world_town.h"
#include "systems/world/world_governance.h"
#include "systems/world/world_infinite.h"
#include "systems/world/world_lot.h"
#include "systems/world/world_road_internal.h"
#include "systems/world/world_water_claims.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const TerritoryFaction *original_owner(const MacroWorld *w,const QlcgArmy *army) {
    return qlcg_polity_find_faction(w,army->owner);
}

int qlcg_army_execution_chance(unsigned mind,unsigned lead,QlcgPolityStatus broken,
                               int breach_side,int friction,int days) {
    int fault=broken==POLITY_ALLIED?12:broken==POLITY_FRIENDLY?8:0;
    if (breach_side==1) fault=-fault;
    else if (breach_side!=2) fault=0;
    int history=qlcg_clampi(friction,0,9)+qlcg_clampi(days,0,126)/14;
    return qlcg_clampi(50+3*(qlcg_clampi((int)lead,0,9)-qlcg_clampi((int)mind,0,9))+fault+
                       qlcg_clampi(history,0,9),0,100);
}

static bool execution(MacroWorld *w,const QlcgArmy *army,const TerritoryFaction *defender,
                      const QlcgDollLifeResident *winner,uint32_t original_ruler,int day) {
    const TerritoryFaction *sender=w->factions+army->faction;
    QlcgPolityRelation relation=qlcg_polity_relation(w,sender,w,defender);
    QlcgDollRef a=qlcg_polity_faction_ref(w,sender),b=qlcg_polity_faction_ref(w,defender);
    int friction=qlcg_governance_friction(w,sender,b,day);
    int reverse=qlcg_governance_friction(w,defender,a,day);
    uint8_t axes[DOLL_TEMPORAL_COUNT]={0};
    qlcg_doll_temporal_unpack(qlcg_doll_resident_personality(winner).temporal,axes);
    const int64_t days=relation.changed!=INT32_MIN?(int64_t)day-relation.changed:0;
    int chance=qlcg_army_execution_chance(axes[2],axes[7],relation.broken,relation.breach_side,
                                         friction>reverse?friction:reverse,days>126?126:days<0?0:(int)days);
    uint32_t draw=qlcg_hash_u32(w->opt.world_seed^w->opt.seed^
        qlcg_hash_u32(army->id)^qlcg_hash_u32(winner->id)^
        qlcg_hash_u32(original_ruler)^qlcg_hash_str(defender->uid));
    return (int)(draw%100)<chance;
}

static void player_polity(MacroWorld *w,int faction) {
    size_t count=w->planes?w->planes->count:1;
    for (size_t i=0;i<count;i++) {
        MacroWorld *plane=w->planes?w->planes->items[i]:w;
        for (int f=0;f<plane->faction_count;f++) {
            bool marked=plane==w && f==faction;
            if (plane->factions[f].is_player!=marked) {
                plane->factions[f].is_player=marked;
                plane->territory_revision++;
            }
        }
    }
}

static void publish_tree(MacroWorld *w,bool repartition) {
    qlcg_polity_derive(w->factions,w->faction_count);
    qlcg_polity_summary(w);
    qlcg_governance_refresh(w);
    free(w->creator_links);w->creator_links=NULL;
    if (repartition && w->jurisdiction) qlcg_polity_jurisdictions(w);
    w->territory_revision++;
    qlcg_civ_economy_invalidate_farms(w,true);
    qlcg_armies_revalidate(w);
}

static int free_faction(const MacroWorld *w) {
    for (int id=0;id<w->faction_count;id++) if (!w->factions[id].active) return id;
    return w->faction_count<MAX_FACTIONS?w->faction_count:-1;
}

bool qlcg_army_can_found(MacroWorld *w,const QlcgArmy *army) {
    if (!army->charter || !army->leader || army->exile || army->phase!=ARMY_VICTORIOUS ||
        army->cx!=army->target_x || army->cz!=army->target_z) return false;
    if (army->center) return original_owner(w,army)!=NULL;
    const TerritoryFaction *origin=w->factions+army->faction;
    return w->opt.flag_independence && free_faction(w)>=0 && qlcg_community_center_build_cost()>0 &&
        qlcg_civ_materials(w,origin)>=qlcg_community_center_build_cost() &&
        qlcg_army_can_build_community_center(w,army->cx,army->cz);
}

typedef struct {
    QlcgDollLifeResident **items;
    size_t used,count;
} ResidentStorage;

static bool reserve_people(ResidentStorage *space,size_t count) {
    space->items=count?calloc(count,sizeof(*space->items)):NULL;
    if (!space->items) return count==0;
    while (space->count<count) {
        QlcgDollLifeResident *r=malloc(sizeof(*r));
        if (!r) return false;
        space->items[space->count++]=r;
    }
    return true;
}

static void release_people(ResidentStorage *space) {
    for (size_t i=space->used;i<space->count;i++) free(space->items[i]);
    free(space->items);
}

static QlcgDollLifeResident *move_person(MacroWorld *w,int from,int slot,int to,ResidentStorage *space,bool outside) {
    QlcgDollLifeResident *reserve=space->used<space->count?space->items[space->used]:NULL;
    QlcgDollLifeResident *r=qlcg_doll_transfer_resident(w,from,slot,to,reserve,outside);
    if (r && r==reserve) space->used++;
    return r;
}

static void name_faction_leader(TerritoryFaction *f,const QlcgDollLifeResident *r) {
    f->leader_id=r->id;
    snprintf(f->leader_name,sizeof(f->leader_name),"%s",r->name);
}

static void move_expedition(MacroWorld *w,QlcgArmy *army,int to,uint32_t roster,ResidentStorage *space) {
    QlcgDollLifeCamp *source=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,army->faction);
    TerritoryFaction *dest=w->factions+to;
    QlcgDollLifeResident *leader=qlcg_doll_member(w,army->faction,army->leader);
    int first=leader?leader->slot:-1;
    qlcg_army_finish(w,army,to);
    if (first>=0 && (roster&(1u<<first))) {
        QlcgDollLifeResident *r=move_person(w,army->faction,first,to,space,false);
        if (r) {
            name_faction_leader(dest,r);
            if (r->controlled) player_polity(w,to);
        }
        roster&=~(1u<<first);
    }
    for (int i=0;source && i<QLCG_LIFE_RESIDENTS;i++) if (roster&source->active_slots&(1u<<i))
        move_person(w,army->faction,i,to,space,false);
}

static bool found_center(MacroWorld *w,QlcgArmy *army,QlcgDollLifeResident *leader,int64_t at) {
    int id=free_faction(w),x=army->cx,z=army->cz;
    if (id<0) return false;
    float wx=(x+.5f)*CHUNK_SIZE,wz=(z+.5f)*CHUNK_SIZE;
    int cell=qlcg_world_cell_at_wxz(w,wx,wz);
    if (!w->chunk_type || (unsigned)cell>=(unsigned)w->cell_count) return false;
    int day=qlcg_doll_game_day(at);
    const TerritoryFaction *sender=w->factions+army->faction;
    TerritoryFaction f={.id=id,.active=true,.cx=x,.cz=z,.wx=wx,.wz=wz,.flag_cell=cell,
                        .doll_birth_day=w->life_days};
    char salt[48];
    snprintf(salt,sizeof(salt),"charter-%s-%08x",sender->uid,(unsigned)army->id);
    qlcg_faction_init_identity(&f,w->opt.seed,salt,NULL);
    f.era=sender->era;f.culture_id=sender->culture_id;
    f.governance.founded_by_caravan=true;
    WorldCreatorOptions naming=w->opt;
    if (sender->culture[0]) memcpy(naming.culture,sender->culture,sizeof(naming.culture));
    qlcg_faction_generate_name(&f,w->chunk_type[cell],&naming);
    memset(f.occupations,0,sizeof(f.occupations));
    name_faction_leader(&f,leader);

    TerritoryFaction prior=w->factions[id];
    int previous_count=w->faction_count;
    w->factions[id]=f;
    if (id==previous_count) w->faction_count++;
    QlcgDollLifeCamp *settlement=qlcg_doll_roster(w,id,at*60000.);
    int owner=qlcg_district_owner(w,x,z);
    if (!settlement || settlement->active_slots || !qlcg_army_start_community_center(w,sender->id,id,x,z,owner,at/1440.)) {
        if (settlement) qlcg_doll_life_drop_camp(w,id);
        w->factions[id]=prior;w->faction_count=previous_count;
        return false;
    }
    qlcg_civ_economy_found(w,w->factions+id,day,0,0);
    move_expedition(w,army,id,army->members,&(ResidentStorage){0});
    publish_tree(w,false);
    return true;
}

static bool rekey_center(MacroWorld *w,QlcgArmy *army,TerritoryFaction *defender,
                         QlcgDollLifeResident *leader,int64_t at) {
    int day=qlcg_doll_game_day(at);
    if (!qlcg_chronicle_reserve(w,2)) return false;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,defender->id,at*60000.);
    if (!camp) return false;

    TerritoryFaction old=*defender,identity={.id=defender->id,.cx=defender->cx,.cz=defender->cz};
    char salt[48];
    snprintf(salt,sizeof(salt),"takeover-%s-%08x",old.uid,(unsigned)army->id);
    qlcg_faction_init_identity(&identity,w->opt.seed,salt,NULL);
    if (qlcg_polity_find_faction(w,identity.uid)) return false;
    const TerritoryFaction *former_parent=qlcg_polity_find_faction(w,old.parent_uid);
    uint32_t original=army->original_ruler?army->original_ruler:old.leader_id;
    QlcgDollLifeResident *former=qlcg_doll_member(w,old.id,original);
    bool dead=former && former->durability>0 && execution(w,army,defender,leader,original,day);
    QlcgArmy *exile=NULL;
    ResidentStorage storage={0};
    if (!reserve_people(&storage,QLCG_LIFE_RESIDENTS+1)) {
        release_people(&storage);return false;
    }
    if (former && former->durability>0 && !dead) {
        int x=former->placed?(int)floorf(former->wx/CHUNK_SIZE):old.cx;
        int z=former->placed?(int)floorf(former->wz/CHUNK_SIZE):old.cz;
        if (!qlcg_claims_canonical(w,&x,z)) {x=old.cx;z=old.cz;}
        exile=qlcg_army_prepare_exile(w,former_parent,former->id,x,z);
        if (!exile) {release_people(&storage);return false;}
    }
    uint16_t inherited_regime=qlcg_governance_regime_id(w,defender);
    uint8_t inherited_level=(uint8_t)qlcg_governance_unlocked(w,defender);
    if (former) {
        const int slot=former->slot;
        qlcg_caravan_remove(w,camp,1u<<slot,false);
        qlcg_armies_remove_members(w,old.id,1u<<slot);
        if (dead || former->durability<=0) {
            former->durability=0;
            if (former->controlled && w->opt.play_mode==PLAY_MODE_SURVIVAL) defender->rebuilding_host=true;
            qlcg_doll_retire_slot(w,defender,camp,slot);
        } else if (!move_person(w,old.id,slot,-1,&storage,true)) {
            free(exile);release_people(&storage);return false;
        } else {
            qlcg_army_publish_exile(w,exile);
        }
    }

    CivHousehold *ledger=qlcg_civ_household_mut(w,defender);
    qlcg_polity_forget_faction(w,old.uid);
    qlcg_governance_forget(w,old.uid);
    memcpy(defender->uid,identity.uid,sizeof(defender->uid));
    defender->parent_uid[0]=0;
    defender->governance=(QlcgGovernanceProfile){0};
    defender->policies_declared=defender->policies_enabled=0;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active && !strcmp(w->factions[i].parent_uid,old.uid))
        memcpy(w->factions[i].parent_uid,defender->uid,sizeof(defender->uid));
    if (ledger) memcpy(ledger->uid,defender->uid,sizeof(ledger->uid));
    qlcg_doll_rekey_camp(w,defender->id,camp,old.uid);
    qlcg_governance_init(w,defender);
    defender->governance.regime=(uint8_t)inherited_regime;
    defender->governance.unlocked=inherited_level;

    uint32_t used=camp->active_slots|camp->reclaim_slots;
    if (used==UINT32_MAX) {
        for (int i=QLCG_LIFE_RESIDENTS-1;i>=0;i--) if (camp->active_slots&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (r->controlled || (qlcg_doll_away(camp)&(1u<<i))) continue;
            QlcgDollLifeResident *relocated=move_person(w,defender->id,i,-1,&storage,true);
            if (relocated) memcpy(relocated->affiliation,defender->uid,sizeof(relocated->affiliation));
            break;
        }
    }
    move_expedition(w,army,defender->id,army->members,&storage);
    qlcg_chronicle_diplomacy(w,day,POLITY_INDEPENDENCE,w,defender,w,&old);
    publish_tree(w,false);
    release_people(&storage);
    return true;
}

typedef struct {
    int parent[MAX_FACTIONS];
    bool annex[MAX_FACTIONS];
} SettlementTreaty;

static int parent_depth(const SettlementTreaty *treaty,int id) {
    int depth=0;
    for (;id>=0 && depth<=MAX_FACTIONS;id=treaty->parent[id]) depth++;
    return depth;
}

static bool branch_fits(const MacroWorld *w,const SettlementTreaty *treaty,int id) {
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active && !treaty->annex[i]) {
        int depth=0;
        bool in_branch=false;
        for (int j=i;j>=0 && depth<=MAX_FACTIONS;j=treaty->parent[j]) {
            if (j==id) in_branch=true;
            depth++;
        }
        if (in_branch && depth>QLCG_POLITY_DEPTH_MAX) return false;
    }
    return true;
}

static void treaty_branch(const MacroWorld *w,SettlementTreaty *treaty,int winner,int branch) {
    if (branch_fits(w,treaty,branch)) return;
    treaty->annex[branch]=true;
    treaty->parent[branch]=-1;
    for (int i=0;i<w->faction_count;i++) if (treaty->parent[i]==branch) {
        treaty->parent[i]=winner;
        treaty_branch(w,treaty,winner,i);
    }
}

static bool prepare_treaty(const MacroWorld *w,SettlementTreaty *treaty,int winner,int loser) {
    for (int i=0;i<w->faction_count;i++) treaty->parent[i]=w->factions[i].active && w->factions[i].depth?
        w->factions[i].polity_parent:-1;
    if (qlcg_polity_descendant(w,w->factions+winner,w->factions+loser))
        treaty->parent[winner]=treaty->parent[loser];
    treaty->parent[loser]=winner;
    if (parent_depth(treaty,winner)>QLCG_POLITY_DEPTH_MAX) return false;
    treaty_branch(w,treaty,winner,loser);
    return true;
}

static void annex_people(MacroWorld *w,int from,int to,int64_t at,ResidentStorage *space) {
    TerritoryFaction *source=w->factions+from;
    QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,from);
    if (!camp) return;
    qlcg_army_stop_faction(w,from,to);
    qlcg_caravan_end_for_takeover(w,camp);
    camp->reclaim_slots=0;
    while (true) {
        if (camp->bucket_count) qlcg_doll_buckets_expand(w,source,camp,at);
        if (!camp->active_slots && source->additional_residents) {
            const QlcgTownResident *last=source->residents+source->additional_residents-1;
            if (!qlcg_doll_life_ensure_resident(w,source,last->id,at*60000.)) break;
        }
        if (!camp->active_slots) break;
        uint32_t before=camp->active_slots;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i))
            move_person(w,from,i,to,space,camp->residents[i].placed);
        if (before==camp->active_slots) break;
    }
    for (QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
        if (!strcmp(r->affiliation,source->uid)) memcpy(r->affiliation,w->factions[to].uid,sizeof(r->affiliation));
}

static bool accept_surrender(MacroWorld *w,QlcgArmy *army,TerritoryFaction *defender,int64_t at) {
    SettlementTreaty changes={0};
    int winner=army->faction,loser=defender->id,day=qlcg_doll_game_day(at);
    TerritoryFaction *sending=w->factions+winner;
    if (!prepare_treaty(w,&changes,winner,loser) || !qlcg_chronicle_reserve(w,(size_t)w->faction_count+2)) return false;
    ResidentStorage residents={0};
    CivHousehold *ledger=qlcg_civ_household_mut(w,sending),joined={0};
    size_t people=0;
    bool annex=false;
    for (int i=0;i<w->faction_count;i++) if (changes.annex[i]) {
        annex=true;
        TerritoryFaction *f=w->factions+i;
        QlcgDollLifeCamp *camp=qlcg_doll_roster(w,i,at*60000.);
        if (!camp) return false;
        people+=(size_t)qlcg_civ_npc_count(w,f)+QLCG_LIFE_RESIDENTS;
    }
    if (annex) {
        if (!ledger || !qlcg_civ_clone_ledger(&joined,ledger) || !reserve_people(&residents,people)) goto fail;
        if (w->jurisdiction && !w->annex_owners) {
            w->annex_owners=calloc((size_t)w->cell_count,sizeof(*w->annex_owners));
            if (!w->annex_owners) goto fail;
        }
        for (int i=0;i<w->faction_count;i++) if (changes.annex[i]) {
            CivHousehold *stores=qlcg_civ_household_mut(w,w->factions+i);
            const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
            if ((stores && !qlcg_civ_merge_ledger(&joined,stores)) ||
                (camp && !qlcg_civ_merge_detached_stores(&joined,camp))) goto fail;
        }
        int64_t field_rations=0;
        for (const QlcgArmy *a=w->armies;a;a=a->next)
            if (a->faction>=0 && changes.annex[a->faction]) field_rations+=a->food;
        if (field_rations>QLCG_CIV_RESOURCE_MAX-joined.food) goto fail;
    }

    if (!changes.annex[loser]) {
        if (!qlcg_polity_event_at(w,qlcg_polity_faction_ref(w,sending),
                qlcg_polity_faction_ref(w,defender),POLITY_PEACE,day)) goto fail;
        qlcg_chronicle_diplomacy(w,day,POLITY_SUBJUGATION,w,sending,w,defender);
    }
    qlcg_army_return(w,army,at);
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active && !changes.annex[i]) {
        int p=changes.parent[i];
        if (p<0) w->factions[i].parent_uid[0]=0;
        else memcpy(w->factions[i].parent_uid,w->factions[p].uid,sizeof(w->factions[p].uid));
    }
    if (annex) {
        free(ledger->stock);free(ledger->warehouse);
        *ledger=joined;
        for (int cell=0;w->annex_owners && w->jurisdiction && cell<w->cell_count;cell++) {
            int old=w->jurisdiction[cell];
            if (old>=0 && changes.annex[old]) w->annex_owners[cell]=(uint16_t)(winner+1);
        }
        for (int i=0;i<w->faction_count;i++) if (changes.annex[i]) {
            TerritoryFaction *f=w->factions+i;
            annex_people(w,i,winner,at,&residents);
            for (const QlcgChunkClaim *c=qlcg_claims_first(w,i);c;c=qlcg_claims_first(w,i))
                qlcg_claims_transfer(w,c->cx,c->cz,i,winner,QLCG_TERRITORY_CHUNK);
            if (w->roads) for (int edge=0;edge<w->roads->edges_used;edge++)
                if (w->roads->edges[edge].faction==i) w->roads->edges[edge].faction=(int16_t)winner;
            qlcg_water_transfer_faction(w,i,winner);
            qlcg_chronicle_diplomacy(w,day,POLITY_ANNEXATION,w,sending,w,f);
            qlcg_doll_life_drop_camp(w,i);
            CivHousehold *stores=qlcg_civ_household_mut(w,f);
            if (stores) {
                free(stores->stock);free(stores->warehouse);
                *stores=(CivHousehold){0};
            }
            qlcg_polity_forget_faction(w,f->uid);
            qlcg_governance_forget(w,f->uid);
            f->active=false;
            qlcg_claims_refresh_center_cell(w,f->flag_cell);
        }
    }
    release_people(&residents);
    publish_tree(w,annex);
    return true;

fail:
    free(joined.stock);free(joined.warehouse);
    release_people(&residents);
    return false;
}

bool qlcg_army_resolve_victory(MacroWorld *w,QlcgArmy *army,bool found,int64_t minute) {
    if (!w || !army || army->exile || army->phase!=ARMY_VICTORIOUS ||
        (unsigned)army->faction>=(unsigned)w->faction_count ||
        !w->factions[army->faction].active) return false;
    TerritoryFaction *owner=(TerritoryFaction *)original_owner(w,army);
    TerritoryFaction *sender=w->factions+army->faction;
    if (army->center && !owner) return false;
    if (found) {
        QlcgDollLifeResident *r=qlcg_doll_member(w,army->faction,army->leader);
        if (!r || !qlcg_army_can_found(w,army)) return false;
        return army->center?rekey_center(w,army,owner,r,minute):found_center(w,army,r,minute);
    }
    if (army->center) return accept_surrender(w,army,owner,minute);
    if (!qlcg_chronicle_reserve(w,1) || !qlcg_claims_transfer(w,army->target_x,army->target_z,
        owner?owner->id:-1,sender->id,QLCG_TERRITORY_CHUNK)) return false;
    qlcg_chronicle_diplomacy(w,qlcg_doll_game_day(minute),POLITY_OCCUPATION,w,sender,w,owner);
    qlcg_army_return(w,army,minute);
    qlcg_armies_revalidate(w);
    return true;
}
