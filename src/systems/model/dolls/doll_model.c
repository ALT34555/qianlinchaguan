#include "doll_model.h"
#include "core/math_util.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "doll_model_data.inc"

static void interpolate(const float *a, const float *b, float t, float q[4]) {
    float dot = 0, sign = 1, x = 1 - t, y = t;
    for (int i = 0; i < 4; i++) dot += a[i] * b[i];
    if (dot < 0) { dot = -dot; sign = -1; }
    if (dot < 0.9995f) {
        float theta = acosf(fminf(dot, 1)), den = sinf(theta);
        x = sinf((1-t)*theta) / den;
        y = sinf(t*theta) / den;
    }
    float len = 0;
    for (int i = 0; i < 4; i++) { q[i] = a[i]*x + b[i]*y*sign; len += q[i]*q[i]; }
    len = sqrtf(len);
    for (int i = 0; i < 4; i++) q[i] /= len;
}

static void compose(const float p[3], const float q[4], float m[16]) {
    float x=q[0], y=q[1], z=q[2], w=q[3];
    qlcg_mat4_identity(m);
    m[0]=1-2*(y*y+z*z); m[1]=2*(x*y+z*w); m[2]=2*(x*z-y*w);
    m[4]=2*(x*y-z*w); m[5]=1-2*(x*x+z*z); m[6]=2*(y*z+x*w);
    m[8]=2*(x*z+y*w); m[9]=2*(y*z-x*w); m[10]=1-2*(x*x+y*y);
    m[12]=p[0]; m[13]=p[1]; m[14]=p[2];
}

const QlcgDollModel *qlcg_doll_model(void) { return &doll_model; }

float qlcg_doll_body_height(QlcgDollBody body) {
    return doll_model.height*body.scale*(body.stride==QLCG_DOLL_STRIDE_CRAWL?.64f:1);
}

float qlcg_doll_action_duration(QlcgDollAction action) {
    static const float gesture_durations[]={3.6f,5.2f,6.4f,1.8f};
    if (action>=QLCG_DOLL_SIGNAL && action<QLCG_DOLL_ACTION_COUNT) return gesture_durations[action-QLCG_DOLL_SIGNAL];
    return (unsigned)action<QLCG_DOLL_BAKED_ACTION_COUNT ? doll_durations[action] : doll_durations[0];
}

const float (*qlcg_doll_action_bounds(QlcgDollAction action))[3] {
    static const float gesture_bounds[2][3]={{-.95f,-.08f,-.48f},{.95f,2.25f,.95f}};
    if (action < 0 || action >= QLCG_DOLL_ACTION_COUNT) action = QLCG_DOLL_IDLE;
    return action>=QLCG_DOLL_SIGNAL ? gesture_bounds : doll_action_bounds[action];
}

const float (*qlcg_doll_stride_bounds(QlcgDollStride stride))[3] {
    static const float crawl[2][3]={{-.4f,-.08f,-.6f},{.4f,1.04f,.95f}};
    static const float toddle[2][3]={{-.55f,-.08f,-.36f},{.55f,1.8f,.52f}};
    if (stride==QLCG_DOLL_STRIDE_CRAWL) return crawl;
    return stride==QLCG_DOLL_STRIDE_TODDLE?toddle:qlcg_doll_action_bounds(QLCG_DOLL_IDLE);
}

static float pose_frame(float phase) {
    if (!isfinite(phase)) phase = 0;
    phase -= floorf(phase);
    if (phase >= 1) phase = 0;
    return phase * QLCG_DOLL_FRAME_COUNT;
}

typedef struct { float hips,thigh,shin; } ChairPose;
enum { BONE_ROOT,BONE_HIPS,BONE_SPINE,BONE_CHEST,BONE_NECK,BONE_HEAD,BONE_HAIR,
       BONE_LEFT_SHOULDER,BONE_LEFT_ARM,BONE_LEFT_ELBOW,BONE_LEFT_HAND,
       BONE_RIGHT_SHOULDER,BONE_RIGHT_ARM,BONE_RIGHT_ELBOW,BONE_RIGHT_HAND,
       BONE_LEFT_THIGH,BONE_LEFT_KNEE,BONE_LEFT_FOOT,BONE_LEFT_TOE,
       BONE_RIGHT_THIGH,BONE_RIGHT_KNEE,BONE_RIGHT_FOOT,BONE_RIGHT_TOE };

typedef struct { float sway,bob,amount; bool crawl; } YoungMotion;

