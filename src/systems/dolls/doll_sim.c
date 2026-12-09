#include "systems/world/settlement/world_lot.h"
#include "doll_sim.h"
#include "core/math_util.h"
#include "systems/calendar/jd_astronomy.h"
#include "systems/calendar/calendar.h"
#include "systems/calendar/lunar_calendar.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/model/buildings/building_model.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/settlement/world_farm_work.h"
#include "systems/civilization/world_culture.h"
#include "systems/model/dolls/doll_standing_motion.h"
#include <math.h>
#include <string.h>

static QlcgDollDayKind weekly_day_kind(double day) {
    if (!isfinite(day)) return DOLL_DAY_NORMAL;
    int weekday=qlcg_weekday_of(QLCG_UNIX_EPOCH_JDN+(int)fmod(day,7));
    return weekday==0||weekday==6?DOLL_DAY_REST:DOLL_DAY_NORMAL;
}

QlcgDollDayKind qlcg_doll_day_kind(double unix_ms,int utc_offset_minutes) {
    enum { DAY_CACHE=32 };
    static struct {int jdn;QlcgDollDayKind kind;} cache[DAY_CACHE];
    double day=floor((unix_ms+(double)utc_offset_minutes*60000)/QLCG_MS_PER_DAY);
    QlcgDollDayKind kind=weekly_day_kind(day);
    int jdn;
    if (!qlcg_unix_day_jdn(day,&jdn) || jdn<qlcg_gregorian_to_jdn(-2999,1,1) ||
        jdn>qlcg_gregorian_to_jdn(9999,12,31)) return kind;
    unsigned slot=(unsigned)jdn%DAY_CACHE;
    if(cache[slot].jdn==jdn)return cache[slot].kind;
    QlcgChineseDate lunar;
    if(qlcg_lunar_from_jdn(jdn,&lunar)) {
        bool lunar_festival=!lunar.is_leap_month&&((lunar.month==1&&(lunar.day<=3||lunar.day==15))||
            (lunar.month==5&&lunar.day==5)||
            (lunar.month==8&&lunar.day==15)||(lunar.month==9&&lunar.day==9));
        if(lunar_festival||!strcmp(lunar.solar_term,"清明"))kind=DOLL_DAY_FESTIVAL;
    }
    cache[slot].jdn=jdn;
    cache[slot].kind=kind;
    return kind;
}

QlcgDollDayKind qlcg_doll_camp_day_kind(const QlcgDollCamp *camp,double unix_ms,int utc_offset_minutes) {
    if (!camp->culture) return qlcg_doll_day_kind(unix_ms,utc_offset_minutes);
    double day=floor((unix_ms+(double)utc_offset_minutes*60000)/QLCG_MS_PER_DAY);
    int jdn;
    if (qlcg_unix_day_jdn(day,&jdn)) {
        static int cached_jdn=INT32_MIN,month,date;
        static double cached_day=NAN;
        static QlcgDollDayKind cached_weekly=DOLL_DAY_NORMAL;
        if (jdn!=cached_jdn || day!=cached_day) {
            int year;
            qlcg_jdn_to_gregorian(jdn,&year,&month,&date);
            cached_weekly=weekly_day_kind(day);
            cached_jdn=jdn;
            cached_day=day;
        }
        if (month==camp->culture->observances.month && date==camp->culture->observances.day)
            return DOLL_DAY_FESTIVAL;
        return cached_weekly;
    }
    return weekly_day_kind(day);
}

void qlcg_doll_refresh_camp(const MacroWorld *w,const TerritoryFaction *f,QlcgDollCamp *camp) {
    camp->culture=qlcg_culture_for_faction(w,f);
    const QlcgConstructionCrew *crew=qlcg_civ_construction_crew(w,f);
    camp->builder_slots=crew?crew->slots:0;
    if (crew) {
        for (int i=0;i<QLCG_CIV_POP_MAX;i++) if (crew->slots&(1u<<i)) {
            camp->worksites[i][0]=crew->workers[i].x;camp->worksites[i][1]=crew->workers[i].z;
            camp->worksites[i][2]=crew->workers[i].yaw;
        }
    }
    camp->plot_count=w?qlcg_civ_farms(w,f,camp->plots,QLCG_CIV_FARMS):0;
}

