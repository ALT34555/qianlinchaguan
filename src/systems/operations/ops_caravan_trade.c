/* 商队货单撮合、行囊旗帜配置与洞穴采矿避险 */













#include "ops_caravan_internal.h"
#include "ops_hooks.h"
#include "systems/dolls/doll_cave.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/civilization/world_civ_warehouse.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/civilization/world_culture.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/road/world_road.h"
#include "systems/model/buildings/editor_buildings.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { CAVE_SEARCH_MINUTES=30, CAVE_WORK_MINUTES=60 };
#define CARAVAN_CAVE_SPEED 2.4f

int qlcg_caravan_member_count(uint32_t members) {
    int count=0;
    for (;members;members&=members-1) count++;
    return count;
}

bool qlcg_caravan_flag_position(const Inventory *inv,InventoryPosition *position) {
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

bool qlcg_caravan_grant_flag(Inventory *inv) {
    InventoryPosition position;
    return qlcg_caravan_flag_position(inv,&position) || pack_one_flag(inv);
}

QlcgDollLifeResident *qlcg_caravan_elect(QlcgDollLifeCamp *camp,uint32_t members,Inventory *prepared) {
    QlcgDollLifeResident *best=NULL;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (best && !(qlcg_doll_named(r) && !qlcg_doll_named(best)) &&
            !(qlcg_doll_named(r)==qlcg_doll_named(best) && r->will>best->will)) continue;
        if (prepared) {
            Inventory next=r->inventory;
            if (!qlcg_caravan_grant_flag(&next)) continue;
            *prepared=next;
        }
        best=r;
    }
    return best;
}

void qlcg_caravan_appoint(MacroWorld *w,QlcgDollLifeCamp *camp,QlcgDollLifeResident *best) {
    QlcgCaravan *g=&camp->caravan;
    if (!best) return;
    if (!qlcg_doll_named(best)) {
        const char *name=qlcg_culture_pick_name(w,&w->factions[camp->faction_id],best->id,false);
        if (!name || !*name || !qlcg_doll_life_set_name(w,camp->faction_id,best->id,name)) {
            char fallback[QLCG_DOLL_NAME_BYTES];
            snprintf(fallback,sizeof(fallback),"%s-%04X",tr("doll.resident"),(unsigned)(best->id&0xffffu));
            qlcg_doll_life_set_name(w,camp->faction_id,best->id,fallback);
        }
    }
    g->leader_id=best->id;
}

static float cave_approach(const MacroWorld *w,const QlcgCaravan *g) {
    const CavePoint *entry=g->cave_visit.points;
    float dx=entry->x-(g->cx+.5f)*CHUNK_SIZE;
            dx=qlcg_world_dx_f(w,dx);
    return hypotf(dx,entry->z-(g->cz+.5f)*CHUNK_SIZE);
}

bool qlcg_caravan_start_visit(const MacroWorld *w,QlcgCaravan *g,bool mine,int64_t now) {
    if (!qlcg_cave_find_visit(w,(g->cx+.5f)*CHUNK_SIZE,(g->cz+.5f)*CHUNK_SIZE,
        mine?96.f:64.f,mine,false,mine,&g->cave_visit)) return false;
    g->cave_mode=mine?DOLL_CAVE_MINE:DOLL_CAVE_SHELTER;
    g->cave_distance=0;
    g->cave_until=0;
    g->cave_surface=w->surface_revision;g->cave_delta=w->delta_version;
    g->tunnel_edge.id=0;
    g->cave_minute=now;
    return true;
}

