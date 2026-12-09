#include "systems/model/buildings/building_model.h"
#include "terrain_doll_scene.h"
#include "terrain_tools.h"
#include "terrain_shader_common.h"
#include "terrain_visual.h"
#include "terrain_settlement.h"
#include "systems/dolls/doll_sim.h"
#include "systems/dolls/doll_life.h"
#include "systems/dolls/doll_watch.h"
#include "systems/operations/ops_caravan.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/model/dolls/doll_model.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_culture.h"
#include "systems/calendar/calendar.h"
#include "platform/platform.h"
#include "core/math_util.h"
#include "core/i18n.h"
#include "ui/ui_input.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *DOLL_VS=
    "#version 330 core\n"
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=2) in vec3 aColor;layout(location=3) in vec4 aWeight;\n"
    "layout(location=4) in vec4 aBone;layout(location=5) in float aKind;\n"
    "layout(location=6) in float aShade;\n"
    "uniform mat4 uMVP;uniform mat4 uBones[23];uniform vec3 uActor;\n"
    "uniform vec2 uYaw;uniform vec3 uMain,uTrim;uniform float uScale,uVertical;\n"
    "out vec3 vPos,vColor;\n"
    "void main(){ivec4 i=ivec4(aBone);\n"
    "mat4 skin=uBones[i.x]*aWeight.x+uBones[i.y]*aWeight.y+uBones[i.z]*aWeight.z+uBones[i.w]*aWeight.w;\n"
    "vec3 p=(skin*vec4(aPos,1)).xyz*uScale;\n"
    "p.y*=uVertical;\n"
    "vPos=vec3(p.x*uYaw.x+p.z*uYaw.y,p.y,-p.x*uYaw.y+p.z*uYaw.x)+uActor;\n"
    "vColor=aKind<.5?aColor:(aKind<1.5?uMain:uTrim)*aShade;\n"
    "gl_Position=uMVP*vec4(vPos,1);}\n";

static const char *DOLL_FS=
    "#version 330 core\n"
    QLCG_BUILD_ZONE_SHADER
    QLCG_FACET_NORMAL
    "in vec3 vPos,vColor;out vec4 FragColor;\n"
    "uniform vec3 uSun,uCamera,uFogColor,uTint;uniform vec2 uFog;\n"
    "uniform float uLight;uniform int uUnderwater;\n"
    "void main(){vec3 face=qlcgFacetNormal(vPos);int material=qlcgBuildMaterial(vPos.xz);if(material==0)discard;\n"
    "if(material<7){FragColor=vec4(qlcgBuildClay(material,face,uSun),1.0);return;}\n"
    "float d=max(dot(face,uSun),0.0);\n"
    "float daylight=clamp(uSun.y*1.4+.45,.2,1.05);\n"
    "vec3 lit=max(vec3(0),vColor*((.48+d*.68)*daylight*uLight*uTint+.035));\n"
    "vec3 color=mix(lit*12.92,1.055*pow(lit,vec3(1./2.4))-.055,step(vec3(.0031308),lit));\n"
    "float distance=length(vPos-uCamera);float fog=uUnderwater!=0?clamp((distance-1.0)/35.,0.,1.):clamp((distance-uFog.x)/max(.001,uFog.y-uFog.x),0.,1.);\n"
    "FragColor=vec4(mix(color,uFogColor,fog),1);}\n";

