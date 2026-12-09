#include "systems/dolls/doll_life_internal.h"
#include "systems/dolls/doll_cave.h"
#include "systems/dolls/doll_social.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/world_coords.h"
#include "systems/civilization/world_governance.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/road/world_road.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/model/buildings/building_model.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <string.h>

static const QlcgFarmPlot *plot_for(const QlcgDollCamp *layout,int plot) {
    for (int i=0;i<layout->plot_count;i++) if (layout->plots[i].plot==plot) return layout->plots+i;
    return NULL;
}
static bool harvest_assigned(const QlcgDollLifeCamp *camp,int plot) {
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if ((camp->active_slots&(1u<<i)) && !r->controlled && r->task==DOLL_LIFE_HARVEST && r->work_plot==plot) return true;
    }
    return false;
}

void qlcg_life_start_task(QlcgDollLifeResident *r,QlcgDollLifeTask task,QlcgDollLifeReason reason,
                       QlcgDollLifeTarget target,int64_t until) {
    r->resume_task=r->task;
    r->task=(uint8_t)task;r->reason=(uint8_t)reason;r->target=(uint8_t)target;
    r->until_minute=until;r->moving=true;r->walk_arrived=false;
    r->self_meal=0;
}

void qlcg_life_home_door(const LifeLayout *layout,int home,float *x,float *z) {
    const QlcgSettlementPart *room=layout->camp.parts+home;
    const QlcgSettlementPart *door=NULL;
    for (int i=0;i<layout->camp.part_count;i++)
        if (layout->camp.parts[i].parent==home) {door=layout->camp.parts+i;break;}
    float dx=door?door->x-room->x:room->x;
    float dz=door?door->z-room->z:room->z;
    if (!door && fabsf(dx)+fabsf(dz)<.01f) {dx=layout->hearth_x;dz=layout->hearth_z;}
    float component=fmaxf(fabsf(dx),fabsf(dz));
    float scale=component>.01f?(4.28f*room->scale)/component:0.f;
    *x=room->x+dx*scale;*z=room->z+dz*scale;
}
void qlcg_life_exit_home(const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (layout->nav && r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
        layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) {
        const QlcgAffordance *home=layout->nav->slots+r->home_slot;
        r->x=home->entry_x;r->z=home->entry_z;
    } else if (r->home<layout->camp.part_count) qlcg_life_home_door(layout,r->home,&r->x,&r->z);
    r->indoor=false;
    r->door_blend=1.f;
}

bool qlcg_doll_can_assign_home(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f) || !f->leader_id || f->id<0 || f->id>=w->faction_count ||
        w->factions+f->id!=f || w->active_host.id!=f->leader_id ||
        w->active_host.plane_x!=w->opt.plane_x || w->active_host.plane_z!=w->opt.plane_z ||
        strcmp(w->active_host.camp_uid,f->uid)) return false;
    const QlcgDollLifeResident *leader=qlcg_doll_life_find(w,f,f->leader_id);
    return leader && leader->controlled;
}

bool qlcg_doll_assign_home(MacroWorld *w,const TerritoryFaction *f,uint32_t id,int cx,int cz,uint16_t part) {
    if (!qlcg_doll_can_assign_home(w,f)) return false;
    QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(w,f);
    QlcgDollLifeResident *r=qlcg_life_resident_at(camp,id);
    if (!r || !qlcg_doll_named(r)) return false;
    QlcgCampNavCache *nav=qlcg_camp_nav_sync(w,f,camp);
    int slot=qlcg_camp_home_at(nav,(QlcgCampHome){cx,cz,part});
    if (slot<0) return false;
    if (r->home_bound && r->home_cx==cx && r->home_cz==cz && r->home_part==part) {
        r->home_slot=slot;
        return true;
    }
    if (!r->placed && !r->controlled) {
        if (r->indoor) {
            LifeLayout layout;
            qlcg_life_layout_for(w,f,&layout);
            layout.nav=nav;
            if (r->home_slot<0 && r->home_bound)
                r->home_slot=qlcg_camp_home_at(nav,(QlcgCampHome){r->home_cx,r->home_cz,r->home_part});
            qlcg_life_exit_home(&layout,r);
            qlcg_camp_nav_release_slot(nav,r->home_slot,r->id);
        }
        r->nav_count=r->nav_index=0;
        r->moving=r->walk_arrived=false;
    }
    qlcg_camp_bind_home(nav,slot,r);
    camp->revision++;
    return true;
}

float qlcg_life_resident_move_speed(const MacroWorld *w,double x,double z,QlcgDollLifeResident *r,float base_speed) {
    float speed=base_speed*qlcg_doll_leg_speed(&r->combat)*qlcg_doll_resident_profile(r)->base.move_speed;
    uint32_t road_rev=w && w->roads?w->roads->revision:0u;
    float rdx=(float)x-r->road_x,rdz=(float)z-r->road_z;
    if (!r->road_speed_ready || r->road_rev!=road_rev || rdx*rdx+rdz*rdz>1.f) {
        r->road_speed=qlcg_road_speed_at(w,x,z);
        r->road_x=(float)x;r->road_z=(float)z;
        r->road_rev=road_rev;r->road_speed_ready=true;
    }
    speed*=r->road_speed;
    if (!r->energy) speed*=0.65f;
    else if (r->energy<200) speed*=0.85f;
    if (!qlcg_doll_adult(r)) speed=fminf(speed*.55f,2.f);
    else if (r->task==DOLL_LIFE_ROUTINE && r->routine_state==DOLL_STATE_RUN) speed*=1.6f;
    return speed;
}