bool qlcg_caravan_seek_mine(const MacroWorld *w,QlcgCaravan *g,int64_t now) {
    bool nearby=qlcg_caravan_start_visit(w,g,true,now);
    unsigned coal=CAVE_ORE_MASK(CAVE_ORE_COAL);
    if (nearby && (g->cave_visit.ore_mask&coal)) return true;
    QlcgTunnelShortcut shortcuts[4];
    int count=qlcg_cave_tunnel_shortcuts(w,g->cx,g->cz,shortcuts,4);
    for (int i=0;i<count;i++) {
        const QlcgTunnelShortcut *t=shortcuts+i;
        QlcgCaveVisit visit;
        if (!qlcg_cave_find_visit(w,(t->cx+.5f)*CHUNK_SIZE,(t->cz+.5f)*CHUNK_SIZE,96.f,
                                  true,false,true,&visit) || (nearby && !(visit.ore_mask&coal))) continue;
        g->cave_visit=visit;
        g->cave_cx=t->cx;g->cave_cz=t->cz;
        g->cave_mode=DOLL_CAVE_TRAVEL;g->cave_minute=now;
        g->cursor=0;g->length=1;g->directions[0]=CARAVAN_TUNNEL;g->tunnels[0]=*t;
        g->next_minute=now+qlcg_caravan_begin_leg(w,g);
        return true;
    }
    return nearby;
}

bool qlcg_caravan_as_cave_party(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now,bool detailed,bool storm) {
    QlcgCaravan *g=&camp->caravan;
    const QlcgCaveVisit *visit=&g->cave_visit;
    int64_t elapsed=now>g->cave_minute?now-g->cave_minute:0;
    g->cave_minute=now;
    g->next_minute+=elapsed;
    if (g->cave_mode==DOLL_CAVE_SHELTER && !storm) g->cave_mode=DOLL_CAVE_EXIT;
    if (g->cave_mode==DOLL_CAVE_MINE &&
        qlcg_doll_cave_mine_depleted(w,visit)) {
        g->cave_mode=DOLL_CAVE_EXIT;
        g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
    }
    if (g->cave_surface!=w->surface_revision || g->cave_delta!=w->delta_version) {
        g->cave_surface=w->surface_revision;g->cave_delta=w->delta_version;
        g->tunnel_edge.id=0;
        if (!qlcg_cave_visit_valid(w,&g->cave_visit)) {
            g->cave_mode=DOLL_CAVE_NONE;
            g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
            qlcg_caravan_position_party(w,camp,now,detailed);
            return false;
        }
    }
    float approach=cave_approach(w,g),length=approach+g->cave_visit.length;
    if (g->cave_mode==DOLL_CAVE_EXIT || g->cave_mode==DOLL_CAVE_EXIT_TO_MINE) {
        g->cave_distance=fmaxf(0,g->cave_distance-elapsed*CARAVAN_CAVE_SPEED);
        if (!g->cave_distance) {
            if (g->cave_mode==DOLL_CAVE_EXIT_TO_MINE && !storm &&
                qlcg_cave_find_secondary_visit(w,(g->cx+.5f)*CHUNK_SIZE,(g->cz+.5f)*CHUNK_SIZE,
                                               96.f,g->cave_visit.id,&g->cave_visit)) {
                g->cave_mode=DOLL_CAVE_MINE;
                g->cave_until=0;
                qlcg_caravan_position_party(w,camp,now,detailed);
                return true;
            }
            g->cave_mode=DOLL_CAVE_NONE;
            qlcg_caravan_position_party(w,camp,now,detailed);
            return false;
        }
    } else {
        float next=g->cave_distance+elapsed*CARAVAN_CAVE_SPEED;
        if (g->cave_mode==DOLL_CAVE_MINE && storm) {
            g->cave_until=now+CAVE_WORK_MINUTES;
        } else if (g->cave_mode==DOLL_CAVE_MINE && g->cave_distance<length && next>=length) {
            g->cave_until=now+CAVE_WORK_MINUTES;
        }
        g->cave_distance=fminf(length,next);
    }
    CavePoint point={0};
    if (g->cave_distance>=approach) {
        if (!qlcg_cave_visit_pose(w,&g->cave_visit,(g->cave_distance-approach)/g->cave_visit.length,&point)) {
            g->cave_mode=DOLL_CAVE_NONE;
            g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
            qlcg_caravan_position_party(w,camp,now,detailed);
            return false;
        }
    }
    if (!storm && g->cave_mode==DOLL_CAVE_MINE && g->cave_distance>=length && now>=g->cave_until) {
        unsigned ore=visit->ore_kind;
        int32_t *stock=ore==CAVE_ORE_COAL?&g->energy:ore==CAVE_ORE_COPPER?&g->copper_ore:&g->iron_ore;
        int amount=ore==CAVE_ORE_COAL?CAVE_COAL_ENERGY:1;
        if (w->factions[camp->faction_id].is_player) qlcg_cave_discover_at(w,point.x,point.y+1.2f,point.z);
        int element=qlcg_doll_cave_mine_element(w,visit,point);
        g->cave_mode=DOLL_CAVE_EXIT;
        if (*stock<=QLCG_CIV_RESOURCE_MAX-amount && element>=0 &&
            qlcg_cave_deposit_take_element(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z,
                                           (unsigned)element)) {
            *stock+=amount;
            if (ore==CAVE_ORE_COAL && !g->mined &&
                (g->copper_ore<QLCG_CIV_RESOURCE_MAX || g->iron_ore<QLCG_CIV_RESOURCE_MAX))
                g->cave_mode=DOLL_CAVE_EXIT_TO_MINE;
            g->mined=true;
        }
        g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
    }
    qlcg_caravan_position_party(w,camp,now,detailed);
    return true;
}

