#ifndef QLCG_TERRAIN_OUTLINE_H
#define QLCG_TERRAIN_OUTLINE_H

#include "terrain_visual.h"

typedef struct {
    GLuint vao;
    GLsizei count, instances;
    GLenum indices;
    float height;
    int category;
} TerrainOutlineMesh;

float qlcg_preview_breath(double elapsed_ms);
bool qlcg_terrain_outline_capture(TerrainRenderer *tr,const MacroWorld *world,const TerrainVisualFrame *frame,
    const TerrainToolHit *aim,const TerrainOutlineMesh *mesh,const float relative_mvp[16],double now);
void qlcg_terrain_outline_draw(TerrainRenderer *tr);
void qlcg_terrain_outline_free(TerrainRenderer *tr);

#endif
