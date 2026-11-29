#include "doll_life_save.h"
#include "systems/inventory/inventory_save.h"
#include "doll_family.h"
#include "doll_caravan.h"
#include "../world/model/buildings/editor_buildings.h"
#include "../world/cave_ore.h"
#include "../world/world_claims.h"
#include "systems/world/world_infinite.h"
#include "core/binary.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DOLL_INVENTORY_LEGACY_VERSION=14,
       DOLL_EXTENDED_SAVE_VERSION=DOLL_INVENTORY_LEGACY_VERSION+INV_SAVE_AUTO_EAT-INV_SAVE_LEGACY,
       DOLL_RECLAIM_SAVE_VERSION=DOLL_EXTENDED_SAVE_VERSION+1,
       DOLL_WILD_SAVE_VERSION=DOLL_RECLAIM_SAVE_VERSION+1, DOLL_WIDE_FACTION_SAVE_VERSION=DOLL_WILD_SAVE_VERSION+1,
       DOLL_REASSIGNED_TENT_SAVE_VERSION=DOLL_WIDE_FACTION_SAVE_VERSION+1, DOLL_TOWN_SAVE_VERSION=DOLL_REASSIGNED_TENT_SAVE_VERSION+1,
       DOLL_TIER_SAVE_VERSION=DOLL_TOWN_SAVE_VERSION+1,
       DOLL_COMPACT_SAVE_VERSION=DOLL_TIER_SAVE_VERSION+1, DOLL_PRAYER_SAVE_VERSION=DOLL_COMPACT_SAVE_VERSION+1,
       DOLL_PERSONALITY_SAVE_VERSION=DOLL_PRAYER_SAVE_VERSION+1, DOLL_ROAD_SAVE_VERSION=DOLL_PERSONALITY_SAVE_VERSION+1 };
/* 角色字段与最宽物品记录 */
enum { RESIDENT_RECORD_MAX=266+2*QLCG_DOLL_NAME_BYTES+17+6+INV_CELL_COUNT*(INV_ID_BYTES+5) };
_Static_assert(RESIDENT_RECORD_MAX<=UINT16_MAX,"resident record length");
typedef struct {
    uint8_t raw[RESIDENT_RECORD_MAX];
    uint8_t packed[RESIDENT_RECORD_MAX+RESIDENT_RECORD_MAX/255+16];
} ResidentBlock;
static const double age_bounds[DOLL_AGE_BANDS+1]={
    0,1.05*QLCG_DOLL_YEAR_DAYS,2.3*QLCG_DOLL_YEAR_DAYS,6*QLCG_DOLL_YEAR_DAYS,
    QLCG_DOLL_ADULT_YEARS*QLCG_DOLL_YEAR_DAYS,55*QLCG_DOLL_YEAR_DAYS,95*QLCG_DOLL_YEAR_DAYS
};
typedef struct { uint8_t count[DOLL_AGE_BANDS][2]; } CampDemographics;
typedef struct {
    uint32_t residents,members;
    uint8_t tunnels;
} CampCaveFields;

typedef struct { const char *clan[12],*name[16]; } LegacyNames;
static const LegacyNames old_names[]={
    {{"林","沈","顾","许","陆","叶","周","苏","江","谢","白","柳"},
     {"安","禾","青","宁","川","晴","岚","望","明","月","澄","雨","竹","初","微","遥"}},
    {{"Lin","Shen","Gu","Xu","Lu","Ye","Zhou","Su","Jiang","Xie","Bai","Liu"},
     {"An","He","Qing","Ning","Chuan","Qing","Lan","Wang","Ming","Yue","Cheng","Yu","Zhu","Chu","Wei","Yao"}},
    {{"林","沈","顧","許","陸","葉","周","蘇","江","謝","白","柳"},
     {"安","禾","青","寧","川","晴","嵐","望","明","月","澄","雨","竹","初","微","遙"}},
    {{"林","沈","顧","許","陸","葉","周","蘇","江","謝","白","柳"},
     {"安","禾","青","寧","川","晴","嵐","望","明","月","澄","雨","竹","初","微","遥"}}
};

static const LegacyNames *legacy_names(void) {
    int index=qlcg_i18n_get_index();
    if (index>=QLCG_BUILTIN_LOCALES)
        index=!strncmp(qlcg_i18n_get_locale(),"ja",2)?3:QLCG_LOCALE_EN;
    return old_names+index;
}

static int64_t minute_field(QlCodec *io,int64_t value) {
    uint64_t raw=qlcg_io_uint(io,(uint64_t)value,8);
    int64_t minute=raw<=INT64_MAX?(int64_t)raw:-1-(int64_t)(UINT64_MAX-raw);
    if (minute<(int64_t)INT32_MIN*1440 || minute>(int64_t)INT32_MAX*1440) io->ok=false;
    return minute;
}

static void cave_point_fields(QlCodec *io,CavePoint *point) {
    point->x=qlcg_io_f32(io,point->x);
    point->y=qlcg_io_f32(io,point->y);
    point->z=qlcg_io_f32(io,point->z);
    if (fabsf(point->x)>100000000.f || fabsf(point->z)>100000000.f ||
        point->y<QLCG_WORLD_MIN_Y || point->y>QLCG_WORLD_MAX_Y) io->ok=false;
}

static void visit_fields(QlCodec *io,QlcgCaveVisit *visit) {
    visit->id=(uint32_t)qlcg_io_uint(io,visit->id,4);
    visit->kind=(uint8_t)qlcg_io_uint(io,visit->kind,1);
    visit->ore_kind=(uint8_t)qlcg_io_uint(io,visit->ore_kind,1);
    visit->ore_mask=(uint8_t)qlcg_io_uint(io,visit->ore_mask,1);
    visit->count=(uint8_t)qlcg_io_uint(io,visit->count,1);
    visit->length=qlcg_io_f32(io,visit->length);
    if (visit->ore_kind) {
        visit->ore_segment=(uint8_t)qlcg_io_uint(io,visit->ore_segment,1);
        cave_point_fields(io,&visit->ore_point);
        if (visit->ore_segment>=QLCG_ORE_KEYS) io->ok=false;
    }
    if (!visit->id || visit->kind>CAVE_KIND_POND || visit->ore_kind>CAVE_ORE_IRON || visit->ore_mask>7 ||
        (visit->ore_kind && !(visit->ore_mask&CAVE_ORE_MASK(visit->ore_kind))) ||
        visit->count<2 || visit->count>sizeof(visit->points)/sizeof(visit->points[0]) ||
        visit->length<=0 || visit->length>8192) {
        io->ok=false;
        return;
    }
    for (int i=0;i<visit->count;i++) cave_point_fields(io,visit->points+i);
}

static void resident_cave_fields(QlCodec *io,QlcgDollLifeResident *r) {
    uint8_t flags=r->cave_mode|(r->mined?4:0)|(r->cave_feet?8:0)|(r->cave_entered?16:0);
    flags=(uint8_t)qlcg_io_uint(io,flags,1);
    if (flags>31) {io->ok=false;return;}
    r->cave_mode=flags&3;r->mined=(flags&4)!=0;r->cave_feet=(flags&8)!=0;r->cave_entered=(flags&16)!=0;
    if (r->mined) r->last_mine_day=qlcg_io_i32(io,r->last_mine_day);
    if (r->cave_feet) r->cave_y=qlcg_io_f32(io,r->cave_y);
    if (r->cave_mode) {
        visit_fields(io,&r->cave_visit);
        r->cave_distance=qlcg_io_f32(io,r->cave_distance);
        r->cave_until=minute_field(io,r->cave_until);
        if (r->cave_distance<0 || r->cave_distance>r->cave_visit.length ||
            (r->cave_mode==DOLL_CAVE_MINE && !r->cave_visit.ore_kind)) io->ok=false;
    } else if (r->cave_entered) io->ok=false;
}

