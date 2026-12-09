#include "doll_life_internal.h"
#include "doll_cave.h"
#include "doll_family.h"
#include "doll_ops_hooks.h"
#include "doll_social.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int tier_band_end[]={DOLL_TIER_T2,DOLL_TIER_T5,DOLL_TIER_T7,DOLL_TIER_T9};

typedef struct QlcgDollTierLayout {
    LifeLayout layout;
    uint32_t land,work,surface,farms;
    int cx,cz;
} TierLayout;

static bool save_tier_camp(struct QlcgDollLife *state,MacroWorld *home,int faction,bool keep_materialized) {
    if (state->tier_camp_count==state->tier_camp_capacity) {
        size_t cap=state->tier_camp_capacity?state->tier_camp_capacity*2:32;
        if (cap>SIZE_MAX/sizeof(*state->tier_camps)) return false;
        TierCamp *list=realloc(state->tier_camps,cap*sizeof(*list));
        if (!list) return false;
        state->tier_camps=list;state->tier_camp_capacity=cap;
    }
    state->tier_camps[state->tier_camp_count++]=(TierCamp){
        .home=home,.faction=faction,.keep_materialized=keep_materialized};
    return true;
}

static bool save_tier_candidate(struct QlcgDollLife *state,QlcgDollTierCandidate candidate) {
    if (state->candidate_count==state->candidate_capacity) {
        size_t cap=state->candidate_capacity?state->candidate_capacity*2:128;
        if (cap>SIZE_MAX/sizeof(*state->candidates)) return false;
        QlcgDollTierCandidate *list=realloc(state->candidates,cap*sizeof(*list));
        if (!list) return false;
        state->candidates=list;state->candidate_capacity=cap;
    }
    state->candidates[state->candidate_count++]=candidate;
    return true;
}

static bool same_target(QlcgDollRef a,QlcgDollRef b) {
    return (!a.id && !b.id) || qlcg_doll_ref_equal(&a,&b);
}

static uint64_t tier_input_revision(const QlcgDollTierView *view) {
    const MacroWorld *w=view->view_world;
    uint64_t revision=qlcg_doll_family_revision();
    size_t count=w->planes?w->planes->count:1;
    for (size_t i=0;i<count;i++) {
        const MacroWorld *home=w->planes?w->planes->items[i]:w;
        revision=revision*31+home->territory_revision;
        revision=revision*31+home->doll_contact_order;
        revision=revision*31+home->doll_importance_revision;
        revision=revision*31+home->caravan_revision;
    }
    revision=revision*31+view->host.id;
    revision=revision*31+qlcg_hash_str(view->host.camp_uid);
    revision=revision*31+(uint32_t)view->host.plane_x;
    revision=revision*31+(uint32_t)view->host.plane_z;
    return revision*31+view->host_is_leader;
}

