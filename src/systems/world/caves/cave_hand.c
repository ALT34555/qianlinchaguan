#include "cave_works_internal.h"
#include "systems/world/surface/surface_stream.h"
#include "cave_water.h"
#include "systems/world/world_infinite.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void qlcg_cave_hand_weights(const QlcgCave *c,float x,float y,float z,float *air,float *rock) {
    float sx=x-c->hand.x,sy=y-c->hand.y,sz=z-c->hand.z;
    if(sx<=-1||sx>=8||sy<=-1||sy>=8||sz<=-1||sz>=8)return;
    int ix=(int)floorf(sx),iy=(int)floorf(sy),iz=(int)floorf(sz);
    float fx=sx-ix,fy=sy-iy,fz=sz-iz;
    for(int k=0;k<2;k++)for(int j=0;j<2;j++)for(int i=0;i<2;i++){
        int a=ix+i,b=iy+j,d=iz+k;
        if((unsigned)a>=8 || (unsigned)b>=8 || (unsigned)d>=8)continue;
        int v=qlcg_cave_tile_value(c->hand.cells,a+8*(d+8*b));
        float weight=(i?fx:1-fx)*(j?fy:1-fy)*(k?fz:1-fz);
        if(v==1)*air+=weight;else if(v==2)*rock+=weight;
    }
}
bool qlcg_cave_work_near(const RegionData *reg,float x,float y,float z) {
    float cx,cz;const RegionData *c=qlcg_region_chunk_at(reg,x,z,&cx,&cz);
    if(!c || !c->caves)return false;
    for(int i=0;i<c->caves->count;i++){
        const QlcgCave *v=c->caves->caves+i;
        if(cx<v->min_x-1||cx>v->max_x+1||cz<v->min_z-1||cz>v->max_z+1||y<v->min_y-1||y>v->max_y+1)continue;
        if(v->kind==CAVE_KIND_HAND_EDIT) {
            int ix=(int)lroundf(cx-v->hand.x),iy=(int)lroundf(y-v->hand.y),iz=(int)lroundf(cz-v->hand.z);
            for(int b=iy-2;b<=iy+2;b++) for(int d=iz-2;d<=iz+2;d++) for(int a=ix-2;a<=ix+2;a++)
                if((unsigned)a<8&&(unsigned)b<8&&(unsigned)d<8 && qlcg_cave_tile_value(v->hand.cells,a+8*(d+8*b)))return true;
        } else if(qlcg_cave_base_at(c,cx,y,cz)>-1.5f) return true;
    }
    return false;
}