static void identity_fields(QlCodec *io,QlcgDollLifeResident *r,unsigned version,uint64_t clan_serial) {
    r->age_days=qlcg_io_f64(io,r->age_days);
    r->can_gestate=qlcg_io_bool(io,r->can_gestate);
    r->can_impregnate=qlcg_io_bool(io,r->can_impregnate);
    r->gestation_minutes=qlcg_io_i32(io,r->gestation_minutes);
    const LegacyNames *old=version==3?legacy_names():NULL;
    if (old) {
        unsigned given_id=(unsigned)qlcg_io_uint(io,0,1);
        if (given_id>16 || (given_id && r->name[0])) io->ok=false;
        else if (given_id) snprintf(r->name,sizeof(r->name),"%s",old->name[given_id-1]);
    }
    QlcgDollClan *clan=&r->clan;
    clan->serial=qlcg_io_uint(io,clan->serial,8);
    if (clan->serial) {
        clan->plane_x=qlcg_io_i32(io,clan->plane_x);
        clan->plane_z=qlcg_io_i32(io,clan->plane_z);
        unsigned clan_id=old?(unsigned)qlcg_io_uint(io,0,1):0;
        if (!clan_id) qlcg_io_string(io,clan->name,sizeof(clan->name));
        else if (clan_id<=12) snprintf(clan->name,sizeof(clan->name),"%s",old->clan[clan_id-1]);
        else io->ok=false;
        if (clan->serial>clan_serial || (old && !clan->name[0])) io->ok=false;
    }
    if (r->age_days<0 || r->gestation_minutes< -1 || r->gestation_minutes>QLCG_DOLL_GESTATION_MINUTES) io->ok=false;
}

static void family_fields(QlCodec *io,QlcgDollLifeResident *r) {
    r->family_id=(uint32_t)qlcg_io_uint(io,r->family_id,4);
    qlcg_doll_family_ref_fields(io,&r->gestation_parent);
    r->miscarried=qlcg_io_bool(io,r->miscarried);
    if (r->miscarried) r->miscarriage_loss=qlcg_io_f64(io,r->miscarriage_loss);
    if (r->miscarriage_loss<0 || r->miscarriage_loss>QLCG_DOLL_GESTATION_DAYS ||
        (r->gestation_minutes && r->miscarried) ||
        (r->gestation_parent.id && (!r->family_id || !r->gestation_minutes))) io->ok=false;
}

static void history_fields(QlCodec *io,QlcgDollLifeResident *r,unsigned version) {
    QlcgDollCombat *c=&r->combat;
    unsigned flags=(unsigned)r->travelled+2u*c->struck;
    if (r->altar_minutes || r->altar_full_will || r->aid_target) flags|=4;
    if (version>=18 && r->will_shock) flags|=8;
    flags=(unsigned)qlcg_io_uint(io,flags,1);
    if (flags>(version>=18?15u:version>=11?7u:3u)) {io->ok=false;return;}
    r->travelled=(flags&1)!=0;
    c->struck=(flags&2)!=0;
    if (flags&4) {
        r->altar_minutes=(uint16_t)qlcg_io_uint(io,r->altar_minutes,2);
        r->altar_full_will=qlcg_io_bool(io,r->altar_full_will);
        r->aid_target=(uint32_t)qlcg_io_uint(io,r->aid_target,4);
        if (r->altar_minutes>DOLL_ALTAR_MINUTES_MAX || r->aid_target==r->id) io->ok=false;
    }
    if (flags&8) {
        r->will_shock=(uint16_t)qlcg_io_uint(io,r->will_shock,2);
        if (r->will_shock>QLCG_LIFE_NEED_MAX) io->ok=false;
    }
    if (!c->struck) return;
    c->quiet=(uint8_t)qlcg_io_uint(io,c->quiet,1);
    if (version>=18) {
        c->capacity=(uint8_t)qlcg_io_uint(io,c->capacity,1);
        c->spent=(uint8_t)qlcg_io_uint(io,c->spent,1);
        c->bout_spent=(uint8_t)qlcg_io_uint(io,c->bout_spent,1);
        c->trauma_flags=(uint8_t)qlcg_io_uint(io,c->trauma_flags,1);
        c->heal_accum=(uint8_t)qlcg_io_uint(io,c->heal_accum,1);
        if (c->quiet>DOLL_COMBAT_QUIET || c->trauma_flags>15 || c->heal_accum>=6 ||
            c->bout_spent>c->spent || (c->capacity?
            (c->capacity<DOLL_HIT_MIN || c->capacity>DOLL_HIT_MAX || c->spent>=c->capacity):
            (c->spent || c->bout_spent || c->heal_accum))) io->ok=false;
    } else if (c->quiet) {
        c->capacity=(uint8_t)qlcg_io_uint(io,c->capacity,1);
        c->spent=(uint8_t)qlcg_io_uint(io,c->spent,1);
        if (c->quiet>DOLL_COMBAT_QUIET || c->capacity<60 || c->capacity>105 ||
            !c->spent || c->spent>=c->capacity) io->ok=false;
        else if (io->reading) {c->bout_spent=c->spent;c->trauma_flags=c->heal_accum=0;}
    }
    for (int i=0;i<4;i++) {
        c->limb[i]=(uint16_t)qlcg_io_uint(io,c->limb[i],2);
        if (c->limb[i]>DOLL_WOUND_MAX) io->ok=false;
    }
    c->bleeding=(uint8_t)qlcg_io_uint(io,c->bleeding,1);
    c->unconscious=(uint8_t)qlcg_io_uint(io,c->unconscious,1);
    if (c->bleeding>DOLL_BLEED_MAX || c->unconscious>DOLL_UNCONSCIOUS_MAX) io->ok=false;
}

