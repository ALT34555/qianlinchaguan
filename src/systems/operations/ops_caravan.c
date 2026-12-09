#include "ops_caravan_internal.h"
#include "ops_hooks.h"
#include "systems/dolls/doll_cave.h"
#include "systems/civilization/world_governance.h"
#include "systems/civilization/world_civ_warehouse.h"
#include "systems/civilization/world_polity.h"
#include <limits.h>
#include "systems/dolls/doll_family.h"
#include "systems/civilization/faction_naming.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/settlement/world_town.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/chunk_types.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/road/world_road.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/calendar/calendar.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DAY_MINUTES=1440, LOSS_WILL=100, CAMP_TRAVEL_STEPS=3, CAMP_REST_MINUTES=120 };
enum { CAVE_SEARCH_MINUTES=30, CAVE_WORK_MINUTES=60 };
#define CARAVAN_CAVE_SPEED 2.4f
#define CARAVAN_FLAG_REACH 6.f

int64_t qlcg_caravan_journey_minute(const MacroWorld *w) {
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

int qlcg_caravan_begin_leg(const MacroWorld *w,QlcgCaravan *g) {
    int minutes=leg_duration(w,g);
    g->road_camp_step=0;
    g->road_minutes=g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD?minutes:0;
    return minutes;
}
static int step_minutes(const MacroWorld *w,const QlcgCaravan *g) {
    return g->cursor<g->length && g->directions[g->cursor]==CARAVAN_ROAD && g->road_minutes>0?g->road_minutes:leg_duration(w,g);
}

QlcgLotEntry *qlcg_caravan_local_site(const MacroWorld *w,int cx,int cz) {
    if (!w || !w->caravan_sites || !w->opt.artificial_enabled || !qlcg_claims_canonical(w,&cx,cz)) return NULL;
    for (QlcgLotEntry *s=w->caravan_sites;s;s=s->next)
        if (s->cx==cx && s->cz==cz) return s;
    return NULL;
}

void qlcg_caravan_strike_site(MacroWorld *w,int faction) {
    QlcgLotEntry **at=&w->caravan_sites;
    while (*at && ((*at)->faction!=faction || (*at)->expedition)) at=&(*at)->next;
    if (*at) {
        QlcgLotEntry *site=*at;
        *at=site->next;
        free(site->lot.parts);free(site);
        w->caravan_revision++;
    }
}


void qlcg_caravan_end_for_takeover(MacroWorld *w,QlcgDollLifeCamp *camp) {
    qlcg_caravan_strike_site(w,camp->faction_id);
    camp->caravan=(QlcgCaravan){0};
    camp->revision++;
}

void qlcg_caravan_remove(MacroWorld *w,QlcgDollLifeCamp *camp,uint32_t slots,bool broken) {
    QlcgCaravan *g=&camp->caravan;
    uint32_t lost=g->members&slots;
    if (!lost) return;
    if (lost==g->members && g->phase==CARAVAN_CAMPED) qlcg_caravan_pack_site(w,camp);
    g->members&=~lost;
    if (!g->members) {
        if (g->packed_flag) qlcg_civ_warehouse_add(w,w->factions+camp->faction_id,INV_ITEM_FLAG,1,0,false);
        qlcg_caravan_strike_site(w,camp->faction_id);*g=(QlcgCaravan){0};
    } else {
        int penalty=broken?LOSS_WILL*qlcg_caravan_member_count(lost):0;
        bool leader=false;
        for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
            QlcgDollLifeResident *r=camp->residents+i;
            r->will=(uint16_t)(r->will>penalty?r->will-penalty:0);
            r->will_shock=(uint16_t)qlcg_clampi(r->will_shock+penalty,0,QLCG_LIFE_NEED_MAX);
            if (r->id==g->leader_id) leader=true;
        }
        if (!leader) {
            QlcgDollLifeResident *next=qlcg_caravan_elect(camp,g->members,NULL);
            QlcgDollLifeResident *previous=qlcg_doll_member(w,camp->faction_id,g->leader_id);
            InventoryPosition flag;
            if (next && previous && !previous->controlled && qlcg_caravan_flag_position(&previous->inventory,&flag)) {
                Inventory next_inventory=next->inventory;
                InventoryPosition existing;
                if (!qlcg_caravan_flag_position(&next_inventory,&existing) && qlcg_caravan_grant_flag(&next_inventory) &&
                    inventory_discard(&previous->inventory,flag)) next->inventory=next_inventory;
            }
            qlcg_caravan_appoint(w,camp,next);
        }
    }
    camp->revision++;
}