static void classify_tier_camps(MacroWorld *world,const QlcgDollTierView *view,
                                struct QlcgDollLife *state,int64_t minute,bool deep) {
    const QlcgDollViewScope *s=view->scope;
    float frustum_xz[6]={0};
    bool frustum_ready=false;
    state->tier_camp_count=state->candidate_count=0;
    state->enclosure_enabled=false;
    size_t planes=world->planes?world->planes->count:1;
    for (size_t p=0;p<planes;p++) {
        MacroWorld *home=world->planes?world->planes->items[p]:world;
        for (int i=0;home->opt.artificial_enabled && i<home->faction_count;i++) {
            TerritoryFaction *f=home->factions+i;
            if (!f->active) continue;
            if (home==world && (f->policies_enabled&QLCG_FACTION_POLICY_EXCLUSION)) state->enclosure_enabled=true;
            QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(home,f);
            float radius=32.f;
            if (camp && home==world && s->active) {
                for (uint32_t slots=camp->active_slots;slots;slots&=slots-1) {
                    const QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
                    if (!r->placed && !qlcg_dist_within(r->x,r->z,radius,true))
                        radius=fmaxf(radius,hypotf(r->x,r->z));
                }
            }
            bool standby=qlcg_doll_tier_camp_standby(view,home,f->wx,f->wz,radius);
            if (!frustum_ready && home==world && !s->atlas && s->active && s->has_frustum) { for (int k=0;k<6;k++) frustum_xz[k]=hypotf(s->frustum[k][0],s->frustum[k][2]); frustum_ready=true; } int camp_ring=qlcg_doll_tier_camp_ring(view,home,f->wx,f->wz,radius,standby,frustum_xz);
            float dx=qlcg_camp_wrap_dx(world,f->wx-s->cam_x);
            bool nearby=standby || (home==world && qlcg_dist_within(dx,f->wz-s->cam_z,s->mid_radius_m+radius,true));
            bool own=qlcg_doll_tier_owned(view,home,f);
            if (!camp && standby && (!s->atlas || s->atlas_detail)) {
                qlcg_civ_touch_faction(home,f);
                camp=qlcg_doll_roster(home,i,minute*60000.);
            }
            bool keep_materialized=own || (nearby && (!s->atlas || s->atlas_detail));
            if (!camp || !save_tier_camp(state,home,i,keep_materialized)) continue;
            if (camp->bucket_count && keep_materialized) {
                const QlcgDollOpsHooks *ops=qlcg_doll_ops_hooks();
                if (ops->buckets_day) ops->buckets_day(home,f,camp,view->day);
                if (ops->buckets_expand) ops->buckets_expand(home,f,camp,minute);
            }
            LifeTime time=qlcg_life_time(home,f,minute);
            if (standby && !s->atlas && home==world) qlcg_life_guard_schedule(home,f,camp,time);
            bool ready=false;
            LifeLayout doors;
            uint32_t heir=qlcg_doll_heir(home,f,camp);
            bool diplomacy=view->host_flag && qlcg_polity_status(world,view->host,
                qlcg_polity_faction_ref(home,f))!=POLITY_NEUTRAL;
            for (uint32_t slots=camp->active_slots;slots;slots&=slots-1) {
                QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
                if (!deep && !nearby && !r->placed && r->tier_ready && r->sim_tier>=DOLL_TIER_T6 &&
                    !r->combat.bleeding && !r->combat.quiet && !r->combat.unconscious) continue;
                if (standby && !s->atlas && r->indoor && !r->placed && !r->cave_mode && !r->controlled &&
                    r->tier_ready && r->sim_tier>=DOLL_TIER_T6 &&
                    ((time.clock>=360 && time.clock<1260 &&
                      ((r->task!=DOLL_LIFE_REST && r->task!=DOLL_LIFE_MEAL) || time.minute>=r->until_minute)) ||
                     r->id==camp->guard_owner || r->task==DOLL_LIFE_SHIFT)) {
                    if (!ready) {
                        qlcg_life_layout_for(home,f,&doors);
                        doors.nav=qlcg_camp_nav_sync(home,f,camp);
                        ready=true;
                    }
                    if (r->home_bound) qlcg_camp_resolve_home(doors.nav,camp,r);
                    qlcg_life_exit_home(&doors,r);
                }
                int ring=r->placed?-1:camp_ring<0 && standby?DOLL_S3:camp_ring;
                QlcgDollTierCandidate e=qlcg_doll_tier_candidate(view,home,f,camp,r,heir,own,diplomacy,ring);
                if (!r->sim_ready) {r->last_sim_minute=camp->last_minute;r->sim_ready=true;}
                if (!save_tier_candidate(state,e)) break;
            }
        }
        for (QlcgDollLifeResident *r=home->independent;r;r=r->next_independent) {
            if (!r->sim_ready) {r->last_sim_minute=minute;r->sim_ready=true;}
            if (!save_tier_candidate(state,qlcg_doll_tier_candidate(view,home,NULL,NULL,r,0,false,false,-1))) break;
        }
    }
    qlcg_doll_tier_rank(state->candidates,state->candidate_count,state->real_seconds,s->atlas);
}

