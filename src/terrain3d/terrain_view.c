/* 山川资源：上下文、实例布局与上传入口 */
#include "terrain_view.h"
#include "terrain_roads.h"
#include "ambient_grass.h"
#include "terrain_settlement.h"
#include "terrain_dolls.h"
#include "terrain_tools.h"
#include "terrain_farms.h"
#include "terrain_visual.h"
#include "terrain_outline.h"
#include "water_reflection.h"
#include "terrain_types.h"
#include "terrain_visibility.h"
#include "ground_detail.h"
#include "../core/math_util.h"
#include "../core/measurements.h"
#include "../core/dev_tools.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include "terrain_shaders.h"
#include "terrain_waterfall_shaders.h"
#include "terrain_water_mist_shaders.h"
#include "../systems/world/model/plant_material.h"
#include "../systems/world/model/rocks/rock_material.h"
#include "../systems/world/model/rocks/cliffs/cliff_rock.h"
#include "../systems/world/model/buildings/flag_model.h"

static void setup_instanced_vao(GLuint *vao, GLuint *vbo, GLuint *ebo, GLuint *inst_vbo,
                                const PropMeshVert *verts, int vcnt,
                                const uint16_t *indices, int icnt) {
    glGenVertexArrays(1, vao);
    glGenBuffers(1, vbo);
    glGenBuffers(1, ebo);
    glGenBuffers(1, inst_vbo);

    glBindVertexArray(*vao);
    glBindBuffer(GL_ARRAY_BUFFER, *vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vcnt * (int)sizeof(PropMeshVert)), verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, *ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(icnt * (int)sizeof(uint16_t)), indices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PropMeshVert), (void *)0);

    glBindBuffer(GL_ARRAY_BUFFER, *inst_vbo);

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(PropInstGPU), (void *)offsetof(PropInstGPU, x));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(PropInstGPU), (void *)offsetof(PropInstGPU, sx));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(PropInstGPU), (void *)offsetof(PropInstGPU, rot));
    glVertexAttribDivisor(4, 1);

    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 3, GL_FLOAT, GL_FALSE, sizeof(PropInstGPU), (void *)offsetof(PropInstGPU, r));
    glVertexAttribDivisor(5, 1);
}

void qlcg_far_vao(GLuint vao,GLuint mesh,GLuint indices,GLuint instance) {
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,mesh);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indices);
    glEnableVertexAttribArray(0);glVertexAttribDivisor(0,0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,4*sizeof(float),0);
    glEnableVertexAttribArray(6);glVertexAttribDivisor(6,0);
    glVertexAttribPointer(6,2,GL_FLOAT,GL_FALSE,4*sizeof(float),(void*)(2*sizeof(float)));
    const GLuint attributes[6]={1,2,3,4,5,7};
    const GLint sizes[6]={3,2,4,1,1,1};
    const size_t offsets[6]={offsetof(FarPropInst,x),offsetof(FarPropInst,w),offsetof(FarPropInst,u0),
        offsetof(FarPropInst,rot),offsetof(FarPropInst,shade),offsetof(FarPropInst,birth)};
    glBindBuffer(GL_ARRAY_BUFFER,instance);
    for(int i=0;i<6;i++) {
        glEnableVertexAttribArray(attributes[i]);glVertexAttribDivisor(attributes[i],1);
        glVertexAttribPointer(attributes[i],sizes[i],GL_FLOAT,GL_FALSE,sizeof(FarPropInst),(void*)offsets[i]);
    }
}

/* 远景贴图 VAO：Corner+Dir+实例 */
static void setup_far_vao(GLuint *vao, GLuint *vbo, GLuint *ebo, GLuint *inst,
                          const float *verts, int vcount, const uint16_t *indices, int icount) {
    glGenVertexArrays(1, vao);
    glGenBuffers(1, vbo);
    glGenBuffers(1, ebo);
    glGenBuffers(1, inst);
    glBindVertexArray(*vao);
    glBindBuffer(GL_ARRAY_BUFFER, *vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)vcount * 4u * sizeof(float)),
                 verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, *ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)((size_t)icount * sizeof(uint16_t)),
                 indices, GL_STATIC_DRAW);
    qlcg_far_vao(*vao,*vbo,*ebo,*inst);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(64*sizeof(FarPropInst)),NULL,GL_DYNAMIC_DRAW);
    glBindVertexArray(0);
}