bool qlcg_life_nav_steer(const QlcgCampNavCache *nav,const QlcgDollWatchContext *base_obs,bool query_nav,
                         float radius,const QlcgDollLifeResident *r,float fallback_x,float fallback_z,
                         float *wx_out,float *wz_out,float *nx_out,float *nz_out) {
    float wx=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_x[r->nav_index]:fallback_x;
    float wz=r->nav_count>0 && r->nav_index<r->nav_count?r->nav_z[r->nav_index]:fallback_z;
    *wx_out=wx;*wz_out=wz;*nx_out=wx;*nz_out=wz;
    QlcgDollWatchContext obs=base_obs?*base_obs:(QlcgDollWatchContext){0};
    if (query_nav && nav && nav->obs_count>0)
        obs.obstacle_count=qlcg_camp_nav_obstacles_near(nav,r->x,r->z,radius,obs.obstacles,QLCG_WATCH_OBSTACLES);
    return obs.obstacle_count?qlcg_doll_detour(&obs,r->x,r->z,wx,wz,nx_out,nz_out):true;
}

bool qlcg_life_walk_to(const LifeLayout *layout,QlcgDollLifeResident *r,float x,float z,float yaw) {
    r->walk_arrived=false;
    if (r->indoor) qlcg_life_exit_home(layout,r);
    r->walk_x=x;r->walk_z=z;r->walk_yaw=yaw;
    bool deferred=layout->tiered?qlcg_doll_tier_moves_continuously(r):
        layout->t0_defer_move && r->pipe_tier==DOLL_PIPE_T0;
    float dx=x-r->x,dz=z-r->z,d2=dx*dx+dz*dz;
    if (d2<=(deferred?.22f*.22f:1e-6f)) {
        r->x=x;r->z=z;r->yaw=yaw;r->nav_count=0;r->moving=false;
        return true;
    }
    if (!r->nav_count || !qlcg_dist_within(r->nav_x[r->nav_count-1]-x,r->nav_z[r->nav_count-1]-z,.35f,true)) {
        if (!layout->tiered || r->movement_tier<=DOLL_TIER_T2 ||
            r->movement_tier==DOLL_TIER_T4 || r->movement_tier==DOLL_TIER_T5) {
            r->nav_count=(uint8_t)qlcg_camp_nav_route(layout->nav,r->x,r->z,x,z,r->nav_x,r->nav_z,8);
            r->nav_index=0;
        }
    } else {
        r->nav_x[r->nav_count-1]=x;r->nav_z[r->nav_count-1]=z;
    }
    if (deferred) {
        r->moving=layout->tiered && r->movement_tier==DOLL_TIER_T4?r->nav_count>0:true;
        return false;
    }
    if (layout->tiered && r->movement_tier==DOLL_TIER_T5 && layout->nav && r->nav_index<r->nav_count) {
        r->x=r->nav_x[r->nav_index];r->z=r->nav_z[r->nav_index];
        r->moving=++r->nav_index<r->nav_count;
        if (!r->moving) {r->nav_count=r->nav_index=0;r->yaw=yaw;}
        return !r->moving;
    }
    float remaining=qlcg_life_resident_move_speed(layout->world,layout->origin.x+r->x,layout->origin.z+r->z,r,layout->movement);
    r->moving=true;
    for (int step=0;step<8;step++) {
        float wx,wz,nx,nz;
        bool direct=qlcg_life_nav_steer(layout->nav,&layout->route,true,8.f,r,x,z,&wx,&wz,&nx,&nz);
        float dx=nx-r->x,dz=nz-r->z,distance=hypotf(dx,dz);
        if (distance>.001f && remaining<distance) {
            r->x+=dx*remaining/distance;r->z+=dz*remaining/distance;
            r->yaw=atan2f(dx,dz);
            break;
        }
        r->x=nx;r->z=nz;
        if (direct) {
            if (r->nav_index+1<r->nav_count) {r->nav_index++;remaining=fmaxf(0.f,remaining-distance);continue;}
            r->moving=false;r->yaw=yaw;r->nav_count=0;break;
        }
        if (distance<=.001f || remaining<=distance) break;
        remaining-=distance;
    }
    return !r->moving;
}

static void release_work(const LifeLayout *layout,QlcgDollLifeResident *r) {
    const QlcgCampNavCache *nav=layout->nav;
    int index=r->work_lease-1;
    if(nav && index>=0 && index<nav->slot_count) {
        const QlcgAffordance *slot=nav->slots+index;
        if(r->work_approach>=2 && slot->work_door) {
            const QlcgAffordance *door=nav->slots+slot->work_door-1;
            if(door->sealed_entrance) {
                r->x=door->entry_x;r->z=door->entry_z;
                r->moving=false;r->nav_count=r->nav_index=0;
            }
        }
        qlcg_camp_nav_release_slot(layout->nav,index,r->id);
    }
    r->work_lease=0;r->work_approach=0;r->work.active=false;
}

const QlcgAffordance *qlcg_life_resident_work(const QlcgCampNavCache *nav,const QlcgDollLifeResident *r) {
    int index=r->work_lease-1;
    if(!nav || index<0 || index>=nav->slot_count) return NULL;
    const QlcgAffordance *slot=nav->slots+index;
    if(!slot->capacity || (slot->kind!=AFF_WORKBENCH && slot->kind!=AFF_FIELD_WORK)) return NULL;
    return slot;
}

