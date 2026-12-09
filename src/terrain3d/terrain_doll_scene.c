#include "systems/world/settlement/world_lot.h"
#include "systems/world/world_coords.h"
#include "systems/world/world_infinite.h"
#include "systems/model/buildings/building_model.h"
#include "terrain_doll_scene.h"
#include "terrain_settlement.h"
#include "systems/dolls/doll_sim.h"
#include "systems/dolls/doll_life.h"
#include "systems/dolls/doll_watch.h"
#include "systems/operations/ops_caravan.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/settlement/world_farm_surface.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/model/dolls/doll_model.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_culture.h"
#include "systems/calendar/calendar.h"
#include "core/math_util.h"
#include "core/i18n.h"
#include "ui/ui_input.h"
#include <math.h>
#include "terrain_visibility.h"
#include "systems/world/caves/world_caves.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void work_model_floor(const RegionData *reg,DollActor *actor) {
    QlcgDollWorkPose *work=&actor->sample.work;
    if(!work->active || !work->has_model_base) return;
    float x=actor->x+work->base_dx,z=actor->z+work->base_dz,base,dx=0,dz=0;
    if(work->flat_model_base) base=qlcg_region_height_at(reg,x,z);
    else if(!qlcg_settlement_base(reg,x,z,&base,&dx,&dz)) {
        base=qlcg_region_height_at(reg,actor->x,actor->z);
        dx=dz=0;
    }
    if(!isfinite(base)) return;
    work->foot_y+=base-dx*work->base_dx-dz*work->base_dz;
    work->height+=dx*work->dx+dz*work->dz;
    work->has_foot_y=true;
}

static void watch_field(const MacroWorld *owner,const QlcgDollCamp *camp,const DollMotion *motion,QlcgDollWatchContext *c) {
    const TerritoryFaction *f=camp->faction;
    float nearest=INFINITY;
    for(int i=0;i<camp->plot_count;i++) {
        QlcgFarmPlot plot=camp->plots[i];
        float dx=(float)((int64_t)plot.cx-f->cx)*CHUNK_SIZE;
        dx=qlcg_world_dx_f(owner,dx);
        plot.x+=dx;plot.z+=(float)((int64_t)plot.cz-f->cz)*CHUNK_SIZE;
        QlcgFarmSurface surface;
        if(!qlcg_farm_surface_plot(&surface,&plot)) continue;
        float padding=motion->watch.mode==DOLL_STATE_PROTECT?10:8;
        if(!qlcg_farm_surface_inside(&surface,c->player_x,c->player_z,padding)) continue;
        float x=c->player_x-plot.x,z=c->player_z-plot.z;
        float square=x*x+z*z;
        if(square>=nearest) continue;
        nearest=square;c->field=true;
        float rx=x*surface.cosine+z*surface.sine,rz=-x*surface.sine+z*surface.cosine;
        float width=plot.width*.5f,depth=plot.depth*.5f;
        if(fabsf(rx)-width>=fabsf(rz)-depth) {rx=copysignf(width+.65f,rx);rz=qlcg_clampf(rz,-depth,depth);}
        else {rz=copysignf(depth+.65f,rz);rx=qlcg_clampf(rx,-width,width);}
        c->field_x=plot.x+rx*surface.cosine-rz*surface.sine;
        c->field_z=plot.z+rx*surface.sine+rz*surface.cosine;
    }
}

static void move_watch(DollMotion *motion,QlcgDollSample *sample,const MacroWorld *owner,const QlcgDollCamp *camp,
                       const RegionData *reg,float origin_x,float origin_z,float px,float pz,
                       bool owned,bool roaming,float dt) {
    float distance=hypotf(px,pz);
    bool nearby=distance<=(motion->watch.mode==DOLL_STATE_APPROACH?57:54);
    QlcgDollWatchContext c={.player_x=px,.player_z=pz,.nearby=nearby,.roaming=roaming};
    if(owned&&distance<80) watch_field(owner,camp,motion,&c);
    motion->crossed_border=owned&&nearby&&(motion->crossed_border||
        (!motion->owned&&motion->watch.mode==DOLL_STATE_APPROACH));
    c.inside=owned&&(owner->chunk_claims||c.field||motion->crossed_border||distance<=(motion->inside?38:36));
    motion->inside=c.inside;
    motion->owned=owned;
    for(int i=0;i<camp->part_count&&c.obstacle_count<QLCG_WATCH_OBSTACLES;i++){
        const QlcgSettlementPart *p=camp->parts+i;
        const QlcgBuildingModel *model=qlcg_lot_model(p->model);
        if(!model) continue;
        if(model->kind==QLCG_BUILDING_ROOM) {
            float half=3.85f*p->scale+.4f;
            c.obstacles[c.obstacle_count++]=(QlcgWatchObstacle){p->x,p->z,half,half,.cos_yaw=1.f};
        } else if(model->kind==QLCG_BUILDING_YARD) {
            float center[2],half[2];
            if(qlcg_settlement_yard_footprint(p,center,half))
                c.obstacles[c.obstacle_count++]=(QlcgWatchObstacle){
                    center[0],center[1],half[0]+.4f,half[1]+.4f,.cos_yaw=1.f};
        }
    }
    QlcgDollWatch previous=motion->watch;
    float previous_x=previous.active?previous.x:sample->x;
    float previous_z=previous.active?previous.z:sample->z;
    qlcg_doll_watch_step(&motion->watch,&c,dt,sample);
    if(sample->moving) {
        float ground=qlcg_region_height_at(reg,origin_x+sample->x,origin_z+sample->z);
        float water=qlcg_region_water_at(reg,origin_x+sample->x,origin_z+sample->z);
        float old_ground=qlcg_region_height_at(reg,origin_x+previous_x,origin_z+previous_z);
        if(!isfinite(ground)||water>ground+.23f||fabsf(ground-old_ground)>.42f||
           qlcg_settlement_blocked(reg,origin_x+sample->x,ground,origin_z+sample->z,1.7f,.3f)) {
            sample->x=motion->watch.x=previous_x;sample->z=motion->watch.z=previous_z;
            motion->watch.speed=0;sample->moving=false;
        }
    }
    motion->field_contact=sample->state==DOLL_STATE_PROTECT&&(motion->field_contact||
        qlcg_dist_within(px-sample->x,pz-sample->z,4.f,false)||qlcg_dist_within(c.field_x-sample->x,c.field_z-sample->z,.6f,false));
}

