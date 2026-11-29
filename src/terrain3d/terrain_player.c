
#include "systems/world/cave_water.h"
#include "terrain_view.h"
#include "systems/world/world_road.h"
#include "../systems/dolls/doll_life.h"
#include "../systems/world/world_settlement.h"
#include "../systems/world/world_caves.h"
#include "../systems/world/cave_sites.h"
#include "../systems/world/surface_stream.h"
#include "core/dev_tools.h"
#include "terrain_types.h"
#include "../core/math_util.h"
#include "../systems/world/ice_runtime.h"
#include "../systems/world/surface_internal.h"
#include "../core/measurements.h"
#include "../core/i18n.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>


#define GRAVITY            32.0f
#define JUMP_VELOCITY       9.0f
#define TERMINAL_VELOCITY  78.0f
#define WALK_SPEED          4.3f
#define SPRINT_SPEED        5.6f
#define SWIM_SPEED          2.6f
#define FLY_SPEED          12.0f
#define FLY_SPRINT_SPEED   36.0f
#define FLY_VERTICAL_SPEED 10.0f
#define DOUBLE_TAP_MS     300.0
#define HALF_WIDTH          0.3f
#define EYE_RATIO           0.94f

/* 玩家脚底相对地表的余量，避免陷进地面 */
#define GROUND_EPS       0.01f

/* 冰载荷档位：站/走/跑/起跳/落地 */
#define ICE_LOAD_STAND    1.00f
#define ICE_LOAD_WALK     1.15f
#define ICE_LOAD_RUN      1.35f
#define ICE_LOAD_JUMP     2.20f

static float body_height_of(const TerrainRenderer *tr, const GameSettings *s) {
    if (tr->controlled_doll_height > 0.1f) return tr->controlled_doll_height;
    float h = (float)(s ? s->profile.height_cm : 170) / 100.0f;
    return h > 0.1f ? h : 1.7f;
}


static float speed_scale_of(const GameSettings *s) {
    float h = (float)(s ? s->profile.height_cm : 170);
    return h > 1.0f ? h / 170.0f : 1.0f;
}

/* 眼高偏移：脚底到眼睛 + 台阶平滑 - 蹲下 */
static float eye_offset_of(const TerrainRenderer *tr, float body_h) {
    return body_h * EYE_RATIO + tr->step_offset - tr->crouch_offset;
}

void qlcg_terrain_place_player_at_spawn(TerrainRenderer *tr, const RegionData *reg, const GameSettings *s) {
    /* 局部原点即区块中心，出生区块已选定 */
    tr->x  = 0.0f;
    tr->z  = 0.0f;
    tr->vx = tr->vy = tr->vz = 0.0f;
    tr->on_ground      = true;
    tr->seat           = (TerrainPlayerSeat){0};
    tr->blocked_forward = false;
    tr->plant_contacts = 0;
    memset(&tr->block_feedback,0,sizeof(tr->block_feedback));
    tr->crouch_offset  = 0.0f;
    tr->step_offset    = 0.0f;
    tr->last_jump_tap_ms = -1.0e30;
    float gh  = qlcg_region_height_at(reg, 0.0f, 0.0f);
    float wl  = qlcg_region_water_at(reg, 0.0f, 0.0f);
    float eye = body_height_of(tr,s) * EYE_RATIO;
    tr->y  = qlcg_maxf(gh, wl) + eye + GROUND_EPS;
    /* 落地时略向下看，先收进脚下的地形 */
    tr->pitch = -0.34f;
    tr->yaw   = 0.0f;
}


static void handle_double_tap(TerrainRenderer *tr, const PlayerInput *in, bool flight_allowed) {
    if (!in || !in->jump_pressed) return;
    if (!flight_allowed) return;
    double now = qlcg_time_ms();
    if (now - tr->last_jump_tap_ms <= DOUBLE_TAP_MS) {
        tr->flying = !tr->flying;
        tr->vy     = 0.0f;
        tr->last_jump_tap_ms = -1.0e30;
    } else {
        tr->last_jump_tap_ms = now;
    }
}

static float ground_under(const RegionData *reg, float x, float z, float feet) {
    return fmaxf(qlcg_region_height_at(reg,x,z),qlcg_region_ice_ground(reg,x,z,HALF_WIDTH,feet));
}

/* 破冰当帧：余下分步内冰不再提供支撑 */
static float ground_under_no_ice(const RegionData *reg, float x, float z, float feet) {
    (void)feet;
    return qlcg_region_height_at(reg, x, z);
}

static float player_ground_at(const RegionData *reg, float x, float z, float ref_feet,
                              float body_h, bool ice_off, float *ceiling) {
    float floor;
    if (ceiling) *ceiling = INFINITY;
    if (qlcg_cave_column(reg,x,z,ref_feet,body_h,&floor,ceiling)) return floor;
    return ice_off ? ground_under_no_ice(reg, x, z, ref_feet)
                   : ground_under(reg, x, z, ref_feet);
}

