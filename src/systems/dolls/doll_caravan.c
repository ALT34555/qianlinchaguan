#include "doll_caravan.h"
#include "../world/world_governance.h"
#include "../world/world_civ_warehouse.h"
#include "../world/world_polity.h"
#include <limits.h>
#include "doll_family.h"
#include "../world/faction_naming.h"
#include "../world/world_claims.h"
#include "../world/world_town.h"
#include "../world/world_infinite.h"
#include "../world/world_culture.h"
#include "../world/chunk_types.h"
#include "../world/climate_season.h"
#include "../world/cave_deposits.h"
#include "../world/cave_ore.h"
#include "../world/model/buildings/editor_buildings.h"
#include "../calendar/calendar.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DAY_MINUTES=1440, LOSS_WILL=100, CAMP_TRAVEL_STEPS=3, CAMP_REST_MINUTES=120 };
enum { CAVE_SEARCH_MINUTES=30, CAVE_WORK_MINUTES=60 };
#define CARAVAN_CAVE_SPEED 2.4f
#define CARAVAN_FLAG_REACH 6.f

bool qlcg_doll_cave_weather(const MacroWorld *w,int cx,int cz,int64_t minute,float *temperature) {
    if (temperature) *temperature=20;
    if (!w->temperature || !w->cell_count) return false;
    int cell=qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE);
    QlcgClimateSeason season;
    qlcg_climate_season_at(w,cell,w->plant_calendar,&season);
    WeatherSystem ws;
    qlcg_weather_init(&ws,w->opt.seed);
    qlcg_weather_bind_world(&ws,w);
    ChunkWeather weather=qlcg_sample_chunk_weather(&ws,minute*60000.,cx,cz,season.temperature,
                                                  qlcg_world_flat(w)?0:w->equator_chunks);
    if (temperature) *temperature=weather.temperature;
    return weather.intensity>=.60f ||
        (weather.temperature<=-5.f && qlcg_natural_physics_level(weather.weather_id)>=3);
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

int qlcg_doll_cave_mine_element(const MacroWorld *w,const QlcgCaveVisit *visit,CavePoint feet) {
    feet.y+=.9f;
    return qlcg_cave_ore_reachable_element(w,visit->id,visit->ore_segment,
                                           (QlcgCaveOreKind)visit->ore_kind,visit->ore_point,feet,4.f);
}
bool qlcg_doll_cave_mine_ready(const MacroWorld *w,const QlcgCaveVisit *visit,CavePoint feet) {
    return qlcg_doll_cave_mine_element(w,visit,feet)>=0;
}
bool qlcg_doll_cave_mine_depleted(const MacroWorld *w,const QlcgCaveVisit *visit) {
    uint8_t mask=qlcg_cave_deposit_mask(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z);
    return mask==UINT8_MAX || (mask && !qlcg_cave_ore_cluster_available(w,visit->id,visit->ore_segment,visit->ore_point));
}

static int64_t journey_minute(const MacroWorld *w) {
    return (int64_t)llround(w->life_days*DAY_MINUTES);
}

static bool party_paused(const MacroWorld *w,const QlcgDollLifeCamp *camp) {
    bool own=w->factions[camp->faction_id].is_player;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
        if ((camp->caravan.members&(1u<<i)) && (camp->residents[i].controlled ||
            inventory_movement_blocked(&camp->residents[i].inventory,w->inventory_rules.unlimited_weight,false,own)))
            return true;
    return false;
}

static int leg_duration(const MacroWorld *w,const QlcgCaravan *g) {
    if(g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD) {
        const RoadLeg *l=g->roads+g->cursor;
        if(!w->roads || (unsigned)l->edge>=(unsigned)w->roads->edges_used) return CARAVAN_STEP_MINUTES;
        return (int)fmax(1,ceil(fabs(l->end-l->start)/CHUNK_SIZE*CARAVAN_STEP_MINUTES/qlcg_caravan_road_speed(g,w->roads->edges[l->edge].tier)));
    }
    if (g->cursor>=g->length || g->directions[g->cursor]!=CARAVAN_TUNNEL) return CARAVAN_STEP_MINUTES;
    float minutes=g->tunnels[g->cursor].length/CHUNK_SIZE*CARAVAN_STEP_MINUTES;
    return (int)fmaxf(1.f,ceilf(minutes));
}

static int begin_leg(const MacroWorld *w,QlcgCaravan *g) {
    int minutes=leg_duration(w,g);
    g->road_camp_step=0;
    g->road_minutes=g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD?minutes:0;
    return minutes;
}
static int step_minutes(const MacroWorld *w,const QlcgCaravan *g) {
    return g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD && g->road_minutes>0?g->road_minutes:leg_duration(w,g);
}