static bool setup(struct TerrainDolls *d) {
    if(d->program) return true;
    const QlcgDollModel *model=qlcg_doll_model();
    d->program=qlcg_gl_compile_program(DOLL_VS,DOLL_FS);
    if(!d->program) return false;
    d->uniforms.mvp=qlcg_gl_uniform(d->program,"uMVP");
    d->uniforms.sun=qlcg_gl_uniform(d->program,"uSun");
    d->uniforms.camera=qlcg_gl_uniform(d->program,"uCamera");
    d->uniforms.fog_color=qlcg_gl_uniform(d->program,"uFogColor");
    d->uniforms.tint=qlcg_gl_uniform(d->program,"uTint");
    d->uniforms.fog=qlcg_gl_uniform(d->program,"uFog");
    d->uniforms.light=qlcg_gl_uniform(d->program,"uLight");
    d->uniforms.underwater=qlcg_gl_uniform(d->program,"uUnderwater");
    d->uniforms.main_color=qlcg_gl_uniform(d->program,"uMain");
    d->uniforms.trim_color=qlcg_gl_uniform(d->program,"uTrim");
    d->uniforms.actor=qlcg_gl_uniform(d->program,"uActor");
    d->uniforms.yaw=qlcg_gl_uniform(d->program,"uYaw");
    d->uniforms.scale=qlcg_gl_uniform(d->program,"uScale");
    d->uniforms.bones=qlcg_gl_uniform(d->program,"uBones[0]");
    d->uniforms.vertical=qlcg_gl_uniform(d->program,"uVertical");
    glGenVertexArrays(1,&d->vao);glGenBuffers(1,&d->vbo);glGenBuffers(1,&d->ebo);
    glBindVertexArray(d->vao);glBindBuffer(GL_ARRAY_BUFFER,d->vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)model->vertex_count*sizeof(QlcgDollVertex)),model->vertices,GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,d->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)((size_t)model->index_count*sizeof(uint32_t)),model->indices,GL_STATIC_DRAW);
    const int attributes[]={0,2,3,4,5,6},components[]={3,3,4,4,1,1};
    const size_t offsets[]={offsetof(QlcgDollVertex,position),offsetof(QlcgDollVertex,color),offsetof(QlcgDollVertex,skin_weights),offsetof(QlcgDollVertex,skin_indices),offsetof(QlcgDollVertex,color_kind),offsetof(QlcgDollVertex,cloth_shade)};
    for(int i=0;i<6;i++) {
        int attribute=attributes[i];
        glEnableVertexAttribArray((GLuint)attribute);
        glVertexAttribPointer((GLuint)attribute,components[i],attribute==4||attribute==5?GL_UNSIGNED_BYTE:GL_FLOAT,GL_FALSE,sizeof(QlcgDollVertex),(void *)offsets[i]);
    }
    return true;
}

void qlcg_terrain_doll_bone_point(const float bones[],int bone,float p[3]) {
    const float *rest=qlcg_doll_model()->bones[bone].inverse_bind;
    const float *skin=bones+16*bone;
    for (int i=0;i<3;++i) p[i]=skin[12+i]-skin[i]*rest[12]-skin[4+i]*rest[13]-skin[8+i]*rest[14];
}

static void avatar_branch(float bones[],int root,float angle) {
    float pivot[3],turn[16],c=cosf(angle),s=sinf(angle);
    qlcg_terrain_doll_bone_point(bones,root,pivot);
    qlcg_mat4_identity(turn);
    turn[5]=turn[10]=c;turn[6]=s;turn[9]=-s;
    turn[13]=pivot[1]*(1-c)+s*pivot[2];
    turn[14]=pivot[2]*(1-c)-s*pivot[1];
    for (int i=root;i<root+3;++i) qlcg_mat4_mul(turn,bones+16*i,bones+16*i);
}

void qlcg_terrain_doll_gaze(float bones[],float yaw) {
    float pivot[3],turn[16],c=cosf(yaw),s=sinf(yaw);
    qlcg_terrain_doll_bone_point(bones,DOLL_NECK_BONE,pivot);
    qlcg_mat4_identity(turn);
    turn[0]=turn[10]=c;turn[2]=-s;turn[8]=s;
    turn[12]=pivot[0]*(1-c)-s*pivot[2];
    turn[14]=pivot[2]*(1-c)+s*pivot[0];
    for (int i=DOLL_NECK_BONE;i<DOLL_NECK_BONE+3;i++) qlcg_mat4_mul(turn,bones+16*i,bones+16*i);
}