static LifeLayout *tier_layout(TierCamp *item,const TerritoryFaction *f,QlcgDollLifeCamp *camp,TierLayout *fallback) {
    if (!camp->tier_layout) camp->tier_layout=calloc(1,sizeof(*camp->tier_layout));
    TierLayout *entry=camp->tier_layout?camp->tier_layout:fallback;
    LifeLayout *layout=&entry->layout;
    const MacroWorld *w=item->home;
    uint32_t farms=qlcg_civ_farms_revision(w);
    if (entry==fallback || layout->camp.faction!=f || entry->cx!=f->cx || entry->cz!=f->cz ||
         layout->origin.x!=f->wx || layout->origin.z!=f->wz ||
         entry->land!=w->territory_revision || entry->work!=w->construction_revision ||
        entry->surface!=w->surface_revision || entry->farms!=farms) {
        qlcg_life_layout_for(w,f,layout);
        entry->cx=f->cx;entry->cz=f->cz;
        entry->land=w->territory_revision;entry->work=w->construction_revision;
        entry->surface=w->surface_revision;entry->farms=farms;
        item->nav_ready=false;
    } else if (!item->layout_ready) {
        qlcg_doll_refresh_camp(w,f,&layout->camp);
        layout->policies=qlcg_faction_policy_effective(w,f);
        layout->nav=NULL;layout->chair_slot=-1;
        layout->movement=0;layout->tiered=false;
        layout->camp.has_field_station=false;
    }
    item->layout_ready=true;
    return layout;
}