static QlcgLotEntry *local_site(const MacroWorld *w,int cx,int cz) {
    if (!w || !w->caravan_sites || !w->opt.artificial_enabled || !qlcg_claims_canonical(w,&cx,cz)) return NULL;
    for (QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if (s->cx==cx && s->cz==cz) return s;
    return NULL;
}

const QlcgLot *qlcg_caravan_site(const MacroWorld *w,int cx,int cz) {
    const QlcgLotEntry *s=local_site(w,cx,cz);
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
    return local_site(w,cx,cz);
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

static void strike(MacroWorld *w,int faction) {
    QlcgLotEntry **at=&w->caravan_sites;
    while (*at && ((*at)->faction!=faction || (*at)->expedition)) at=&(*at)->next;
    if (*at) {
        QlcgLotEntry *site=*at;
        *at=site->next;
        free(site->lot.parts);free(site);
        w->caravan_revision++;
    }
}

void qlcg_caravan_free_sites(MacroWorld *w) {
    while (w->caravan_sites) {
        QlcgLotEntry *site=w->caravan_sites;
        w->caravan_sites=site->next;
        free(site->lot.parts);free(site);
    }
}

static const char *const default_tents[]={
    "tent_0001","tent_0005","tent_0006","tent_0007","tent_0002","tent_0003","tent_0004"
};

int qlcg_caravan_default_tent(uint32_t seed) {
    return qlcg_lot_style_find(default_tents[(seed>>8)%(sizeof(default_tents)/sizeof(*default_tents))]);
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

static void unpack_carried_flag(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    QlcgDollLifeResident *leader=qlcg_doll_member(w,camp->faction_id,g->leader_id);
    if (g->packed_flag && leader) {
        Inventory *bag=leader_bag(w,leader);
        if (pack_one_flag(bag)) {leader->inventory=*bag;g->packed_flag=false;}
    }
}

static void cancel_center(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    if (!g->center_paid) return;
    const TerritoryFaction *origin=w->factions+camp->faction_id;
    int room=QLCG_CIV_RESOURCE_MAX-qlcg_civ_materials(w,origin);
    qlcg_civ_materials_change(w,origin,qlcg_clampi(g->center_paid,0,room));
    g->center_paid=0;g->center_complete_day=0;
    QlcgLotEntry *s=local_site(w,g->cx,g->cz);
    if (s && s->faction==camp->faction_id) {
        s->lot.flag_phase=QLCG_FLAG_BARE;s->lot.flag_complete_day=0;
        s->lot.revision=++w->caravan_revision;
    }
    camp->revision++;
}

static void pack_site(MacroWorld *w,QlcgDollLifeCamp *camp) {
    QlcgCaravan *g=&camp->caravan;
    if (g->phase!=CARAVAN_CAMPED) return;
    cancel_center(w,camp);
    if (local_site(w,g->cx,g->cz)) {
        strike(w,camp->faction_id);
        g->packed_flag=true;
        unpack_carried_flag(w,camp);
    }
    g->flag_x=0;g->flag_z=0;g->travel_steps=0;
    camp->revision++;
}

static QlcgDollLifeResident *elect(QlcgDollLifeCamp *camp,uint32_t members,Inventory *prepared) {
    QlcgDollLifeResident *best=NULL;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (best && !(qlcg_doll_named(r) && !qlcg_doll_named(best)) &&
            !(qlcg_doll_named(r)==qlcg_doll_named(best) && r->will>best->will)) continue;
        if (prepared) {
            Inventory next=r->inventory;
            if (!grant_flag(&next)) continue;
            *prepared=next;
        }
        best=r;
    }
    return best;
}

static void appoint(MacroWorld *w,QlcgDollLifeCamp *camp,QlcgDollLifeResident *best) {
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

void qlcg_caravan_end_for_takeover(MacroWorld *w,QlcgDollLifeCamp *camp) {
    strike(w,camp->faction_id);
    camp->caravan=(QlcgCaravan){0};
    camp->revision++;
}

void qlcg_caravan_remove(MacroWorld *w,QlcgDollLifeCamp *camp,uint32_t slots,bool broken) {
    QlcgCaravan *g=&camp->caravan;
    uint32_t lost=g->members&slots;
    if (!lost) return;
    if (lost==g->members && g->phase==CARAVAN_CAMPED) pack_site(w,camp);
    g->members&=~lost;
    if (!g->members) {
        if (g->packed_flag) qlcg_civ_warehouse_add(w,w->factions+camp->faction_id,INV_ITEM_FLAG,1,0,false);
        strike(w,camp->faction_id);*g=(QlcgCaravan){0};
    } else {
        int penalty=broken?LOSS_WILL*member_count(lost):0;
        bool leader=false;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            r->will=(uint16_t)(r->will>penalty?r->will-penalty:0);
            r->will_shock=(uint16_t)qlcg_clampi(r->will_shock+penalty,0,QLCG_LIFE_NEED_MAX);
            if (r->id==g->leader_id) leader=true;
        }
        if (!leader) {
            QlcgDollLifeResident *next=elect(camp,g->members,NULL);
            QlcgDollLifeResident *previous=qlcg_doll_member(w,camp->faction_id,g->leader_id);
            InventoryPosition flag;
            if (next && previous && !previous->controlled && flag_position(&previous->inventory,&flag)) {
                Inventory next_inventory=next->inventory;
                InventoryPosition existing;
                if (!flag_position(&next_inventory,&existing) && grant_flag(&next_inventory) &&
                    inventory_discard(&previous->inventory,flag)) next->inventory=next_inventory;
            }
            appoint(w,camp,next);
        }
    }
    camp->revision++;
}

static void set_goal(QlcgCaravan *g,int phase,const TerritoryFaction *f,int64_t now) {
    g->phase=(uint8_t)phase;g->goal_x=f->cx;g->goal_z=f->cz;
    memcpy(g->destination,f->uid,sizeof(g->destination));
    g->cursor=g->length=0;g->next_minute=now+CARAVAN_STEP_MINUTES;
}

static void return_home(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    if (!camp->caravan.members) return;
    if (camp->caravan.cave_mode==DOLL_CAVE_TRAVEL) camp->caravan.cave_mode=DOLL_CAVE_NONE;
    else if (camp->caravan.cave_mode) camp->caravan.cave_mode=DOLL_CAVE_EXIT;
    pack_site(w,camp);
    set_goal(&camp->caravan,CARAVAN_HOME,&w->factions[camp->faction_id],now);
}

void qlcg_caravan_recall(MacroWorld *w,QlcgDollLifeCamp *camp) {
    return_home(w,camp,journey_minute(w));
}

int qlcg_caravan_role(const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *r) {
    if(!camp || r->slot>=QLCG_LIFE_RESIDENTS || !(camp->caravan.members&(1u<<r->slot))) return r->role;
    const QlcgCaravan *party=&camp->caravan;
    if(r->id==party->leader_id) return DOLL_ROLE_CARAVAN_LEAD;
    int role=DOLL_ROLE_CARAVAN_SCOUT;
    for(int i=0;i<r->slot;i++)
        if((party->members&(1u<<i)) && camp->residents[i].id!=party->leader_id && role<DOLL_ROLE_CARAVAN_CRAFT)
            role++;
    return role;
}

const char *qlcg_caravan_role_key(int role) {
    static const char *const keys[]={"caravan.role.leader","caravan.role.scout","caravan.role.guard","caravan.role.craft"};
    return role>=DOLL_ROLE_CARAVAN_LEAD && role<=DOLL_ROLE_CARAVAN_CRAFT?keys[role-DOLL_ROLE_CARAVAN_LEAD]:NULL;
}

bool qlcg_caravan_camp_pose(const MacroWorld *w,const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *resident,
                            const QlcgDollType *type,double unix_ms,QlcgDollAIResult *pose) {
    const QlcgCaravan *party=&camp->caravan;
    if(party->phase!=CARAVAN_CAMPED || party->cave_mode || !type || !qlcg_caravan_role_key(type->role)) return false;
    if (qlcg_doll_work_blocked(resident)) return false;
    unsigned side=(unsigned)(type->role-DOLL_ROLE_CARAVAN_LEAD)+(party->seed>>16);
    return qlcg_doll_expedition_pose(w,w->factions+camp->faction_id,type,resident->id,unix_ms,
        (party->cx+.5f)*CHUNK_SIZE,qlcg_lot_tent_half(party->tent_style)+2,side,pose);
}

static const QlcgCaveVisit *party_tunnel(const MacroWorld *w,QlcgCaravan *g) {
    const QlcgTunnelShortcut *edge=g->tunnels+g->cursor;
    if (g->tunnel_cx!=g->cx || g->tunnel_cz!=g->cz || g->tunnel_edge.id!=edge->id ||
        g->tunnel_edge.kind!=edge->kind || g->tunnel_edge.portal!=edge->portal || g->tunnel_edge.road!=edge->road ||
        g->tunnel_edge.cx!=edge->cx || g->tunnel_edge.cz!=edge->cz ||
        g->cave_surface!=w->surface_revision || g->cave_delta!=w->delta_version ||
        (!g->tunnel_path.count && g->tunnel_ore_revision!=w->cave_deposit_revision)) {
        g->tunnel_cx=g->cx;g->tunnel_cz=g->cz;g->tunnel_edge=*edge;
        g->cave_surface=w->surface_revision;g->cave_delta=w->delta_version;
        g->tunnel_ore_revision=w->cave_deposit_revision;
        if (!qlcg_cave_tunnel_path(w,g->cx,g->cz,edge,&g->tunnel_path) ||
            !qlcg_cave_visit_valid(w,&g->tunnel_path)) g->tunnel_path.count=0;
    }
    return g->tunnel_path.count?&g->tunnel_path:NULL;
}

static bool tunnel_stride(const MacroWorld *w,const QlcgCaveVisit *path,float t,float dt,
                          CavePoint *feet,CavePoint *step,float *yaw) {
    if (!qlcg_cave_visit_pose(w,path,t,feet)) return false;
    CavePoint ahead;
    *step=(CavePoint){0};
    if (qlcg_cave_visit_pose(w,path,t+dt,&ahead)) {
        float dx=ahead.x-feet->x;
        if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
        *step=(CavePoint){dx,ahead.y-feet->y,ahead.z-feet->z};
        if (dx || step->z) *yaw=atan2f(dx,step->z);
    }
    return true;
}

static void position_party(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now,bool detailed) {
    QlcgCaravan *g=&camp->caravan;
    bool moving=g->cursor<g->length && g->phase!=CARAVAN_CAMPED;
    g->pose_minute=now;
    float x=(g->cx+.5f)*CHUNK_SIZE,z=(g->cz+.5f)*CHUNK_SIZE,yaw=0;
    float ground=0;
    bool cave_feet=false;
    CavePoint point,next,cave_step={0};
    const QlcgCaveVisit *tunnel=NULL;
    float progress=0,tick=0;
    if (g->cave_mode && g->cave_mode!=DOLL_CAVE_TRAVEL) {
        const QlcgCaveVisit *visit=&g->cave_visit;
        const CavePoint *entry=visit->points;
        float dx=entry->x-x,dz=entry->z-z;
        if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
        float approach=hypotf(dx,dz);
        bool exiting=g->cave_mode==DOLL_CAVE_EXIT || g->cave_mode==DOLL_CAVE_EXIT_TO_MINE;
        moving=exiting || g->cave_distance<approach+visit->length-.001f;
        if (g->cave_distance>=approach && qlcg_cave_visit_pose(w,visit,
            qlcg_clampf((g->cave_distance-approach)/visit->length,0,1),&point)) {
            x=point.x;z=point.z;ground=point.y;cave_feet=true;
            if (!moving && g->cave_mode==DOLL_CAVE_MINE) {
                dx=visit->ore_point.x-x;dz=visit->ore_point.z-z;
                if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
            } else if (moving && qlcg_cave_visit_pose(w,visit,qlcg_clampf((g->cave_distance-approach+
                (exiting?-CARAVAN_CAVE_SPEED:CARAVAN_CAVE_SPEED))/visit->length,0,1),&next)) {
                dx=next.x-x;dz=next.z-z;
                if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
                cave_step=(CavePoint){dx,next.y-ground,dz};
                if (exiting) {dx=-dx;dz=-dz;}
            }
        } else if (approach>.001f) {
            float t=qlcg_clampf(g->cave_distance/approach,0,1);
            x+=dx*t;z+=dz*t;
        }
        yaw=atan2f(dx,dz)+(exiting?QLCG_PI:0);
    } else if (moving && g->directions[g->cursor]==CARAVAN_TUNNEL) {
        tunnel=party_tunnel(w,g);
        tick=1.f/step_minutes(w,g);
        progress=qlcg_clampf(1.f-(g->next_minute-now)*tick,0,1);
        if (tunnel && tunnel_stride(w,tunnel,progress,tick,&point,&cave_step,&yaw)) {
            x=point.x;z=point.z;ground=point.y;cave_feet=true;
        }
    } else if(moving && g->directions[g->cursor]==CARAVAN_ROAD) {
        RoadPoint pos;
        float t=1.f-(float)(g->next_minute-now)/step_minutes(w,g);
        if(qlcg_road_pose(w,g->roads+g->cursor,t,&pos,&yaw)) {x=(float)pos.x;z=(float)pos.z;}
    } else if (moving) {
        const int *dir=qlcg_claim_directions[g->directions[g->cursor]];
        float t=qlcg_clampf(1.f-(float)(g->next_minute-now)/CARAVAN_STEP_MINUTES,0,1);
        x+=dir[0]*CHUNK_SIZE*t;z+=dir[1]*CHUNK_SIZE*t;
        yaw=atan2f((float)dir[0],(float)dir[1]);
    }
    const TerritoryFaction *f=w->factions+camp->faction_id;
    if (!cave_feet && w->height) {
        if (detailed && w->decor_ready) qlcg_sample_surface_point(w,x,z,&ground,NULL,NULL,NULL,NULL,NULL,NULL,NULL);
        else ground=qlcg_sample_macro_height(w,x,z);
    }
    const float forward[]={1,2.8f,-2.7f,-.9f},lateral[]={0,-.55f,.7f,-.8f};
    float sn=sinf(yaw),cs=cosf(yaw);
    int followers=0;
    double unix_ms=((double)w->life_minute-(journey_minute(w)-now))*60000.;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        int rank=r->id==g->leader_id?0:++followers;
        if (r->controlled) continue;
        int role=qlcg_caravan_role(camp,r),index=role-DOLL_ROLE_CARAVAN_LEAD;
        const QlcgDollType *type=qlcg_doll_resident_type(w,f,r);
        float along=rank<4?forward[index]:-3.4f-1.3f*((rank-4)/2);
        float side=rank<4?lateral[index]:(rank%2?.85f:-.85f);
        QlcgDollAIResult sample={.x=along*sn+side*cs,.z=along*cs-side*sn,
            .yaw=yaw,.state=moving?DOLL_STATE_WALK:DOLL_STATE_IDLE,.moving=moving};
        if(g->phase==CARAVAN_CAMPED) {
            QlcgDollAIResult pose;
            if(qlcg_caravan_camp_pose(w,camp,r,type,unix_ms,&pose)) sample=pose;
        }
        float spread=cave_feet?.20f:1.f;
        float member_ground=ground;
        r->cave_step=cave_step;
        r->wx=x+(sample.x-(cave_feet?sn:0))*spread;
        r->wz=z+(sample.z-(cave_feet?cs:0))*spread;
        if (cave_feet && tunnel && rank>0) {
            float behind=progress-1.7f*rank/tunnel->length;
            if (tunnel_stride(w,tunnel,behind,tick,&point,&r->cave_step,&sample.yaw)) {
                r->wx=point.x;r->wz=point.z;member_ground=point.y;
            }
        }
        if (!qlcg_world_flat(w) && w->circumference>0) r->wx=remainderf(r->wx,w->circumference);
        r->x=r->wx-f->wx;r->z=r->wz-f->wz;
        r->eye_y=member_ground+qlcg_doll_body_height(qlcg_doll_body(r,type))*.94f;
        r->yaw=sample.yaw;r->moving=sample.moving;
        r->indoor=cave_feet && !moving && g->cave_mode!=DOLL_CAVE_TRAVEL;
        r->cave_feet=cave_feet;r->cave_y=member_ground;
        r->routine_state=(uint8_t)sample.state;r->routine_motion=sample.motion;
        if (!moving && g->cave_mode==DOLL_CAVE_MINE) r->routine_state=DOLL_STATE_CRAFT;
    }
    if (cave_feet && f->is_player) qlcg_cave_discover_at(w,x,ground+1.2f,z);
}

static float cave_approach(const MacroWorld *w,const QlcgCaravan *g) {
    const CavePoint *entry=g->cave_visit.points;
    float dx=entry->x-(g->cx+.5f)*CHUNK_SIZE;
    if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
    return hypotf(dx,entry->z-(g->cz+.5f)*CHUNK_SIZE);
}

static bool start_visit(const MacroWorld *w,QlcgCaravan *g,bool mine,int64_t now) {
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

static bool seek_mine(const MacroWorld *w,QlcgCaravan *g,int64_t now) {
    bool nearby=start_visit(w,g,true,now);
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
        g->next_minute=now+begin_leg(w,g);
        return true;
    }
    return nearby;
}

static bool as_cave_party(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now,bool detailed,bool storm) {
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
            position_party(w,camp,now,detailed);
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
                position_party(w,camp,now,detailed);
                return true;
            }
            g->cave_mode=DOLL_CAVE_NONE;
            position_party(w,camp,now,detailed);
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
            position_party(w,camp,now,detailed);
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
    position_party(w,camp,now,detailed);
    return true;
}

