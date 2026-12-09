#include "terrain_render_passes.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/caves/world_caves.h"
#include <math.h>

enum { TILES=5, SIDE=TILES*CHUNK_CELLS };

void qlcg_terrain_prepare_rain_roof(TerrainRenderer *tr,const RegionData *reg) {
    RegionStream *st=reg?reg->stream:NULL;
    if (!st) {tr->rain_roof.active=false;tr->rain_roof.valid=false;return;}
    int cx=reg->center_cx+(int)floorf((tr->frame_camera[0]+16)/32);
    int cz=reg->center_cz+(int)floorf((tr->frame_camera[2]+16)/32);
    bool dirty=!tr->rain_roof.valid || cx!=tr->rain_roof.cx || cz!=tr->rain_roof.cz;
    bool caves=false;
    const RegionData *chunks[TILES*TILES];
    for (int i=0;i<TILES*TILES;i++) {
        int x=cx+i%TILES-2,z=cz+i/TILES-2;
        const RegionChunkSlot *slot=st->slots+qlcg_stream_slot(x,z);
        const RegionData *c=slot->data;
        if (c && (c->center_cx!=x || c->center_cz!=z)) c=NULL;
        chunks[i]=c;
        uint64_t serial=c?slot->serial:0; uint32_t rev=c?c->mesh_revision:0;
        dirty|=tr->rain_roof.serial[i]!=serial || tr->rain_roof.revision[i]!=rev;
        tr->rain_roof.serial[i]=serial; tr->rain_roof.revision[i]=rev;
        if (c && c->caves) caves=true;
    }
    tr->rain_roof.active=caves;
    tr->rain_roof.valid=true; tr->rain_roof.cx=cx; tr->rain_roof.cz=cz;
    if (!caves || (!dirty && tr->rain_roof.texture)) return;
    float roof[SIDE*SIDE], minimum=INFINITY;
    for (int i=0;i<TILES*TILES;i++) {
        const RegionData *c=chunks[i];
        bool opening=c && c->caves && c->caves->has_cutout;
        int base_x=(i%TILES)*CHUNK_CELLS,base_z=(i/TILES)*CHUNK_CELLS;
        for (int z=0;z<CHUNK_CELLS;z++) for (int x=0;x<CHUNK_CELLS;x++) {
            float lx=2*x+1-CHUNK_SIZE*.5f,lz=2*z+1-CHUNK_SIZE*.5f;
            float h=opening?qlcg_cave_rain_surface(c,lx,lz):qlcg_region_height_at(c,lx,lz);
            float value=isfinite(h)?h:(float)QLCG_WORLD_MAX_Y;
            roof[(base_z+z)*SIDE+base_x+x]=value;
            minimum=fminf(minimum,value);
        }
    }
    tr->rain_roof.minimum=minimum;
    glActiveTexture(GL_TEXTURE0+5);
    if (!tr->rain_roof.texture) {
        glGenTextures(1,&tr->rain_roof.texture);
        glBindTexture(GL_TEXTURE_2D,tr->rain_roof.texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R32F,SIDE,SIDE,0,GL_RED,GL_FLOAT,roof);
    } else {
        glBindTexture(GL_TEXTURE_2D,tr->rain_roof.texture);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,SIDE,SIDE,GL_RED,GL_FLOAT,roof);
    }
    glActiveTexture(GL_TEXTURE0);
}
