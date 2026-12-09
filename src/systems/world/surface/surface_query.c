/* 区域高度、水深与释放 */
#include "systems/world/planet_macro.h"
#include "surface_internal.h"
#include "surface_stream.h"
#include "systems/world/ecology/ice_runtime.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_water.h"
#include "core/math_util.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <float.h>

float qlcg_chunk_water_vertex_flow(const RegionData *reg, int i, float *flow_scale) {
    float level=reg->water_levels[i],ground=reg->heights[i];
    bool wet=level>ground+.02f;
    if (flow_scale) *flow_scale=1.0f;
    if (reg->river_stations && (wet || flow_scale)) {
        RiverVertexFlow v=reg->river_stations[i];
        CaveReachWater water=qlcg_cave_reach_water_in_chunk(reg,v.station,v.supply);
        if (flow_scale) *flow_scale=sqrtf(water.flow);
        if (wet) level-=v.depth*(1-sqrtf(water.stage));
    }
    if (wet) return level;
    float depth=reg->shore_depth ? reg->shore_depth[i] : -.25f;
    return ground+fminf(0.0f,depth);
}

float qlcg_chunk_water_vertex(const RegionData *reg, int x, int z) {
    return qlcg_chunk_water_vertex_flow(reg,z*reg->width+x,NULL);
}

static float triangle_value(float a, float b, float c, float d, float x, float z) {
    if (x+z <= 1.0f) return a+(b-a)*x+(c-a)*z;
    return d+(c-d)*(1.0f-x)+(b-d)*(1.0f-z);
}

static float chunk_surface(const RegionData *reg, float lx, float lz, float *water, float *slope) {
    float half = (reg->width-1)*reg->step*0.5f;
    float u = (lx+half)/reg->step, v = (lz+half)/reg->step;
    int x = qlcg_clampi((int)floorf(u),0,reg->width-2);
    int z = qlcg_clampi((int)floorf(v),0,reg->height-2);
    float tx = qlcg_clampf(u-x,0,1), tz = qlcg_clampf(v-z,0,1);
    int ids[4] = {z*reg->width+x,z*reg->width+x+1,(z+1)*reg->width+x,(z+1)*reg->width+x+1};
    float h[4];
    for (int i = 0; i < 4; i++) h[i] = reg->heights[ids[i]];
    if (water) {
        float levels[4];
        for (int i = 0; i < 4; i++) levels[i] = qlcg_chunk_water_vertex_flow(reg,ids[i],NULL);
        *water=triangle_value(levels[0],levels[1],levels[2],levels[3],tx,tz);
    }
    if (slope) {
        float dx=tx+tz<=1 ? h[1]-h[0] : h[3]-h[2];
        float dz=tx+tz<=1 ? h[2]-h[0] : h[3]-h[1];
        *slope=hypotf(dx,dz)/reg->step;
    }
    return triangle_value(h[0],h[1],h[2],h[3],tx,tz);
}

float qlcg_region_height_at(const RegionData *reg, float lx, float lz) {
    float x,z;
    const RegionData *c = qlcg_region_chunk_at(reg,lx,lz,&x,&z);
    return c ? chunk_surface(c,x,z,NULL,NULL) : NAN;
}

float qlcg_region_slope_at(const RegionData *reg, float lx, float lz) {
    float x,z,slope=NAN;
    const RegionData *c=qlcg_region_chunk_at(reg,lx,lz,&x,&z);
    if (c) chunk_surface(c,x,z,NULL,&slope);
    return slope;
}

typedef struct { float x,z,h; } GroundVertex;

static float footprint_distance(GroundVertex p,int edge,float hx,float hz) {
    switch(edge) {
    case 0: return p.x+hx;
    case 1: return hx-p.x;
    case 2: return p.z+hz;
    default: return hz-p.z;
    }
}

static void ground_triangle(GroundVertex p[8],float hx,float hz,float slope,QlcgGroundProfile *out) {
    int count=3;
    for(int edge=0;edge<4 && count>=3;edge++) {
        GroundVertex next[8],a=p[count-1];
        float da=footprint_distance(a,edge,hx,hz);
        int n=0;
        for(int i=0;i<count;i++) {
            GroundVertex b=p[i];
            float db=footprint_distance(b,edge,hx,hz);
            if((da<0 && db>0) || (da>0 && db<0)) {
                float t=da/(da-db);
                next[n++]=(GroundVertex){a.x+t*(b.x-a.x),a.z+t*(b.z-a.z),a.h+t*(b.h-a.h)};
            }
            if(db>=0) next[n++]=b;
            a=b;da=db;
        }
        memcpy(p,next,(size_t)n*sizeof(*p));count=n;
    }
    float area=0;
    for(int i=1;i+1<count;i++)
        area+=(p[i].x-p[0].x)*(p[i+1].z-p[0].z)-(p[i].z-p[0].z)*(p[i+1].x-p[0].x);
    if(fabsf(area)<1e-7f) return;
    for(int i=0;i<count;i++) {
        out->low=fminf(out->low,p[i].h);
        out->high=fmaxf(out->high,p[i].h);
    }
    out->slope_squared=fmaxf(out->slope_squared,slope);
}