static QlcgCaravanDispatch form(MacroWorld *w,int id,uint32_t seed,int tent,int provisions,bool detailed,int64_t now) {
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
    QlcgDollLifeResident *preferred=elect(camp,named,&prepared);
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
    party.next_minute=now+begin_leg(w,&party);
    if (detailed && stores.energy<member_count(party.members)*4 &&
        !qlcg_doll_cave_weather(w,party.cx,party.cz,w->life_minute,NULL)) seek_mine(w,&party,now);
    if (!campsite) {
        if (!party.cave_mode) return CARAVAN_NO_ROUTE;
        party.phase=CARAVAN_HOME;party.goal_x=f->cx;party.goal_z=f->cz;
        memcpy(party.destination,f->uid,sizeof(party.destination));
    }
    party.cave_minute=now;
    if (provisions<0) {
        int target=member_count(party.members)*(party.wagon?14:9);
        provisions=stores.food<target?stores.food:target;
    }
    if (provisions>stores.food) return CARAVAN_NO_FOOD;
    QlcgDollLifeResident *leader=elect(camp,party.members,&prepared);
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
    appoint(w,camp,leader);
    position_party(w,camp,now,detailed);
    camp->revision++;
    return CARAVAN_SENT;
}

QlcgCaravanDispatch qlcg_caravan_dispatch(MacroWorld *w,int id,int tent_style) {
    return qlcg_caravan_dispatch_with_food(w,id,tent_style,0);
}
QlcgCaravanDispatch qlcg_caravan_dispatch_with_food(MacroWorld *w,int id,int tent_style,int food) {
    if (food<0) return CARAVAN_NO_FOOD;
    if (!w || !w->opt.artificial_enabled || !w->chunk_claims || id<0 || id>=w->faction_count ||
        !qlcg_faction_has_territory(w->factions+id) || !w->factions[id].is_player) return CARAVAN_UNAVAILABLE;
    int64_t now=journey_minute(w);
    uint64_t minute=(uint64_t)now;
    uint32_t seed=qlcg_hash_str(w->factions[id].uid)^qlcg_hash_u32((uint32_t)minute)^(uint32_t)(minute>>32);
    for (int attempt=0;attempt<4;attempt++) {
        seed=qlcg_hash_u32(seed+0x768c19b3u);
        QlcgCaravanDispatch result=form(w,id,seed,tent_style,food,true,now);
        if (result!=CARAVAN_NO_ROUTE) return result;
    }
    return CARAVAN_NO_ROUTE;
}