QlcgCaravanDispatch qlcg_caravan_form(MacroWorld *w,int id,uint32_t seed,int tent,int provisions,bool detailed,int64_t now) {
    TerritoryFaction *f=w->factions+id;
    if (tent<0 || tent>UINT8_MAX || !qlcg_lot_tent_for(tent,false)) return CARAVAN_UNAVAILABLE;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,id,w->life_minute*60000.);
    if (!camp) return CARAVAN_UNAVAILABLE;
    if (camp->caravan.members) return CARAVAN_AWAY;
    QlcgCaravan party={.home_faction=id,.cx=f->cx,.cz=f->cz,.seed=seed,.tent_style=(uint8_t)tent,.next_minute=now+CARAVAN_STEP_MINUTES};
    int slots[QLCG_LIFE_RESIDENTS],count=0;
    uint32_t named=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if ((camp->army_members&(1u<<i)) || r->id==f->leader_id || r->controlled || r->placed || r->cave_mode || !qlcg_doll_adult(r) ||
            r->role==DOLL_ROLE_PRIEST || qlcg_doll_work_blocked(r) ||
            inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) continue;
        if (qlcg_doll_named(r)) named|=1u<<i;
        slots[count++]=i;
    }
    if (count<2) return CARAVAN_TOO_FEW;
    Inventory prepared;
    QlcgDollLifeResident *preferred=qlcg_caravan_elect(camp,named,&prepared);
    if (preferred) {
        int k=0;
        int slot=(int)(preferred-camp->residents);
        while (slots[k]!=slot) k++;
        party.members=1u<<slot;
        slots[k]=slots[--count];
    }
    party.wagon=qlcg_road_nearest_tier(w,(RoadPoint){f->wx,f->wz},CHUNK_SIZE*.72f,1,NULL)>=0;
    int wanted=party.wagon?5+(int)((seed>>12)%4):2+(int)((seed>>12)%3);
    for (int i=preferred?1:0;count && i<wanted;i++) {
        int k=(int)(qlcg_hash_u32(seed+i)%(unsigned)count);
        party.members|=(1u<<slots[k]);
        slots[k]=slots[--count];
    }
    int range=4+(int)((seed>>4)%4);
    party.goal_x=f->cx+((int)((seed>>16)%3)-1)*range;
    party.goal_z=f->cz+((int)((seed>>20)%3)-1)*range;
    if (party.goal_x==f->cx && party.goal_z==f->cz) party.goal_z+=range;
    if (!qlcg_claims_canonical(w,&party.goal_x,party.goal_z)) {party.goal_x=f->cx;party.goal_z=f->cz;}
    bool campsite=qlcg_caravan_route(w,&party,true,detailed);
    QlcgCivEconomySnapshot stores;
    if (!qlcg_civ_economy_snapshot(w,f,&stores)) return CARAVAN_UNAVAILABLE;
    party.next_minute=now+qlcg_caravan_begin_leg(w,&party);
    if (detailed && stores.energy<qlcg_caravan_member_count(party.members)*4 &&
        !qlcg_doll_cave_weather(w,party.cx,party.cz,w->life_minute,NULL)) qlcg_caravan_seek_mine(w,&party,now);
    if (!campsite) {
        if (!party.cave_mode) return CARAVAN_NO_ROUTE;
        party.phase=CARAVAN_HOME;party.goal_x=f->cx;party.goal_z=f->cz;
        memcpy(party.destination,f->uid,sizeof(party.destination));
    }
    party.cave_minute=now;
    if (provisions<0) {
        int target=qlcg_caravan_member_count(party.members)*(party.wagon?14:9);
        provisions=stores.food<target?stores.food:target;
    }
    if (provisions>stores.food) return CARAVAN_NO_FOOD;
    QlcgDollLifeResident *leader=qlcg_caravan_elect(camp,party.members,&prepared);
    if (!leader) return CARAVAN_UNAVAILABLE;
    uint32_t indexed=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (party.members&(1u<<i)) {
        if (!qlcg_doll_index(w,qlcg_doll_ref(w,id,camp->residents[i].id),true)) {
            for (int j=0;j<i;j++) if (indexed&(1u<<j))
                qlcg_doll_index(w,qlcg_doll_ref(w,id,camp->residents[j].id),false);
            return CARAVAN_UNAVAILABLE;
        }
        indexed|=(1u<<i);
    }
    if (!qlcg_civ_food_transfer(w,f,&party.food,provisions)) {
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (indexed&(1u<<i))
            qlcg_doll_index(w,qlcg_doll_ref(w,id,camp->residents[i].id),false);
        return CARAVAN_NO_FOOD;
    }
    camp->caravan=party;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (party.members&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        r->placed=r->travelled=true;r->plane_x=w->opt.plane_x;r->plane_z=w->opt.plane_z;
        r->task=r->resume_task=DOLL_LIFE_ROUTINE;r->reason=DOLL_LIFE_SCHEDULE;r->target=DOLL_LIFE_NO_TARGET;
        if (camp->guard_owner==r->id) camp->guard_owner=0;
        if (camp->chair_owner==r->id) camp->chair_owner=0;
        w->placed_count++;
    }
    leader->inventory=prepared;
    qlcg_caravan_appoint(w,camp,leader);
    qlcg_caravan_position_party(w,camp,now,detailed);
    camp->revision++;
    return CARAVAN_SENT;
}