static void young_bone(const YoungMotion *motion,int bone,float p[3],float q[4]) {
    memcpy(p,doll_bones[bone].position,sizeof(doll_bones[bone].position));
    bool right=(bone>=BONE_RIGHT_SHOULDER && bone<=BONE_RIGHT_HAND) || bone>=BONE_RIGHT_THIGH;
    float side=right?-1:1,swing=side*motion->sway,f=motion->amount;
    float pitch=0,roll=0;
    if (motion->crawl) {
        switch (bone) {
        case BONE_HIPS: pitch=1.36f;roll=motion->sway*.1f;p[0]=motion->sway*.022f;break;
        case BONE_SPINE: pitch=-.18f;roll=-motion->sway*.08f;break;
        case BONE_CHEST: pitch=-.08f;break;
        case BONE_NECK: pitch=-.15f;break;
        case BONE_HEAD: pitch=-.90f+.025f*motion->bob;break;
        case BONE_LEFT_ARM: case BONE_RIGHT_ARM: pitch=-1.14f-.42f*swing;roll=.12f*side;break;
        case BONE_LEFT_ELBOW: case BONE_RIGHT_ELBOW: pitch=-.14f-.42f*fmaxf(0,swing);break;
        case BONE_LEFT_HAND: case BONE_RIGHT_HAND: pitch=.85f+.18f*swing;break;
        case BONE_LEFT_THIGH: case BONE_RIGHT_THIGH: pitch=-1.45f+.36f*swing;roll=.10f*side;break;
        case BONE_LEFT_KNEE: case BONE_RIGHT_KNEE: pitch=1.79f-.36f*swing;break;
        case BONE_LEFT_FOOT: case BONE_RIGHT_FOOT: pitch=.88f;break;
        default: break;
        }
    } else {
        switch (bone) {
        case BONE_HIPS: pitch=.13f*f;roll=-.09f*motion->sway;p[0]=motion->sway*.03f;break;
        case BONE_SPINE: roll=.07f*motion->sway;break;
        case BONE_HEAD: pitch=-.1f*f;roll=-.04f*motion->sway;break;
        case BONE_LEFT_ARM: case BONE_RIGHT_ARM: pitch=-.66f*f+.21f*swing;roll=.55f*f*side;break;
        case BONE_LEFT_ELBOW: case BONE_RIGHT_ELBOW: pitch=-1.30f*f-.12f*side*motion->bob*f;break;
        case BONE_LEFT_THIGH: case BONE_RIGHT_THIGH: pitch=-.11f*f-.36f*swing;roll=.15f*f*side;break;
        case BONE_LEFT_KNEE: case BONE_RIGHT_KNEE: pitch=.22f*f+.48f*fmaxf(0,swing);break;
        case BONE_LEFT_FOOT: case BONE_RIGHT_FOOT: pitch=-.18f*f+.14f*fmaxf(0,-swing);break;
        default: break;
        }
    }
    float sx=sinf(pitch*.5f),cx=cosf(pitch*.5f),sz=sinf(roll*.5f),cz=cosf(roll*.5f);
    q[0]=sx*cz;q[1]=sx*sz;q[2]=cx*sz;q[3]=cx*cz;
}

static float young_floor(float world[QLCG_DOLL_BONE_COUNT][16],float legs,bool crawl) {
    if (crawl) {
        float knees=fminf(world[BONE_LEFT_KNEE][13],world[BONE_RIGHT_KNEE][13])-.075f*legs;
        float hands=fminf(world[BONE_LEFT_HAND][13],world[BONE_RIGHT_HAND][13])-.038f;
        float toes=fminf(world[BONE_LEFT_TOE][13],world[BONE_RIGHT_TOE][13]);
        return fminf(fminf(knees,hands),toes);
    }
    const float *left=world[BONE_LEFT_FOOT],*right=world[BONE_RIGHT_FOOT];
    float heels=fminf(left[13]-.06f*left[5]*legs-.065f*left[9],
                      right[13]-.06f*right[5]*legs-.065f*right[9]);
    return fminf(heels,fminf(world[BONE_LEFT_TOE][13],world[BONE_RIGHT_TOE][13]));
}

static ChairPose chair_pose(float seat_height) {
    float hips=seat_height+.09f,down=hips-.04f-.06f,forward=.38f;
    const float upper=.41f,lower=.39f;
    float knee=acosf(qlcg_clampf((forward*forward+down*down-upper*upper-lower*lower)/(2*upper*lower),-1,1));
    float thigh=-atan2f(forward,down)-atan2f(lower*sinf(knee),upper+lower*cosf(knee));
    return (ChairPose){hips,thigh,knee};
}

static void chair_bone(const ChairPose *chair,int bone,float p[3],float q[4]) {
    float angle=0;
    if(bone==BONE_ROOT) p[0]=p[1]=p[2]=0;
    else if(bone==BONE_HIPS) p[1]=chair->hips;
    else if(bone==BONE_SPINE) angle=.08f;
    else if(bone==BONE_LEFT_THIGH||bone==BONE_RIGHT_THIGH) angle=chair->thigh;
    else if(bone==BONE_LEFT_THIGH+1||bone==BONE_RIGHT_THIGH+1) angle=chair->shin;
    else if(bone==BONE_LEFT_THIGH+2||bone==BONE_RIGHT_THIGH+2) angle=-chair->thigh-chair->shin;
    else return;
    q[0]=sinf(angle*.5f);q[1]=q[2]=0;q[3]=cosf(angle*.5f);
}

typedef struct {
    float foot[3], knee[3], pitch, yaw, roll;
    bool foot_on_seat;
} SeatLeg;

typedef struct {
    float hips[3], pitch, roll;
    SeatLeg legs[2];
    float hands[2][3];
    unsigned hands_on_floor;
} SeatStyle;

typedef struct {
    const SeatStyle *style;
    float height, sign, legs, arms;
} SeatedMotion;

