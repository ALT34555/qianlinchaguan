/* 画卷光影内部状态与接口 */
#ifndef QLCG_TERRAIN_VISUAL_INTERNAL_H
#define QLCG_TERRAIN_VISUAL_INTERNAL_H

#include "terrain_visual.h"
#include "paint_clouds.h"

enum {
    PU_PAINTPALETTE, PU_PAINTPAPER, PU_PAINTSKY, PU_PAINTSNOW, PU_PAINTSNOWFAR, PU_PAINTFOG,
    PU_VP, PU_EYE, PU_VIEWPORT, PU_FOGRANGE, PU_PALETTE, PU_PIGMENT, PU_INK, PU_BASEY,
    PU_SNOWAMT, PU_WET, PU_HAZE, PU_DUST, PU_SKYTINT, PU_DAYLIGHT, PU_DETAIL,
    PU_TIME, PU_UNDERWATER, PU_WATERFOG,
    PU_BOUNDARY, PU_BOUNDARYORIGIN, PU_BOUNDARYSIZE, PU_BOUNDARYGUARD, PU_COUNT
};
typedef struct { GLuint program;GLint location[PU_COUNT]; } PaintBindings;
enum {
    PE_TEX, PE_DEPTH, PE_TERRAIN, PE_PROJECTION, PE_PALETTE, PE_TEXEL, PE_CLIPRANGE,
    PE_EDGERANGE, PE_STRENGTH, PE_WASH, PE_LINEWIDTH, PE_INK, PE_INKDEEP, PE_COUNT
};
typedef struct { float a[3], b[3], style[3]; } PaintStroke;
typedef struct {
    GLuint programs[QL_VIS_COUNT], sky, edge, stroke, vao, stroke_vao, stroke_vbo;
    GLuint fbo, color, depth, terrain, ms_fbo, ms_color, ms_depth, ms_terrain;
    GLint output, viewport[4], depth_func;
    int width, height, samples, requested_samples, stroke_count;
    PaintStroke *strokes;
    PaintBindings bindings[QL_VIS_COUNT+2];
    GLint edge_loc[PE_COUNT];
    GLuint boundary;
    unsigned char boundary_data[QLCG_STREAM_CAP];
    float boundary_origin[2];
    uint64_t revision,mesh;
    double anchor_x, anchor_z;
    int center_x, center_z;
    bool ready, failed, drawing;
} PaintVisual;

typedef struct {
    GLuint fbo, texture;
    float vp[16], sun[3], right[3];
    double target[3], center[3];
    bool valid;
} ShadowCascade;

typedef struct {
    GLuint fbo, texture, program, vao, instances;
    float area[3];
    uint64_t revision;
    bool failed;
} PlantShadowMask;

typedef struct {
    ShadowCascade distant, nearby, terrain_macro;
    PlantShadowMask contacts;
    GLuint terrain, plant, building, sprites;
    uint64_t revision, props, mesh, macro_revision, macro_mesh;
    uint32_t settlements;
    double anchor_x, anchor_z, macro_anchor_x, macro_anchor_z;
    float center[2];
    float time, macro_half;
    int distance, vegetation, detail, form;
    bool wind, failed;
} LightVisual;

typedef struct {
    GLuint texture;
    const MacroWorld *world,*owner;
    const TerritoryFaction *faction;
    uint32_t revision,claims,owner_revision,owner_claims;
    int cx,cz,side;
    uint8_t *pixels;
} BuildZoneTexture;

struct TerrainVisual {
    BuildZoneTexture build_zones;
    PaintVisual paint;
    LightVisual light;
    TerrainVisualFrame frame;
    PaintClouds *clouds;
};

void qlcg_visual_paint_boundary_prepare(TerrainRenderer *tr,const RegionData *reg);

#endif