void qlcg_caravan_set_goal(QlcgCaravan *g,int phase,const TerritoryFaction *f,int64_t now) {
    g->phase=(uint8_t)phase;g->goal_x=f->cx;g->goal_z=f->cz;
    memcpy(g->destination,f->uid,sizeof(g->destination));
    g->cursor=g->length=0;g->next_minute=now+CARAVAN_STEP_MINUTES;
}

void qlcg_caravan_return_home(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now) {
    if (!camp->caravan.members) return;
    if (camp->caravan.cave_mode==DOLL_CAVE_TRAVEL) camp->caravan.cave_mode=DOLL_CAVE_NONE;
    else if (camp->caravan.cave_mode) camp->caravan.cave_mode=DOLL_CAVE_EXIT;
    qlcg_caravan_pack_site(w,camp);
    qlcg_caravan_set_goal(&camp->caravan,CARAVAN_HOME,&w->factions[camp->faction_id],now);
}

void qlcg_caravan_recall(MacroWorld *w,QlcgDollLifeCamp *camp) {
    qlcg_caravan_return_home(w,camp,qlcg_caravan_journey_minute(w));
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
                dx=qlcg_world_dx_f(w,dx);
        *step=(CavePoint){dx,ahead.y-feet->y,ahead.z-feet->z};
        if (dx || step->z) *yaw=atan2f(dx,step->z);
    }
    return true;
}