static void resident_fields(QlCodec *io,QlcgDollLifeResident *r,unsigned version,uint64_t clan_serial) {
    r->id=(uint32_t)qlcg_io_uint(io,r->id,4);
    r->partner_id=(uint32_t)qlcg_io_uint(io,r->partner_id,4);
    r->x=qlcg_io_f32(io,r->x);
    r->z=qlcg_io_f32(io,r->z);
    r->yaw=qlcg_io_f32(io,r->yaw);
    r->until_minute=minute_field(io,r->until_minute);
    r->meal_day=qlcg_io_i32(io,r->meal_day);
    r->tea_day=qlcg_io_i32(io,r->tea_day);
    r->satiety=(uint16_t)qlcg_io_uint(io,r->satiety,2);
    r->energy=(uint16_t)qlcg_io_uint(io,r->energy,2);
    r->social=(uint16_t)qlcg_io_uint(io,r->social,2);
    r->closeness=(uint16_t)qlcg_io_uint(io,r->closeness,2);
    r->slot=(uint8_t)qlcg_io_uint(io,r->slot,1);
    r->role=(uint8_t)qlcg_io_uint(io,r->role,1);
    r->home=(uint8_t)qlcg_io_uint(io,r->home,1);
    r->task=(uint8_t)qlcg_io_uint(io,r->task,1);
    r->resume_task=(uint8_t)qlcg_io_uint(io,r->resume_task,1);
    r->reason=(uint8_t)qlcg_io_uint(io,r->reason,1);
    r->target=(uint8_t)qlcg_io_uint(io,r->target,1);
    uint8_t idle_work=r->work_lease?DOLL_STATE_IDLE:r->routine_state;
    uint8_t state=(uint8_t)qlcg_io_uint(io,idle_work,1);
    if(io->reading) r->routine_state=state;
    bool moving=qlcg_io_bool(io,r->moving && !r->work_lease);
    if(io->reading) r->moving=moving;
    r->indoor=qlcg_io_bool(io,r->indoor!=0);
    r->work_plot=(uint8_t)qlcg_io_uint(io,r->work_plot,1);
    r->will=(uint16_t)qlcg_io_uint(io,r->will,2);
    r->max_days=qlcg_io_f64(io,r->max_days);r->durability=qlcg_io_f64(io,r->durability);
    r->temperature=qlcg_io_f32(io,r->temperature);r->height=qlcg_io_f32(io,r->height);
    r->placed=qlcg_io_bool(io,r->placed);
    r->plane_x=qlcg_io_i32(io,r->plane_x);r->plane_z=qlcg_io_i32(io,r->plane_z);
    r->wx=qlcg_io_f32(io,r->wx);r->wz=qlcg_io_f32(io,r->wz);r->eye_y=qlcg_io_f32(io,r->eye_y);
    if (version<4) qlcg_io_string(io,r->name,sizeof(r->name));
    else if (qlcg_io_bool(io,r->name[0]!=0)) {
        qlcg_io_string(io,r->name,sizeof(r->name));
        if (!r->name[0]) io->ok=false;
    }
    if (version>DOLL_INVENTORY_LEGACY_VERSION) {
        unsigned fields=version>=DOLL_EXTENDED_SAVE_VERSION?INV_SAVE_AUTO_EAT:
            INV_SAVE_LEGACY+version-DOLL_INVENTORY_LEGACY_VERSION;
        inventory_save_fields_version(io,&r->inventory,fields);
    } else inventory_legacy_fields(io,&r->inventory);
    if (version>=3) identity_fields(io,r,version,clan_serial);
    else qlcg_doll_init_adult(r);
    if (version>=4) family_fields(io,r);
    if (version>=8) history_fields(io,r,version);
    else if (version>=5) r->travelled=qlcg_io_bool(io,r->travelled);
    if (version<12 && (r->role>DOLL_ROLE_PRIEST || r->slot>=12)) io->ok=false;
    if (version>=DOLL_WILD_SAVE_VERSION) {
        uint8_t ext=(uint8_t)((r->home_bound?1u:0u)|(r->wild_unseen_minutes>0?2u:0u));
        ext=(uint8_t)qlcg_io_uint(io,ext,1);
        if (ext>3) io->ok=false;
        if (io->reading) {r->home_bound=(ext&1u)!=0;r->wild_unseen_minutes=0;}
        if (ext&1u) {
            r->home_cx=qlcg_io_i32(io,r->home_cx);r->home_cz=qlcg_io_i32(io,r->home_cz);
            r->home_part=(uint16_t)qlcg_io_uint(io,r->home_part,2);
            if (r->home_part>=4096) io->ok=false;
        }
        if (ext&2u) {
            r->wild_unseen_minutes=qlcg_io_i32(io,r->wild_unseen_minutes);
            if (r->wild_unseen_minutes<0 || r->wild_unseen_minutes>100000000) io->ok=false;
        }
    }
    if (version>=DOLL_TIER_SAVE_VERSION) {
        r->sim_ready=qlcg_io_bool(io,r->sim_ready);
        if (r->sim_ready) r->last_sim_minute=minute_field(io,r->last_sim_minute);
        r->contact_order=qlcg_io_uint(io,r->contact_order,8);
        if (r->contact_order) r->last_contact_day=qlcg_io_i32(io,r->last_contact_day);
        r->physiology_rest=qlcg_io_bool(io,r->physiology_rest);
        r->following_player=qlcg_io_bool(io,r->following_player);
        QlcgDollRef *peer=&r->battle_opponent;
        if (qlcg_io_bool(io,peer->id!=0)) {
            peer->id=(uint32_t)qlcg_io_uint(io,peer->id,4);
            peer->plane_x=qlcg_io_i32(io,peer->plane_x);peer->plane_z=qlcg_io_i32(io,peer->plane_z);
            qlcg_io_string(io,peer->camp_uid,sizeof(peer->camp_uid));
            r->battle_next_minute=minute_field(io,r->battle_next_minute);
            if (!peer->id) io->ok=false;
        }
    }
    if (version>=DOLL_PRAYER_SAVE_VERSION) {
        r->prayer.completed=qlcg_io_bool(io,r->prayer.completed);
        if (r->prayer.completed) r->prayer.day=qlcg_io_i32(io,r->prayer.day);
    }
    if (version>=DOLL_PERSONALITY_SAVE_VERSION) {
        if (qlcg_doll_named(r)) {
            QlcgDollPersonality p=io->reading?(QlcgDollPersonality){0}:qlcg_doll_resident_personality(r);
            p.temporal=(uint32_t)qlcg_io_uint(io,p.temporal,4);
            p.tags=(uint8_t)qlcg_io_uint(io,p.tags,1);
            if (!qlcg_doll_personality_valid(p)) io->ok=false;
            if (io->reading) {p.assigned=true;r->personality=p;}
        }
        unsigned active=r->task==DOLL_LIFE_MEAL?r->self_meal:0;
        unsigned meals=(unsigned)qlcg_io_uint(io,r->self_meals|(active<<4),1);
        active=meals>>4;
        if (active && (r->task!=DOLL_LIFE_MEAL || (active&(active-1)) || !(meals&active))) io->ok=false;
        if (io->reading) {r->self_meals=(uint8_t)(meals&DOLL_SELF_MEALS);r->self_meal=(uint8_t)active;}
        if (r->self_meals) r->self_meal_day=qlcg_io_i32(io,r->self_meal_day);
    }
    if (io->reading) {
        r->seat_slot=-1;r->home_slot=-1;
        r->work_lease=0;r->work_approach=0;r->work=(QlcgDollWorkPose){0};
        if (!r->contact_order) r->last_contact_day=INT32_MIN;
    }
    if (version<11 && (r->role>DOLL_ROLE_CARPENTER || r->task>DOLL_LIFE_SHIFT || r->resume_task>DOLL_LIFE_SHIFT ||
                       r->reason>DOLL_LIFE_COVER || r->target>DOLL_LIFE_GRANARY)) io->ok=false;
    if (!r->id || r->slot>=QLCG_LIFE_RESIDENTS || (version<9 && r->role>=3) || (version<10 && r->role>DOLL_ROLE_FORAGER) || qlcg_doll_job(r->role)<0 ||
        r->durability<=0 || r->durability>r->max_days || r->will>1000 || r->satiety>1000 ||
        r->energy>1000 || r->social>1000 || r->closeness>1000 || r->task>=DOLL_LIFE_TASK_COUNT ||
        r->resume_task>=DOLL_LIFE_TASK_COUNT || r->reason>=DOLL_LIFE_REASON_COUNT ||
        r->target>=DOLL_LIFE_TARGET_COUNT || r->routine_state>=(version>=7?DOLL_STATE_COUNT:DOLL_STATE_PATROL+1) ||
        r->home>QLCG_SETTLEMENT_PARTS || r->work_plot>=QLCG_CIV_FARMS ||
        r->id==r->partner_id || !inventory_validate(&r->inventory)) io->ok=false;
}

static uint32_t resident_mask(QlCodec *io,uint32_t mask,unsigned version) {
    uint16_t word=(uint16_t)qlcg_io_uint(io,mask>=UINT16_MAX?UINT16_MAX:mask,2);
    if (version>=12 && word==UINT16_MAX) return (uint32_t)qlcg_io_uint(io,mask,4);
    return word;
}

static void resident_record(QlCodec *io,QlcgDollLifeResident *r,unsigned version,uint64_t clan_serial,ResidentBlock *block) {
    if (!block) {resident_fields(io,r,version,clan_serial);return;}
    if (!io->ok) return;
    if (!io->reading) {
        QlCodec raw=qlcg_codec_mem(block->raw,false,sizeof(block->raw));
        resident_fields(&raw,r,version,clan_serial);
        if (!raw.ok) {io->ok=false;return;}
        size_t packed=qlcg_lz4_compress(block->raw,(size_t)raw.bytes,block->packed,sizeof(block->packed));
        bool compressed=packed && packed<raw.bytes;
        qlcg_io_uint(io,raw.bytes,2);
        qlcg_io_uint(io,compressed?packed:raw.bytes,2);
        qlcg_io_bytes(io,compressed?block->packed:block->raw,compressed?packed:(size_t)raw.bytes);
        return;
    }
    size_t raw_size=(size_t)qlcg_io_uint(io,0,2);
    size_t stored=(size_t)qlcg_io_uint(io,0,2);
    if (!io->ok || !stored || stored>raw_size || raw_size>sizeof(block->raw)) {io->ok=false;return;}
    bool compressed=stored<raw_size;
    qlcg_io_bytes(io,compressed?block->packed:block->raw,stored);
    if (!io->ok || (compressed && !qlcg_lz4_decompress(block->packed,stored,block->raw,raw_size))) {
        io->ok=false;
        return;
    }
    QlCodec raw=qlcg_codec_mem(block->raw,true,raw_size);
    resident_fields(&raw,r,version,clan_serial);
    io->ok=raw.ok && raw.bytes==raw_size;
}

static void reclaim_fields(QlCodec *io,QlcgDollLifeCamp *camp,unsigned version) {
    uint32_t mask=resident_mask(io,camp->reclaim_slots,version);
    if (mask&camp->active_slots) {io->ok=false;return;}
    camp->reclaim_slots=mask;
    for (int i=0;io->ok && i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        if (io->reading) *r=(QlcgDollLifeResident){0};
        inventory_save_fields_version(io,&r->inventory,INV_SAVE_AUTO_EAT);
        if (!inventory_has_items(&r->inventory)) io->ok=false;
    }
}

static int32_t cargo_field(QlCodec *io,int32_t amount) {
    amount=qlcg_io_i32(io,amount);
    if (amount<0 || amount>QLCG_CIV_RESOURCE_MAX) io->ok=false;
    return amount;
}