static bool accepts(const MacroWorld *w,const TerritoryFaction *f,int size) {
    QlcgCivEconomySnapshot economy;
    return qlcg_faction_has_territory(f) && qlcg_civ_economy_snapshot(w,f,&economy) &&
        economy.population+size<=economy.capacity;
}

static const TerritoryFaction *nearest_host(const MacroWorld *w,const QlcgDollLifeCamp *camp) {
    const QlcgCaravan *g=&camp->caravan;
    const TerritoryFaction *best=NULL;
    double shortest=INFINITY;
    int size=member_count(g->members);
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || i==camp->faction_id) continue;
        double dx=(double)f->cx-g->cx,dz=(double)f->cz-g->cz;
        if (!qlcg_world_flat(w) && w->equator_chunks>0) dx=remainder(dx,w->equator_chunks);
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

static void arrive(MacroWorld *w,QlcgDollLifeCamp *source,QlcgDollLifeCamp *dest,const int *slots,uint32_t controlled) {
    uint32_t members=source->caravan.members;
    TerritoryFaction *origin=w->factions+source->faction_id,*host=w->factions+dest->faction_id;
    unpack_carried_flag(w,source);
    if (source->caravan.packed_flag && !qlcg_civ_warehouse_add(w,host,INV_ITEM_FLAG,1,0,false)) return;
    strike(w,source->faction_id);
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
            if (!qlcg_world_flat(w) && w->circumference>0) r->x=remainderf(r->x,w->circumference);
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

static bool join(MacroWorld *w,QlcgDollLifeCamp *source) {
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
    arrive(w,source,dest,slots,0);return true;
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

static bool found(MacroWorld *w,QlcgDollLifeCamp *source,QlcgDollLifeResident *leader,float wx,float wz) {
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
    arrive(w,source,dest,slots,new_ref.id);
    w->territory_revision++;
    qlcg_civ_economy_update(w,w->last_civ_day,w->last_civ_day,false);
    return true;
}

static void record_visit(MacroWorld *w,const QlcgDollLifeCamp *camp,int64_t at) {
    const QlcgCaravan *g=&camp->caravan;
    QlcgCivTerritory visit;
    if (qlcg_civ_jurisdiction_at(w,g->cx,g->cz,&visit) &&
        (visit.owner!=w || visit.faction->id!=camp->faction_id))
        qlcg_governance_contact(w,w->factions+camp->faction_id,(MacroWorld *)visit.owner,visit.faction,
            qlcg_doll_game_day(w->life_minute-(journey_minute(w)-at)),0);
}

/* 仅记入名册，建成才入领地 */
static bool pitch(MacroWorld *w,QlcgDollLifeCamp *camp,int cx,int cz,float x,float z,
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

static bool pitch_along_route(MacroWorld *w,QlcgDollLifeCamp *camp,int cx,int cz,bool destination,int64_t at) {
    QlcgCaravan *g=&camp->caravan;
    QlcgDollLifeResident *r=qlcg_doll_member(w,camp->faction_id,g->leader_id);
    InventoryPosition pos={0};
    if (!r || (!g->packed_flag && !flag_position(&r->inventory,&pos))) return false;
    int stay=destination?(1+(g->seed>>5)%3)*DAY_MINUTES:CAMP_REST_MINUTES;
    return pitch(w,camp,cx,cz,qlcg_lot_tent_half(g->tent_style)+1.f,0,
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
    if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
    if (!isfinite(dx) || !isfinite(dz) || hypotf(dx,dz)>CARAVAN_FLAG_REACH) return false;
    int cx=(int)floorf(wx/CHUNK_SIZE),cz=(int)floorf(wz/CHUNK_SIZE);
    float x=wx-(cx+.5f)*CHUNK_SIZE,z=wz-(cz+.5f)*CHUNK_SIZE;
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    if (!pitch(w,camp,cx,cz,x,z,camp->caravan.phase,journey_minute(w)+CAMP_REST_MINUTES,
               hand_bag,(InventoryPosition){.slot=hand})) return false;
    *out=qlcg_doll_ref(w,id,leader_id);
    record_visit(w,camp,journey_minute(w));
    position_party(w,camp,journey_minute(w),true);
    return true;
}

static void resume_route(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (g->resume_phase==CARAVAN_CAMPED) {return_home(w,camp,now);return;}
    pack_site(w,camp);
    g->phase=g->resume_phase;g->next_minute=now;g->cave_minute=now;
    if (g->cave_mode) g->cave_mode=DOLL_CAVE_EXIT;
}

bool qlcg_caravan_can_build_center(const MacroWorld *w,const QlcgDollLifeCamp *camp) {
    if (!w || !camp) return false;
    const QlcgCaravan *g=&camp->caravan;
    const QlcgLotEntry *s=local_site(w,g->cx,g->cz);
    QlcgCivTerritory host;
    if (!s || s->faction!=camp->faction_id || !g->members || g->phase!=CARAVAN_CAMPED ||
        qlcg_civ_territory_at(w,g->cx,g->cz,&host) || qlcg_district_owner(w,g->cx,g->cz)>=0 ||
        qlcg_lot_local(w,g->cx,g->cz)) return false;
    return qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style);
}

static bool start_center(MacroWorld *w,QlcgDollLifeCamp *camp,double day) {
    QlcgCaravan *g=&camp->caravan;
    if (g->center_paid || g->cave_mode || !qlcg_caravan_can_build_center(w,camp)) return false;
    int cost=qlcg_community_center_build_cost();
    if (cost<=0 || !qlcg_civ_materials_change(w,w->factions+camp->faction_id,-cost)) return false;
    g->center_paid=cost;g->center_complete_day=day+1.;
    QlcgLotEntry *s=local_site(w,g->cx,g->cz);
    s->lot.flag_phase=QLCG_FLAG_BUILDING;s->lot.flag_complete_day=g->center_complete_day;
    s->lot.revision=++w->caravan_revision;camp->revision++;
    return true;
}

bool qlcg_caravan_camp_action(MacroWorld *w,int faction,int cx,int cz,QlcgDollRef actor,bool build) {
    QlcgLotEntry *s=local_site(w,cx,cz);
    if (!s || s->faction!=faction || !qlcg_doll_ref_equal(&actor,&w->active_host)) return false;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,w->life_minute*60000.);
    QlcgDollLifeResident *r=qlcg_doll_member(w,faction,actor.id);
    if (!camp || !r || !r->controlled || qlcg_doll_work_blocked(r) || camp->caravan.phase!=CARAVAN_CAMPED ||
        camp->caravan.leader_id!=actor.id || strcmp(actor.camp_uid,camp->faction_uid)) return false;
    if (build) return start_center(w,camp,w->life_minute/(double)DAY_MINUTES);
    resume_route(w,camp,journey_minute(w));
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
                cancel_center(w,camp);g->next_minute=journey_minute(w)+CAMP_REST_MINUTES;
            } else resume_route(w,camp,journey_minute(w));
            continue;
        }
        if (day<g->center_complete_day) continue;
        QlcgDollLifeResident *leader=qlcg_doll_member(w,camp->faction_id,g->leader_id);
        if (leader) found(w,camp,leader,(g->cx+.5f)*CHUNK_SIZE+g->flag_x,(g->cz+.5f)*CHUNK_SIZE+g->flag_z);
    }
}