static void tier_camp_actions(struct QlcgDollLife *state,TierCamp *item,TerritoryFaction *f,
        QlcgDollLifeCamp *camp,uint32_t mask,const QlcgDollTierView *view,int64_t minute,double deadline) {
    if (!mask) return;
    MacroWorld *w=item->home;
    const QlcgDollViewScope *scope=view->scope;
    LifeTime time=qlcg_life_time(w,f,minute);
    bool occupation=false,ration=qlcg_civ_economy_ration(w,f,time.utc_day);
    uint32_t near=0,materialize=0,coarse=0,far=0;
    for (uint32_t slots=mask;slots;slots&=slots-1) {
        unsigned i=qlcg_ctz32(slots);
        QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed) {qlcg_life_leave_enclosure(r);qlcg_life_leave_prayer(NULL,r);continue;}
        if (!qlcg_doll_tier_due(r,state->real_seconds,minute)) continue;
        if (r->sim_tier<=DOLL_TIER_T5 && scope->active && w==view->view_world) {
            near|=1u<<i;
            if (r->needs_placement) materialize|=1u<<i;
        } else {
            qlcg_life_leave_enclosure(r);qlcg_life_leave_prayer(NULL,r);
            far|=1u<<i;
            if (r->sim_tier<DOLL_TIER_T8) coarse|=1u<<i;
        }
    }
    TierLayout fallback;
    LifeLayout *layout=near||coarse?tier_layout(item,f,camp,&fallback):NULL;
    if (near) {
        camp->tier=DOLL_LIFE_NEAR;
        bool sync=!item->nav_ready || layout->nav!=camp->nav;
        if (sync) {
            layout->tiered=true;
            layout->movement=4.8f;
            layout->nav=qlcg_camp_nav_sync(w,f,camp);
            qlcg_life_sync_chair(camp,layout);
            if (layout->nav) qlcg_life_sync_nav_usage(w,f,camp,layout);
            item->nav_ready=true;
        }
        if (layout->nav && materialize) {
            qlcg_life_materialize_camp_residents(layout->nav,camp,time,materialize);
            for (uint32_t slots=materialize;slots;slots&=slots-1) {
                QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
                if (!r->pending_visibility || r->indoor) continue;
                int hs=qlcg_camp_resolve_home(layout->nav,camp,r);
                if (hs>=0) {
                    const QlcgAffordance *door=layout->nav->slots+hs;
                    r->x=door->x;r->z=door->z;r->indoor=true;
                    r->door_blend=1;r->pending_visibility=false;
                } else for (int j=0;j<layout->nav->slot_count;j++) {
                    const QlcgAffordance *slot=layout->nav->slots+j;
                    float x=f->wx+slot->x,z=f->wz+slot->z;
                    float dx=qlcg_camp_wrap_dx(w,x-scope->cam_x);
                    if (!qlcg_dist_within(dx,z-scope->cam_z,scope->view_radius_m,true) ||
                        !qlcg_doll_in_frustum(scope,scope->cam_x+dx,z)) {
                        r->x=slot->x;r->z=slot->z;r->pending_visibility=false;break;
                    }
                }
            }
        }
        if (sync) qlcg_life_guard_schedule(w,f,camp,time);
        if (!camp->cave_weather_ready || minute-camp->cave_weather_minute>=30) {
            camp->cave_storm=w->cave_geology && qlcg_doll_cave_weather(w,f->cx,f->cz,minute,NULL);
            camp->cave_weather_minute=minute;camp->cave_weather_ready=true;
        }
        for (uint32_t slots=near;slots;slots&=slots-1) {
            QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
            r->needs_placement=false;
            r->prayer.sampled=false;
            float enemy_x,enemy_z;
            if (r->battle_opponent.id && qlcg_doll_battle_goal(w,r,&enemy_x,&enemy_z)) {
                qlcg_life_leave_enclosure(r);qlcg_life_leave_prayer(layout,r);
                float x=qlcg_camp_wrap_dx(w,enemy_x-f->wx),z=enemy_z-f->wz;
                float distance=hypotf(x-r->x,z-r->z);
                if (distance>1.25f) qlcg_life_walk_to(layout,r,x,z,atan2f(x-r->x,z-r->z));
                else {r->moving=false;r->routine_state=DOLL_STATE_GUARD;}
            } else if (r->following_player && view->view_world==w) {
                qlcg_life_leave_enclosure(r);qlcg_life_leave_prayer(layout,r);
                float dx=qlcg_camp_wrap_dx(w,scope->cam_x-f->wx),dz=scope->cam_z-f->wz;
                float x=dx-2.25f*sinf(scope->cam_yaw),z=dz-2.25f*cosf(scope->cam_yaw);
                qlcg_life_walk_to(layout,r,x,z,scope->cam_yaw);
                if (view->host.id && qlcg_doll_contact_age(r,view->day)>0 && qlcg_dist_within(r->x-x,r->z-z,8.f,false))
                    qlcg_doll_record_contact(w,qlcg_doll_ref(w,f->id,r->id),minute*60000.,DOLL_CONTACT_FOLLOW);
            } else if (!qlcg_life_enclosure_step(w,f,camp,layout,scope,r,time,ration)) {
                qlcg_life_advance_resident(w,f,camp,layout,r,time,ration);
                if (!scope->atlas && scope->region)
                    qlcg_doll_social_step(w,w,f->id,r,state->wild_active.refs,state->wild_active.count,minute,deadline);
            }
            occupation=true;
        }
    }
    for (uint32_t slots=coarse;slots;slots&=slots-1) {
        QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
        if (qlcg_life_sample_coarse_prayer(w,f,layout,r,time)) continue;
        r->prayer.sampled=false;
        if (r->task==DOLL_LIFE_RECOVER || r->role==DOLL_ROLE_PRIEST) continue;
        QlcgDollSample sample;
        if (qlcg_life_sample_daily_routine(&layout->camp,r,r->role,time,r->id==camp->guard_owner,&sample)) {
            r->indoor=sample.indoor;r->moving=false;r->routine_state=(uint8_t)sample.state;r->routine_motion=sample.motion;
            if (!r->indoor) r->door_blend=0;
            r->x=r->sim_tier>=DOLL_TIER_T7?roundf(sample.x/CHUNK_SIZE)*CHUNK_SIZE:sample.x;
            r->z=r->sim_tier>=DOLL_TIER_T7?roundf(sample.z/CHUNK_SIZE)*CHUNK_SIZE:sample.z;
            r->yaw=sample.yaw;
            occupation=true;
        }
    }
    if (!item->crops_checked && camp->tier!=DOLL_LIFE_NEAR) {
        item->crops_checked=true;
        for (int i=0;i<QLCG_CIV_FARMS;i++) if (camp->crops[i].pending) qlcg_life_deliver(w,f,camp,i);
    }
    if (far) qlcg_life_distant_care(w,f,camp,time,fmax(1,minute-camp->last_minute),far&~qlcg_doll_away(camp),layout);
    if (occupation) camp->last_minute=minute;
}