static void caravan_cave_fields(QlCodec *io,QlcgCaravan *g,unsigned version) {
    g->energy=cargo_field(io,g->energy);
    g->copper_ore=cargo_field(io,g->copper_ore);
    g->iron_ore=cargo_field(io,g->iron_ore);
    g->energy_day=qlcg_io_i32(io,g->energy_day);
    g->heated=qlcg_io_bool(io,g->heated);
    g->mined=qlcg_io_bool(io,g->mined);
    g->cave_minute=minute_field(io,g->cave_minute);
    g->cave_search_minute=minute_field(io,g->cave_search_minute);
    g->cave_mode=(uint8_t)qlcg_io_uint(io,g->cave_mode,1);
    unsigned max_mode=version>=14?DOLL_CAVE_EXIT_TO_MINE:DOLL_CAVE_TRAVEL;
    if (g->cave_mode>max_mode || g->energy_day<0 || g->cave_minute<0 || g->cave_search_minute<0) io->ok=false;
    if (!g->cave_mode) return;
    g->cave_until=minute_field(io,g->cave_until);
    if (g->cave_mode==DOLL_CAVE_TRAVEL) {
        g->cave_cx=qlcg_io_i32(io,g->cave_cx);
        g->cave_cz=qlcg_io_i32(io,g->cave_cz);
    }
    visit_fields(io,&g->cave_visit);
    g->cave_distance=qlcg_io_f32(io,g->cave_distance);
    if (g->cave_distance<0 || g->cave_distance>g->cave_visit.length+96.01f ||
        ((g->cave_mode==DOLL_CAVE_MINE || g->cave_mode==DOLL_CAVE_TRAVEL) && !g->cave_visit.ore_mask) ||
        (g->cave_mode==DOLL_CAVE_EXIT_TO_MINE && (!g->mined || g->cave_visit.ore_kind!=CAVE_ORE_COAL))) io->ok=false;
}

static void tunnel_field(QlCodec *io,const MacroWorld *w,QlcgTunnelShortcut *tunnel) {
    tunnel->id=(uint32_t)qlcg_io_uint(io,tunnel->id,4);
    tunnel->cx=qlcg_io_i32(io,tunnel->cx);
    tunnel->cz=qlcg_io_i32(io,tunnel->cz);
    unsigned kind=(unsigned)qlcg_io_uint(io,tunnel->kind|(tunnel->road?0x80:0),1);
    tunnel->kind=(uint8_t)(kind&0x7f);tunnel->road=(kind&0x80)!=0;
    if(tunnel->road && tunnel->kind!=CAVE_KIND_CIV_TUNNEL) io->ok=false;
    tunnel->portal=(uint8_t)qlcg_io_uint(io,tunnel->portal,1);
    tunnel->length=qlcg_io_f32(io,tunnel->length);
    if (!tunnel->id || tunnel->portal>1 || tunnel->length<=0 || tunnel->length>8192 ||
        (tunnel->kind!=CAVE_KIND_NATURAL_TUNNEL && tunnel->kind!=CAVE_KIND_UNDERGROUND_TUNNEL &&
         tunnel->kind!=CAVE_KIND_CIV_TUNNEL)) io->ok=false;
    int cx=tunnel->cx;
    if (w && (!qlcg_claims_canonical(w,&cx,tunnel->cz) || cx!=tunnel->cx)) io->ok=false;
}

enum { CARAVAN_FLAG_ISSUED_BIT=0x80 };

static void caravan_fields(QlCodec *io,QlcgDollLifeCamp *camp,const MacroWorld *w,unsigned version) {
    QlcgCaravan *g=&camp->caravan;
    g->members=resident_mask(io,g->members,version);
    if (!g->members) return;
    g->leader_id=(uint32_t)qlcg_io_uint(io,g->leader_id,4);
    g->seed=(uint32_t)qlcg_io_uint(io,g->seed,4);
    g->tent_style=version>=6?(uint8_t)qlcg_io_uint(io,g->tent_style,1):(uint8_t)qlcg_caravan_legacy_tent(g->seed);
    if (io->reading && version>=6 && version<DOLL_REASSIGNED_TENT_SAVE_VERSION)
        g->tent_style=(uint8_t)qlcg_lot_legacy_style(g->tent_style);
    if (version>=9) g->food=qlcg_io_i32(io,g->food);
    if (g->food<0 || g->food>QLCG_CIV_RESOURCE_MAX) io->ok=false;
    if(version>=DOLL_ROAD_SAVE_VERSION) {
        g->wagon=qlcg_io_bool(io,g->wagon);
        g->road_minutes=qlcg_io_i32(io,g->road_minutes);
        if(g->road_minutes<0) io->ok=false;
    }
    if (qlcg_lot_tent_half(g->tent_style)<=0) io->ok=false;
    uint8_t phase=(uint8_t)qlcg_io_uint(io,g->phase|(g->flag_issued?CARAVAN_FLAG_ISSUED_BIT:0),1);
    g->phase=phase&~CARAVAN_FLAG_ISSUED_BIT;
    g->flag_issued=(phase&CARAVAN_FLAG_ISSUED_BIT)!=0;
    g->cx=qlcg_io_i32(io,g->cx);g->cz=qlcg_io_i32(io,g->cz);
    g->goal_x=qlcg_io_i32(io,g->goal_x);g->goal_z=qlcg_io_i32(io,g->goal_z);
    g->next_minute=minute_field(io,g->next_minute);
    qlcg_io_string(io,g->destination,sizeof(g->destination));
    g->length=(uint8_t)qlcg_io_uint(io,g->length,1);
    g->cursor=(uint8_t)qlcg_io_uint(io,g->cursor,1);
    if (g->length>CARAVAN_ROUTE_MAX || g->cursor>g->length) {io->ok=false;return;}
    qlcg_io_bytes(io,g->directions,g->length);
    for (int i=0;i<g->length;i++) if (g->directions[i]>(version>=DOLL_ROAD_SAVE_VERSION?CARAVAN_ROAD:version>=13?CARAVAN_TUNNEL:3)) io->ok=false;
    for(int i=0;i<g->length && io->ok;i++) if(g->directions[i]==CARAVAN_ROAD) {
        RoadLeg *leg=g->roads+i;
        leg->edge=qlcg_io_i32(io,leg->edge);leg->start=qlcg_io_f32(io,leg->start);leg->end=qlcg_io_f32(io,leg->end);
        if((unsigned)leg->edge>=ROAD_RECORD_LIMIT || !isfinite(leg->start) || !isfinite(leg->end) || leg->start<0 || leg->end<0 ||
           (w && (!w->roads || leg->edge>=w->roads->edges_used || fmaxf(leg->start,leg->end)>w->roads->edges[leg->edge].length+1))) io->ok=false;
    }
    bool chief=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!r->placed || !r->travelled || !qlcg_doll_adult(r) ||
            (w && (r->plane_x!=w->opt.plane_x || r->plane_z!=w->opt.plane_z))) io->ok=false;
        if (r->id==g->leader_id && qlcg_doll_named(r)) chief=true;
    }
    if (!chief || (g->members&~camp->active_slots) || g->phase>CARAVAN_HOME || g->next_minute<0 ||
        (g->phase==CARAVAN_CAMPED && (g->length || g->cx!=g->goal_x || g->cz!=g->goal_z)) ||
        (g->phase==CARAVAN_JOIN && !g->destination[0]) ||
        (g->phase==CARAVAN_HOME && strcmp(g->destination,camp->faction_uid))) io->ok=false;
    if (w) {
        int x=g->cx,gx=g->goal_x;
        if (!qlcg_claims_canonical(w,&x,g->cz) || x!=g->cx ||
            !qlcg_claims_canonical(w,&gx,g->goal_z) || gx!=g->goal_x) io->ok=false;
    }
}

static uint8_t tunnel_mask(const QlcgCaravan *g) {
    uint8_t mask=0;
    for (int i=0;i<g->length;i++) if (g->directions[i]==CARAVAN_TUNNEL) mask|=(uint8_t)(1u<<i);
    return mask;
}

static bool caravan_cave_data(const QlcgCaravan *g) {
    return g->members && (g->energy || g->copper_ore || g->iron_ore || g->mined || g->heated ||
        g->energy_day || g->cave_mode || tunnel_mask(g));
}

static uint32_t cave_resident_mask(const QlcgDollLifeCamp *camp) {
    uint32_t mask=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->mined || r->cave_mode || r->cave_feet) mask|=1u<<i;
    }
    return mask;
}

static void write_caves(QlCodec *io,const MacroWorld *w,unsigned version) {
    unsigned count=0;
    for (int i=0;i<w->faction_count;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (camp && (caravan_cave_data(&camp->caravan) || cave_resident_mask(camp))) count++;
    }
    if (!count) return;
    qlcg_io_uint(io,count,2);
    for (int i=0;i<w->faction_count && io->ok;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp) continue;
        uint32_t mask=cave_resident_mask(camp);
        bool caravan=caravan_cave_data(&camp->caravan);
        if (!mask && !caravan) continue;
        qlcg_io_uint(io,i,version>=DOLL_WIDE_FACTION_SAVE_VERSION?2:1);
        qlcg_io_uint(io,mask,4);
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident r=camp->residents[j];
            resident_cave_fields(io,&r);
        }
        if (qlcg_io_bool(io,caravan)) {
            QlcgCaravan g=camp->caravan;
            caravan_cave_fields(io,&g,DOLL_WIDE_FACTION_SAVE_VERSION);
            for (int j=0;j<g.length;j++) if (g.directions[j]==CARAVAN_TUNNEL) tunnel_field(io,w,g.tunnels+j);
        }
    }
}