bool qlcg_terrain_seat_offer(const TerrainRenderer *tr,const RegionData *reg,QlcgSeatMount *seat) {
    if (!reg || !tr->controlled_doll.id || tr->flying || tr->in_water || !tr->on_ground || tr->seat.pose) return false;
    const TerrainToolHit *target=&tr->aim_target;
    if (target->kind==AIM_HIT_SEAT && target->distance<=QLCG_SEAT_REACH) {
        *seat=target->seat;
        return true;
    }
    return false;
}

bool qlcg_terrain_sit(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s,QlcgDollBody body) {
    if (tr->seat.pose) {
        int first=tr->seat.mount.kind==QLCG_SEAT_CHAIR?QLCG_SIT_CHAIR_1:QLCG_SIT_CROSS_1;
        int end=tr->seat.mount.kind==QLCG_SEAT_CHAIR?QLCG_SIT_CROSS_1:QLCG_SIT_COUNT;
        tr->seat.pose=(QlcgDollSeat)(tr->seat.pose+1<end?tr->seat.pose+1:first);
    } else {
        QlcgSeatMount target;
        if (!qlcg_terrain_seat_offer(tr,reg,&target)) return false;
        bool anchored=tr->aim_target.kind==AIM_HIT_SEAT;
        if (anchored) {
            if (!qlcg_settlement_seat_at(reg,target.x,target.y,target.z,&target)) return false;
            tr->aim_target.seat.occupied=target.occupied;
            if (target.occupied) return false;
        }
        if (qlcg_water_at_xyz(reg,target.x,target.floor+.05f,target.z).level>target.floor+.04f) return false;
        tr->seat=(TerrainPlayerSeat){.mount=target,.pose=target.kind==QLCG_SEAT_CHAIR?QLCG_SIT_CHAIR_1:QLCG_SIT_CROSS_1,
            .return_dx=tr->x-target.x,.return_dz=tr->z-target.z,
            .return_floor=tr->y-eye_offset_of(tr,body_height_of(tr,s)),.anchored=anchored};
        tr->x=target.x;tr->z=target.z;tr->yaw=target.yaw;
        tr->step_offset=tr->crouch_offset=0;tr->vx=tr->vy=tr->vz=0;
        tr->last_jump_tap_ms=-1.0e30;
    }
    const QlcgSeatMount *mount=&tr->seat.mount;
    tr->y=mount->floor+body.scale*qlcg_doll_seat_eye(tr->seat.pose,(mount->y-mount->floor)/body.scale,body);
    tr->probe_cache.valid=false;
    return true;
}

void qlcg_terrain_stand(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s) {
    if (!tr->seat.pose) return;
    float x=tr->x+tr->seat.return_dx,z=tr->z+tr->seat.return_dz,from=tr->seat.return_floor;
    float body_h=body_height_of(tr,s);
    float floor=reg?player_ground_at(reg,x,z,from,body_h,false,NULL):NAN;
    if (isfinite(floor)) {
        floor=fmaxf(floor,qlcg_settlement_landing(reg,x,z,from+.10f,from-.55f,HALF_WIDTH));
        tr->x=x;tr->z=z;
    } else floor=tr->seat.mount.floor;
    tr->y=floor+body_h*EYE_RATIO+GROUND_EPS;
    tr->seat=(TerrainPlayerSeat){0};tr->probe_cache.valid=false;
}

static bool body_fits(const RegionData *reg,float x,float feet,float z,float height,
                      float floor,float ceiling) {
    return feet>=floor-GROUND_EPS && feet+height<=ceiling &&
           !qlcg_cave_blocked(reg,x,feet,z,height,HALF_WIDTH) &&
           !qlcg_region_blocked(reg,x,feet,z,height,HALF_WIDTH) &&
           !qlcg_settlement_blocked(reg,x,feet,z,height,HALF_WIDTH);
}

void qlcg_terrain_set_spirit_walk(TerrainRenderer *tr,RegionData *reg,MacroWorld *w,
                                  const GameSettings *s,bool enabled) {
    if (!w) return;
    qlcg_terrain_stand(tr,reg,s);
    w->spirit_walk=enabled;
    tr->flying=enabled;
    tr->vx=tr->vy=tr->vz=0;
    tr->step_offset=tr->crouch_offset=0;
    tr->on_ground=tr->in_water=tr->blocked_forward=false;
    tr->last_jump_tap_ms=-1.0e30;
    tr->plant_contacts=0;
    tr->probe_cache.valid=false;
    if (enabled) {
        if (w->ice_state) w->ice_state->occ_valid=false;
        qlcg_ice_visual_cracks_clear(tr);
        return;
    }
    if (!reg) return;
    qlcg_terrain_require_ground(reg,tr->x,tr->z);
    float height=body_height_of(tr,s), eye=height*EYE_RATIO, feet=tr->y-eye;
    float ceiling, floor=player_ground_at(reg,tr->x,tr->z,feet,height,false,&ceiling);
    if (!isfinite(floor) || body_fits(reg,tr->x,feet,tr->z,height,floor,ceiling)) return;
    /* 先回到同一洞腔，再考虑地面 */
    if (!body_fits(reg,tr->x,floor+GROUND_EPS,tr->z,height,floor,ceiling)) {
        floor=ground_under(reg,tr->x,tr->z,QLCG_WORLD_MAX_Y);
        floor=fmaxf(floor,qlcg_region_landing(reg,tr->x,tr->z,QLCG_WORLD_MAX_Y,floor,HALF_WIDTH));
        floor=fmaxf(floor,qlcg_settlement_landing(reg,tr->x,tr->z,QLCG_WORLD_MAX_Y,floor,HALF_WIDTH));
    }
    tr->y=floor+GROUND_EPS+eye;
}

