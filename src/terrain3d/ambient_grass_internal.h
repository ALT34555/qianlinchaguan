/* 氛围草与草浪内部缓存 */
#ifndef QLCG_AMBIENT_GRASS_INTERNAL_H
#define QLCG_AMBIENT_GRASS_INTERNAL_H

#include "ambient_grass.h"

#define GRASS_DRAW_CAP 32768
#define GRASS_CACHE_STEP 8.0f
#define WAVE_CHUNKS 11
#define WAVE_MASK_SIZE (WAVE_CHUNKS * CHUNK_CELLS)
#define WAVE_NEAR_CAP 23000
#define WAVE_MID_CAP 18000
#define WAVE_MASK_UNIT 11

typedef struct {
    QlcgClimateSeason season;
    float phase, mean, moisture, amplitude, thermal_shift;
    bool saline;
} GrassClimate;

typedef struct {
    GrassClimate grass;
    float density, scale, cover, dry;
} GrassWaveClimate;

typedef struct {
    uint64_t serial, appearance;
    uint32_t mesh_revision;
    bool ready;
    uint8_t cover[CHUNK_CELLS * CHUNK_CELLS];
} GrassCoverTile;

typedef struct {
    GLuint texture, vbo[2], vao[2];
    QlcgGrassInstance *instances, *visible;
    const MacroWorld *world;
    const RegionStream *stream;
    uint64_t stream_identity;
    uint64_t revision;
    uint8_t cover[WAVE_MASK_SIZE * WAVE_MASK_SIZE];
    GrassCoverTile tiles[WAVE_CHUNKS * WAVE_CHUNKS];
    GrassWaveClimate climates[WAVE_CHUNKS * WAVE_CHUNKS];
    int cx, cz, day, forced, count[2], visible_count[2];
    double anchor_x, anchor_z;
    float x, z, distance;
    float view[16], camera[3];
    bool painted_cover, geometry_ready, view_ready;
} TerrainGrassWave;

typedef struct TerrainGrass {
    QlcgGrassMesh mesh;
    QlcgGrassInstance *instances;
    TerrainGrassWave *wave;
    uint64_t nearby_revision;
    const RegionStream *stream;
    uint64_t stream_identity;
    double anchor_x, anchor_z;
    float x, z, distance;
    int day, forced, count;
    bool shader_failed;
} TerrainGrass;

void qlcg_grass_sync_instances(TerrainGrass *grass, TerrainRenderer *tr, const RegionStream *st,
                               const MacroWorld *w, const float cam[3], float distance);
void qlcg_grass_wave_sync_cover(TerrainGrassWave *wave, const TerrainRenderer *tr,
                                const RegionStream *stream, const MacroWorld *w,
                                const float camera[3]);

#endif