static bool walk_to_work(const LifeLayout *layout,QlcgDollLifeResident *r,QlcgAffordanceKind kind,int plot) {
    QlcgCampNavCache *nav=layout->nav;
    if(!nav || (kind==AFF_WORKBENCH && !nav->workbench_count)) {
        release_work(layout,r);
        return false;
    }
    const QlcgAffordance *slot=qlcg_life_resident_work(nav,r);
    if(!slot || slot->kind!=kind || (plot>=0 && slot->part_idx!=plot) ||
       !qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id)) {
        release_work(layout,r);
        int index=kind==AFF_FIELD_WORK?
            qlcg_camp_find_field_work(nav,plot,r->x,r->z,r->id):
            qlcg_camp_find_slot(nav,kind,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f);
        if(index<0 || !qlcg_camp_nav_mark_used(nav,index,r->id)) return false;
        r->work_lease=index+1;
        slot=nav->slots+index;
    }
    r->work.active=false;
    r->routine_state=DOLL_STATE_WALK;
    if(slot->work_door && r->work_approach<2) {
        const QlcgAffordance *door=nav->slots+slot->work_door-1;
        if(r->work_approach==0) {
            if(!qlcg_life_walk_to(layout,r,door->entry_x,door->entry_z,-door->yaw) ||
               !qlcg_dist_within(r->x-door->entry_x,r->z-door->entry_z,.22f,true)) return true;
            r->work_approach=1;
        }
        if(door->sealed_entrance) {
            r->x=door->x;r->z=door->z;
            r->moving=false;r->nav_count=r->nav_index=0;
        } else if(!qlcg_life_walk_to(layout,r,door->x,door->z,-door->yaw) ||
                  !qlcg_dist_within(r->x-door->x,r->z-door->z,.22f,true)) return true;
        r->work_approach=2;
    }
    if(r->work_approach<3 && !qlcg_dist_within(r->x-slot->x,r->z-slot->z,.22f,true) &&
       !qlcg_life_walk_to(layout,r,slot->entry_x,slot->entry_z,slot->yaw)) return true;
    r->work_approach=3;
    if(qlcg_life_walk_to(layout,r,slot->x,slot->z,slot->yaw) &&
       qlcg_dist_within(r->x-slot->x,r->z-slot->z,.22f,true) &&
       qlcg_camp_nav_mark_used(nav,r->work_lease-1,r->id)) {
        r->routine_state=kind==AFF_WORKBENCH?DOLL_STATE_CRAFT:DOLL_STATE_WORK;
        r->work=(QlcgDollWorkPose){
            .active=true,.has_foot_y=slot->work_has_foot_y,.foot_y=slot->work_foot_y,
            .terrain_target=slot->work_terrain_target,
            .has_model_base=slot->work_has_model_base,.flat_model_base=slot->work_flat_model_base,
            .base_dx=slot->work_base_dx,.base_dz=slot->work_base_dz,
            .dx=slot->work_dx,.height=slot->work_height,.dz=slot->work_dz
        };
    }
    return true;
}
bool qlcg_life_resident_has_room(const LifeLayout *layout,const QlcgDollLifeResident *r) {
    if (!qlcg_life_assigned_home(r)) return false;
    if (layout->nav) return layout->nav->home_count && ((r->home_slot>=0 && r->home_slot<layout->nav->slot_count &&
        layout->nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE) ||
        qlcg_camp_find_slot(layout->nav,AFF_RABBIT_HOLE,qlcg_doll_named(r),r->x,r->z,r->id,1e6f,1e6f)>=0);
    if (r->home>=layout->camp.part_count) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(layout->camp.parts[r->home].model);
    return model && model->kind==QLCG_BUILDING_ROOM;
}

static bool mine_for_territory(MacroWorld *w,const TerritoryFaction *f,const QlcgCaveVisit *visit,CavePoint feet) {
    int element=qlcg_doll_cave_mine_element(w,visit,feet);
    if (element<0) return false;
    bool coal=visit->ore_kind==CAVE_ORE_COAL;
    const char *id=visit->ore_kind==CAVE_ORE_COPPER?"ore.copper":"ore.iron";
    bool credited=coal?qlcg_civ_energy_change(w,f,CAVE_COAL_ENERGY):qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,id,1);
    if (!credited) return false;
    if (qlcg_cave_deposit_take_element(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z,
                                      (unsigned)element)) return true;
    if (coal) qlcg_civ_energy_change(w,f,-CAVE_COAL_ENERGY);
    else qlcg_civ_stock_change(w,f,CIV_RARE_ITEM,id,-1);
    return false;
}

static bool mason_can_leave(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp,
                            const QlcgDollLifeResident *r) {
    if (r->role!=DOLL_ROLE_MASON || r->task!=DOLL_LIFE_ROUTINE || r->id==camp->guard_owner ||
        !qlcg_doll_adult(r) || qlcg_doll_work_blocked(r)) return false;
    const QlcgConstructionCrew *crew=qlcg_civ_construction_crew(w,f);
    return !crew || !(crew->slots&(1u<<r->slot));
}