/* 沿长公路按游标分段选址 */
static bool road_stop(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (g->cave_mode || g->cursor>=g->length || g->directions[g->cursor]!=CARAVAN_ROAD || g->road_minutes<=0) return false;
    RoadLeg *leg=g->roads+g->cursor;
    double chunks=fabs(leg->end-leg->start)/CHUNK_SIZE;
    if (chunks<=1 || !isfinite(chunks)) return false;
    int64_t start=g->next_minute-g->road_minutes;
    int first=qlcg_clampi(CAMP_TRAVEL_STEPS-g->travel_steps,1,CAMP_TRAVEL_STEPS);
    int scans=0;
    for (int i=first>g->road_camp_step?first:g->road_camp_step+1;i<chunks && scans<CARAVAN_ROUTE_MAX;i++,scans++) {
        int64_t at=start+(int64_t)ceil(g->road_minutes*i/chunks);
        if (at>now) break;
        g->road_camp_step=i;
        RoadPoint p;
        if (!qlcg_road_pose(w,leg,(float)(i/chunks),&p,NULL)) continue;
        int cx=(int)floor(p.x/CHUNK_SIZE),cz=(int)floor(p.z/CHUNK_SIZE);
        if (!qlcg_claims_canonical(w,&cx,cz) || (cx==g->cx && cz==g->cz) ||
            (cx==g->goal_x && cz==g->goal_z)) continue;
        if (pitch_along_route(w,camp,cx,cz,false,at)) {record_visit(w,camp,at);return true;}
    }
    return false;
}

