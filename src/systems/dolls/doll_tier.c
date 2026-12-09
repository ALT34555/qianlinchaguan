#include "doll_tier.h"
#include "doll_family.h"
#include "doll_affordance.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

const QlcgDollTierCadence qlcg_doll_tier_cadence[DOLL_TIER_T9]={
    {0,1},{.25,1},{1,5},{2,10},{5,30},{2,30},{0,30},{0,120},{0,1440}
};

QlcgDollTierView qlcg_doll_tier_view(const MacroWorld *w,const QlcgDollViewScope *scope,int64_t minute) {
    QlcgDollTierView view={.view_world=w,.scope=scope,.host=w->active_host,.day=qlcg_doll_game_day(minute)};
    MacroWorld *home=NULL;
    int faction;
    if (qlcg_doll_resolve(w,view.host,&home,&faction)) {
        view.host_world=home;
        if (faction>=0) {
            view.host_flag=home->factions+faction;
            view.host_is_leader=view.host.id==view.host_flag->leader_id;
        }
    }
    return view;
}

bool qlcg_doll_tier_owned(const QlcgDollTierView *view,const MacroWorld *home,const TerritoryFaction *f) {
    if (!view->host_flag || !f || home!=view->host_world) return false;
    for (int depth=0;f && depth<=QLCG_POLITY_DEPTH_MAX;depth++) {
        if (f==view->host_flag) return true;
        int parent=f->polity_parent;
        if (!view->host_is_leader || !f->parent_uid[0] || (unsigned)parent>=(unsigned)home->faction_count) break;
        f=home->factions+parent;
    }
    return false;
}

bool qlcg_doll_tier_atlas_inside(const QlcgDollTierView *view,const MacroWorld *place,double x,double z) {
    const QlcgDollViewScope *scope=view->scope;
    return place && scope->atlas && scope->atlas_contains && scope->atlas_contains(scope->atlas_context,place,x,z);
}

bool qlcg_doll_tier_camp_standby(const QlcgDollTierView *view,const MacroWorld *home,float x,float z,float radius) {
    const QlcgDollViewScope *s=view->scope;
    if (s->atlas) return qlcg_doll_tier_atlas_inside(view,home,x,z);
    if (home!=view->view_world || !s->active) return false;
    float dx=qlcg_camp_wrap_dx(home,x-s->cam_x),dz=z-s->cam_z;
    return qlcg_dist_within(dx,dz,s->standby_radius_m+radius,true) ||
        qlcg_dist_within(dx-10.f*s->velocity_x,dz-10.f*s->velocity_z,s->view_radius_m+radius,true);
}

int qlcg_doll_tier_camp_ring(const QlcgDollTierView *view,const MacroWorld *home,float x,float z,
                            float radius,bool standby,const float frustum_xz[6]) {
    const QlcgDollViewScope *s=view->scope;
    if (s->atlas) return -1;
    if (home!=view->view_world || !s->active) return DOLL_S5;
    float dx=qlcg_camp_wrap_dx(home,x-s->cam_x),dz=z-s->cam_z;
    float d=hypotf(dx,dz),near=fminf(96.f,s->view_radius_m);
    if (d+radius<=32.f) return DOLL_S0;
    bool inside=true,outside=false;
    for (int i=0;s->has_frustum && i<6;i++) {
        const float *p=s->frustum[i];
        float center=p[0]*(s->cam_x+dx-s->frustum_ox)+p[2]*(z-s->frustum_oz)+p[3];
        float extent=radius*frustum_xz[i];
        if (center-extent< -4.f) inside=false;
        if (center+extent< -4.f) outside=true;
    }
    if (d-radius>32.f) {
        if (inside && d+radius<=near) return DOLL_S1;
        if (inside && d-radius>near && d+radius<=s->view_radius_m) return DOLL_S2;
        if (standby && (outside || d-radius>s->view_radius_m)) return DOLL_S3;
    }
    if (!standby && d+radius<=s->mid_radius_m) return DOLL_S4;
    if (!standby && d-radius>s->mid_radius_m) return DOLL_S5;
    return -1;
}