QlcgCaravanDispatch qlcg_caravan_dispatch(MacroWorld *w,int id,int tent_style) {
    return qlcg_caravan_dispatch_with_food(w,id,tent_style,0);
}
QlcgCaravanDispatch qlcg_caravan_dispatch_with_food(MacroWorld *w,int id,int tent_style,int food) {
    qlcg_ops_register_hooks();
    if (food<0) return CARAVAN_NO_FOOD;
    if (!w || !w->opt.artificial_enabled || !w->chunk_claims || id<0 || id>=w->faction_count ||
        !qlcg_faction_has_territory(w->factions+id) || !w->factions[id].is_player) return CARAVAN_UNAVAILABLE;
    int64_t now=qlcg_caravan_journey_minute(w);
    uint64_t minute=(uint64_t)now;
    uint32_t seed=qlcg_hash_str(w->factions[id].uid)^qlcg_hash_u32((uint32_t)minute)^(uint32_t)(minute>>32);
    for (int attempt=0;attempt<4;attempt++) {
        seed=qlcg_hash_u32(seed+0x768c19b3u);
        QlcgCaravanDispatch result=qlcg_caravan_form(w,id,seed,tent_style,food,true,now);
        if (result!=CARAVAN_NO_ROUTE) return result;
    }
    return CARAVAN_NO_ROUTE;
}
