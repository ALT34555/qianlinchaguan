#include "systems/world/caves/cave_water.h"
#include "systems/world/road/world_road.h"
#include "systems/world/world_coords.h"
#include "terrain_surface_draw.h"
#include "terrain_render_passes.h"
#include "terrain_camera.h"
#include "ambient_grass.h"
/* 山川单帧渲染：天空、地形、水面与天气 */
#include "terrain_view.h"
#include "terrain_settlement.h"
#include "terrain_tools.h"
#include "terrain_visual.h"
#include "core/dev_tools.h"
#include "sky_climate.h"
#include "systems/world/gen/gen_cover.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/ecology/decoration_collision.h"
#include "systems/world/caves/world_caves.h"
#include "terrain_visibility.h"
#include "terrain_metrics.h"
#include "water_reflection.h"
#include "core/math_util.h"
#include "core/measurements.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

static TerrainEditArea terrain_edit_area(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world) {
    TerrainEditArea area={0};
    if (tr->reflection_pass) return area;
    if (tr->build_camera) return tr->build_edit_area?*tr->build_edit_area:area;
    if (!tr->has_hover || tr->eng_tool==ENG_TOOL_NONE || tr->eng_tool==ENG_TOOL_TUNNEL) return area;
    area.shape=TERRAIN_EDIT_ROUND;
    area.x0=area.x1=(double)reg->center_x+tr->hover_lx;
    area.z0=area.z1=(double)reg->center_z+tr->hover_lz;
    area.radius=tr->brush_radius;
    if (tr->eng_tool==ENG_TOOL_RIVER) {
        area.radius=tr->river_width_m*1.4f;
        if (!tr->river_pt_count) return area;
        area.x0=(double)reg->center_x+tr->river_pts_x[0];
        area.z0=(double)reg->center_z+tr->river_pts_z[0];
        double dx=area.x1-area.x0;
        dx=qlcg_world_dx_d(world,dx);
        if (tr->river_width_m<=16.0f && tr->river_depth_m<=64.0f &&
            fabsf(tr->river_meander)<=1.0f && hypot(dx,area.z1-area.z0)<=128.0) {
            area.shape=TERRAIN_EDIT_CHANNEL;
            area.x1=area.x0+dx;
        } else {
            area.radius=tr->river_width_m*1.5f;
            area.shape=fabsf(tr->river_meander)>.01f?TERRAIN_EDIT_BENT_CHANNEL:TERRAIN_EDIT_ROUND;
        }
        area.bend=tr->river_meander*6.0f;
    }
    return area;
}

void qlcg_terrain_bind_edit_area(GLuint program,const TerrainRenderer *tr,const TerrainEditArea *area,float opacity) {
    glUniform4f(qlcg_gl_uniform(program,"uEditShape"),(float)area->shape,area->radius,area->bend,opacity);
    if (area->shape==TERRAIN_EDIT_NONE) return;
    glUniform4f(qlcg_gl_uniform(program,"uEditEnds"),(float)(area->x0-tr->anchor_x),(float)(area->z0-tr->anchor_z),
                (float)(area->x1-tr->anchor_x),(float)(area->z1-tr->anchor_z));
    GLint limits=qlcg_gl_uniform(program,"uEditLimits");
    if (area->clipped) {
        glUniform4f(limits,(float)(area->limits[0]-tr->anchor_x),(float)(area->limits[1]-tr->anchor_z),
                    (float)(area->limits[2]-tr->anchor_x),(float)(area->limits[3]-tr->anchor_z));
    } else glUniform4f(limits,0,0,0,0);
}

