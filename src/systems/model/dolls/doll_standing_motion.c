#include "doll_standing_motion.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

enum { TODDLER, CHILD, TEEN, ADULT, ELDER, ELEGANT_GAIT, CUTE_GAIT };
enum { BREATHE, SHIFT, LOOK, TIRED, ALERT, ELEGANT_STAND, CUTE_STAND };
enum { LEFT_PUNCH, RIGHT_PUNCH, SWEEP, COMBINATION };
enum { LEFT_KICK, RIGHT_KICK, LOW_SWEEP, KICK_COMBO };
enum {
    PROF_FORAGE_PICK, PROF_HOE_TILL, PROF_CARPENTER_SAW, PROF_MASON_CHISEL,
    PROF_TALLY_COUNT, PROF_WRITE_SCROLL, PROF_PATROL_SENTRY, PROF_SCOUT_TRACK,
    PROF_RITE_PRAY, PROF_ENVOY_SALUTE, PROF_COMMAND_RALLY, PROF_COUNCIL_PRESIDE
};

const DollLabClip doll_lab_clips[] = {
    {"act_idle_base_breathe", "待机_常规_成年_自然站立", DOLL_LAB_IDLE, BREATHE},
    {"act_walk_age_adult", "行走_年龄_4成年_常态步", DOLL_LAB_WALK, ADULT},
    {"act_daily_duty_work", "日常_勤务_通用_持具劳作", DOLL_LAB_DAILY, QLCG_DOLL_WORK},
    {"act_daily_rest_campfire", "日常_休憩_坐休_营火静休", DOLL_LAB_DAILY, QLCG_DOLL_REST},
    {"act_daily_rest_sleep", "日常_休憩_卧息_睡眠", DOLL_LAB_DAILY, QLCG_DOLL_SLEEP},
    {"act_run_age_adult", "跑步_年龄_4成年_常态跑", DOLL_LAB_RUN, ADULT},
    {"act_daily_duty_signal", "日常_勤务_指挥_挥臂示号", DOLL_LAB_DAILY, QLCG_DOLL_SIGNAL},
    {"act_daily_duty_survey", "日常_勤务_侦察_举手眺望", DOLL_LAB_DAILY, QLCG_DOLL_SURVEY},
    {"act_daily_duty_guard", "日常_勤务_值守_原地警戒", DOLL_LAB_DAILY, QLCG_DOLL_GUARD},
    {"act_daily_duty_craft", "日常_勤务_手艺_修整器具", DOLL_LAB_DAILY, QLCG_DOLL_CRAFT},
    {"act_walk_age_toddler", "行走_年龄_1幼童_蹒跚步", DOLL_LAB_WALK, TODDLER},
    {"act_walk_age_child", "行走_年龄_2儿童_轻跳步", DOLL_LAB_WALK, CHILD},
    {"act_walk_age_teen", "行走_年龄_3少年_轻快步", DOLL_LAB_WALK, TEEN},
    {"act_walk_age_elder", "行走_年龄_5老年_缓行步", DOLL_LAB_WALK, ELDER},
    {"act_run_age_toddler", "跑步_年龄_1幼童_碎步跑", DOLL_LAB_RUN, TODDLER},
    {"act_run_age_child", "跑步_年龄_2儿童_疾跑", DOLL_LAB_RUN, CHILD},
    {"act_run_age_teen", "跑步_年龄_3少年_冲刺跑", DOLL_LAB_RUN, TEEN},
    {"act_run_age_elder", "跑步_年龄_5老年_慢跑", DOLL_LAB_RUN, ELDER},
    {"act_idle_state_shift", "待机_状态_常规_换脚承重", DOLL_LAB_IDLE, SHIFT},
    {"act_idle_state_look", "待机_状态_常规_站立环顾", DOLL_LAB_IDLE, LOOK},
    {"act_idle_state_tired", "待机_状态_疲惫_垂肩喘息", DOLL_LAB_IDLE, TIRED},
    {"act_idle_state_alert", "待机_状态_戒备_蓄势警觉", DOLL_LAB_IDLE, ALERT},
    {"act_combat_punch_left", "战斗_拳法_直击_左直拳", DOLL_LAB_UNARMED, LEFT_PUNCH, true},
    {"act_combat_punch_right", "战斗_拳法_直击_右直拳", DOLL_LAB_UNARMED, RIGHT_PUNCH, true},
    {"act_combat_punch_sweep", "战斗_拳法_摆击_横摆掌", DOLL_LAB_UNARMED, SWEEP, true},
    {"act_combat_punch_combo", "战斗_拳法_连招_左右连击", DOLL_LAB_UNARMED, COMBINATION, true},
    {"act_combat_kick_left", "战斗_腿法_直踢_左低踢", DOLL_LAB_KICK, LEFT_KICK, true},
    {"act_combat_kick_right", "战斗_腿法_直踢_右低踢", DOLL_LAB_KICK, RIGHT_KICK, true},
    {"act_combat_kick_sweep", "战斗_腿法_扫击_低扫腿", DOLL_LAB_KICK, LOW_SWEEP, true},
    {"act_combat_kick_combo", "战斗_腿法_连招_连环低踢", DOLL_LAB_KICK, KICK_COMBO, true},
    {"act_idle_style_elegant", "待机_风格_优雅_仪态站立", DOLL_LAB_IDLE, ELEGANT_STAND, false, DOLL_LAB_ELEGANT},
    {"act_walk_style_elegant", "行走_风格_优雅_端步", DOLL_LAB_WALK, ELEGANT_GAIT, false, DOLL_LAB_ELEGANT},
    {"act_run_style_elegant", "跑步_风格_优雅_轻跑", DOLL_LAB_RUN, ELEGANT_GAIT, false, DOLL_LAB_ELEGANT},
    {"act_idle_style_cute", "待机_风格_可爱_轻快站立", DOLL_LAB_IDLE, CUTE_STAND, false, DOLL_LAB_CUTE},
    {"act_walk_style_cute", "行走_风格_可爱_轻摆步", DOLL_LAB_WALK, CUTE_GAIT, false, DOLL_LAB_CUTE},
    {"act_run_style_cute", "跑步_风格_可爱_小跑", DOLL_LAB_RUN, CUTE_GAIT, false, DOLL_LAB_CUTE},
    {"act_prof_gather_forage", "职业_采耕_采拾_采摘俯拾", DOLL_LAB_PROFESSION, PROF_FORAGE_PICK},
    {"act_prof_gather_hoe", "职业_采耕_农桑_翻土耕作", DOLL_LAB_PROFESSION, PROF_HOE_TILL},
    {"act_prof_craft_carpenter", "职业_工匠_木作_木工锯削", DOLL_LAB_PROFESSION, PROF_CARPENTER_SAW},
    {"act_prof_craft_mason", "职业_工匠_石作_石匠凿石", DOLL_LAB_PROFESSION, PROF_MASON_CHISEL},
    {"act_prof_civic_tally", "职业_文治_财计_清点核账", DOLL_LAB_PROFESSION, PROF_TALLY_COUNT},
    {"act_prof_civic_scribe", "职业_文治_史录_伏案录史", DOLL_LAB_PROFESSION, PROF_WRITE_SCROLL},
    {"act_prof_scout_sentry", "职业_巡侦_守卫_持戟哨守", DOLL_LAB_PROFESSION, PROF_PATROL_SENTRY},
    {"act_prof_scout_track", "职业_巡侦_斥候_俯察追踪", DOLL_LAB_PROFESSION, PROF_SCOUT_TRACK},
    {"act_prof_rite_pray", "职业_礼仪_祭祀_祭坛祝祷", DOLL_LAB_PROFESSION, PROF_RITE_PRAY},
    {"act_prof_rite_envoy", "职业_礼仪_使节_使节揖礼", DOLL_LAB_PROFESSION, PROF_ENVOY_SALUTE},
    {"act_prof_command_rally", "职业_统御_军令_点卯号令", DOLL_LAB_PROFESSION, PROF_COMMAND_RALLY},
    {"act_prof_command_council", "职业_统御_政事_议政宣令", DOLL_LAB_PROFESSION, PROF_COUNCIL_PRESIDE},
};
const int doll_lab_clip_count = sizeof(doll_lab_clips) / sizeof(doll_lab_clips[0]);

unsigned qlcg_doll_motion_find(const char *id) {
    if (!id || !*id) return 0;
    for (int i=0;i<doll_lab_clip_count;i++) if (!strcmp(doll_lab_clips[i].id,id)) return (unsigned)i+1;
    return 0;
}

