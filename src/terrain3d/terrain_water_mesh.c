#include "terrain_water_mesh.h"
#include "systems/world/cave_water.h"
#include "terrain_ice_cells.h"
#include "systems/world/surface_internal.h"
#include "core/math_util.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static float wet_neighbor(const RegionData *reg,int i,float center) {
    return reg->water_levels[i]>reg->heights[i]+.02f?reg->water_levels[i]:center;
}
static void build_water_verts(const RegionData *reg,ChunkWaterMesh *mesh) {
    enum { N = CHUNK_CELLS + 1 };
    WaterVert *wv=mesh->vertices;
    WaterMirrorPatch *patches=mesh->patches;
    float low[WATER_MIRROR_TYPES],high[WATER_MIRROR_TYPES];
    int count[WATER_MIRROR_TYPES]={0};
    int wet_count[WATER_MIRROR_TYPES]={0};
    memset(patches,0,sizeof(mesh->patches));
    for(int k=0;k<WATER_MIRROR_TYPES;k++) {
        low[k]=INFINITY;
        high[k]=-INFINITY;
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        int src = (z+1) * reg->width + x+1, dst = z*N+x;
        float lx = x*reg->step - CHUNK_SIZE*0.5f;
        float lz = z*reg->step - CHUNK_SIZE*0.5f;
        wv[dst].x = lx;
        wv[dst].z = lz;
        wv[dst].y = qlcg_chunk_water_vertex(reg,x+1,z+1);
        wv[dst].h_ground = reg->heights[src];
        wv[dst].flow_x = reg->flow_x ? reg->flow_x[src] : 0.0f;
        wv[dst].flow_z = reg->flow_z ? reg->flow_z[src] : 0.0f;
        if(reg->river_stations){
            RiverVertexFlow station=reg->river_stations[src];
            float residual=qlcg_cave_reach_water_in_chunk(reg,station.station,station.supply).flow;
            wv[dst].flow_x*=sqrtf(residual);wv[dst].flow_z*=sqrtf(residual);
        }
        wv[dst].fall = 0;
        if(reg->water_kind && (reg->water_kind[src]==WATER_KIND_FALL || reg->water_kind[src]==WATER_KIND_RIVER)) {
            float fx=wv[dst].flow_x,fz=wv[dst].flow_z,speed=fmaxf(.01f,hypotf(fx,fz));
            float gx=(reg->heights[src+1]-reg->heights[src-1])/(2*reg->step);
            float gz=(reg->heights[src+reg->width]-reg->heights[src-reg->width])/(2*reg->step);
            float level=wv[dst].y;
            float wx=(wet_neighbor(reg,src+1,level)-wet_neighbor(reg,src-1,level))/(2*reg->step);
            float wz=(wet_neighbor(reg,src+reg->width,level)-wet_neighbor(reg,src-reg->width,level))/(2*reg->step);
            float grade=fminf(-(gx*fx+gz*fz)/speed,-(wx*fx+wz*fz)/speed);
            grade=fmaxf(grade,fminf(hypotf(gx,gz),hypotf(wx,wz)));
            wv[dst].fall=qlcg_smoothf(.4f,1.1f,grade);
        }
        wv[dst].ice_h = reg->ice ? reg->ice->h[src] : 0.0f;
        wv[dst].ice_q = reg->ice ? reg->ice->q[src] : 1.0f;
        wv[dst].ice_cover = reg->ice_coverage ? reg->ice_coverage[src] : 0.0f;
        SourceWaterEffects effects=reg->source_effects?reg->source_effects[src]:(SourceWaterEffects){0};
        wv[dst].brine=effects.salt==255?1.0f:0.0f;
        wv[dst].spring=effects.spring/255.0f;
        wv[dst].source_material=(float)effects.material;
        wv[dst].source_foam=effects.foam/255.0f;
        if(reg->caves && reg->caves->has_river && wv[dst].y>wv[dst].h_ground+.02f){
            float wake=qlcg_cave_river_wake(reg,lx,wv[dst].y,lz,&wv[dst].flow_x,&wv[dst].flow_z);
            wv[dst].source_foam=fmaxf(wv[dst].source_foam,wake);
        }
        const uint8_t *coast=reg->coast_material?reg->coast_material+src*3:NULL;
        wv[dst].coast_mud=coast?coast[0]/255.0f:0;
        wv[dst].coast_sand=coast?coast[1]/255.0f:0;
        wv[dst].coast_rock=coast?coast[2]/255.0f:0;
        int kind=reg->water_kind?reg->water_kind[src]:WATER_KIND_DRY;
        wv[dst].sea=kind==WATER_KIND_SEA;
        wv[dst].still=kind==WATER_KIND_LAKE||kind==WATER_KIND_STATIC;
        wv[dst].river=kind==WATER_KIND_RIVER;
        wv[dst].sediment=reg->river_sediment?reg->river_sediment[src]/255.0f:0;
        if(wv[dst].y<=wv[dst].h_ground+.02f||kind==WATER_KIND_FALL||
           kind==WATER_KIND_DRY||wv[dst].fall>.12f) continue;
        int family=effects.material?WATER_MIRROR_POOL:wv[dst].sea?WATER_MIRROR_SEA:
            wv[dst].still?WATER_MIRROR_STILL:WATER_MIRROR_RIVER;
        int k=family-1;
        wet_count[k]++;
        if(wv[dst].ice_cover>=.5f) continue;
        patches[k].x+=lx;
        patches[k].y+=wv[dst].y;
        patches[k].z+=lz;
        low[k]=fminf(low[k],wv[dst].y);
        high[k]=fmaxf(high[k],wv[dst].y);
        count[k]++;
    }
    for(int k=0;k<WATER_MIRROR_TYPES;k++) {
        if(count[k]<6||count[k]*2<wet_count[k]||high[k]-low[k]>.42f) continue;
        float scale=1.0f/count[k];
        patches[k].x*=scale;
        patches[k].y*=scale;
        patches[k].z*=scale;
        patches[k].area=count[k]*reg->step*reg->step;
    }
}