static const QlcgDollSeatInfo seat_info[QLCG_SIT_COUNT] = {
    [QLCG_SIT_CHAIR_1]={"pose_sit_chair_1_upright","坐姿_椅坐_1_端坐",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CHAIR_2]={"pose_sit_chair_2_wide","坐姿_椅坐_2_岔腿",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CHAIR_3]={"pose_sit_chair_3_cross_l","坐姿_椅坐_3_左倾翘腿",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CHAIR_4]={"pose_sit_chair_4_cross_r","坐姿_椅坐_4_右倾翘腿",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CHAIR_5]={"pose_sit_chair_5_perch_l","坐姿_椅坐_5_单足搭椅",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CHAIR_6]={"pose_sit_chair_6_squat","坐姿_椅坐_6_蹲坐椅面",QLCG_SEAT_CHAIR},
    [QLCG_SIT_CROSS_1]={"pose_ground_cross_1_normal","坐姿_盘腿_1_常盘",QLCG_SEAT_GROUND},
    [QLCG_SIT_CROSS_2]={"pose_ground_cross_2_lotus","坐姿_盘腿_2_合掌禅坐",QLCG_SEAT_GROUND},
    [QLCG_SIT_CROSS_3]={"pose_ground_cross_3_loose","坐姿_盘腿_3_舒足",QLCG_SEAT_GROUND},
    [QLCG_SIT_KNEEL_1]={"pose_ground_kneel_1_formal","坐姿_跪坐_1_正襟危坐",QLCG_SEAT_GROUND},
    [QLCG_SIT_KNEEL_2]={"pose_ground_kneel_2_lean_l","坐姿_跪坐_2_向左斜倚",QLCG_SEAT_GROUND},
    [QLCG_SIT_KNEEL_3]={"pose_ground_kneel_3_lean_r","坐姿_跪坐_3_向右斜倚",QLCG_SEAT_GROUND},
    [QLCG_SIT_CASUAL_1]={"pose_ground_casual_1_stretch","坐姿_随意_1_双腿伸直",QLCG_SEAT_GROUND},
    [QLCG_SIT_CASUAL_2]={"pose_ground_casual_2_tuck_l","坐姿_随意_2_屈左伸右",QLCG_SEAT_GROUND},
    [QLCG_SIT_CASUAL_3]={"pose_ground_casual_3_tuck_r","坐姿_随意_3_屈右伸左",QLCG_SEAT_GROUND},
};

static const SeatStyle seat_styles[QLCG_SIT_COUNT] = {
    [QLCG_SIT_CHAIR_1]={
        .hips={0,.095f,-.035f}, .pitch=.10f,
        .legs={{{.13f,.062f,.39f},{.14f,.54f,.45f},0,.11f},
               {{-.13f,.062f,.39f},{-.14f,.54f,.45f},0,-.085f}},
        .hands={{.16f,.19f,.27f},{-.16f,.19f,.27f}},
    },
    [QLCG_SIT_CHAIR_2]={
        .hips={0,.095f,-.035f}, .pitch=.17f,
        .legs={{{.33f,.062f,.38f},{.40f,.54f,.45f},0,.40f},
               {{-.33f,.062f,.38f},{-.40f,.54f,.45f},0,-.40f}},
        .hands={{.27f,.17f,.26f},{-.27f,.17f,.26f}},
    },
    [QLCG_SIT_CHAIR_3]={
        .hips={.026f,.10f,-.035f}, .pitch=.08f, .roll=-.28f,
        .legs={{{-.27f,.31f,.48f},{-.095f,.75f,.39f},.25f,-.23f},
               {{-.115f,.062f,.40f},{-.15f,.54f,.45f},0,-.08f}},
        .hands={{.26f,.16f,.10f},{-.045f,.25f,.28f}},
    },
    [QLCG_SIT_CHAIR_5]={
        .hips={0,.10f,-.075f}, .pitch=.15f, .roll=-.08f,
        .legs={{{.12f,.062f,.055f},{.22f,1.02f,.47f},.07f,.12f,0,true},
               {{-.12f,.062f,.41f},{-.15f,.54f,.45f},0,-.08f}},
        .hands={{.115f,.36f,.25f},{-.16f,.19f,.24f}},
    },
    [QLCG_SIT_CHAIR_6]={
        .hips={0,.255f,-.065f}, .pitch=.49f,
        .legs={{{.126f,.062f,.075f},{.20f,1.02f,.50f},.095f,.20f,0,true},
               {{-.126f,.062f,.075f},{-.20f,1.02f,.50f},.095f,-.20f,0,true}},
        .hands={{.17f,.37f,.30f},{-.17f,.37f,.30f}},
    },
    [QLCG_SIT_CROSS_1]={
        .hips={0,.125f,-.07f}, .pitch=.11f,
        .legs={{{-.083f,.085f,.30f},{.43f,.17f,.33f},-.08f,-.98f,-.53f},
               {{.09f,.066f,.44f},{-.46f,.14f,.39f},-.08f,1.01f,.53f}},
        .hands={{.29f,.16f,.22f},{-.28f,.15f,.26f}},
    },
    [QLCG_SIT_CROSS_2]={
        .hips={0,.126f,-.07f}, .pitch=.26f,
        .legs={{{-.042f,.217f,.115f},{.5f,.095f,.21f},-.14f,-1.04f,-1.62f},
               {{.050f,.180f,.142f},{-.5f,.095f,.21f},-.14f,1.04f,1.62f}},
        .hands={{.065f,.258f,.19f},{-.065f,.250f,.19f}},
    },
    [QLCG_SIT_CROSS_3]={
        .hips={0,.132f,-.10f}, .pitch=.34f,
        .legs={{{.046f,.077f,.50f},{.34f,.41f,.39f},-.14f,-.40f,-.43f},
               {{-.034f,.07f,.56f},{-.35f,.41f,.40f},-.17f,.36f,.43f}},
        .hands={{.21f,.28f,.28f},{-.20f,.27f,.30f}},
    },
    [QLCG_SIT_KNEEL_1]={
        .hips={0,.190f,-.160f}, .pitch=.04f,
        .legs={{{.085f,.030f,-.158f},{.090f,.040f,.232f},2.57f,-.10f,.065f},
               {{-.085f,.030f,-.158f},{-.090f,.040f,.232f},2.57f,.10f,-.065f}},
        .hands={{.12f,.213f,.090f},{-.12f,.213f,.090f}},
    },
    [QLCG_SIT_KNEEL_2]={
        .hips={.085f,.22f,-.085f}, .pitch=.16f, .roll=-.44f,
        .legs={{{.20f,.026f,-.087f},{.24f,.08f,.46f},2.75f,.19f},
               {{-.07f,.027f,-.092f},{-.094f,.08f,.43f},2.79f,.10f}},
        .hands={{.47f,.04f,.045f},{.025f,.25f,.19f}}, .hands_on_floor=1,
    },
    [QLCG_SIT_CASUAL_1]={
        .hips={0,.132f,-.10f}, .pitch=-.31f,
        .legs={{{.150f,.076f,.696f},{.15f,.23f,.34f},-.57f,.21f,-.06f},
               {{-.150f,.076f,.696f},{-.15f,.23f,.34f},-.49f,-.18f,.05f}},
        .hands={{.28f,.025f,-.22f},{-.28f,.025f,-.22f}}, .hands_on_floor=3,
    },
    [QLCG_SIT_CASUAL_2]={
        .hips={0,.135f,-.10f}, .pitch=-.18f, .roll=.10f,
        .legs={{{.205f,.062f,.30f},{.27f,.49f,.20f},0,.13f},
               {{-.150f,.076f,.696f},{-.15f,.23f,.34f},-.54f,-.20f,.055f}},
        .hands={{.19f,.44f,.15f},{-.32f,.025f,-.15f}}, .hands_on_floor=2,
    },
};