bool qlcg_doll_motion_pose(unsigned motion,QlcgDollBody body,double seconds,float *palette) {
    if (!motion || motion>(unsigned)doll_lab_clip_count || !palette || !isfinite(seconds)) return false;
    const DollLabClip *clip=doll_lab_clips+motion-1;
    double cycle=seconds/doll_lab_clip_duration(clip);
    float phase=(float)(cycle-floor(cycle));
    if (clip->motion==DOLL_LAB_DAILY) {
        qlcg_doll_shaped_pose((QlcgDollAction)clip->style,phase,body,palette);
        return true;
    }
    const QlcgDollModel *model=qlcg_doll_model();
    DollLabRig rig={.heel=-.59f,.forefoot=1.03f};
    for (int i=0;i<QLCG_DOLL_BONE_COUNT;i++) for (int axis=0;axis<3;axis++)
        rig.bind[i][axis]=-model->bones[i].inverse_bind[12+axis];
    doll_lab_standing_pose(clip,phase,&rig,palette);
    return true;
}

typedef struct {
    float seconds, travel, contact, lift, heel, toe, clearance;
    float dip, rise, surge, sway, hip_roll, width, lean, twist;
    float arm_swing, arm_raise, arm_out, arm_in, elbow, elbow_swing, shoulder_yaw;
    float head_bob, knee_out;
} Gait;

static const Gait walks[] = {
    [TODDLER] = {
        .seconds=.98f, .travel=.68f, .contact=.69f, .lift=.084f, .heel=.105f, .toe=.34f,
        .dip=.044f, .rise=.048f, .surge=.004f, .sway=.044f, .hip_roll=.024f, .width=.064f,
        .lean=.100f, .twist=.052f,
        .arm_swing=.22f, .arm_raise=.48f, .arm_out=.42f, .arm_in=.06f, .elbow=.84f, .elbow_swing=.16f, .shoulder_yaw=.042f,
        .head_bob=.014f, .knee_out=.055f,
    },
    [CHILD] = {
        .seconds=.92f, .travel=1.00f, .contact=.63f, .lift=.112f, .heel=.19f, .toe=.56f,
        .dip=.061f, .rise=.065f, .surge=.006f, .sway=.030f, .hip_roll=.028f, .width=.026f,
        .lean=.048f, .twist=.100f,
        .arm_swing=.39f, .arm_raise=.06f, .arm_out=.120f, .arm_in=.035f, .elbow=.26f, .elbow_swing=.22f, .shoulder_yaw=.068f,
        .head_bob=.014f, .knee_out=.038f,
    },
    [TEEN] = {
        .seconds=1.04f, .travel=1.18f, .contact=.61f, .lift=.108f, .heel=.23f, .toe=.62f,
        .dip=.073f, .rise=.077f, .surge=.007f, .sway=.024f, .hip_roll=.030f, .width=.016f,
        .lean=.040f, .twist=.120f,
        .arm_swing=.43f, .arm_raise=.01f, .arm_out=.100f, .arm_in=.035f, .elbow=.18f, .elbow_swing=.24f, .shoulder_yaw=.074f,
        .head_bob=.012f, .knee_out=.032f,
    },
    [ADULT] = {
        .seconds=1.14f, .travel=1.22f, .contact=.625f, .lift=.100f, .heel=.255f, .toe=.66f,
        .dip=.077f, .rise=.081f, .surge=.006f, .sway=.022f, .hip_roll=.028f, .width=.013f,
        .lean=.032f, .twist=.098f,
        .arm_swing=.35f, .arm_raise=.00f, .arm_out=.092f, .arm_in=.030f, .elbow=.15f, .elbow_swing=.22f, .shoulder_yaw=.064f,
        .head_bob=.012f, .knee_out=.030f,
    },
    [ELDER] = {
        .seconds=1.38f, .travel=.84f, .contact=.70f, .lift=.060f, .heel=.13f, .toe=.38f,
        .dip=.050f, .rise=.054f, .surge=.004f, .sway=.030f, .hip_roll=.018f, .width=.046f,
        .lean=.135f, .twist=.048f,
        .arm_swing=.17f, .arm_raise=.06f, .arm_out=.125f, .arm_in=.025f, .elbow=.26f, .elbow_swing=.13f, .shoulder_yaw=.036f,
        .head_bob=.012f, .knee_out=.045f,
    },
    [ELEGANT_GAIT] = {
        .seconds=1.24f, .travel=1.08f, .contact=.64f, .lift=.092f, .heel=.195f, .toe=.54f,
        .dip=.060f, .rise=.064f, .surge=.005f, .sway=.018f, .hip_roll=.032f, .width=.010f,
        .lean=.018f, .twist=.078f,
        .arm_swing=.24f, .arm_raise=.020f, .arm_out=.095f, .arm_in=.030f, .elbow=.20f, .elbow_swing=.16f, .shoulder_yaw=.054f,
        .head_bob=.008f, .knee_out=.022f,
    },
    [CUTE_GAIT] = {
        .seconds=.98f, .travel=.92f, .contact=.62f, .lift=.116f, .heel=.165f, .toe=.46f,
        .dip=.052f, .rise=.056f, .surge=.006f, .sway=.034f, .hip_roll=.044f, .width=.007f,
        .lean=.036f, .twist=.108f,
        .arm_swing=.28f, .arm_raise=.05f, .arm_out=.102f, .arm_in=.035f, .elbow=.32f, .elbow_swing=.18f, .shoulder_yaw=.062f,
        .head_bob=.018f, .knee_out=.022f,
    },
};

static const Gait runs[] = {
    [TODDLER] = {
        .seconds=.80f, .travel=1.12f, .contact=.52f, .lift=.148f, .heel=.09f, .toe=.46f, .clearance=0,
        .dip=.104f, .rise=.078f, .surge=.008f, .sway=.052f, .hip_roll=.028f, .width=.064f,
        .lean=.145f, .twist=.068f,
        .arm_swing=.36f, .arm_raise=.50f, .arm_out=.42f, .arm_in=.07f, .elbow=.96f, .elbow_swing=.22f, .shoulder_yaw=.060f,
        .head_bob=.018f, .knee_out=.055f,
    },
    [CHILD] = {
        .seconds=.66f, .travel=1.84f, .contact=.40f, .lift=.225f, .heel=.15f, .toe=.75f, .clearance=.060f,
        .dip=.118f, .rise=.086f, .surge=.010f, .sway=.028f, .hip_roll=.036f, .width=.026f,
        .lean=.135f, .twist=.138f,
        .arm_swing=.66f, .arm_raise=.12f, .arm_out=.125f, .arm_in=.07f, .elbow=1.08f, .elbow_swing=.30f, .shoulder_yaw=.105f,
        .head_bob=.016f, .knee_out=.036f,
    },
    [TEEN] = {
        .seconds=.70f, .travel=2.10f, .contact=.385f, .lift=.235f, .heel=.19f, .toe=.84f, .clearance=.062f,
        .dip=.126f, .rise=.090f, .surge=.012f, .sway=.022f, .hip_roll=.038f, .width=.018f,
        .lean=.155f, .twist=.155f,
        .arm_swing=.70f, .arm_raise=.02f, .arm_out=.120f, .arm_in=.08f, .elbow=1.18f, .elbow_swing=.32f, .shoulder_yaw=.115f,
        .head_bob=.014f, .knee_out=.032f,
    },
    [ADULT] = {
        .seconds=.75f, .travel=2.08f, .contact=.39f, .lift=.215f, .heel=.17f, .toe=.81f, .clearance=.054f,
        .dip=.124f, .rise=.086f, .surge=.012f, .sway=.020f, .hip_roll=.036f, .width=.014f,
        .lean=.165f, .twist=.142f,
        .arm_swing=.64f, .arm_raise=.02f, .arm_out=.112f, .arm_in=.07f, .elbow=1.28f, .elbow_swing=.28f, .shoulder_yaw=.105f,
        .head_bob=.014f, .knee_out=.030f,
    },
    [ELDER] = {
        .seconds=.96f, .travel=1.38f, .contact=.46f, .lift=.132f, .heel=.105f, .toe=.53f, .clearance=.024f,
        .dip=.090f, .rise=.062f, .surge=.006f, .sway=.030f, .hip_roll=.022f, .width=.048f,
        .lean=.21f, .twist=.074f,
        .arm_swing=.38f, .arm_raise=.14f, .arm_out=.130f, .arm_in=.04f, .elbow=.90f, .elbow_swing=.18f, .shoulder_yaw=.060f,
        .head_bob=.014f, .knee_out=.045f,
    },
    [ELEGANT_GAIT] = {
        .seconds=.82f, .travel=1.80f, .contact=.415f, .lift=.186f, .heel=.15f, .toe=.70f, .clearance=.046f,
        .dip=.106f, .rise=.076f, .surge=.009f, .sway=.016f, .hip_roll=.036f, .width=.010f,
        .lean=.125f, .twist=.105f,
        .arm_swing=.46f, .arm_raise=.03f, .arm_out=.105f, .arm_in=.06f, .elbow=1.08f, .elbow_swing=.24f, .shoulder_yaw=.086f,
        .head_bob=.010f, .knee_out=.022f,
    },
    [CUTE_GAIT] = {
        .seconds=.70f, .travel=1.50f, .contact=.41f, .lift=.190f, .heel=.125f, .toe=.61f, .clearance=.048f,
        .dip=.098f, .rise=.072f, .surge=.009f, .sway=.028f, .hip_roll=.046f, .width=.008f,
        .lean=.135f, .twist=.108f,
        .arm_swing=.46f, .arm_raise=.14f, .arm_out=.100f, .arm_in=.07f, .elbow=1.22f, .elbow_swing=.24f, .shoulder_yaw=.090f,
        .head_bob=.020f, .knee_out=.022f,
    },
};