static void avatar_pose(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const GameSettings *s,
                        struct TerrainDolls *d,double now,AvatarPose *out) {
    const TerrainPlayerSeat *seat=&tr->seat;
    float body=tr->controlled_doll_height>0 ? tr->controlled_doll_height : fmaxf(.4f,s->profile.height_cm*.01f);
    float feet=seat->pose?seat->mount.floor:tr->y-(body*.94f+tr->step_offset-tr->crouch_offset);
    float vertical=qlcg_clampf(1-tr->crouch_offset/body,.63f,1);
    float yaw=seat->pose?seat->mount.yaw:tr->yaw;
    float cy=-cosf(yaw), sy=sinf(yaw);
    QlcgDollSample sample={.state=DOLL_STATE_WALK,.scale=body/qlcg_doll_model()->height};
    MacroWorld *home=NULL;
    int faction=-1;
    const QlcgDollLifeResident *host=qlcg_doll_resolve(w,tr->controlled_doll,&home,&faction);
    bool unconscious=host && host->combat.unconscious;
    if (host) {
        sample.body=qlcg_doll_body(host,qlcg_doll_resident_type(home,faction>=0?home->factions+faction:NULL,host));
        sample.scale=sample.body.scale;
    }
    double x=(double)reg->center_x+tr->x,z=(double)reg->center_z+tr->z;
    float dt=(float)(now-d->avatar_time);
    float travelled=(float)hypot(x-d->avatar_x,z-d->avatar_z);
    if (!tr->reflection_pass) {
        if (d->avatar_world!=w || dt>.4f || travelled>4) {
            d->avatar_gait=(QlcgDollGait){0};travelled=0;
        }
        qlcg_doll_update_gait(&d->avatar_gait,&sample,travelled,qlcg_clampf(dt,0,.1f));
        d->avatar_x=x;d->avatar_z=z;d->avatar_time=now;d->avatar_world=w;
    } else qlcg_doll_update_gait(&d->avatar_gait,&sample,0,0);
    float *bones=out->bones;
    if (unconscious) qlcg_doll_shaped_pose(QLCG_DOLL_SLEEP,0,sample.body,bones);
    else if (seat->pose)
        qlcg_doll_seat_pose(seat->pose,(seat->mount.y-seat->mount.floor)/sample.scale,sample.body,bones);
    else {
        qlcg_doll_render_pose(&sample,now,bones);
        avatar_branch(bones,DOLL_NECK_BONE,-qlcg_clampf(tr->pitch,-.58f,.58f));
    }
    out->origin[0]=(float)(x-tr->anchor_x);out->origin[1]=feet;out->origin[2]=(float)(z-tr->anchor_z);
    out->scale=sample.scale;out->vertical=vertical;out->yaw[0]=cy;out->yaw[1]=sy;
    out->hand_visible=!seat->pose && !unconscious;
    float (*wrists)[3]=out->wrists;
    const int arm[]={DOLL_RIGHT_ARM_BONE,DOLL_LEFT_ARM_BONE};
    for (int i=0;out->hand_visible && i<2;++i) {
        InventoryItem item=inventory_equipped(&w->inventory,i?INV_SLOT_OFF_HAND:INV_SLOT_MAIN_HAND);
        float swing=qlcg_terrain_hand_swing(tr,i,now*1000,&item);
        float move=tr->in_water ? -.55f-.35f*sinf((float)now*5+i*QLCG_PI)
                  : !tr->on_ground ? -.32f : 0;
        avatar_branch(bones,arm[i],move-(item ? .46f : 0)-1.4f*fmaxf(0,swing));
        float p[3];qlcg_terrain_doll_bone_point(bones,arm[i]+2,p);
        wrists[i][0]=out->origin[0]+sample.scale*(p[0]*cy+p[2]*sy);
        wrists[i][1]=out->origin[1]+sample.scale*p[1]*vertical;
        wrists[i][2]=out->origin[2]+sample.scale*(-p[0]*sy+p[2]*cy);
    }
}

bool qlcg_terrain_avatar_hand_pose(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
    const GameSettings *s,double now,float main_wrist[3],float *scale) {
    if(!tr->dolls) tr->dolls=calloc(1,sizeof(*tr->dolls));
    if(!tr->dolls) return false;
    AvatarPose *pose=&tr->dolls->held_avatar;
    avatar_pose(tr,reg,w,s,tr->dolls,now*.001,pose);
    if(!pose->hand_visible) return false;
    memcpy(main_wrist,pose->wrists[0],sizeof(pose->wrists[0]));
    *scale=pose->scale;
    return true;
}