static float water_edge_depth(const WaterVert *v) {
    return v->y-v->h_ground-.02f;
}

/* 共享边使用固定插值方向 */
static uint32_t water_crossing(ChunkWaterMesh *mesh,uint32_t a,uint32_t b) {
    if(a>b) { uint32_t swap=a; a=b; b=swap; }
    const WaterVert *p=&mesh->vertices[a],*q=&mesh->vertices[b];
    float da=water_edge_depth(p),db=water_edge_depth(q);
    float t=da/(da-db);
    WaterVert v;
    float left[sizeof(WaterVert)/sizeof(float)],right[sizeof(WaterVert)/sizeof(float)];
    memcpy(left,p,sizeof(v));
    memcpy(right,q,sizeof(v));
    for(size_t k=0;k<sizeof(left)/sizeof(left[0]);k++)
        left[k]=qlcg_lerpf(left[k],right[k],t);
    memcpy(&v,left,sizeof(v));
    v.y=v.h_ground+.02f;
    const WaterVert *wet=da>0?p:q;
    v.sea=wet->sea;
    v.still=wet->still;
    v.river=wet->river;
    v.source_material=wet->source_material;
    uint32_t idx=mesh->vert_count++;
    mesh->vertices[idx]=v;
    return idx;
}

static void clip_water_triangle(ChunkWaterMesh *mesh,const uint32_t tri[3],
                                uint32_t *indices,int *count) {
    bool wet[3];
    for(int i=0;i<3;i++) wet[i]=water_edge_depth(&mesh->vertices[tri[i]])>0;
    uint32_t polygon[4];
    int n=0;
    for(int i=0;i<3;i++) {
        int next=(i+1)%3;
        if(wet[i]) polygon[n++]=tri[i];
        if(wet[i]!=wet[next]) polygon[n++]=water_crossing(mesh,tri[i],tri[next]);
    }
    for(int i=1;i+1<n;i++) {
        indices[(*count)++]=polygon[0];
        indices[(*count)++]=polygon[i];
        indices[(*count)++]=polygon[i+1];
    }
}