static bool cave_resident(MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp,const LifeLayout *layout,
                          QlcgDollLifeResident *r,LifeTime time,bool storm,bool working) {
    if (!r->cave_mode) return false;
    if ((r->cave_mode==DOLL_CAVE_SHELTER && !storm) ||
        (r->cave_mode==DOLL_CAVE_MINE && (!working || !mason_can_leave(w,f,camp,r))))
        r->cave_mode=DOLL_CAVE_EXIT;
    const QlcgCaveVisit *visit=&r->cave_visit;
    if (r->cave_surface!=w->surface_revision || r->cave_delta!=w->delta_version) {
        r->cave_surface=w->surface_revision;r->cave_delta=w->delta_version;
        if (!qlcg_cave_visit_valid(w,visit)) r->cave_mode=DOLL_CAVE_EXIT;
    }
    if (r->cave_mode==DOLL_CAVE_MINE && qlcg_doll_cave_mine_depleted(w,visit))
        r->cave_mode=DOLL_CAVE_EXIT;
    bool exiting=r->cave_mode==DOLL_CAVE_EXIT;
    if (!r->cave_entered) {
        if (exiting) {r->cave_mode=DOLL_CAVE_NONE;return false;}
        float x=visit->points[0].x-f->wx,z=visit->points[0].z-f->wz;
        x=qlcg_world_dx_f(w,x);
        if (!qlcg_life_walk_to(layout,r,x,z,r->yaw)) return true;
        r->cave_entered=true;
    }
    float distance=layout->movement*qlcg_doll_leg_speed(&r->combat);
    float next=qlcg_clampf(r->cave_distance+(exiting?-distance:distance),0,visit->length);
    CavePoint point;
    if (!qlcg_cave_visit_pose(w,visit,next/visit->length,&point)) {
        r->cave_feet=false;r->indoor=false;r->cave_entered=false;r->cave_mode=DOLL_CAVE_NONE;
        r->x=visit->points[0].x-f->wx;r->z=visit->points[0].z-f->wz;
        r->x=qlcg_world_dx_f(w,r->x);
        return false;
    }
    float x=point.x-f->wx,z=point.z-f->wz;
    x=qlcg_world_dx_f(w,x);
    if (!qlcg_dist_within(x-r->x,z-r->z,.01f,true)) r->yaw=atan2f(x-r->x,z-r->z);
    r->x=x;r->z=z;r->cave_y=point.y;r->cave_feet=true;
    r->moving=exiting?next>.001f:next<visit->length-.001f;
    r->indoor=!r->moving && r->cave_mode==DOLL_CAVE_SHELTER;
    r->routine_state=r->moving?DOLL_STATE_WALK:r->cave_mode==DOLL_CAVE_MINE?DOLL_STATE_CRAFT:DOLL_STATE_IDLE;
    if (f->is_player && (next!=r->cave_distance || !r->cave_distance))
        qlcg_cave_discover_at(w,point.x,point.y+1.2f,point.z);
    if (!r->moving && exiting) {
        r->cave_feet=false;r->cave_entered=false;r->cave_mode=DOLL_CAVE_NONE;
        return true;
    }
    if (r->cave_mode==DOLL_CAVE_MINE && next>=visit->length) {
        float dx=visit->ore_point.x-point.x,dz=visit->ore_point.z-point.z;
        dx=qlcg_world_dx_f(w,dx);
        if (fabsf(dx)+fabsf(dz)>.01f) r->yaw=atan2f(dx,dz);
        if (r->cave_distance<visit->length || storm) r->cave_until=time.minute+30;
        if (time.minute>=r->cave_until) {
            if (mine_for_territory(w,f,visit,point)) {
                r->last_mine_day=time.day;r->mined=true;
            }
            r->cave_mode=DOLL_CAVE_EXIT;
        }
    }
    r->cave_distance=next;
    return true;
}

static bool pick_cave(const MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                      QlcgDollLifeResident *r,int64_t minute,bool mine) {
    const QlcgCaveVisit *candidate=&camp->cave_candidate;
    if (mine && candidate->count && qlcg_doll_cave_mine_depleted(w,candidate))
        camp->cave_search_minute=minute;
    if (minute>=camp->cave_search_minute || camp->cave_search_minute-minute>30) {
        camp->cave_search_minute=minute+30;
        camp->cave_candidate.count=0;
        bool known=mine && w->opt.play_mode==PLAY_MODE_SURVIVAL;
        qlcg_cave_find_visit(w,f->wx,f->wz,mine?96.f:64.f,mine,known,false,&camp->cave_candidate);
    }
    if (!camp->cave_candidate.count || (camp->cave_candidate.ore_kind!=CAVE_ORE_NONE)!=mine) return false;
    r->cave_visit=camp->cave_candidate;
    r->cave_mode=mine?DOLL_CAVE_MINE:DOLL_CAVE_SHELTER;
    r->cave_distance=0;r->cave_entered=false;
    r->cave_surface=w->surface_revision;r->cave_delta=w->delta_version;
    return true;
}
static void sleep_inside(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r) {
    if (!qlcg_life_assigned_home(r)) {
        r->moving=false;r->indoor=false;r->routine_state=DOLL_STATE_SLEEP;return;
    }
    int hole=layout->nav && layout->nav->home_count?qlcg_camp_resolve_home(layout->nav,camp,r):-1;
    if (hole>=0) {
        const QlcgAffordance *hs=layout->nav->slots+hole;
        if (!r->indoor && !qlcg_life_walk_to(layout,r,hs->entry_x,hs->entry_z,hs->yaw)) return;
        r->x=hs->x;r->z=hs->z;
        r->indoor=true;r->moving=false;r->door_blend=1.f;r->routine_state=DOLL_STATE_SLEEP;
        qlcg_camp_nav_mark_used(layout->nav,hole,r->id);
        return;
    }
    if(r->home>=layout->camp.part_count || !qlcg_life_resident_has_room(layout,r)) {
        r->moving=false;r->indoor=false;r->routine_state=DOLL_STATE_SLEEP;return;
    }
    if (!r->indoor) {
        float x,z;qlcg_life_home_door(layout,r->home,&x,&z);
        if (!qlcg_life_walk_to(layout,r,x,z,r->yaw)) return;
    }
    r->x=layout->camp.parts[r->home].x;r->z=layout->camp.parts[r->home].z;
    r->indoor=true;r->moving=false;r->door_blend=1.f;r->routine_state=DOLL_STATE_SLEEP;
}
bool qlcg_life_sample_daily_routine(const QlcgDollCamp *layout,QlcgDollLifeResident *r,int role,LifeTime time,
                                 bool guard,QlcgDollSample *sample) {
    int shift=0;
    if (!guard && role!=DOLL_ROLE_PRIEST && qlcg_doll_adult(r)) {
        const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
        if (time.clock<500) shift=360-qlcg_doll_personality_wake(p);
        else if (time.clock>=1140) shift=1260-qlcg_doll_personality_bed(p,false);
    }
    return qlcg_doll_sample_resident(layout,r->slot,role,r->id,(time.minute+shift)*60000.0,time.offset,sample);
}