static void follow_pose(DollMotion *motion,QlcgDollSample *sample,float dt) {
    if (!motion->valid || (motion->watch.active && sample->state==DOLL_STATE_WATCH)) return;
    float dx=sample->x-motion->x,dz=sample->z-motion->z;
    float distance=hypotf(dx,dz);
    if (sample->x!=motion->target_x || sample->z!=motion->target_z) {
        motion->target_x=sample->x;motion->target_z=sample->z;
        motion->follow_speed=distance;
        if (sample->body.stride==QLCG_DOLL_STRIDE_CRAWL) motion->follow_speed=fminf(.42f,distance);
        else if (sample->body.stride==QLCG_DOLL_STRIDE_TODDLE) motion->follow_speed=fminf(.65f,distance);
    }
    if (distance>.01f && distance<6) {
        float part=fminf(1,dt*motion->follow_speed/distance);
        sample->x=motion->x+dx*part;
        sample->z=motion->z+dz*part;
        if (part<1 && dt>0) {
            sample->moving=true;
            if(sample->state!=DOLL_STATE_RUN && sample->state!=DOLL_STATE_PATROL) sample->state=DOLL_STATE_WALK;
            sample->yaw=atan2f(dx,dz);
        }
    }
}

static const QlcgDollCamp *camp_layout(struct TerrainDolls *d,const MacroWorld *owner,const TerritoryFaction *f,
                                      const QlcgDollLifeCamp *life,int slot,uint64_t serial) {
    unsigned at=qlcg_hash_u32((uint32_t)slot)&(DOLL_LAYOUT_CAP-1);
    DollCampLayout *oldest=d->layouts+at,*cache=NULL;
    for (int i=0;i<DOLL_LAYOUT_CAP;i++,at=(at+1)&(DOLL_LAYOUT_CAP-1)) {
        DollCampLayout *entry=d->layouts+at;
        if (!entry->owner || (entry->owner==owner && entry->camp.faction==f && entry->slot==slot)) {
            cache=entry;
            break;
        }
        if (entry->used<oldest->used) oldest=entry;
    }
    if (!cache) cache=oldest;
    uint32_t revision=life?life->revision:0,farms=qlcg_civ_farms_revision(owner);
    if (cache->owner!=owner || cache->camp.faction!=f || cache->slot!=slot || cache->serial!=serial || cache->life!=revision ||
        cache->construction!=owner->construction_revision || cache->surface!=owner->surface_revision || cache->territory!=owner->territory_revision || cache->farms!=farms) {
        qlcg_doll_prepare_camp(owner,f,&cache->camp);
        cache->owner=owner;cache->slot=slot;cache->serial=serial;cache->life=revision;
        cache->construction=owner->construction_revision;
        cache->surface=owner->surface_revision;cache->territory=owner->territory_revision;cache->farms=farms;
    }
    cache->used=d->frame;
    return &cache->camp;
}

static bool actor_may_be_in_view(const TerrainRenderer *tr,const RegionData *reg,const TerrainFrustum *frustum,
                                 const DollActor *actor) {
    if (actor->distance<=QLCG_DOLL_INTERACT_REACH*QLCG_DOLL_INTERACT_REACH || !tr->chunks) return true;
    int cx=reg->center_cx+(int)floorf((actor->x+CHUNK_SIZE*.5f)/CHUNK_SIZE);
    int cz=reg->center_cz+(int)floorf((actor->z+CHUNK_SIZE*.5f)/CHUNK_SIZE);
    int slot=qlcg_stream_slot(cx,cz);
    const RegionChunkSlot *s=reg->stream->slots+slot;
    const TerrainChunkGPU *gpu=tr->chunks+slot;
    if (!s->data || s->data->center_cx!=cx || s->data->center_cz!=cz) return false;
    if (!gpu->terrain_ready || gpu->serial!=s->serial || gpu->revision!=s->data->mesh_revision ||
        gpu->bounds.min[1]>=gpu->bounds.max[1]) return true;
    float height=actor->sample.scale*qlcg_doll_model()->height,pad=height*1.1f;
    float x=(float)(reg->center_x-tr->anchor_x)+actor->x;
    float z=(float)(reg->center_z-tr->anchor_z)+actor->z;
    float bottom=actor->cave_feet?actor->y:fmaxf(actor->y,gpu->bounds.min[1]);
    float top=actor->cave_feet?actor->y:fmaxf(actor->y,gpu->bounds.max[1]);
    TerrainBounds bounds={
        {x-pad,bottom+height*.5f-pad,z-pad},
        {x+pad,top+height*.5f+pad,z+pad}
    };
    return qlcg_frustum_bounds(frustum,&bounds);
}