void qlcg_caravan_position_party(MacroWorld *w,QlcgDollLifeCamp *camp,int64_t now,bool detailed) {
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
                dx=qlcg_world_dx_f(w,dx);
        float approach=hypotf(dx,dz);
        bool exiting=g->cave_mode==DOLL_CAVE_EXIT || g->cave_mode==DOLL_CAVE_EXIT_TO_MINE;
        moving=exiting || g->cave_distance<approach+visit->length-.001f;
        if (g->cave_distance>=approach && qlcg_cave_visit_pose(w,visit,
            qlcg_clampf((g->cave_distance-approach)/visit->length,0,1),&point)) {
            x=point.x;z=point.z;ground=point.y;cave_feet=true;
            if (!moving && g->cave_mode==DOLL_CAVE_MINE) {
                dx=visit->ore_point.x-x;dz=visit->ore_point.z-z;
                        dx=qlcg_world_dx_f(w,dx);
            } else if (moving && qlcg_cave_visit_pose(w,visit,qlcg_clampf((g->cave_distance-approach+
                (exiting?-CARAVAN_CAVE_SPEED:CARAVAN_CAVE_SPEED))/visit->length,0,1),&next)) {
                dx=next.x-x;dz=next.z-z;
                        dx=qlcg_world_dx_f(w,dx);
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
    double unix_ms=((double)w->life_minute-(qlcg_caravan_journey_minute(w)-now))*60000.;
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
        r->wx=qlcg_world_dx_f(w,r->wx);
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


void qlcg_caravan_record_visit(MacroWorld *w,const QlcgDollLifeCamp *camp,int64_t at) {
    const QlcgCaravan *g=&camp->caravan;
    QlcgCivTerritory visit;
    if (qlcg_civ_jurisdiction_at(w,g->cx,g->cz,&visit) &&
        (visit.owner!=w || visit.faction->id!=camp->faction_id))
        qlcg_governance_contact(w,w->factions+camp->faction_id,(MacroWorld *)visit.owner,visit.faction,
            qlcg_doll_game_day(w->life_minute-(qlcg_caravan_journey_minute(w)-at)),0);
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
        if (qlcg_caravan_pitch_along_route(w,camp,cx,cz,false,at)) {qlcg_caravan_record_visit(w,camp,at);return true;}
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

static void advance(MacroWorld *w,QlcgDollLifeCamp *camp,bool detailed,int64_t now) {
    QlcgCaravan *g=&camp->caravan;
    if (g->phase==CARAVAN_CAMPED && qlcg_caravan_local_site(w,g->cx,g->cz) &&
        !site_still_allowed(w,camp,now))
        qlcg_caravan_resume_route(w,camp,now);
    if (g->center_paid) return;
    if (g->packed_flag) qlcg_caravan_unpack_carried_flag(w,camp);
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
    int64_t unix_minute=w->life_minute-(qlcg_caravan_journey_minute(w)-now);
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
            g->energy=qlcg_clampi(g->energy-qlcg_caravan_member_count(g->members),0,QLCG_CIV_RESOURCE_MAX);
            g->energy_day=day+1;g->heated=true;
        }
    }
    g->storm=storm;
    if (g->cave_mode && g->cave_mode!=DOLL_CAVE_TRAVEL && qlcg_caravan_as_cave_party(w,camp,now,detailed,storm)) return;
    g->cave_minute=now;
    bool boundary=g->cursor==g->length || now<=g->next_minute-step_minutes(w,g);
    if (detailed && boundary && !g->cave_mode && now>=g->cave_search_minute) {
        g->cave_search_minute=now+CAVE_SEARCH_MINUTES;
        bool mine=!storm && g->phase==CARAVAN_CAMPED && !g->mined && g->energy<qlcg_caravan_member_count(g->members)*4;
        bool shelter=storm && g->phase!=CARAVAN_CAMPED;
        if ((shelter || mine) && qlcg_caravan_start_visit(w,g,mine,now)) {
            qlcg_caravan_position_party(w,camp,now,detailed);
            return;
        }
    }
    if (g->phase==CARAVAN_CAMPED) {
        if (now<g->next_minute) {
            if (detailed && g->pose_minute!=now) qlcg_caravan_position_party(w,camp,now,true);
            return;
        }
        if (g->resume_phase!=CARAVAN_CAMPED) qlcg_caravan_resume_route(w,camp,now);
        else {
            unsigned choice=qlcg_hash_u32(g->seed^0xc53f82a1u)%3;
            if (choice==0 && w->opt.flag_independence && qlcg_natural_center_terrain(w,g->cx,g->cz) &&
                qlcg_caravan_start_center(w,camp,unix_minute/(double)DAY_MINUTES)) return;
            const TerritoryFaction *target=choice!=2?qlcg_caravan_nearest_host(w,camp):NULL;
            if (target) {
                qlcg_caravan_pack_site(w,camp);
                qlcg_caravan_set_goal(g,CARAVAN_JOIN,target,now);
            } else qlcg_caravan_return_home(w,camp,now);
        }
    }
    if (g->cursor==g->length && (g->cx!=g->goal_x || g->cz!=g->goal_z)) {
        if (now+CARAVAN_STEP_MINUTES<g->next_minute) return;
        if (!qlcg_caravan_route(w,g,false,detailed)) {
            if (g->phase!=CARAVAN_HOME) qlcg_caravan_return_home(w,camp,now);
            else g->next_minute=now+DAY_MINUTES/4;
            qlcg_caravan_position_party(w,camp,now,detailed);return;
        }
        g->next_minute=now+qlcg_caravan_begin_leg(w,g);
    }
    /* 背景只走已缓存的一段，不回放离线期间的每一步。 */
    if (g->next_minute<now-(CARAVAN_ROUTE_MAX-1)*CARAVAN_STEP_MINUTES)
        g->next_minute=now-(CARAVAN_ROUTE_MAX-1)*CARAVAN_STEP_MINUTES;
    while (g->cursor<g->length) {
        if (road_stop(w,camp,now)) {qlcg_caravan_position_party(w,camp,now,detailed);return;}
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
            qlcg_caravan_position_party(w,camp,now,detailed);return;
        }
        if(dir==CARAVAN_ROAD) {g->cx=(int)floor(road_end.x/CHUNK_SIZE);g->cz=(int)floor(road_end.z/CHUNK_SIZE);}
        else if (dir==CARAVAN_TUNNEL) {g->cx=tunnel->cx;g->cz=tunnel->cz;}
        else {g->cx+=qlcg_claim_directions[dir][0];g->cz+=qlcg_claim_directions[dir][1];}
        qlcg_claims_canonical(w,&g->cx,g->cz);
        int64_t arrival=g->next_minute;
        int walked=dir==CARAVAN_ROAD?(int)fmin(CAMP_TRAVEL_STEPS,ceil(fabs(g->roads[g->cursor].end-g->roads[g->cursor].start)/CHUNK_SIZE)):1;
        g->travel_steps=(uint8_t)qlcg_clampi(g->travel_steps+walked,0,CAMP_TRAVEL_STEPS);
        g->cursor++;g->next_minute+=qlcg_caravan_begin_leg(w,g);
        qlcg_caravan_record_visit(w,camp,arrival);
        if (g->cave_mode==DOLL_CAVE_TRAVEL && g->cx==g->cave_cx && g->cz==g->cave_cz) {
            g->cursor=g->length=0;
            g->cave_mode=DOLL_CAVE_MINE;g->cave_distance=0;g->cave_minute=now;
            qlcg_caravan_position_party(w,camp,now,detailed);
            return;
        }
        if (detailed && storm && !g->cave_mode && g->phase!=CARAVAN_CAMPED && now>=g->cave_search_minute &&
            qlcg_caravan_start_visit(w,g,false,now)) {
            g->next_minute=now+qlcg_caravan_begin_leg(w,g);
            qlcg_caravan_position_party(w,camp,now,detailed);
            return;
        }
        if (!g->cave_mode && (g->cx!=g->goal_x || g->cz!=g->goal_z) &&
            (g->travel_steps>=CAMP_TRAVEL_STEPS || storm) && qlcg_caravan_pitch_along_route(w,camp,g->cx,g->cz,false,arrival)) {
            qlcg_caravan_position_party(w,camp,now,detailed);return;
        }
    }
    if (g->cave_mode!=DOLL_CAVE_TRAVEL && g->cx==g->goal_x && g->cz==g->goal_z) {
        if (g->phase==CARAVAN_HOME) {qlcg_caravan_arrive(w,camp,camp,NULL,0);return;}
        if (g->phase==CARAVAN_JOIN && qlcg_caravan_join_faction(w,camp)) return;
        if (g->phase==CARAVAN_OUTBOUND && qlcg_caravan_pitch_along_route(w,camp,g->cx,g->cz,true,now)) {
            qlcg_caravan_position_party(w,camp,now,detailed);return;
        }
        qlcg_caravan_return_home(w,camp,now);
    }
    qlcg_caravan_position_party(w,camp,now,detailed);
}

void qlcg_caravan_follow(MacroWorld *w,int focus,int cx,int cz,bool here) {
    for (int i=0;i<w->faction_count;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp || !camp->caravan.members) continue;
        int64_t dx=(int64_t)camp->caravan.cx-cx,dz=(int64_t)camp->caravan.cz-cz;
        dx=qlcg_world_chunk_dx(w,dx);
        if (i==focus || (here && llabs(dx)<=8 && llabs(dz)<=8 && dx*dx+dz*dz<=64))
            advance(w,qlcg_doll_roster(w,i,w->life_minute*60000.),true,qlcg_caravan_journey_minute(w));
    }
}

void qlcg_caravans_day(MacroWorld *w,int day,int focus) {
    if (!w->chunk_claims || !w->opt.artificial_enabled) return;
    int64_t lag=w->life_minute-(int64_t)day*DAY_MINUTES;
    int64_t now=qlcg_caravan_journey_minute(w)-(lag>0?lag:0);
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
                qlcg_caravan_form(w,i,seed,qlcg_caravan_default_tent(seed),-1,i==focus,now);
        }
    }
}