static void draw_avatar(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                        const TerrainVisualFrame *frame,struct TerrainDolls *d) {
    const GameSettings *s=frame->settings;
    AvatarPose local;
    const AvatarPose *pose=&d->held_avatar;
    if(!tr->held_torch.active || tr->held_torch.foreground) {
        avatar_pose(tr,reg,w,s,d,qlcg_time_ms()*.001,&local);
        pose=&local;
    }
    float main[3],trim[3];
    if (qlcg_doll_ref_equal(&tr->controlled_doll,&d->host_ref)) {
        memcpy(main,d->host_main,sizeof(main));memcpy(trim,d->host_trim,sizeof(trim));
    } else {
        qlcg_terrain_doll_color(s->profile.main_color,main);qlcg_terrain_doll_color(s->profile.trim_color,trim);
    }
    glUniform3fv(d->uniforms.main_color,1,main);glUniform3fv(d->uniforms.trim_color,1,trim);
    glUniform3fv(d->uniforms.actor,1,pose->origin);glUniform2f(d->uniforms.yaw,pose->yaw[0],pose->yaw[1]);
    glUniform1f(d->uniforms.scale,pose->scale);glUniform1f(d->uniforms.vertical,pose->vertical);
    glUniformMatrix4fv(d->uniforms.bones,QLCG_DOLL_BONE_COUNT,GL_FALSE,pose->bones);
    glDrawElements(GL_TRIANGLES,qlcg_doll_model()->index_count,GL_UNSIGNED_INT,0);
    if(pose->hand_visible)
        qlcg_terrain_tools_world_draw(tr,w,frame->vp,pose->wrists,pose->scale,frame->sky.light_scale);
}

void qlcg_terrain_dolls_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainVisualFrame *frame) {
    bool citizens=reg->stream && (w->opt.artificial_enabled || w->placed_used || w->planes);
    bool avatar=tr->external_camera && tr->controlled_doll.id;
    if(!citizens && tr->dolls) {
        struct TerrainDolls *d=tr->dolls;
        d->count=0;d->nearest_distance=INFINITY;d->revision=0;d->speech_count=0;
        if (d->world!=w) memset(d->impacts,0,sizeof(d->impacts));
        d->world=w;d->region=reg;
        if (!tr->reflection_pass) memcpy(d->vp,frame->vp,sizeof(d->vp));
    }
    if(!citizens && !avatar) return;
    if(!tr->dolls) tr->dolls=calloc(1,sizeof(*tr->dolls));
    if(!tr->dolls) return;
    struct TerrainDolls *d=tr->dolls;
    if(citizens && !tr->reflection_pass) qlcg_terrain_dolls_prepare(tr,reg,w,frame);
    bool draw_citizens=d->count && d->world==w && d->region==reg;
    if((!draw_citizens && !avatar)||!setup(d)) return;
    GLuint p=d->program;glUseProgram(p);qlcg_visual_bind_build_zones(tr,p);glBindVertexArray(d->vao);
    glUniformMatrix4fv(d->uniforms.mvp,1,GL_FALSE,frame->vp);
    glUniform3fv(d->uniforms.sun,1,frame->sky.sun_dir);
    glUniform3fv(d->uniforms.camera,1,frame->camera);
    glUniform3fv(d->uniforms.fog_color,1,frame->sky.horizon);
    glUniform3fv(d->uniforms.tint,1,frame->sky.tint);
    glUniform2f(d->uniforms.fog,frame->fog[0],frame->fog[1]);
    glUniform1f(d->uniforms.light,frame->sky.light_scale);
    glUniform1i(d->uniforms.underwater,frame->underwater?1:0);
    glUniform1f(d->uniforms.vertical,1);
    TerrainFlagPose flags[DOLL_VISIBLE_CAP*2];
    unsigned flag_count=0;
    for(int i=0;draw_citizens&&i<d->count;i++) {
        const DollActor *a=d->actors+i;
        if (qlcg_doll_ref_equal(&tr->controlled_doll,&a->ref)) continue;
        glUniform3fv(d->uniforms.main_color,1,a->main);glUniform3fv(d->uniforms.trim_color,1,a->trim);
        glUniform3f(d->uniforms.actor,(float)((double)reg->center_x-tr->anchor_x)+a->x,a->y,(float)((double)reg->center_z-tr->anchor_z)+a->z);
        glUniform2f(d->uniforms.yaw,a->rotation[0],a->rotation[1]);
        glUniform1f(d->uniforms.scale,a->sample.scale);
        glUniformMatrix4fv(d->uniforms.bones,QLCG_DOLL_BONE_COUNT,GL_FALSE,d->poses[i]);
        glDrawElements(GL_TRIANGLES,qlcg_doll_model()->index_count,GL_UNSIGNED_INT,0);
        if (!a->held_flags || a->unconscious) continue;
        for (int hand=0;hand<2;hand++) if (a->held_flags&(1u<<hand)) {
            int arm=hand?DOLL_LEFT_ARM_BONE:DOLL_RIGHT_ARM_BONE;
            float wrist[3];
            qlcg_terrain_doll_bone_point(d->poses[i],arm+2,wrist);
            float c=a->rotation[0],s=a->rotation[1],scale=a->sample.scale;
            TerrainFlagPose *flag=&flags[flag_count++];
            *flag=(TerrainFlagPose){.wrist={
                (float)((double)reg->center_x-tr->anchor_x)+a->x+scale*(wrist[0]*c+wrist[2]*s),
                a->y+scale*wrist[1],
                (float)((double)reg->center_z-tr->anchor_z)+a->z+scale*(-wrist[0]*s+wrist[2]*c)},
                .scale=scale,.cos_yaw=c,.sin_yaw=s};
        }
    }
    if (avatar) draw_avatar(tr,reg,w,frame,d);
    if (flag_count) qlcg_terrain_flags_draw(tr,frame->vp,flags,flag_count,frame->sky.light_scale);
}