static bool site_still_allowed(const MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    uint32_t farms=qlcg_civ_farms_revision(w);
    if (g->checked_minute==now && g->checked_surface==w->surface_revision && g->checked_delta==w->delta_version &&
        g->checked_territory==w->territory_revision && g->checked_claim==w->claim_revision &&
        g->checked_farms==farms) return true;
    g->checked_surface=w->surface_revision;g->checked_delta=w->delta_version;
    g->checked_minute=now;g->checked_territory=w->territory_revision;g->checked_claim=w->claim_revision;g->checked_farms=farms;
    return qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style);
}

void qlcg_caravans_revalidate(MacroWorld *w) {
    for (QlcgLotEntry *site=w->caravan_sites,*next;site;site=next) {
        next=site->next;
        if (site->expedition || qlcg_territory_allows_camp(w,site->cx,site->cz,site->faction)) continue;
        QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,site->faction);
        if (camp) resume_route(w,camp,journey_minute(w));
    }
}

static void advance(MacroWorld *w,QlcgDollLifeCamp *camp,bool detailed,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (g->phase==CARAVAN_CAMPED && local_site(w,g->cx,g->cz) &&
        !site_still_allowed(w,camp,now))
        resume_route(w,camp,now);
    if (g->center_paid) return;
    if (g->packed_flag) unpack_carried_flag(w,camp);
    if (party_paused(w,camp)) {
        if (now>g->cave_minute) {
            int64_t pause=now-g->cave_minute;
            g->next_minute+=pause;
            if (g->cave_until) g->cave_until+=pause;
        }
        g->cave_minute=now;
        g->heated=false;
        g->storm=false;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            if (!r->controlled) {r->moving=false;r->routine_state=DOLL_STATE_IDLE;}
        }
        return;
    }
    if(g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD) {
        int edge=g->roads[g->cursor].edge;
        if(!w->roads || (unsigned)edge>=(unsigned)w->roads->edges_used || w->roads->edges[edge].retired) {
            for(int i=0;i<QLCG_LIFE_RESIDENTS;i++) if((g->members&(1u<<i)) && camp->residents[i].id==g->leader_id) {
                int cx=(int)floor(camp->residents[i].wx/CHUNK_SIZE),cz=(int)floor(camp->residents[i].wz/CHUNK_SIZE);
                if(qlcg_claims_canonical(w,&cx,cz)) {g->cx=cx;g->cz=cz;}
                break;
            }
            g->length=g->cursor=0;g->road_minutes=g->road_camp_step=0;g->next_minute=now;
        }
    }
    int64_t unix_minute=w->life_minute-(journey_minute(w)-now);
    bool storm=false;
    if (g->cave_mode || now>=g->cave_search_minute || g->energy) {
        float temperature;
        storm=qlcg_doll_cave_weather(w,g->cx,g->cz,unix_minute,&temperature);
        float wx=(g->cx+.5f)*CHUNK_SIZE;
        int offset=qlcg_world_flat(w)||w->circumference<=0?0:qlcg_timezone_offset_min(wx,w->circumference);
        int clock=(int)((unix_minute+offset)%DAY_MINUTES+DAY_MINUTES)%DAY_MINUTES;
        int day=(int)(now/DAY_MINUTES);
        bool heat=temperature<10.f || (g->phase==CARAVAN_CAMPED && (clock<360 || clock>=1200));
        if (g->energy_day!=day+1) g->heated=false;
        if (heat && g->energy>0 && g->energy_day!=day+1) {
            g->energy=qlcg_clampi(g->energy-member_count(g->members),0,QLCG_CIV_RESOURCE_MAX);
            g->energy_day=day+1;g->heated=true;
        }
    }
    g->storm=storm;
    if (g->cave_mode && g->cave_mode!=DOLL_CAVE_TRAVEL && as_cave_party(w,camp,now,detailed,storm)) return;
    g->cave_minute=now;
    bool boundary=g->cursor==g->length || now<=g->next_minute-step_minutes(w,g);
    if (detailed && boundary && !g->cave_mode && now>=g->cave_search_minute) {
        g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
        bool mine=!storm && g->phase==CARAVAN_CAMPED && !g->mined && g->energy<member_count(g->members)*4;
        bool shelter=storm && g->phase!=CARAVAN_CAMPED;
        if ((shelter || mine) && start_visit(w,g,mine,now)) {
            position_party(w,camp,now,detailed);
            return;
        }
    }
    if (g->phase==CARAVAN_CAMPED) {
        if (now<g->next_minute) {
            if (detailed && g->pose_minute!=now) position_party(w,camp,now,true);
            return;
        }
        if (g->resume_phase!=CARAVAN_CAMPED) resume_route(w,camp,now);
        else {
            unsigned choice=qlcg_hash_u32(g->seed^0xc53f82a1u)%3;
            if (choice==0 && w->opt.flag_independence && qlcg_natural_center_terrain(w,g->cx,g->cz) &&
                start_center(w,camp,unix_minute/(double)DAY_MINUTES)) return;
            const TerritoryFaction *target=choice!=2?nearest_host(w,camp):NULL;
            if (target) {
                pack_site(w,camp);
                set_goal(g,CARAVAN_JOIN,target,now);
            } else return_home(w,camp,now);
        }
    }
    if (g->cursor==g->length && (g->cx!=g->goal_x || g->cz!=g->goal_z)) {
        if (now+CARAVAN_STEP_MINUTES<g->next_minute) return;
        if (!qlcg_caravan_route(w,g,false,detailed)) {
            if (g->phase!=CARAVAN_HOME) return_home(w,camp,now);
            else g->next_minute=now+DAY_MINUTES/4;
            position_party(w,camp,now,detailed);return;
        }
        g->next_minute=now+begin_leg(w,g);
    }
    /* 背景只走已缓存的一段，不回放离线期间的每一步。 */
    if (g->next_minute<now-(CARAVAN_ROUTE_MAX-1)*CARAVAN_STEP_MINUTES)
        g->next_minute=now-(CARAVAN_ROUTE_MAX-1)*CARAVAN_STEP_MINUTES;
    while (g->cursor<g->length) {
        if (road_stop(w,camp,now)) {position_party(w,camp,now,detailed);return;}
        if (now<g->next_minute) break;
        unsigned dir=g->directions[g->cursor];
        const QlcgTunnelShortcut *tunnel=g->tunnels+g->cursor;
        CavePoint end;
        const QlcgCaveVisit *path=dir==CARAVAN_TUNNEL?party_tunnel(w,g):NULL;
        RoadPoint road_end;
        bool pass=dir==CARAVAN_ROAD?qlcg_road_pose(w,g->roads+g->cursor,1,&road_end,NULL):dir==CARAVAN_TUNNEL?path && qlcg_cave_visit_pose(w,path,1.f,&end):
                                     qlcg_caravan_passage(w,g->cx,g->cz,dir,detailed);
        if (!pass) {
            if (g->cave_mode==DOLL_CAVE_TRAVEL) g->cave_mode=DOLL_CAVE_NONE;
            g->length=g->cursor=0;g->next_minute=now+CARAVAN_STEP_MINUTES;
            position_party(w,camp,now,detailed);return;
        }
        if(dir==CARAVAN_ROAD) {g->cx=(int)floor(road_end.x/CHUNK_SIZE);g->cz=(int)floor(road_end.z/CHUNK_SIZE);}
        else if (dir==CARAVAN_TUNNEL) {g->cx=tunnel->cx;g->cz=tunnel->cz;}
        else {g->cx+=qlcg_claim_directions[dir][0];g->cz+=qlcg_claim_directions[dir][1];}
        qlcg_claims_canonical(w,&g->cx,g->cz);
        int64_t arrival=g->next_minute;
        int walked=dir==CARAVAN_ROAD?(int)fmin(CAMP_TRAVEL_STEPS,ceil(fabs(g->roads[g->cursor].end-g->roads[g->cursor].start)/CHUNK_SIZE)):1;
        g->travel_steps=(uint8_t)qlcg_clampi(g->travel_steps+walked,0,CAMP_TRAVEL_STEPS);
        g->cursor++;g->next_minute+=begin_leg(w,g);
        record_visit(w,camp,arrival);
        if (g->cave_mode==DOLL_CAVE_TRAVEL && g->cx==g->cave_cx && g->cz==g->cave_cz) {
            g->cursor=g->length=0;
            g->cave_mode=DOLL_CAVE_MINE;g->cave_distance=0;g->cave_minute=now;
            position_party(w,camp,now,detailed);
            return;
        }
        if (detailed && storm && !g->cave_mode && g->phase!=CARAVAN_CAMPED && now>=g->cave_search_minute &&
            start_visit(w,g,false,now)) {
            g->next_minute=now+begin_leg(w,g);
            position_party(w,camp,now,detailed);
            return;
        }
        if (!g->cave_mode && (g->cx!=g->goal_x || g->cz!=g->goal_z) &&
            (g->travel_steps>=CAMP_TRAVEL_STEPS || storm) && pitch_along_route(w,camp,g->cx,g->cz,false,arrival)) {
            position_party(w,camp,now,detailed);return;
        }
    }
    if (g->cave_mode!=DOLL_CAVE_TRAVEL && g->cx==g->goal_x && g->cz==g->goal_z) {
        if (g->phase==CARAVAN_HOME) {arrive(w,camp,camp,NULL,0);return;}
        if (g->phase==CARAVAN_JOIN && join(w,camp)) return;
        if (g->phase==CARAVAN_OUTBOUND && pitch_along_route(w,camp,g->cx,g->cz,true,now)) {
            position_party(w,camp,now,detailed);return;
        }
        return_home(w,camp,now);
    }
    position_party(w,camp,now,detailed);
}

