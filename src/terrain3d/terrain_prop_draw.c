#include "terrain_render_passes.h"
#include "terrain_settlement.h"
#include "terrain_dolls.h"
#include "terrain_farms.h"
#include "terrain_roads.h"
#include "ambient_grass.h"
#include "systems/world/model/plant_material.h"
#include "systems/world/model/rocks/rock_material.h"
#include "core/math_util.h"
#include <math.h>

#ifndef GL_SAMPLE_ALPHA_TO_COVERAGE
#define GL_SAMPLE_ALPHA_TO_COVERAGE 0x809E
#endif

static TerrainOutlineMesh batch_outline(const PlantBatch *batch, int visible) {
    const TerrainInstanceView *view=batch->views?&batch->views[QL_VIEW_MAIN]:NULL;
    return (TerrainOutlineMesh){
        .vao=view?view->vao[view->cursor]:batch->vao,
        .count=batch->idx_count,.indices=GL_UNSIGNED_INT,.instances=visible,
        .height=batch->height,.category=batch->category,
    };
}

static void bind_prop_program(TerrainRenderer *tr, GLuint program, const TerrainVisualFrame *frame,
                              const float matrix[16], const float fog_color[3]) {
    qlcg_visual_bind(tr,program);
    glUniform1i(qlcg_gl_uniform(program,"uUnderwater"),frame->underwater);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uMVP"),1,GL_FALSE,matrix);
    glUniform3f(qlcg_gl_uniform(program,"uCamPos"),frame->camera[0],frame->camera[1],frame->camera[2]);
    glUniform2f(qlcg_gl_uniform(program,"uFogRange"),frame->fog[0],frame->fog[1]);
    glUniform1f(qlcg_gl_uniform(program,"uTime"),frame->time);
    if (!frame->paint) {
        const SkyClimate *sky=&frame->sky;
        glUniform3f(qlcg_gl_uniform(program,"uSunDir"),sky->sun_dir[0],sky->sun_dir[1],sky->sun_dir[2]);
        glUniform3f(qlcg_gl_uniform(program,"uTint"),sky->tint[0],sky->tint[1],sky->tint[2]);
        glUniform3f(qlcg_gl_uniform(program,"uFogCol"),fog_color[0],fog_color[1],fog_color[2]);
    }
    glUniform1f(qlcg_gl_uniform(program,"uLightScale"),frame->sky.light_scale);
}

GLuint qlcg_terrain_bind_settlement_program(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float fog_color[3]) {
    GLuint program=qlcg_visual_program(tr,tr->prop_prog,QL_VIS_PROP);
    bind_prop_program(tr,program,frame,frame->vp,fog_color);
    glUniform3fv(qlcg_gl_uniform(program,"uGlassHorizon"),1,frame->sky.horizon);
    glUniform3fv(qlcg_gl_uniform(program,"uGlassZenith"),1,frame->sky.zenith);
    if(frame->paint) glUniform3fv(qlcg_gl_uniform(program,"uSunDir"),1,frame->sky.sun_dir);
    return program;
}