void qlcg_doll_prepare_camp(const MacroWorld *w,const TerritoryFaction *f,QlcgDollCamp *camp) {
    *camp=(QlcgDollCamp){.faction=f,.has_world=w!=NULL,.campfire={.8f,.8f}};
    if (!f || !f->active) {
        camp->culture=qlcg_culture_for_faction(w,f);
        return;
    }
    camp->yaw=qlcg_settlement_yaw(f);
    camp->cosine=cosf(camp->yaw);camp->sine=sinf(camp->yaw);
    camp->part_count=qlcg_settlement_layout(f,camp->parts);
    const QlcgLot *flag=qlcg_lot_local(w,f->cx,f->cz);
    if (flag && flag->flag_phase) {
        camp->priest_center[0]=(f->cx+.5f)*CHUNK_SIZE+flag->flag_x-f->wx;
        camp->priest_center[1]=(f->cz+.5f)*CHUNK_SIZE+flag->flag_z-f->wz;
    } else if (flag && flag->flag_moved) {
        camp->priest_center[0]=flag->flag_x;camp->priest_center[1]=flag->flag_z;
    } else if (camp->part_count && camp->parts[0].scale>1) {
        camp->priest_center[0]=QLCG_SETTLEMENT_PLAZA_X*camp->cosine;
        camp->priest_center[1]=QLCG_SETTLEMENT_PLAZA_X*camp->sine;
    }
    camp->has_altar=qlcg_lot_altar(w,f,&camp->priest_center[0],&camp->priest_center[1]);
    if(w && w->lots) {
        QlcgSettlementPart homes[QLCG_SETTLEMENT_PARTS];
        int n=qlcg_lot_homes(w,f,homes,QLCG_SETTLEMENT_PARTS);
        if(n || qlcg_lot_local(w,f->cx,f->cz)) {
            camp->part_count=n;memset(camp->parts,0,sizeof(camp->parts));
            memcpy(camp->parts,homes,(size_t)n*sizeof(*homes));
        }
    }
    for(int i=0;i<camp->part_count;i++) {
        const QlcgSettlementPart *p=camp->parts+i;
        const QlcgBuildingModel *model=qlcg_lot_model(p->model);
        if(!model||model->kind!=QLCG_BUILDING_YARD||!strstr(model->unit_id,"campfire"))continue;
        camp->campfire[0]=p->x*camp->cosine+p->z*camp->sine-QLCG_SETTLEMENT_PLAZA_X;
        camp->campfire[1]=-p->x*camp->sine+p->z*camp->cosine;
        break;
    }
    QlcgSettlementPart fire;
    if(qlcg_lot_facility(w,f,false,&fire)) {
        camp->has_lot_fire=true;
        camp->campfire[0]=fire.x*camp->cosine+fire.z*camp->sine-QLCG_SETTLEMENT_PLAZA_X;
        camp->campfire[1]=-fire.x*camp->sine+fire.z*camp->cosine;
    }
    qlcg_doll_refresh_camp(w,f,camp);
}

unsigned qlcg_doll_profession_degree(const TerritoryFaction *f) {
    return f?(unsigned)qlcg_clampi(f->governance.unlocked?f->governance.unlocked:f->era,1,4):1;
}

static const QlcgDollType *settlement_type(bool has_faction,unsigned degree,int role,int grade,int leader_depth,uint32_t id) {
    if (leader_depth>=0) {
        const QlcgDollType *office=qlcg_doll_profession(DOLL_PROFESSION_OFFICE,degree,-1,9-leader_depth,id);
        if (office) return office;
    }
    if (has_faction && id && (qlcg_hash_u32(id^0xc2b2ae35u)%5)==0) {
        const QlcgDollType *office=qlcg_doll_profession(DOLL_PROFESSION_OFFICE,degree,role,grade+1,id);
        if (office && office->degree==degree && office->grade<=grade+1) return office;
    }
    return qlcg_doll_profession(DOLL_PROFESSION_RESIDENT,degree,role,grade,id);
}

