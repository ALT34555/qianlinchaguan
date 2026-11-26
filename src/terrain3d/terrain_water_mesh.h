#ifndef QLCG_TERRAIN_WATER_MESH_H
#define QLCG_TERRAIN_WATER_MESH_H

#include "terrain_view.h"
#include "terrain_types.h"

enum {
    WATER_GRID_N=CHUNK_CELLS+1,
    WATER_MAX_VERTS=WATER_GRID_N*WATER_GRID_N+4*CHUNK_CELLS*CHUNK_CELLS,
    WATER_MAX_INDICES=12*CHUNK_CELLS*CHUNK_CELLS
};

typedef struct {
    WaterVert vertices[WATER_MAX_VERTS];
    uint32_t water[WATER_MAX_INDICES],ice[WATER_MAX_INDICES];
    WaterMirrorPatch patches[WATER_MIRROR_TYPES];
    int vert_count,water_count,ice_count,stream_base_count;
} ChunkWaterMesh;

void qlcg_water_vertex_layout(void);
void qlcg_cave_water_draw_chunk(TerrainChunkGPU *gpu,const RegionData *c);
void qlcg_water_mesh_build(const RegionData *reg, ChunkWaterMesh *mesh);
void qlcg_water_mesh_upload(TerrainChunkGPU *gpu, const ChunkWaterMesh *mesh);
void qlcg_water_mesh_refresh_ice(TerrainChunkGPU *gpu, const RegionData *reg);

#endif
