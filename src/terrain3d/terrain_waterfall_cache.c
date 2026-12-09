#include "terrain_waterfall_mesh.h"
#include "systems/world/caves/cave_water.h"
#include "systems/world/world_infinite.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

int qlcg_waterfall_prepare(TerrainChunkGPU *gpu,const RegionData *c,bool cave) {
    const MacroWorld *w=c->water_world;
    if(!w || (!cave && c->water_form==WATER_FORM_DRY))return 0;
    uint32_t water=qlcg_cave_water_chunk_revision(c);
    uint32_t surface=qlcg_world_terrain_revision(w);
    if(w->planes){
        for(int corner=0;corner<4;corner++){
            double x=c->center_x+(corner&1?16:-16),z=c->center_z+(corner&2?16:-16);
            const MacroWorld *owner=qlcg_infinite_resolve(w,x,z,&x,&z);
            water=water*16777619u^qlcg_cave_water_revision(owner);
        }
    }
    if(!gpu->falls.ready || (cave && !gpu->falls.caves) || gpu->falls.water!=water ||
       gpu->falls.ice!=c->ice_revision || gpu->falls.mesh!=c->mesh_revision ||
       gpu->falls.surface!=surface || gpu->falls.delta!=w->delta_version){
        WaterfallMesh mesh={0};
        TerrainWaterImpact curtain_impacts[QLCG_CAVE_CHUNK_MAX]={0};
        float widths[QLCG_CAVE_CHUNK_MAX]={0};
        qlcg_waterfall_stream(&mesh,c);
        int stream_count=mesh.count;
        if(cave)for(int i=0;i<c->caves->count;i++){
            const QlcgCave *v=c->caves->caves+i;
            if(v->kind==CAVE_KIND_CURTAIN && i<QLCG_CAVE_CHUNK_MAX)
                widths[i]=qlcg_waterfall_curtain(&mesh,c,v,curtain_impacts+i);
        }
        int river_start=mesh.count;
        if(cave && c->caves->has_river)for(int i=0;i<c->caves->count;i++){
            const QlcgCave *v=c->caves->caves+i;
            if(v->landform==CAVE_FORM_RIVER)qlcg_cave_waterfalls(&mesh,c,v);
        }
        if(mesh.failed){free(mesh.vertices);return 0;}
        if(mesh.count || gpu->falls.vbo){
            bool fresh=!gpu->falls.vao;
            if(fresh){glGenVertexArrays(1,&gpu->falls.vao);glGenBuffers(1,&gpu->falls.vbo);}
            glBindVertexArray(gpu->falls.vao);glBindBuffer(GL_ARRAY_BUFFER,gpu->falls.vbo);
            glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)mesh.count*sizeof(*mesh.vertices),mesh.vertices,GL_STATIC_DRAW);
            if(fresh){
                glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(WaterfallVertex),0);
                glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(WaterfallVertex),(void *)offsetof(WaterfallVertex,across));
                glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(WaterfallVertex),(void *)offsetof(WaterfallVertex,air));
            }
        }
        free(mesh.vertices);
        gpu->falls.stream_count=stream_count;gpu->falls.river_count=mesh.count-river_start;gpu->falls.count=mesh.count;
        memcpy(gpu->falls.stream_impacts,mesh.stream_impacts,sizeof(mesh.stream_impacts));
        memcpy(gpu->falls.curtain_impacts,curtain_impacts,sizeof(curtain_impacts));
        memcpy(gpu->falls.widths,widths,sizeof(widths));
        gpu->falls.ice=c->ice_revision;gpu->falls.mesh=c->mesh_revision;gpu->falls.water=water;
        gpu->falls.surface=surface;gpu->falls.delta=w->delta_version;
        gpu->falls.caves=cave;gpu->falls.ready=true;
    }
    return cave?gpu->falls.count:gpu->falls.stream_count;
}