void qlcg_water_mesh_build(const RegionData *reg,ChunkWaterMesh *mesh) {
    mesh->vert_count=WATER_GRID_N*WATER_GRID_N;
    mesh->water_count=mesh->ice_count=mesh->stream_base_count=0;
    build_water_verts(reg,mesh);
    for(int z=0;z<CHUNK_CELLS;z++) for(int x=0;x<CHUNK_CELLS;x++) {
        if(!qlcg_cell_is_wet(reg,x,z)) continue;
        uint32_t a=z*WATER_GRID_N+x,b=a+WATER_GRID_N;
        const uint32_t triangles[2][3]={{a,b,a+1},{a+1,b,b+1}};
        bool ice=qlcg_cell_draws_ice(reg,x,z);
        bool stream=false;
        if(reg->has_source_drop && reg->water_kind){
            int cell=(z+1)*reg->width+x+1;
            for(int corner=0;corner<4 && !stream;corner++){
                int id=cell+(corner/2)*reg->width+corner%2;
                int kind=reg->water_kind[id];
                stream=kind==WATER_KIND_FALL || (kind==WATER_KIND_RIVER && reg->river_stations && reg->river_stations[id].station.source>0);
            }
        }
        int first=mesh->water_count;
        for(int k=0;k<2;k++) {
            const uint32_t *tri=triangles[k];
            if(!ice) {
                clip_water_triangle(mesh,tri,mesh->water,&mesh->water_count);
                continue;
            }
            int start=mesh->ice_count;
            clip_water_triangle(mesh,tri,mesh->ice,&mesh->ice_count);
            if(mesh->vertices[tri[0]].ice_cover<.5f || mesh->vertices[tri[1]].ice_cover<.5f ||
               mesh->vertices[tri[2]].ice_cover<.5f) {
                int count=mesh->ice_count-start;
                memcpy(mesh->water+mesh->water_count,mesh->ice+start,(size_t)count*sizeof(uint32_t));
                mesh->water_count+=count;
            }
        }
        if(stream && mesh->water_count>first){
            int used=mesh->water_count-first;
            mesh->stream_base_count+=used;
            memmove(mesh->water+WATER_MAX_INDICES-mesh->stream_base_count,mesh->water+first,used*sizeof(*mesh->water));
            mesh->water_count=first;
        }
    }
    if(mesh->stream_base_count){
        memmove(mesh->water+mesh->water_count,mesh->water+WATER_MAX_INDICES-mesh->stream_base_count,
                mesh->stream_base_count*sizeof(*mesh->water));
        mesh->water_count+=mesh->stream_base_count;
    }
}

void qlcg_water_vertex_layout(void) {
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,1,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(3*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(4*sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(6*sizeof(float)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(7*sizeof(float)));
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5,1,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(8*sizeof(float)));
    glEnableVertexAttribArray(6);
    glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(9*sizeof(float)));
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7,4,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)(10*sizeof(float)));
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8,3,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)offsetof(WaterVert,coast_mud));
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9,4,GL_FLOAT,GL_FALSE,sizeof(WaterVert),(void *)offsetof(WaterVert,sea));
}

void qlcg_water_mesh_upload(TerrainChunkGPU *gpu,const ChunkWaterMesh *mesh) {
    bool first_upload = !gpu->water_vao;
    if (first_upload) {
        glGenVertexArrays(1, &gpu->water_vao);
        glGenBuffers(1, &gpu->water_vbo);
        glGenBuffers(1, &gpu->water_ebo);
    }
    glBindVertexArray(gpu->water_vao);
    glBindBuffer(GL_ARRAY_BUFFER,gpu->water_vbo);
    int vertices=mesh->water_count||mesh->ice_count?mesh->vert_count:0;
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)vertices*sizeof(WaterVert),
                 vertices?mesh->vertices:NULL,GL_STATIC_DRAW);
    if(first_upload)qlcg_water_vertex_layout();
    if(!gpu->ice_ebo) glGenBuffers(1,&gpu->ice_ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu->ice_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)mesh->ice_count*sizeof(uint32_t),
                 mesh->ice,GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,gpu->water_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)mesh->water_count*sizeof(uint32_t),
                 mesh->water,GL_STATIC_DRAW);
    gpu->ice_idx_count=mesh->ice_count;
    gpu->water_idx_count=mesh->water_count;
    gpu->stream_base_count=mesh->stream_base_count;
    memcpy(gpu->water_patches,mesh->patches,sizeof(gpu->water_patches));
}

void qlcg_water_mesh_refresh_ice(TerrainChunkGPU *gpu,const RegionData *reg) {
    static ChunkWaterMesh mesh;
    qlcg_water_mesh_build(reg,&mesh);
    qlcg_water_mesh_upload(gpu,&mesh);
    gpu->ice_rev=reg->ice_revision;
    gpu->river_revision=qlcg_cave_water_chunk_revision(reg);
}
