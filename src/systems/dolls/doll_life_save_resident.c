#include "doll_life_save_internal.h"
#include "doll_family.h"
#include "doll_population.h"
#include "systems/inventory/inventory_save.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/world_caves.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int64_t qlcg_doll_save_minute_field(QlCodec *io,int64_t value) {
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
        r->cave_until=qlcg_doll_save_minute_field(io,r->cave_until);
        if (r->cave_distance<0 || r->cave_distance>r->cave_visit.length ||
            (r->cave_mode==DOLL_CAVE_MINE && !r->cave_visit.ore_kind)) io->ok=false;
    } else if (r->cave_entered) io->ok=false;
}

void qlcg_doll_save_resident_cave_fields(QlCodec *io,QlcgDollLifeResident *r) {
    resident_cave_fields(io,r);
}

void qlcg_doll_save_visit_fields(QlCodec *io,QlcgCaveVisit *visit) {
    visit_fields(io,visit);
}

static void identity_fields(QlCodec *io,QlcgDollLifeResident *r,uint64_t clan_serial) {
    r->age_days=qlcg_io_f64(io,r->age_days);
    r->can_gestate=qlcg_io_bool(io,r->can_gestate);
    r->can_impregnate=qlcg_io_bool(io,r->can_impregnate);
    r->gestation_minutes=qlcg_io_i32(io,r->gestation_minutes);
    QlcgDollClan *clan=&r->clan;
    clan->serial=qlcg_io_uint(io,clan->serial,8);
    if (clan->serial) {
        clan->plane_x=qlcg_io_i32(io,clan->plane_x);
        clan->plane_z=qlcg_io_i32(io,clan->plane_z);
        qlcg_io_string(io,clan->name,sizeof(clan->name));
        if (clan->serial>clan_serial) io->ok=false;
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

static void history_fields(QlCodec *io,QlcgDollLifeResident *r) {
    QlcgDollCombat *c=&r->combat;
    unsigned flags=(unsigned)r->travelled+2u*c->struck;
    if (r->altar_minutes || r->altar_full_will || r->aid_target) flags|=4;
    if (r->will_shock) flags|=8;
    flags=(unsigned)qlcg_io_uint(io,flags,1);
    if (flags>15u) {io->ok=false;return;}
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
    {
        c->capacity=(uint8_t)qlcg_io_uint(io,c->capacity,1);
        c->spent=(uint8_t)qlcg_io_uint(io,c->spent,1);
        c->bout_spent=(uint8_t)qlcg_io_uint(io,c->bout_spent,1);
        c->trauma_flags=(uint8_t)qlcg_io_uint(io,c->trauma_flags,1);
        c->heal_accum=(uint8_t)qlcg_io_uint(io,c->heal_accum,1);
        if (c->quiet>DOLL_COMBAT_QUIET || c->trauma_flags>15 || c->heal_accum>=6 ||
            c->bout_spent>c->spent || (c->capacity?
            (c->capacity<DOLL_HIT_MIN || c->capacity>DOLL_HIT_MAX || c->spent>=c->capacity):
            (c->spent || c->bout_spent || c->heal_accum))) io->ok=false;
    }
    for (int i=0;i<4;i++) {
        c->limb[i]=(uint16_t)qlcg_io_uint(io,c->limb[i],2);
        if (c->limb[i]>DOLL_WOUND_MAX) io->ok=false;
    }
    c->bleeding=(uint8_t)qlcg_io_uint(io,c->bleeding,1);
    c->unconscious=(uint8_t)qlcg_io_uint(io,c->unconscious,1);
    if (c->bleeding>DOLL_BLEED_MAX || c->unconscious>DOLL_UNCONSCIOUS_MAX) io->ok=false;
}

void qlcg_doll_save_resident_fields(QlCodec *io,QlcgDollLifeResident *r,uint64_t clan_serial) {
    r->id=(uint32_t)qlcg_io_uint(io,r->id,4);
    r->partner_id=(uint32_t)qlcg_io_uint(io,r->partner_id,4);
    r->x=qlcg_io_f32(io,r->x);
    r->z=qlcg_io_f32(io,r->z);
    r->yaw=qlcg_io_f32(io,r->yaw);
    r->until_minute=qlcg_doll_save_minute_field(io,r->until_minute);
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
    if (qlcg_io_bool(io,r->name[0]!=0)) {
        qlcg_io_string(io,r->name,sizeof(r->name));
        if (!r->name[0]) io->ok=false;
    }
    inventory_save_fields(io,&r->inventory);
    identity_fields(io,r,clan_serial);
    family_fields(io,r);
    history_fields(io,r);
    {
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
    {
        r->sim_ready=qlcg_io_bool(io,r->sim_ready);
        if (r->sim_ready) r->last_sim_minute=qlcg_doll_save_minute_field(io,r->last_sim_minute);
        r->contact_order=qlcg_io_uint(io,r->contact_order,8);
        if (r->contact_order) r->last_contact_day=qlcg_io_i32(io,r->last_contact_day);
        r->physiology_rest=qlcg_io_bool(io,r->physiology_rest);
        r->following_player=qlcg_io_bool(io,r->following_player);
        QlcgDollRef *peer=&r->battle_opponent;
        if (qlcg_io_bool(io,peer->id!=0)) {
            peer->id=(uint32_t)qlcg_io_uint(io,peer->id,4);
            peer->plane_x=qlcg_io_i32(io,peer->plane_x);peer->plane_z=qlcg_io_i32(io,peer->plane_z);
            qlcg_io_string(io,peer->camp_uid,sizeof(peer->camp_uid));
            r->battle_next_minute=qlcg_doll_save_minute_field(io,r->battle_next_minute);
            if (!peer->id) io->ok=false;
        }
    }
    {
        r->prayer.completed=qlcg_io_bool(io,r->prayer.completed);
        if (r->prayer.completed) r->prayer.day=qlcg_io_i32(io,r->prayer.day);
    }
    {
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
    if (!r->id || r->slot>=QLCG_LIFE_RESIDENTS || qlcg_doll_job(r->role)<0 ||
        r->durability<=0 || r->durability>r->max_days || r->will>1000 || r->satiety>1000 ||
        r->energy>1000 || r->social>1000 || r->closeness>1000 || r->task>=DOLL_LIFE_TASK_COUNT ||
        r->resume_task>=DOLL_LIFE_TASK_COUNT || r->reason>=DOLL_LIFE_REASON_COUNT ||
        r->target>=DOLL_LIFE_TARGET_COUNT || r->routine_state>=DOLL_STATE_COUNT ||
        r->home>QLCG_SETTLEMENT_PARTS || r->work_plot>=QLCG_CIV_FARMS ||
        r->id==r->partner_id || !inventory_validate(&r->inventory)) io->ok=false;
}

uint32_t qlcg_doll_save_resident_mask(QlCodec *io,uint32_t mask) {
    uint16_t word=(uint16_t)qlcg_io_uint(io,mask>=UINT16_MAX?UINT16_MAX:mask,2);
    if (word==UINT16_MAX) return (uint32_t)qlcg_io_uint(io,mask,4);
    return word;
}

void qlcg_doll_save_resident_record(QlCodec *io,QlcgDollLifeResident *r,uint64_t clan_serial,ResidentBlock *block) {
    if (!io->ok) return;
    if (!io->reading) {
        QlCodec raw=qlcg_codec_mem(block->raw,false,sizeof(block->raw));
        qlcg_doll_save_resident_fields(&raw,r,clan_serial);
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
    qlcg_doll_save_resident_fields(&raw,r,clan_serial);
    io->ok=raw.ok && raw.bytes==raw_size;
}

static bool keeps_unique_item(const Inventory *inv) {
    if (!inventory_has_items(inv)) return false;
    for (int i=0;i<INV_SLOT_COUNT;i++) {
        InventoryItem item=inventory_equipped(inv,(InventorySlot)i);
        if (item==INV_ITEM_FLAG || item==INV_ITEM_TIGER_TALLY || item==INV_ITEM_SCEPTER || item>=INV_BUILTIN_END) return true;
    }
    for (int grid=INV_GRID_PACK;grid<=INV_GRID_POCKET;grid++) {
        int width,height;
        inventory_grid_dimensions(inv,grid,&width,&height);
        for (int z=0;z<height;z++) for (int x=0;x<width;x++) {
            InventoryItem item=inventory_grid_item(inv,grid,x,z);
            if (item==INV_ITEM_FLAG || item==INV_ITEM_TIGER_TALLY || item==INV_ITEM_SCEPTER || item>=INV_BUILTIN_END) return true;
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
        qlcg_doll_reputation_active(r,today) ||
        r->family_id || r->home_bound || qlcg_doll_named(r) || r->travelled || r->controlled ||
        r->mined || r->cave_mode || r->cave_feet || saved_host || r->id==f->leader_id || r->placed ||
        inventory_has_custom_data(&r->inventory) || inventory_overloaded(&r->inventory) ||
        keeps_unique_item(&r->inventory);
}

bool qlcg_doll_life_resident_retained(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeResident *r) {
    return qlcg_doll_life_identity_retained(w,f,r) || r->role>=DOLL_ROLE_FORAGER ||
        r->will<QLCG_LIFE_NEED_MAX || r->will_shock || r->altar_minutes || r->altar_full_will ||
        r->task==DOLL_LIFE_RECOVER || r->combat.struck || r->prayer.completed;
}

uint32_t qlcg_doll_save_saved_residents(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp) {
    uint32_t mask=qlcg_doll_away(camp);
    uint32_t heir=qlcg_doll_heir(w,f,camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (qlcg_doll_life_resident_retained(w,f,r) || inventory_has_items(&r->inventory) ||
            r->gestation_minutes || r->work_lease || r->work.active || r->physiology_rest ||
            r->id==camp->guard_owner || r->id==camp->chair_owner || r->id==heir ||
            r->combat.quiet || r->combat.bleeding || r->combat.unconscious)
            mask|=1u<<i;
    }
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (mask&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!r->partner_id || (!r->closeness && r->task!=DOLL_LIFE_TEA)) continue;
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if ((camp->active_slots&(1u<<j)) &&
            camp->residents[j].id==r->partner_id) {mask|=1u<<j;break;}
    }
    return mask&camp->active_slots;
}

bool qlcg_doll_save_write_independents(QlCodec *io,const MacroWorld *w,uint32_t count,ResidentBlock *block) {
    qlcg_io_uint(io,count,4);
    for (const QlcgDollLifeResident *item=w->independent;item && io->ok;item=item->next_independent) {
        QlcgDollLifeResident r=*item;
        qlcg_doll_save_resident_record(io,&r,w->clan_serial,block);
        qlcg_io_string(io,r.affiliation,sizeof(r.affiliation));
    }
    return io->ok;
}

static bool clan_at_home(const MacroWorld *w,const QlcgDollLifeResident *r) {
    return !w || !r->clan.serial || (r->clan.plane_x==w->opt.plane_x && r->clan.plane_z==w->opt.plane_z);
}

bool qlcg_doll_save_clan_at_home(const MacroWorld *w,const QlcgDollLifeResident *r) {
    return clan_at_home(w,r);
}

void qlcg_doll_save_read_independents(QlCodec *io,MacroWorld *stage,const MacroWorld *w,ResidentBlock *block) {
    uint32_t count=(uint32_t)qlcg_io_uint(io,0,4);
    if (count>stage->independent_serial || count>(io->limit-io->bytes)/5) io->ok=false;
    uint32_t previous=0;
    QlcgDollLifeResident **tail=&stage->independent;
    for (unsigned i=0;i<count && io->ok;i++) {
        QlcgDollLifeResident r={0};
        qlcg_doll_save_resident_record(io,&r,stage->clan_serial,block);
        qlcg_io_string(io,r.affiliation,sizeof(r.affiliation));
        qlcg_doll_save_restore_sim_clock(io,stage,&r);
        if (!io->ok || r.id<=previous || !clan_at_home(w,&r)) {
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