void qlcg_terrain_render(TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                         const CalendarClock *clk, int utc_offset_min,
                         const GameSettings *s, int win_w, int win_h) {
    if (!reg || !reg->stream || !qlcg_terrain_ensure_gpu(tr)) {
        tr->camera_reticle_on_flag=false;
        return;
    }
    if (clk) tr->weather_unix_ms = clk->unix_ms;
    double preview_ms=tr->reflection_pass?0.0:qlcg_time_ms();
    TerrainEditArea edit_area=terrain_edit_area(tr,reg,w);
    float edit_opacity=edit_area.shape?qlcg_preview_breath(preview_ms):0.0f;

    const TerrainToolHit *aim=NULL;
    if (s->aim_highlight && !tr->reflection_pass && !tr->build_camera && !tr->dolls_paused &&
        tr->eng_tool==ENG_TOOL_NONE && tr->probe_cache.valid && tr->probe_cache.highlight &&
        tr->probe_cache.region==reg && tr->probe_cache.world==w && tr->probe_cache.mesh==tr->mesh_version)
        aim=&tr->aim_target;

    WaterReflection reflection_choices[2]={{0}};
    RegionStream *st = reg->stream;
    float aspect = (win_h > 0) ? ((float)win_w / (float)win_h) : 1.77f;
    float fov_rad = (float)s->fov * (QLCG_PI / 180.0f);

    /* 昼夜与天气调色（对齐 base Sky） */
    const WeatherProfile *wp = tr->cur_weather ? tr->cur_weather : qlcg_get_weather_profile(0);
    float precip_eff = tr->precip_intensity;
    WeatherProfile clear;
    if(tr->build_camera) {
        clear=*qlcg_get_weather_profile(1);
        clear.wind=0;wp=&clear;precip_eff=0;
    } else {
        qlcg_dev_weather(&wp,&precip_eff);
        precip_eff=qlcg_maxf(precip_eff,tr->rain_override);
        if(!tr->reflection_pass || !tr->weather_visual.ready)
            qlcg_weather_visual_update(&tr->weather_visual,wp,precip_eff,qlcg_time_ms());
        wp=&tr->weather_visual.profile;precip_eff=tr->weather_visual.precipitation;
    }

    AstraFrame astro = {0};
    bool stargazing = !tr->reflection_pass &&
        inventory_has_equipped(&w->inventory, INV_ITEM_STARGAZING_GLASSES);
    bool astronomy = !tr->reflection_pass && w->opt.astronomy_enabled && qlcg_astra_upload(&tr->astronomy, &w->opt);
    if (stargazing && !astronomy) {
        WorldCreatorOptions catalog_options = w->opt;
        catalog_options.astronomy_enabled = true;
        if (catalog_options.astronomy_version == 0) catalog_options.astronomy_version = ASTRA_VERSION;
        stargazing = qlcg_astra_upload(&tr->astronomy, &catalog_options);
    }
    if (astronomy || stargazing) {
        double lon = ((double)reg->center_x + tr->x) / w->circumference * 6.283185307179586;
        double lat = -((double)reg->center_z + tr->z) / qlcg_world_depth(w) * 3.141592653589793;
        lat = fmax(-1.570796326794897, fmin(1.570796326794897, lat));
        qlcg_astra_sample(&w->opt, clk, lon, lat, tr->astronomy.catalog, &astro);
    }
    SkyClimate sky;
    if (tr->reflection_pass) {
        astronomy=tr->frame_has_astronomy;astro=tr->frame_astronomy;sky=tr->frame_sky;
    } else {
        qlcg_sky_climate_astra(clk, utc_offset_min, tr->plant_season, wp, s->weather_atmosphere,
                         w->sim_time, precip_eff, astronomy ? &astro : NULL, &sky);
        tr->frame_has_astronomy=astronomy;tr->frame_astronomy=astro;tr->frame_sky=sky;
    }
    float sx = sky.sun_dir[0], sy = sky.sun_dir[1], sz = sky.sun_dir[2];
    float sky_top[3] = { sky.zenith[0], sky.zenith[1], sky.zenith[2] };
    float sky_bot[3] = { sky.horizon[0], sky.horizon[1], sky.horizon[2] };

    /* base 水下雾与天空遮蔽 */
    if (!tr->reflection_pass) tr->external_camera=qlcg_terrain_view_camera(tr,reg,s,tr->frame_camera);
    float camera_y=tr->reflection_pass ? 2*tr->reflection_plane-tr->frame_camera[1] : tr->frame_camera[1];
    float camera_pitch=tr->reflection_pass ? -tr->pitch : tr->pitch;
    float water_level=qlcg_water_at_xyz(reg,tr->frame_camera[0],camera_y,tr->frame_camera[2]).level;
    float cam_sky = 1.0f;
    bool cave_view = !tr->reflection_pass &&
        qlcg_cave_environment(reg,tr->frame_camera[0],camera_y,tr->frame_camera[2],&cam_sky);
    if (!tr->reflection_pass) tr->camera_cave_darkness = 1.0f - cam_sky;
    bool underwater=!tr->reflection_pass && camera_y<water_level;
    if (underwater) {
        const float night[3]={8/255.0f,21/255.0f,35/255.0f};
        const float day[3]={22/255.0f,75/255.0f,96/255.0f};
        for (int k=0;k<3;k++) sky_top[k]=sky_bot[k]=qlcg_lerpf(night[k],day[k],sky.daylight);
    }

    float shake_x = (tr->cam_shake > 0.01f) ? sinf(w->sim_time * 42.0f) * tr->cam_shake * 0.35f : 0.0f;
    float shake_y = (tr->cam_shake > 0.01f) ? cosf(w->sim_time * 37.0f) * tr->cam_shake * 0.35f : 0.0f;
    if (shake_x!=0 || shake_y!=0) {
        const float offset[]={shake_x,shake_y,0};
        float scale=qlcg_terrain_camera_travel(reg,tr->frame_camera,offset);
        shake_x*=scale;
        shake_y*=scale;
    }

    float cp = cosf(camera_pitch), sp = sinf(camera_pitch);
    float cy = cosf(tr->yaw),   syaw = sinf(tr->yaw);
    float fwd[3] = { syaw * cp, sp, -cy * cp };
    float rgt[3] = { cy, 0.0f, syaw };
    float up[3]  = { -syaw * sp, cp, cy * sp };
    if (!tr->reflection_pass) {
        float night = 1.0f - qlcg_smoothf(0.0f, 0.20f, sky.daylight);
        float dark = fmaxf(night, tr->camera_cave_darkness);
        memcpy(tr->equipment_beam, fwd, sizeof(fwd));
        tr->equipment_origin_delta[0]=tr->x-tr->frame_camera[0]-shake_x;
        tr->equipment_origin_delta[1]=tr->y-tr->frame_camera[1]-shake_y;
        tr->equipment_origin_delta[2]=tr->z-tr->frame_camera[2];
        tr->equipment_beam[3] = inventory_has_equipped(&w->inventory, INV_ITEM_HEADLAMP) ? dark : 0.0f;
        tr->equipment_night_vision = inventory_has_equipped(&w->inventory, INV_ITEM_NIGHT_VISION_GLASSES) ? dark : 0.0f;
        tr->equipment_beam_range = qlcg_lerpf(3.0f, 18.0f, qlcg_smoothf(0.10f, 0.55f, tr->camera_cave_darkness));
        tr->equipment_aquatic_vision = underwater && inventory_has_equipped(&w->inventory, INV_ITEM_AQUATIC_RING);
    }

    /* 相机坐标改用宏观格锚点基准，与地形顶点一致 */
    float cam_pos[3] = {
        (float)((double)tr->frame_camera[0] + (double)reg->center_x - tr->anchor_x) + shake_x,
        camera_y + shake_y,
        (float)((double)tr->frame_camera[2] + (double)reg->center_z - tr->anchor_z)
    };
    float near_plane = .15f;
    /* 贴近洞壁时保留近处岩面。 */
    if (cave_view && !w->spirit_walk && !tr->build_camera) {
        float clearance = qlcg_cave_air_at(reg, tr->frame_camera[0] + shake_x, camera_y + shake_y, tr->frame_camera[2]);
        near_plane = qlcg_clampf(clearance * .20f, .025f, near_plane);
    } else if (!cave_view && !underwater) {
        /* 高机位抬升近裁剪面 */
        float ground_h = qlcg_region_height_at(reg, tr->frame_camera[0], tr->frame_camera[2]);
        float clearance = isfinite(ground_h) ? camera_y - ground_h : 0.0f;
        if (tr->build_camera) {
            near_plane = qlcg_clampf(clearance * .10f, .35f, 2.5f);
        } else if (w->spirit_walk) {
            if (clearance > 3.0f) near_plane = qlcg_clampf(clearance * .08f, .15f, 2.5f);
        } else if (tr->flying && !tr->external_camera && !tr->reflection_pass && clearance > 3.0f) {
            bool tight = qlcg_region_blocked(reg, tr->frame_camera[0], camera_y - .45f, tr->frame_camera[2], 1.2f, .80f) ||
                         qlcg_settlement_blocked(reg, tr->frame_camera[0], camera_y - .45f, tr->frame_camera[2], 1.2f, .80f);
            near_plane = tight ? .20f : qlcg_clampf(clearance * .05f, .20f, .65f);
        } else if (tr->external_camera && !tr->reflection_pass) {
            float arm = hypotf(hypotf(tr->frame_camera[0] - tr->x, tr->frame_camera[1] - tr->y),
                               tr->frame_camera[2] - tr->z);
            if (arm >= 2.0f && clearance > 1.5f) {
                bool tight = qlcg_region_blocked(reg, tr->frame_camera[0], camera_y - .45f, tr->frame_camera[2], .90f, .45f) ||
                             qlcg_settlement_blocked(reg, tr->frame_camera[0], camera_y - .45f, tr->frame_camera[2], .90f, .45f);
                near_plane = tight ? .26f : qlcg_clampf(fminf(arm * .22f, clearance * .12f), .26f, .55f);
            }
        }
    }
    float proj[16], view[16], mvp[16];
    qlcg_mat4_perspective(proj, fov_rad, aspect, near_plane, (st->radius+2)*CHUNK_SIZE*1.5f);
    if(tr->build_ortho>0) {
        float half=tr->build_ortho*tanf(fov_rad*.5f),far=(st->radius+2)*CHUNK_SIZE*1.5f;
        memset(proj,0,sizeof(proj));proj[0]=1/(half*aspect);proj[5]=1/half;
        proj[10]=-2/(far-.15f);proj[14]=-(far+.15f)/(far-.15f);proj[15]=1;
    }
    if(!tr->reflection_pass) {
        qlcg_terrain_held_torch_prepare(tr,reg,w,s,proj,cam_pos,rgt,up,fwd);
        qlcg_terrain_settlement_lights(tr,reg,w,1.0f-qlcg_smoothf(0,0.20f,sky.daylight));
    }
    qlcg_mat4_look_dir(view, cam_pos, tr->yaw, camera_pitch);
    if(tr->reflection_pass) qlcg_reflection_clip(proj,view,cam_pos[1],tr->reflection_plane);
    qlcg_mat4_mul(proj, view, mvp);
    if(!tr->reflection_pass && tr->eng_tool==ENG_TOOL_TUNNEL) memcpy(tr->tunnel_mvp,mvp,sizeof(mvp));
    if(tr->reflection_pass) memcpy(tr->reflection_targets[tr->reflection_pass-1].matrix,mvp,sizeof(mvp));

    TerrainFrustum frustum;qlcg_frustum_set(&frustum,mvp);
    /* 地形与水体复用相机相对投影 */
    float relative_mvp[16];
    view[12] = view[13] = view[14] = 0.0f;
    qlcg_mat4_mul(proj, view, relative_mvp);

    float fog_near=0.0f,fog_far=1.0f;
    qlcg_fog_range((float)st->radius*CHUNK_SIZE,wp,s->weather_atmosphere,&fog_near,&fog_far);
    if (!tr->reflection_pass) {
        tr->last_fog_far=fog_far;
        memcpy(tr->last_frustum,frustum.plane,sizeof(tr->last_frustum));
        tr->last_frustum_ox=(float)reg->center_x;
        tr->last_frustum_oz=(float)reg->center_z;
        tr->last_view_valid=true;
    }
    TerrainVisualFrame visual;
    qlcg_visual_begin(tr,reg,s,&sky,wp,cam_pos,mvp,fog_near,fog_far,
        (st->radius+2)*CHUNK_SIZE*1.5f,w->sim_time,underwater,&visual);
    memcpy(visual.rel_vp, relative_mvp, sizeof(relative_mvp));
    visual.has_rel_vp = true;
    qlcg_visual_set_clip_near(tr, &visual, tr->build_ortho > 0 ? 0.15f : near_plane);
    if(tr->build_room_cell) {
        qlcg_profile_begin(QL_GPU_PROPS);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
        GLuint program=qlcg_terrain_bind_settlement_program(tr,&visual,sky_bot);
        qlcg_terrain_settlement_draw(tr,reg,w,&frustum,program,false);
        qlcg_terrain_settlement_fire(tr,reg,w,&visual,&frustum,rgt,up);
        qlcg_terrain_settlement_glass(tr,reg,w,&visual,&frustum,fwd,sky_bot);
        qlcg_visual_end(tr);
        qlcg_profile_end(QL_GPU_PROPS);qlcg_profile_begin(QL_GPU_UI);
        return;
    }
    qlcg_visual_build_zones(tr,reg,w);
    GLuint terrain_prog=qlcg_visual_program(tr,tr->terrain_prog,QL_VIS_TERRAIN);

    if(!tr->reflection_pass)qlcg_profile_begin(QL_GPU_SKY);
    if (!tr->reflection_pass) qlcg_visual_clouds_prepare(tr,reg,w);
    /* 1. 绘制天空穹顶 */
    glDisable(GL_DEPTH_TEST);
    if(!visual.paint) {
    qlcg_visual_bind(tr,tr->sky_prog);
    glUniform1i(qlcg_gl_uniform(tr->sky_prog, "uAstronomy"), astronomy);
    glUniform1i(qlcg_gl_uniform(tr->sky_prog, "uLunarPhase"), astronomy && wp->id < 900);
    if (astronomy) {
        qlcg_astra_uniforms(tr->sky_prog, &astro);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tr->astronomy.texture);
    }
    glUniform1i(qlcg_gl_uniform(tr->sky_prog,"uUnderwater"),underwater?1:0);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uCamFwd"), fwd[0], fwd[1], fwd[2]);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uCamRight"), rgt[0], rgt[1], rgt[2]);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uCamUp"), up[0], up[1], up[2]);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uTanHalfFov"), tanf(fov_rad * 0.5f));
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uAspect"), aspect);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uSunDir"), sx, sy, sz);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uHorizon"), sky_bot[0], sky_bot[1], sky_bot[2]);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uZenith"), sky_top[0], sky_top[1], sky_top[2]);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uGlowColor"), sky.glow[0], sky.glow[1], sky.glow[2]);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uGlow"), sky.glow_amt);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uMoonDir"), sky.moon_dir[0], sky.moon_dir[1], sky.moon_dir[2]);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uStar"), sky.star);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uMoon"), sky.moon);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uCloudColor"), sky.cloud[0], sky.cloud[1], sky.cloud[2]);
    glUniform3f(qlcg_gl_uniform(tr->sky_prog, "uRainCloudColor"), sky.rain_cloud[0], sky.rain_cloud[1], sky.rain_cloud[2]);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uRainAlpha"), s->weather_atmosphere ? sky.rain_alpha : 0.0f);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uFlash"), sky.flash);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uCloudDaylight"),sky.daylight);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uCloudDusk"),sky.dusk);
    qlcg_visual_clouds_bind(tr,tr->sky_prog);
    glUniform1f(qlcg_gl_uniform(tr->sky_prog, "uSimTime"), w->sim_time);
    }
    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_SKY)) {
        if(!qlcg_visual_sky(tr,fwd,rgt,up,aspect,tanf(fov_rad*0.5f),astronomy?&astro:NULL)) {
            glBindVertexArray(tr->sky_vao);
            glDrawArrays(GL_TRIANGLES,0,6);
        }
        if ((astronomy || (stargazing && sky.star > .01f)) && !underwater)
            qlcg_astra_draw(&tr->astronomy, &astro, &sky, fwd, rgt, up,
            aspect, tanf(fov_rad * .5f), w->sim_time, s->decorative_clouds ? sky.cloud_cov : 0,
            s->weather_atmosphere ? sky.rain_alpha : 0, astronomy, stargazing);
        if(astronomy && !underwater) qlcg_astra_draw_events(&tr->astronomy,w->astra_events,clk,&astro);
    }

    if(!tr->reflection_pass){qlcg_profile_end(QL_GPU_SKY);qlcg_profile_begin(QL_GPU_TERRAIN);}
    /* 2. 绘制视距圆内地形 */
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    qlcg_visual_bind(tr,terrain_prog);
    bool have_roads=w->roads && w->roads->edges_used;
    if(have_roads) {
        qlcg_road_textures_load(&tr->road_textures);
        qlcg_road_textures_bind(&tr->road_textures,qlcg_gl_uniform(terrain_prog,"uRoadColorTexture"));
    }
    glUniform1i(qlcg_gl_uniform(terrain_prog,"uRoadReady"),have_roads && tr->road_textures.color);
    qlcg_terrain_bind_edit_area(terrain_prog,tr,&edit_area,edit_opacity);
    glUniform4f(qlcg_gl_uniform(terrain_prog,"uLotGrid"),
        (float)(tr->lot_grid_x-tr->anchor_x),(float)(tr->lot_grid_z-tr->anchor_z),
        tr->build_camera && tr->lot_grid_detail && !tr->reflection_pass,tr->lot_grid_detail==2);
    glUniform2f(qlcg_gl_uniform(terrain_prog,"uLotSize"),(float)tr->lot_grid_width,(float)tr->lot_grid_depth);
    glUniform1i(qlcg_gl_uniform(terrain_prog,"uUnderwater"),underwater?1:0);
    glUniformMatrix4fv(qlcg_gl_uniform(terrain_prog, "uMVP"), 1, GL_FALSE, relative_mvp);
    glUniform3f(qlcg_gl_uniform(terrain_prog, "uSunDir"), sx, sy, sz);
    glUniform3f(qlcg_gl_uniform(terrain_prog, "uCamPos"), cam_pos[0], cam_pos[1], cam_pos[2]);
    if(!visual.paint) glUniform3f(qlcg_gl_uniform(terrain_prog, "uFogCol"), sky_bot[0], sky_bot[1], sky_bot[2]);
    glUniform2f(qlcg_gl_uniform(terrain_prog, "uFogRange"), fog_near, fog_far);
    if(!visual.paint) glUniform1f(qlcg_gl_uniform(terrain_prog, "uLightScale"), sky.light_scale);
    if(!visual.paint) glUniform3f(qlcg_gl_uniform(terrain_prog, "uTint"), sky.tint[0], sky.tint[1], sky.tint[2]);
    float ground_temp=qlcg_region_temperature_at(reg,tr->x,tr->z);
    float ground_band=isfinite(ground_temp)?qlcg_cover_band_of_temp(ground_temp):2.0f;
    if(!visual.paint) {
    glUniform1f(qlcg_gl_uniform(terrain_prog, "uGroundDetail"), 1.0f);
    bool grain = visual.enhanced && !tr->reflection_pass && tr->ground_grain_tex;
    glUniform1f(qlcg_gl_uniform(terrain_prog, "uGroundGrainScale"), grain ? 1.0f / QLCG_GROUND_GRAIN_SPAN : 0.0f);
    if (grain) {
        glActiveTexture(GL_TEXTURE0 + QLCG_GROUND_GRAIN_UNIT);
        glBindTexture(GL_TEXTURE_2D, tr->ground_grain_tex);
    }
    int b0 = qlcg_clampi((int)ground_band, 0, QLCG_GROUND_BAND_N - 1);
    int b1 = qlcg_clampi(b0 + 1, 0, QLCG_GROUND_BAND_N - 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tr->ground_tex[b0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, tr->ground_tex[b1]);
    glActiveTexture(GL_TEXTURE0);
    glUniform1f(qlcg_gl_uniform(terrain_prog, "uGroundMix"),
                qlcg_clampf(ground_band - (float)b0, 0.0f, 1.0f));
    glUniform2f(qlcg_gl_uniform(terrain_prog, "uGroundAnchor"),
                (float)fmod(tr->anchor_x, (double)QLCG_GROUND_TEX_SPAN),
                (float)fmod(tr->anchor_z, (double)QLCG_GROUND_TEX_SPAN));
    glUniform1f(qlcg_gl_uniform(terrain_prog, "uGroundSpan"), QLCG_GROUND_TEX_SPAN);
    qlcg_terrain_grass_ground(tr, reg, w, &visual, terrain_prog);

    }
    /* 合批：可见块一次 baseVertex 多重绘制 */
    TerrainDrawBatch batch = {0};
    int first_cave = st->count, last_cave = -1;
    glUniform1i(qlcg_gl_uniform(terrain_prog,"uCliffMaterial"),1);
    for (int i = 0; i < st->count; i++) {
        int slot = st->active[i];
        RegionData *c = st->slots[slot].data;
        if (!tr->chunks[slot].terrain_ready) continue;
        int dx = c->center_cx-st->center_cx, dz = c->center_cz-st->center_cz;
        if (dx*dx+dz*dz > (st->radius+0.5f)*(st->radius+0.5f)) continue;
        float wx = (float)((double)c->center_x - tr->anchor_x) - cam_pos[0];
        float wz = (float)((double)c->center_z - tr->anchor_z) - cam_pos[2];
        float wl = sqrtf(wx * wx + wz * wz);
        if(s->mirror_reflections&&!tr->reflection_pass&&!underwater)
            qlcg_reflection_collect(reflection_choices,tr->reflection_targets,c,tr->chunks+slot,
                                    wx+cam_pos[0],wz+cam_pos[2],cam_pos,fwd,mvp);
        if(!qlcg_frustum_bounds(&frustum,&tr->chunks[slot].bounds)){qlcg_metrics.culled_chunks++;continue;}
        const TerrainChunkGPU *gpu = &tr->chunks[slot];
        qlcg_terrain_queue_surface(tr,&batch,slot,wl>220.0f && !gpu->cliff_detail && !gpu->road_surface);
        if (gpu->cave_visible && gpu->cave_vertex_count) {
            if (last_cave < 0) first_cave = i;
            last_cave = i;
        }
        if (tr->chunks[slot].cliff_vertex_count && !qlcg_dev_skip_draw(QLCG_DEV_SKIP_TERRAIN)) {
            glBindVertexArray(tr->chunks[slot].cliff_vao);
            glDrawArrays(GL_TRIANGLES,0,tr->chunks[slot].cliff_vertex_count);
        }
    }
    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_TERRAIN)) {
        if(last_cave>=0) {
            glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,tr->cave_soil_tex);
            glActiveTexture(GL_TEXTURE0);
            glUniform3f(qlcg_gl_uniform(terrain_prog,"uCaveSoilUV"),
                (float)fmod(tr->anchor_x,QLCG_CAVE_SOIL_SPAN),(float)fmod(tr->anchor_z,QLCG_CAVE_SOIL_SPAN),
                tr->cave_soil_tex?1.0f/QLCG_CAVE_SOIL_SPAN:0.0f);
        }
        glUniform1i(qlcg_gl_uniform(terrain_prog,"uCliffMaterial"),2);
        glDisable(GL_CULL_FACE);
        for (int i = first_cave; i <= last_cave; i++) {
            int slot = st->active[i];
            const TerrainChunkGPU *g = &tr->chunks[slot];
            if (!g->terrain_ready || !g->cave_visible || !g->cave_vertex_count || !g->cave_vao) continue;
            RegionData *c = st->slots[slot].data;
            int dx = c->center_cx-st->center_cx, dz = c->center_cz-st->center_cz;
            if (dx*dx+dz*dz > (st->radius+0.5f)*(st->radius+0.5f)) continue;
            if (!qlcg_frustum_bounds(&frustum,&g->bounds)) continue;
            glBindVertexArray(g->cave_vao);
            glDrawArrays(GL_TRIANGLES,0,g->cave_vertex_count);
        }
    }
    glUniform1i(qlcg_gl_uniform(terrain_prog,"uCliffMaterial"),0);
    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_TERRAIN)) qlcg_terrain_draw_surfaces(tr,&batch,false);

    if(!tr->reflection_pass){qlcg_profile_end(QL_GPU_TERRAIN);qlcg_profile_begin(QL_GPU_PROPS);}
    bool draw_props=!qlcg_dev_skip_draw(QLCG_DEV_SKIP_PROP);
    TerrainOutlineMesh outline={0};
    if (draw_props)
        qlcg_terrain_draw_props(tr,reg,w,&visual,&frustum,relative_mvp,sky_bot,ground_band,aim,&outline);
    if(tr->reflection_pass) {
        if(draw_props) qlcg_terrain_settlement_fire(tr,reg,w,&visual,&frustum,rgt,up);
        if(draw_props) qlcg_terrain_settlement_glass(tr,reg,w,&visual,&frustum,fwd,sky_bot);
        return;
    }
    qlcg_profile_end(QL_GPU_PROPS);qlcg_profile_begin(QL_GPU_REFLECTION);
    if (reflection_choices[0].valid || reflection_choices[1].valid) {
        GLint target_viewport[4];
        GLuint target=qlcg_visual_target(tr,&visual,target_viewport);
        qlcg_reflection_render(tr,reflection_choices,reg,w,clk,utc_offset_min,s,win_w,win_h,target,target_viewport);
    } else for (int i=0;i<2;i++) tr->reflection_targets[i].valid=0;
    qlcg_profile_end(QL_GPU_REFLECTION);
    qlcg_visual_resume(tr,&visual);
    qlcg_profile_begin(QL_GPU_WATER);

    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_WATER))
        qlcg_terrain_draw_water(tr,reg,&visual,&frustum,relative_mvp,sky_top,sky_bot,win_h,&edit_area,edit_opacity);

    if(draw_props) qlcg_terrain_settlement_fire(tr,reg,w,&visual,&frustum,rgt,up);
    if(draw_props) qlcg_terrain_settlement_glass(tr,reg,w,&visual,&frustum,fwd,sky_bot);
    qlcg_visual_strokes(tr,reg);

    qlcg_terrain_draw_weather(tr,reg,&visual);
    if (tr->controlled_doll.id && !tr->build_camera && !tr->external_camera) {
        qlcg_terrain_tools_draw(tr,w,proj,sky.light_scale);
        if(draw_props) qlcg_terrain_held_torch_fire(tr,&visual,proj);
    }
    qlcg_terrain_camera_reticle(tr,reg,w,fwd,rgt,up,proj,shake_x,shake_y,aim);
    bool show_outline=qlcg_terrain_outline_capture(tr,w,&visual,aim,&outline,relative_mvp,preview_ms);
    qlcg_profile_end(QL_GPU_WATER);
    qlcg_visual_end(tr);
    if (show_outline) qlcg_terrain_outline_draw(tr);
    qlcg_profile_begin(QL_GPU_UI);
}