static void tier_build_masks(struct QlcgDollLife *state,QlcgDollLifeStats *stats) {
    for (size_t i=0;i<state->tier_camp_count;i++) {
        TierCamp *item=state->tier_camps+i;
        QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(item->home,item->home->factions+item->faction);
        memset(item->masks,0,sizeof(item->masks));
        item->movement=0;item->layout_ready=false;item->nav_ready=false;item->crops_checked=false;
        if (!camp) continue;
        bool near=false,middle=false,needs_nav=false;
        for (uint32_t slots=camp->active_slots;slots;slots&=slots-1) {
            unsigned j=qlcg_ctz32(slots);
            QlcgDollLifeResident *r=camp->residents+j;
            unsigned tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
            item->masks[tier]|=1u<<j;
            stats->tiers[tier]++;
            near|=tier<=DOLL_TIER_T5;middle|=tier<=DOLL_TIER_T7;needs_nav|=tier<=DOLL_TIER_T6;
        }
        if (!needs_nav && camp->nav) {qlcg_camp_nav_free(camp->nav);camp->nav=NULL;}
        camp->tier=near?DOLL_LIFE_NEAR:middle?DOLL_LIFE_MID:DOLL_LIFE_DORMANT;
        if (camp->tier==DOLL_LIFE_DORMANT && camp->tier_layout) qlcg_life_discard_tier_layout(camp);
        stats->camps[camp->tier]++;
        for (unsigned j=0;j<camp->bucket_count;j++) stats->tiers[DOLL_TIER_T9]+=camp->buckets[j].count;
    }
}

static bool tier_work_due(const QlcgDollLifeResident *r,unsigned tier,double seconds,int64_t minute) {
    if (r->durability<=0 || (r->battle_opponent.id && r->battle_next_minute<=minute) ||
        qlcg_doll_tier_minute_due(r,minute) || (!r->placed && !r->controlled &&
        qlcg_doll_tier_moves_continuously(r) && (r->moving || r->door_blend>0))) return true;
    if (r->placed || r->controlled) return false;
    return tier<DOLL_TIER_T6?r->decision_at<=seconds:r->decision_at<=minute ||
        r->decision_at>minute+qlcg_doll_tier_cadence[tier].minutes;
}