void qlcg_caravan_follow(MacroWorld *w,int focus,int cx,int cz,bool here) {
    for (int i=0;i<w->faction_count;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp || !camp->caravan.members) continue;
        int64_t dx=(int64_t)camp->caravan.cx-cx,dz=(int64_t)camp->caravan.cz-cz;
        if (!qlcg_world_flat(w) && w->equator_chunks>0) dx=(int64_t)remainder((double)dx,w->equator_chunks);
        if (i==focus || (here && llabs(dx)<=8 && llabs(dz)<=8 && dx*dx+dz*dz<=64))
            advance(w,qlcg_doll_roster(w,i,w->life_minute*60000.),true,journey_minute(w));
    }
}

void qlcg_caravans_day(MacroWorld *w,int day,int focus) {
    if (!w->chunk_claims || !w->opt.artificial_enabled) return;
    int64_t lag=w->life_minute-(int64_t)day*DAY_MINUTES;
    int64_t now=journey_minute(w)-(lag>0?lag:0);
    if (now<0) now=0;
    int count=w->faction_count;
    for (int i=0;i<count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active) continue;
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (camp && camp->caravan.members) {
            QlcgDollLifeCamp *source=qlcg_doll_roster(w,i,w->life_minute*60000.);
            /* 回放到期行程以结束途中休息 */
            for (int n=0;n<CARAVAN_ROUTE_MAX*2 && source->caravan.members && !source->caravan.center_paid &&
                 !source->caravan.cave_mode && !party_paused(w,source);n++) {
                int64_t at=source->caravan.next_minute;
                if (at>=now || at<source->caravan.cave_minute) break;
                advance(w,source,i==focus,at);
                if (source->caravan.next_minute<=at && source->caravan.phase!=CARAVAN_CAMPED) break;
            }
            if (source->caravan.members) advance(w,source,i==focus,now);
        } else {
            uint32_t seed=qlcg_hash_u32(qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)day));
            QlcgCivEconomySnapshot economy;
            if (seed%16==0 && qlcg_civ_economy_snapshot(w,f,&economy) &&
                economy.population>=economy.capacity && economy.population>=3)
                form(w,i,seed,qlcg_caravan_default_tent(seed),-1,i==focus,now);
        }
    }
}