const QlcgDollType *qlcg_doll_settlement_type(const TerritoryFaction *f,int role,uint32_t id) {
    enum { TYPE_CACHE_SIZE=1024 };
    typedef struct {
        uint64_t revision;
        const QlcgDollType *type;
        uint32_t id;
        int role;
        int16_t leader_depth;
        uint8_t degree,grade;
        bool has_faction;
    } TypeCacheEntry;
    static _Thread_local TypeCacheEntry cache[TYPE_CACHE_SIZE];
    unsigned degree=qlcg_doll_profession_degree(f);
    int grade=f?qlcg_clampi(f->level,0,9)/2:0;
    int leader_depth=f && id && id==f->leader_id?f->depth:-1;
    uint64_t revision=qlcg_doll_types_revision();
    TypeCacheEntry *entry=cache+(qlcg_hash_u32(id)&(TYPE_CACHE_SIZE-1));
    if (entry->revision==revision && entry->id==id && entry->role==role && entry->degree==degree &&
        entry->grade==grade && entry->leader_depth==leader_depth && entry->has_faction==(f!=NULL)) return entry->type;
    const QlcgDollType *type=settlement_type(f!=NULL,degree,role,grade,leader_depth,id);
    *entry=(TypeCacheEntry){.revision=revision,.type=type,.id=id,.role=role,.leader_depth=(int16_t)leader_depth,
        .degree=(uint8_t)degree,.grade=(uint8_t)grade,.has_faction=f!=NULL};
    return type;
}