const QlcgDollSeatInfo *qlcg_doll_seat_info(QlcgDollSeat seat) {
    return seat>QLCG_SIT_NONE && seat<QLCG_SIT_COUNT ? &seat_info[seat] : NULL;
}

static void seat_rotation(float pitch,float yaw,float roll,float q[4]) {
    float sx=sinf(pitch*.5f),cx=cosf(pitch*.5f);
    float sy=sinf(yaw*.5f),cy=cosf(yaw*.5f);
    float sz=sinf(roll*.5f),cz=cosf(roll*.5f);
    q[0]=sx*cy*cz+cx*sy*sz;q[1]=cx*sy*cz-sx*cy*sz;
    q[2]=cx*cy*sz-sx*sy*cz;q[3]=cx*cy*cz+sx*sy*sz;
}

static void resting_bone(int bone,float q[4]) {
    float side=bone<BONE_RIGHT_SHOULDER?1.f:-1.f;
    if (bone==BONE_SPINE) seat_rotation(-.067f,0,0,q);
    if (bone==BONE_HEAD) seat_rotation(.03f,.15f,0,q);
    if (bone==BONE_LEFT_ARM || bone==BONE_RIGHT_ARM) seat_rotation(.17f,0,side*.135f,q);
    if (bone==BONE_LEFT_ELBOW || bone==BONE_RIGHT_ELBOW) seat_rotation(-.19f,side*.09f,-side*.08f,q);
    if (bone==BONE_LEFT_HAND || bone==BONE_RIGHT_HAND) seat_rotation(.015f,-side*.58f,0,q);
    if (bone==BONE_LEFT_FOOT) seat_rotation(.43f,.07f,-.14f,q);
    if (bone==BONE_RIGHT_FOOT) seat_rotation(.48f,-.06f,.12f,q);
}

static void sample_bone(QlcgDollAction action, float frame, int bone, float p[3], float q[4]) {
    int a = (int)frame, b = (a + 1) % QLCG_DOLL_FRAME_COUNT;
    float t = frame - a;
    const float *pa = doll_poses[doll_frames[action][a][bone]];
    const float *pb = doll_poses[doll_frames[action][b][bone]];
    for (int k = 0; k < 3; k++) p[k] = pa[k] + (pb[k]-pa[k])*t;
    interpolate(pa+3, pb+3, t, q);
    if (action==QLCG_DOLL_SLEEP) resting_bone(bone,q);
    if ((action==QLCG_DOLL_IDLE || action==QLCG_DOLL_WORK) &&
        (bone==BONE_LEFT_FOOT || bone==BONE_RIGHT_FOOT)) {
        float half_yaw=bone==BONE_LEFT_FOOT?.065f:-.05f;
        float c=cosf(half_yaw), s=sinf(half_yaw), x=q[0], y=q[1];
        q[0]=x*c-q[2]*s; q[2]=q[2]*c+x*s;
        q[1]=y*c+q[3]*s; q[3]=q[3]*c-y*s;
    }
}

static void limb_frame(const float origin[3],const float end[3],float out[16]) {
    float y[3]={origin[0]-end[0],origin[1]-end[1],origin[2]-end[2]};
    qlcg_vec3_norm(y,y+1,y+2);
    float z[3]={0,-y[2],y[1]};
    if (fabsf(y[0])>.995f) {z[0]=-y[2];z[1]=0;z[2]=y[0];}
    qlcg_vec3_norm(z,z+1,z+2);
    float x[3]={y[1]*z[2]-y[2]*z[1],y[2]*z[0]-y[0]*z[2],y[0]*z[1]-y[1]*z[0]};
    qlcg_mat4_identity(out);
    for (int i=0;i<3;i++) {out[i]=x[i];out[4+i]=y[i];out[8+i]=z[i];out[12+i]=origin[i];}
}

