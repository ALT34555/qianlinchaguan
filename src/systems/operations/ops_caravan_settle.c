#include "ops_caravan_internal.h"
#include "ops_hooks.h"
#include "systems/dolls/doll_cave.h"
#include "systems/dolls/doll_family.h"
#include "systems/civilization/faction_naming.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/civilization/world_culture.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/road/world_road.h"
#include "systems/world/settlement/world_town.h"
#include "systems/model/buildings/editor_buildings.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DAY_MINUTES=1440, CAMP_REST_MINUTES=120 };
#define CARAVAN_FLAG_REACH 6.f

static int member_count(uint32_t members) {
    int count=0;
    for (;members;members&=members-1) count++;
    return count;
}

static bool flag_position(const Inventory *inv,InventoryPosition *position) {
    InventoryChoice choices[INV_ITEM_COUNT];
    inventory_choices(inv,choices);
    if (!choices[INV_ITEM_FLAG].count) return false;
    *position=choices[INV_ITEM_FLAG].first;
    return true;
}

static bool pack_one_flag(Inventory *inv) {
    if (inventory_add(inv,INV_ITEM_FLAG)) return true;
    for (int slot=INV_SLOT_MAIN_HAND;slot<=INV_SLOT_OFF_HAND;slot++) {
        if (inv->equipped[slot]) continue;
        inv->equipped[slot]=INV_ITEM_FLAG;
        if (inventory_validate(inv)) return true;
        inv->equipped[slot]=INV_ITEM_NONE;
    }
    return false;
}

static bool grant_flag(Inventory *inv) {
    InventoryPosition position;
    return flag_position(inv,&position) || pack_one_flag(inv);
}

static Inventory *leader_bag(MacroWorld *w,QlcgDollLifeResident *r) {
    return r->controlled && w->active_host_inventory?w->active_host_inventory:&r->inventory;
}

static void credit_stock(MacroWorld *w,const TerritoryFaction *f,const char *id,int amount) {
    if (!amount) return;
    size_t count=0;
    const QlcgCivStockEntry *entries=qlcg_civ_stock(w,f,&count);
    for (size_t i=0;i<count;i++) {
        if (entries[i].kind!=CIV_RARE_ITEM || strcmp(entries[i].id,id)) continue;
        amount=qlcg_clampi(amount,0,QLCG_CIV_RESOURCE_MAX-entries[i].amount);
        break;
    }
    qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,id,amount);
}

static void credit_cargo(MacroWorld *w,const TerritoryFaction *f,int energy,int copper,int iron) {
    QlcgCivEconomySnapshot stores;
    if (energy && qlcg_civ_economy_snapshot(w,f,&stores))
        qlcg_civ_energy_change(w,f,qlcg_clampi(energy,0,QLCG_CIV_RESOURCE_MAX-stores.energy));
    credit_stock(w,f,"ore.copper",copper);
    credit_stock(w,f,"ore.iron",iron);
}

static const char *const default_tents[]={
    "tent_0001","tent_0005","tent_0006","tent_0007","tent_0002","tent_0003","tent_0004"
};

int qlcg_caravan_default_tent(uint32_t seed) {
    return qlcg_lot_style_find(default_tents[(seed>>8)%(sizeof(default_tents)/sizeof(*default_tents))]);
}

const QlcgLot *qlcg_caravan_site(const MacroWorld *w,int cx,int cz) {
    const QlcgLotEntry *s=qlcg_caravan_local_site(w,cx,cz);
    return s?&s->lot:NULL;
}

const QlcgLotEntry *qlcg_temporary_site_at(const MacroWorld *w,int cx,int cz,const MacroWorld **owner) {
    if (!w || (!w->caravan_sites && !w->planes)) {
        if (owner) *owner=w;
        return NULL;
    }
    if (qlcg_world_flat(w)) {
        double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE;
        w=qlcg_infinite_resolve(w,x,z,&x,&z);
        cx=(int)floor(x/CHUNK_SIZE);cz=(int)floor(z/CHUNK_SIZE);
    }
    if (owner) *owner=w;
    return qlcg_caravan_local_site(w,cx,cz);
}

