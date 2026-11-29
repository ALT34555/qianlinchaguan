#ifndef QLCG_ROAD_TEXTURES_H
#define QLCG_ROAD_TEXTURES_H

#include "terrain3d/gl_loader.h"

typedef struct {
    GLuint color;
    GLuint normal;
} RoadTextures;

/* 须置零并在当前GL上下文调用 */
bool qlcg_road_textures_load(RoadTextures *textures, bool with_normal);
void qlcg_road_textures_release(RoadTextures *textures);

/* 调用前选定程序，负槽位跳过 */
void qlcg_road_textures_bind(const RoadTextures *textures, GLint color_uniform, GLint normal_uniform);

#endif