static void seated_limb(float bones[3][16],float target[3],const float guide[3],float upper,float lower) {
    float origin[3], aim[3], pole[3], knee[3];
    memcpy(origin,bones[0]+12,sizeof(origin));
    for (int i=0;i<3;i++) {aim[i]=target[i]-origin[i];pole[i]=guide[i]-origin[i];}
    float d=sqrtf(aim[0]*aim[0]+aim[1]*aim[1]+aim[2]*aim[2]);
    if (d<.0001f) {aim[1]=-1;d=1;}
    for (int i=0;i<3;i++) aim[i]/=d;
    float along=pole[0]*aim[0]+pole[1]*aim[1]+pole[2]*aim[2];
    for (int i=0;i<3;i++) pole[i]-=along*aim[i];
    qlcg_vec3_norm(pole,pole+1,pole+2);
    d=qlcg_clampf(d,fabsf(upper-lower)+.001f,upper+lower-.001f);
    float reach=(upper*upper-lower*lower+d*d)/(2*d);
    float bend=sqrtf(fmaxf(0,upper*upper-reach*reach));
    for (int i=0;i<3;i++) {
        knee[i]=origin[i]+aim[i]*reach+pole[i]*bend;
        target[i]=origin[i]+aim[i]*d;
    }
    limb_frame(origin,knee,bones[0]);
    limb_frame(knee,target,bones[1]);
}

static void seat_bone(const SeatedMotion *motion,int bone,float p[3],float q[4]) {
    const SeatStyle *style=motion->style;
    memcpy(p,doll_bones[bone].position,sizeof(doll_bones[bone].position));
    float pitch=0,roll=0;
    if (bone==BONE_HIPS) {
        p[0]=style->hips[0]*motion->sign;
        p[1]=motion->height+style->hips[1]*motion->legs;
        p[2]=style->hips[2]*motion->legs;
    } else if (bone==BONE_SPINE) {
        pitch=style->pitch;roll=style->roll*motion->sign;
    } else if (bone==BONE_NECK) {
        pitch=-style->pitch*.45f;roll=-style->roll*motion->sign*.22f;
    }
    seat_rotation(pitch,0,roll,q);
}

static void seat_limb(const SeatedMotion *motion,int bone,float world[QLCG_DOLL_BONE_COUNT][16]) {
    int side=bone==BONE_LEFT_THIGH || bone==BONE_LEFT_ARM ? 0 : 1;
    int index=motion->sign>0 ? side : 1-side;
    float target[3],pole[3],q[4];
    if (bone==BONE_LEFT_THIGH || bone==BONE_RIGHT_THIGH) {
        const SeatLeg *leg=&motion->style->legs[index];
        for (int i=0;i<3;i++) {
            target[i]=leg->foot[i]*motion->legs;
            pole[i]=leg->knee[i]*motion->legs;
        }
        target[0]*=motion->sign;pole[0]*=motion->sign;
        if (leg->foot_on_seat) target[1]+=motion->height;
        seated_limb(world+bone,target,pole,.41f*motion->legs,.39f*motion->legs);
        seat_rotation(leg->pitch,leg->yaw*motion->sign,leg->roll*motion->sign,q);
        compose(target,q,world[bone+2]);
    } else {
        const float *hand=motion->style->hands[index];
        float side_sign=side==0 ? 1 : -1;
        target[0]=hand[0]*motion->sign;
        target[1]=hand[1]*motion->legs;
        if (!(motion->style->hands_on_floor&(1u<<index))) target[1]+=motion->height;
        target[2]=hand[2]*motion->legs;
        int floor_hand = (motion->style->hands_on_floor & (1u << index)) != 0;
        pole[0]=target[0]+(floor_hand?.07f:.24f)*side_sign;
        pole[1]=floor_hand?target[1]+.15f:fminf(target[1]+.13f, world[bone][13]-.08f);
        pole[2]=target[2]-.21f;
        seated_limb(world+bone,target,pole,.24f*motion->arms,.21f*motion->arms);
        if (motion->style->hands_on_floor&(1u<<index)) {
            /* 掌心平贴地面并微外展 */
            float dir_z = target[2] < -.05f ? -.42f : .28f;
            float dir_x = side_sign * sqrtf(1.0f - dir_z * dir_z);
            float x_axis[3] = {0, side_sign, 0};
            float y_axis[3] = {-dir_x, 0, -dir_z};
            float z_axis[3] = {
                x_axis[1]*y_axis[2] - x_axis[2]*y_axis[1],
                x_axis[2]*y_axis[0] - x_axis[0]*y_axis[2],
                x_axis[0]*y_axis[1] - x_axis[1]*y_axis[0]
            };
            qlcg_mat4_identity(world[bone+2]);
            for (int i=0;i<3;i++) {
                world[bone+2][i] = x_axis[i];
                world[bone+2][4+i] = y_axis[i];
                world[bone+2][8+i] = z_axis[i];
                world[bone+2][12+i] = target[i];
            }
        } else {
            /* 腕部自然内旋搭放腿膝 */
            bool cross2 = motion->style == &seat_styles[QLCG_SIT_CROSS_2];
            bool chair5_knee = motion->style == &seat_styles[QLCG_SIT_CHAIR_5] && index == 0;
            bool chair3_hip = motion->style == &seat_styles[QLCG_SIT_CHAIR_3] && index == 0;
            float pronate = (cross2 ? -.82f : chair3_hip ? 1.25f : .95f) * (-side_sign);
            float wrist_pitch = chair5_knee ? -.18f : chair3_hip ? -.12f : cross2 ? .06f : -.06f;
            float local[16];
            seat_rotation(wrist_pitch, pronate, -.08f * side_sign, q);
            compose((float[3]){0,0,0}, q, local);
            qlcg_mat4_mul(world[bone+1], local, world[bone+2]);
            memcpy(world[bone+2]+12,target,sizeof(target));
        }
        /* 前臂分担旋前防腕部扭绞 */
        const float *fa = world[bone+1], *ha = world[bone+2];
        float r00=0, r02=0, r20=0, r22=0;
        for (int k=0;k<3;k++) {
            r00 += fa[k]*ha[k];
            r02 += fa[k]*ha[8+k];
            r20 += fa[8+k]*ha[k];
            r22 += fa[8+k]*ha[8+k];
        }
        float twist = atan2f(r02 - r20, r00 + r22);
        float roll = .68f * twist, c = cosf(roll), s = sinf(roll);
        for (int k=0;k<3;k++) {
            float x = world[bone+1][k], z = world[bone+1][8+k];
            world[bone+1][k] = c * x - s * z;
            world[bone+1][8+k] = s * x + c * z;
        }
    }
}