const QlcgLotEntry *qlcg_caravan_flag_at(const MacroWorld *w,int cx,int cz,const MacroWorld **owner) {
    const QlcgLotEntry *site=qlcg_temporary_site_at(w,cx,cz,owner);
    return site && !site->expedition?site:NULL;
}

bool qlcg_caravan_on_border(const MacroWorld *home,const QlcgLotEntry *site) {
    if (!home || !site) return false;
    QlcgCivTerritory center;
    bool owned=qlcg_civ_territory_at(home,site->cx,site->cz,&center);
    const TerritoryFaction *root=owned?qlcg_polity_root(center.owner,center.faction):NULL;
    for (int i=0;i<4;i++) {
        int x=site->cx+qlcg_claim_directions[i][0],z=site->cz+qlcg_claim_directions[i][1];
        QlcgCivTerritory neighbor;
        bool adjacent=qlcg_civ_territory_at(home,x,z,&neighbor);
        if (adjacent!=owned || (adjacent && (neighbor.owner!=center.owner ||
            qlcg_polity_root(neighbor.owner,neighbor.faction)!=root))) return true;
    }
    return false;
}

void qlcg_caravan_free_sites(MacroWorld *w) {
    while (w->caravan_sites) {
        QlcgLotEntry *site=w->caravan_sites;
        w->caravan_sites=site->next;
        free(site->lot.parts);free(site);
    }
}

bool qlcg_caravan_restore_site(MacroWorld *w,const QlcgDollLifeCamp *camp) {
    const QlcgCaravan *g=&camp->caravan;
    if (!g->members || g->phase!=CARAVAN_CAMPED) return true;
    for (const QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if ((!s->expedition && s->faction==camp->faction_id) || (s->cx==g->cx && s->cz==g->cz)) return false;
    if (!qlcg_lot_tent_for(g->tent_style,false)) return false;
    QlcgLotEntry *site=calloc(1,sizeof(*site));
    if (!site || !qlcg_lot_preset(&site->lot,g->tent_style,g->seed,(g->seed>>16)%4)) {free(site);return false;}
    site->cx=g->cx;site->cz=g->cz;site->faction=camp->faction_id;
    site->lot.flag_x=g->flag_x;site->lot.flag_z=g->flag_z;
    /* 避开帐篷遮挡调整旗位 */
    if (qlcg_lot_pick(&site->lot,g->flag_x,g->flag_z,.5f)>=0) {
        float edge=qlcg_lot_tent_half(g->tent_style)+1.f;
        if (fabsf(g->flag_x)>=fabsf(g->flag_z)) site->lot.flag_x=copysignf(edge,g->flag_x);
        else site->lot.flag_z=copysignf(edge,g->flag_z);
    }
    site->lot.flag_phase=g->center_paid?QLCG_FLAG_BUILDING:QLCG_FLAG_BARE;
    site->lot.flag_complete_day=g->center_complete_day;
    site->lot.revision=++w->caravan_revision;
    site->next=w->caravan_sites;w->caravan_sites=site;
    return true;
}

void qlcg_caravan_unpack_carried_flag(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    QlcgDollLifeResident *leader=qlcg_doll_member(w,camp->faction_id,g->leader_id);
    if (g->packed_flag && leader) {
        Inventory *bag=leader_bag(w,leader);
        if (pack_one_flag(bag)) {leader->inventory=*bag;g->packed_flag=false;}
    }
}

void qlcg_caravan_cancel_center(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    if (!g->center_paid) return;
    const TerritoryFaction *origin=w->factions+camp->faction_id;
    int room=QLCG_CIV_RESOURCE_MAX-qlcg_civ_materials(w,origin);
    qlcg_civ_materials_change(w,origin,qlcg_clampi(g->center_paid,0,room));
    g->center_paid=0;g->center_complete_day=0;
    QlcgLotEntry *s=qlcg_caravan_local_site(w,g->cx,g->cz);
    if (s && s->faction==camp->faction_id) {
        s->lot.flag_phase=QLCG_FLAG_BARE;s->lot.flag_complete_day=0;
        s->lot.revision=++w->caravan_revision;
    }
    camp->revision++;
}

void qlcg_caravan_pack_site(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    if (g->phase!=CARAVAN_CAMPED) return;
    qlcg_caravan_cancel_center(w,camp);
    if (qlcg_caravan_local_site(w,g->cx,g->cz)) {
        qlcg_caravan_strike_site(w,camp->faction_id);
        g->packed_flag=true;
        qlcg_caravan_unpack_carried_flag(w,camp);
    }
    g->flag_x=0;g->flag_z=0;g->travel_steps=0;
    camp->revision++;
}

static bool accepts(const MacroWorld *w,const TerritoryFaction *f,int size) {
    QlcgCivEconomySnapshot economy;
    return qlcg_faction_has_territory(f) && qlcg_civ_economy_snapshot(w,f,&economy) &&
        economy.population+size<=economy.capacity;
}

const TerritoryFaction *qlcg_caravan_nearest_host(const MacroWorld *w,const QlcgDollLifeCamp *camp) {
    const QlcgCaravan *g=&camp->caravan;
    const TerritoryFaction *best=NULL;
    double shortest=INFINITY;
    int size=member_count(g->members);
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || i==camp->faction_id) continue;
        double dx=(double)f->cx-g->cx,dz=(double)f->cz-g->cz;
        dx=(double)qlcg_world_chunk_dx(w,(int64_t)dx);
        double distance=dx*dx+dz*dz;
        if (distance<shortest && accepts(w,f,size)) {best=f;shortest=distance;}
    }
    return best;
}

