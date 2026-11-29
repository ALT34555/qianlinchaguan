#include "doll_caravan.h"
#include "doll_family.h"
#include "../world/faction_naming.h"
#include "../world/world_claims.h"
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

enum { DAY_MINUTES=1440, LOSS_WILL=100 };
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
    g->road_minutes=g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD?minutes:0;
    return minutes;
}
static int step_minutes(const MacroWorld *w,const QlcgCaravan *g) {
    return g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD && g->road_minutes>0?g->road_minutes:leg_duration(w,g);
}

const QlcgLot *qlcg_caravan_site(const MacroWorld *w,int cx,int cz) {
    if (!w || !w->caravan_sites || !w->opt.artificial_enabled || !qlcg_claims_canonical(w,&cx,cz)) return NULL;
    for (const QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if (s->cx==cx && s->cz==cz) return qlcg_claims_at(w,cx,cz)?NULL:&s->lot;
    return NULL;
}

static void strike(MacroWorld *w,int faction) {
    QlcgLotEntry **at=&w->caravan_sites;
    while (*at && (*at)->faction!=faction) at=&(*at)->next;
    if (*at) {
        QlcgLotEntry *site=*at;
        *at=site->next;
        free(site->lot.parts);free(site);
        w->caravan_revision++;
    }
}

void qlcg_caravan_free_sites(MacroWorld *w) {
    while (w->caravan_sites) strike(w,w->caravan_sites->faction);
}

static const char *const default_tents[]={
    "tent_0001","tent_0005","tent_0006","tent_0007","tent_0002","tent_0003","tent_0004"
};

int qlcg_caravan_default_tent(uint32_t seed) {
    return qlcg_lot_style_find(default_tents[(seed>>8)%(sizeof(default_tents)/sizeof(*default_tents))]);
}

int qlcg_caravan_legacy_tent(uint32_t seed) {
    return qlcg_lot_style_find(default_tents[(seed>>8)%4]);
}

bool qlcg_caravan_restore_site(MacroWorld *w,const QlcgDollLifeCamp *camp) {
    const QlcgCaravan *g=&camp->caravan;
    if (!g->members || g->phase!=CARAVAN_CAMPED) return true;
    for (const QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if (s->faction==camp->faction_id || (s->cx==g->cx && s->cz==g->cz)) return false;
    if (qlcg_lot_tent_half(g->tent_style)<=0) return false;
    QlcgLotEntry *site=calloc(1,sizeof(*site));
    if (!site || !qlcg_lot_preset(&site->lot,g->tent_style,g->seed,(g->seed>>16)%4)) {free(site);return false;}
    site->cx=g->cx;site->cz=g->cz;site->faction=camp->faction_id;
    site->next=w->caravan_sites;w->caravan_sites=site;
    w->caravan_revision++;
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

static bool grant_flag(Inventory *inv) {
    InventoryPosition position;
    if (flag_position(inv,&position) || inventory_add(inv,INV_ITEM_FLAG)) return true;
    for (int slot=INV_SLOT_MAIN_HAND;slot<=INV_SLOT_OFF_HAND;slot++) {
        if (inv->equipped[slot]) continue;
        inv->equipped[slot]=INV_ITEM_FLAG;
        if (inventory_validate(inv)) return true;
        inv->equipped[slot]=INV_ITEM_NONE;
    }
    return false;
}

void qlcg_caravan_issue_legacy_flag(QlcgDollLifeCamp *camp,Inventory *active_bag) {
    QlcgCaravan *g=&camp->caravan;
    if (!g->members || g->flag_issued) return;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((g->members&(1u<<i)) && camp->residents[i].id==g->leader_id) {
        QlcgDollLifeResident *r=camp->residents+i;
        Inventory *bag=r->controlled && active_bag?active_bag:&r->inventory;
        g->flag_issued=grant_flag(bag);
        if (g->flag_issued) camp->revision++;
        return;
    }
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

void qlcg_caravan_remove(MacroWorld *w,QlcgDollLifeCamp *camp,uint32_t slots,bool broken) {
    QlcgCaravan *g=&camp->caravan;
    uint32_t lost=g->members&slots;
    if (!lost) return;
    g->members&=~lost;
    if (!g->members) {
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
    strike(w,camp->faction_id);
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
    float center_x=(party->cx+.5f)*CHUNK_SIZE;
    int offset=qlcg_world_flat(w)||w->circumference<=0?0:qlcg_timezone_offset_min(center_x,w->circumference);
    QlcgDollCamp calendar={.culture=qlcg_culture_for_faction(w,w->factions+camp->faction_id)};
    float radius=qlcg_lot_tent_half(party->tent_style)+2;
    QlcgDollAIContext ctx={.resident_id=resident->id,.local_hour=unix_ms/3600000.+offset/60.,.work_available=true,
        .day_kind=qlcg_doll_camp_day_kind(&calendar,unix_ms,offset),.campfire={0,radius}};
    memcpy(ctx.home,type->home,sizeof(ctx.home));
    memcpy(ctx.work,type->work,sizeof(ctx.work));
    memcpy(ctx.via,type->via,sizeof(ctx.via));
    memcpy(ctx.facing,type->facing,sizeof(ctx.facing));
    memcpy(ctx.meeting,type->meeting,sizeof(ctx.meeting));
    if(!qlcg_doll_ai_sample(type,&ctx,pose)) *pose=(QlcgDollAIResult){.state=DOLL_STATE_IDLE};
    if(qlcg_doll_work_blocked(resident)) *pose=(QlcgDollAIResult){.state=DOLL_STATE_IDLE};
    /* 日程活动范围限定在帐院外侧。 */
    int side=(type->role-DOLL_ROLE_CARAVAN_LEAD+(party->seed>>16))&3;
    static const int axis[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    float tangent=qlcg_clampf(pose->x,-3.5f,3.5f),normal=qlcg_clampf(pose->z,-1,1)-radius;
    pose->x=axis[side][0]*tangent-axis[side][1]*normal;
    pose->z=axis[side][1]*tangent+axis[side][0]*normal;
    pose->yaw-=side*(QLCG_TAU*.25f);
    return true;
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
        const QlcgDollType *type=qlcg_doll_type_for(role,r->id);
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
        r->routine_state=(uint8_t)sample.state;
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
    if (tent<0 || tent>UINT8_MAX || qlcg_lot_tent_half(tent)<=0) return CARAVAN_UNAVAILABLE;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,id,w->life_minute*60000.);
    if (!camp) return CARAVAN_UNAVAILABLE;
    if (camp->caravan.members) return CARAVAN_AWAY;
    QlcgCaravan party={.cx=f->cx,.cz=f->cz,.seed=seed,.tent_style=(uint8_t)tent,.next_minute=now+CARAVAN_STEP_MINUTES};
    int slots[QLCG_LIFE_RESIDENTS],count=0;
    uint32_t named=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->id==f->leader_id || r->controlled || r->placed || r->cave_mode || !qlcg_doll_adult(r) ||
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
    camp->caravan.flag_issued=true;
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
        !w->factions[id].active || !w->factions[id].is_player) return CARAVAN_UNAVAILABLE;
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
    return f->active && qlcg_civ_economy_snapshot(w,f,&economy) &&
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
    if (!claim || claim->type!=QLCG_FLAG_CHUNK) return false;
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

static bool found(MacroWorld *w,QlcgDollLifeCamp *source,QlcgDollLifeResident *leader,
                  const Inventory *after_flag,float wx,float wz,bool player,QlcgDollRef *out) {
    const QlcgCaravan *g=&source->caravan;
    if (!qlcg_flag_site_can_claim(w,wx,wz)) return false;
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
    QlcgDollRef new_ref=qlcg_doll_ref(w,id,leader->id);
    bool indexed=player && ready && qlcg_doll_index(w,new_ref,true);
    if (!ready || (player && !indexed) || !qlcg_flag_site_claim(w,id,wx,wz)) {
        if (indexed) qlcg_doll_index(w,new_ref,false);
        if (dest && !existing) qlcg_doll_life_drop_camp(w,id);
        w->factions[id]=prior;w->faction_count=previous_count;
        return false;
    }
    leader->inventory=*after_flag;
    if (player) {
        transfer_player_faction(w,id);
        *out=new_ref;
    }
    qlcg_civ_economy_found(w,&w->factions[id],w->last_civ_day,0,0);
    qlcg_road_seed_town(w,&w->factions[id]);
    arrive(w,source,dest,slots,player?new_ref.id:0);
    w->territory_revision++;
    qlcg_civ_economy_update(w,w->last_civ_day,w->last_civ_day,false);
    return true;
}

bool qlcg_caravan_plant_flag(MacroWorld *w,int id,uint32_t leader_id,const Inventory *hand_bag,
                             InventorySlot hand,float wx,float wz,QlcgDollRef *out) {
    if (!w || !hand_bag || !out || !isfinite(wx) || !isfinite(wz) ||
        (hand!=INV_SLOT_MAIN_HAND && hand!=INV_SLOT_OFF_HAND) ||
        id<0 || id>=w->faction_count || !w->factions[id].active ||
        inventory_equipped(hand_bag,hand)!=INV_ITEM_FLAG || !qlcg_flag_site_can_claim(w,wx,wz)) return false;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,id,w->life_minute*60000.);
    QlcgDollLifeResident *leader=qlcg_doll_member(w,id,leader_id);
    if (!camp || !leader || !leader->controlled || !leader->placed || qlcg_doll_work_blocked(leader) ||
        leader->plane_x!=w->opt.plane_x || leader->plane_z!=w->opt.plane_z ||
        camp->caravan.leader_id!=leader_id || !(camp->caravan.members&(1u<<leader->slot))) return false;
    float dx=wx-leader->wx,dz=wz-leader->wz;
    if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference);
    if (!isfinite(dx) || !isfinite(dz) || hypotf(dx,dz)>CARAVAN_FLAG_REACH) return false;
    int cx=(int)floorf(wx/CHUNK_SIZE),cz=(int)floorf(wz/CHUNK_SIZE);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    for (const QlcgLotEntry *site=w->caravan_sites;site;site=site->next)
        if (site->cx==cx && site->cz==cz && site->faction!=id) return false;
    Inventory next=*hand_bag;
    if (!inventory_discard(&next,(InventoryPosition){.slot=hand})) return false;
    if (!found(w,camp,leader,&next,wx,wz,true,out)) return false;
    if (hand_bag==&w->inventory) w->inventory=next;
    return true;
}

static bool found_at_camp(MacroWorld *w,QlcgDollLifeCamp *camp) {
    const QlcgCaravan *g=&camp->caravan;
    if (!w->opt.flag_independence || !qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style)) return false;
    QlcgDollLifeResident *leader=qlcg_doll_member(w,camp->faction_id,g->leader_id);
    InventoryPosition flag;
    if (!leader || leader->controlled || !flag_position(&leader->inventory,&flag)) return false;
    if (!qlcg_natural_flag_terrain(w,g->cx,g->cz)) return false;
    Inventory next=leader->inventory;
    return inventory_discard(&next,flag) &&
        found(w,camp,leader,&next,(g->cx+.5f)*CHUNK_SIZE,(g->cz+.5f)*CHUNK_SIZE,false,NULL);
}

static void advance(MacroWorld *w,QlcgDollLifeCamp *camp,bool detailed,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (!g->flag_issued) {
        QlcgDollRef leader=qlcg_doll_ref(w,camp->faction_id,g->leader_id);
        Inventory *bag=qlcg_doll_ref_equal(&leader,&w->active_host)?w->active_host_inventory:NULL;
        qlcg_caravan_issue_legacy_flag(camp,bag);
    }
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
            g->length=g->cursor=0;g->road_minutes=0;g->next_minute=now;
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
        if (now<g->next_minute && g->checked_surface==w->surface_revision && g->checked_delta==w->delta_version &&
            !qlcg_claims_at(w,g->cx,g->cz) && !qlcg_lot_local(w,g->cx,g->cz)) {
            if(detailed && g->pose_minute!=now) position_party(w,camp,now,true);
            return;
        }
        bool suitable=qlcg_caravan_campsite(w,g->cx,g->cz,camp->faction_id,g->tent_style);
        g->checked_surface=w->surface_revision;g->checked_delta=w->delta_version;
        if (suitable && now<g->next_minute) {
            position_party(w,camp,now,detailed);
            return;
        }
        unsigned choice=qlcg_hash_u32(g->seed^0xc53f82a1u)%3;
        if (suitable && choice==0 && found_at_camp(w,camp)) return;
        const TerritoryFaction *target=choice!=2?nearest_host(w,camp):NULL;
        if (target) {
            strike(w,camp->faction_id);
            set_goal(g,CARAVAN_JOIN,target,now);
        } else return_home(w,camp,now);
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
    while (g->cursor<g->length && now>=g->next_minute) {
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
        g->cursor++;g->next_minute+=begin_leg(w,g);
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
    }
    if (g->cave_mode!=DOLL_CAVE_TRAVEL && g->cx==g->goal_x && g->cz==g->goal_z) {
        if (g->phase==CARAVAN_HOME) {arrive(w,camp,camp,NULL,0);return;}
        if (g->phase==CARAVAN_JOIN && join(w,camp)) return;
        if (g->phase==CARAVAN_OUTBOUND && qlcg_caravan_campsite(w,g->cx,g->cz,-1,g->tent_style)) {
            g->phase=CARAVAN_CAMPED;g->cursor=g->length=0;
            g->mined=false;
            g->checked_surface=w->surface_revision;g->checked_delta=w->delta_version;
            g->next_minute=now+(1+(g->seed>>5)%3)*DAY_MINUTES;
            if (qlcg_caravan_restore_site(w,camp)) {position_party(w,camp,now,detailed);return;}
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
            advance(w,qlcg_doll_roster(w,i,w->life_minute*60000.),i==focus,now);
        } else {
            uint32_t seed=qlcg_hash_u32(qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)day));
            QlcgCivEconomySnapshot economy;
            if (seed%16==0 && qlcg_civ_economy_snapshot(w,f,&economy) &&
                economy.population>=economy.capacity && economy.population>=3)
                form(w,i,seed,qlcg_caravan_default_tent(seed),-1,i==focus,now);
        }
    }
}