static void read_caves(QlCodec *io,MacroWorld *stage,const MacroWorld *w,CampCaveFields fields[MAX_FACTIONS],bool more,
                       unsigned version) {
    unsigned count=more?(unsigned)qlcg_io_uint(io,0,2):0;
    if ((more && !count) || count>MAX_FACTIONS) io->ok=false;
    int previous=-1;
    for (unsigned i=0;i<count && io->ok;i++) {
        int id=(int)qlcg_io_uint(io,0,version>=DOLL_WIDE_FACTION_SAVE_VERSION?2:1);
        uint32_t mask=(uint32_t)qlcg_io_uint(io,0,4);
        if (id<=previous || id>=MAX_FACTIONS || (mask&~fields[id].residents)) {io->ok=false;break;}
        previous=id;
        QlcgDollLifeCamp *camp=w?qlcg_doll_roster(stage,id,stage->life_minute*60000.):NULL;
        if (w && !camp) {io->ok=false;break;}
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident spare={0};
            QlcgDollLifeResident *r=camp?camp->residents+j:&spare;
            resident_cave_fields(io,r);
            if ((!r->cave_mode && !r->mined && !r->cave_feet) ||
                (r->cave_mode && (fields[id].members&(1u<<j)))) io->ok=false;
        }
        bool caravan=qlcg_io_bool(io,false);
        if ((caravan && !fields[id].members) || (!caravan && (fields[id].tunnels || !mask))) {io->ok=false;break;}
        if (caravan) {
            QlcgCaravan spare={0};
            QlcgCaravan *g=camp?&camp->caravan:&spare;
            caravan_cave_fields(io,g,version);
            uint8_t tunnels=fields[id].tunnels;
            for (int j=0;j<CARAVAN_ROUTE_MAX;j++) if (tunnels&(1u<<j)) tunnel_field(io,w,g->tunnels+j);
            if (g->cave_mode==DOLL_CAVE_TRAVEL &&
                (tunnels!=1 || g->cave_cx!=g->tunnels[0].cx || g->cave_cz!=g->tunnels[0].cz ||
                 (camp && (g->phase==CARAVAN_CAMPED || g->length!=1 || g->cursor)))) io->ok=false;
            fields[id].tunnels=0;
        }
    }
    for (int i=0;i<MAX_FACTIONS;i++) if (fields[i].tunnels) io->ok=false;
}

static unsigned demographics_fields(QlCodec *io,CampDemographics *people) {
    unsigned total=0;
    for (int band=0;band<DOLL_AGE_BANDS;band++) for (int pregnant=0;pregnant<2;pregnant++) {
        uint8_t *count=&people->count[band][pregnant];
        *count=(uint8_t)qlcg_io_uint(io,*count,1);
        total+=*count;
    }
    if (total>QLCG_LIFE_RESIDENTS) io->ok=false;
    return total;
}

unsigned qlcg_doll_age_band(double days) {
    unsigned band=0;
    while (band+1<DOLL_AGE_BANDS && days>=age_bounds[band+1]) band++;
    return band;
}

double qlcg_doll_age_band_days(unsigned band) {
    return age_bounds[band+1]-age_bounds[band];
}

static unsigned bucket_fields(QlCodec *io,QlcgDollLifeCamp *c) {
    c->bucket_count=(uint8_t)qlcg_io_uint(io,c->bucket_count,1);
    if (c->bucket_count>QLCG_LIFE_RESIDENTS) {io->ok=false;return 0;}
    if (c->bucket_count) c->bucket_day=qlcg_io_i32(io,c->bucket_day);
    unsigned people=0;
    for (unsigned i=0;i<c->bucket_count && io->ok;i++) {
        QlcgDollPopulationBucket *b=c->buckets+i;
        b->age=(uint8_t)qlcg_io_uint(io,b->age,1);
        b->job=(uint8_t)qlcg_io_uint(io,b->job,1);
        b->pregnant=(uint8_t)qlcg_io_uint(io,b->pregnant,1);
        b->health=(uint8_t)qlcg_io_uint(io,b->health,1);
        b->count=(uint8_t)qlcg_io_uint(io,b->count,1);
        for (unsigned k=0;k<i;k++) {
            const QlcgDollPopulationBucket *a=c->buckets+k;
            if (a->age==b->age && a->job==b->job && a->pregnant==b->pregnant && a->health==b->health)
                io->ok=false;
        }
        people+=b->count;
        if (!b->count || people>QLCG_LIFE_RESIDENTS || b->age>=DOLL_AGE_BANDS ||
            b->job>=DOLL_SETTLEMENT_JOBS || b->pregnant>1 || b->health>=DOLL_HEALTH_BANDS) io->ok=false;
    }
    return people;
}

static bool crop_present(const QlcgDollLifeHarvest *crop) {
    return crop->day || crop->food || crop->wood || crop->fiber || crop->pending;
}

static void crop_fields(QlCodec *io,QlcgDollLifeHarvest *crop) {
    crop->day=qlcg_io_i32(io,crop->day);
    crop->food=qlcg_io_i32(io,crop->food);
    crop->wood=qlcg_io_i32(io,crop->wood);
    crop->fiber=qlcg_io_i32(io,crop->fiber);
    crop->pending=qlcg_io_bool(io,crop->pending);
    if (crop->food<0 || crop->wood<0 || crop->fiber<0 ||
        crop->food>QLCG_CIV_RESOURCE_MAX || crop->wood>QLCG_CIV_RESOURCE_MAX ||
        crop->fiber>QLCG_CIV_RESOURCE_MAX) io->ok=false;
}

static void crops_fields(QlCodec *io,QlcgDollLifeHarvest *crops,unsigned version) {
    if (version<DOLL_COMPACT_SAVE_VERSION) {
        int count=version>=DOLL_TOWN_SAVE_VERSION?QLCG_CIV_FARMS:2;
        for (int i=0;i<count;i++) crop_fields(io,crops+i);
        return;
    }
    int count=0;
    if (!io->reading) for (int i=0;i<QLCG_CIV_FARMS;i++) count+=crop_present(crops+i);
    count=(int)qlcg_io_uint(io,count,1);
    if (count>QLCG_CIV_FARMS) {io->ok=false;return;}
    int previous=-1;
    for (int n=0;n<count && io->ok;n++) {
        int index=previous+1;
        if (!io->reading) while (!crop_present(crops+index)) index++;
        index=(int)qlcg_io_uint(io,index,1);
        if (index<=previous || index>=QLCG_CIV_FARMS) {io->ok=false;return;}
        crop_fields(io,crops+index);
        if (!crop_present(crops+index)) io->ok=false;
        previous=index;
    }
}

static void camp_fields(QlCodec *io,QlcgDollLifeCamp *c,unsigned version) {
    c->faction_id=qlcg_io_i32(io,c->faction_id);
    qlcg_io_string(io,c->faction_uid,sizeof(c->faction_uid));
    c->last_minute=minute_field(io,c->last_minute);
    c->tier=(uint8_t)qlcg_io_uint(io,c->tier,1);
    c->chair_owner=(uint32_t)qlcg_io_uint(io,c->chair_owner,4);
    c->guard_owner=(uint32_t)qlcg_io_uint(io,c->guard_owner,4);
    c->guard_day=qlcg_io_i32(io,c->guard_day);
    c->chair_yaw=qlcg_io_f32(io,c->chair_yaw);
    c->chair_x=qlcg_io_f32(io,c->chair_x);
    c->chair_z=qlcg_io_f32(io,c->chair_z);
    c->revision=(uint32_t)qlcg_io_uint(io,c->revision,4);
    c->meals=(uint32_t)qlcg_io_uint(io,c->meals,4);
    c->teas=(uint32_t)qlcg_io_uint(io,c->teas,4);
    c->shifts=(uint32_t)qlcg_io_uint(io,c->shifts,4);
    c->harvests=(uint32_t)qlcg_io_uint(io,c->harvests,4);
    if (c->faction_id<0 || c->faction_id>=MAX_FACTIONS || !c->faction_uid[0] || c->tier>DOLL_LIFE_DORMANT) io->ok=false;
    crops_fields(io,c->crops,version);
}