static bool arrival_slots(const QlcgDollLifeCamp *dest,uint32_t members,int slots[QLCG_LIFE_RESIDENTS]) {
    if (!dest || !members) return false;
    uint32_t used=dest->active_slots|dest->reclaim_slots;
    int slot=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        while (slot<QLCG_LIFE_RESIDENTS && (used&(1u<<slot))) slot++;
        if (slot==QLCG_LIFE_RESIDENTS) return false;
        slots[i]=slot++;
    }
    return true;
}

void qlcg_caravan_arrive(MacroWorld *w,QlcgDollLifeCamp *source,QlcgDollLifeCamp *dest,const int *slots,uint32_t controlled) {
    uint32_t members=source->caravan.members;
    TerritoryFaction *origin=w->factions+source->faction_id,*host=w->factions+dest->faction_id;
    qlcg_caravan_unpack_carried_flag(w,source);
    if (source->caravan.packed_flag && !qlcg_civ_warehouse_add(w,host,INV_ITEM_FLAG,1,0,false)) return;
    qlcg_caravan_strike_site(w,source->faction_id);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        QlcgDollLifeResident *r=source->residents+i;
        qlcg_doll_index(w,qlcg_doll_ref(w,origin->id,r->id),false);
        bool keep_pose=r->id==controlled;
        if (!keep_pose) w->placed_count--;
        if (source!=dest) {
            int slot=slots[i];
            dest->active_slots|=(1u<<slot);
            source->active_slots&=~(1u<<i);
            int job=qlcg_doll_job(r->role);
            host->occupations[job]++;origin->occupations[job]--;
            dest->residents[slot]=*r;*r=(QlcgDollLifeResident){0};
            r=dest->residents+slot;r->slot=(uint8_t)slot;
            r->home_bound=false;r->home_cx=0;r->home_cz=0;r->home_part=0;
            r->home_slot=-1;r->seat_slot=-1;r->nav_count=0;r->nav_index=0;r->walk_arrived=false;
            qlcg_doll_family_move(w,host->id,r);
        }
        r->placed=keep_pose;r->moving=false;r->indoor=false;r->cave_feet=false;r->routine_state=DOLL_STATE_WATCH;
        if (keep_pose) {
            r->x=r->wx-host->wx;r->z=r->wz-host->wz;
            r->x=qlcg_world_dx_f(w,r->x);
        } else {
            r->x=9.f;r->z=(float)r->slot*.7f-3.f;r->wx=host->wx+r->x;r->wz=host->wz+r->z;
        }
        r->home=0;
    }
    qlcg_civ_economy_credit_harvest(w,host,source->caravan.food,0,0);
    credit_cargo(w,host,source->caravan.energy,source->caravan.copper_ore,source->caravan.iron_ore);
    source->caravan=(QlcgCaravan){0};
    qlcg_doll_repair_links(source);source->revision++;
    if (source!=dest) {
        qlcg_doll_repair_links(dest);dest->revision++;
        qlcg_civ_population_changed(w,origin);qlcg_civ_population_changed(w,host);
    }
}