/* 旗帜实例布局：顶点材质槽/风摆+实例双色 */
static void setup_flag_vao(TerrainRenderer *tr, const FlagMesh *mesh) {
    glGenVertexArrays(1, &tr->flag_vao);
    glGenBuffers(1, &tr->flag_vbo);
    glGenBuffers(1, &tr->flag_ebo);
    glGenBuffers(1, &tr->flag_inst_vbo);

    glBindVertexArray(tr->flag_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->flag_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)mesh->vcount * sizeof(FlagMeshVert)),
                 mesh->verts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, tr->flag_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)((size_t)mesh->icount * sizeof(uint16_t)),
                 mesh->indices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(FlagMeshVert), (void *)offsetof(FlagMeshVert, px));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(FlagMeshVert), (void *)offsetof(FlagMeshVert, cr));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(FlagMeshVert), (void *)offsetof(FlagMeshVert, mat));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(FlagMeshVert), (void *)offsetof(FlagMeshVert, wind));

    glBindBuffer(GL_ARRAY_BUFFER, tr->flag_inst_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(32 * (int)sizeof(FlagInstGPU)), NULL, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 3, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, x));
    glVertexAttribDivisor(5, 1);
    glEnableVertexAttribArray(6);
    glVertexAttribPointer(6, 1, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, scale));
    glVertexAttribDivisor(6, 1);
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7, 1, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, rot));
    glVertexAttribDivisor(7, 1);
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8, 3, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, fr));
    glVertexAttribDivisor(8, 1);
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9, 3, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, tr));
    glVertexAttribDivisor(9, 1);
    glEnableVertexAttribArray(10);
    glVertexAttribPointer(10, 1, GL_FLOAT, GL_FALSE, sizeof(FlagInstGPU), (void *)offsetof(FlagInstGPU, level));
    glVertexAttribDivisor(10, 1);
    glBindVertexArray(0);

    tr->flag_mesh_verts   = mesh->vcount;
    tr->flag_mesh_indices = mesh->icount;
}


/* 设置植被季节 */
void qlcg_terrain_set_season(TerrainRenderer *tr, int season_idx) {
    tr->plant_season = (season_idx >= 0 && season_idx < 4) ? season_idx : 1;
}

/* 邻块共享边缘顶点 */
static int lod_triangle(uint32_t *indices,uint32_t a,uint32_t b,uint32_t c,
                        bool split_ab,bool split_ca) {
    uint32_t ab=(a+b)/2,ca=(c+a)/2;
    int count=0;
    if(split_ab) {
        indices[count++]=ab; indices[count++]=b; indices[count++]=c;
        b=ab;
    }
    if(split_ca) {
        indices[count++]=b; indices[count++]=c; indices[count++]=ca;
        c=ca;
    }
    indices[count++]=a; indices[count++]=b; indices[count++]=c;
    return count;
}