static void clock_fields(QlCodec *io,const MacroWorld *source,MacroWorld *destination,unsigned version) {
    bool tiered=version>=DOLL_TIER_SAVE_VERSION && qlcg_io_bool(io,source && source->doll_tiered);
    bool ready=qlcg_io_bool(io,source && source->life_clock_ready);
    int64_t minute=minute_field(io,source?source->life_minute:0);
    double days=qlcg_io_f64(io,source?source->life_days:0);
    uint32_t serial=(uint32_t)qlcg_io_uint(io,source?source->independent_serial:0,4);
    uint64_t clan_serial=version>=3?qlcg_io_uint(io,source?source->clan_serial:0,8):0;
    QlcgDollRef ref=source?source->saved_host:(QlcgDollRef){0};
    ref.id=(uint32_t)qlcg_io_uint(io,ref.id,4);
    ref.plane_x=qlcg_io_i32(io,ref.plane_x);ref.plane_z=qlcg_io_i32(io,ref.plane_z);
    qlcg_io_string(io,ref.camp_uid,sizeof(ref.camp_uid));
    if (days<0) io->ok=false;
    if (destination) {
        destination->doll_tiered=tiered;
        destination->life_clock_ready=ready;destination->life_minute=minute;destination->life_days=days;
        destination->independent_serial=serial;destination->saved_host=ref;
        destination->clan_serial=clan_serial;
    }
}

static void restore_sim_clock(QlCodec *io,MacroWorld *stage,QlcgDollLifeResident *r) {
    if (!r->sim_ready) {
        r->last_sim_minute=stage->life_minute;
        r->sim_ready=stage->life_clock_ready;
    }
    if (stage->life_clock_ready && r->last_sim_minute>stage->life_minute) io->ok=false;
    if (r->contact_order>stage->doll_contact_order) stage->doll_contact_order=r->contact_order;
}

static bool write_independents(QlCodec *io,const MacroWorld *w,uint32_t count,unsigned version,ResidentBlock *block) {
    qlcg_io_uint(io,count,4);
    for (const QlcgDollLifeResident *item=w->independent;item && io->ok;item=item->next_independent) {
        QlcgDollLifeResident r=*item;
        resident_record(io,&r,version,w->clan_serial,block);
    }
    return io->ok;
}

static bool keeps_unique_item(const Inventory *inv) {
    if (!inventory_has_items(inv)) return false;
    for (int i=0;i<INV_SLOT_COUNT;i++) {
        InventoryItem item=inventory_equipped(inv,(InventorySlot)i);
        if (item==INV_ITEM_FLAG || item>=INV_BUILTIN_END) return true;
    }
    for (int grid=INV_GRID_PACK;grid<=INV_GRID_POCKET;grid++) {
        int width,height;
        inventory_grid_dimensions(inv,grid,&width,&height);
        for (int z=0;z<height;z++) for (int x=0;x<width;x++) {
            InventoryItem item=inventory_grid_item(inv,grid,x,z);
            if (item==INV_ITEM_FLAG || item>=INV_BUILTIN_END) return true;
        }
    }
    return false;
}

bool qlcg_doll_life_identity_retained(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    if (!w || !f || !r) return true;
    QlcgDollRef host=w->saved_host.id?w->saved_host:w->active_host;
    bool host_here=host.id && host.plane_x==w->opt.plane_x && host.plane_z==w->opt.plane_z;
    bool saved_host=host_here && host.id==r->id && !strcmp(host.camp_uid,f->uid);
    int32_t today=qlcg_doll_game_day(w->life_minute);
    return qlcg_doll_contact_age(r,today)<=7 || r->following_player || r->battle_opponent.id ||
        r->family_id || r->home_bound || qlcg_doll_named(r) || r->travelled || r->controlled ||
        r->mined || r->cave_mode || r->cave_feet || saved_host || r->id==f->leader_id || r->placed ||
        inventory_uses_extended_fields(&r->inventory) || inventory_overloaded(&r->inventory) ||
        keeps_unique_item(&r->inventory);
}

bool qlcg_doll_life_resident_retained(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    return qlcg_doll_life_identity_retained(w,f,r) || r->role>=DOLL_ROLE_FORAGER ||
        r->will<QLCG_LIFE_NEED_MAX || r->will_shock || r->altar_minutes || r->altar_full_will ||
        r->task==DOLL_LIFE_RECOVER || r->combat.struck || r->prayer.completed;
}

static unsigned resident_save_version(const MacroWorld *w,const QlcgDollLifeResident *r) {
    if (qlcg_doll_named(r) || r->self_meals) return DOLL_PERSONALITY_SAVE_VERSION;
    if (r->prayer.completed) return DOLL_PRAYER_SAVE_VERSION;
    if (r->contact_order || r->following_player || r->battle_opponent.id || r->physiology_rest ||
        (r->sim_ready && (!w->life_clock_ready || r->last_sim_minute!=w->life_minute)))
        return DOLL_TIER_SAVE_VERSION;
    if (r->home_bound || r->wild_unseen_minutes>0) return DOLL_WILD_SAVE_VERSION;
    unsigned ver=DOLL_INVENTORY_LEGACY_VERSION+(inventory_save_version(&r->inventory)-INV_SAVE_LEGACY);
    const QlcgDollCombat *c=&r->combat;
    if (r->will_shock || (c->struck && (c->trauma_flags || c->heal_accum ||
        c->bout_spent!=(c->quiet?c->spent:0) || (!c->quiet && c->spent) ||
        (c->capacity && (c->capacity<60 || c->capacity>105)))))
        return DOLL_EXTENDED_SAVE_VERSION;
    return ver;
}

bool qlcg_doll_life_write_retained(FILE *file,const MacroWorld *w,const uint32_t *retained) {
    unsigned version=w->doll_tiered?DOLL_COMPACT_SAVE_VERSION:
        w->faction_count>256?DOLL_WIDE_FACTION_SAVE_VERSION:DOLL_INVENTORY_LEGACY_VERSION;
    unsigned count=0;
    uint32_t masks[MAX_FACTIONS]={0};
    uint32_t independents=0;
    for (const QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) {
        ++independents;
        unsigned needed=resident_save_version(w,r);
        if (needed>version) version=needed;
    }
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=&w->factions[i];
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp) continue;
        ++count;
        if(camp->caravan.wagon) version=DOLL_ROAD_SAVE_VERSION;
        for(int j=0;j<camp->caravan.length;j++) if(camp->caravan.directions[j]==CARAVAN_ROAD ||
            (camp->caravan.directions[j]==CARAVAN_TUNNEL && camp->caravan.tunnels[j].road)) version=DOLL_ROAD_SAVE_VERSION;
        if (camp->bucket_count && version<DOLL_TIER_SAVE_VERSION) version=DOLL_TIER_SAVE_VERSION;
        if (version<DOLL_TOWN_SAVE_VERSION) for (int j=2;j<QLCG_CIV_FARMS;j++) {
            if (crop_present(camp->crops+j)) {
                version=DOLL_TOWN_SAVE_VERSION;
                break;
            }
        }
        if (camp->caravan.members && camp->caravan.tent_style==LOT_REASSIGNED_TENT_STYLE &&
            version<DOLL_REASSIGNED_TENT_SAVE_VERSION) version=DOLL_REASSIGNED_TENT_SAVE_VERSION;
        if (camp->reclaim_slots && version<DOLL_RECLAIM_SAVE_VERSION) version=DOLL_RECLAIM_SAVE_VERSION;
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) {
            uint32_t bit=1u<<j;
            if (!(camp->active_slots&bit)) continue;
            const QlcgDollLifeResident *r=camp->residents+j;
            bool keep=w->doll_tiered || (retained?(retained[i]&bit)!=0:
                ((w->districts && f->level) || qlcg_doll_life_resident_retained(w,f,r)));
            if (!keep) continue;
            masks[i]|=bit;
            unsigned needed=resident_save_version(w,r);
            if (needed>version) version=needed;
        }
    }
    if (w->districts && version<DOLL_TOWN_SAVE_VERSION) version=DOLL_TOWN_SAVE_VERSION;
    long begin=qlcg_section_begin_ver(file,"DLL4",version);
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    clock_fields(&io,w,NULL,version);
    ResidentBlock *block=version>=DOLL_COMPACT_SAVE_VERSION?malloc(sizeof(*block)):NULL;
    if (version>=DOLL_COMPACT_SAVE_VERSION && !block) return false;
    if (!write_independents(&io,w,independents,version,block)) {free(block);return false;}
    qlcg_io_uint(&io,count,2);
    QlcgDollLifeCamp *copy=count?malloc(sizeof(*copy)):NULL;
    if (count && !copy) {free(block);return false;}
    for (int i=0;i<w->faction_count && io.ok;i++) {
        const TerritoryFaction *f=&w->factions[i];
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
        if (!camp) continue;
        *copy=*camp;
        copy->nav=NULL;
        CampDemographics people={0};
        uint32_t mask=masks[i];
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if ((copy->active_slots&~mask)&(1u<<j)) {
            const QlcgDollLifeResident *r=copy->residents+j;
            people.count[qlcg_doll_age_band(r->age_days)][r->gestation_minutes!=0]++;
        }
        copy->active_slots=mask;
        qlcg_doll_repair_links(copy);
        camp_fields(&io,copy,version);
        resident_mask(&io,mask,version);
        demographics_fields(&io,&people);
        if (version>=DOLL_TIER_SAVE_VERSION) bucket_fields(&io,copy);
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident r=copy->residents[j];
            if (r.enclosure_target.id || r.prayer.place) {
                r.moving=false;r.routine_state=DOLL_STATE_IDLE;
            }
            if (!r.placed) {
                r.plane_x=w->opt.plane_x;r.plane_z=w->opt.plane_z;
                r.wx=f->wx+r.x;r.wz=f->wz+r.z;
            }
            resident_record(&io,&r,version,w->clan_serial,block);
        }
        caravan_fields(&io,copy,w,version);
        if (version>=DOLL_RECLAIM_SAVE_VERSION) reclaim_fields(&io,copy,version);
    }
    free(block);
    free(copy);
    count=0;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active) count++;
    qlcg_io_uint(&io,count,2);
    for (int i=0;i<w->faction_count && io.ok;i++) if (w->factions[i].active) {
        qlcg_io_uint(&io,i,version>=DOLL_WIDE_FACTION_SAVE_VERSION?2:1);
        qlcg_io_f64(&io,w->factions[i].doll_birth_day);
        qlcg_io_f64(&io,w->factions[i].claim_progress);
        qlcg_io_f64(&io,w->factions[i].upgrade_progress);
        qlcg_io_bool(&io,w->factions[i].rebuilding_host);
    }
    qlcg_doll_family_write(&io,w);
    write_caves(&io,w,version);
    return io.ok && qlcg_section_finish(file,begin);
}