bool qlcg_caravan_join_faction(MacroWorld *w,QlcgDollLifeCamp *source) {
    const QlcgCaravan *g=&source->caravan;
    const QlcgChunkClaim *claim=qlcg_claims_at(w,g->cx,g->cz);
    if (!claim || claim->type!=QLCG_CENTER_CHUNK) return false;
    TerritoryFaction *f=w->factions+claim->faction;
    int size=member_count(g->members);
    if (strcmp(f->uid,g->destination) || !accepts(w,f,size)) return false;
    QlcgDollLifeCamp *dest=qlcg_doll_roster(w,f->id,w->life_minute*60000.);
    int slots[QLCG_LIFE_RESIDENTS];
    if (!arrival_slots(dest,g->members,slots)) return false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((g->members&(1u<<i)) &&
        qlcg_doll_member(w,f->id,source->residents[i].id)) return false;
    qlcg_caravan_arrive(w,source,dest,slots,0);return true;
}

static void transfer_player_faction(MacroWorld *w,int faction) {
    size_t count=w->planes?w->planes->count:1;
    for (size_t i=0;i<count;i++) {
        MacroWorld *plane=w->planes?w->planes->items[i]:w;
        if (!plane) continue;
        for (int j=0;j<plane->faction_count;j++) {
            bool player=plane==w && j==faction;
            if (plane->factions[j].is_player!=player) {
                plane->factions[j].is_player=player;
                plane->territory_revision++;
            }
        }
    }
}