static bool actor_in_view(const TerrainRenderer *tr,const RegionData *reg,const TerrainFrustum *frustum,
                          const DollActor *actor) {
    float height=actor->sample.scale*qlcg_doll_model()->height;
    return qlcg_frustum_sphere(frustum,(float)(reg->center_x-tr->anchor_x)+actor->x,actor->y+height*.5f,
        (float)(reg->center_z-tr->anchor_z)+actor->z,height*1.1f);
}

static bool resident_may_be_needed(const TerrainRenderer *tr,const RegionData *reg,const TerrainFrustum *frustum,
        const QlcgDollLifeResident *r,const DollMotion *state,DollActor *actor,float ox,float oz,float view_radius) {
    actor->x=ox+r->x;actor->z=oz+r->z;
    float dx=actor->x-tr->x,dz=actor->z-tr->z;
    actor->distance=dx*dx+dz*dz;
    float mx=r->x-state->x,mz=r->z-state->z;
    bool blend=!r->cave_feet && state->valid && state->id==r->id &&
        (r->tier_ready?r->movement_tier>=DOLL_TIER_T5:r->pipe_tier!=DOLL_PIPE_T0) &&
        mx*mx+mz*mz<36;
    float hearing=actor->tier<DOLL_TIER_T3?65:0;
    float reach=fmaxf(view_radius,hearing)+(blend?6:0);
    if (actor->distance>reach*reach) return false;
    if (blend || r->work.active || actor->distance<=hearing*hearing) return true;
    const QlcgDollType *type=qlcg_doll_settlement_type(actor->faction,r->role,r->id);
    if (!type) return false;
    actor->sample.scale=r->height>.1f?r->height/qlcg_doll_model()->height:type->scale;
    actor->cave_feet=r->cave_feet;actor->y=r->cave_feet?r->cave_y:-INFINITY;
    return actor_may_be_in_view(tr,reg,frustum,actor);
}

static int compare_order(const void *left,const void *right) {
    const DollOrder *a=left,*b=right;
    if(a->distance<b->distance) return -1;
    if(a->distance>b->distance) return 1;
    return a->index-b->index;
}

static bool queue_dialogue(struct TerrainDolls *d,const DollActor *actor,const QlcgCulture *culture,
                           QlcgDollConversation *talk,bool field_contact,float elapsed) {
    if(d->speech_count>=DOLL_SPEECH_CAP || actor->tier>=DOLL_TIER_T3) return false;
    int tail=(d->speech_head+d->speech_count)%DOLL_SPEECH_CAP;
    const char *language=culture&&culture->language[0]?culture->language:qlcg_i18n_get_locale();
    const QlcgDollSample *sample=&actor->sample;
    if(!qlcg_doll_dialogue_step_mode(talk,sample->type,language,sample->day_kind,sample->state,
            field_contact,actor->distance,elapsed,actor->tier==DOLL_TIER_T2,d->speech+tail)) return false;
    if(actor->name[0]) {
        snprintf(d->speech_names[tail],sizeof(d->speech_names[tail]),"%s",actor->name);
        d->speech[tail].speaker=d->speech_names[tail];
    }
    d->speech_count++;
    return true;
}

static QlcgDollConversation *caravan_dialogue(struct TerrainDolls *d,const DollActor *actor,bool same_scene) {
    CaravanSpeech *oldest=d->caravan_speech,*entry=NULL;
    for(int i=0;i<DOLL_CAMPS;i++) {
        CaravanSpeech *voice=d->caravan_speech+i;
        if(qlcg_doll_ref_equal(&voice->ref,&actor->ref)) {entry=voice;break;}
        if(voice->frame<oldest->frame) oldest=voice;
    }
    if(!entry) entry=oldest;
    if(!same_scene || entry->frame+1!=d->frame || entry->type!=actor->sample.type || !qlcg_doll_ref_equal(&entry->ref,&actor->ref))
        *entry=(CaravanSpeech){.ref=actor->ref,.type=actor->sample.type};
    entry->frame=d->frame;
    return &entry->talk;
}

void qlcg_terrain_doll_health(DollActor *actor,const QlcgDollLifeResident *r) {
    actor->held_flags=!r?0:(inventory_equipped(&r->inventory,INV_SLOT_MAIN_HAND)==INV_ITEM_FLAG?1u:0u) |
                      (inventory_equipped(&r->inventory,INV_SLOT_OFF_HAND)==INV_ITEM_FLAG?2u:0u);
    actor->unconscious=r && r->combat.unconscious;
    actor->hit_capacity=r && r->combat.capacity && (r->combat.quiet || r->combat.spent)?r->combat.capacity:0;
    if (actor->hit_capacity) {
        actor->hit_spent=r->combat.spent;
        actor->grade=(uint8_t)qlcg_doll_condition_grade(r);
    }
}