static QlcgDollRing spatial_ring(const QlcgDollTierView *view,const MacroWorld *place,
        const QlcgDollLifeResident *r,float dx,float dz,float distance,float x,float z,bool in_view,
        bool focused,int shared_ring,float margin) {
    const QlcgDollViewScope *s=view->scope;
    bool indoors=r->indoor && !r->cave_feet;
    if (s->atlas && qlcg_doll_tier_atlas_inside(view,place,x,z)) return DOLL_S3;
    if (indoors) return DOLL_S5;
    if (place!=view->view_world) return DOLL_S5;
    if (s->atlas) return distance<=s->mid_radius_m*margin?DOLL_S4:DOLL_S5;
    if (!s->active) return DOLL_S5;
    if (focused || distance<=32.f*margin) return DOLL_S0;
    if (margin==1.f && shared_ring>=DOLL_S0 && shared_ring<=DOLL_S2)
        return (QlcgDollRing)shared_ring;
    if (margin==1.f && shared_ring>=DOLL_S4 && !r->moving)
        return (QlcgDollRing)shared_ring;
    if (in_view && distance<=fminf(96.f,s->view_radius_m)*margin) return DOLL_S1;
    if (in_view && distance<=s->view_radius_m*margin) return DOLL_S2;
    if (shared_ring==DOLL_S3 || distance<=s->standby_radius_m*margin ||
        qlcg_dist_within(dx-10.f*s->velocity_x,dz-10.f*s->velocity_z,s->view_radius_m*margin,true) ||
        (r->moving && dx*sinf(r->yaw)+dz*cosf(r->yaw)<-.9f*distance)) return DOLL_S3;
    return distance<=s->mid_radius_m*margin?DOLL_S4:DOLL_S5;
}

static uint8_t base_tier(unsigned ring,bool own,bool named,bool important) {
    static const uint8_t table[6][3]={{0,0,0},{1,2,2},{3,4,4},{5,5,5},{6,7,8},{6,7,8}};
    if (ring>=DOLL_S4 && named) return own || important?DOLL_TIER_T6:DOLL_TIER_T7;
    return table[ring][named?0:own?1:2];
}

static uint8_t contact_floor(const QlcgDollLifeResident *r,int32_t today,bool named) {
    int64_t days=qlcg_doll_contact_age(r,today);
    if (!named) return days<=7?DOLL_TIER_T6:DOLL_TIER_T8;
    static const int thresholds[]={1,3,7,15,30};
    for (unsigned i=0;i<sizeof(thresholds)/sizeof(*thresholds);i++) if (days<=thresholds[i])
        return (uint8_t)(DOLL_TIER_T2+i);
    return DOLL_TIER_T8;
}