bool qlcg_caravan_found_faction(MacroWorld *w,QlcgDollLifeCamp *source,QlcgDollLifeResident *leader,float wx,float wz) {
    const QlcgCaravan *g=&source->caravan;
    QlcgDollLifeResident *controlled=NULL;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
        if ((g->members&(1u<<i)) && source->residents[i].controlled) controlled=source->residents+i;
    int cx=(int)floorf(wx/CHUNK_SIZE),cz=(int)floorf(wz/CHUNK_SIZE);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    int id=0;
    while (id<w->faction_count && w->factions[id].active) id++;
    if (id>=MAX_FACTIONS) return false;
    TerritoryFaction f={.id=id,.active=true,.level=0,.cx=cx,.cz=cz,.doll_birth_day=w->life_days,
        .wx=wx,.wz=wz};
    f.flag_cell=qlcg_world_cell_at_wxz(w,wx,wz);
    if (f.flag_cell<0 || f.flag_cell>=w->cell_count || !w->chunk_type) return false;
    char salt[48];
    snprintf(salt,sizeof(salt),"caravan-%s-%08x",source->faction_uid,(unsigned)g->seed);
    qlcg_faction_init_identity(&f,w->opt.seed,salt,NULL);
    const TerritoryFaction *origin=w->factions+source->faction_id;
    f.era=origin->era;
    f.governance.founded_by_caravan=true;
    WorldCreatorOptions naming=w->opt;
    if (origin->culture[0]) memcpy(naming.culture,origin->culture,sizeof(naming.culture));
    qlcg_faction_generate_name(&f,w->chunk_type[f.flag_cell],&naming);
    f.culture_id=origin->culture_id;
    f.leader_id=g->leader_id;
    snprintf(f.leader_name,sizeof(f.leader_name),"%s",leader->name);
    memset(f.occupations,0,sizeof(f.occupations));
    TerritoryFaction prior=w->factions[id];
    int previous_count=w->faction_count;
    bool existing=qlcg_doll_life_camp(w,&f)!=NULL;
    w->factions[id]=f;
    if (id==previous_count) w->faction_count++;
    QlcgDollLifeCamp *dest=qlcg_doll_roster(w,id,w->life_minute*60000.);
    int slots[QLCG_LIFE_RESIDENTS];
    bool ready=dest && !dest->active_slots && !dest->bucket_count && arrival_slots(dest,g->members,slots);
    QlcgDollRef new_ref=qlcg_doll_ref(w,id,controlled?controlled->id:0);
    bool indexed=controlled && ready && qlcg_doll_index(w,new_ref,true);
    if (!ready || (controlled && !indexed) || !qlcg_caravan_claim_center(w,source->faction_id,id,wx,wz)) {
        if (indexed) qlcg_doll_index(w,new_ref,false);
        if (dest && !existing) qlcg_doll_life_drop_camp(w,id);
        w->factions[id]=prior;w->faction_count=previous_count;
        return false;
    }
    if (controlled) {
        if (w->active_host_inventory) controlled->inventory=*w->active_host_inventory;
        if (controlled==leader) transfer_player_faction(w,id);
        qlcg_world_set_active_host(w,new_ref);
    }
    qlcg_civ_economy_found(w,&w->factions[id],w->last_civ_day,0,0);
    qlcg_road_seed_town(w,&w->factions[id]);
    qlcg_caravan_arrive(w,source,dest,slots,new_ref.id);
    w->territory_revision++;
    qlcg_civ_economy_update(w,w->last_civ_day,w->last_civ_day,false);
    return true;
}

/* 仅记入名册，建成才入领地 */
bool qlcg_caravan_pitch(MacroWorld *w,QlcgDollLifeCamp *camp,int cx,int cz,float x,float z,
                        int resume,int64_t until,Inventory *bag,InventoryPosition flag) {
    QlcgCaravan *g=&camp->caravan;
    if (g->phase==CARAVAN_CAMPED || g->cave_mode ||
        !qlcg_caravan_campsite(w,cx,cz,camp->faction_id,g->tent_style)) return false;
    Inventory next;
    if (!g->packed_flag) {
        if (!bag || inventory_at(bag,&flag)!=INV_ITEM_FLAG) return false;
        next=*bag;
        if (!inventory_discard(&next,flag)) return false;
    }
    int old_x=g->cx,old_z=g->cz;
    uint8_t old_phase=g->phase;
    g->cx=cx;g->cz=cz;g->phase=CARAVAN_CAMPED;g->flag_x=x;g->flag_z=z;
    if (!qlcg_caravan_restore_site(w,camp)) {
        g->cx=old_x;g->cz=old_z;g->phase=old_phase;g->flag_x=g->flag_z=0;return false;
    }
    if (!g->packed_flag) {
        *bag=next;
        qlcg_doll_member(w,camp->faction_id,g->leader_id)->inventory=next;
    }
    g->resume_phase=(uint8_t)resume;g->next_minute=until;
    g->length=g->cursor=0;g->road_minutes=g->road_camp_step=0;g->travel_steps=0;g->packed_flag=false;g->mined=false;
    g->checked_surface=w->surface_revision;g->checked_delta=w->delta_version;
    camp->revision++;
    return true;
}

