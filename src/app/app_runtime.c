#include "systems/world/caves/cave_water.h"
#include "systems/civilization/world_governance.h"
#include "app/app_state.h"
#include "app/app_doll_control.h"
#include "core/dev_tools.h"
#include "systems/world/ecology/ice_runtime.h"
#include "systems/world/climate/climate_season.h"
#include "systems/civilization/civ_content.h"
#include "systems/dolls/doll_ai.h"
#include "systems/dolls/doll_life.h"
#include "systems/operations/ops_hooks.h"
#include "systems/model/buildings/items/items.h"

static bool doll_atlas_contains(const void *context,const MacroWorld *place,double wx,double wz) {
    const AtlasRenderer *a=context;
    const MacroWorld *active=g_app.world;
    if (a->last_vp_w<=0 || a->last_vp_h<=0 || !active) return false;
    if (place!=active) {
        if (!qlcg_world_flat(active) || active->columns<=0) return false;
        double stride=active->circumference+(double)active->circumference/active->columns;
        wx+=((int64_t)place->opt.plane_x-active->opt.plane_x)*stride;
        wz+=((int64_t)place->opt.plane_z-active->opt.plane_z)*stride;
    }
    float x,y;
    return qlcg_atlas_world_to_screen_vis(a,active,wx,wz,a->last_vp_x,a->last_vp_y,a->last_vp_w,a->last_vp_h,&x,&y) &&
        x>=a->last_vp_x && x<=a->last_vp_x+a->last_vp_w && y>=a->last_vp_y && y<=a->last_vp_y+a->last_vp_h;
}

static uint64_t atlas_doll_view_revision(const AtlasRenderer *a) {
    double bounds[4];
    qlcg_atlas_planar_bounds(a,g_app.world,fmaxf(1,a->last_vp_w),fmaxf(1,a->last_vp_h),bounds);
    uint64_t revision=(unsigned)a->planet_view;
    const float projection[]={a->zoom,a->globe_lon,a->globe_lat,a->last_vp_x,a->last_vp_y,a->last_vp_w,a->last_vp_h};
    for (unsigned i=0;i<sizeof(projection)/sizeof(*projection);i++) {
        uint32_t bits;
        memcpy(&bits,projection+i,sizeof(bits));
        revision=revision*31+bits;
    }
    for (int i=0;i<4;i++) {
        uint64_t bits;
        memcpy(&bits,bounds+i,sizeof(bits));
        revision=revision*31+bits;
    }
    return revision;
}
#include "platform/android/bridge.h"

void app_shutdown(void) {
    app_creator_job_cancel_and_join();
    game_build_close();
    app_doll_control_reset();
    app_set_mouse_lock(false);   /* 退出前还回光标与捕获 */

    if (g_app.region) qlcg_region_free(g_app.region);
    if (g_app.world)  qlcg_world_free(g_app.world);
    app_lowres_release();
    qlcg_terrain_shutdown(&g_app.terrain);
    qlcg_building_item_fit_clear();
    qlcg_atlas_shutdown(&g_app.atlas);
    qlcg_civ_content_free();
    inventory_items_reset();
    ui_shutdown(&g_app.ui);
    ui_font_mod_unload();
    qlcg_platform_window_close();
}

bool app_initialize(void) {
    qlcg_platform_prepare();
    char content_error[256];
    if(!qlcg_civ_content_load("content/data/civilization","userdata/mods/civilization",content_error,sizeof(content_error)))
        fprintf(stderr,"[civilization] %s\n",content_error);
    inventory_items_reset();
    inventory_items_load_dir("userdata/mods/items");
    qlcg_doll_types_init();
    qlcg_doll_register_world_hooks();
    qlcg_ops_register_hooks();
    memset(&g_app, 0, sizeof(g_app));
    g_app.win_w = 1440;
    g_app.win_h = 840;
    g_app.running = true;
    g_app.save_filter_mode = -1;

    g_app.settings = qlcg_default_settings();
    char device_language[3];
    qlcg_platform_device_language(device_language);
    snprintf(g_app.settings.locale, sizeof(g_app.settings.locale), "%s", qlcg_i18n_device_locale(device_language));
    qlcg_i18n_init(QLCG_L10N_DIR);
    qlcg_load_settings_disk(&g_app.settings);
    QLCG_DEV_ONLY(qlcg_dev_settings_override(&g_app.settings));
    qlcg_i18n_set_locale(g_app.settings.locale);
    if (!qlcg_platform_window_open(g_app.win_w, g_app.win_h)) return false;
    if (!ui_init(&g_app.ui, g_app.win_w, g_app.win_h)) { app_shutdown(); return false; }
    ui_touch_reset(&g_app.touch);
    /* 界面适配三轴：控件尺寸 / 文字缩放 / 安全区 */
    app_sync_layout_axes();
    /* mod 字体：注册后按设置项应用 */
    ui_font_mod_scan(QLCG_FONT_DIR, &g_app.mod_fonts);
    app_apply_font();
    ui_apply_theme(&g_app.ui, g_app.settings.theme);
    if(!qlcg_atlas_init(&g_app.atlas) || !qlcg_terrain_init_cpu(&g_app.terrain)) {
        app_shutdown(); return false;
    }

    app_refresh_saves();
    g_app.creator_opt = qlcg_default_creator_options(PLAY_MODE_LEISURE, &g_app.settings);
    g_app.fps_smooth  = 120.0f;

    /* 应用档案衣冠配色 */
    app_apply_ui_palette();

    return true;
}