static const float idle_seconds[] = {4.8f, 6.0f, 7.2f, 3.1f, 2.8f, 5.6f, 4.2f};
static const float attack_seconds[] = {.86f, .96f, 1.19f, 1.42f};
static const float kick_seconds[] = {.86f, .94f, 1.08f, 1.46f};
static const float profession_seconds[] = {4.2f, 2.4f, 1.8f, 2.0f, 4.6f, 4.4f, 5.2f, 4.8f, 5.6f, 4.4f, 4.0f, 5.4f};

const char *doll_lab_motion_group(DollLabMotion motion) {
    static const char *groups[] = {NULL, "idle", "walk", "run", "combat", "combat", "prof"};
    return groups[motion];
}

float doll_lab_clip_duration(const DollLabClip *clip) {
    switch (clip->motion) {
    case DOLL_LAB_IDLE: return idle_seconds[clip->style];
    case DOLL_LAB_WALK: return walks[clip->style].seconds;
    case DOLL_LAB_RUN: return runs[clip->style].seconds;
    case DOLL_LAB_UNARMED: return attack_seconds[clip->style];
    case DOLL_LAB_KICK: return kick_seconds[clip->style];
    case DOLL_LAB_PROFESSION: return profession_seconds[clip->style];
    default: return qlcg_doll_action_duration((QlcgDollAction)clip->style);
    }
}

enum { ROOT, HIPS, SPINE, CHEST, NECK, HEAD, HAIR, LEFT_SHOULDER, LEFT_ARM, LEFT_ELBOW, LEFT_HAND,
       RIGHT_SHOULDER, RIGHT_ARM, RIGHT_ELBOW, RIGHT_HAND, LEFT_THIGH, LEFT_KNEE, LEFT_FOOT, LEFT_TOE,
       RIGHT_THIGH, RIGHT_KNEE, RIGHT_FOOT, RIGHT_TOE };
static const struct { int shoulder, thigh; float sign; } sides[] = {
    {LEFT_SHOULDER, LEFT_THIGH, 1}, {RIGHT_SHOULDER, RIGHT_THIGH, -1},
};

typedef struct { float inset, swing_width, hip_roll, head_roll, toe_inset; } GaitStyle;
static const GaitStyle gait_styles[] = {
    [DOLL_LAB_STANDARD] = {.35f,.009f,0,0,0},
    [DOLL_LAB_ELEGANT] = {.49f,.013f,0,0,.011f},
    [DOLL_LAB_CUTE] = {.67f,.029f,.028f,.016f,.035f},
};

typedef struct { float x, y, z; } Vec;
typedef struct { float pitch, yaw, roll; } Turn;
typedef struct { Vec place; float pitch, yaw, toe, swing, unplanted, swivel; } Foot;
typedef struct { Turn upper, lower, wrist; Vec goal; } Arm;
typedef struct {
    Vec hips, pole[2];
    Turn trunk[HAIR + 1], shoulder[2];
    Foot feet[2];
    Arm arms[2];
} Pose;

