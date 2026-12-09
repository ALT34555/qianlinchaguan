#include "terrain_camera.h"
#include "terrain_tools.h"
#include "terrain_settlement.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/ecology/decoration_collision.h"
#include "core/math_util.h"
#include <math.h>

static bool camera_blocked(const RegionData *reg,float x,float y,float z,float radius) {
    float air=qlcg_cave_air_at(reg,x,y,z);
    return !isfinite(air) || air<radius ||
           qlcg_region_blocked(reg,x,y-radius,z,2*radius,radius) ||
           qlcg_settlement_blocked(reg,x,y-radius,z,2*radius,radius);
}

float qlcg_terrain_camera_travel(const RegionData *reg,const float origin[3],const float offset[3]) {
    if (!reg) return 0;
    if (reg->stream && reg->stream->world && reg->stream->world->spirit_walk) return 1;
    float length=sqrtf(qlcg_dot3(offset,offset));
    int steps=(int)ceilf(length/.15f);
    for (int i=1;i<=steps;i++) {
        float t=(float)i/steps;
        if (camera_blocked(reg,origin[0]+offset[0]*t,origin[1]+offset[1]*t,origin[2]+offset[2]*t,.30f))
            return (float)(i-1)/steps;
    }
    return 1;
}

bool qlcg_terrain_view_camera(const TerrainRenderer *tr,const RegionData *reg,
                               const GameSettings *s,float position[3]) {
    position[0]=tr->x; position[1]=tr->y; position[2]=tr->z;
    if (s->camera_view==CAMERA_FIRST_PERSON || !reg) return false;
    bool shoulder=s->camera_view==CAMERA_SHOULDER;
    float back=shoulder ? 2.15f : 4.5f, side=shoulder ? .73f : 0;
    float sy=sinf(tr->yaw),cy=cosf(tr->yaw),cp=cosf(tr->pitch);
    const float arm[]={side*cy-back*sy*cp, (shoulder?.35f:.88f)-back*sinf(tr->pitch),
                       side*sy+back*cy*cp};
    float length=sqrtf(qlcg_dot3(arm,arm));
    float scale=qlcg_terrain_camera_travel(reg,position,arm);
    if (length*scale<.60f) return false;
    for (int i=0;i<3;i++) position[i]+=arm[i]*scale;
    return true;
}

void qlcg_terrain_camera_reticle(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                           const float fwd[3],const float right[3],const float up[3],
                           const float proj[16],float shake_x,float shake_y,const TerrainToolHit *aim) {
    tr->camera_reticle[0]=tr->camera_reticle[1]=.5f;
    tr->camera_reticle_visible=true;
    tr->camera_reticle_on_flag=aim && aim->kind==AIM_HIT_FLAG;
    if (!tr->external_camera) return;
    TerrainToolHit hit;
    if (!aim && tr->eng_tool==ENG_TOOL_NONE && qlcg_terrain_tool_target(tr,reg,w,QLCG_RETICLE_REACH,&hit))
        aim=&hit;
    float distance=aim && aim->kind!=AIM_HIT_NONE ? aim->distance : tr->aim.kind!=AIM_HIT_NONE ? tr->aim.dist_m : 24;
    float target[]={tr->x+fwd[0]*distance,tr->y+fwd[1]*distance,tr->z+fwd[2]*distance};
    if (tr->eng_tool!=ENG_TOOL_NONE && tr->has_hover) {
        target[0]=tr->hover_lx;target[1]=tr->hover_ly;target[2]=tr->hover_lz;
    }
    float camera[]={tr->frame_camera[0]+shake_x,tr->frame_camera[1]+shake_y,tr->frame_camera[2]};
    float delta[3];
    for (int i=0;i<3;i++) delta[i]=target[i]-camera[i];
    float depth=qlcg_dot3(delta,fwd);
    if (depth<=.15f) { tr->camera_reticle_visible=false; return; }
    tr->camera_reticle[0]=.5f+.5f*proj[0]*qlcg_dot3(delta,right)/depth;
    tr->camera_reticle[1]=.5f-.5f*proj[5]*qlcg_dot3(delta,up)/depth;
    if (tr->camera_reticle[0]<0 || tr->camera_reticle[0]>1 ||
        tr->camera_reticle[1]<0 || tr->camera_reticle[1]>1) {
        tr->camera_reticle_visible=false;
        return;
    }
    float length=sqrtf(qlcg_dot3(delta,delta));
    for (float t=.3f;t<fminf(length-.25f,8);t+=.25f) {
        float scale=t/length;
        if (camera_blocked(reg,camera[0]+delta[0]*scale,camera[1]+delta[1]*scale,
                          camera[2]+delta[2]*scale,.035f)) {
            tr->camera_reticle_visible=false;
            break;
        }
    }
}