bool qlcg_terrain_gpu_restore(TerrainRenderer *tr) {
    tr->sky_prog     = qlcg_gl_compile_program(SKY_VS_SRC, SKY_FS_SRC);
    tr->terrain_prog = qlcg_gl_compile_program(TERR_VS_SRC, TERR_FS_SRC);
    tr->waterfall_prog=qlcg_gl_compile_program(WATERFALL_VS,WATERFALL_FS);
    tr->water_mist_prog=qlcg_gl_compile_program(WATER_MIST_VS,WATER_MIST_FS);
    tr->water_prog   = qlcg_gl_compile_program(WATER_VS_SRC, WATER_FS_SRC);
    tr->prop_prog    = qlcg_gl_compile_program(PROP_VS_SRC, PROP_FS_SRC);
    tr->flag_prog    = qlcg_gl_compile_program(FLAG_VS_SRC, PROP_FS_SRC);
    tr->plant_prog   = qlcg_gl_compile_program(PLANT_VS_SRC, PLANT_FS_SRC);
    tr->weather_prog = qlcg_gl_compile_program(WEATHER_VS_SRC, WEATHER_FS_SRC);
    tr->spring_prog  = qlcg_gl_compile_program(SPRING_VS_SRC, SPRING_FS_SRC);
    tr->far_prog     = qlcg_gl_compile_program(FAR_VS_SRC, FAR_FS_SRC);
    const GLuint programs[]={tr->sky_prog,tr->terrain_prog,tr->water_prog,tr->prop_prog,
        tr->flag_prog,tr->plant_prog,tr->weather_prog,tr->spring_prog,tr->far_prog,tr->waterfall_prog};
    for(size_t i=0;i<sizeof(programs)/sizeof(*programs);i++)qlcg_visual_program_init(programs[i]);
    if (tr->terrain_prog) {
        glUseProgram(tr->terrain_prog);
        glUniform1i(qlcg_gl_uniform(tr->terrain_prog, "uGroundGrain"), QLCG_GROUND_GRAIN_UNIT);
    }
    {
        static const float cross_v[8 * 4] = {
            -0.5f, 0.0f, 1.0f, 0.0f,   0.5f, 0.0f, 1.0f, 0.0f,
             0.5f, 1.0f, 1.0f, 0.0f,  -0.5f, 1.0f, 1.0f, 0.0f,
            -0.5f, 0.0f, 0.0f, 1.0f,   0.5f, 0.0f, 0.0f, 1.0f,
             0.5f, 1.0f, 0.0f, 1.0f,  -0.5f, 1.0f, 0.0f, 1.0f
        };
        static const uint16_t cross_i[12] = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
        static const float bill_v[4 * 4] = {
            -0.5f, 0.0f, 1.0f, 0.0f,  0.5f, 0.0f, 1.0f, 0.0f,
             0.5f, 1.0f, 1.0f, 0.0f, -0.5f, 1.0f, 1.0f, 0.0f
        };
        static const uint16_t bill_i[6] = { 0, 1, 2, 0, 2, 3 };
        tr->far_cross_idx = 12;
        tr->far_bill_idx = 6;
        setup_far_vao(&tr->far_cross_vao, &tr->far_cross_vbo, &tr->far_cross_ebo,
                      &tr->far_cross_inst, cross_v, 8, cross_i, 12);
        setup_far_vao(&tr->far_bill_vao, &tr->far_bill_vbo, &tr->far_bill_ebo,
                      &tr->far_bill_inst, bill_v, 4, bill_i, 6);
    }
    if(!qlcg_ice_visual_init(tr)) return false;

    float sky_quad[12] = {-1,-1, 1,-1, 1,1, -1,-1, 1,1, -1,1};
    glGenVertexArrays(1, &tr->sky_vao);
    glGenBuffers(1, &tr->sky_vbo);
    glBindVertexArray(tr->sky_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->sky_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(sky_quad), sky_quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);

    tr->chunks = calloc(QLCG_STREAM_CAP, sizeof(TerrainChunkGPU));
    if (!tr->chunks) return false;
    uint32_t indices[CHUNK_CELLS*CHUNK_CELLS*6 + (CHUNK_CELLS/2)*(CHUNK_CELLS/2)*6 + CHUNK_CELLS*6];
    int ip = 0;
    for (int z = 0; z < CHUNK_CELLS; z++) for (int x = 0; x < CHUNK_CELLS; x++) {
        uint32_t a = z*(CHUNK_CELLS+1)+x, b = a+CHUNK_CELLS+1;
        indices[ip++] = a; indices[ip++] = b; indices[ip++] = a+1;
        indices[ip++] = a+1; indices[ip++] = b; indices[ip++] = b+1;
    }
    int lod_off = ip;   /* 半 LOD 索引段从这里开始 */
    for (int z = 0; z < CHUNK_CELLS / 2; z++) for (int x = 0; x < CHUNK_CELLS / 2; x++) {
        uint32_t a = (uint32_t)(z*2)*(CHUNK_CELLS+1) + (uint32_t)(x*2);
        uint32_t b = a + (uint32_t)(CHUNK_CELLS+1)*2;
        uint32_t c = a + 2, d = b + 2;
        ip+=lod_triangle(indices+ip,a,b,c,x==0,z==0);
        ip+=lod_triangle(indices+ip,d,c,b,x==CHUNK_CELLS/2-1,z==CHUNK_CELLS/2-1);
    }
    tr->terrain_lod_off = lod_off;
    tr->terrain_lod_count = ip - lod_off;
    glGenVertexArrays(1, &tr->terrain_vao);
    glBindVertexArray(tr->terrain_vao);
    glGenBuffers(1, &tr->terrain_ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, tr->terrain_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
    tr->md_count = malloc(sizeof(*tr->md_count) * QLCG_STREAM_CAP);
    tr->md_index = malloc(sizeof(*tr->md_index) * QLCG_STREAM_CAP);
    tr->md_base = malloc(sizeof(*tr->md_base) * QLCG_STREAM_CAP);
    if(!tr->md_count || !tr->md_index || !tr->md_base) return false;
    tr->terrain_idx_count = lod_off;
    tr->water_idx_count = lod_off;
    tr->terrain_origin_x = tr->terrain_origin_z = 1e30f;
    qlcg_ground_tex_init(tr);

    /* 双层树冠锥体网格 */
    PropMeshVert tree_v[10] = {
        { 0.0f, 1.0f,  0.0f},
        {-0.5f, 0.25f, -0.5f},
        { 0.5f, 0.25f, -0.5f},
        { 0.5f, 0.25f,  0.5f},
        {-0.5f, 0.25f,  0.5f},
        {-0.12f,0.0f, -0.12f},
        { 0.12f,0.0f, -0.12f},
        { 0.12f,0.0f,  0.12f},
        {-0.12f,0.0f,  0.12f},
        { 0.0f, 0.32f, 0.0f}
    };
    uint16_t tree_idx[24] = {
        0,2,1, 0,3,2, 0,4,3, 0,1,4,
        9,6,5, 9,7,6, 9,8,7, 9,5,8
    };
    tr->tree_mesh_indices = 24;
    setup_instanced_vao(&tr->tree_vao, &tr->tree_vbo, &tr->tree_ebo, &tr->tree_inst_vbo,
                        tree_v, 10, tree_idx, 24);

    /* 多面体山石网格 */
    PropMeshVert rock_v[6] = {
        { 0.0f, 0.85f,  0.0f},
        {-0.5f, 0.15f, -0.5f},
        { 0.5f, 0.15f, -0.5f},
        { 0.5f, 0.15f,  0.5f},
        {-0.5f, 0.15f,  0.5f},
        { 0.0f,-0.10f,  0.0f}
    };
    uint16_t rock_idx[24] = {
        0,2,1, 0,3,2, 0,4,3, 0,1,4,
        5,1,2, 5,2,3, 5,3,4, 5,4,1
    };
    tr->rock_mesh_indices = 24;
    setup_instanced_vao(&tr->rock_vao, &tr->rock_vbo, &tr->rock_ebo, &tr->rock_inst_vbo,
                        rock_v, 6, rock_idx, 24);

    /* 通用旗帜的竖幡、横梁与斜撑（base Flag） */
    FlagMesh flag_mesh;
    qlcg_flag_mesh_build(&flag_mesh);
    if (flag_mesh.vcount > 0 && flag_mesh.icount > 0) {
        setup_flag_vao(tr, &flag_mesh);
    }
    qlcg_flag_mesh_free(&flag_mesh);

    /* 天气粒子种子 VBO */
    float *wseeds = (float *)malloc(1800 * 3 * sizeof(float));
    if(!wseeds) return false;
    for (int i = 0; i < 1800 * 3; i++) {
        wseeds[i] = (float)(qlcg_hash32((uint32_t)(i + 77)) & 0xFFFFu) / 65535.0f;
    }
    glGenVertexArrays(1, &tr->weather_vao);
    glGenBuffers(1, &tr->weather_vbo);
    glBindVertexArray(tr->weather_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->weather_vbo);
    glBufferData(GL_ARRAY_BUFFER, 1800 * 3 * sizeof(float), wseeds, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
    free(wseeds);

    tr->props_weather_stamp=0;
    bool ok = tr->waterfall_prog && tr->water_mist_prog && tr->sky_prog && tr->terrain_prog && tr->water_prog && tr->prop_prog &&
        tr->flag_prog && tr->plant_prog && tr->weather_prog && tr->spring_prog && tr->far_prog;
    tr->gpu_ready = ok;
    return ok;
}

bool qlcg_terrain_init_cpu(TerrainRenderer *tr) {
    memset(tr,0,sizeof(*tr));
    qlcg_weather_init(&tr->weather_sys, 2679841377u);
    tr->cur_weather   = qlcg_get_weather_profile(0);
    tr->brush_radius  = 28.0f;
    tr->river_width_m = 16.0f;
    tr->river_depth_m = 6.5f;
    tr->river_meander = 0.35f;
    tr->wind_strength = 0.35f;
    tr->precip_intensity = 0.0f;
    tr->weather_unix_ms = 0.0;
    tr->plant_season=1;
    tr->ice_lift=.003f;
    return true;
}

bool qlcg_terrain_ensure_gpu(TerrainRenderer *tr) {
    if (!tr) return false;
    if (tr->gpu_ready) return true;
    return qlcg_terrain_gpu_restore(tr);
}

bool qlcg_terrain_init(TerrainRenderer *tr) {
    return qlcg_terrain_init_cpu(tr) && qlcg_terrain_gpu_restore(tr);
}

/* 回收山川场景缓存 */
void qlcg_terrain_release_scene(TerrainRenderer *tr) {
    if(tr->eng_tool==ENG_TOOL_TUNNEL)tr->eng_tool=ENG_TOOL_NONE;
    tr->tunnel_count=0;
    memset(tr->tool_swing_ms, 0, sizeof(tr->tool_swing_ms));
    qlcg_terrain_grass_free(tr);
    qlcg_visual_reset(tr);
    qlcg_terrain_outline_free(tr);
    tr->weather_visual.ready = false;
    qlcg_astra_release(&tr->astronomy);
    qlcg_terrain_clear_chunks(tr);
    qlcg_terrain_settlement_free(tr);
    qlcg_terrain_dolls_free(tr);
    qlcg_terrain_farms_free(tr);
    qlcg_road_textures_release(&tr->road_textures);
    if(tr->road_box_vbo) {qlcg_gl_delete_buffers(1,&tr->road_box_vbo);tr->road_box_vbo=0;}
    qlcg_terrain_wagons_free(tr);
    qlcg_plant_batches_clear(tr);
    qlcg_rock_batches_clear(tr);
    const GLuint buffers[] = {tr->terrain_vbo, tr->tree_inst_vbo, tr->rock_inst_vbo, tr->flag_inst_vbo};
    for (int i = 0; i < (int)(sizeof(buffers) / sizeof(buffers[0])); i++) {
        if (!buffers[i]) continue;
        glBindBuffer(GL_ARRAY_BUFFER, buffers[i]);
        glBufferData(GL_ARRAY_BUFFER, 0, NULL, GL_DYNAMIC_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    tr->terrain_capacity = 0;
    qlcg_ice_visual_reset(tr);
}

void qlcg_terrain_shutdown(TerrainRenderer *tr) {
    if (tr->rain_roof.texture) glDeleteTextures(1,&tr->rain_roof.texture);
    tr->rain_roof.texture=0; tr->rain_roof.valid=false;
    qlcg_terrain_tools_free(tr);
    qlcg_terrain_grass_free(tr);
    qlcg_terrain_settlement_free(tr);
    qlcg_terrain_dolls_free(tr);
    qlcg_terrain_farms_free(tr);
    qlcg_road_textures_release(&tr->road_textures);
    if(tr->road_box_vbo) {qlcg_gl_delete_buffers(1,&tr->road_box_vbo);tr->road_box_vbo=0;}
    qlcg_terrain_wagons_free(tr);
    qlcg_visual_free(tr);
    qlcg_terrain_outline_free(tr);
    qlcg_astra_release(&tr->astronomy);
    qlcg_ice_visual_shutdown(tr);
    qlcg_terrain_clear_chunks(tr);
    free(tr->chunks); tr->chunks = NULL;
    free(tr->md_count); tr->md_count = NULL;
    free(tr->md_index); tr->md_index = NULL;
    free(tr->md_base); tr->md_base = NULL;
    qlcg_plant_batches_clear(tr);
    qlcg_rock_batches_clear(tr);
    qlcg_prop_sprites_free(&tr->sprites);
    qlcg_plant_material_shutdown();
    qlcg_rock_material_shutdown();
    qlcg_cliff_shutdown();
    qlcg_gl_delete_program(tr->plant_prog);
    qlcg_gl_delete_program(tr->far_prog);
    GLuint vaos[] = {tr->sky_vao,tr->terrain_vao,tr->tree_vao,tr->rock_vao,tr->flag_vao,tr->weather_vao,
                     tr->far_cross_vao,tr->far_bill_vao};
    GLuint bufs[] = {tr->sky_vbo,tr->terrain_vbo,tr->terrain_ebo,tr->tree_vbo,tr->tree_ebo,tr->tree_inst_vbo,
        tr->rock_vbo,tr->rock_ebo,tr->rock_inst_vbo,tr->flag_vbo,tr->flag_ebo,tr->flag_inst_vbo,tr->weather_vbo,
        tr->far_cross_vbo,tr->far_cross_ebo,tr->far_cross_inst,
        tr->far_bill_vbo,tr->far_bill_ebo,tr->far_bill_inst};
    qlcg_gl_delete_vertex_arrays(sizeof(vaos)/sizeof(vaos[0]),vaos);
    qlcg_gl_delete_buffers(sizeof(bufs)/sizeof(bufs[0]),bufs);
    qlcg_gl_delete_program(tr->sky_prog);
    qlcg_gl_delete_program(tr->terrain_prog);
    qlcg_gl_delete_program(tr->water_prog);
    qlcg_gl_delete_program(tr->waterfall_prog);
    qlcg_gl_delete_program(tr->water_mist_prog);
    qlcg_gl_delete_program(tr->prop_prog);
    qlcg_gl_delete_program(tr->flag_prog);
    qlcg_gl_delete_program(tr->weather_prog);
    qlcg_gl_delete_program(tr->spring_prog);
    qlcg_reflection_free(tr);
    for (int i = 0; i < QLCG_GROUND_BAND_N; i++)
        if (tr->ground_tex[i]) { qlcg_gl_delete_textures(1, &tr->ground_tex[i]); tr->ground_tex[i] = 0; }
    if (tr->ground_grain_tex) { qlcg_gl_delete_textures(1, &tr->ground_grain_tex); tr->ground_grain_tex = 0; }
    if (tr->water_detail_tex) { qlcg_gl_delete_textures(1, &tr->water_detail_tex); tr->water_detail_tex = 0; }
    if (tr->cave_soil_tex) { qlcg_gl_delete_textures(1,&tr->cave_soil_tex); tr->cave_soil_tex=0; }
    free(tr->far_fade);
    tr->far_fade = NULL;
    tr->far_fade_cap = 0;
}

static void upload_ground_tile(GLuint *texture, int px, bool rgba, bool aniso, const uint8_t *pixels) {
    glGenTextures(1,texture);
    glBindTexture(GL_TEXTURE_2D,*texture);
    glTexImage2D(GL_TEXTURE_2D, 0, rgba ? GL_RGBA8 : GL_RGB8, px, px, 0,
                 rgba ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    if(aniso && qlcg_gl_caps.max_anisotropy>1)
        glTexParameterf(GL_TEXTURE_2D,0x84FE,fminf(8,qlcg_gl_caps.max_anisotropy));
    glGenerateMipmap(GL_TEXTURE_2D);
}

/* 地表材质共用一次上传缓冲 */
void qlcg_ground_tex_init(TerrainRenderer *tr) {
    size_t n = (size_t)QLCG_GROUND_TEX_PX * QLCG_GROUND_TEX_PX * 3;
    uint32_t seed = 0x51ab3c7du;
    uint8_t *bands[QLCG_GROUND_BAND_N] = {0};
    bool all_bands = true;
    for (int b = 0; b < QLCG_GROUND_BAND_N; b++) {
        bands[b] = (uint8_t *)malloc(n);
        if (!bands[b]) all_bands = false;
    }
    if (all_bands) {
        qlcg_ground_tex_build_bands(bands, QLCG_GROUND_TEX_PX, QLCG_GROUND_TEX_SPAN, seed);
        for (int b = 0; b < QLCG_GROUND_BAND_N; b++)
            upload_ground_tile(&tr->ground_tex[b], QLCG_GROUND_TEX_PX, false, true, bands[b]);
        for (int b = 1; b < QLCG_GROUND_BAND_N; b++) free(bands[b]);
    } else {
        for (int b = 1; b < QLCG_GROUND_BAND_N; b++) { free(bands[b]); bands[b] = NULL; }
        if (!bands[0]) bands[0] = (uint8_t *)malloc(n);
        if (!bands[0]) return;
        for (int b = 0; b < QLCG_GROUND_BAND_N; b++) {
            qlcg_ground_tex_build(bands[0], QLCG_GROUND_TEX_PX, QLCG_GROUND_TEX_SPAN, b, seed);
            upload_ground_tile(&tr->ground_tex[b], QLCG_GROUND_TEX_PX, false, true, bands[0]);
        }
    }
    uint8_t *buf = bands[0];
    qlcg_cave_soil_build(buf,QLCG_CAVE_SOIL_PX,0x73696c74u);
    upload_ground_tile(&tr->cave_soil_tex, QLCG_CAVE_SOIL_PX, false, true, buf);
    if (qlcg_ground_grain_build(buf, 0x67726169u))
        upload_ground_tile(&tr->ground_grain_tex, QLCG_GROUND_GRAIN_PX, true, false, buf);
    if (qlcg_water_detail_build(buf, 0x77617472u))
        upload_ground_tile(&tr->water_detail_tex, QLCG_WATER_DETAIL_PX, true, true, buf);
    free(buf);
}


void qlcg_terrain_gpu_release(TerrainRenderer *tr) {
    bool observing=tr->astronomy.observing;
    WeatherSystem weather=tr->weather_sys;
    IceVisual ice=tr->ice_vis;
    int season=tr->plant_season;
    double fade=tr->fade_origin_ms;
    qlcg_terrain_shutdown(tr);
    memset((char *)tr+offsetof(TerrainRenderer,terrain_prog),0,
        offsetof(TerrainRenderer,weather_sys)-offsetof(TerrainRenderer,terrain_prog));
    tr->weather_sys=weather; tr->plant_season=season; tr->fade_origin_ms=fade;
    tr->astronomy.observing=observing;
    memcpy(tr->ice_vis.ice_pool,ice.ice_pool,sizeof(ice.ice_pool));
    memcpy(tr->ice_vis.cracks,ice.cracks,sizeof(ice.cracks));
    tr->ice_vis.crack_count=ice.crack_count;
    tr->ice_vis.ice_seed_cursor=ice.ice_seed_cursor;
    tr->ice_vis.ice_seed_timer=ice.ice_seed_timer;
}