void qlcg_life_act_routine(const LifeLayout *layout,QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                        const QlcgDollSample *sample,LifeTime time,bool guard) {
    r->routine_motion=sample->motion;
    if (sample->indoor || (sample->state==DOLL_STATE_WATCH && !guard && !sample->motion)) {
        sleep_inside(layout,camp,r);
        return;
    }
    float lane=sample->state==DOLL_STATE_CRAFT?0:((float)(r->slot%12/QLCG_DOLL_RESIDENTS)-1.5f)*.85f;
    float x=sample->x-lane*layout->camp.sine,z=sample->z+lane*layout->camp.cosine;
    r->routine_state=(uint8_t)sample->state;
    if (!guard && r->role!=DOLL_ROLE_PRIEST && r->task==DOLL_LIFE_ROUTINE && qlcg_doll_adult(r)) {
        const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
        int run_window=(65*p->camp_run_minutes+50)/100;
        if (sample->moving && sample->state==DOLL_STATE_WALK && (run_window || p->base.move_speed>=1.12f)) {
            r->routine_state=DOLL_STATE_RUN;
        } else if (run_window && (sample->state==DOLL_STATE_CAMPFIRE || sample->state==DOLL_STATE_IDLE) &&
                   r->energy>=p->base.rest_threshold+90 && (time.clock+r->slot)%30<run_window) {
            float side=(time.clock/30+r->slot)%2?1.f:-1.f;
            x+=side*layout->camp.cosine*2*p->base.roam_radius;
            z+=side*layout->camp.sine*2*p->base.roam_radius;
            r->routine_state=DOLL_STATE_RUN;
        }
    }
    bool arrived=qlcg_life_walk_to(layout,r,x,z,sample->yaw);
    if (arrived && r->routine_state==DOLL_STATE_RUN) r->routine_state=(uint8_t)sample->state;
    if (!arrived && sample->state==DOLL_STATE_CRAFT) r->routine_state=DOLL_STATE_WALK;
    if (!arrived) r->routine_motion=0;
}