typedef struct {CaveTileKey key;int node,value;} NodeChange;
static int tile_coord(int x) { return (int)floor(x/8.0); }
bool qlcg_cave_hand_edit(MacroWorld *w,RegionData *reg,CavePoint p,bool fill,const CaveOccupant *occupant) {
    const float r=1.45f;
    if(!w || !reg || !isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z) ||
       fabsf(p.x)>100000000 || fabsf(p.z)>100000000 || p.y<QLCG_WORLD_MIN_Y+2 || p.y>QLCG_WORLD_MAX_Y-2)return false;
    double px=p.x,pz=p.z;
    MacroWorld *owner=qlcg_infinite_resolve(w,p.x,p.z,&px,&pz);
    if (!owner || qlcg_cave_work_protected(owner,(float)px,(float)pz,r+1)) return false;
    double ox=px-p.x,oz=pz-p.z;
    CaveWorks *e=owner->cave_works;
    NodeChange changes[64];CaveTileKey missing[8];int n=0,add=0;
    for(int z=(int)ceilf(p.z-r);z<=floorf(p.z+r);z++)for(int x=(int)ceilf(p.x-r);x<=floorf(p.x+r);x++){
        float dx=(float)(x-(double)p.x),dz=(float)(z-(double)p.z);
        float lx=(float)(x-(double)reg->center_x),lz=(float)(z-(double)reg->center_z),cx,cz;
        if(dx*dx+dz*dz>r*r)continue;
        if(qlcg_world_flat(owner) && (fabs(x+ox)>=owner->circumference*.5 || fabs(z+oz)>=qlcg_world_depth(owner)*.5))return false;
        const RegionData *chunk=qlcg_region_chunk_at(reg,lx,lz,&cx,&cz);
        if(!chunk)return false;
        float ground=qlcg_region_height_at(reg,lx,lz);
        if(!isfinite(ground))return false;
        float ceiling=fill?ground+CAVE_SURFACE_TOLERANCE:ground;
        int wx=(int)lround(qlcg_cave_wrap_x(owner,x+ox)),wz=(int)lround(z+oz);
        for(int y=(int)ceilf(p.y-r);y<=floorf(p.y+r);y++) {
            float dy=y-p.y;
            if(dx*dx+dy*dy+dz*dz>r*r || y>ceiling)continue;
            bool base_air=qlcg_cave_base_at(chunk,cx,(float)y,cz)>0;
            CaveTileKey key={tile_coord(wx),tile_coord(wz),tile_coord(y)};
            int index=wx-key.x*8+8*(wz-key.z*8+8*(y-key.y*8));
            int pos=e?qlcg_cave_tile_index(e,key):0;
            bool exists=e && pos<e->tile_count && !qlcg_cave_key_cmp(key,e->tiles[pos].key);
            int old=exists?qlcg_cave_tile_value(e->tiles[pos].cells,index):0;
            bool was_air=old?old==1:base_air;
            if(was_air==!fill)continue;
            int value=(base_air==!fill)?0:(fill?2:1);
            if(fill && occupant) {
                float gapx=(float)fabs(x-(double)occupant->x),gapz=(float)fabs(z-(double)occupant->z);
                if(gapx<1.35f && gapz<1.35f && y>occupant->feet-.85f && y<occupant->head+.85f)
                    return false;
            }
            if(n==(int)(sizeof(changes)/sizeof(*changes)))return false;
            changes[n++]=(NodeChange){key,index,value};
            if(!exists) {
                int k=0;while(k<add && qlcg_cave_key_cmp(missing[k],key))k++;
                if(k==add) {
                    if(add==(int)(sizeof(missing)/sizeof(*missing)))return false;
                    missing[add++]=key;
                }
            }
        }
    }
    if(!n)return false;
    if(!e){owner->cave_works=e=calloc(1,sizeof(*e));if(!e)return false;}
    if(e->tile_count+add>CAVE_TILE_LIMIT || !qlcg_cave_reserve((void**)&e->tiles,&e->tile_cap,e->tile_count+add,sizeof(*e->tiles)))return false;
    for(int i=0;i<add;i++){
        int pos=qlcg_cave_tile_index(e,missing[i]);
        memmove(e->tiles+pos+1,e->tiles+pos,(size_t)(e->tile_count-pos)*sizeof(*e->tiles));
        e->tiles[pos]=(CaveTile){.key=missing[i]};e->tile_count++;
    }
    for(int i=0;i<n;i++){
        NodeChange c=changes[i];int pos=qlcg_cave_tile_index(e,c.key);
        CaveTile *tile=e->tiles+pos;qlcg_cave_tile_set(tile,c.node,c.value);
    }
    for(int i=0;i<n;i++){
        int pos=qlcg_cave_tile_index(e,changes[i].key);
        if(pos<e->tile_count && !qlcg_cave_key_cmp(e->tiles[pos].key,changes[i].key) && !e->tiles[pos].used){
            e->tile_count--;memmove(e->tiles+pos,e->tiles+pos+1,(size_t)(e->tile_count-pos)*sizeof(*e->tiles));
        }
    }
    qlcg_cave_water_changed(owner);
    if (owner!=w) qlcg_cave_work_dirty(owner,(float)px-r,(float)pz-r,(float)px+r,(float)pz+r);
    qlcg_cave_work_dirty(w,p.x-r,p.z-r,p.x+r,p.z+r);
    return true;
}