QlcgDollTierCandidate qlcg_doll_tier_candidate(const QlcgDollTierView *view,const MacroWorld *home,
    const TerritoryFaction *f,const QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
    uint32_t heir,bool own,bool diplomatically_important,int shared_ring) {
    const QlcgDollViewScope *s=view->scope;
    const MacroWorld *place=r->placed?qlcg_infinite_find(home,r->plane_x,r->plane_z):home;
    float x=r->placed || !f?r->wx:f->wx+r->x,z=r->placed || !f?r->wz:f->wz+r->z;
    float dx=qlcg_camp_wrap_dx(view->view_world,x-s->cam_x),dz=z-s->cam_z;
    QlcgDollRef ref=qlcg_doll_ref(home,f?f->id:-1,r->id);
    bool interaction=qlcg_doll_ref_equal(&ref,&s->interaction);
    bool focused=interaction || qlcg_doll_ref_equal(&ref,&s->aim);
    float distance=place==view->view_world?hypotf(dx,dz):INFINITY;
    bool in_view=place==view->view_world && s->active && (!r->indoor || r->cave_feet) && distance<=s->view_radius_m*1.1f && qlcg_doll_in_frustum(s,s->cam_x+dx,z);
    bool loaded=place==view->view_world && s->active && distance<=s->standby_radius_m && s->region &&
        qlcg_region_chunk_at(s->region,s->cam_x+dx-s->region->center_x,z-s->region->center_z,NULL,NULL);
    QlcgDollRing ring=spatial_ring(view,place,r,dx,dz,distance,x,z,in_view,focused,shared_ring,1.f);
    bool named=qlcg_doll_named(r),leader=f && r->id==f->leader_id;
    bool caravan=camp && (qlcg_doll_away(camp)&(1u<<r->slot));
    bool famous=qlcg_doll_levels(r).influence>=DOLL_REPUTATION_PUBLIC;
    bool important=leader || r->id==heir || (caravan && r->id==camp->caravan.leader_id) || diplomatically_important || famous;
    uint8_t base=base_tier(ring,own,named,important);
    if (r->tier_ready && ring>r->space_ring && !s->atlas &&
        spatial_ring(view,place,r,dx,dz,distance,x,z,in_view,focused,shared_ring,1.1f)==r->space_ring) {
        ring=(QlcgDollRing)r->space_ring;
        base=base_tier(ring,own,named,important);
    }
    uint8_t floor=DOLL_TIER_T8;
    if (r->controlled || interaction || (r->blocks_player && distance<=80.f) || (r->player_combat && r->combat.quiet) ||
        qlcg_doll_ref_equal(&ref,&view->host) || qlcg_doll_ref_equal(&r->battle_opponent,&view->host) ||
        qlcg_doll_ref_equal(&ref,&s->combat_target)) floor=DOLL_TIER_T0;
    else if (r->combat.bleeding || r->combat.quiet || r->combat.unconscious || r->following_player) floor=DOLL_TIER_T1;
    else if (s->atlas && ring==DOLL_S3) floor=DOLL_TIER_T5;
    if (!named && (leader || r->gestation_minutes || (r->family_id && qlcg_doll_family_visible(home,r)))) {
        uint8_t promoted=base<=DOLL_TIER_T1?DOLL_TIER_T0:(uint8_t)(base-1);
        if (promoted<floor) floor=promoted;
    }
    if (own && caravan && floor>DOLL_TIER_T6) floor=DOLL_TIER_T6;
    if (famous && floor>DOLL_TIER_T6) floor=DOLL_TIER_T6;
    return (QlcgDollTierCandidate){r,ref,distance,ring,base,floor,contact_floor(r,view->day,named),
        loaded,in_view && distance<=s->view_radius_m && (!r->indoor || r->cave_feet),own};
}

static int contact_order(const void *lhs,const void *rhs) {
    const QlcgDollTierCandidate *a=lhs,*b=rhs;
    if (a->contact_floor!=b->contact_floor) return a->contact_floor-b->contact_floor;
    const QlcgDollLifeResident *ra=a->resident,*rb=b->resident;
    if (ra->last_contact_day!=rb->last_contact_day) return ra->last_contact_day>rb->last_contact_day?-1:1;
    if (ra->contact_order!=rb->contact_order) return ra->contact_order>rb->contact_order?-1:1;
    return a->ref.id<b->ref.id?-1:a->ref.id!=b->ref.id;
}

static int distance_order(const void *lhs,const void *rhs) {
    const QlcgDollTierCandidate *a=lhs,*b=rhs;
    if (a->distance!=b->distance) return a->distance<b->distance?-1:1;
    return a->ref.id<b->ref.id?-1:a->ref.id!=b->ref.id;
}

static uint8_t finer(uint8_t a,uint8_t b) {return a<b?a:b;}