bool qlcg_life_tea_possible(const QlcgDollLifeResident *r,LifeTime time) {
    return r && r->durability>0 && !r->controlled && !r->placed && !r->combat.unconscious && !r->physiology_rest &&
        r->role!=DOLL_ROLE_PRIEST && !qlcg_doll_work_blocked(r) &&
        qlcg_doll_adult(r) && r->task==DOLL_LIFE_ROUTINE &&
        r->tea_day!=time.day && r->energy>=330 && r->satiety>=160;
}
static void choose_task(QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r,
                        LifeTime time,bool ration,bool working) {
    if (r->task!=DOLL_LIFE_ROUTINE || r->id==camp->guard_owner) return;
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    if (r->energy<p->base.rest_threshold || r->physiology_rest) {
        qlcg_life_start_task(r,DOLL_LIFE_REST,DOLL_LIFE_TIRED,DOLL_LIFE_HOME,time.minute+75);
        return;
    }
    if (qlcg_life_ration_due(r,p,time,ration)) {
        qlcg_life_start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,DOLL_LIFE_HEARTH,time.minute+12+p->meal_extra_minutes);
        return;
    }
    uint8_t slot=qlcg_life_claim_self_meal(r,p,time,ration,false);
    if (slot) {
        bool carried=qlcg_life_eat_carried_meal(r,slot);
        if (carried || qlcg_life_resident_has_room(layout,r)) {
            qlcg_life_start_task(r,DOLL_LIFE_MEAL,DOLL_LIFE_HUNGRY,carried?DOLL_LIFE_NO_TARGET:DOLL_LIFE_HOME,
                       time.minute+qlcg_life_self_meal_duration(p,slot));
            r->moving=!carried;r->self_meal=slot;
            return;
        }
    }
    if (r->role==DOLL_ROLE_GATHER && working) {
        for (int i=0;i<QLCG_CIV_FARMS;i++) if (camp->crops[i].pending && plot_for(&layout->camp,i) &&
            !harvest_assigned(camp,i)) {
            r->work_plot=(uint8_t)i;
            qlcg_life_start_task(r,DOLL_LIFE_HARVEST,DOLL_LIFE_CROP_READY,DOLL_LIFE_FIELD,time.minute+8);
            return;
        }
    }
    if (time.clock<780 || time.clock>=1200 || r->social>p->base.tea_threshold || !qlcg_life_tea_possible(r,time)) return;
    QlcgDollLifeResident *partner=qlcg_life_resident_at(camp,r->partner_id);
    if (!qlcg_life_tea_possible(partner,time) || partner->partner_id!=r->id || partner->id==camp->guard_owner) return;
    if (!layout->no_chair && !camp->chair_owner && (!camp->chair_named || qlcg_doll_named(r)) &&
        (layout->chair_slot<0 || qlcg_camp_nav_mark_used(layout->nav,layout->chair_slot,r->id))) {
        camp->chair_owner=r->id;r->seat_slot=-1;partner->seat_slot=-1;
        qlcg_life_start_task(r,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_CHAIR,time.minute+24);
        qlcg_life_start_task(partner,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
        return;
    }
    if (!layout->nav) return;
    int s1=qlcg_camp_find_seat(layout->nav,qlcg_doll_named(r),r->x,r->z,r->id);
    if (s1<0) return;
    const QlcgAffordance *a1=layout->nav->slots+s1;
    if (camp->chair_owner && qlcg_dist_within(a1->x-camp->chair_x,a1->z-camp->chair_z,.35f,false)) return;
    qlcg_camp_nav_mark_used(layout->nav,s1,r->id);
    int s2=qlcg_camp_find_seat(layout->nav,qlcg_doll_named(partner),a1->x,a1->z,partner->id);
    if (s2>=0 && (s2==s1 || (camp->chair_owner &&
        qlcg_dist_within(layout->nav->slots[s2].x-camp->chair_x,layout->nav->slots[s2].z-camp->chair_z,.35f,false))))
        s2=-1;
    if (s2>=0) qlcg_camp_nav_mark_used(layout->nav,s2,partner->id);
    r->seat_slot=s1;partner->seat_slot=s2;
    qlcg_life_start_task(r,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
    qlcg_life_start_task(partner,DOLL_LIFE_TEA,DOLL_LIFE_LONELY,DOLL_LIFE_TEA_TABLE,time.minute+24);
}
void qlcg_life_finish_tea(MacroWorld *w,QlcgDollLifeCamp *camp,const TerritoryFaction *f,
                       QlcgDollLifeResident *r,QlcgDollLifeResident *mate,LifeTime time) {
    if (r->partner_id!=mate->id || mate->partner_id!=r->id) return;
    if (r->tea_day==time.day || mate->tea_day==time.day) return;
    r->social=qlcg_life_add_need(r->social,(int)lround(500.*qlcg_doll_resident_profile(r)->base.tea_social_gain));
    mate->social=qlcg_life_add_need(mate->social,(int)lround(500.*qlcg_doll_resident_profile(mate)->base.tea_social_gain));
    r->closeness=qlcg_life_add_need(r->closeness,130);mate->closeness=qlcg_life_add_need(mate->closeness,130);
    r->tea_day=mate->tea_day=time.day;
    camp->teas++;
    if (r->closeness>=520 && mate->closeness>=520 && !r->gestation_minutes && !mate->gestation_minutes &&
        qlcg_civ_npc_count(w,f)<QLCG_LIFE_RESIDENTS) {
        QlcgDollRef first=qlcg_doll_ref(w,camp->faction_id,r->id),second=qlcg_doll_ref(w,camp->faction_id,mate->id);
        if (!qlcg_doll_conceive(w,first,second)) qlcg_doll_conceive(w,second,first);
    }
}
static void tea_step(MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r,LifeTime time) {
    if (r->id==camp->chair_owner && camp->chair_named && !qlcg_doll_named(r)) camp->chair_owner=0;
    bool chair_pair=(camp->chair_owner && (r->id==camp->chair_owner || r->partner_id==camp->chair_owner));
    QlcgDollLifeResident *mate=qlcg_life_resident_at(camp,r->partner_id);
    if (!mate || mate->controlled || mate->task!=DOLL_LIFE_TEA || (r->target==DOLL_LIFE_CHAIR && r->id!=camp->chair_owner)) {
        if (r->id==camp->chair_owner) camp->chair_owner=0;
        qlcg_life_routine(r);
        return;
    }
    if (chair_pair) {
        bool owner=r->id==camp->chair_owner;
        float x=camp->chair_x,z=camp->chair_z,yaw=camp->chair_yaw;
        if (!owner) {x+=QLCG_LIFE_TEA_COMPANION_M*sinf(yaw);z+=QLCG_LIFE_TEA_COMPANION_M*cosf(yaw);yaw+=QLCG_PI;}
        bool approaching=r->moving || r->walk_arrived;
        if (qlcg_life_walk_to(layout,r,x,z,yaw) && approaching) r->until_minute=time.minute+24;
        if (!owner || time.minute<r->until_minute || time.minute<mate->until_minute) return;
        if (!r->moving && !mate->moving) qlcg_life_finish_tea(w,camp,layout->camp.faction,r,mate,time);
        else if (time.minute-r->until_minute<75) return;
        camp->chair_owner=0;
        qlcg_life_routine(r);qlcg_life_routine(mate);
        return;
    }
    float x=0,z=0,yaw=0;
    if (layout->nav && r->seat_slot>=0 && r->seat_slot<layout->nav->slot_count &&
        layout->nav->slots[r->seat_slot].perm==AFF_PERM_NAMED_ONLY && !qlcg_doll_named(r)) r->seat_slot=-1;
    if (layout->nav && r->seat_slot>=0 && r->seat_slot<layout->nav->slot_count) {
        const QlcgAffordance *s=layout->nav->slots+r->seat_slot;
        x=s->x;z=s->z;yaw=s->yaw;
        qlcg_camp_nav_mark_used(layout->nav,r->seat_slot,r->id);
    } else if (layout->nav && mate->seat_slot>=0 && mate->seat_slot<layout->nav->slot_count) {
        const QlcgAffordance *s=layout->nav->slots+mate->seat_slot;
        yaw=s->yaw+QLCG_PI;
        x=s->x+QLCG_LIFE_TEA_COMPANION_M*sinf(s->yaw);
        z=s->z+QLCG_LIFE_TEA_COMPANION_M*cosf(s->yaw);
    } else {
        qlcg_life_routine(r);qlcg_life_routine(mate);return;
    }
    bool approaching=r->moving || r->walk_arrived;
    if (qlcg_life_walk_to(layout,r,x,z,yaw) && approaching) r->until_minute=time.minute+24;
    bool leader=r->seat_slot>=0 && (mate->seat_slot<0 || r->id<mate->id);
    if (!leader || time.minute<r->until_minute || time.minute<mate->until_minute) return;
    if (!r->moving && !mate->moving) qlcg_life_finish_tea(w,camp,layout->camp.faction,r,mate,time);
    else if (time.minute-r->until_minute<75) return;
    qlcg_life_routine(r);qlcg_life_routine(mate);
}
static void harvest_step(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                          QlcgDollLifeResident *r,LifeTime time) {
    if (!camp->crops[r->work_plot].pending) {release_work(layout,r);qlcg_life_routine(r);return;}
    const QlcgFarmPlot *plot=plot_for(&layout->camp,r->work_plot);
    if (r->target==DOLL_LIFE_FIELD && plot) {
        bool approaching=!r->work.active;
        if (!walk_to_work(layout,r,AFF_FIELD_WORK,r->work_plot)) {
            r->moving=false;r->nav_count=r->nav_index=0;r->routine_state=DOLL_STATE_IDLE;
            if (time.minute-r->until_minute>=150) {release_work(layout,r);qlcg_life_routine(r);}
            return;
        }
        if(!r->work.active) {
            if (time.minute-r->until_minute>=150) {release_work(layout,r);qlcg_life_routine(r);}
            return;
        }
        if (approaching) r->until_minute=time.minute+8;
        if (time.minute<r->until_minute) return;
        release_work(layout,r);
        r->target=DOLL_LIFE_GRANARY;r->moving=true;
        return;
    }
    release_work(layout,r);
    r->target=DOLL_LIFE_GRANARY;
    if (qlcg_life_walk_to(layout,r,layout->hearth_x,layout->hearth_z,r->yaw)) {
        qlcg_life_deliver(w,f,camp,r->work_plot);
    }
}
static void advance_child(QlcgDollLifeResident *r,const LifeLayout *layout,LifeTime time) {
    bool night=time.clock<420 || time.clock>=1140;
    if (night || r->age_days<.45*QLCG_DOLL_YEAR_DAYS) {
        r->moving=false;
        r->routine_state=night?DOLL_STATE_SLEEP:DOLL_STATE_WATCH;
        return;
    }
    float angle=((time.clock/40+r->slot)%4)*QLCG_PI*.5f;
    float distance=r->age_days<2.3*QLCG_DOLL_YEAR_DAYS?1.5f:2.8f;
    qlcg_life_walk_to(layout,r,layout->hearth_x+distance*cosf(angle),layout->hearth_z+distance*sinf(angle),-angle);
    r->routine_state=r->moving?DOLL_STATE_WALK:DOLL_STATE_WATCH;
}

static bool recovery_step(const MacroWorld *w,QlcgDollLifeCamp *camp,const LifeLayout *layout,QlcgDollLifeResident *r) {
    if (r->task==DOLL_LIFE_RECOVER && !layout->camp.has_altar) r->target=DOLL_LIFE_NO_TARGET;
    if (!qlcg_doll_work_blocked(r)) {
        if (r->task==DOLL_LIFE_RECOVER) qlcg_life_routine(r);
        return false;
    }
    if (r->id==camp->guard_owner) camp->guard_owner=0;
    if (r->id==camp->chair_owner) camp->chair_owner=0;
    r->task=DOLL_LIFE_RECOVER;r->reason=DOLL_LIFE_LOW_CONDITION;
    r->target=layout->camp.has_altar?DOLL_LIFE_ALTAR:DOLL_LIFE_NO_TARGET;
    r->aid_target=0;r->routine_state=DOLL_STATE_IDLE;r->moving=false;
    if (layout->camp.has_altar && !qlcg_lot_on_altar(w,layout->camp.faction,r->x,r->z))
        qlcg_life_walk_to(layout,r,layout->camp.priest_center[0],layout->camp.priest_center[1],r->yaw);
    return true;
}

void qlcg_life_distant_care(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,LifeTime time,int64_t elapsed,
                          uint32_t mask,const LifeLayout *prepared) {
    LifeLayout layout;
    bool ready=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if ((camp->active_slots&mask)&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->placed || r->controlled || r->combat.unconscious ||
            (r->role!=DOLL_ROLE_PRIEST && r->task!=DOLL_LIFE_RECOVER && !qlcg_doll_work_blocked(r)) ||
            inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) continue;
        if (!ready) {
            if (prepared) layout=*prepared;
            else qlcg_life_layout_for(w,f,&layout);
            layout.nav=NULL;layout.tiered=false;
            layout.movement=(float)fmin(768,elapsed*2.4);
            ready=true;
        }
        if (!recovery_step(w,camp,&layout,r) && r->role==DOLL_ROLE_PRIEST) qlcg_life_priest_step(w,camp,&layout,r,time);
    }
}