bool qlcg_terrain_doll_pose(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                            const TerrainDollRef *ref,float pose[5]) {
    const struct TerrainDolls *d=tr->dolls;
    if(!d||d->world!=w||d->region!=reg||!ref||!pose) return false;
    for(int i=0;i<d->count;++i) {
        const DollActor *a=d->actors+i;
        if(!qlcg_doll_ref_equal(ref,&a->ref)) continue;
        pose[0]=a->x;pose[1]=a->y;pose[2]=a->z;pose[3]=a->sample.yaw;
        QlcgDollBody body=a->sample.body;
        body.scale=a->sample.scale;
        pose[4]=qlcg_doll_body_height(body);
        return true;
    }
    return false;
}

uint64_t qlcg_terrain_dolls_revision(const TerrainRenderer *tr) {return tr->dolls?tr->dolls->revision:0;}

bool qlcg_terrain_dolls_watch_response(const TerrainRenderer *tr,const TerrainDollRef *resident,
                                        int *state,float position[3]) {
    const struct TerrainDolls *d=tr->dolls;
    if(!d||!resident->id) return false;
    for(int i=0;i<d->count;i++) {
        const DollActor *actor=&d->actors[i];
        const TerrainDollRef *ref=&actor->ref;
        if(!qlcg_doll_ref_equal(ref,resident)) continue;
        if(actor->sample.state<DOLL_STATE_APPROACH||actor->sample.state>DOLL_STATE_PATROL) return false;
        *state=actor->sample.state;
        position[0]=actor->x;position[1]=actor->y;position[2]=actor->z;
        return true;
    }
    return false;
}

bool qlcg_terrain_dolls_take_speech(TerrainRenderer *tr,QlcgDollSpeech *speech) {
    struct TerrainDolls *d=tr->dolls;
    if(!d||!d->speech_count) return false;
    *speech=d->speech[d->speech_head];
    d->speech_head=(d->speech_head+1)%DOLL_SPEECH_CAP;
    d->speech_count--;
    return true;
}

typedef struct { float min[3],max[3];bool used; } DollBoneBounds;