void qlcg_terrain_draw_props(TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                             const TerrainVisualFrame *frame, const TerrainFrustum *frustum,
                             const float relative_mvp[16], const float fog_color[3],
                             float ground_band, const TerrainToolHit *aim, TerrainOutlineMesh *outline) {
    const GameSettings *s=frame->settings;
    GLuint plant_prog=qlcg_visual_program(tr,tr->plant_prog,QL_VIS_PLANT);
    GLuint flag_prog=qlcg_visual_program(tr,tr->flag_prog,QL_VIS_FLAG);
    GLuint far_prog=qlcg_visual_program(tr,tr->far_prog,QL_VIS_FAR);
    glDisable(GL_CULL_FACE);
    qlcg_terrain_grass_draw(tr,reg,w,frame,relative_mvp,ground_band,fog_color);
    GLuint prop_prog=qlcg_terrain_bind_settlement_program(tr,frame,fog_color);
    glUniform1f(qlcg_gl_uniform(prop_prog,"uWind"),0);
    glUniform1i(qlcg_gl_uniform(prop_prog,"uBuildingSurfaces"),0);
    qlcg_terrain_roads_draw(tr,reg,frustum);
    qlcg_terrain_wagons_draw(tr,reg,w,frustum);
    glUniform1f(qlcg_gl_uniform(prop_prog, "uWind"), qlcg_maxf(tr->wind_strength, frame->weather.wind));

    if (tr->tree_inst_count > 0) {
        glBindVertexArray(tr->tree_vao);
        glDrawElementsInstanced(GL_TRIANGLES, tr->tree_mesh_indices, GL_UNSIGNED_SHORT, 0, tr->tree_inst_count);
    }
    if (tr->rock_inst_count > 0) {
        glBindVertexArray(tr->rock_vao);
        glDrawElementsInstanced(GL_TRIANGLES, tr->rock_mesh_indices, GL_UNSIGNED_SHORT, 0, tr->rock_inst_count);
        if (aim && aim->kind==AIM_HIT_ROCK)
            *outline=(TerrainOutlineMesh){.vao=tr->rock_vao,.count=tr->rock_mesh_indices,
                                         .indices=GL_UNSIGNED_SHORT,.instances=tr->rock_inst_count};
    }
    qlcg_terrain_settlement_draw(tr,reg,w,frustum,prop_prog,false);
    qlcg_terrain_torch_mesh_draw(tr,reg,w,frame,frustum,prop_prog);
    if (aim && aim->kind==AIM_HIT_WORKBENCH)
        qlcg_terrain_workbench_outline(tr,reg,w,aim,&outline->vao,&outline->count);
    qlcg_terrain_farms_draw(tr,reg,w);
    if (tr->flag_inst_count > 0) {
        bind_prop_program(tr,flag_prog,frame,frame->vp,fog_color);
        glUniform3fv(qlcg_gl_uniform(flag_prog,"uGlassHorizon"),1,frame->sky.horizon);
        glUniform3fv(qlcg_gl_uniform(flag_prog,"uGlassZenith"),1,frame->sky.zenith);
        if(frame->paint) glUniform3fv(qlcg_gl_uniform(flag_prog,"uSunDir"),1,frame->sky.sun_dir);
        QlcgMaterialControls pole=qlcg_surface_controls(0,QLCG_BMAT_WOOD,0);
        QlcgMaterialControls cloth=qlcg_surface_controls(0,QLCG_BMAT_CLOTH,0);
        float unit=1.f/QLCG_MATERIAL_CONTROL_MAX;
        glUniform2f(qlcg_gl_uniform(flag_prog,"uFlagMats"),(float)QLCG_BMAT_WOOD,(float)QLCG_BMAT_CLOTH);
        glUniform4f(qlcg_gl_uniform(flag_prog,"uFlagPoleResp"),
            pole.value[QLCG_MCTL_TEXTURE_STRENGTH]*unit,pole.value[QLCG_MCTL_REFLECTIVITY]*unit,
            pole.value[QLCG_MCTL_SMOOTHNESS]*unit,pole.value[QLCG_MCTL_EMISSION]*unit);
        glUniform4f(qlcg_gl_uniform(flag_prog,"uFlagClothResp"),
            cloth.value[QLCG_MCTL_TEXTURE_STRENGTH]*unit,cloth.value[QLCG_MCTL_REFLECTIVITY]*unit,
            cloth.value[QLCG_MCTL_SMOOTHNESS]*unit,cloth.value[QLCG_MCTL_EMISSION]*unit);
        glUniform4f(qlcg_gl_uniform(flag_prog,"uFlagMeta"),
            (float)qlcg_material_texture(pole,QLCG_BMAT_WOOD),pole.texture_depth*unit,
            (float)qlcg_material_texture(cloth,QLCG_BMAT_CLOTH),cloth.texture_depth*unit);
        glUniform1f(qlcg_gl_uniform(flag_prog, "uEnable"), s->natural_physics ? 1.0f : 0.0f);
        glBindVertexArray(tr->flag_vao);
        glDrawElementsInstanced(GL_TRIANGLES, tr->flag_mesh_indices, GL_UNSIGNED_SHORT, 0, tr->flag_inst_count);
    }

    qlcg_terrain_dolls_draw(tr,reg,w,frame);

    /* 植物：真实网格按物种分批 */
    bool plant_bound = false;
    if (tr->plant_batch_count > 0 && tr->plant_inst_total > 0) {
        bind_prop_program(tr,plant_prog,frame,relative_mvp,fog_color);
        plant_bound = true;
        glUniform1f(qlcg_gl_uniform(plant_prog, "uEnable"), s->natural_physics ? 1.0f : 0.0f);
        glUniform1i(qlcg_gl_uniform(plant_prog,"uIsRock"),0);
        GLint is_cao=qlcg_gl_uniform(plant_prog,"uIsCao"),height=qlcg_gl_uniform(plant_prog,"uHeight");
        GLint shrub=qlcg_gl_uniform(plant_prog,"uShrub"),grass=qlcg_gl_uniform(plant_prog,"uGrass");
        for (int bi = 0; bi < tr->plant_batch_count; bi++) {
            PlantBatch *pb = &tr->plants[bi];
            if (pb->inst_count<=0 || !pb->vao || (tr->reflection_pass && pb->category!=PLANT_CAT_SHU)) continue;
            int visible=qlcg_batch_visible(pb,frame->vp,frustum,tr->reflection_pass);
            if(!visible)continue;
            glUniform1i(is_cao,pb->category==PLANT_CAT_CAO);
            glUniform1f(height,pb->height);
            glUniform1f(shrub,pb->category==PLANT_CAT_GUAN?1.0f:0.0f);
            glUniform1f(grass,pb->category==PLANT_CAT_CAO?1.0f:0.0f);
            if (aim && aim->kind==AIM_HIT_PLANT && aim->model_key==qlcg_plant_batch_key(pb->species,pb->season,pb->form))
                *outline=batch_outline(pb,visible);
            glDrawElementsInstanced(GL_TRIANGLES, pb->idx_count, GL_UNSIGNED_INT, 0, visible);
        }
    }

    /* 岩石：真实网格按原型分批 */
    if (tr->rock_batch_count > 0 && tr->rock_inst_total > 0) {
        if (!plant_bound) {
            bind_prop_program(tr,plant_prog,frame,relative_mvp,fog_color);
        }
        glUniform1f(qlcg_gl_uniform(plant_prog, "uEnable"), 0.0f);
        glUniform1f(qlcg_gl_uniform(plant_prog, "uShrub"), 0.0f);
        glUniform1f(qlcg_gl_uniform(plant_prog, "uGrass"), 0.0f);
        glUniform1f(qlcg_gl_uniform(plant_prog, "uHeight"), 1.0f);
        GLint rock_material = qlcg_gl_uniform(plant_prog,"uIsRock");
        glUniform1i(qlcg_gl_uniform(plant_prog,"uIsCao"),0);
        for (int bi = 0; bi < tr->rock_batch_count; bi++) {
            PlantBatch *rb = &tr->rocks[bi];
            if (rb->inst_count<=0 || !rb->vao || (tr->reflection_pass && qlcg_coral_index(rb->species)>=0)) continue;
            int visible=qlcg_batch_visible(rb,frame->vp,frustum,tr->reflection_pass);
            if (visible) {
                glUniform1i(rock_material, qlcg_coral_index(rb->species) < 0);
                if (aim && (aim->kind==AIM_HIT_ROCK || aim->kind==AIM_HIT_ORE) && aim->model_key==rb->species)
                    *outline=batch_outline(rb,visible);
                glDrawElementsInstanced(GL_TRIANGLES, rb->idx_count, GL_UNSIGNED_INT, 0, visible);
            }
        }
    }
    /* 远景贴图：12–18 交叉面片，18 外朝向玩家 */
    if (!tr->reflection_pass && s->vegetation_form!=VEG_FORM_SIMPLE && far_prog && qlcg_prop_sprites_can_far(&tr->sprites) &&
        (tr->far_cross_count > 0 || tr->far_bill_count > 0)) {
        float cr_x = cosf(tr->yaw), cr_z = sinf(tr->yaw);
        bind_prop_program(tr,far_prog,frame,relative_mvp,fog_color);
        glUniform1i(qlcg_gl_uniform(far_prog, "uMsaa"), tr->msaa_active ? 1 : 0);
        glUniform3f(qlcg_gl_uniform(far_prog, "uCamRight"), cr_x, 0.0f, cr_z);
        glUniform1f(qlcg_gl_uniform(far_prog, "uNow"),
                    tr->fade_origin_ms > 0.0
                        ? (float)((qlcg_time_ms() - tr->fade_origin_ms) * 0.001)
                        : 0.0f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tr->sprites.tex);
        if(!frame->paint) glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        if (tr->far_cross_count > 0) {
            glUniform1i(qlcg_gl_uniform(far_prog, "uMode"), 0);
            glBindVertexArray(tr->far_cross_vao);
            glDrawElementsInstanced(GL_TRIANGLES, tr->far_cross_idx, GL_UNSIGNED_SHORT, 0,
                                    qlcg_far_visible(tr,0,frame->vp,frustum,tr->reflection_pass));
        }
        if (tr->far_bill_count > 0) {
            glUniform1i(qlcg_gl_uniform(far_prog, "uMode"), 1);
            glBindVertexArray(tr->far_bill_vao);
            glDrawElementsInstanced(GL_TRIANGLES, tr->far_bill_idx, GL_UNSIGNED_SHORT, 0,
                                    qlcg_far_visible(tr,1,frame->vp,frustum,tr->reflection_pass));
        }
        glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    }
}