static void gesture_bone(QlcgDollAction action,int bone,float wave,float lift,float q[4]) {
    if(action==QLCG_DOLL_SIGNAL) {
        if(bone==BONE_RIGHT_SHOULDER) seat_rotation(-.06f*lift,-.08f*lift,-.28f*lift,q);
        if(bone==BONE_RIGHT_ARM) seat_rotation(-.28f-1.46f*lift,-.22f,-.16f-.10f*lift,q);
        if(bone==BONE_RIGHT_ELBOW) seat_rotation(-.42f-.35f*lift,0,0,q);
        if(bone==BONE_RIGHT_HAND) seat_rotation(0,.28f,.18f*wave,q);
        if(bone==BONE_HEAD) seat_rotation(-.10f*lift,.22f*wave,0,q);
    } else if(action==QLCG_DOLL_SURVEY) {
        if(bone==BONE_CHEST) seat_rotation(0,.18f*wave,0,q);
        if(bone==BONE_HEAD) seat_rotation(-.13f,.42f*wave,0,q);
        if(bone==BONE_RIGHT_SHOULDER) seat_rotation(-.06f,-.10f,-.22f,q);
        if(bone==BONE_RIGHT_ARM) seat_rotation(-1.25f,-.20f,0,q);
        if(bone==BONE_RIGHT_ELBOW) seat_rotation(-1.62f,0,.72f,q);
        if(bone==BONE_RIGHT_HAND) seat_rotation(.18f,.95f,.24f,q);
    } else if(action==QLCG_DOLL_GUARD) {
        if(bone==BONE_HEAD) seat_rotation(-.07f,.31f*wave,0,q);
        if(bone==BONE_LEFT_ELBOW || bone==BONE_RIGHT_ELBOW) seat_rotation(-.23f,0,0,q);
        if(bone==BONE_LEFT_HAND) seat_rotation(-.06f,-.52f,-.06f,q);
        if(bone==BONE_RIGHT_HAND) seat_rotation(-.06f,.52f,.06f,q);
    } else if(action==QLCG_DOLL_CRAFT) {
        if(bone==BONE_SPINE) seat_rotation(.26f+.06f*wave,0,0,q);
        if(bone==BONE_HEAD) seat_rotation(.22f,-.15f,0,q);
        if(bone==BONE_LEFT_ARM) seat_rotation(-.62f,.11f,.16f,q);
        if(bone==BONE_LEFT_ELBOW) seat_rotation(-.84f,0,0,q);
        if(bone==BONE_LEFT_HAND) seat_rotation(.06f,.32f,-.10f,q);
        if(bone==BONE_RIGHT_ARM) seat_rotation(-.70f-.46f*lift,-.11f,-.14f,q);
        if(bone==BONE_RIGHT_ELBOW) seat_rotation(-.46f-.80f*lift,0,0,q);
        if(bone==BONE_RIGHT_HAND) seat_rotation(.18f-.42f*lift,.16f,.08f,q);
    }
}

typedef struct {
    float target[3],squat,turn,lean,wave,legs,arms;
} WorkMotion;

static void work_bone(const WorkMotion *work,int bone,float p[3],float q[4]) {
    if (bone==BONE_ROOT) {
        memset(p,0,3*sizeof(*p));
        seat_rotation(0,0,0,q);
    } else if (bone==BONE_HIPS) {
        p[0]=0;
        p[1]=.89f-.69f*work->squat;
        p[2]=-.13f*work->squat;
        seat_rotation(0,work->turn*.25f,0,q);
    } else if (bone==BONE_SPINE) {
        seat_rotation(work->lean*.73f,work->turn*.43f,.024f*work->wave,q);
    } else if (bone==BONE_CHEST) {
        seat_rotation(work->lean*.27f,work->turn*.32f,0,q);
    } else if (bone==BONE_NECK) {
        seat_rotation(.19f-.43f*work->lean,0,0,q);
    } else if (bone==BONE_HEAD || bone==BONE_LEFT_TOE || bone==BONE_RIGHT_TOE) {
        seat_rotation(0,0,0,q);
    }
}

static void work_limb(const WorkMotion *work,int bone,float world[QLCG_DOLL_BONE_COUNT][16]) {
    const float side=bone==BONE_LEFT_ARM || bone==BONE_LEFT_THIGH ? 1 : -1;
    float target[3],pole[3];
    if (bone==BONE_LEFT_THIGH || bone==BONE_RIGHT_THIGH) {
        target[0]=side*.109f;target[1]=.06f*work->legs;target[2]=.015f;
        pole[0]=target[0]+side*.105f;pole[1]=target[1]+.18f*work->legs;pole[2]=.68f;
        seated_limb(world+bone,target,pole,.41f*work->legs,.39f*work->legs);
        static const float upright[4]={0,0,0,1};
        compose(target,upright,world[bone+2]);
        return;
    }
    const float *origin=world[bone]+12;
    const float across=cosf(work->turn),depth=-sinf(work->turn);
    const float spread=(side>0?.108f:-.022f)*work->arms;
    float contact[3]={work->target[0]+spread*across,
                      work->target[1]+(.012f+.012f*work->wave*side)*work->arms,
                      work->target[2]+spread*depth};
    float direction[3]={contact[0]-origin[0],contact[1]-origin[1],contact[2]-origin[2]};
    qlcg_vec3_norm(direction,direction+1,direction+2);
    for (int i=0;i<3;i++) target[i]=contact[i]-.073f*work->arms*direction[i];
    pole[0]=origin[0]+.36f*side;
    pole[1]=origin[1]-.37f;
    pole[2]=origin[2]+.04f;
    seated_limb(world+bone,target,pole,.24f*work->arms,.21f*work->arms);
    for (int i=0;i<3;i++) contact[i]=target[i]+.073f*work->arms*direction[i];
    limb_frame(target,contact,world[bone+2]);
}