static bool sample_demographics(CampDemographics *people,unsigned total,uint32_t *rng,QlcgDollLifeResident *r) {
    if (!total) return false;
    unsigned pick=qlcg_hash_u32(++*rng)%total;
    for (unsigned band=0;band<DOLL_AGE_BANDS;band++) for (unsigned preg=0;preg<2;preg++) {
        uint8_t *count=&people->count[band][preg];
        if (pick>=*count) {pick-=*count;continue;}
        --*count;
        double from=age_bounds[band],to=age_bounds[band+1];
        if (preg) {
            double lo=fmax(from,QLCG_DOLL_CONCEPTION_MIN_DAYS);
            double hi=fmin(to,QLCG_DOLL_CONCEPTION_MAX_DAYS+QLCG_DOLL_GESTATION_DAYS);
            if (lo<hi) {from=lo;to=hi;}
            r->can_gestate=true;r->can_impregnate=false;
            r->gestation_minutes=1+(int32_t)(qlcg_hash_u32(++*rng)%QLCG_DOLL_GESTATION_MINUTES);
        }
        r->age_days=from+qlcg_rand01(rng)*(to-from);
        return true;
    }
    return false;
}

static uint32_t refill_identity(QlcgDollLifeCamp *c,QlcgDollLifeResident *r,uint32_t seed) {
    bool collision;
    do {
        seed=qlcg_hash_u32(seed+1);
        r->id=seed;collision=!seed;
        for (int j=0;j<QLCG_LIFE_RESIDENTS && !collision;j++)
            if ((c->active_slots&(1u<<j)) && c->residents[j].id==seed) collision=true;
    } while (collision);
    r->max_days=qlcg_doll_lifespan(seed);
    qlcg_doll_init_adult(r);
    return seed;
}

bool qlcg_doll_refill_bucket(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                             const QlcgDollPopulationBucket *bucket,uint32_t seed) {
    seed=refill_identity(camp,r,seed);
    CampDemographics people={0};
    people.count[bucket->age][bucket->pregnant]=1;
    if (!sample_demographics(&people,1,&seed,r)) return false;
    r->role=(uint8_t)qlcg_doll_job_role(bucket->job);
    double lo=bucket->health/(double)DOLL_HEALTH_BANDS,hi=(bucket->health+1.)/DOLL_HEALTH_BANDS;
    double fraction=lo+qlcg_rand01(&seed)*(hi-lo);
    r->durability=fmax(1.,r->max_days*fraction);
    return true;
}

static bool refill(MacroWorld *world,QlcgDollLifeCamp *c,uint32_t retained,int64_t minute,
                   CampDemographics *people,unsigned fillers) {
    TerritoryFaction *f=&world->factions[c->faction_id];
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];memcpy(remaining,f->occupations,sizeof(remaining));
    for (unsigned i=0;i<c->bucket_count;i++) {
        const QlcgDollPopulationBucket *b=c->buckets+i;
        if (b->count>remaining[b->job]) return false;
        remaining[b->job]-=b->count;
    }
    bool leader=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (retained&(1u<<i)) {
        QlcgDollLifeResident *r=c->residents+i;
        int job=qlcg_doll_job(r->role);
        if (job<0 || !remaining[job]) return false;
        remaining[job]--;
        if (r->id==f->leader_id) leader=true;
    }
    if (f->leader_id && !leader) return false;
    uint32_t seed=qlcg_infinite_seed(world->opt.seed,world->opt.plane_x,world->opt.plane_z)^qlcg_hash_str(f->uid)^qlcg_hash_u32((uint32_t)minute)^qlcg_hash_u32((uint32_t)((uint64_t)minute>>32));
    c->active_slots=retained;
    unsigned filled[DOLL_SETTLEMENT_JOBS]={0};
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (!((retained|c->reclaim_slots)&(1u<<i))) {
        int role=qlcg_doll_next_job(remaining,i);
        if (role<0) {c->residents[i]=(QlcgDollLifeResident){0};continue;}
        QlcgDollLifeResident *r=c->residents+i;
        r->name[0]=0;r->role=(uint8_t)qlcg_doll_job_role(role);
        r->seat_slot=-1;r->home_slot=-1;
        uint32_t rng=qlcg_hash_u32(seed^qlcg_hash_u32(filled[role]++ + role*QLCG_LIFE_RESIDENTS));
        rng=refill_identity(c,r,rng);
        if (people) {
            if (!sample_demographics(people,fillers,&rng,r)) return false;
            fillers--;
        }
        double avail=r->max_days-r->age_days;
        double target=avail>180.0?avail:fmin(r->max_days,180.0+fmax(0.0,avail));
        double spread=fmax(60.0,target*0.15);
        double draw=target+(qlcg_rand01(&rng)*2.0-1.0)*spread;
        r->durability=qlcg_clampd(round(draw),1.0,r->max_days);
        r->partner_id=0;r->closeness=0;
        r->sim_ready=true;r->last_sim_minute=minute;r->last_contact_day=INT32_MIN;
        remaining[role]--;c->active_slots|=1u<<i;
    }
    qlcg_doll_repair_links(c);
    for (int job=0;job<DOLL_SETTLEMENT_JOBS;job++) if (remaining[job]) return false;
    return !fillers;
}

bool qlcg_doll_life_write(FILE *file,const MacroWorld *w) {
    return qlcg_doll_life_write_retained(file,w,NULL);
}

static bool clan_at_home(const MacroWorld *w,const QlcgDollLifeResident *r) {
    return !w || !r->clan.serial || (r->clan.plane_x==w->opt.plane_x && r->clan.plane_z==w->opt.plane_z);
}

static void read_independents(QlCodec *io,MacroWorld *stage,const MacroWorld *w,unsigned version,ResidentBlock *block) {
    uint32_t count=version>=3?(uint32_t)qlcg_io_uint(io,0,4):qlcg_io_bool(io,false);
    unsigned min_bytes=block?5:version>=15?INV_HEADER_BYTES:INV_LEGACY_BYTES;
    if (version>=3 && (count>stage->independent_serial || count>(io->limit-io->bytes)/min_bytes)) io->ok=false;
    uint32_t previous=0;
    QlcgDollLifeResident **tail=&stage->independent;
    for (unsigned i=0;i<count && io->ok;i++) {
        QlcgDollLifeResident r={0};
        resident_record(io,&r,version,stage->clan_serial,block);
        restore_sim_clock(io,stage,&r);
        if (!io->ok || r.id<=previous || !clan_at_home(w,&r) || (version==1 && !r.name[0])) {
            io->ok=false;
            break;
        }
        previous=r.id;
        if (!w) continue;
        *tail=malloc(sizeof(r));
        if (!*tail) {io->ok=false;break;}
        **tail=r;
        tail=&(*tail)->next_independent;
    }
}