bool qlcg_caravan_pitch_along_route(MacroWorld *w,QlcgDollLifeCamp *camp,int cx,int cz,bool destination,int64_t at) {
    QlcgCaravan *g=&camp->caravan;
    QlcgDollLifeResident *r=qlcg_doll_member(w,camp->faction_id,g->leader_id);
    InventoryPosition pos={0};
    if (!r || (!g->packed_flag && !flag_position(&r->inventory,&pos))) return false;
    int stay=destination?(1+(g->seed>>5)%3)*DAY_MINUTES:CAMP_REST_MINUTES;
    return qlcg_caravan_pitch(w,camp,cx,cz,qlcg_lot_tent_half(g->tent_style)+1.f,0,
                              destination?CARAVAN_CAMPED:g->phase,at+stay,&r->inventory,pos);
}

bool qlcg_caravan_plant_flag(MacroWorld *w,int id,uint32_t leader_id,Inventory *hand_bag,
                             InventorySlot hand,float wx,float wz,QlcgDollRef *out) {
    if (!w || !hand_bag || !out || !isfinite(wx) || !isfinite(wz) ||
        fabs((double)wx/CHUNK_SIZE)>INT_MAX-1. || fabs((double)wz/CHUNK_SIZE)>INT_MAX-1. ||
        (hand!=INV_SLOT_MAIN_HAND && hand!=INV_SLOT_OFF_HAND) || id<0 || id>=w->faction_count ||
        inventory_equipped(hand_bag,hand)!=INV_ITEM_FLAG) return false;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,id,w->life_minute*60000.);
    QlcgDollLifeResident *leader=qlcg_doll_member(w,id,leader_id);
    if (!camp || !leader || !leader->controlled || !leader->placed || leader->cave_feet ||
        qlcg_doll_work_blocked(leader) || leader->plane_x!=w->opt.plane_x || leader->plane_z!=w->opt.plane_z ||
        camp->caravan.leader_id!=leader_id || !(camp->caravan.members&(1u<<leader->slot))) return false;
    float dx=wx-leader->wx,dz=wz-leader->wz;
            dx=qlcg_world_dx_f(w,dx);
    if (!isfinite(dx) || !isfinite(dz) || hypotf(dx,dz)>CARAVAN_FLAG_REACH) return false;
    int cx=(int)floorf(wx/CHUNK_SIZE),cz=(int)floorf(wz/CHUNK_SIZE);
    float x=wx-(cx+.5f)*CHUNK_SIZE,z=wz-(cz+.5f)*CHUNK_SIZE;
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    if (!qlcg_caravan_pitch(w,camp,cx,cz,x,z,camp->caravan.phase,qlcg_caravan_journey_minute(w)+CAMP_REST_MINUTES,
                            hand_bag,(InventoryPosition){.slot=hand})) return false;
    *out=qlcg_doll_ref(w,id,leader_id);
    qlcg_caravan_record_visit(w,camp,qlcg_caravan_journey_minute(w));
    qlcg_caravan_position_party(w,camp,qlcg_caravan_journey_minute(w),true);
    return true;
}

void qlcg_caravan_resume_route(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (g->resume_phase==CARAVAN_CAMPED) {qlcg_caravan_return_home(w,camp,now);return;}
    qlcg_caravan_pack_site(w,camp);
    g->phase=g->resume_phase;g->next_minute=now;g->cave_minute=now;
    if (g->cave_mode) g->cave_mode=DOLL_CAVE_EXIT;
}

