#include "terrain_water_mesh.h"
#include "terrain_waterfall_mesh.h"
#include "systems/world/caves/cave_water.h"
#include "core/math_util.h"
#include <stdlib.h>
#include <math.h>

typedef struct { WaterVert *v; int count,capacity; bool failed; } WetMesh;
typedef struct { float x,y,z,d,depth,fx,fz; } WetPoint;
static void triangle(WetMesh *m,WetPoint a,WetPoint b,WetPoint c,float salt) {
    if(m->failed)return;
    if(m->count+3>m->capacity){
        int cap=m->capacity?m->capacity*2:96;
        WaterVert *v=realloc(m->v,cap*sizeof(*v));
        if(!v){m->failed=true;return;}
        m->v=v;m->capacity=cap;
    }
    WetPoint p[]={a,b,c};
    for(int k=0;k<3;k++)m->v[m->count++]=(WaterVert){.x=p[k].x,.y=p[k].y,.z=p[k].z,.h_ground=p[k].y-p[k].depth,
        .flow_x=p[k].fx,.flow_z=p[k].fz,.ice_q=1,.still=1,.brine=salt};
}
static WetPoint mix_point(WetPoint a,WetPoint b,float t){
    return (WetPoint){.x=qlcg_lerpf(a.x,b.x,t),.y=qlcg_lerpf(a.y,b.y,t),.z=qlcg_lerpf(a.z,b.z,t),
        .depth=qlcg_lerpf(a.depth,b.depth,t),.fx=qlcg_lerpf(a.fx,b.fx,t),.fz=qlcg_lerpf(a.fz,b.fz,t)};
}
static int clip(WetPoint *in,int n,WetPoint *out) {
    int count=0;
    for(int i=0;i<n;i++){
        WetPoint a=in[i],b=in[(i+1)%n];
        if(a.d>=0)out[count++]=a;
        if((a.d>=0)!=(b.d>=0))out[count++]=mix_point(a,b,a.d/(a.d-b.d));
    }
    return count;
}
static void patch(WetMesh *m,WetPoint a,WetPoint b,WetPoint c,float salt){
    WetPoint p[]={a,b,c},q[5];int n=clip(p,3,q);
    for(int i=2;i<n;i++)triangle(m,q[0],q[i-1],q[i],salt);
}
static void plane(WetMesh *m,const RegionData *c,float level){
    if(level<c->caves->min_y || level>c->caves->max_y+1)return;
    WetPoint rows[2][33];float salt=0;const QlcgCave *sea=NULL;
    for(int i=0;i<c->caves->count;i++)if(c->caves->caves[i].kind==CAVE_KIND_SEA && fabsf(c->caves->caves[i].water_level-level)<.02f){salt=1;sea=c->caves->caves+i;}
    for(int j=0;j<=32;j++){
        WetPoint *row=rows[j%2],*prev=rows[1-j%2];
        for(int i=0;i<=32;i++){
            float x=i-16.f,z=j-16.f,bed=qlcg_region_height_at(c,x,z);
            float d=fminf(bed+.015f-level,qlcg_cave_cavity_at(c,x,level,z,NULL));
            if(d>0 && fabsf(qlcg_cave_water_plane_in_air(c,x,level,z)-level)>.04f)d=-d;
            row[i]=(WetPoint){.x=x,.y=level,.z=z,.d=d,.depth=1.1f};
            if(d>0)for(int k=0;k<c->caves->count;k++){
                const QlcgCave *v=c->caves->caves+k;
                float water;
                int at=qlcg_cave_river_section(v,x,level,z,&water);
                if(at<0)continue;
                const QlcgCaveSegment *s=v->segs+at;
                float speed=qlcg_cave_river_speed(s,qlcg_cave_river_feed(c,v));
                float px,pz,nx,nz;
                qlcg_cave_river_edge(s,0,&px,&pz,&nx,&nz);
                row[i].fx=-nz*speed;row[i].fz=nx*speed;
                break;
            }
            if(!i || !j)continue;
            int start=m->count;
            patch(m,prev[i-1],row[i-1],prev[i],salt);
            patch(m,prev[i],row[i-1],row[i],salt);
            if(sea)for(int k=start;k<m->count;k++){
                WaterVert *v=m->v+k;
                v->sea=1-qlcg_smoothf(1,19,hypotf(v->x-sea->portal_x[0],v->z-sea->portal_z[0]));
            }
        }
    }
}
static float cavity_surface(const RegionData *c,float x,float y,float z) {
    float air=qlcg_cave_cavity_at(c,x,y,z,NULL);
    float ground=qlcg_region_height_at(c,x,z);
    return fminf(air,ground+.045f-y);
}
static void river_surface(WetMesh *m,const RegionData *c,const QlcgCave *v,int at,float feed) {
    const QlcgCaveSegment *s=v->segs+at;
    const float width=s->water_half_width+.6f;
    int x0=qlcg_clampi((int)floorf(2*(fminf(s->ax,s->bx)-width)),-32,32);
    int x1=qlcg_clampi((int)ceilf(2*(fmaxf(s->ax,s->bx)+width)),-32,32);
    int z0=qlcg_clampi((int)floorf(2*(fminf(s->az,s->bz)-width)),-32,32);
    int z1=qlcg_clampi((int)ceilf(2*(fmaxf(s->az,s->bz)+width)),-32,32);
    if(x0==x1 || z0==z1)return;
    float px,pz,nx,nz;
    qlcg_cave_river_edge(s,0,&px,&pz,&nx,&nz);
    float speed=qlcg_cave_river_speed(s,feed);
    WetPoint rows[2][65];
    for(int j=z0;j<=z1;j++){
        WetPoint *row=rows[j&1],*prev=rows[(j+1)&1];
        for(int i=x0;i<=x1;i++){
            float x=i*.5f,z=j*.5f,y,floor,water;
            float d=qlcg_cave_river_surface(s,x,z,&y,&floor);
            if(d>=0){
                d=fminf(d,cavity_surface(c,x,y,z));
                if(d>0 && (qlcg_cave_river_section(v,x,y,z,&water)!=at ||
                           fabsf(qlcg_cave_water_plane_in_air(c,x,y,z)-y)>.04f))d=-d;
            }
            row[i+32]=(WetPoint){.x=x,.y=y,.z=z,.d=d,.depth=fmaxf(.1f,y-floor),.fx=-nz*speed,.fz=nx*speed};
            if(i==x0 || j==z0)continue;
            patch(m,prev[i+31],row[i+31],prev[i+32],0);
            patch(m,prev[i+32],row[i+31],row[i+32],0);
        }
    }
}
static void river_fall(WaterfallMesh *m,const RegionData *c,const QlcgCaveSegment *s,
                       float feed,bool edited,float seed) {
    float drop=s->water_a-s->water_b,width=s->water_half_width,half=CHUNK_SIZE*.5f;
    if(feed<.005f || drop<=0 || width<=0)return;
    if(fminf(s->ax,s->bx)-width>half || fmaxf(s->ax,s->bx)+width< -half ||
       fminf(s->az,s->bz)-width>half || fmaxf(s->az,s->bz)+width< -half)return;
    float run=hypotf(s->bx-s->ax,s->bz-s->az),length=hypotf(run,drop);
    int steps=(int)ceilf(2*length);
    WaterfallRow rows[2];
    float air[2][WATERFALL_LANES+1],strength=sqrtf(qlcg_clampf(feed*1.5f,0,1));
    for(int j=0;j<=steps;j++){
        int row=j&1;
        float t=(float)j/steps,x,z,nx,nz,speed=sqrtf(t);
        float y=qlcg_lerpf(s->water_a,s->water_b,t)+.025f;
        qlcg_cave_river_edge(s,t,&x,&z,&nx,&nz);
        if(run<.01f)nx=1;
        for(int i=0;i<=WATERFALL_LANES;i++){
            float side=2.f*i/WATERFALL_LANES-1,across=width*side;
            float px=x+nx*across,pz=z+nz*across;
            float sky,d=qlcg_cave_cavity_at(c,px,y,pz,&sky);
            d=fminf(d,qlcg_region_height_at(c,px,pz)+.045f-y);
            if(edited && d>0)d=fminf(d,y+.06f-qlcg_cave_water_plane_in_air(c,px,y,pz));
            air[row][i]=d;
            rows[row][i]=(WaterfallVertex){.x=px,.y=y,.z=pz,.across=across+seed,
                .travel=speed*length,.side=side,.strength=strength,
                .air=.18f+.70f*speed,.impact=qlcg_smoothf(.68f,1,t),
                .darkness=1-qlcg_clampf(sky,0,1)};
        }
        if(j)qlcg_waterfall_cave_strip(m,c,rows[1-row],rows[row],air[1-row],air[row]);
    }
}
void qlcg_cave_waterfalls(WaterfallMesh *m,const RegionData *c,const QlcgCave *v) {
    bool edited=qlcg_cave_river_edited(c,v);
    for(int i=0;i<v->seg_count;i++){
        const QlcgCaveSegment *s=v->segs+i;
        if(s->water_kind==CAVE_WATER_FALL)
            river_fall(m,c,s,qlcg_cave_river_fall_feed(c,v,i),edited,((v->id&255)+i)*.17f);
    }
}
static void river_mesh(WetMesh *m,const RegionData *c,const QlcgCave *v) {
    if(qlcg_cave_river_edited(c,v))return;
    float feed=qlcg_cave_river_feed(c,v);
    for(int i=0;i<qlcg_cave_water_segments(v);i++){
        const QlcgCaveSegment *s=v->segs+i;
        if(s->water_kind && s->water_kind!=CAVE_WATER_FALL)river_surface(m,c,v,i,feed);
    }
}
void qlcg_cave_water_draw_chunk(TerrainChunkGPU *gpu,const RegionData *c) {
    const MacroWorld *w=c->water_world;
    uint32_t rev=qlcg_cave_water_chunk_revision(c);
    uint32_t surface=qlcg_world_terrain_revision(w);
    if(!gpu->cave_water_ready || gpu->cave_water_revision!=rev || gpu->cave_water_surface!=surface || gpu->cave_water_delta!=w->delta_version){
        int cap=qlcg_cave_water_planes(c,NULL,0);float local[16],*levels=cap>16?malloc(cap*sizeof(float)):local;
        if(!levels)return;
        int n=qlcg_cave_water_planes(c,levels,cap);WetMesh mesh={0};
        for(int i=0;i<n;i++)plane(&mesh,c,levels[i]);
        for(int i=0;c->caves->has_river && i<c->caves->count;i++){
            const QlcgCave *v=c->caves->caves+i;
            if(v->landform==CAVE_FORM_RIVER || v->spring_outlet)river_mesh(&mesh,c,v);
        }
        if(levels!=local)free(levels);
        if(mesh.failed){free(mesh.v);return;}
        if(mesh.count){
            bool fresh=!gpu->cave_water_vao;
            if(fresh){glGenVertexArrays(1,&gpu->cave_water_vao);glGenBuffers(1,&gpu->cave_water_vbo);}
            glBindVertexArray(gpu->cave_water_vao);glBindBuffer(GL_ARRAY_BUFFER,gpu->cave_water_vbo);
            glBufferData(GL_ARRAY_BUFFER,mesh.count*sizeof(WaterVert),mesh.v,GL_DYNAMIC_DRAW);
            if(fresh)qlcg_water_vertex_layout();
        }
        free(mesh.v);
        gpu->cave_water_vertices=mesh.count;gpu->cave_water_ready=true;gpu->cave_water_revision=rev;
        gpu->cave_water_surface=surface;gpu->cave_water_delta=w->delta_version;
    }
    if(gpu->cave_water_vertices){glBindVertexArray(gpu->cave_water_vao);glDrawArrays(GL_TRIANGLES,0,gpu->cave_water_vertices);}
}