void qlcg_terrain_dolls_prepare(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainVisualFrame *visual) {
    struct TerrainDolls *d=tr->dolls;
    double now=qlcg_time_ms()/1000,elapsed=now-d->real_seconds;
    double player_x=(double)reg->center_x+tr->x,player_z=(double)reg->center_z+tr->z;
    double player_delta=hypot(player_x-d->player_x,player_z-d->player_z);
    bool same_scene=d->world==w&&player_delta<8&&fabs(tr->weather_unix_ms-d->clock_ms)<90000;
    bool continuous=same_scene&&elapsed>=0&&elapsed<.4;
    if(d->world!=w) {
        d->speech_count=d->speech_head=0;
        memset(d->impacts,0,sizeof(d->impacts));
    }
    memcpy(d->vp,visual->vp,sizeof(d->vp));
    float dt=continuous&&!tr->dolls_paused?fminf(.1f,(float)elapsed):0;
    float dialogue_dt=same_scene&&elapsed>0?(float)elapsed:0;
    d->roam_seconds=!continuous?0:player_delta>.22*elapsed?1.2f:fmaxf(0,d->roam_seconds-dt);
    int previous_count=d->count;
    bool probe_changed=d->world!=w || d->region!=reg;
    TerrainFrustum frustum;
    qlcg_frustum_set(&frustum,visual->vp);
    d->nearest_distance=INFINITY;
    d->count=0;d->world=w;d->region=reg;d->real_seconds=now;d->clock_ms=tr->weather_unix_ms;
    d->player_x=player_x;d->player_z=player_z;
    uint64_t frame=++d->frame;
    CampMotion *current=d->motion[frame&1],*last=d->motion[(frame-1)&1];
    int slots[DOLL_CAMPS];const TerritoryFaction *factions[DOLL_CAMPS];
    bool live_view=reg->stream && reg->stream->radius>0;
    float stream_range=live_view?(float)reg->stream->radius*CHUNK_SIZE:256.f;
    float view_r=live_view && tr->last_view_valid?fminf(stream_range,tr->last_fog_far):stream_range;
    float max_d2=view_r*view_r;
    DollActor *candidates=d->candidates;
    DollOrder *order=d->order;
    int count=0,visible_limit=live_view ? DOLL_VISIBLE_CAP : 24;
    QlcgCivTerritory player_territory={0};
    bool player_checked=false;
    int camps=qlcg_terrain_settlement_visible(tr,reg,w,slots,factions,DOLL_CAMPS);
    for(int i=0;i<camps;i++) {
        int slot=slots[i];
        const RegionData *chunk=reg->stream->slots[slot].data;
        const TerritoryFaction *f=factions[i];
        float origin_x=(float)((int64_t)chunk->center_cx-reg->center_cx)*CHUNK_SIZE;
        float origin_z=(float)((int64_t)chunk->center_cz-reg->center_cz)*CHUNK_SIZE;
        float camp_x=origin_x-tr->x,camp_z=origin_z-tr->z;
        bool player_near=camp_x*camp_x+camp_z*camp_z<80*80;
        if(!live_view && camp_x*camp_x+camp_z*camp_z>264*264) continue;
        uint64_t serial=reg->stream->slots[slot].serial;
        CampMotion *old=last+d->motion_index[slot];
        CampMotion *motion=current+i;
        *motion=same_scene&&old->frame==frame-1&&old->slot==slot&&old->serial==serial?*old:(CampMotion){0};
        motion->frame=frame;motion->slot=slot;motion->serial=serial;
        d->motion_index[slot]=(uint8_t)i;
        QlcgCivTerritory territory;
        bool claimed=qlcg_civ_territory_at(w,chunk->center_cx,chunk->center_cz,&territory)&&territory.faction==f;
        const MacroWorld *owner=claimed?territory.owner:w;
        int offset=qlcg_world_flat(owner)?0:qlcg_timezone_offset_min(f->wx,owner->circumference);
        const QlcgDollLifeCamp *life=qlcg_doll_life_camp(owner,f);
        const QlcgDollCamp *camp=camp_layout(d,owner,f,life,slot,serial);
        QlcgDollDayKind day_kind=DOLL_DAY_NORMAL;
        bool day_ready=false;
        if (camp->builder_slots) visible_limit=live_view ? DOLL_VISIBLE_CAP : 32;
        uint32_t active_slots=life?life->active_slots:0;
        if (life && !active_slots) continue;
        int residents=life?QLCG_LIFE_RESIDENTS:qlcg_civ_npc_count(owner,f)-f->additional_residents;
        uint8_t jobs[DOLL_SETTLEMENT_JOBS];if (!life) memcpy(jobs,f->occupations,sizeof(jobs));
        for(int j=0;life?active_slots!=0:j<residents;life?(void)(active_slots&=active_slots-1):(void)++j) {
            if (life) j=(int)qlcg_ctz32(active_slots);
            DollActor actor={0};actor.faction=f;
            DollMotion *state=motion->residents+j;
            const QlcgDollLifeResident *resident=life?life->residents+j:NULL;
            if (resident && (resident->placed || resident->pending_visibility)) continue;
            if (resident && resident->tier_ready) actor.tier=resident->sim_tier;
            int job=life?-1:qlcg_doll_next_job(jobs,j);
            if (job>=0) jobs[job]--;
            uint32_t id=resident?resident->id:qlcg_doll_resident_id(f,j);
            actor.ref=qlcg_doll_ref(owner,f->id,id);
            if (tr->controlled_doll.id && qlcg_doll_ref_equal(&tr->controlled_doll,&actor.ref)) {
                d->host_ref=actor.ref;
                qlcg_terrain_doll_color(f->main_color,d->host_main);
                qlcg_terrain_doll_color(f->trim_color,d->host_trim);
                state->valid=false;
                continue;
            }
            bool cave_feet=resident && resident->cave_feet;
            bool on_watch=!resident||(qlcg_doll_adult(resident)&&life->guard_owner==id&&
                (resident->task==DOLL_LIFE_ROUTINE||resident->task==DOLL_LIFE_SHIFT));
            if (resident && ((resident->indoor && !cave_feet) ||
                (!resident->blocks_player && !state->watch.active && !(on_watch && player_near) &&
                 !resident_may_be_needed(tr,reg,&frustum,resident,state,&actor,origin_x,origin_z,view_r)))) {
                state->valid=false;
                state->conversation=(QlcgDollConversation){0};
                state->tea_with_host=false;
                continue;
            }
            if (resident && !day_ready) { day_kind=qlcg_doll_camp_day_kind(camp,tr->weather_unix_ms,offset); day_ready=true; }
            bool sampled=resident?qlcg_doll_life_sample_for_day(camp->faction,resident,day_kind,&actor.sample):
                qlcg_doll_sample_resident(camp,j,qlcg_doll_job_role(job),id,tr->weather_unix_ms,offset,&actor.sample);
            if(!sampled||(actor.sample.indoor&&!cave_feet)) {
                state->valid=false;continue;
            }
            float foot_x=actor.sample.x,foot_z=actor.sample.z;
            if(!state->valid||state->id!=actor.sample.id)
                *state=(DollMotion){.id=actor.sample.id,.gait={.phase=(actor.sample.id&255)/256.f}};
            if(resident && !resident->combat.unconscious) {
                actor.seated=resident->task==DOLL_LIFE_TEA && !resident->moving &&
                    (resident->seat_slot>=0 || (resident->target==DOLL_LIFE_CHAIR &&
                     life->chair_owner==resident->id && qlcg_dist_within(resident->x-life->chair_x,resident->z-life->chair_z,.08f,false)));
                if(resident->task==DOLL_LIFE_TEA&&resident->target==DOLL_LIFE_TEA_TABLE&&!resident->moving)
                    actor.sample.state=DOLL_STATE_WATCH;
                if (!cave_feet && (resident->tier_ready?resident->movement_tier>=DOLL_TIER_T5:
                    resident->pipe_tier!=DOLL_PIPE_T0)) follow_pose(state,&actor.sample,dt);
                if(actor.sample.moving) actor.seated=false;
                if (resident->door_blend>0.01f) actor.sample.scale*=(1.f-0.25f*resident->door_blend);
            }
            if(claimed&&on_watch&&actor.tier<=DOLL_TIER_T2&&actor.sample.state==DOLL_STATE_WATCH&&(player_near||state->watch.active)) {
                if(!player_checked&&player_near) {
                    int cx=reg->center_cx+(int)floorf((tr->x+CHUNK_SIZE*.5f)/CHUNK_SIZE);
                    int cz=reg->center_cz+(int)floorf((tr->z+CHUNK_SIZE*.5f)/CHUNK_SIZE);
                    qlcg_civ_territory_at(w,cx,cz,&player_territory);
                    player_checked=true;
                }
                move_watch(state,&actor.sample,owner,camp,reg,origin_x,origin_z,-camp_x,-camp_z,
                           player_territory.faction==f,d->roam_seconds>0,dt);
            } else {
                state->watch.active=false;
                state->inside=state->owned=state->crossed_border=state->field_contact=false;
            }
            actor.x=origin_x+actor.sample.x;actor.z=origin_z+actor.sample.z;
            float dx=actor.x-tr->x,dz=actor.z-tr->z;
            actor.distance=dx*dx+dz*dz;
            if (resident && resident->tier_ready) {
                MacroWorld *home;
                QlcgDollLifeResident *live=on_watch||resident->blocks_player?qlcg_doll_resolve(w,actor.ref,&home,NULL):NULL;
                if (live) {
                    bool blocks=actor.sample.state==DOLL_STATE_APPROACH ||
                        (actor.sample.state==DOLL_STATE_PROTECT && state->field_contact);
                    if (live->blocks_player!=blocks) home->doll_importance_revision++;
                    live->blocks_player=blocks;
                }
            }
            bool visible=actor.distance<=max_d2;
            if (visible) {
                if (actor.sample.work.active) {
                    actor.sample.work.dx+=foot_x-actor.sample.x;
                    actor.sample.work.dz+=foot_z-actor.sample.z;
                    actor.sample.work.base_dx+=foot_x-actor.sample.x;
                    actor.sample.work.base_dz+=foot_z-actor.sample.z;
                    work_model_floor(reg,&actor);
                }
                bool work_floor=actor.sample.work.active && actor.sample.work.has_foot_y && isfinite(actor.sample.work.foot_y);
                actor.y=work_floor?actor.sample.work.foot_y:(cave_feet?resident->cave_y:-INFINITY);
                actor.cave_feet=cave_feet;
                visible=actor_may_be_in_view(tr,reg,&frustum,&actor);
            }
            bool audible=actor.tier<DOLL_TIER_T3 && actor.distance<=65*65;
            bool awake=!tr->dolls_paused && !(resident && resident->combat.unconscious);
            bool speaks=audible && awake;
            if (visible || speaks) {
                if (resident) qlcg_doll_display_name(resident,actor.name,sizeof(actor.name));
                else if (id==f->leader_id) snprintf(actor.name,sizeof(actor.name),"%s",f->leader_name);
            }
            if(speaks) {
                bool spoken=queue_dialogue(d,&actor,camp->culture,&state->conversation,state->field_contact,dialogue_dt);
                if (resident && resident->tier_ready && spoken && state->field_contact)
                    qlcg_doll_record_contact(w,actor.ref,tr->weather_unix_ms,DOLL_CONTACT_DIALOGUE);
            } else if (!audible) state->conversation=(QlcgDollConversation){0};
            if(awake) {
                bool tea=resident && resident->tier_ready && resident->task==DOLL_LIFE_TEA &&
                    !resident->moving && tr->controlled_doll.id && tr->seat.pose &&
                    tr->seat.mount.kind==QLCG_SEAT_CHAIR && actor.distance<=6.25f;
                if (tea && !state->tea_with_host)
                    qlcg_doll_record_contact(w,actor.ref,tr->weather_unix_ms,DOLL_CONTACT_TEA);
                state->tea_with_host=tea;
            }
            if (visible) {
                float travelled=state->valid&&actor.sample.moving&&dt>0?
                    hypotf(actor.sample.x-state->x,actor.sample.z-state->z):0;
                if(travelled>fmaxf(.18f,dt*7)) travelled=0;
                qlcg_doll_update_gait(&state->gait,&actor.sample,travelled,dt);
                if(state->valid && dt>0 && !actor.seated) {
                    float turn=remainderf(actor.sample.yaw-state->yaw,QLCG_TAU);
                    actor.sample.yaw=state->yaw+qlcg_clampf(turn,-6.5f*dt,6.5f*dt);
                }
            }
            state->valid=true;state->x=actor.sample.x;state->z=actor.sample.z;state->yaw=actor.sample.yaw;
            if (!visible) continue;
            qlcg_terrain_doll_health(&actor,resident);
            order[count]=(DollOrder){actor.distance,count};
            candidates[count++]=actor;
        }
    }
    int radius=qlcg_world_flat(w)?1:0;
    const MacroWorld *exp_home=NULL;
    const TerritoryFaction *exp_faction=NULL;
    const QlcgCulture *exp_culture=NULL;
    int exp_offset=0;
    QlcgDollDayKind exp_day_kind=DOLL_DAY_NORMAL;
    bool exp_day_ready=false;
    for (int dz=-radius;dz<=radius;dz++) for (int dx=-radius;dx<=radius;dx++) {
        if ((int64_t)w->opt.plane_x+dx>INT32_MAX || (int64_t)w->opt.plane_x+dx<INT32_MIN ||
            (int64_t)w->opt.plane_z+dz>INT32_MAX || (int64_t)w->opt.plane_z+dz<INT32_MIN) continue;
        const MacroWorld *place=qlcg_infinite_find(w,w->opt.plane_x+dx,w->opt.plane_z+dz);
        if (!place) continue;
        for (size_t k=0;k<place->placed_used && count<DOLL_CAMPS*QLCG_LIFE_RESIDENTS;k++) {
            DollActor actor={.ref=place->placed_refs[k]};
            MacroWorld *home;int faction;
            const QlcgDollLifeResident *r=qlcg_doll_resolve(w,actor.ref,&home,&faction);
            if (!r || !r->placed || r->plane_x!=place->opt.plane_x || r->plane_z!=place->opt.plane_z) continue;
            if (r->pending_visibility || (r->tier_ready && r->indoor && !r->cave_feet)) continue;
            actor.tier=r->tier_ready?r->sim_tier:DOLL_TIER_T0;
            actor.faction=faction>=0?&home->factions[faction]:NULL;
            if (qlcg_doll_ref_equal(&tr->controlled_doll,&actor.ref)) {
                d->host_ref=actor.ref;
                qlcg_terrain_doll_color(actor.faction?actor.faction->main_color:home->opt.faction_main_color,d->host_main);
                qlcg_terrain_doll_color(actor.faction?actor.faction->trim_color:home->opt.faction_trim_color,d->host_trim);
                continue;
            }
            double stride=radius?w->circumference+(double)w->circumference/w->columns:0;
            actor.x=(float)(r->wx+dx*stride-reg->center_x);actor.z=(float)(r->wz+dz*stride-reg->center_z);
            actor.x=qlcg_world_wrap_near_f(w,actor.x,tr->x);
            float lx=actor.x-tr->x,lz=actor.z-tr->z;
            actor.distance=lx*lx+lz*lz;
            if (actor.distance>max_d2) continue;
            const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,faction);
            bool caravan=camp && r->slot<QLCG_LIFE_RESIDENTS && (camp->caravan.members&(1u<<r->slot));
            const QlcgDollType *type=qlcg_doll_resident_type(home,actor.faction,r);
            if (!type) continue;
            bool expedition=caravan || type->profession_group==DOLL_PROFESSION_ARMY ||
                type->profession_group==DOLL_PROFESSION_CARAVAN;
            QlcgDollBody body=qlcg_doll_body(r,type);
            actor.sample=(QlcgDollSample){.id=r->id,.role=type->role,.yaw=r->yaw,.type=type,
                .type_name=qlcg_doll_profession_name(type),.type_id=type->id,
                .state=expedition || r->routine_state==DOLL_STATE_SLEEP?r->routine_state:DOLL_STATE_WATCH,
                .motion=expedition && !r->combat.unconscious && !r->battle_opponent.id?r->routine_motion:0,
                .scale=body.scale,.body=body};
            QlcgDollAIResult pose;
            float cave_rise=0;
            qlcg_terrain_doll_health(&actor,r);
            if (r->combat.unconscious) actor.sample.state=DOLL_STATE_SLEEP;
            else if (caravan && qlcg_caravan_camp_pose(home,camp,r,type,tr->weather_unix_ms,&pose)) {
                float wx=(camp->caravan.cx+.5f)*CHUNK_SIZE+pose.x;
                float wz=(camp->caravan.cz+.5f)*CHUNK_SIZE+pose.z;
                actor.x+=qlcg_world_dx_f(w,wx-r->wx);
                actor.z+=wz-r->wz;
                actor.sample.state=pose.state;actor.sample.yaw=pose.yaw;actor.sample.moving=pose.moving;
                actor.sample.motion=pose.motion;
                if(pose.moving) {
                    QlcgDollAction action=pose.state==DOLL_STATE_RUN?QLCG_DOLL_RUN:QLCG_DOLL_WALK;
                    double phase=now/qlcg_doll_action_duration(action)+(r->id&255)/256.;
                    actor.sample.gait=1;actor.sample.gait_phase=(float)(phase-floor(phase));
                }
            } else if (caravan && r->moving && camp->caravan.pose_minute==llround(home->life_days*1440.)) {
                actor.sample.moving=true;actor.sample.gait=1;
                double minute=tr->weather_unix_ms/60000.;
                float fraction=(float)(minute-floor(minute));
                if (r->cave_feet) {
                    const CavePoint *step=&r->cave_step;
                    actor.x+=fraction*step->x;actor.z+=fraction*step->z;
                    cave_rise=fraction*step->y;
                } else {
                    float step=fraction*CHUNK_SIZE/CARAVAN_STEP_MINUTES;
                    actor.x+=step*sinf(r->yaw);actor.z+=step*cosf(r->yaw);
                }
                double phase=(minute+(r->id&255))*1.25;
                actor.sample.gait_phase=(float)(phase-floor(phase));
            } else if (!caravan) {
                if (!expedition && r->wild_mode==DOLL_WILD_REST) actor.sample.state=DOLL_STATE_SLEEP;
                else if (r->moving) {
                    actor.sample.state=DOLL_STATE_WALK;actor.sample.moving=true;
                    double phase=(r->tier_ready?r->wild_walk_m/1.35:
                        now/qlcg_doll_action_duration(QLCG_DOLL_WALK))+(r->id&255)/256.;
                    actor.sample.gait=1;actor.sample.gait_phase=(float)(phase-floor(phase));
                }
            }
            lx=actor.x-tr->x;lz=actor.z-tr->z;
            actor.distance=lx*lx+lz*lz;
            qlcg_doll_display_name(r,actor.name,sizeof(actor.name));
            if(expedition && !r->combat.unconscious && actor.distance<=65*65) {
                QlcgDollConversation *talk=caravan_dialogue(d,&actor,same_scene);
                if(!tr->dolls_paused) {
                    if (exp_home!=home || exp_faction!=actor.faction) {
                        exp_home=home;exp_faction=actor.faction;
                        exp_culture=qlcg_culture_for_faction(home,actor.faction);
                        exp_day_ready=false;
                    }
                    const QlcgCulture *culture=exp_culture;
                    int offset=radius||home->circumference<=0?0:qlcg_timezone_offset_min(r->wx,home->circumference);
                    if (!exp_day_ready || exp_offset!=offset) {
                        exp_offset=offset;
                        exp_day_kind=qlcg_doll_camp_day_kind(&(QlcgDollCamp){.culture=culture},tr->weather_unix_ms,offset);
                        exp_day_ready=true;
                    }
                    actor.sample.day_kind=exp_day_kind;
                    queue_dialogue(d,&actor,culture,talk,false,dialogue_dt);
                }
            }
            float height=qlcg_doll_body_height(body);
            bool wild_shelter=!expedition && r->wild_mode==DOLL_WILD_SHELTER && r->cave_feet;
            actor.y=(expedition||wild_shelter)?(r->cave_feet?r->cave_y+cave_rise:-INFINITY):r->eye_y-height*.94f;
            actor.cave_feet=(expedition||wild_shelter) && r->cave_feet;
            if (!actor_may_be_in_view(tr,reg,&frustum,&actor)) continue;
            order[count]=(DollOrder){actor.distance,count};candidates[count++]=actor;
        }
    }
    for (int k=0;reg->stream && k<reg->stream->count && count<DOLL_CAMPS*QLCG_LIFE_RESIDENTS;k++) {
        const RegionData *c=reg->stream->slots[reg->stream->active[k]].data;
        QlcgCivTerritory t;
        if (!c || !qlcg_civ_territory_at(w,c->center_cx,c->center_cz,&t) || !t.faction->additional_residents) continue;
        const TerritoryFaction *f=t.faction;
        int hx=t.cx-f->town_cx,hz=t.cz-f->town_cz;
        hx=qlcg_world_chunk_dx_i(t.owner,hx);
        if (hx<INT8_MIN || hx>INT8_MAX || hz<INT8_MIN || hz>INT8_MAX) continue;
        float ox=(float)((int64_t)c->center_cx-reg->center_cx)*CHUNK_SIZE;
        float oz=(float)((int64_t)c->center_cz-reg->center_cz)*CHUNK_SIZE;
        int offset=qlcg_world_flat(t.owner)?0:qlcg_timezone_offset_min(f->wx,t.owner->circumference);
        for (int j=0;j<f->additional_residents && count<DOLL_CAMPS*QLCG_LIFE_RESIDENTS;j++) {
            const QlcgTownResident *r=f->residents+j;
            if (r->dx!=hx || r->dz!=hz) continue;
            DollActor actor={.faction=f,.y=-INFINITY,.ref=qlcg_doll_ref(t.owner,f->id,r->id)};
            if (!qlcg_doll_sample_town(t.owner,f,j,tr->weather_unix_ms,offset,&actor.sample) || actor.sample.indoor) continue;
            actor.x=ox+actor.sample.x;actor.z=oz+actor.sample.z;
            float dx=actor.x-tr->x,dz=actor.z-tr->z;actor.distance=dx*dx+dz*dz;
            if (actor.distance>max_d2 || !actor_may_be_in_view(tr,reg,&frustum,&actor)) continue;
            order[count]=(DollOrder){actor.distance,count};candidates[count++]=actor;
        }
    }
    qsort(order,(size_t)count,sizeof(*order),compare_order);
    for(int i=0;i<count&&d->count<visible_limit;i++) {
        DollActor actor=candidates[order[i].index];
        if (!actor.cave_feet && !(actor.sample.work.active && actor.sample.work.has_foot_y && isfinite(actor.y))) {
            float ground=qlcg_region_height_at(reg,actor.x,actor.z);
            ground=qlcg_cave_floor_below(reg,actor.x,actor.z,ground,actor.y,
                                         actor.sample.scale*qlcg_doll_model()->height);
            if (!isfinite(ground)) continue;
            actor.y=fmaxf(ground,actor.y);
        }
        d->nearest_distance=fminf(d->nearest_distance,actor.distance);
        if (!actor_in_view(tr,reg,&frustum,&actor)) continue;
        const DollActor *old=&d->actors[d->count];
        bool same_actor=d->count<previous_count && qlcg_doll_ref_equal(&actor.ref,&old->ref);
        const bool working=actor.sample.work.active && !actor.sample.moving && !actor.seated && !actor.unconscious;
        actor.render_work=actor.sample.work;
        if (working && actor.render_work.terrain_target) {
            const float ground=qlcg_region_height_at(reg,actor.x+actor.render_work.dx,actor.z+actor.render_work.dz);
            if (isfinite(ground)) actor.render_work.height+=ground-actor.y;
        }
        actor.work_blend=working?1:0;
        if (same_actor && !actor.seated && !actor.unconscious) {
            const float step=dt*6;
            actor.work_blend=old->work_blend+qlcg_clampf(actor.work_blend-old->work_blend,-step,step);
            if (old->work_blend>0) {
                const float from_x=old->render_work.dx+old->x-actor.x;
                const float from_z=old->render_work.dz+old->z-actor.z;
                const float from_y=old->render_work.height+old->y-actor.y;
                const float follow=working?fminf(1,dt*14):0;
                actor.render_work.dx=qlcg_lerpf(from_x,actor.render_work.dx,follow);
                actor.render_work.dz=qlcg_lerpf(from_z,actor.render_work.dz,follow);
                actor.render_work.height=qlcg_lerpf(from_y,actor.render_work.height,follow);
            }
        }
        actor.render_work.active=actor.work_blend>0;
        const bool work_changed=same_actor && (old->work_blend!=actor.work_blend || (actor.render_work.active &&
            (old->render_work.dx!=actor.render_work.dx || old->render_work.dz!=actor.render_work.dz ||
             old->render_work.height!=actor.render_work.height)));
        if (d->count>=previous_count || !qlcg_doll_ref_equal(&actor.ref,&old->ref) || actor.seated!=old->seated || actor.unconscious!=old->unconscious ||
            actor.sample.state!=old->sample.state || actor.sample.yaw!=old->sample.yaw ||
            actor.x!=old->x || actor.y!=old->y || actor.z!=old->z || actor.sample.scale!=old->sample.scale ||
            actor.sample.body.head!=old->sample.body.head || actor.sample.body.legs!=old->sample.body.legs ||
            actor.sample.body.stride!=old->sample.body.stride ||
            work_changed || strcmp(actor.name,old->name)) probe_changed=true;
        int same=-1;
        for(int j=0;j<d->count;j++)if(d->actors[j].faction==actor.faction){same=j;break;}
        if(same>=0) for(int j=0;j<3;j++) {actor.main[j]=d->actors[same].main[j];actor.trim[j]=d->actors[same].trim[j];}
        else {qlcg_terrain_doll_color(actor.faction?actor.faction->main_color:w->opt.faction_main_color,actor.main);qlcg_terrain_doll_color(actor.faction?actor.faction->trim_color:w->opt.faction_trim_color,actor.trim);}
        actor.rotation[0]=cosf(actor.sample.yaw);actor.rotation[1]=sinf(actor.sample.yaw);
        bool same_pose=same_actor && !work_changed && actor.tier==old->tier &&
            actor.sample.state==old->sample.state && actor.seated==old->seated;
        double interval=actor.tier==DOLL_TIER_T3?.125:actor.tier>=DOLL_TIER_T4?.25:0;
        actor.posed_at=now;
        if (same_pose && interval>0 && now-old->posed_at<interval) actor.posed_at=old->posed_at;
        else if (actor.seated) qlcg_doll_chair_pose(qlcg_doll_render_phase(&actor.sample,d->real_seconds),
            QLCG_DOLL_CHAIR_HEIGHT/actor.sample.scale,actor.sample.body,d->poses[d->count]);
        else {
            QlcgDollSample pose=actor.sample;
            pose.work=actor.render_work;
            if (actor.tier>=DOLL_TIER_T4 && !actor.unconscious && !pose.work.active)
                pose.state=pose.moving?DOLL_STATE_WALK:DOLL_STATE_IDLE;
            qlcg_doll_render_work_pose(&pose,d->real_seconds,actor.work_blend,d->poses[d->count]);
            if (actor.tier==DOLL_TIER_T0 && !pose.moving && !actor.unconscious &&
                !pose.work.active && pose.state!=DOLL_STATE_SLEEP && actor.distance<=32*32) {
                float toward=atan2f(tr->x-actor.x,tr->z-actor.z);
                float turn=remainderf(toward-pose.yaw,QLCG_TAU);
                if (fabsf(turn)<1.25f)
                    qlcg_terrain_doll_gaze(d->poses[d->count],qlcg_clampf(turn,-.58f,.58f));
            }
        }
        d->actors[d->count++]=actor;
    }
    if (probe_changed || d->count!=previous_count) d->revision++;
}

void qlcg_terrain_doll_color(uint32_t packed,float rgb[3]) {
    for(int i=0;i<3;i++) {
        float value=(float)((packed>>(16-i*8))&255)/255;
        rgb[i]=value<=.04045f?value/12.92f:powf((value+.055f)/1.055f,2.4f);
    }
}