bool qlcg_caravan_can_build_center(const MacroWorld *w,const QlcgDollLifeCamp *camp) {
    if (!w || !camp) return false;
    const QlcgCaravan *g=&camp->caravan;
    const QlcgLotEntry *s=qlcg_caravan_local_site(w,g->cx,g->cz);
    QlcgCivTerritory host;
    if (!s || s->faction!=camp->faction_id || !g->members || g->phase!=CARAVAN_CAMPED ||
        qlcg_civ_territory_at(w,g->cx,g->cz,&host) || qlcg_district_owner(w,g->cx,g->cz)>=0 ||
        qlcg_lot_local(w,g->cx,g->cz)) return false;
    return qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style);
}

bool qlcg_caravan_start_center(MacroWorld *w,QlcgDollLifeCamp *camp,double day) {
    QlcgCaravan *g=&camp->caravan;
    if (g->center_paid || g->cave_mode || !qlcg_caravan_can_build_center(w,camp)) return false;
    int cost=qlcg_community_center_build_cost();
    if (cost<=0 || !qlcg_civ_materials_change(w,w->factions+camp->faction_id,-cost)) return false;
    g->center_paid=cost;g->center_complete_day=day+1.;
    QlcgLotEntry *s=qlcg_caravan_local_site(w,g->cx,g->cz);
    s->lot.flag_phase=QLCG_FLAG_BUILDING;s->lot.flag_complete_day=g->center_complete_day;
    s->lot.revision=++w->caravan_revision;camp->revision++;
    return true;
}

bool qlcg_caravan_camp_action(MacroWorld *w,int faction,int cx,int cz,QlcgDollRef actor,bool build) {
    QlcgLotEntry *s=qlcg_caravan_local_site(w,cx,cz);
    if (!s || s->faction!=faction || !qlcg_doll_ref_equal(&actor,&w->active_host)) return false;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,w->life_minute*60000.);
    QlcgDollLifeResident *r=qlcg_doll_member(w,faction,actor.id);
    if (!camp || !r || !r->controlled || qlcg_doll_work_blocked(r) || camp->caravan.phase!=CARAVAN_CAMPED ||
        camp->caravan.leader_id!=actor.id || strcmp(actor.camp_uid,camp->faction_uid)) return false;
    if (build) return qlcg_caravan_start_center(w,camp,w->life_minute/(double)DAY_MINUTES);
    qlcg_caravan_resume_route(w,camp,qlcg_caravan_journey_minute(w));
    return true;
}

void qlcg_caravan_centers_advance(MacroWorld *w,double day) {
    for (QlcgLotEntry *s=w->caravan_sites,*next;s;s=next) {
        next=s->next;
        if (s->expedition || s->lot.flag_phase!=QLCG_FLAG_BUILDING) continue;
        QlcgDollLifeCamp *camp=qlcg_doll_roster(w,s->faction,w->life_minute*60000.);
        if (!camp || !camp->caravan.center_paid) continue;
        QlcgCaravan *g=&camp->caravan;
        if (!qlcg_caravan_can_build_center(w,camp)) {
            if (qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style)) {
                qlcg_caravan_cancel_center(w,camp);g->next_minute=qlcg_caravan_journey_minute(w)+CAMP_REST_MINUTES;
            } else qlcg_caravan_resume_route(w,camp,qlcg_caravan_journey_minute(w));
            continue;
        }
        if (day<g->center_complete_day) continue;
        QlcgDollLifeResident *leader=qlcg_doll_member(w,camp->faction_id,g->leader_id);
        if (leader) qlcg_caravan_found_faction(w,camp,leader,(g->cx+.5f)*CHUNK_SIZE+g->flag_x,(g->cz+.5f)*CHUNK_SIZE+g->flag_z);
    }
}

void qlcg_caravans_revalidate(MacroWorld *w) {
    for (QlcgLotEntry *site=w->caravan_sites,*next;site;site=next) {
        next=site->next;
        if (site->expedition || qlcg_territory_allows_camp(w,site->cx,site->cz,site->faction)) continue;
        QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,site->faction);
        if (camp) qlcg_caravan_resume_route(w,camp,qlcg_caravan_journey_minute(w));
    }
}