static bool seat_supported(const TerrainRenderer *tr,const RegionData *reg) {
    const QlcgSeatMount *seat=&tr->seat.mount;
    if (qlcg_water_at_xyz(reg,tr->x,seat->floor+.05f,tr->z).level>seat->floor+.04f) return false;
    if (!tr->seat.anchored) return fabsf(qlcg_cave_support_at(reg,tr->x,tr->z,seat->floor+.06f,.9f)-seat->floor)<.06f;
    QlcgSeatMount actual;
    return qlcg_settlement_seat_at(reg,tr->x,seat->y,tr->z,&actual) && !actual.occupied &&
        actual.kind==seat->kind && fabsf(actual.y-seat->y)<.04f && fabsf(actual.floor-seat->floor)<.04f &&
        hypotf(actual.x-tr->x,actual.z-tr->z)<.05f && fabsf(remainderf(actual.yaw-seat->yaw,QLCG_TAU))<.08f;
}

/* 脚底确实踩在冰上：冰顶高于地面且与脚底贴合 */
static bool standing_on_ice(const RegionData *reg, float x, float z, float feet, float *out_top) {
    float top = qlcg_region_ice_ground(reg, x, z, HALF_WIDTH, feet);
    if (!isfinite(top)) return false;
    float terr = qlcg_region_height_at(reg, x, z);
    if (!(top > terr + 0.02f)) return false;
    if (fabsf(feet - top) > 0.30f) return false;
    if (out_top) *out_top = top;
    return true;
}

static void block_horizontal(TerrainRenderer *tr, const PlayerInput *in, float dx, float dz) {
    if (dx!=0) tr->vx=0;
    if (dz!=0) tr->vz=0;
    if (in->forward && !in->back && sinf(tr->yaw)*dx-cosf(tr->yaw)*dz>1e-6f)
        tr->blocked_forward=true;
}

static void move_horizontal(TerrainRenderer *tr, RegionData *reg, const PlayerInput *in,
                            float *feet, float dx, float dz, float body_h, float step_h,
                            bool was_grounded, bool ice_off) {
    if (dx==0 && dz==0) return;
    float nx=tr->x+dx, nz=tr->z+dz;
    if(qlcg_region_chunk_at(reg,nx,nz,NULL,NULL)!=qlcg_region_chunk_at(reg,tr->x,tr->z,NULL,NULL))
        qlcg_terrain_require_ground(reg,nx,nz);
    float terrain=qlcg_region_height_at(reg,nx,nz);
    float ground=player_ground_at(reg,nx,nz,*feet,body_h,ice_off,NULL);
    bool supported=(was_grounded || tr->on_ground) && !ice_off;
    bool stepping=supported && !tr->flying && tr->vy<=0;
    if (stepping) {
        ground=fmaxf(ground,qlcg_region_step_surface(reg,nx,nz,*feet,step_h,HALF_WIDTH));
        float top=qlcg_settlement_landing(reg,nx,nz,*feet+fminf(step_h,.30f),*feet-step_h,HALF_WIDTH);
        ground=fmaxf(ground,top);
    }
    bool blocked=!isfinite(terrain);
    blocked=blocked || (qlcg_region_blocked(reg,nx,fmaxf(*feet,ground),nz,body_h,HALF_WIDTH)
        && !qlcg_region_blocked(reg,tr->x,*feet,tr->z,body_h,HALF_WIDTH));
    blocked=blocked || (qlcg_settlement_blocked(reg,nx,fmaxf(*feet,ground),nz,body_h,HALF_WIDTH)
        && !qlcg_settlement_blocked(reg,tr->x,*feet,tr->z,body_h,HALF_WIDTH));
    float contact_feet = stepping ? fmaxf(*feet,ground) : *feet;
    blocked=blocked || qlcg_cave_motion_blocked(reg,tr->x,*feet,tr->z,nx,contact_feet,nz,body_h,HALF_WIDTH);
    float old_terrain=qlcg_region_height_at(reg,tr->x,tr->z);
    if (!tr->flying && terrain>*feet-GROUND_EPS && terrain>old_terrain+1e-6f &&
        ground>=terrain && !qlcg_cave_column(reg,tr->x,tr->z,*feet,body_h,NULL,NULL)) {
        float limit=qlcg_movement_rules()->max_slope_degrees;
        float slope=fmaxf(qlcg_region_slope_at(reg,tr->x,tr->z),qlcg_region_slope_at(reg,nx,nz));
        if (limit<90 && slope>tanf(limit*QLCG_PI/180)+1e-5f) blocked=true;
    }
    float rise=ground-*feet;
    if (rise>0 && (!(stepping || tr->in_water || tr->flying) || rise>step_h)) blocked=true;
    if (blocked) { block_horizontal(tr,in,dx,dz); return; }
    tr->x=nx; tr->z=nz;
    if (rise>0) {
        *feet=ground; tr->step_offset-=rise;
        tr->on_ground=true;
    } else if (stepping && -rise<=step_h) {
        *feet=ground; tr->on_ground=true;
    }
}