bool qlcg_region_ground_profile(const RegionData *reg,float x,float z,float half_x,float half_z,
                                float yaw,QlcgGroundProfile *out) {
    if(!reg || !out || !(half_x>0 && half_z>0) || !isfinite(half_x) || !isfinite(half_z) ||
       !isfinite(x) || !isfinite(z) || !isfinite(yaw)) return false;
    *out=(QlcgGroundProfile){.low=INFINITY,.high=-INFINITY};
    float c=cosf(yaw),s=sinf(yaw);
    float rx=fabsf(c)*half_x+fabsf(s)*half_z,rz=fabsf(s)*half_x+fabsf(c)*half_z;
    int west=0,east=0,north=0,south=0;
    if(reg->stream) {
        west=(int)floorf((x-rx+CHUNK_SIZE*.5f+.0001f)/CHUNK_SIZE);
        east=(int)ceilf((x+rx+CHUNK_SIZE*.5f-.0001f)/CHUNK_SIZE)-1;
        north=(int)floorf((z-rz+CHUNK_SIZE*.5f+.0001f)/CHUNK_SIZE);
        south=(int)ceilf((z+rz+CHUNK_SIZE*.5f-.0001f)/CHUNK_SIZE)-1;
    }
    for(int j=north;j<=south;j++) for(int i=west;i<=east;i++) {
        float ox=i*CHUNK_SIZE,oz=j*CHUNK_SIZE;
        const RegionData *chunk=qlcg_region_chunk_at(reg,ox,oz,NULL,NULL);
        if(!chunk || !chunk->heights || chunk->width<2 || chunk->height<2 || !(chunk->step>0)) return false;
        float step=chunk->step,span_x=(chunk->width-1)*step*.5f,span_z=(chunk->height-1)*step*.5f;
        float bound_x=reg->stream?CHUNK_SIZE*.5f:span_x,bound_z=reg->stream?CHUNK_SIZE*.5f:span_z;
        if(!reg->stream && (fabsf(x)+rx>span_x+.0001f || fabsf(z)+rz>span_z+.0001f)) return false;
        int x0=(int)floorf((fmaxf(x-rx-ox,-bound_x)+span_x)/step);
        int x1=(int)ceilf((fminf(x+rx-ox,bound_x)+span_x)/step);
        int z0=(int)floorf((fmaxf(z-rz-oz,-bound_z)+span_z)/step);
        int z1=(int)ceilf((fminf(z+rz-oz,bound_z)+span_z)/step);
        for(int iz=z0;iz<z1;iz++) for(int ix=x0;ix<x1;ix++) {
            if(ix<0 || iz<0 || ix>=chunk->width-1 || iz>=chunk->height-1) return false;
            GroundVertex corners[4];
            for(int v=0;v<4;v++) {
                int u=ix+(v&1),w=iz+(v>>1);
                float dx=ox+u*step-span_x-x,dz=oz+w*step-span_z-z;
                corners[v]=(GroundVertex){c*dx+s*dz,c*dz-s*dx,chunk->heights[w*chunk->width+u]};
                if(!isfinite(corners[v].h)) return false;
            }
            for(int side=0;side<2;side++) {
                GroundVertex p[8]={corners[side?3:0],corners[1],corners[2]};
                float dx=(p[1].h-p[0].h)/step,dz=(p[2].h-p[0].h)/step;
                ground_triangle(p,half_x,half_z,dx*dx+dz*dz,out);
            }
        }
    }
    return isfinite(out->low) && isfinite(out->high);
}

float qlcg_region_temperature_at(const RegionData *reg, float lx, float lz) {
    float x,z;
    const RegionData *c=qlcg_region_chunk_at(reg,lx,lz,&x,&z);
    if (!c || !c->temperatures || c->width<=0 || c->height<=0 || c->step<=0) return NAN;
    int gx=qlcg_clampi((int)lroundf(x/c->step+(c->width-1)*.5f),0,c->width-1);
    int gz=qlcg_clampi((int)lroundf(z/c->step+(c->height-1)*.5f),0,c->height-1);
    return c->temperatures[gz*c->width+gx];
}

float qlcg_region_water_at(const RegionData *reg, float lx, float lz) {
    float x,z;
    const RegionData *c = qlcg_region_chunk_at(reg,lx,lz,&x,&z);
    if (!c) return NAN;
    if (c->water_form == WATER_FORM_DRY) return -1e9f;
    float wl;
    float h=chunk_surface(c,x,z,&wl,NULL);
    return wl > h+0.02f ? wl : -1e9f;
}

/* 释放 3D 山川区域 */
void qlcg_region_free(RegionData *reg) {
    if (!reg) return;
    qlcg_region_stream_free(reg->stream);
    for (int i = 0; i < MAX_UNDO_STEPS; i++) {
        free(reg->undo_stack[i].lake_stroke);
        free(reg->undo_stack[i].heights);
        free(reg->undo_stack[i].water_levels);
        free(reg->undo_stack[i].desert);
        free(reg->undo_stack[i].forest);
    }
    free(reg->heights);
    free(reg->water_levels);
    free(reg->river_stations);
    free(reg->shore_depth);
    free(reg->coast_material);
    free(reg->ice_bottom);
    free(reg->ice_coverage);
    qlcg_ice_chunk_free(reg->ice);
    reg->ice = NULL;
    qlcg_chunk_caves_free(reg->caves);
    reg->caves = NULL;
    free(reg->flow_x);
    free(reg->flow_z);
    free(reg->water_kind);
    free(reg->river_sediment);
    free(reg->water_fresh);
    free(reg->source_effects);
    free(reg->temperatures);
    free(reg->wetness);
    free(reg->desert);
    free(reg->forest);
    free(reg->aridities);
    free(reg->uplifts);
    free(reg->colors);
    free(reg->trees);
    free(reg->rocks);
    free(reg->grass);
    free(reg);
}