static void solve_pose(QlcgDollAction action, float frame, QlcgDollAction other, float other_frame,
                 float mix,const ChairPose *chair,const YoungMotion *young,const SeatedMotion *seated,QlcgDollBody body,
                 const WorkMotion *work,
                 float out[QLCG_DOLL_BONE_COUNT * 16]) {
    float world[QLCG_DOLL_BONE_COUNT][16];
    bool gesture=action>=QLCG_DOLL_SIGNAL;
    float angle=frame*(QLCG_TAU/QLCG_DOLL_FRAME_COUNT);
    float wave=gesture?sinf(angle):0,lift=gesture?.5f-.5f*cosf(angle):0;
    float torso=1,arms=1;
    if (body.head>0) {
        float hips=doll_bones[BONE_HIPS].position[1],head=-doll_bones[BONE_HEAD].inverse_bind[13];
        torso=(doll_model.height-hips*body.legs-(doll_model.height-head)*body.head)/(head-hips);
        arms=(1+body.legs)*.5f;
    }
    for (int i = 0; i < QLCG_DOLL_BONE_COUNT; i++) {
        float p[3], q[4], local[16];
        bool placed=(seated || work) && (i==BONE_LEFT_ELBOW || i==BONE_LEFT_HAND || i==BONE_RIGHT_ELBOW ||
            i==BONE_RIGHT_HAND || i==BONE_LEFT_KNEE || i==BONE_LEFT_FOOT || i==BONE_RIGHT_KNEE || i==BONE_RIGHT_FOOT);
        if (young) young_bone(young,i,p,q);
        else if (seated) seat_bone(seated,i,p,q);
        else {
            sample_bone(gesture?QLCG_DOLL_IDLE:action,frame,i,p,q);
            if(gesture) gesture_bone(action,i,wave,lift,q);
        }
        if(chair) chair_bone(chair,i,p,q);
        if (mix>0) {
            float next_p[3],next_q[4];
            sample_bone(other,other_frame,i,next_p,next_q);
            for(int k=0;k<3;k++) p[k]+=(next_p[k]-p[k])*mix;
            interpolate(q,next_q,mix,q);
        }
        if (work) work_bone(work,i,p,q);
        float width=1,vertical=1;
        if (body.head>0) {
            float segment=i<=BONE_HIPS || i>=BONE_LEFT_THIGH?body.legs:i>BONE_HAIR?arms:torso;
            p[1]*=i==BONE_HAIR?body.head:segment;
            if (i==BONE_HAIR) {p[0]*=body.head;p[2]*=body.head;}
            if (i==BONE_HIPS && chair) p[1]=chair->hips;
            if (i==BONE_HIPS && seated) p[1]=seated->height+seated->style->hips[1]*seated->legs;
            vertical=i==BONE_HEAD || i==BONE_HAIR?body.head:segment;
            if (i==BONE_HEAD || i==BONE_HAIR) width=body.head;
        }
        if (!placed) {
            compose(p, q, local);
            if (doll_bones[i].parent < 0) memcpy(world[i],local,sizeof(local));
            else qlcg_mat4_mul(world[doll_bones[i].parent], local, world[i]);
            if (seated && (i==BONE_LEFT_THIGH || i==BONE_RIGHT_THIGH || i==BONE_LEFT_ARM || i==BONE_RIGHT_ARM))
                seat_limb(seated,i,world);
            if (work && (i==BONE_LEFT_THIGH || i==BONE_RIGHT_THIGH || i==BONE_LEFT_ARM || i==BONE_RIGHT_ARM))
                work_limb(work,i,world);
        }
        if (body.head>0) {
            memcpy(local,world[i],sizeof(local));
            for (int k=0;k<4;k++) {local[k]*=width;local[k+4]*=vertical;local[k+8]*=width;}
            qlcg_mat4_mul(local,doll_bones[i].inverse_bind,out+i*16);
        } else qlcg_mat4_mul(world[i],doll_bones[i].inverse_bind,out+i*16);
    }
    if (young) {
        float floor=young_floor(world,body.legs,young->crawl);
        for (int i=0;i<QLCG_DOLL_BONE_COUNT;i++) out[i*16+13]-=floor;
    }
}

static void pose(QlcgDollAction action,float frame,QlcgDollAction other,float other_frame,
                 float mix,const ChairPose *chair,const YoungMotion *young,const SeatedMotion *seated,
                 QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT*16]) {
    solve_pose(action,frame,other,other_frame,mix,chair,young,seated,body,NULL,out);
}

void qlcg_doll_pose(QlcgDollAction action, float phase, float out[QLCG_DOLL_BONE_COUNT * 16]) {
    qlcg_doll_shaped_pose(action,phase,(QlcgDollBody){0},out);
}