static void tier_run_band(struct QlcgDollLife *state,const QlcgDollTierView *view,
        int first,int last,int64_t minute,double deadline,QlcgDollLifeStats *stats) {
    size_t count=state->tier_camp_count;
    for (int tier=first;tier<=last && count;tier++) {
        size_t start=state->tier_cursor[tier]%count;
        for (size_t index=0;index<count;index++) {
            size_t at=(start+index)%count;
            TierCamp *item=state->tier_camps+at;
            uint32_t mask=tier<DOLL_TIER_T9?item->masks[tier]:0;
            if (!mask && tier!=DOLL_TIER_T9) continue;
            MacroWorld *home=item->home;
            TerritoryFaction *f=home->factions+item->faction;
            QlcgDollLifeCamp *camp=qlcg_life_camp_mutable(home,f);
            if (!camp || (tier==DOLL_TIER_T9 && (!camp->bucket_count || camp->bucket_day>=view->day))) continue;
            if (home->life_clock_ready && home->life_minute<minute) continue;
            if (!item->crops_checked && camp->tier!=DOLL_LIFE_NEAR) {
                item->crops_checked=true;
                for (int c=0;c<QLCG_CIV_FARMS;c++) if (camp->crops[c].pending) qlcg_life_deliver(home,f,camp,c);
            }
            uint32_t bodies=0,work=0;
            for (uint32_t slots=mask&camp->active_slots;slots;slots&=slots-1) {
                unsigned i=qlcg_ctz32(slots);
                uint32_t bit=1u<<i;
                QlcgDollLifeResident *r=camp->residents+i;
                if (!tier_work_due(r,(unsigned)tier,state->real_seconds,minute)) continue;
                work|=bit;
                if (r->durability<=0 || r->battle_opponent.id || qlcg_doll_tier_minute_due(r,minute)) bodies|=bit;
            }
            if (!work && tier!=DOLL_TIER_T9) continue;
            if (tier>DOLL_TIER_T2 && qlcg_now_ms()>=deadline) {
                stats->deferred++;stats->deferred_tiers[tier]++;
                state->tier_cursor[tier]=(unsigned)at;
                break;
            }
            if (tier==DOLL_TIER_T9 && qlcg_doll_ops_hooks()->buckets_day)
                qlcg_doll_ops_hooks()->buckets_day(home,f,camp,view->day);
            else {
                for (uint32_t slots=work;slots;slots&=slots-1) {
                    QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
                    if (r->battle_opponent.id) qlcg_life_tier_encounter((MacroWorld *)view->view_world,qlcg_doll_ref(home,f->id,r->id),r,minute);
                }
                if (bodies) qlcg_life_tier_age_camp(home,f,camp,bodies,minute,view->scope->active && home==view->view_world);
                if (qlcg_life_camp_mutable(home,f)!=camp) continue;
                work&=camp->active_slots;
                tier_camp_actions(state,item,f,camp,work,view,minute,deadline);
                if (home==view->view_world && view->scope->active && tier<=DOLL_TIER_T4)
                    item->movement|=work;
                if (tier==DOLL_TIER_T8 && !item->keep_materialized) {
                    uint32_t heir=qlcg_doll_heir(home,f,camp);
                    for (uint32_t slots=work&camp->active_slots;slots;slots&=slots-1) {
                        QlcgDollLifeResident *r=camp->residents+qlcg_ctz32(slots);
                        if (r->space_ring==DOLL_S5 && r->last_sim_minute==minute && qlcg_doll_ops_hooks()->bucket_add)
                            qlcg_doll_ops_hooks()->bucket_add(home,f,camp,r,view->day,heir);
                    }
                }
            }
            state->tier_cursor[tier]=(unsigned)(at+1);
        }
    }
}