static bool doll_ray_slab(float p,float v,float lo,float hi,float *near_t,float *far_t) {
    float magnitude=fabsf(v);
    if (magnitude<1e-7f) return p>=lo && p<=hi;
    float inv=copysignf(1/fmaxf(magnitude,1e-7f),v);
    float a=(lo-p)*inv,b=(hi-p)*inv;
    *near_t=fmaxf(*near_t,fminf(a,b));
    *far_t=fminf(*far_t,fmaxf(a,b));
    return *near_t<=*far_t;
}

static const DollBoneBounds *bone_bounds(void) {
    static DollBoneBounds bounds[QLCG_DOLL_BONE_COUNT];
    static bool ready=false;
    if (!ready) {
        const QlcgDollModel *model=qlcg_doll_model();
        for (int i=0;i<model->vertex_count;i++) {
            const QlcgDollVertex *v=model->vertices+i;
            int joint=0;
            for (int k=1;k<4;k++) if (v->skin_weights[k]>v->skin_weights[joint]) joint=k;
            DollBoneBounds *b=bounds+v->skin_indices[joint];
            for (int k=0;k<3;k++) {
                b->min[k]=b->used?fminf(b->min[k],v->position[k]):v->position[k];
                b->max[k]=b->used?fmaxf(b->max[k],v->position[k]):v->position[k];
            }
            b->used=true;
        }
        ready=true;
    }
    return bounds;
}

static bool posed_hit(const float bones[],float scale,const float origin[3],const float ray[3],
                      float *distance,QlcgDollHitPart *part) {
    if (scale<=0) return false;
    const DollBoneBounds *bounds=bone_bounds();
    static const QlcgDollHitPart parts[QLCG_DOLL_BONE_COUNT]={
        DOLL_HIT_TORSO,DOLL_HIT_TORSO,DOLL_HIT_TORSO,DOLL_HIT_TORSO,DOLL_HIT_HEAD,DOLL_HIT_HEAD,DOLL_HIT_HEAD,
        DOLL_HIT_LEFT_HAND,DOLL_HIT_LEFT_HAND,DOLL_HIT_LEFT_HAND,DOLL_HIT_LEFT_HAND,
        DOLL_HIT_RIGHT_HAND,DOLL_HIT_RIGHT_HAND,DOLL_HIT_RIGHT_HAND,DOLL_HIT_RIGHT_HAND,
        DOLL_HIT_LEFT_LEG,DOLL_HIT_LEFT_LEG,DOLL_HIT_LEFT_FOOT,DOLL_HIT_LEFT_FOOT,
        DOLL_HIT_RIGHT_LEG,DOLL_HIT_RIGHT_LEG,DOLL_HIT_RIGHT_FOOT,DOLL_HIT_RIGHT_FOOT
    };
    bool found=false;
    for (int i=0;i<QLCG_DOLL_BONE_COUNT;i++) {
        if (!bounds[i].used) continue;
        const float *m=bones+16*i;
        float inverse[3][3],offset[3];
        qlcg_cross3(m+4,m+8,inverse[0]);qlcg_cross3(m+8,m,inverse[1]);qlcg_cross3(m,m+4,inverse[2]);
        float det=qlcg_dot3(m,inverse[0]);
        if (fabsf(det)<1e-8f) continue;
        for (int k=0;k<3;k++) offset[k]=origin[k]-scale*m[12+k];
        float low=0,high=*distance;
        bool inside=true;
        for (int k=0;k<3 && inside;k++) {
            float p=qlcg_dot3(offset,inverse[k])/(scale*det),v=qlcg_dot3(ray,inverse[k])/(scale*det);
            inside=doll_ray_slab(p,v,bounds[i].min[k]-.012f,bounds[i].max[k]+.012f,&low,&high);
        }
        if (inside && low<*distance) {found=true;*distance=low;*part=parts[i];}
    }
    return found;
}