bool qlcg_doll_expedition_pose(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollType *type,
                              uint32_t resident,double unix_ms,float center_x,float radius,unsigned side,
                              QlcgDollAIResult *pose) {
    int offset=qlcg_world_flat(w)||w->circumference<=0?0:qlcg_timezone_offset_min(center_x,w->circumference);
    QlcgDollCamp calendar={.culture=f?qlcg_culture_for_faction(w,f):NULL};
    QlcgDollAIContext ctx={.resident_id=resident,.local_hour=unix_ms/3600000.+offset/60.,.work_available=true,
        .day_kind=qlcg_doll_camp_day_kind(&calendar,unix_ms,offset),.campfire={0,radius}};
    if (!type) return false;
    memcpy(ctx.home,type->home,sizeof(ctx.home));
    memcpy(ctx.work,type->work,sizeof(ctx.work));
    memcpy(ctx.via,type->via,sizeof(ctx.via));
    memcpy(ctx.facing,type->facing,sizeof(ctx.facing));
    memcpy(ctx.meeting,type->meeting,sizeof(ctx.meeting));
    if (!qlcg_doll_ai_sample(type,&ctx,pose)) return false;

    static const int axis[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    side&=3;
    float tangent=qlcg_clampf(pose->x,-3.5f,3.5f),normal=qlcg_clampf(pose->z,-1,1)-radius;
    pose->x=axis[side][0]*tangent-axis[side][1]*normal;
    pose->z=axis[side][1]*tangent+axis[side][0]*normal;
    pose->yaw-=side*(QLCG_TAU*.25f);
    return true;
}

bool qlcg_doll_sample_resident(const QlcgDollCamp *camp,int slot,int role,uint32_t id,double unix_ms,
                              int utc_offset_minutes,QlcgDollSample *out) {
    const TerritoryFaction *f=camp->faction;
    if(!f||!f->active||!out||slot<0||qlcg_doll_job(role)<0||!isfinite(unix_ms))return false;
    memset(out,0,sizeof(*out));out->id=id;out->slot=slot;out->role=role;
    const QlcgDollType *type=qlcg_doll_settlement_type(f,role,id);if(!type)return false;
    double seconds=fmod(unix_ms/1000+(double)utc_offset_minutes*60,86400);if(seconds<0)seconds+=86400;
    QlcgDollAIContext context={0};context.resident_id=out->id;context.local_hour=seconds/3600;context.work_available=true;
    context.day_kind=qlcg_doll_camp_day_kind(camp,unix_ms,utc_offset_minutes);
    out->type=type;out->day_kind=context.day_kind;

    memcpy(context.home,type->home,sizeof(context.home));memcpy(context.work,type->work,sizeof(context.work));
    memcpy(context.via,type->via,sizeof(context.via));memcpy(context.facing,type->facing,sizeof(context.facing));
    memcpy(context.meeting,type->meeting,sizeof(context.meeting));
    float c=camp->cosine,s=camp->sine;
    memcpy(context.campfire,camp->campfire,sizeof(context.campfire));
    if(role==DOLL_ROLE_GATHER)context.work[0]-=QLCG_SETTLEMENT_PLAZA_X;
    if(camp->has_world&&role==DOLL_ROLE_GATHER) {
        float x=camp->field_station[0],z=camp->field_station[1];
        context.work_available=camp->has_field_station;
        if(!context.work_available && camp->plot_count) {
            const QlcgFarmPlot *plot=camp->plots;
            QlcgFarmWorkPoint point;
            if(qlcg_farm_plot_work(plot,0,&point)) {
                x=(float)(plot->cx-f->cx)*CHUNK_SIZE+point.foot[0];
                z=(float)(plot->cz-f->cz)*CHUNK_SIZE+point.foot[2];
                context.work_available=true;
            }
        }
        if(context.work_available) {
            context.work[0]=x*c+z*s-QLCG_SETTLEMENT_PLAZA_X;context.work[1]=-x*s+z*c;
        }
    }
    bool building=slot<QLCG_CIV_POP_MAX && (camp->builder_slots&(1u<<slot)) &&
        (role==DOLL_ROLE_CARPENTER || role==DOLL_ROLE_MASON);
    QlcgDollAIResult action;
    if (building && context.local_hour>=6 && context.local_hour<18) {
        float x=camp->worksites[slot][0],z=camp->worksites[slot][1];
        float tx=x*c+z*s-QLCG_SETTLEMENT_PLAZA_X,tz=-x*s+z*c;
        float travel=(float)fmin(1,fmin(context.local_hour-6,18-context.local_hour));
        action=(QlcgDollAIResult){.x=context.home[0]+travel*(tx-context.home[0]),
            .z=context.home[1]+travel*(tz-context.home[1]),.moving=travel<1,
            .state=travel<1?DOLL_STATE_WALK:DOLL_STATE_CRAFT,
            .yaw=travel<1?atan2f(tx-context.home[0],tz-context.home[1]):camp->worksites[slot][2]+camp->yaw};
        if (context.local_hour>=17 && action.moving) action.yaw+=3.14159265f;
    } else if(!qlcg_doll_ai_sample(type,&context,&action))return false;
    if(action.state==DOLL_STATE_SLEEP) {
        out->x=camp->parts[0].x;out->z=camp->parts[0].z;
        action.moving=false;out->indoor=camp->part_count>0;
    } else {
        if(role!=DOLL_ROLE_PRIEST) action.x+=QLCG_SETTLEMENT_PLAZA_X;
        out->x=action.x*c-action.z*s;out->z=action.x*s+action.z*c;
        if(role==DOLL_ROLE_PRIEST) {
            out->x+=camp->priest_center[0];out->z+=camp->priest_center[1];
        }
    }
    out->yaw=action.yaw-camp->yaw;
    out->state=action.state;out->moving=action.moving;out->motion=action.motion;
    out->type_id=type->id;out->type_name=qlcg_doll_profession_name(type);out->scale=type->scale;
    return true;
}
bool qlcg_doll_sample_town(const MacroWorld *w,const TerritoryFaction *f,int index,double unix_ms,
                           int offset,QlcgDollSample *out) {
    if (!w || !f || (unsigned)index>=f->additional_residents) return false;
    const QlcgTownResident *r=f->residents+index;
    const QlcgLot *lot=qlcg_lot_local(w,f->town_cx+r->dx,f->town_cz+r->dz);
    float yaw=lot?lot->turn*1.570796327f:0;
    QlcgDollCamp layout={.faction=f,.culture=qlcg_culture_for_faction(w,f),.cosine=cosf(yaw),.sine=sinf(yaw),.yaw=yaw};
    if (lot && lot->type==LOT_CUSTOM) {
        int door=qlcg_lot_primary_entrance(lot);
        if (qlcg_lot_entrance_ready(lot,door)) {
            layout.parts[0]=lot->parts[door];layout.part_count=1;
        }
    } else if (lot) for (int i=0;i<lot->count;i++) {
        const QlcgBuildingModel *model=qlcg_lot_model(lot->parts[i].model);
        if (model && model->kind==QLCG_BUILDING_ROOM) {
            layout.parts[0]=lot->parts[i];layout.part_count=1;break;
        }
    }
    if (!qlcg_doll_sample_resident(&layout,QLCG_CORE_RESIDENTS+index,qlcg_doll_job_role(r->job),r->id,unix_ms,offset,out)) return false;
    if (!out->indoor) {
        float dx=((r->id&15)-7.5f)*.38f,dz=(((r->id>>4)&15)-7.5f)*.38f;
        out->x=fmaxf(-15,fminf(15,out->x*.70f+dx));
        out->z=fmaxf(-15,fminf(15,out->z*.70f+dz));
        if (out->moving) {
            double phase=unix_ms/920.+(r->id&255)/256.;
            out->gait=1;out->gait_phase=(float)(phase-floor(phase));
        }
    }
    return true;
}
bool qlcg_doll_sample_camp(const QlcgDollCamp *camp,int slot,double unix_ms,
                          int utc_offset_minutes,QlcgDollSample *out) {
    if(!camp->faction || slot<0 || slot>=QLCG_DOLL_RESIDENTS) return false;
    return qlcg_doll_sample_resident(camp,slot,slot,qlcg_doll_resident_id(camp->faction,slot),unix_ms,
                                    utc_offset_minutes,out);
}
bool qlcg_doll_sample_world(const MacroWorld *w,const TerritoryFaction *f,int slot,double unix_ms,
                           int utc_offset_minutes,QlcgDollSample *out) {
    if(!f||!f->active||!out||slot<0||slot>=QLCG_DOLL_RESIDENTS||!isfinite(unix_ms))return false;
    QlcgDollCamp camp;
    qlcg_doll_prepare_camp(slot==DOLL_ROLE_GATHER?w:NULL,f,&camp);
    return qlcg_doll_sample_camp(&camp,slot,unix_ms,utc_offset_minutes,out);
}

bool qlcg_doll_sample(const TerritoryFaction *f,int slot,double unix_ms,
                     int utc_offset_minutes,QlcgDollSample *out) {
    return qlcg_doll_sample_world(NULL,f,slot,unix_ms,utc_offset_minutes,out);
}
void qlcg_doll_update_gait(QlcgDollGait *gait,QlcgDollSample *sample,float distance,float dt) {
    bool young=sample->body.stride!=QLCG_DOLL_STRIDE_NORMAL;
    float scale=fmaxf(young?.1f:.5f,sample->scale);
    float speed=dt>0 ? fminf(4.5f,distance/(dt*scale)) : gait->speed;
    gait->speed+=(speed-gait->speed)*fminf(1,dt*12);
    if(gait->speed<.04f) gait->speed=0;
    sample->gait=gait->speed<1.4f ? gait->speed/1.4f : fminf(2,1+(gait->speed-1.4f)/2.45f);
    float cycle=young?(sample->body.stride==QLCG_DOLL_STRIDE_CRAWL?1.25f:1.f):qlcg_doll_gait_cycle(sample->gait);
    gait->phase+=distance/(cycle*scale);
    gait->phase-=floorf(gait->phase);
    sample->gait_phase=gait->phase;
}

QlcgDollAction qlcg_doll_render_action(const QlcgDollSample *sample) {
    switch(sample->state) {
        case DOLL_STATE_RUN:
            return sample->moving?QLCG_DOLL_RUN:QLCG_DOLL_IDLE;
        case DOLL_STATE_WALK:
        case DOLL_STATE_APPROACH:
        case DOLL_STATE_RETURN:
        case DOLL_STATE_PROTECT:
        case DOLL_STATE_PATROL:
        case DOLL_STATE_WATCH:
            if(sample->gait>1) return QLCG_DOLL_RUN;
            return sample->gait>0?QLCG_DOLL_WALK:QLCG_DOLL_IDLE;
        case DOLL_STATE_WORK: return QLCG_DOLL_WORK;
        case DOLL_STATE_CAMPFIRE: return QLCG_DOLL_REST;
        case DOLL_STATE_SLEEP: return QLCG_DOLL_SLEEP;
        case DOLL_STATE_SIGNAL: return QLCG_DOLL_SIGNAL;
        case DOLL_STATE_SURVEY: return QLCG_DOLL_SURVEY;
        case DOLL_STATE_GUARD: return QLCG_DOLL_GUARD;
        case DOLL_STATE_CRAFT: return QLCG_DOLL_CRAFT;
        default: return QLCG_DOLL_IDLE;
    }
}
float qlcg_doll_render_phase(const QlcgDollSample *sample,double real_seconds) {
    QlcgDollAction action=qlcg_doll_render_action(sample);
    double cycles=real_seconds/qlcg_doll_action_duration(action);
    if(action==QLCG_DOLL_WALK||action==QLCG_DOLL_RUN) return sample->gait_phase;
    cycles+=(sample->id&255)/256.0;
    return isfinite(cycles)?(float)(cycles-floor(cycles)):0;
}
static void render_regular_pose(const QlcgDollSample *sample,double real_seconds,float out[QLCG_DOLL_BONE_COUNT*16]) {
    QlcgDollAction action=qlcg_doll_render_action(sample);
    if (!sample->moving && action!=QLCG_DOLL_SLEEP &&
        qlcg_doll_motion_pose(sample->motion,sample->body,real_seconds+(sample->id&255)/256.,out)) return;
    if(action==QLCG_DOLL_WALK||action==QLCG_DOLL_RUN) {
        double idle=real_seconds/qlcg_doll_action_duration(QLCG_DOLL_IDLE)+(sample->id&255)/256.0;
        float gait=sample->state==DOLL_STATE_RUN?2:sample->gait;
        qlcg_doll_gait_pose(sample->gait_phase,(float)(idle-floor(idle)),gait,sample->body,out);
    } else qlcg_doll_shaped_pose(action,qlcg_doll_render_phase(sample,real_seconds),sample->body,out);
}
void qlcg_doll_render_work_pose(const QlcgDollSample *sample,double real_seconds,float blend,
                                float out[QLCG_DOLL_BONE_COUNT*16]) {
    if (!sample->work.active || !(blend>0) || !(sample->scale>.01f)) {
        render_regular_pose(sample,real_seconds,out);
        return;
    }
    const float c=cosf(sample->yaw),s=sinf(sample->yaw),m=1/sample->scale;
    const float target[3]={m*(sample->work.dx*c-sample->work.dz*s),m*sample->work.height,
                           m*(sample->work.dx*s+sample->work.dz*c)};
    QlcgDollBody body=sample->body;
    body.scale=sample->scale;
    const QlcgDollAction action=qlcg_doll_render_action(sample);
    const float phase=qlcg_doll_render_phase(sample,real_seconds);
    if (blend<1 && (action==QLCG_DOLL_WALK || action==QLCG_DOLL_RUN)) {
        float gait[QLCG_DOLL_BONE_COUNT*16];
        render_regular_pose(sample,real_seconds,gait);
        qlcg_doll_work_pose(action,phase,body,target,1,out);
        for (int i=0;i<QLCG_DOLL_BONE_COUNT*16;i++) out[i]=qlcg_lerpf(gait[i],out[i],blend);
    } else qlcg_doll_work_pose(action,phase,body,target,blend,out);
}
void qlcg_doll_render_pose(const QlcgDollSample *sample,double real_seconds,float out[QLCG_DOLL_BONE_COUNT*16]) {
    if(sample->work.active && !sample->moving) qlcg_doll_render_work_pose(sample,real_seconds,1,out);
    else render_regular_pose(sample,real_seconds,out);
}
float qlcg_doll_labor_efficiency(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_civ_labor_efficiency(w,f);
}
const char *qlcg_doll_state_name(int state) {
    if(state==DOLL_STATE_SLEEP) return "屋内睡眠";
    const QlcgDollBehaviorInfo *info=qlcg_doll_behavior_info(state);
    return info?info->name:"休息";
}