void qlcg_life_update_tiers(MacroWorld *w,double unix_ms,double dt,int cx,int cz,const QlcgDollViewScope *scope) {
    static const double budgets[]={1.2,.6,.4,.3};
    double started=qlcg_now_ms();
    int64_t minute;
    if (!qlcg_life_clock_minute(unix_ms,&minute)) return;
    qlcg_doll_life_calendar(w,unix_ms);
    struct QlcgDollLife *state=qlcg_life_state(w);
    if (!state) return;
    float motion=isfinite(dt) && dt>0?(float)fmin(1.,dt):0;
    state->real_seconds+=motion;
    QlcgDollTierView view=qlcg_doll_tier_view(w,scope,minute);
    uint64_t revision=tier_input_revision(&view);
    const QlcgDollViewScope *prior=&state->previous_scope;
    int64_t hour=(minute-qlcg_life_minute_of_day(minute)%60)/60;
    bool view_changed=scope->view_revision!=prior->view_revision;
    bool deep=!state->tick || state->classified_hour!=hour || state->tier_revision!=revision ||
        scope->atlas!=prior->atlas || scope->atlas_detail!=prior->atlas_detail || scope->active!=prior->active ||
        (!scope->atlas && view_changed) ||
        !same_target(scope->interaction,prior->interaction) || !same_target(scope->combat_target,prior->combat_target);
    bool changed=scope->region!=prior->region || fabsf(scope->cam_x-prior->cam_x)>=1 ||
        fabsf(scope->cam_z-prior->cam_z)>=1 || fabsf(scope->cam_yaw-prior->cam_yaw)>=.017f ||
        !same_target(scope->aim,prior->aim) || scope->view_radius_m!=prior->view_radius_m;
    bool classified=deep || changed || state->real_seconds>=state->classify_at;
    if (classified) {
        classify_tier_camps(w,&view,state,minute,deep || view_changed);
        state->classify_at=state->real_seconds+.25;
        state->tier_revision=revision;state->classified_hour=hour;
        state->previous_scope=*scope;
        state->tick++;
    }
    qlcg_life_find_enclosures(w,scope,state,classified,fmin(started+LIFE_BUDGET_MS,qlcg_now_ms()+.25));

    Inventory *bag=view.host_world?view.host_world->active_host_inventory:NULL;
    QlcgDollLifeResident *host=bag?qlcg_doll_resolve(w,view.host,NULL,NULL):NULL;
    if (host && host->controlled) host->inventory=*bag;
    else bag=NULL;
    QlcgDollLifeStats stats={0};
    tier_build_masks(state,&stats);
    size_t planes=w->planes?w->planes->count:1;
    for (size_t p=0;p<planes;p++) {
        MacroWorld *home=w->planes?w->planes->items[p]:w;
        if (home->doll_life) home->doll_life->independent_bands_ready=false;
    }
    for (int i=0;i<4;i++) {
        double at=qlcg_now_ms(),deadline=fmin(started+LIFE_BUDGET_MS,at+budgets[i]);
        int first=i?tier_band_end[i-1]+1:DOLL_TIER_T0,last=tier_band_end[i];
        bool camp_first=(state->tier_revision+state->tick+(unsigned)floor(state->real_seconds*60))%2==0;
        if (camp_first) tier_run_band(state,&view,first,last,minute,deadline,&stats);
        for (size_t p=0;p<planes;p++) {
            MacroWorld *home=w->planes?w->planes->items[p]:w;
            if (home->life_clock_ready && home->independent)
                qlcg_life_tier_age_independents(home,home->life_minute,i,first,last,deadline,&stats);
        }
        if (!camp_first) tier_run_band(state,&view,first,last,minute,deadline,&stats);
        if (i==1 && scope->active && motion>0) for (size_t j=0;j<state->tier_camp_count;j++) {
            TierCamp *item=state->tier_camps+j;
            if (!item->movement) continue;
            TerritoryFaction *f=item->home->factions+item->faction;
            qlcg_life_step_t0_camp(item->home,f,qlcg_life_camp_mutable(item->home,f),scope,motion,item->movement);
        }
        stats.budget_ms[i]=qlcg_now_ms()-at;
    }
    QlcgWildView wild=qlcg_wild_view(w,scope,cx,cz);
    wild.seconds=state->real_seconds;wild.deadline=started+LIFE_BUDGET_MS;wild.stats=&stats;
    qlcg_life_update_wild_worlds(w,&wild,&state->wild_active);
    qlcg_wild_step_visible(&wild,&state->wild_active,motion);
    if (bag) {
        host=qlcg_doll_resolve(w,view.host,NULL,NULL);
        if (host && host->controlled) *bag=host->inventory;
        else if (!host) inventory_reset(bag);
    }
    stats.update_ms=qlcg_now_ms()-started;
    stats.over_budget=stats.update_ms>LIFE_BUDGET_MS;
    state->stats=stats;
}
