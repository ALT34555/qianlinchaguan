#include "terrain_water_mist.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

enum { MIST_RANGE=180 };

void qlcg_water_mist_collect(TerrainMistBatch *batch,const TerrainFrustum *frustum,const float camera[3],
    TerrainWaterImpact impact,float ox,float oz,uint32_t seed,TerrainMistSource source) {
    if(impact.strength<=0)return;
    impact.x+=ox;
    impact.z+=oz;
    float distance=hypotf(hypotf(impact.x-camera[0],impact.z-camera[2]),impact.y-camera[1]);
    if(distance>=MIST_RANGE || !qlcg_frustum_sphere(frustum,impact.x,impact.y+1.5f,impact.z,12.f))return;

    TerrainMistEmitter candidate={impact,distance,(qlcg_hash_u32(seed)&65535u)/65536.0f,source};
    int farthest=0;
    for(int i=0;i<batch->count;i++){
        TerrainMistEmitter *prior=batch->items+i;
        const TerrainWaterImpact *p=&prior->impact;
        float spacing=source==prior->source && source!=WATER_MIST_STREAM?2.5f:5.f;
        if(fabsf(impact.y-p->y)<2.f && hypotf(impact.x-p->x,impact.z-p->z)<spacing){
            if(source>prior->source || (source==prior->source && impact.strength>p->strength))
                *prior=candidate;
            return;
        }
        if(prior->distance>batch->items[farthest].distance)farthest=i;
    }
    if(batch->count<(int)(sizeof(batch->items)/sizeof(batch->items[0])))
        batch->items[batch->count++]=candidate;
    else if(distance<batch->items[farthest].distance)
        batch->items[farthest]=candidate;
}

static int back_to_front(const void *a,const void *b) {
    float x=((const TerrainMistEmitter *)a)->distance,y=((const TerrainMistEmitter *)b)->distance;
    return (x<y)-(x>y);
}

void qlcg_water_mist_draw(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float relative_mvp[16],
    TerrainMistBatch *batch) {
    if(!batch->count)return;
    qsort(batch->items,batch->count,sizeof(*batch->items),back_to_front);
    GLuint program=tr->water_mist_prog;
    qlcg_visual_bind(tr,program);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uMVP"),1,GL_FALSE,relative_mvp);
    glUniform1f(qlcg_gl_uniform(program,"uTime"),frame->time);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),frame->settings->weather_atmosphere?frame->weather.wind:0);
    glUniform1f(qlcg_gl_uniform(program,"uLight"),frame->sky.light_scale);
    glUniform1f(qlcg_gl_uniform(program,"uDaylight"),frame->sky.daylight);
    glUniform3fv(qlcg_gl_uniform(program,"uSunDir"),1,frame->sky.sun_dir);
    glUniform3fv(qlcg_gl_uniform(program,"uTint"),1,frame->sky.tint);
    glUniform3fv(qlcg_gl_uniform(program,"uFogColor"),1,frame->sky.horizon);
    glUniform2f(qlcg_gl_uniform(program,"uFogRange"),frame->fog[0],frame->fog[1]);
    GLint origin=qlcg_gl_uniform(program,"uOrigin"),flow=qlcg_gl_uniform(program,"uFlow");
    GLint shape=qlcg_gl_uniform(program,"uShape");
    glBindVertexArray(tr->weather_vao);
    glDepthMask(GL_FALSE);
    for(int i=0;i<batch->count;i++){
        const TerrainMistEmitter *a=batch->items+i;
        const TerrainWaterImpact *p=&a->impact;
        bool curtain=a->source==WATER_MIST_CURTAIN;
        float rise=qlcg_clampf(sqrtf(p->drop),.8f,curtain?2.7f:4.2f);
        float width=qlcg_clampf(p->half_width,.5f,curtain?10.f:6.f);
        float opacity=p->strength;
        if(a->source==WATER_MIST_STREAM)opacity=sqrtf(opacity);
        opacity*=1-qlcg_smoothf(105.f,MIST_RANGE,a->distance);
        glUniform3f(origin,p->x-frame->camera[0],p->y-frame->camera[1],p->z-frame->camera[2]);
        glUniform4f(flow,p->dx,p->dz,width,rise);
        glUniform3f(shape,a->seed,opacity,curtain?.4f:1.f);
        glDrawArrays(GL_TRIANGLES,0,6*32);
    }
    glDepthMask(GL_TRUE);
}