void qlcg_life_advance_resident(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,const LifeLayout *layout,
                             QlcgDollLifeResident *r,LifeTime time,bool ration) {
    if (r->combat.unconscious ||
        inventory_movement_blocked(&r->inventory,w->inventory_rules.unlimited_weight,false,f->is_player)) {
        qlcg_life_leave_prayer(layout,r);release_work(layout,r);
        r->moving=false;
        return;
    }
    if (r->cave_mode || qlcg_doll_work_blocked(r)) qlcg_life_leave_prayer(layout,r);
    bool storm=camp->cave_storm;
    if (cave_resident(w,f,camp,layout,r,time,storm,time.clock>=420 && time.clock<1080) ||
        recovery_step(w,camp,layout,r) || qlcg_life_morning_prayer(w,f,camp,layout,r,time,ration)) {
        release_work(layout,r);return;
    }
    if (r->role==DOLL_ROLE_PRIEST) {release_work(layout,r);qlcg_life_priest_step(w,camp,layout,r,time);return;}
    if (!qlcg_doll_adult(r)) {release_work(layout,r);advance_child(r,layout,time);return;}
    QlcgDollSample sample;
    bool guard=r->id==camp->guard_owner;
    int schedule_role=guard?DOLL_ROLE_PATROL:r->role;
    if (!qlcg_life_sample_daily_routine(&layout->camp,r,schedule_role,time,guard,&sample)) return;
    if (guard && sample.state==DOLL_STATE_WATCH && r->task==DOLL_LIFE_ROUTINE) {
        float x,z;
        if (qlcg_governance_watch_position(w,f,r->slot,&x,&z)) {
            sample.x=qlcg_camp_wrap_dx(w,x);sample.z=z;
        }
    }
    bool working=sample.state==DOLL_STATE_WORK || (time.clock>=420 && time.clock<1080);
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    bool night=time.clock<qlcg_doll_personality_wake(p) || time.clock>=qlcg_doll_personality_bed(p,false);
    if (!night) choose_task(camp,layout,r,time,ration,working);
    if(r->task==DOLL_LIFE_ROUTINE && (sample.state==DOLL_STATE_WORK || sample.state==DOLL_STATE_CRAFT) &&
       r->id!=camp->guard_owner && !(layout->camp.builder_slots&(1u<<r->slot)) &&
       !qlcg_doll_work_blocked(r)) {
        bool gather=r->role==DOLL_ROLE_GATHER;
        bool craft=r->role==DOLL_ROLE_PROCESS || r->role==DOLL_ROLE_CARPENTER || r->role==DOLL_ROLE_MASON;
        if(layout->nav && (gather || craft)) {
            if(walk_to_work(layout,r,gather?AFF_FIELD_WORK:AFF_WORKBENCH,-1)) return;
            sample.state=DOLL_STATE_IDLE;
            sample.x=r->x;sample.z=r->z;sample.yaw=r->yaw;
        }
    }
    if(r->task!=DOLL_LIFE_HARVEST) release_work(layout,r);
    if (w->cave_geology && r->task==DOLL_LIFE_ROUTINE && camp->tier==DOLL_LIFE_NEAR && r->id!=camp->guard_owner &&
        !sample.indoor && !qlcg_doll_work_blocked(r)) {
        bool mine=!storm && working && (!r->mined || r->last_mine_day!=time.day) && mason_can_leave(w,f,camp,r);
        if (((storm && !qlcg_life_resident_has_room(layout,r)) || mine) && pick_cave(w,f,camp,r,time.minute,mine)) {
            cave_resident(w,f,camp,layout,r,time,storm,working);
            return;
        }
    }
    switch (r->task) {
    case DOLL_LIFE_REST: {
        bool approaching=r->moving || r->walk_arrived;
        sleep_inside(layout,camp,r);
        if (!r->moving && approaching) r->until_minute=time.minute+75;
        if (!r->moving && r->energy>=p->base.wake_threshold && time.minute>=r->until_minute) qlcg_life_routine(r);
        break;
    }
    case DOLL_LIFE_MEAL: {
        if (r->self_meal) {
            if (r->target==DOLL_LIFE_HOME) {
                if (night || !qlcg_life_assigned_home(r) || time.minute-r->until_minute>=120) {qlcg_life_routine(r);break;}
                bool arriving=r->moving || r->walk_arrived;
                sleep_inside(layout,camp,r);
                if (!r->indoor) break;
                if (arriving) {
                    r->walk_arrived=false;
                    r->until_minute=time.minute+qlcg_life_self_meal_duration(p,r->self_meal);
                }
                if (time.minute<r->until_minute) break;
                qlcg_life_eat_home_meal(r,r->self_meal);
            }
            if (time.minute>=r->until_minute || night) qlcg_life_routine(r);
            break;
        }
        if (r->meal_day==time.day) {qlcg_life_routine(r);break;}
        float angle=r->slot*(QLCG_TAU/QLCG_LIFE_RESIDENTS);
        bool approaching=r->moving || r->walk_arrived;
        bool arrived=qlcg_life_walk_to(layout,r,layout->hearth_x+cosf(angle)*1.35f,layout->hearth_z+sinf(angle)*1.35f,-angle-QLCG_PI*.5f);
        if (arrived && approaching) r->until_minute=time.minute+12+p->meal_extra_minutes;
        if (arrived && time.minute>=r->until_minute && ration) {
            qlcg_life_serve_ration(camp,r,time.day);
            qlcg_life_routine(r);
        } else if (time.minute-r->until_minute>=120) qlcg_life_routine(r);
        break;
    }
    case DOLL_LIFE_TEA:
        tea_step(w,camp,layout,r,time);
        break;
    case DOLL_LIFE_HARVEST:
        harvest_step(w,f,camp,layout,r,time);
        break;
    case DOLL_LIFE_SHIFT:
    case DOLL_LIFE_ROUTINE:
        qlcg_life_act_routine(layout,camp,r,&sample,time,guard);
        break;
    default:
        qlcg_life_routine(r);
        break;
    }
}