void qlcg_doll_shaped_pose(QlcgDollAction action,float phase,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]) {
    if (!out) return;
    if (action < 0 || action >= QLCG_DOLL_ACTION_COUNT) action = QLCG_DOLL_IDLE;
    float frame=pose_frame(phase);
    YoungMotion rest;
    const YoungMotion *young=NULL;
    if (action==QLCG_DOLL_IDLE && body.stride==QLCG_DOLL_STRIDE_CRAWL) {
        rest=(YoungMotion){.bob=cosf(frame*(QLCG_TAU/QLCG_DOLL_FRAME_COUNT)),.crawl=true};
        young=&rest;
    }
    pose(action,frame,action,0,0,NULL,young,NULL,body,out);
}

void qlcg_doll_work_pose(QlcgDollAction action,float phase,QlcgDollBody body,
                         const float target[3],float blend,float out[QLCG_DOLL_BONE_COUNT*16]) {
    if (!out) return;
    if (!(blend>0) || !target || !isfinite(target[0]) || !isfinite(target[1]) || !isfinite(target[2])) {
        qlcg_doll_shaped_pose(action,phase,body,out);
        return;
    }
    if ((unsigned)action>=QLCG_DOLL_ACTION_COUNT) action=QLCG_DOLL_IDLE;
    const float height=body.scale>0?qlcg_doll_body_height(body)/body.scale:doll_model.height;
    float squat=qlcg_clampf((.68f-fmaxf(target[1],0)/height)/.62f,0,1);
    squat=squat*squat*(3-2*squat);
    const float frame=pose_frame(phase);
    const float legs=body.head>0?body.legs:1;
    WorkMotion work={{target[0],fmaxf(target[1],0),target[2]},squat,
        qlcg_clampf(atan2f(target[0],target[2]),-.88f,.88f),
        .055f+1.12f*squat,sinf(frame*(QLCG_TAU/QLCG_DOLL_FRAME_COUNT)),legs,(1+legs)*.5f};
    solve_pose(action,frame,action,0,0,NULL,NULL,NULL,body,&work,out);
    if (blend<1) {
        float regular[QLCG_DOLL_BONE_COUNT*16];
        qlcg_doll_shaped_pose(action,phase,body,regular);
        for (int i=0;i<QLCG_DOLL_BONE_COUNT*16;i++) out[i]=regular[i]+(out[i]-regular[i])*blend;
    }
}

void qlcg_doll_chair_pose(float phase,float seat_height,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]) {
    if(!out) return;
    ChairPose chair=chair_pose(seat_height);
    pose(QLCG_DOLL_REST,pose_frame(phase),QLCG_DOLL_REST,0,0,&chair,NULL,NULL,body,out);
}

void qlcg_doll_seat_pose(QlcgDollSeat seat,float seat_height,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]) {
    if (!out) return;
    const QlcgDollSeatInfo *info=qlcg_doll_seat_info(seat);
    if (!info) {qlcg_doll_shaped_pose(QLCG_DOLL_IDLE,0,body,out);return;}
    bool mirror=seat==QLCG_SIT_CHAIR_4 || seat==QLCG_SIT_KNEEL_3 || seat==QLCG_SIT_CASUAL_3;
    float legs=body.head>0 ? body.legs : 1;
    SeatedMotion motion={&seat_styles[seat-mirror],fmaxf(0,seat_height),mirror?-1:1,legs,(1+legs)*.5f};
    pose(QLCG_DOLL_REST,0,QLCG_DOLL_REST,0,0,NULL,NULL,&motion,body,out);
}

float qlcg_doll_seat_eye(QlcgDollSeat seat,float seat_height,QlcgDollBody body) {
    float skin[QLCG_DOLL_BONE_COUNT*16];
    qlcg_doll_seat_pose(seat,seat_height,body,skin);
    const float *head=skin+BONE_HEAD*16;
    return head[13]+head[5]*1.54f+head[9]*.04f;
}

const float (*qlcg_doll_chair_bounds(void))[3] {
    static const float bounds[2][3]={{-.34f,-.03f,-.23f},{.34f,1.7f,.70f}};
    return bounds;
}

float qlcg_doll_gait_cycle(float gait) {
    if (gait<=1) return doll_gait_cycles[0]*fmaxf(.2f,gait);
    return doll_gait_cycles[0]+(doll_gait_cycles[1]-doll_gait_cycles[0])*fminf(1,gait-1);
}

void qlcg_doll_gait_pose(float phase,float idle_phase,float gait,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]) {
    if (!out) return;
    if (gait>0 && body.stride!=QLCG_DOLL_STRIDE_NORMAL) {
        float f=fminf(1,gait),angle=pose_frame(phase)*(QLCG_TAU/QLCG_DOLL_FRAME_COUNT);
        YoungMotion motion={sinf(angle)*f,cosf(angle),f,body.stride==QLCG_DOLL_STRIDE_CRAWL};
        pose(QLCG_DOLL_IDLE,0,QLCG_DOLL_IDLE,0,0,NULL,&motion,NULL,body,out);
        return;
    }
    if (gait<=0) qlcg_doll_shaped_pose(QLCG_DOLL_IDLE,idle_phase,body,out);
    else if (gait<1) pose(QLCG_DOLL_IDLE,pose_frame(idle_phase),QLCG_DOLL_WALK,pose_frame(phase),gait,NULL,NULL,NULL,body,out);
    else if (gait<2) pose(QLCG_DOLL_WALK,pose_frame(phase),QLCG_DOLL_RUN,pose_frame(phase),gait-1,NULL,NULL,NULL,body,out);
    else qlcg_doll_shaped_pose(QLCG_DOLL_RUN,phase,body,out);
}