static Vec vec(const float *p) { return (Vec){p[0], p[1], p[2]}; }
static Vec add(Vec a, Vec b) { return (Vec){a.x+b.x, a.y+b.y, a.z+b.z}; }
static Vec mul(Vec v, float s) { return (Vec){v.x*s, v.y*s, v.z*s}; }
static Vec sub(Vec a, Vec b) { return add(a, mul(b, -1)); }
static float dot(Vec a, Vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static Vec cross(Vec a, Vec b) {
    return (Vec){a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
static Vec unit(Vec v) { return mul(v, 1/sqrtf(dot(v, v))); }
static void put(float *v, Vec p) { v[0]=p.x; v[1]=p.y; v[2]=p.z; }

static Vec rotate(const float *m, Vec p) {
    return add(add(mul(vec(m),p.x), mul(vec(m+4),p.y)), mul(vec(m+8),p.z));
}

static void rotation(Turn a, float *m) {
    float cx=cosf(a.pitch), sx=sinf(a.pitch), cy=cosf(a.yaw), sy=sinf(a.yaw);
    float cz=cosf(a.roll), sz=sinf(a.roll);
    qlcg_mat4_identity(m);
    put(m,   (Vec){cy*cz+sy*sx*sz, cx*sz, -sy*cz+cy*sx*sz});
    put(m+4, (Vec){-cy*sz+sy*sx*cz, cx*cz, sy*sz+cy*sx*cz});
    put(m+8, (Vec){sy*cx, -sx, cy*cx});
}

static void limb_axes(Vec down, float *m) {
    Vec y=unit(mul(down,-1)), x=unit(sub((Vec){1,0,0},mul(y,y.x)));
    qlcg_mat4_identity(m);
    put(m,x); put(m+4,y); put(m+8,cross(x,y));
}

static void limb_matrix(const float *axes, Vec rest, Vec origin, float *m) {
    float bind_axes[16];
    limb_axes(rest,bind_axes);
    memcpy(m,axes,16*sizeof(float));
    for (int i=0;i<3;i++)
        put(m+4*i,rotate(axes,(Vec){bind_axes[i],bind_axes[4+i],bind_axes[8+i]}));
    put(m+12,origin);
}

static void bend(Vec start, Vec *end, Vec pole, float upper, float lower, Vec *joint) {
    Vec delta=sub(*end,start);
    Vec axis=unit(delta);
    Vec normal=unit(sub(pole,mul(axis,dot(axis,pole))));
    float length=qlcg_clampf(sqrtf(dot(delta,delta)), fabsf(upper-lower)+.001f,upper+lower-.001f);
    float along=(length*length+upper*upper-lower*lower)/(2*length);
    float lift=sqrtf(fmaxf(0,upper*upper-along*along));
    *end=add(start,mul(axis,length));
    *joint=add(add(start,mul(axis,along)),mul(normal,lift));
}

static float ease(float a, float b, float value) {
    float t=qlcg_clampf((value-a)/(b-a),0,1);
    return t*t*(3-2*t);
}

static float window(float phase, float enter, float peak, float leave, float end) {
    return ease(enter,peak,phase)*(1-ease(leave,end,phase));
}

static float square(float x) { return x*x; }

static float walk_swing(float t) {
    float cubic=ease(0,1,t);
    float quintic=t*t*t*(t*(6*t-15)+10);
    return cubic+.6f*(quintic-cubic);
}

static float soft_min(float a, float b, float range) {
    float blend=fmaxf(0,range-fabsf(a-b))/range;
    return fminf(a,b)-.25f*range*blend*blend;
}

static float inset_foot(const Vec *bind, int i, float inset) {
    float dx = bind[sides[i].thigh+2].x-bind[ROOT].x;
    float base = fminf(fabsf(dx), .116f) * sides[i].sign;
    return inset * base;
}

static float apose_leg_excess(const Vec *bind, int i) {
    float dx = bind[sides[i].thigh+2].x-bind[ROOT].x;
    return fabsf(dx) > .116f ? dx - sides[i].sign * .116f : 0;
}

static float wrap01(float value) { return value - floorf(value); }

static const Gait *gait_config(const DollLabClip *clip) {
    return clip->motion==DOLL_LAB_RUN ? &runs[clip->style] : &walks[clip->style];
}

static void gait_pose(Pose *p, const DollLabClip *clip, float phase, float length, const Vec *bind) {
    bool running=clip->motion==DOLL_LAB_RUN;
    bool upright=running && clip->series==DOLL_LAB_ELEGANT;
    const Gait *g=gait_config(clip);
    const GaitStyle *style=&gait_styles[clip->series];
    float angle=phase*QLCG_TAU;
    float lift;
    if (running) {
        /* 落地缓冲至蹬伸腾空起伏 */
        float rise_phase=g->clearance>0 ? 1.50f : 1.58f;
        lift=.5f-.5f*cosf(2.0f*angle-rise_phase);
    } else {
        /* 双支撑谷底至单撑最高拱 */
        lift=.5f-.5f*cosf(2.0f*angle-.12f);
        lift+=.40f*lift*(1.0f-lift);
    }
    float sway_phase=angle-(running?.20f:.16f);
    float stance=sinf(sway_phase)+.08f*sinf(3.0f*sway_phase);
    float twist_hip=cosf(angle-.10f);
    float twist_spine=cosf(angle-.26f);
    float twist_chest=cosf(angle-.42f);
    float surge=g->surge*cosf(2.0f*angle-(running?2.55f:2.15f));
    float forward=running?(upright?.012f:.070f):0;
    float straighten=upright?.072f:0;
    float travel=g->travel;

    p->hips=(Vec){g->sway*stance, -g->dip+g->rise*lift, (running?.036f:.012f)+surge};
    p->hips=mul(p->hips,length);

    /* 支撑侧骨盆侧倾与脊胸代偿 */
    float pelvic_roll=(g->hip_roll+style->hip_roll)*stance;
    float pelvic_bounce=.012f*cosf(2.0f*angle-(running?1.65f:1.10f));
    p->trunk[HIPS]=(Turn){g->lean*.24f+pelvic_bounce,-g->twist*.68f*twist_hip,pelvic_roll};
    p->trunk[SPINE]=(Turn){g->lean*.42f+forward*.65f-straighten*.38f-.45f*pelvic_bounce,
                           g->twist*.88f*twist_spine,-pelvic_roll*.58f};
    p->trunk[CHEST]=(Turn){g->lean*.32f+forward*.35f-straighten*.58f-.30f*pelvic_bounce,
                           g->twist*.76f*twist_chest,-pelvic_roll*.44f};
    p->trunk[NECK]=(Turn){-g->lean*.40f-forward*.60f,-g->twist*.44f*twist_chest,-.012f*stance};
    p->trunk[HEAD]=(Turn){-g->lean*.26f-forward*.28f-straighten*.68f+g->head_bob*sinf(2.0f*angle-.65f),
                          -g->twist*.50f*twist_chest,-.014f*stance+style->head_roll*twist_hip};

    for (int i=0;i<2;i++) {
        float side=sides[i].sign, step=wrap01(phase+.5f*i);
        Foot *foot=&p->feet[i];
        foot->yaw=side*(.068f+g->width-style->toe_inset);
        foot->place.x=side*g->width*.42f;
        foot->place.z=travel*(g->contact*.50f-step);
        if (step<g->contact) {
            float load=step/g->contact;
            float strike=-g->heel*(1-ease(0,running?.30f:.34f,load));
            float push=g->toe*ease(running?.42f:.50f,1,load);
            foot->pitch=strike+push;
            foot->toe=-.86f*push;
        } else {
            float t=(step-g->contact)/(1.0f-g->contact);
            float arc=square(sinf(QLCG_PI*t));
            foot->unplanted=window(t,.14f,.50f,.73f,.99f);
            foot->swivel=-side*(running?.075f:.045f)*arc;
            /* 离地趾先卸力前摆再勾脚 */
            float trail=1-ease(.08f,running?.75f:.68f,t);
            float lift_toes=.30f*g->heel*window(t,.33f,.60f,.72f,.99f);
            foot->pitch=g->toe*trail-g->heel*ease(.48f,.96f,t)-lift_toes;
            foot->toe=-.86f*g->toe*(1-ease(.015f,.33f,t));
            if (running) {
                foot->place.z+=travel*ease(0,1,t);
                float lift_arc=arc*(.96f-.18f*t*t);
                float flight_pad=g->clearance>0 ? g->clearance*(window(t,0,.23f,.77f,1)-arc) : 0;
                foot->place.x+=side*style->swing_width*arc;
                foot->place.y=g->lift*lift_arc*(1.0f+.24f*(.5f-t))+flight_pad;
            } else {
                foot->place.z+=travel*walk_swing(t);
                float lift_arc=arc*(.91f-.38f*t*t);
                foot->place.x+=side*style->swing_width*arc;
                foot->place.y=g->lift*lift_arc*(1.0f+.36f*(.5f-t));
                foot->swing=window(t,0,.22f,.72f,1);
            }
        }
        foot->place=mul(foot->place,length);
        foot->place.x-=inset_foot(bind,i,style->inset);

        /* 肩驱摆臂伴肘腕滞后随动 */
        float arm_fwd=-side*cosf(angle-(running?.24f:.28f));
        float arm_shape=arm_fwd+.12f*arm_fwd*arm_fwd;
        float fwd_amount=fmaxf(0,arm_shape);
        float elbow_wave=.5f+.5f*(-side*cosf(angle-(running?.66f:.72f)));
        float wrist_lag=-side*cosf(angle-(running?.86f:.95f));
        p->shoulder[i]=(Turn){-.028f*arm_shape+straighten*.65f,-side*g->shoulder_yaw*arm_shape,
                              side*(-.022f*stance-.018f*arm_shape)};
        p->arms[i].upper=(Turn){-g->arm_swing*arm_shape-g->arm_raise,
                                side*(-.04f-g->arm_in*fwd_amount),
                                side*(g->arm_out-.012f*fwd_amount)};
        p->arms[i].lower=(Turn){-g->elbow-g->elbow_swing*elbow_wave,
                                0,
                                side*(-.012f*fwd_amount - (running ? .012f : .010f))};
        if (running) {
            float yaw_base = clip->style==TODDLER ? -.82f : clip->style==ELEGANT_GAIT ? -.84f : clip->style==CUTE_GAIT ? -.88f : -.88f;
            float roll_base = clip->style==CUTE_GAIT ? -.07f : clip->style==TODDLER ? -.08f : -.05f;
            float roll_wave = (clip->style==ELEGANT_GAIT || clip->style==CUTE_GAIT) ? .035f : .025f;
            p->arms[i].wrist=(Turn){.01f+.030f*wrist_lag, (yaw_base+.04f*arm_shape)*side, (roll_base+roll_wave*wrist_lag)*side};
        } else {
            float yaw_base = clip->style==TODDLER ? -.78f : clip->style==ELDER ? -.82f : clip->style==CUTE_GAIT ? -.96f : clip->style==ELEGANT_GAIT ? -.94f : -.92f;
            float yaw_wave = clip->style==ELEGANT_GAIT ? .06f : .04f;
            float roll_base = clip->style==CUTE_GAIT ? -.06f : clip->style==ELEGANT_GAIT ? -.06f : -.05f;
            float roll_wave = clip->style==ELEGANT_GAIT ? .045f : clip->style==CUTE_GAIT ? .035f : .030f;
            float pitch_lag = clip->style==ELEGANT_GAIT ? .040f : clip->style==CUTE_GAIT ? -.035f : .035f;
            p->arms[i].wrist=(Turn){-.02f+pitch_lag*wrist_lag, (yaw_base+yaw_wave*arm_shape)*side, (roll_base+roll_wave*wrist_lag)*side};
        }
    }
}

static void stand_pose(Pose *p, int style, float phase, float length, const Vec *bind) {
    float angle=QLCG_TAU*phase;
    float breath=sinf(angle), turn=0, weight=.009f*breath, shift=0;
    float bend_forward=.018f, width=.020f, dip=.0018f, elbow=.13f;
    if (style==SHIFT) {
        shift=tanhf(1.65f*breath);
        weight=.145f*shift;
        width=.040f; dip=.003f;
    } else if (style==LOOK) {
        turn=.75f*(window(phase,.06f,.21f,.33f,.51f)-.88f*window(phase,.50f,.66f,.78f,.96f));
        weight=.035f*turn+.010f; width=.030f;
    } else if (style==TIRED) {
        bend_forward=.25f+.032f*breath; dip=.034f; elbow=.36f; width=.044f;
    } else if (style==ALERT) {
        bend_forward=.078f; dip=.048f; width=.067f; elbow=.44f;
        turn=.135f*sinf(2*angle); weight=.028f+.014f*breath;
    }
    float breath_lift=style==TIRED?.004f:.0009f;
    p->hips=mul((Vec){weight,-dip+breath_lift*breath,-bend_forward*.13f},length);
    p->trunk[HIPS]=(Turn){bend_forward*.38f,-turn*.08f,weight*1.12f};
    p->trunk[SPINE]=(Turn){bend_forward*.37f,turn*.11f,-weight*.63f};
    p->trunk[CHEST]=(Turn){bend_forward*.32f-.023f*breath,turn*.24f,-weight*.52f};
    p->trunk[NECK]=(Turn){-bend_forward*.30f+.015f*breath,turn*.14f,0};
    p->trunk[HEAD]=(Turn){bend_forward*(style==TIRED?.64f:-.27f),turn*.63f,-weight*.35f};
    for (int i=0;i<2;i++) {
        float side=sides[i].sign;
        p->feet[i]=(Foot){{side*width*length,0,side*(style==ALERT?.105f:.022f)*length},0,side*.115f,0};
        if (style==BREATHE) {
            p->feet[i].place.x-=inset_foot(bind,i,.35f);
            p->feet[i].yaw=side*(i==0?.16f:.10f);
        }
        float unload=fmaxf(0,-side*shift);
        p->feet[i].pitch=.24f*unload*unload;
        p->feet[i].toe=-.86f*p->feet[i].pitch;
        p->shoulder[i].roll=side*(.016f+.022f*breath);
        p->arms[i].upper=(Turn){.02f-bend_forward*.52f+side*.020f*breath,-.05f*side,side*(.072f+width*.65f)};
        p->arms[i].lower=(Turn){-elbow-.025f*breath,0,side*(style==TIRED?-.09f:-.030f)};
        if (style==ALERT) p->arms[i].wrist=(Turn){-.06f,-.95f*side,-.07f*side};
        else if (style==TIRED) p->arms[i].wrist=(Turn){.04f+.03f*breath,-.82f*side,(-.08f-.02f*breath)*side};
        else {
            float sway_pitch = style==LOOK ? .035f*turn*side : style==SHIFT ? .18f*weight*side : 0;
            p->arms[i].wrist=(Turn){-.01f+.02f*breath+sway_pitch,(-.92f+.03f*breath)*side,(-.05f-.02f*breath)*side};
        }
    }
}

static void styled_stand(Pose *p, DollLabSeries series, float phase, float length, const Vec *bind) {
    bool cute=series==DOLL_LAB_CUTE;
    float breath=sinf(phase*QLCG_TAU);
    float gesture=cute ? window(phase,.13f,.34f,.48f,.78f) : window(phase,.16f,.41f,.56f,.84f);
    float glance=cute ? window(phase,.11f,.31f,.50f,.81f) : window(phase,.34f,.51f,.67f,.93f);
    float weight=cute?-.031f:-.018f;
    float turn=(cute?.10f:.065f)+(cute?.040f:.026f)*breath+gesture*.045f;
    p->hips=mul((Vec){weight+.007f*breath+gesture*(cute?.026f:.018f),
                       -.004f+.001f*breath-gesture*(cute?.006f:.002f),cute?-.022f:-.008f},length);
    p->trunk[HIPS]=(Turn){.009f,-turn*.4f,-(cute?.047f:.022f)+gesture*.022f};
    p->trunk[SPINE]=(Turn){-.016f,turn*.2f,(cute?-.018f:-.010f)+gesture*.012f};
    p->trunk[CHEST]=(Turn){-.014f*breath-.023f*gesture,turn*.52f,-.015f};
    p->trunk[NECK]=(Turn){.016f,turn*.3f+(cute?-.027f:.066f)*glance,cute?-.034f-.042f*glance:0};
    p->trunk[HEAD]=(Turn){cute?.038f+.016f*breath-.060f*glance:.025f*gesture,
                         turn*.28f+(cute?-.082f:.126f)*glance,
                         cute?-.062f+.013f*breath-.131f*glance:.006f+.019f*glance};
    for (int i=0;i<2;i++) {
        float side=sides[i].sign;
        float hand=gesture*(i?(cute?.26f:.19f):1);
        float x=side*(cute?.009f:.014f)*length-inset_foot(bind,i,gait_styles[series].inset);
        p->feet[i]=(Foot){{x,0,side*(cute?.112f:.057f)*length},0,side*(cute?.063f:.088f),0};
        p->shoulder[i].roll=side*(.010f+.012f*breath+hand*.05f);
        p->arms[i].upper=(Turn){(cute?-.27f+.11f*i:-.17f+.16f*i)-hand*(cute?.31f:.22f),
                               -.04f*side,((i?.165f:.145f)+hand*.033f)*side};
        p->arms[i].lower=(Turn){(cute?-.88f+.35f*i:-.73f+.57f*i)-hand*(cute?.36f:.29f),
                               hand*side*.12f,((cute?-.26f:-.14f)-hand*.14f)*side};
        if (cute) {
            p->arms[i].wrist=(Turn){.02f*breath+hand*.10f, (-.56f-.06f*hand)*side, (-.08f-.14f*hand)*side};
        } else {
            p->arms[i].wrist=(Turn){.025f*breath-.06f*hand, (-.68f+.56f*hand)*side, (-.07f-.07f*hand)*side};
        }
    }
}

static void attack_pose(Pose *p, int style, float phase, float length) {
    int side_index=style==RIGHT_PUNCH || style==SWEEP;
    float time=phase;
    if (style==COMBINATION) {
        side_index=phase>=.46f;
        time=side_index?(phase-.46f)/.54f:phase/.46f;
    }
    float side=sides[side_index].sign;
    float wind=window(time,.025f,.20f,.24f,.42f);
    float extend=style==SWEEP ? window(time,.25f,.47f,.52f,.81f) : window(time,.22f,.40f,.43f,.75f);
    if (style==COMBINATION) {
        wind=.69f*window(time,.02f,.19f,.21f,.37f);
        extend=.93f*window(time,.16f,.42f,.46f,.80f);
    }
    float follow=window(time,.38f,.54f,.57f,.84f);
    float twist=side*(.30f*wind-(style==SWEEP?.68f:.43f)*extend-.10f*follow);
    p->hips=mul((Vec){side*(.047f*wind-.043f*extend),-.048f-.044f*wind-.035f*follow,.021f-.065f*wind+.118f*extend},length);
    p->trunk[HIPS]=(Turn){.078f+.09f*extend,twist*.55f,side*(.07f*wind-.05f*extend)};
    p->trunk[SPINE]=(Turn){.058f+.12f*extend,twist*.42f,side*.06f*extend};
    p->trunk[CHEST]=(Turn){-.03f,twist*.47f,side*.055f*extend};
    p->trunk[NECK]=(Turn){-.025f-.07f*extend,-twist*.53f,0};
    p->trunk[HEAD]=(Turn){.032f,-twist*.58f,0};
    for (int i=0;i<2;i++) {
        float hand=sides[i].sign;
        p->feet[i]=(Foot){{hand*.075f*length,0,hand*.157f*length},0,hand*.20f,0};
        if (i==side_index) {
            p->feet[i].pitch=(style==SWEEP?.17f:.085f)*extend;
            p->feet[i].toe=-.86f*p->feet[i].pitch;
            p->feet[i].swivel=twist*.30f;
        }
        p->arms[i].goal=(Vec){-hand*.02f,-.30f,.56f};
        if (i!=side_index) {
            p->shoulder[i].yaw=-twist*.15f;
            p->arms[i].goal.x+=hand*(.06f*extend+(style==SWEEP?.10f*extend:0));
            p->arms[i].goal.z+=.05f*extend;
            p->arms[i].wrist=(Turn){-.06f,-.74f*hand,-.06f*hand};
            continue;
        }
        p->shoulder[i]=(Turn){-.08f*extend, twist*.36f, hand*(.16f*extend-.06f*wind)};
        p->arms[i].goal.x+=hand*(.28f*wind-(style==SWEEP?.44f:.22f)*extend);
        p->arms[i].goal.y+=.16f*extend-.10f*wind;
        p->arms[i].goal.z+=.48f*extend-.34f*wind-.11f*follow;
        if (style==SWEEP) p->arms[i].wrist=(Turn){-.18f*extend,(-.45f-.52f*extend)*hand,.10f*hand*extend};
        else p->arms[i].wrist=(Turn){-.06f*extend,(-.68f-.82f*extend)*hand,-.05f*hand*extend};
    }
}

static void kick_pose(Pose *p, int style, float phase, float length) {
    for (int i=0;i<2;i++) {
        float side=sides[i].sign;
        p->feet[i]=(Foot){{side*.075f*length,0,side*.157f*length},0,side*.20f,0};
        p->arms[i].goal=(Vec){-side*.17f,-.32f,.53f};
        p->arms[i].wrist=(Turn){-.05f,-1.08f*side,-.05f*side};
    }
    p->hips=mul((Vec){0,-.048f,.021f},length);

    if (style==LOW_SWEEP) {
        float drop=window(phase,.04f,.24f,.66f,.94f);
        float wind=window(phase,.04f,.20f,.24f,.40f);
        float sweep=window(phase,.22f,.42f,.58f,.84f);
        float arc_angle=-1.10f+1.85f*ease(.22f,.72f,phase);
        float sweep_r=.72f*length;

        p->hips=mul((Vec){.115f*drop, -.048f-.160f*drop, .021f+.080f*drop},length);
        p->trunk[HIPS]=(Turn){.14f*drop, -.26f*wind+.62f*sweep, -.08f*drop};
        p->trunk[SPINE]=(Turn){.16f*drop, .16f*wind-.32f*sweep, -.06f*drop};
        p->trunk[CHEST]=(Turn){.08f*drop, .10f*wind-.24f*sweep, -.04f*drop};
        p->trunk[NECK]=(Turn){-.14f*drop, 0, .06f*drop};
        p->trunk[HEAD]=(Turn){-.12f*drop, -.20f*sweep, .06f*drop};

        /* 左腿深蹲支撑右腿低扫前摆 */
        p->feet[0].swivel=.24f*drop;
        p->feet[0].pitch=.095f*sweep;
        p->feet[0].toe=-.86f*p->feet[0].pitch;
        float sx=-.075f*length+sweep_r*sinf(arc_angle);
        float sz=-.157f*length+.78f*length*cosf(arc_angle);
        float lift=sweep*length*(.10f+.04f*(1.0f-sinf(QLCG_PI*ease(.22f,.72f,phase))));
        p->feet[1].place.x+=(-.34f*wind*length)+(sx-(-.075f*length))*sweep;
        p->feet[1].place.y+=.09f*wind*length+lift;
        p->feet[1].place.z+=(-.12f*wind*length)+(sz-(-.157f*length))*sweep;
        p->feet[1].pitch=.16f*wind+.18f*sweep;
        p->feet[1].unplanted=window(phase,.04f,.23f,.73f,.91f);
        p->feet[1].yaw=-.20f-.35f*wind+.55f*sweep;
        p->pole[1]=(Vec){-.55f*(wind+sweep), .38f*(wind+sweep), 0};

        p->arms[0].goal=(Vec){-.17f+.14f*drop, -.32f-.16f*drop, .53f-.10f*drop};
        p->arms[1].goal=(Vec){.17f-.24f*sweep, -.32f-.10f*drop, .53f-.18f*sweep};
        return;
    }

    int kick_idx=style==RIGHT_KICK;
    float time=phase, power=1.0f;
    if (style==KICK_COMBO) {
        kick_idx=phase>=.44f;
        time=kick_idx ? (phase-.44f)/.56f : phase/.44f;
        power=kick_idx ? 1.12f : .94f;
    }
    int sup_idx=1-kick_idx;
    float k_side=sides[kick_idx].sign;
    float weight=window(time,.02f,.19f,.68f,.94f);
    float chamber=window(time,.07f,.26f,.62f,.89f);
    float snap=window(time,.23f,.42f,.47f,.72f);

    /* 重心稳落支撑腿后低位抽踢 */
    float sup_shift=kick_idx ? .115f : -.105f;
    float z_shift=kick_idx ? .075f : -.085f;
    p->hips=mul((Vec){sup_shift*weight, -.048f-.010f*weight, .021f+z_shift*weight},length);

    float twist=-k_side*(.12f*chamber+.38f*power*snap);
    p->trunk[HIPS]=(Turn){.05f*weight-.04f*snap, twist, k_side*.11f*chamber};
    p->trunk[SPINE]=(Turn){.04f*weight, -twist*.62f, k_side*.09f*chamber};
    p->trunk[CHEST]=(Turn){-.02f*snap, -twist*.46f, k_side*.06f*chamber};
    p->trunk[NECK]=(Turn){-.03f*weight, twist*.40f, -k_side*.05f*chamber};
    p->trunk[HEAD]=(Turn){.02f*weight, twist*.45f, -k_side*.06f*chamber};

    p->feet[sup_idx].swivel=sides[sup_idx].sign*(.10f*weight+.12f*snap);
    p->feet[sup_idx].pitch=.095f*snap;
    p->feet[sup_idx].toe=-.86f*p->feet[sup_idx].pitch;
    float reach_z=kick_idx ? .62f : .56f;
    p->feet[kick_idx].place.x+=k_side*(.16f*chamber-.34f*power*snap)*length;
    p->feet[kick_idx].place.y+=(.27f*chamber+.10f*power*snap)*length;
    p->feet[kick_idx].place.z+=((kick_idx?.30f:.06f)*chamber+reach_z*power*snap)*length;
    p->feet[kick_idx].pitch=.13f*chamber+.32f*power*snap;
    p->feet[kick_idx].unplanted=chamber;
    p->feet[kick_idx].yaw=k_side*(.20f-.52f*power*snap);
    p->pole[kick_idx]=(Vec){k_side*.55f*chamber, .26f*chamber, 0};

    p->shoulder[kick_idx].yaw=-k_side*.12f*snap;
    p->arms[kick_idx].goal.x+=k_side*(.14f*chamber+.06f*snap);
    p->arms[kick_idx].goal.y-=.14f*snap;
    p->arms[kick_idx].goal.z-=.18f*snap;
    p->arms[sup_idx].goal.z+=.08f*chamber;
}

static void joint_matrix(float world[][16], int bone, int parent, Vec offset, Turn angles) {
    float local[16];
    rotation(angles,local);
    put(local+12,offset);
    qlcg_mat4_mul(world[parent],local,world[bone]);
}

static Vec foot_position(Foot foot, Vec ankle, Vec toe, const DollLabRig *rig, float *axes) {
    float flat[16];
    rotation((Turn){0,foot.yaw,0},flat);
    rotation((Turn){foot.pitch,foot.yaw+foot.swivel,0},axes);
    float pivot_depth=rig->heel+(rig->forefoot-rig->heel)*ease(-.05f,.07f,foot.pitch);
    Vec pivot={0,-ankle.y,(toe.z-ankle.z)*pivot_depth};
    Vec roll=sub(rotate(flat,pivot),rotate(axes,pivot));
    return add(add(ankle,foot.place),mul(roll,1-foot.unplanted));
}

static void place_arm(float world[][16], const Vec *bind, int i, const Pose *pose, bool attack) {
    int shoulder=sides[i].shoulder, bone=shoulder+1;
    float upper[16], lower[16], wrist[16], local[16];
    Vec start=add(vec(world[shoulder]+12),rotate(world[shoulder],sub(bind[bone],bind[shoulder])));
    Vec rest_upper=sub(bind[bone+1],bind[bone]), rest_lower=sub(bind[bone+2],bind[bone+1]);
    float upper_length=sqrtf(dot(rest_upper,rest_upper)), lower_length=sqrtf(dot(rest_lower,rest_lower));
    const Arm *arm=&pose->arms[i];
    Vec elbow, hand;
    if (attack) {
        hand=add(start,mul(arm->goal,upper_length+lower_length));
        float lift=qlcg_clampf((arm->goal.y+.32f)/.35f,0,1);
        Vec pole={sides[i].sign*(.72f+.14f*lift),-.61f+.32f*lift,-.11f-.10f*lift};
        bend(start,&hand,pole,upper_length,lower_length,&elbow);
        limb_axes(sub(elbow,start),upper);
        limb_axes(sub(hand,elbow),lower);
    } else {
        rotation(arm->upper,local);
        qlcg_mat4_mul(world[shoulder],local,upper);
        elbow=add(start,mul(vec(upper+4),-upper_length));
        rotation(arm->lower,local);
        qlcg_mat4_mul(upper,local,lower);
        hand=add(elbow,mul(vec(lower+4),-lower_length));
    }
    rotation(arm->wrist,local);
    qlcg_mat4_mul(lower,local,wrist);
    limb_matrix(upper,rest_upper,start,world[bone]);
    limb_matrix(lower,rest_lower,elbow,world[bone+1]);
    limb_matrix(wrist,rest_lower,hand,world[bone+2]);
}

static void prof_stance(Pose *p, float length, float width, float stagger, float dip,
                        float lean, float turn, float weight, float head_pitch, float head_yaw, float head_roll) {
    p->hips=mul((Vec){weight, -dip, stagger*.16f}, length);
    p->trunk[HIPS]=(Turn){lean*.34f, -turn*.12f, -weight*1.05f};
    p->trunk[SPINE]=(Turn){lean*.38f, turn*.18f, weight*.58f};
    p->trunk[CHEST]=(Turn){lean*.28f, turn*.32f, weight*.42f};
    p->trunk[NECK]=(Turn){-lean*.34f+head_pitch*.30f, turn*.18f+head_yaw*.32f, head_roll*.28f};
    p->trunk[HEAD]=(Turn){-lean*.22f+head_pitch*.70f, turn*.24f+head_yaw*.68f, -weight*.30f+head_roll*.72f};
    for (int i=0;i<2;i++) {
        float side=sides[i].sign;
        p->feet[i]=(Foot){{side*width*length, 0, side*stagger*length}, 0, side*(.12f+.4f*width), 0};
        p->shoulder[i].roll=side*.02f;
    }
}

static void profession_pose(Pose *p, int style, float phase, float length, const Vec *bind) {
    float angle=QLCG_TAU*phase;
    float breath=sinf(angle);
    if (style==PROF_FORAGE_PICK) {
        float stoop=window(phase,.08f,.24f,.70f,.88f);
        float pick_r=window(phase,.20f,.33f,.40f,.54f);
        float pick_l=window(phase,.46f,.59f,.66f,.80f);
        float scan=window(phase,.82f,.90f,.93f,.99f);
        prof_stance(p,length,.040f,.08f,.004f+.082f*stoop,.04f+.44f*stoop+.02f*breath,
                    -.18f*pick_r+.18f*pick_l+.26f*scan,.012f*breath,.28f*stoop-.12f*scan,.42f*scan,0);
        p->arms[0].upper=(Turn){-.18f-.56f*stoop-.48f*pick_l,.06f,.12f-.08f*stoop};
        p->arms[0].lower=(Turn){-.32f-.54f*stoop+.22f*pick_l,0,-.18f*stoop};
        p->arms[0].wrist=(Turn){-.20f*pick_l,-.62f*stoop-.50f*pick_l,-.08f*stoop};
        p->arms[1].upper=(Turn){-.18f-.52f*stoop-.54f*pick_r,-.06f,-.12f+.08f*stoop};
        p->arms[1].lower=(Turn){-.34f-.48f*stoop+.24f*pick_r,0,.18f*stoop};
        p->arms[1].wrist=(Turn){-.26f*pick_r,.78f*stoop+.62f*pick_r,.10f*stoop};
        return;
    }
    if (style==PROF_HOE_TILL) {
        float raise=window(phase,.05f,.28f,.34f,.46f);
        float strike=window(phase,.34f,.48f,.56f,.72f);
        float pull=window(phase,.62f,.74f,.82f,.95f);
        float lean=.22f-.16f*raise+.30f*strike+.08f*pull;
        prof_stance(p,length,.055f,.14f,.035f+.065f*strike,lean,-.22f+.14f*raise-.24f*strike+.12f*pull,
                    -.018f*strike,.18f+.14f*strike-.18f*raise,0,0);
        p->arms[0].upper=(Turn){-.62f-.48f*raise+.10f*strike,.12f,-.06f};
        p->arms[0].lower=(Turn){-.82f+.22f*strike,0,-.22f};
        p->arms[0].wrist=(Turn){-.14f,-.82f,-.08f};
        p->arms[1].upper=(Turn){-.48f-.58f*raise+.14f*strike,-.12f,.10f};
        p->arms[1].lower=(Turn){-.96f+.28f*strike,0,.20f};
        p->arms[1].wrist=(Turn){-.18f,.85f,.08f};
        return;
    }
    if (style==PROF_CARPENTER_SAW) {
        float stroke=sinf(2.0f*angle);
        prof_stance(p,length,.052f,.13f,.038f+.012f*stroke,.28f+.05f*stroke,.14f-.12f*stroke,
                    .010f*stroke,.24f,-.08f*stroke,0);
        p->arms[0].upper=(Turn){-.64f,.08f,-.06f};
        p->arms[0].lower=(Turn){-.88f,0,-.36f};
        p->arms[0].wrist=(Turn){-.12f,-2.15f,-.04f};
        p->arms[1].upper=(Turn){-.44f-.38f*stroke,-.08f,.06f};
        p->arms[1].lower=(Turn){-.92f+.38f*stroke,0,.14f};
        p->arms[1].wrist=(Turn){-.18f*stroke,.58f,-.06f};
        return;
    }
    if (style==PROF_MASON_CHISEL) {
        float raise=window(phase,.06f,.22f,.27f,.38f)+.78f*window(phase,.54f,.66f,.70f,.80f);
        float tap=window(phase,.30f,.40f,.44f,.54f)+.82f*window(phase,.74f,.82f,.86f,.96f);
        prof_stance(p,length,.058f,.09f,.051f+.024f*tap,.26f+.07f*tap,.08f-.14f*tap,
                    -.012f*tap,.28f+.08f*tap,0,0);
        p->arms[0].upper=(Turn){-.54f,.08f,-.04f};
        p->arms[0].lower=(Turn){-1.02f,0,-.34f};
        p->arms[0].wrist=(Turn){.10f,-.72f,-.10f};
        p->arms[1].upper=(Turn){-.48f-.78f*raise+.28f*tap,-.10f,-.10f*raise};
        p->arms[1].lower=(Turn){-1.18f+.46f*tap,0,.26f};
        p->arms[1].wrist=(Turn){-.24f*tap,.68f,.06f};
        return;
    }
    if (style==PROF_TALLY_COUNT) {
        float pt1=window(phase,.12f,.20f,.26f,.34f);
        float pt2=window(phase,.36f,.44f,.50f,.58f);
        float lookup=window(phase,.60f,.70f,.82f,.94f);
        prof_stance(p,length,.028f,.02f,.003f+.001f*breath,.03f+.05f*(pt1+pt2)-.04f*lookup,
                    .08f*lookup,.008f*breath,.20f*(1.0f-lookup)-.12f*lookup,.24f*lookup,0);
        p->arms[0].upper=(Turn){-.50f,.06f,.00f};
        p->arms[0].lower=(Turn){-1.26f,0,-.44f};
        p->arms[0].wrist=(Turn){.08f,.76f,-.10f};
        p->arms[1].upper=(Turn){-.54f-.16f*(pt1+pt2),-.08f,-.02f};
        p->arms[1].lower=(Turn){-1.24f+.16f*pt1-.08f*pt2,0,.46f};
        p->arms[1].wrist=(Turn){-.22f*(pt1+pt2)-.10f,.42f,.06f};
        return;
    }
    if (style==PROF_WRITE_SCROLL) {
        float sweep=.5f-.5f*cosf(2.0f*angle);
        float ponder=window(phase,.46f,.56f,.64f,.76f);
        prof_stance(p,length,.030f,.02f,.004f,.12f-.08f*ponder,.06f-.10f*sweep,
                    .006f*breath,.30f*(1.0f-ponder)-.08f*ponder,.18f*ponder,0);
        p->arms[0].upper=(Turn){-.56f,.06f,-.04f};
        p->arms[0].lower=(Turn){-1.24f,0,-.46f};
        p->arms[0].wrist=(Turn){.10f,.76f,-.08f};
        p->arms[1].upper=(Turn){-.62f+.08f*ponder,-.14f+.22f*sweep,.04f};
        p->arms[1].lower=(Turn){-1.22f+.12f*ponder,0,.44f-.10f*sweep};
        p->arms[1].wrist=(Turn){-.28f-.08f*sinf(4.0f*angle),.68f,-.04f};
        return;
    }
    if (style==PROF_PATROL_SENTRY) {
        float scan=.66f*(window(phase,.08f,.24f,.36f,.52f)-.95f*window(phase,.52f,.68f,.80f,.96f));
        prof_stance(p,length,.048f,-.09f,.004f+.001f*breath,.02f,.24f*scan,
                    .012f*scan,-.04f,.68f*scan,0);
        p->feet[0].place.x-=inset_foot(bind,0,.20f);
        p->feet[1].place.x-=inset_foot(bind,1,.20f);
        p->arms[0].upper=(Turn){.10f,-.04f,.075f};
        p->arms[0].lower=(Turn){-.24f,0,-.04f};
        p->arms[0].wrist=(Turn){-.02f,-.90f,-.05f};
        p->arms[1].upper=(Turn){-.48f,-.08f,-.12f};
        p->arms[1].lower=(Turn){-1.12f,0,.08f};
        p->arms[1].wrist=(Turn){-.05f,.62f,.06f};
        return;
    }
    if (style==PROF_SCOUT_TRACK) {
        float crouch=window(phase,.06f,.22f,.42f,.56f);
        float gaze=window(phase,.58f,.72f,.84f,.97f);
        prof_stance(p,length,.046f,.10f,.004f+.175f*crouch,.04f+.36f*crouch-.04f*gaze,
                    .22f*crouch-.20f*gaze,.020f*crouch,.30f*crouch-.12f*gaze,.34f*gaze,0);
        p->arms[0].upper=(Turn){.28f*crouch-.08f,-.04f,.09f};
        p->arms[0].lower=(Turn){-.24f-.24f*crouch,0,-.04f};
        p->arms[0].wrist=(Turn){0,-.90f,-.05f};
        p->arms[1].upper=(Turn){-.20f-.76f*crouch-1.12f*gaze,-.14f-.16f*gaze,-.12f+.18f*gaze};
        p->arms[1].lower=(Turn){-.32f-.22f*crouch-1.36f*gaze,0,.64f*gaze};
        p->arms[1].wrist=(Turn){.16f*gaze-.08f*crouch,.95f*crouch+1.18f*gaze,.24f*gaze+.12f*crouch};
        p->shoulder[1]=(Turn){-.06f*gaze,-.10f*gaze,-.22f*gaze};
        return;
    }
    if (style==PROF_RITE_PRAY) {
        float clasp=window(phase,.06f,.22f,.44f,.60f);
        float bless=window(phase,.56f,.70f,.82f,.96f);
        prof_stance(p,length,.022f,0,.003f+.001f*breath,.14f*clasp-.03f*bless,0,
                    0,.18f*clasp-.12f*bless,0,0);
        p->feet[0].place.x-=inset_foot(bind,0,.35f);
        p->feet[1].place.x-=inset_foot(bind,1,.35f);
        for (int i=0;i<2;i++) {
            float side=sides[i].sign;
            p->arms[i].upper=(Turn){-.68f*clasp-.82f*bless,-.04f*side,side*(.09f+.38f*bless)};
            p->arms[i].lower=(Turn){-1.34f*clasp-.42f*bless,0,side*(-.46f*clasp+.12f*bless)};
            p->arms[i].wrist=(Turn){-.06f*clasp+.10f*bless,side*(-.68f+.16f*clasp+.22f*bless),side*(-.08f*clasp+.16f*bless)};
        }
        return;
    }
    if (style==PROF_ENVOY_SALUTE) {
        float fold=window(phase,.06f,.22f,.74f,.92f);
        float bow=window(phase,.24f,.40f,.58f,.74f);
        prof_stance(p,length,.022f,0,.003f+.008f*bow,.36f*bow,0,0,.14f*bow,0,0);
        p->feet[0].place.x-=inset_foot(bind,0,.30f);
        p->feet[1].place.x-=inset_foot(bind,1,.30f);
        for (int i=0;i<2;i++) {
            float side=sides[i].sign;
            p->arms[i].upper=(Turn){-.62f*fold-.20f*bow,-.04f*side,side*(.08f-.04f*fold)};
            p->arms[i].lower=(Turn){-1.18f*fold,0,side*(-.58f*fold)};
        }
        p->arms[0].wrist=(Turn){-.10f*fold,-.68f*fold,-.10f*fold};
        p->arms[1].wrist=(Turn){-.10f*fold,.78f*fold,.10f*fold};
        return;
    }
    if (style==PROF_COMMAND_RALLY) {
        float rally=window(phase,.12f,.28f,.48f,.68f);
        float check=window(phase,.62f,.74f,.82f,.94f);
        prof_stance(p,length,.046f,-.06f,.004f,-.02f,.18f*rally-.28f*check,
                    -.015f*rally,-.06f*rally,.36f*check-.18f*rally,0);
        p->arms[0].upper=(Turn){.16f,-.04f,.24f};
        p->arms[0].lower=(Turn){-.96f,0,-.38f};
        p->arms[0].wrist=(Turn){-.04f,-.62f,-.06f};
        p->arms[1].upper=(Turn){-.24f-1.22f*rally,-.10f,-.12f-.10f*rally};
        p->arms[1].lower=(Turn){-.92f+.64f*rally,0,.18f*(1.0f-rally)};
        p->arms[1].wrist=(Turn){-.08f*rally,.92f*rally,.04f*rally};
        return;
    }
    /* PROF_COUNCIL_PRESIDE */
    float present=window(phase,.10f,.26f,.52f,.70f);
    float listen=window(phase,.66f,.76f,.86f,.96f);
    prof_stance(p,length,.030f,0,.003f+.001f*breath,.01f,.12f*present-.18f*listen,
                .006f*breath,.04f*listen,.34f*listen-.14f*present,0);
    p->arms[0].upper=(Turn){-.26f,.04f,.08f};
    p->arms[0].lower=(Turn){-1.02f,0,-.36f};
    p->arms[0].wrist=(Turn){-.04f,-.62f,-.06f};
    p->arms[1].upper=(Turn){-.32f-.62f*present,-.08f,-.06f-.16f*present};
    p->arms[1].lower=(Turn){-1.08f+.48f*present,0,.30f*(1.0f-present)};
    p->arms[1].wrist=(Turn){-.06f*present,-.72f*present,.06f*present};
}

void doll_lab_standing_pose(const DollLabClip *clip, float phase, const DollLabRig *rig, float *palette) {
    const QlcgDollBone *bones=qlcg_doll_model()->bones;
    Vec bind[QLCG_DOLL_BONE_COUNT];
    for (int i=0;i<QLCG_DOLL_BONE_COUNT;i++) bind[i]=vec(rig->bind[i]);
    float length=bind[LEFT_THIGH].y-bind[LEFT_FOOT].y;
    Pose p={0};
    phase=clip->once?qlcg_clampf(phase,0,1):phase-floorf(phase);
    bool attack=clip->motion==DOLL_LAB_UNARMED;
    bool kick=clip->motion==DOLL_LAB_KICK;
    bool running=clip->motion==DOLL_LAB_RUN, walking=clip->motion==DOLL_LAB_WALK;
    float knee_out=(running || walking) ? gait_config(clip)->knee_out : .11f;
    if (attack) attack_pose(&p,clip->style,phase,length);
    else if (kick) kick_pose(&p,clip->style,phase,length);
    else if (clip->motion==DOLL_LAB_PROFESSION) profession_pose(&p,clip->style,phase,length,bind);
    else if (clip->motion==DOLL_LAB_IDLE && clip->series!=DOLL_LAB_STANDARD) styled_stand(&p,clip->series,phase,length,bind);
    else if (clip->motion==DOLL_LAB_IDLE) stand_pose(&p,clip->style,phase,length,bind);
    else gait_pose(&p,clip,phase,length,bind);

    float world[QLCG_DOLL_BONE_COUNT][16], upper[2], lower[2], vertical_reach[2];
    Vec ankles[2], hips=add(bind[HIPS],p.hips);
    bool airborne=running && runs[clip->style].clearance>0;
    float reach_limit=airborne?.995f:.9985f;
    float reach_blend=(running?.018f:walking?.008f:.003f)*length;
    float height_cap[2], bind_slack[2];
    float swing_lift=.10f*length;
    qlcg_mat4_identity(world[ROOT]);
    put(world[ROOT]+12,bind[ROOT]);
    rotation(p.trunk[HIPS],world[HIPS]);
    for (int i=0;i<2;i++) {
        int thigh=sides[i].thigh;
        Vec femur=sub(bind[thigh+1],bind[thigh]), shin=sub(bind[thigh+2],bind[thigh+1]);
        upper[i]=sqrtf(dot(femur,femur));
        lower[i]=sqrtf(dot(shin,shin));
        bind_slack[i]=upper[i]+lower[i]+femur.y+shin.y;
        p.feet[i].place.x-=apose_leg_excess(bind,i);
        ankles[i]=foot_position(p.feet[i],bind[thigh+2],bind[thigh+3],rig,world[thigh+2]);
        Vec socket=rotate(world[HIPS],sub(bind[thigh],bind[HIPS]));
        Vec offset=sub(add(hips,socket),ankles[i]);
        float reach=square((upper[i]+lower[i])*reach_limit)-offset.x*offset.x-offset.z*offset.z;
        vertical_reach[i]=sqrtf(fmaxf(0,reach));
        height_cap[i]=ankles[i].y-socket.y+vertical_reach[i]+swing_lift*p.feet[i].swing;
    }
    /* 收脚后按两段腿骨的总长确定站高。 */
    hips.y+=fminf(bind_slack[0],bind_slack[1]);
    hips.y=soft_min(hips.y,fminf(height_cap[0],height_cap[1]),reach_blend);
    put(world[HIPS]+12,hips);
    for (int i=SPINE;i<=HAIR;i++)
        joint_matrix(world,i,bones[i].parent,sub(bind[i],bind[bones[i].parent]),p.trunk[i]);
    for (int i=0;i<2;i++) {
        int shoulder=sides[i].shoulder, thigh=sides[i].thigh;
        joint_matrix(world,shoulder,CHEST,sub(bind[shoulder],bind[CHEST]),p.shoulder[i]);
        place_arm(world,bind,i,&p,attack || kick);
        Vec hip=add(hips,rotate(world[HIPS],sub(bind[thigh],bind[HIPS])));
        if (p.feet[i].swing>0) {
            float lowest=hip.y-vertical_reach[i];
            ankles[i].y=-soft_min(-ankles[i].y,-lowest,fminf(.020f,swing_lift*p.feet[i].swing));
        }
        Vec knee, pole={sides[i].sign*knee_out+p.pole[i].x, p.pole[i].y, 1.0f+p.pole[i].z};
        float axis[16];
        bend(hip,&ankles[i],pole,upper[i],lower[i],&knee);
        limb_axes(sub(knee,hip),axis);
        limb_matrix(axis,sub(bind[thigh+1],bind[thigh]),hip,world[thigh]);
        limb_axes(sub(ankles[i],knee),axis);
        limb_matrix(axis,sub(bind[thigh+2],bind[thigh+1]),knee,world[thigh+1]);
        put(world[thigh+2]+12,ankles[i]);
        joint_matrix(world,thigh+3,thigh+2,sub(bind[thigh+3],bind[thigh+2]),(Turn){p.feet[i].toe,0,0});
    }
    for (int i=0;i<QLCG_DOLL_BONE_COUNT;i++) {
        float *out=palette+16*i;
        memcpy(out,world[i],16*sizeof(float));
        put(out+12,sub(vec(world[i]+12),rotate(world[i],bind[i])));
    }
}