bool qlcg_doll_life_read(FILE *file,long limit,MacroWorld *w,const char owners[MAX_FACTIONS][17]) {
    long end;
    uint32_t version;
    if (!qlcg_section_open_ver(file,"DLL4",limit,DOLL_ROAD_SAVE_VERSION,&version,&end)) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    MacroWorld *stage=calloc(1,sizeof(*stage));
    ResidentBlock *block=version>=DOLL_COMPACT_SAVE_VERSION?malloc(sizeof(*block)):NULL;
    if (!stage || (version>=DOLL_COMPACT_SAVE_VERSION && !block)) {free(block);free(stage);return false;}
    if (w) {
        stage->opt=w->opt;stage->faction_count=w->faction_count;
        memcpy(stage->factions,w->factions,(size_t)w->faction_count*sizeof(w->factions[0]));
    }
    clock_fields(&io,NULL,stage,version);
    read_independents(&io,stage,w,version,block);
    unsigned count=(unsigned)qlcg_io_uint(&io,0,2);
    CampCaveFields caves[MAX_FACTIONS]={0};
    if (count>MAX_FACTIONS) io.ok=false;
    QlcgDollLifeCamp *camp=count && io.ok?malloc(sizeof(*camp)):NULL;
    if (count && !camp) io.ok=false;
    int previous=-1;
    for (unsigned i=0;i<count && io.ok;i++) {
        memset(camp,0,sizeof(*camp));
        camp->last_move_ms=NAN;
        camp_fields(&io,camp,version);
        if (!io.ok || camp->faction_id<=previous || (owners && strcmp(owners[camp->faction_id],camp->faction_uid)) ||
            (w && (camp->faction_id>=w->faction_count || !w->factions[camp->faction_id].active))) {io.ok=false;break;}
        previous=camp->faction_id;
        unsigned mask=resident_mask(&io,0,version);
        if (version<12 && mask>=(1u<<12)) {io.ok=false;break;}
        CampDemographics people={0};
        unsigned fillers=version>=4?demographics_fields(&io,&people):0;
        unsigned occupied=fillers;
        if (version>=DOLL_TIER_SAVE_VERSION) {
            occupied+=bucket_fields(&io,camp);
            if (camp->bucket_count && stage->life_clock_ready && camp->bucket_day>qlcg_doll_game_day(stage->life_minute)) io.ok=false;
        }
        for (unsigned bits=mask;bits;bits&=bits-1) occupied++;
        if (!io.ok || occupied>(unsigned)(version>=12?QLCG_LIFE_RESIDENTS:12)) {io.ok=false;break;}
        if (w && (version==1 || fillers)) qlcg_doll_life_seed_residents(w,w->factions+camp->faction_id,camp);
        for (int j=0;j<QLCG_LIFE_RESIDENTS && io.ok;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident *r=camp->residents+j;
            *r=(QlcgDollLifeResident){0};
            resident_record(&io,r,version,stage->clan_serial,block);
            restore_sim_clock(&io,stage,r);
            if (r->slot!=j || !clan_at_home(w,r) || (version==1 && !r->name[0])) io.ok=false;
            if (r->placed) stage->placed_count++;
            for (int k=0;k<j;k++) if ((mask&(1u<<k)) && camp->residents[k].id==r->id) io.ok=false;
        }
        camp->active_slots=mask;
        if (version>=5) caravan_fields(&io,camp,w,version);
        if (io.ok && version>=DOLL_RECLAIM_SAVE_VERSION) {
            reclaim_fields(&io,camp,version);
            for (uint32_t bits=camp->reclaim_slots;bits;bits&=bits-1) occupied++;
            if (occupied>QLCG_LIFE_RESIDENTS) io.ok=false;
        }
        if (camp->caravan.members)
            camp->caravan.cave_minute=(int64_t)llround(fmin(stage->life_days,INT32_MAX)*1440);
        if (io.ok && version>=13) caves[camp->faction_id]=(CampCaveFields){mask,camp->caravan.members,tunnel_mask(&camp->caravan)};
        if (w && io.ok) {
            const TerritoryFaction *f=&stage->factions[camp->faction_id];
            if (version==1 || version>=4)
                io.ok=refill(stage,camp,camp->active_slots,stage->life_minute,version>=4?&people:NULL,fillers);
            else {
                int roles[3]={0};
                for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) roles[camp->residents[j].role]++;
                for (int role=0;role<3;role++) if (roles[role]!=f->occupations[role]) io.ok=false;
                qlcg_doll_repair_links(camp);
            }
            if (io.ok) qlcg_caravan_issue_legacy_flag(camp,NULL);
            if (io.ok) io.ok=qlcg_doll_life_attach(stage,camp);
            if (io.ok) io.ok=qlcg_caravan_restore_site(stage,camp);
        }
    }
    free(block);
    free(camp);
    if (version==1) {
        if (w) for (int i=0;i<w->faction_count && io.ok;i++)
            if (w->factions[i].active && !qlcg_doll_life_camp_at(stage,i)) io.ok=false;
    } else {
        count=(unsigned)qlcg_io_uint(&io,0,2);
        if (count>MAX_FACTIONS) io.ok=false;
        previous=-1;
        for (unsigned i=0;i<count && io.ok;i++) {
            int id=(int)qlcg_io_uint(&io,0,version>=DOLL_WIDE_FACTION_SAVE_VERSION?2:1);
            double birth=qlcg_io_f64(&io,0),claim=qlcg_io_f64(&io,0),upgrade=qlcg_io_f64(&io,0);
            bool rebuilding=qlcg_io_bool(&io,false);
            if (id<=previous || id>=MAX_FACTIONS || birth<0 || birth>stage->life_days ||
                claim<0 || claim>=1 || upgrade<0 || upgrade>=1 ||
                (owners && !owners[id][0]) || (w && (id>=w->faction_count || !w->factions[id].active))) {
                io.ok=false;break;
            }
            previous=id;
            stage->factions[id].doll_birth_day=birth;
            stage->factions[id].claim_progress=claim;stage->factions[id].upgrade_progress=upgrade;
            stage->factions[id].rebuilding_host=rebuilding;
        }
    }
    if (io.ok && version>=4) qlcg_doll_family_read(&io,stage);
    if (io.ok && version>=13) read_caves(&io,stage,w,caves,ftell(file)<end,version);
    if (w && io.ok && version>=4) {
        for (const QlcgDollLifeResident *r=stage->independent;r && io.ok;r=r->next_independent)
            io.ok=qlcg_doll_family_member_valid(stage,-1,r);
        for (int i=0;i<stage->faction_count && io.ok;i++) {
            const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(stage,i);
            for (int j=0;camp && io.ok && j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j))
                io.ok=qlcg_doll_family_member_valid(stage,i,camp->residents+j);
        }
        if (io.ok) io.ok=qlcg_doll_family_reindex(stage,false);
    }
    bool ok=io.ok && ftell(file)==end;
    if (w && ok) {
        qlcg_doll_life_free(w);
        w->doll_life=stage->doll_life;stage->doll_life=NULL;
        w->caravan_sites=stage->caravan_sites;stage->caravan_sites=NULL;
        w->caravan_revision++;
        w->doll_family=stage->doll_family;stage->doll_family=NULL;
        w->independent=stage->independent;stage->independent=NULL;
        w->placed_count=stage->placed_count;w->independent_serial=stage->independent_serial;
        w->clan_serial=stage->clan_serial;
        w->saved_host=stage->saved_host;w->life_clock_ready=stage->life_clock_ready;
        w->life_minute=stage->life_minute;w->life_days=stage->life_days;
        w->doll_tiered=stage->doll_tiered;w->doll_contact_order=stage->doll_contact_order;
        for (int i=0;i<w->faction_count;i++) {
            w->factions[i].doll_birth_day=stage->factions[i].doll_birth_day;
            w->factions[i].claim_progress=stage->factions[i].claim_progress;
            w->factions[i].upgrade_progress=stage->factions[i].upgrade_progress;
            w->factions[i].rebuilding_host=stage->factions[i].rebuilding_host;
        }
    }
    qlcg_doll_life_free(stage);free(stage);
    return ok;
}