bool qlcg_terrain_dolls_pick(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                             const float dir[3],float limit,bool strike,AimProbeResult *result) {
    const struct TerrainDolls *d=tr->dolls;
    if(!d||d->world!=w||d->region!=reg) return false;
    const DollActor *hit=NULL;float distance=limit;
    for(int i=0;i<d->count;i++) {
        const DollActor *a=d->actors+i;
        if (a->broken || (!w->opt.artificial_enabled && a->faction) || qlcg_doll_ref_equal(&tr->controlled_doll,&a->ref)) continue;
        float dx=tr->x-a->x,dz=tr->z-a->z,dy=tr->y-a->y;
        float c=a->rotation[0],s=a->rotation[1],low=0,high=distance;
        float scale=a->sample.scale;
        const float origin[3]={dx*c-dz*s,dy,dx*s+dz*c};
        const float ray[3]={dir[0]*c-dir[2]*s,dir[1],dir[0]*s+dir[2]*c};
        QlcgDollAction action=qlcg_doll_render_action(&a->sample);
        QlcgDollStride stride=a->sample.body.stride;
        bool young=(stride==QLCG_DOLL_STRIDE_CRAWL && action!=QLCG_DOLL_SLEEP) ||
                   (stride==QLCG_DOLL_STRIDE_TODDLE && a->sample.gait>0);
        const float (*bounds)[3]=a->seated?qlcg_doll_chair_bounds():
            young?qlcg_doll_stride_bounds(stride):qlcg_doll_action_bounds(action);
        float pad=fmaxf(0,a->sample.body.head-1)*.12f;
        bool intersects=true;
        for(int axis=0;axis<3 && intersects;axis++) {
            float minimum=(bounds[0][axis]-pad)*scale,maximum=(bounds[1][axis]+pad)*scale;
            intersects=doll_ray_slab(origin[axis],ray[axis],minimum,maximum,&low,&high);
        }
        if (!intersects || low>=distance) continue;
        if (strike) {
            if (posed_hit(d->poses[i],scale,origin,ray,&distance,&result->doll_part)) hit=a;
        } else {distance=low;hit=a;result->doll_part=DOLL_HIT_TORSO;}
    }
    if(!hit) return false;
    result->kind=AIM_HIT_DOLL;result->dist_m=distance;
    result->doll=hit->ref;
    result->lx=tr->x+dir[0]*distance;result->ly=tr->y+dir[1]*distance;result->lz=tr->z+dir[2]*distance;
    result->wx=reg->center_x+result->lx;result->wz=reg->center_z+result->lz;
    if (hit->name[0]) ui_u8_copy(result->title,sizeof(result->title),hit->name);
    else snprintf(result->title,sizeof(result->title),"%s · %08X",qlcg_i18n_content_text(hit->sample.type_name?hit->sample.type_name:"村民"),hit->sample.id);
    const QlcgDollType *type=hit->sample.type;
    const char *role=qlcg_caravan_role_key(hit->sample.role);
    const char *state=role && hit->sample.state==DOLL_STATE_SLEEP?qlcg_t("doll.state.campSleep"):
        qlcg_i18n_content_text(qlcg_doll_state_name(hit->sample.state));
    if (!role) role=qlcg_doll_job_key(hit->sample.role);
    if (hit->unconscious) state=qlcg_t("doll.wound.unconscious");
    const char *title=type && type->profession_group?qlcg_i18n_content_text(qlcg_doll_profession_name(type)):
        role?qlcg_t(role):qlcg_i18n_content_text(qlcg_doll_role_name(hit->sample.role));
    snprintf(result->detail1,sizeof(result->detail1),"%s · %s",title,state);
    snprintf(result->detail2,sizeof(result->detail2),"%s · %.1f m",hit->faction?qlcg_faction_display_name(hit->faction):qlcg_t("doll.independent"),distance);
    return true;
}

bool qlcg_terrain_dolls_probe(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                              const float dir[3],float limit,AimProbeResult *result) {
    return qlcg_terrain_dolls_pick(tr,reg,w,dir,limit,false,result);
}

static void head_anchor(const struct TerrainDolls *d,int i,const RegionData *reg,double *x,float *y,double *z) {
    const DollActor *a=d->actors+i;
    float p[3];
    qlcg_terrain_doll_bone_point(d->poses[i],6,p);
    *x=(double)reg->center_x+a->x+a->sample.scale*(p[0]*a->rotation[0]+p[2]*a->rotation[1]);
    *z=(double)reg->center_z+a->z+a->sample.scale*(-p[0]*a->rotation[1]+p[2]*a->rotation[0]);
    *y=a->y+a->sample.scale*p[1]+.18f;
}