void qlcg_doll_tier_rank(QlcgDollTierCandidate *list,size_t count,double seconds,bool atlas) {
    if (!count) return;
    unsigned slots[DOLL_TIER_T9]={16,32,0,0,0,256};
    unsigned contacts[DOLL_TIER_T5]={0,0,8,16,32};
    size_t recent=0;
    for (size_t i=0;i<count;i++) if (list[i].contact_floor<DOLL_TIER_T5) {
        if (i!=recent) {
            QlcgDollTierCandidate candidate=list[i];
            list[i]=list[recent];list[recent]=candidate;
        }
        recent++;
    }
    if (recent>1) qsort(list,recent,sizeof(*list),contact_order);
    for (size_t i=0;i<count;i++) {
        QlcgDollTierCandidate *e=list+i;
        unsigned tier=e->contact_floor;
        while (tier<DOLL_TIER_T5 && !contacts[tier]) tier++;
        if (tier<DOLL_TIER_T5) contacts[tier]--;
        e->floor=finer(e->floor,(uint8_t)tier);
        unsigned forced=finer(e->base,e->floor);
        if (forced==e->floor && slots[forced]) slots[forced]--;
    }
    qsort(list,count,sizeof(*list),distance_order);
    for (size_t i=0;i<count;i++) {
        QlcgDollTierCandidate *e=list+i;
        QlcgDollLifeResident *r=e->resident;
        uint8_t target=e->base;
        while (target<e->floor && (target==DOLL_TIER_T0 || target==DOLL_TIER_T1 || target==DOLL_TIER_T5)) {
            if (slots[target]) {slots[target]--;break;}
            target++;
        }
        target=finer(target,e->floor);
        if (!r->tier_ready || target<=r->sim_tier || (atlas && r->space_ring<DOLL_S3) ||
            (r->indoor && !r->cave_feet)) {
            if (!r->tier_ready || target<r->sim_tier) {
                if (!r->placed && r->tier_ready && r->sim_tier>=DOLL_TIER_T7 && target<=DOLL_TIER_T5 && r->door_blend<=0) {
                    r->pending_visibility=e->visible;r->needs_placement=true;
                }
                r->decision_at=target>=DOLL_TIER_T6?(double)INT64_MIN:seconds;
                r->motion_at=seconds;
            } else if (target>r->sim_tier) {
                r->decision_at=target>=DOLL_TIER_T6?(double)INT64_MIN:seconds;
                if (target>=DOLL_TIER_T7) {
                    r->seat_slot=r->home_slot=-1;
                    r->nav_count=r->nav_index=0;
                    r->door_blend=0;
                }
            }
            r->sim_tier=target;r->demote_at=0;
        } else {
            if (r->pending_tier!=target || r->demote_at<=0) r->demote_at=seconds+2;
            if (seconds>=r->demote_at) {
                r->sim_tier=target;
                r->decision_at=target>=DOLL_TIER_T6?(double)INT64_MIN:seconds;
                if (target>=DOLL_TIER_T7) {
                    r->seat_slot=r->home_slot=-1;
                    r->nav_count=r->nav_index=0;
                    r->door_blend=0;
                }
            }
        }
        if (!e->visible && !atlas) r->pending_visibility=false;
        r->pending_tier=target;r->tier_ready=true;r->space_ring=e->ring;
        r->movement_tier=!e->loaded && r->sim_tier<DOLL_TIER_T5?DOLL_TIER_T5:r->sim_tier;
    }
}

bool qlcg_doll_tier_due(QlcgDollLifeResident *r,double seconds,int64_t minute) {
    const QlcgDollTierCadence *cadence=qlcg_doll_tier_cadence+r->sim_tier;
    if (r->sim_tier>=DOLL_TIER_T6) {
        if (r->decision_at>minute && r->decision_at<=minute+cadence->minutes) return false;
        r->decision_at=(double)(minute+cadence->minutes);
    } else {
        if (r->decision_at>seconds) return false;
        r->decision_at=seconds+cadence->seconds;
    }
    return true;
}

bool qlcg_doll_tier_minute_due(const QlcgDollLifeResident *r,int64_t minute) {
    unsigned tier=r->tier_ready?r->sim_tier:DOLL_TIER_T8;
    return !r->sim_ready || minute-r->last_sim_minute>=qlcg_doll_tier_cadence[tier].minutes;
}

bool qlcg_doll_tier_moves_continuously(const QlcgDollLifeResident *r) {
    return r->tier_ready && r->movement_tier<=DOLL_TIER_T4;
}

void qlcg_doll_tier_events(uint32_t id,int64_t from,int64_t to,QlcgDollEvent event,double daily_rate,
                           QlcgDollEventFn apply,void *context) {
    if (!apply || !isfinite(daily_rate) || daily_rate<=0 || from>=to || (unsigned)event>=DOLL_EVENT_COUNT) return;
    int64_t start=(int64_t)qlcg_doll_game_day(from)*1440;
    for (;start<to;start+=1440) {
        uint32_t day=(uint32_t)qlcg_doll_game_day(start);
        uint32_t seed=qlcg_hash_u32(id^qlcg_hash_u32(day)^qlcg_hash_u32(1u+event));
        double time=0;
        for (;;) {
            uint32_t roll=qlcg_hash_u32(++seed);
            time-=log((roll+.5)/4294967296.)/daily_rate;
            if (time>=1.) break;
            int64_t minute=start+(int64_t)(time*1440)+1;
            if (minute>from && minute<=to) apply(minute,event,qlcg_hash_u32(roll^id),context);
        }
    }
}
