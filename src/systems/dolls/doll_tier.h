#ifndef QLCG_DOLL_TIER_H
#define QLCG_DOLL_TIER_H
#include "doll_life.h"

typedef enum { DOLL_S0,DOLL_S1,DOLL_S2,DOLL_S3,DOLL_S4,DOLL_S5 } QlcgDollRing;
typedef struct {
    const MacroWorld *view_world,*host_world;
    const TerritoryFaction *host_flag;
    const QlcgDollViewScope *scope;
    QlcgDollRef host;
    int32_t day;
    bool host_is_leader;
} QlcgDollTierView;
typedef struct {
    QlcgDollLifeResident *resident;
    QlcgDollRef ref;
    float distance;
    uint8_t ring,base,floor,contact_floor;
    bool loaded,visible,own;
} QlcgDollTierCandidate;
typedef struct {
    double seconds;
    int minutes;
} QlcgDollTierCadence;

extern const QlcgDollTierCadence qlcg_doll_tier_cadence[DOLL_TIER_T9];
bool qlcg_doll_in_frustum(const QlcgDollViewScope *scope,float wx,float wz);
QlcgDollTierView qlcg_doll_tier_view(const MacroWorld *w,const QlcgDollViewScope *scope,int64_t minute);
bool qlcg_doll_tier_owned(const QlcgDollTierView *view,const MacroWorld *home,const TerritoryFaction *f);
bool qlcg_doll_tier_atlas_inside(const QlcgDollTierView *view,const MacroWorld *place,double x,double z);
bool qlcg_doll_tier_camp_standby(const QlcgDollTierView *view,const MacroWorld *home,float x,float z,float radius);
int qlcg_doll_tier_camp_ring(const QlcgDollTierView *view,const MacroWorld *home,float x,float z,
                            float radius,bool standby,const float frustum_xz[6]);
QlcgDollTierCandidate qlcg_doll_tier_candidate(const QlcgDollTierView *view,const MacroWorld *home,
    const TerritoryFaction *f,const QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
    uint32_t heir,bool own,bool diplomatically_important,int shared_ring);
void qlcg_doll_tier_rank(QlcgDollTierCandidate *list,size_t count,double seconds,bool atlas);
bool qlcg_doll_tier_due(QlcgDollLifeResident *r,double seconds,int64_t minute);
bool qlcg_doll_tier_minute_due(const QlcgDollLifeResident *r,int64_t minute);
bool qlcg_doll_tier_moves_continuously(const QlcgDollLifeResident *r);

typedef enum { DOLL_EVENT_INJURY,DOLL_EVENT_ILLNESS,DOLL_EVENT_CONFLICT,DOLL_EVENT_COUNT } QlcgDollEvent;
typedef void (*QlcgDollEventFn)(int64_t minute,QlcgDollEvent event,uint32_t roll,void *context);
void qlcg_doll_tier_events(uint32_t id,int64_t from,int64_t to,QlcgDollEvent event,double daily_rate,
                           QlcgDollEventFn apply,void *context);

typedef struct {
    double daily_rate[DOLL_EVENT_COUNT];
    void (*apply)(QlcgDollLifeResident *resident,int64_t minute,QlcgDollEvent event,uint32_t roll,void *context);
    void *context;
} QlcgDollEventRules;
void qlcg_doll_set_event_rules(MacroWorld *w,const QlcgDollEventRules *rules);
void qlcg_doll_life_calendar(MacroWorld *w,double unix_ms);

#endif