void qlcg_terrain_doll_impact(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                              TerrainDollRef ref,int damage,bool numbers) {
    struct TerrainDolls *d=tr->dolls;
    if (!d || d->world!=w || d->region!=reg) return;
    for (int i=0;i<d->count;i++) if (qlcg_doll_ref_equal(&ref,&d->actors[i].ref)) {
        MacroWorld *home=NULL;int faction=-1;
        const QlcgDollLifeResident *r=qlcg_doll_resolve(w,ref,&home,&faction);
        DollActor *a=d->actors+i;
        if (r && r->combat.unconscious && !a->unconscious && !r->placed)
            qlcg_doll_life_set_pose(home,faction,ref.id,a->sample.x,a->sample.z,a->sample.yaw);
        qlcg_terrain_doll_health(a,r);
        a->broken=r==NULL;
        if (numbers || !r) {
            unsigned serial=d->next_impact++;
            struct DollImpact *e=d->impacts+serial%DOLL_IMPACT_CAP;
            head_anchor(d,i,reg,&e->x,&e->y,&e->z);
            e->damage=numbers?damage:0;e->broken=!r;e->start_ms=qlcg_time_ms();e->lane=(int)(serial%3)-1;
        }
        break;
    }
}

static bool marker_position(const float m[16],float x,float y,float z,TerrainDollMarker *out) {
    float w=m[3]*x+m[7]*y+m[11]*z+m[15];
    if (w<=.15f) return false;
    out->x=.5f+.5f*(m[0]*x+m[4]*y+m[8]*z+m[12])/w;
    out->y=.5f-.5f*(m[1]*x+m[5]*y+m[9]*z+m[13])/w;
    return out->x>=0 && out->x<=1 && out->y>=0 && out->y<=1;
}

int qlcg_terrain_doll_markers(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                              TerrainDollMarker markers[QLCG_DOLL_MARKERS_MAX]) {
    const struct TerrainDolls *d=tr->dolls;
    if (!d || d->world!=w || d->region!=reg) return 0;
    int count=0;
    for (int i=0;i<d->count && count<QLCG_DOLL_MARKERS_MAX;i++) {
        const DollActor *a=d->actors+i;
        if (!a->hit_capacity || a->broken) continue;
        double x,z;float y;
        head_anchor(d,i,reg,&x,&y,&z);
        TerrainDollMarker m={.grade=a->grade,.hit_fraction=1-(float)a->hit_spent/a->hit_capacity};
        if (marker_position(d->vp,(float)(x-tr->anchor_x),y,(float)(z-tr->anchor_z),&m)) markers[count++]=m;
    }
    double now=qlcg_time_ms();
    for (int i=0;i<DOLL_IMPACT_CAP && count<QLCG_DOLL_MARKERS_MAX;i++) {
        const struct DollImpact *e=d->impacts+i;
        float t=(float)((now-e->start_ms)/900.);
        if ((!e->damage && !e->broken) || t<0 || t>=1) continue;
        TerrainDollMarker m={.damage=e->damage,.progress=t,.lane=e->lane,.broken=e->broken};
        if (marker_position(d->vp,(float)(e->x-tr->anchor_x),e->y,(float)(e->z-tr->anchor_z),&m)) markers[count++]=m;
    }
    return count;
}

void qlcg_terrain_dolls_free(TerrainRenderer *tr) {
    if(!tr->dolls) return;
    qlcg_gl_delete_vertex_arrays(1,&tr->dolls->vao);
    GLuint buffers[2]={tr->dolls->vbo,tr->dolls->ebo};qlcg_gl_delete_buffers(2,buffers);
    qlcg_gl_delete_program(tr->dolls->program);free(tr->dolls);tr->dolls=NULL;
}

bool qlcg_terrain_dolls_near(const TerrainRenderer *tr,float reach) {
    const struct TerrainDolls *d=tr->dolls;
    return d && d->world && d->nearest_distance<=reach*reach;
}