void app_update(float dt) {
    app_creator_job_poll();
#ifdef __ANDROID__
    char kind[32],path[2048],error[256];
    while(qlcg_android_document_poll(kind,sizeof(kind),path,sizeof(path),error,sizeof(error))) {
        if(!strcmp(kind,"export"))app_push_toast_k(UI_TOAST_SUCCESS,NULL,tr("export.fileDone"));
        else if(!strcmp(kind,"error"))app_push_toast_k(UI_TOAST_WARNING,NULL,tr(error));
    }
#endif
    /* 按视图、菜单和触屏状态收敛鼠标锁 */
    app_set_mouse_lock(app_want_mouse_lock());

    /* 按玄虚暂停设置推进世界 */
    bool menu_stops_world = g_app.esc_paused && g_app.world_menu_auto_pause;
    if (g_app.screen == SCREEN_IN_GAME && g_app.world && !menu_stops_world && !game_build_editing()) {
        double before = g_app.clock.unix_ms;
        qlcg_calendar_advance(&g_app.clock, dt);
        bool advanced = g_app.clock.unix_ms != before;
        int utc_off = qlcg_world_flat(g_app.world)?0:qlcg_timezone_offset_min((float)g_app.player_cx * (float)CHUNK_SIZE, g_app.world->circumference);
        bool refresh_date = advanced || g_app.snap.utc_offset_min != utc_off;
        if (refresh_date) qlcg_calendar_snapshot(&g_app.clock, utc_off, &g_app.snap);

        if (advanced) {
            qlcg_cave_water_tick(g_app.world,g_app.clock.unix_ms);
            app_astra_advance(before);
            QlcgDollRef host={0};
            app_doll_controlled(&host);
            bool atlas_open=g_app.view_mode==VIEW_MODE_2D;
            qlcg_governance_atlas(atlas_open?&g_app.atlas:NULL,atlas_open?doll_atlas_contains:NULL);
            qlcg_world_update_artificial_for(g_app.world,g_app.clock.unix_ms,g_app.player_cx,g_app.player_cz,host);
            QlcgDollViewScope scope={.tiered=true,
                .cam_x=(g_app.player_cx+.5f)*CHUNK_SIZE,.cam_z=(g_app.player_cz+.5f)*CHUNK_SIZE};
            if (g_app.view_mode==VIEW_MODE_2D) {
                const AtlasRenderer *atlas=&g_app.atlas;
                scope.atlas=true;
                scope.atlas_context=atlas;scope.atlas_contains=doll_atlas_contains;
                scope.atlas_detail=atlas->last_vp_w>0 && calc_zoom_scale(atlas,g_app.world,atlas->last_vp_w)*CHUNK_SIZE>=12.f;
                scope.view_revision=atlas_doll_view_revision(atlas);
            }
            if (g_app.view_mode==VIEW_MODE_3D && g_app.region) {
                float sr=g_app.region->stream && g_app.region->stream->radius>0
                    ? (float)g_app.region->stream->radius*CHUNK_SIZE
                    : (float)g_app.settings.render_distance*CHUNK_SIZE;
                float fr=g_app.terrain.last_view_valid?g_app.terrain.last_fog_far:sr;
                scope.active=true;
                scope.view_radius_m=fmaxf(64.f,fminf(sr,fr));
                scope.standby_radius_m=scope.view_radius_m+160.f;
                scope.mid_radius_m=scope.standby_radius_m+512.f;
                scope.cam_x=(float)g_app.region->center_x+g_app.terrain.x;
                scope.cam_z=(float)g_app.region->center_z+g_app.terrain.z;
                scope.cam_yaw=g_app.terrain.yaw;
                scope.velocity_x=g_app.terrain.vx;scope.velocity_z=g_app.terrain.vz;
                if (g_app.terrain.aim.kind==AIM_HIT_DOLL) scope.aim=g_app.terrain.aim.doll;
                if (game_doll_panel_open()) scope.interaction=g_app.doll_panel.resident;
                scope.region=g_app.region;
                if (g_app.terrain.last_view_valid) {
                    memcpy(scope.frustum,g_app.terrain.last_frustum,sizeof(scope.frustum));
                    scope.frustum_ox=g_app.terrain.last_frustum_ox;
                    scope.frustum_oz=g_app.terrain.last_frustum_oz;
                    scope.has_frustum=true;
                }
            }
            if (!scope.active) {scope.view_radius_m=256;scope.standby_radius_m=416;scope.mid_radius_m=928;}
            qlcg_doll_life_update_view(g_app.world,qlcg_doll_settled_time(g_app.world,g_app.clock.unix_ms),
                                       dt,g_app.player_cx,g_app.player_cz,&scope);
        }

        if (refresh_date) app_ice_sync(-1);

        if (g_app.region) {
            int season = g_app.world->plant_season_forced
                       ? g_app.snap.season_index
                       : qlcg_climate_season_index(g_app.world, g_app.region->site_cell, &g_app.snap);
            if (season != g_app.region->climate_season) {
                g_app.region->climate_season = season;
                qlcg_terrain_set_season(&g_app.terrain, season);
            }
        }

        if (advanced && g_app.settings.natural_physics) {
            qlcg_tick_natural_events(g_app.world, g_app.region, dt,
                                     &g_app.terrain.cam_shake, &g_app.terrain.wind_strength, &g_app.terrain.rain_override);
        } else if (!g_app.settings.natural_physics) {
            if (advanced) qlcg_tick_natural_events(g_app.world,g_app.region,dt,NULL,NULL,NULL);
            g_app.terrain.cam_shake=g_app.terrain.rain_override=0.f;
            g_app.terrain.wind_strength=.2f;
        }

        if (!game_inventory_modal() && g_app.view_mode == VIEW_MODE_2D &&
            g_app.world->opt.play_mode == PLAY_MODE_LEISURE) {
            int step_x = 0, step_z = 0;
            if (app_key_down(QL_KEY_LEFT)  || app_key_down('A')) step_x -= 1;
            if (app_key_down(QL_KEY_RIGHT) || app_key_down('D')) step_x += 1;
            if (app_key_down(QL_KEY_UP)    || app_key_down('W')) step_z -= 1;
            if (app_key_down(QL_KEY_DOWN)  || app_key_down('S')) step_z += 1;
            if ((step_x != 0 || step_z != 0) && (g_app.ui.frame_idx % 4 == 0)) {
                g_app.player_cx += step_x;
                g_app.player_cz += step_z;
            }
        } else if (g_app.view_mode == VIEW_MODE_3D && g_app.region && !g_app.chat_open && !game_build_open()) {
            int old_cx = g_app.player_cx, old_cz = g_app.player_cz;
            PlayerInput pin = {0};
            if (!game_inventory_modal() && !game_doll_panel_open()) app_build_player_input(&pin);
            qlcg_terrain_update_player(&g_app.terrain, g_app.region, g_app.world, &g_app.settings, &g_app.clock, &pin, dt);
            g_app.player_cx = g_app.region->center_cx;
            g_app.player_cz = g_app.region->center_cz;
            if (old_cx != g_app.player_cx || old_cz != g_app.player_cz)
                qlcg_world_reveal_chunk(g_app.world, g_app.player_cx, g_app.player_cz);
        }
    }

    if (g_app.screen==SCREEN_IN_GAME && g_app.world && !menu_stops_world) app_doll_check_host();
    if(g_app.screen==SCREEN_IN_GAME && g_app.world && !g_app.esc_paused && !game_build_open()) app_infinite_step();
    app_doll_sync_pose();
    /* 自动存档计时按现实时间走，含菜单暂停 */
    if (g_app.screen == SCREEN_IN_GAME && g_app.world) app_save_tick(dt);
    if (g_app.auto_save_flash > 0.0f) {
        g_app.auto_save_flash -= dt;
        if (g_app.auto_save_flash < 0.0f) g_app.auto_save_flash = 0.0f;
    }

}