static void wear_equipment_time(TerrainRenderer *tr,Inventory *inv,InventorySlot slot,float dt) {
    if (!inv || (unsigned)slot>INV_SLOT_ACCESSORY_3 || !(dt>0)) return;
    float elapsed=tr->equipment_wear_fraction[slot]+dt*(INV_WEAR_POINT/10.0f);
    unsigned ticks=(unsigned)elapsed;
    tr->equipment_wear_fraction[slot]=elapsed-(float)ticks;
    if (ticks) inventory_wear_equipped(inv,slot,ticks);
}

void qlcg_terrain_update_player(TerrainRenderer *tr, RegionData *reg, MacroWorld *w,
                                const GameSettings *s, const CalendarClock *clk,
                                const PlayerInput *in, float dt) {
    tr->blocked_forward=false;
    if (!reg || !in) return;
    const QlcgDollLifeResident *host=qlcg_doll_resolve(w,tr->controlled_doll,NULL,NULL);
    const bool overloaded=w && inventory_movement_blocked(&w->inventory,w->inventory_rules.unlimited_weight,true,false);
    Inventory *gear=w ? &w->inventory : NULL;
    Inventory *wear=w && !inventory_scope_applies(w->inventory_rules.no_wear,true,false) ? gear : NULL;
    const PlayerInput resting={.inspect_plants=in->inspect_plants};
    if (overloaded || (host && host->combat.unconscious)) in=&resting;
    if (overloaded) {
        tr->vx=tr->vz=0;
        if (tr->flying || tr->vy>0) tr->vy=0;
        tr->last_jump_tap_ms=-1.0e30;
    }
    if (!qlcg_region_chunk_at(reg,tr->x,tr->z,NULL,NULL))
        qlcg_terrain_require_ground(reg,tr->x,tr->z);
    if (dt > 0.1f) dt = 0.1f;               /* 卡顿时别让玩家瞬移 */
    const bool spirit=w && w->spirit_walk;
    if (w && w->ice_time_valid) {
        qlcg_ice_tick(reg, tr->x, tr->z, 2);
        if (!spirit) qlcg_ice_set_occupant(w,reg->center_x+tr->x,reg->center_z+tr->z,HALF_WIDTH);
    }

    PlayerInput stood;
    if (tr->seat.pose) {
        if (!in->forward && !in->back && !in->left && !in->right && !in->jump && !in->crouch &&
            seat_supported(tr,reg)) goto environment;
        qlcg_terrain_stand(tr,reg,s);
        stood=*in;
        stood.jump=stood.jump_pressed=false;
        in=&stood;
    }

    const float body_h    = body_height_of(tr,s);
    const float speed_sc  = tr->controlled_doll_height > 0.1f ? body_h / 1.7f : speed_scale_of(s);
    InventorySlot vest=inventory_active_slot(gear,INV_ITEM_LIFE_VEST);
    InventorySlot boots=inventory_active_slot(gear,INV_ITEM_SPRING_SHOES);
    InventorySlot wings=inventory_active_slot(gear,INV_ITEM_WINGS);
    InventorySlot pants=inventory_active_slot(gear,INV_ITEM_SPEED_PANTS);
    bool springs=!overloaded && boots!=INV_SLOT_COUNT;
    const float eye_off0  = eye_offset_of(tr, body_h);
    float feet = tr->y - eye_off0;          /* 对外仍是眼高，内部按脚底算 */
    QLCG_DEV_ONLY(bool ice_broke_frame = false;)           /* 本帧是否发生过破冰 */
    if (spirit) {
        tr->flying=true;
    } else {
        float resolved=qlcg_region_ice_resolve(reg,tr->x,feet,tr->z,body_h,HALF_WIDTH);
        if (isfinite(resolved)) { feet=resolved; tr->vy=0; }
        bool flight_allowed=w && w->opt.play_mode==PLAY_MODE_LEISURE;
        handle_double_tap(tr,in,flight_allowed);
        if (!flight_allowed) tr->flying=false;
    }

    /* ---- 蹲下：眼高插值到 65% */
    bool crouching = !tr->flying && in->crouch;
    float crouch_target = crouching ? body_h * 0.35f : 0.0f;
    tr->crouch_offset += (crouch_target - tr->crouch_offset) * qlcg_minf(1.0f, dt * 16.0f);

    /* ---- 水平意图 */
    float fwd_x = sinf(tr->yaw), fwd_z = -cosf(tr->yaw);
    float rgt_x = cosf(tr->yaw), rgt_z =  sinf(tr->yaw);
    float wish_x = 0.0f, wish_z = 0.0f;
    if (in->forward) { wish_x += fwd_x; wish_z += fwd_z; }
    if (in->back)    { wish_x -= fwd_x; wish_z -= fwd_z; }
    if (in->right)   { wish_x += rgt_x; wish_z += rgt_z; }
    if (in->left)    { wish_x -= rgt_x; wish_z -= rgt_z; }
    float len = hypotf(wish_x, wish_z);
    if (len > 0.01f) { wish_x /= len; wish_z /= len; }


    CaveWaterSample water={0};
    float wl0=0;
    tr->in_water=false;
    if (!spirit) {
        float probe_y=feet+.4f;
        water=qlcg_water_at_xyz(reg,tr->x,probe_y,tr->z);
        wl0=water.level;tr->in_water=probe_y<wl0;
    }
    bool gliding = wings!=INV_SLOT_COUNT && !tr->on_ground && !tr->in_water &&
                   !tr->flying && tr->vy <= 0.0f && in->jump && !crouching;
    if (gliding && len <= 0.01f) {
        wish_x = fwd_x;
        wish_z = fwd_z;
    }

    /* ---- 目标速度 */
    float speed;
    if (tr->flying) {
        speed = in->sprint ? FLY_SPRINT_SPEED : FLY_SPEED;
    } else if (tr->in_water) {
        speed = SWIM_SPEED;
    } else if (in->sprint) {
        speed = SPRINT_SPEED;
    } else {
        speed = WALK_SPEED;
    }
    if (crouching && !tr->flying && !tr->in_water) speed = WALK_SPEED * 0.5f;
    bool boosted=pants!=INV_SLOT_COUNT && !tr->flying && !tr->in_water;
    if (boosted) speed *= 1.6f;
    if (gliding) speed = fmaxf(speed, SPRINT_SPEED);
    if(host && !tr->flying && !tr->in_water && tr->on_ground && !gliding)
        speed*=qlcg_road_speed_at(w,reg->center_x+tr->x,reg->center_z+tr->z);
    speed *= speed_sc;
    if (host && !tr->flying) speed*=qlcg_doll_leg_speed(&host->combat);
    float brush = tr->flying ? 1.0f
                             : qlcg_region_brush_speed(reg,tr->x,feet,tr->z,body_h,HALF_WIDTH);
    speed = overloaded ? 0 : speed*brush;

    /* ---- 加速度插值 */
    float accel = (tr->flying || tr->on_ground || tr->in_water) ? 14.0f : 4.0f;
    float k = qlcg_minf(1.0f, accel * dt);
    if (!overloaded) {
        tr->vx += (wish_x * speed + water.flow_x - tr->vx) * k;
        tr->vz += (wish_z * speed + water.flow_z - tr->vz) * k;
    }

    /* ---- 竖直 */
    if (tr->flying) {
        float dir = (in->jump ? 1.0f : 0.0f) - (in->crouch ? 1.0f : 0.0f);
        float target = dir * FLY_VERTICAL_SPEED * (in->sprint ? 2.0f : 1.0f) * speed_sc;
        tr->vy += (target - tr->vy) * qlcg_minf(1.0f, 12.0f * dt);
        if (spirit && dir==0) tr->vy=0;
    } else if (tr->in_water) {
        if (vest!=INV_SLOT_COUNT) {
            wear_equipment_time(tr,wear,vest,dt);
            float target = qlcg_clampf((wl0 - body_h * 0.65f - feet) * 5.0f, -2.0f, 4.0f);
            tr->vy += (target - tr->vy) * qlcg_minf(1.0f, 12.0f * dt);
        } else {
            tr->vy -= GRAVITY * 0.25f * dt;
            tr->vy *= qlcg_maxf(0.0f, 1.0f - 3.0f * dt);
            if (tr->vy < -4.0f) tr->vy = -4.0f;
        }
        if (in->jump) tr->vy = qlcg_minf(4.0f, tr->vy + 24.0f * dt);
    } else {
        if (gliding) wear_equipment_time(tr,wear,wings,dt);
        float gravity = gliding ? GRAVITY * 0.2f : GRAVITY;
        float terminal = gliding ? 2.4f : TERMINAL_VELOCITY;
        tr->vy = fmaxf(tr->vy - gravity * dt, -terminal);
        if (in->jump && tr->on_ground) {
            float ice_top = 0.0f;
            bool launched = true;
            if (w && standing_on_ice(reg, tr->x, tr->z, feet, &ice_top)) {
                int r = qlcg_region_ice_apply_load(w, reg, tr->x, tr->z, HALF_WIDTH, feet,
                                                   ICE_LOAD_JUMP, 0.0f, true);
                if (r == 2) {
                    launched = false;      /* 蹬地击穿：取消冲量，按原重力落水 */
                    QLCG_DEV_ONLY(ice_broke_frame = true;)
                    tr->on_ground = false;
                    qlcg_ice_visual_spawn_fragments(tr, reg->center_x + tr->x, ice_top,
                                                    reg->center_z + tr->z, 5);
                }
            }
            if (launched) {
                tr->vy=JUMP_VELOCITY*(springs ? 1.45f : 1.0f);
                if (wear && springs) inventory_wear_equipped(wear,boots,INV_WEAR_POINT);
            }
        }
    }


    float step_h = qlcg_maxf(0.1f, speed_sc);            /* 自动上台阶高度 */
    float cstep  = qlcg_minf(0.45f, body_h * 0.25f);
    if (cstep < 0.05f) cstep = 0.05f;

    tr->motion.speed   = speed;
    tr->motion.accel   = accel;
    tr->motion.brush   = brush;
    tr->motion.step_h  = step_h;
    tr->motion.eye_off = eye_offset_of(tr, body_h);

    float dx = tr->vx * dt, dy = tr->vy * dt, dz = tr->vz * dt;
    if (spirit) {
        float nx=tr->x+dx, nz=tr->z+dz;
        qlcg_terrain_require_ground(reg,nx,nz);
        if (qlcg_region_chunk_at(reg,nx,nz,NULL,NULL)) { tr->x=nx; tr->z=nz; }
        float next=qlcg_clampf(feet+dy,QLCG_WORLD_MIN_Y,QLCG_WORLD_MAX_Y-body_h);
        if (next!=feet+dy) tr->vy=0;
        tr->y=next+eye_offset_of(tr,body_h);
        tr->on_ground=false;
        if (w->ice_state) qlcg_ice_visual_update(tr,reg,w,dt);
        goto environment;
    }
    float dist = qlcg_maxf(fabsf(dx), qlcg_maxf(fabsf(dy), fabsf(dz)));
    int steps = (int)ceilf(dist / cstep);
    if (steps < 1) steps = 1;
    if (steps > 512) steps = 512;
    float sx = dx / steps, sy = dy / steps, sz = dz / steps;

    bool was_grounded = tr->on_ground;
    tr->on_ground = false;
    float eye_off = eye_offset_of(tr, body_h);

    bool ice_off = false;       /* 本帧已破冰：余下分步不许再上冰 */
    for (int i = 0; i < steps; i++) {
        /* 竖直 */
        float ny = feet + sy;
        float cave_ceil;
        float ground = player_ground_at(reg,tr->x,tr->z,feet,body_h,ice_off,sy>0 ? &cave_ceil : NULL);
        if (sy>0) {
            float ceiling=fminf(cave_ceil,qlcg_region_ice_ceiling(reg,tr->x,tr->z,HALF_WIDTH,feet+body_h));
            ceiling=fminf(ceiling,qlcg_settlement_ceiling(reg,tr->x,tr->z,feet+body_h,ny+body_h,HALF_WIDTH));
            if(ny+body_h>=ceiling) { ny=fmaxf(feet,ceiling-body_h); tr->vy=0; }
        }
        if (sy<=0 && !ice_off)
            ground=fmaxf(ground,qlcg_region_landing(reg,tr->x,tr->z,feet,ny,HALF_WIDTH));
        if (sy<=0)
            ground=fmaxf(ground,qlcg_settlement_landing(reg,tr->x,tr->z,feet,ny,HALF_WIDTH));
        /* 向下跨过冰顶：先用归零前速度施加落地载荷 */
        if (sy < 0.0f && w && tr->vy < -3.0f) {
            float ice_top = 0.0f;
            float terr = qlcg_region_height_at(reg,tr->x,tr->z);
            float ice_g = qlcg_region_ice_ground(reg,tr->x,tr->z,HALF_WIDTH,feet);
            if (isfinite(ice_g) && ice_g > terr + 0.02f && ice_g >= ground - 1e-4f &&
                ny <= ice_g && feet > ice_g - 1e-4f) {
                float load = qlcg_clampf(2.0f + .8f * fabsf(tr->vy) / 9.0f, 2.0f, 5.0f);
                if (qlcg_region_ice_apply_load(w, reg, tr->x, tr->z, HALF_WIDTH, feet,
                                               load, 0.0f, true) == 2) {
                    QLCG_DEV_ONLY(ice_broke_frame = true;)
                    ice_off = true;
                    was_grounded = false;
                    qlcg_ice_visual_spawn_fragments(tr, reg->center_x + tr->x, ice_g,
                                                    reg->center_z + tr->z, 6);
                    qlcg_ice_visual_spawn_rim(tr, reg->center_x + tr->x, ice_g,
                                              reg->center_z + tr->z, 1.0f, 10);
                    ground = player_ground_at(reg,tr->x,tr->z,feet,body_h,true,NULL);
                    tr->on_ground = false;
                }
                (void)ice_top;
            }
        }
        if (sy>0 && qlcg_region_blocked(reg,tr->x,ny,tr->z,body_h,HALF_WIDTH)
            && !qlcg_region_blocked(reg,tr->x,feet,tr->z,body_h,HALF_WIDTH)) {
            tr->vy=0;
        } else if (ny!=feet && ny>=ground &&
                   qlcg_cave_motion_blocked(reg,tr->x,feet,tr->z,tr->x,ny,tr->z,body_h,HALF_WIDTH)) {
            tr->vy=0;
            if (sy<0) { tr->on_ground=true; tr->flying=false; }
        } else if (sy <= 0.0f && ny < ground) {
            bool rebound = springs && !was_grounded && !tr->in_water && !ice_off &&
                           !tr->flying && !crouching && tr->vy < -JUMP_VELOCITY * 0.6f;
            feet = ground;
            tr->vy = rebound ? fminf(-tr->vy * 0.58f, JUMP_VELOCITY * 1.45f) : 0.0f;
            tr->on_ground = !rebound;
            if (rebound) {
                sy = 0.0f;
                if (wear) inventory_wear_equipped(wear,boots,INV_WEAR_POINT);
            }
            if (tr->flying) tr->flying = false;   /* 落地自动退出飞行 */
        } else {
            feet = ny;
        }

        move_horizontal(tr,reg,in,&feet,sx,0,body_h,step_h,was_grounded,ice_off);
        move_horizontal(tr,reg,in,&feet,0,sz,body_h,step_h,was_grounded,ice_off);
    }

    /* 飞行时不要穿到地面以下 */
    {
        float g = player_ground_at(reg, tr->x, tr->z, feet, body_h, ice_off,NULL);
        if (feet < g) { feet = g; if (tr->vy < 0.0f) tr->vy = 0.0f; }
    }

    /* 世界竖直边界夹取（对齐 base Player） */
    if (feet < (float)QLCG_WORLD_MIN_Y) {
        feet = (float)QLCG_WORLD_MIN_Y;
        tr->vy = 0.0f;
    }
    if (feet > (float)QLCG_WORLD_MAX_Y - body_h) {
        feet = (float)QLCG_WORLD_MAX_Y - body_h;
        if (tr->vy > 0.0f) tr->vy = 0.0f;
    }


    /* 站走疲劳：每帧只按实际接触计一次 */
    if (w && tr->on_ground && !tr->in_water && !tr->flying) {
        float ice_top = 0.0f;
        if (standing_on_ice(reg, tr->x, tr->z, feet, &ice_top)) {
            float hspeed = hypotf(tr->vx, tr->vz);
            float load = (hspeed > 3.2f) ? ICE_LOAD_RUN
                       : ((hspeed > 0.3f) ? ICE_LOAD_WALK : ICE_LOAD_STAND);
            if (qlcg_region_ice_apply_load(w, reg, tr->x, tr->z, HALF_WIDTH, feet,
                                           load, dt, false) == 2) {
                tr->on_ground = false;
                was_grounded = false;
                QLCG_DEV_ONLY(ice_broke_frame = true;)
                qlcg_ice_visual_spawn_fragments(tr, reg->center_x + tr->x, ice_top,
                                                reg->center_z + tr->z, 6);
                qlcg_ice_visual_spawn_rim(tr, reg->center_x + tr->x, ice_top,
                                          reg->center_z + tr->z, 1.0f, 10);
            }
        }
    }

    qlcg_dev_ice_walk(tr, reg, feet, was_grounded, ice_broke_frame);
/* 分步末按新脚底重算水状态，阻尼下一步生效 */
    {
        tr->in_water=feet+.4f<qlcg_water_at_xyz(reg,tr->x,feet+.4f,tr->z).level;
    }

    /* 裂纹反馈：本帧接触单元的疲劳 */
    qlcg_ice_visual_cracks_clear(tr);
    if (w) {
        IceContact cs[16];
        int cn = qlcg_region_ice_contacts(reg, tr->x, tr->z, HALF_WIDTH, feet, cs, 16);
        for (int i = 0; i < cn; i++) {
            float dmg = qlcg_ice_cell_damage_at(w, reg, cs[i].wx, cs[i].wz);
            if (dmg > 0.04f)
                qlcg_ice_visual_crack_add(tr, cs[i].wx, cs[i].top, cs[i].wz, 0.85f, dmg);
        }
    }
    if (w) qlcg_ice_visual_update(tr, reg, w, dt);

    tr->step_offset *= expf(-14.0f * dt);
    if (fabsf(tr->step_offset) < 1e-3f) tr->step_offset = 0.0f;

    tr->plant_contacts=qlcg_region_plant_contacts(reg,tr->x,feet,tr->z,body_h,HALF_WIDTH);

    /* 写回眼高坐标 */
    eye_off = eye_offset_of(tr, body_h);
    tr->y = feet + eye_off;

    qlcg_terrain_require_ground(reg,tr->x,tr->z);
    if (boosted && len>.01f && !overloaded && hypotf(tr->vx,tr->vz)>.12f)
        wear_equipment_time(tr,wear,pants,dt);

environment:
    if (wear) {
        if (tr->equipment_beam[3]>.05f)
            wear_equipment_time(tr,wear,inventory_active_slot(gear,INV_ITEM_HEADLAMP),dt);
        if (tr->equipment_night_vision>.05f)
            wear_equipment_time(tr,wear,inventory_active_slot(gear,INV_ITEM_NIGHT_VISION_GLASSES),dt);
        if (tr->equipment_aquatic_vision>0)
            wear_equipment_time(tr,wear,inventory_active_slot(gear,INV_ITEM_AQUATIC_RING),dt);
        if (tr->frame_sky.daylight<.20f && tr->camera_cave_darkness<.9f)
            wear_equipment_time(tr,wear,inventory_active_slot(gear,INV_ITEM_STARGAZING_GLASSES),dt);
    }
    if(w && w->opt.play_mode==PLAY_MODE_SURVIVAL && !w->spirit_walk) {
        double wx=reg->center_x+tr->x,wz=reg->center_z+tr->z;
        uint64_t serial=reg->stream?reg->stream->revision:0;
        uint32_t topology=qlcg_cave_water_topology(w);
        if(tr->cave_observed_world!=w || fabs(wx-tr->cave_observed_x)+fabs(wz-tr->cave_observed_z)+
           fabsf(tr->y-tr->cave_observed_y)>=1 || tr->cave_observed_surface!=w->surface_revision ||
           tr->cave_observed_stream!=serial || tr->cave_observed_topology!=topology) {
            qlcg_cave_observe(w,reg,tr->x,tr->y,tr->z);
            tr->cave_observed_x=wx;tr->cave_observed_z=wz;tr->cave_observed_y=tr->y;
            tr->cave_observed_world=w;tr->cave_observed_surface=w->surface_revision;tr->cave_observed_stream=serial;
            tr->cave_observed_topology=topology;
        }
    }
    int cx = reg->center_cx+(int)floorf((tr->x+CHUNK_SIZE*.5f)/CHUNK_SIZE);
    int cz = reg->center_cz+(int)floorf((tr->z+CHUNK_SIZE*.5f)/CHUNK_SIZE);
    float wtemp = qlcg_region_temperature_at(reg,tr->x,tr->z);
    if (!isfinite(wtemp)) {
        int cell=w&&w->temperature?qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE):-1;
        wtemp=cell>=0&&cell<w->cell_count?w->temperature[cell]:15.0f;
    }
    float feedback_temp = qlcg_cave_ambient_temperature(reg,w,tr->x,tr->y,tr->z,wtemp,&tr->cave_weather_sheltered);
    if (clk) tr->weather_unix_ms = clk->unix_ms;
    ChunkWeather cw = qlcg_sample_chunk_weather(&tr->weather_sys, clk ? clk->unix_ms : 0.0,
                                                cx, cz, wtemp, w?w->equator_chunks:0);
    tr->cur_weather = cw.profile ? cw.profile : qlcg_get_weather_profile(0);
    tr->precip_intensity = (tr->weather_sys.forced_id >= 0)
        ? qlcg_weather_precipitation(cw.weather_id)
        : qlcg_clampf(cw.intensity, 0.0f, 1.0f);
    qlcg_dev_weather(&tr->cur_weather, &tr->precip_intensity);

    if (s->status_feedback) {
        if (tr->in_water) snprintf(tr->status_text, sizeof(tr->status_text), "%s", qlcg_t("status.wading"));
        else if (feedback_temp < -6.0f) snprintf(tr->status_text, sizeof(tr->status_text), qlcg_t("status.cold"), feedback_temp);
        else if (feedback_temp > 34.0f) snprintf(tr->status_text, sizeof(tr->status_text), qlcg_t("status.hot"), feedback_temp);
        else snprintf(tr->status_text, sizeof(tr->status_text), "%s", qlcg_t("status.fine"));
    } else {
        tr->status_text[0] = '\0';
    }

    qlcg_terrain_update_aim_probe(tr, reg, w, s, in->inspect_plants);
}
