#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#endif
#include "atlas/atlas_vegetation.h"
/* 世界生命周期：生成 / 进入 / 载入 / 空降 */
#include "app/app_state.h"
#include "ui/pages/game/army_ui.h"
#include "systems/world/water/world_water_claims.h"
#include "systems/world/caves/world_caves.h"
#include "app/app_doll_control.h"
#include "core/dev_tools.h"
#include "ui/ui_input.h"
#include "systems/world/ecology/ice_runtime.h"
#include "systems/world/climate/precip.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "systems/world/climate/climate_season.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/faction_naming.h"
#include "systems/world/surface/world_delta.h"
#include "systems/model/buildings/items/items.h"
#include <limits.h>
#include "systems/calendar/lunar_calendar.h"
#include "systems/calendar/jd_astronomy.h"

/* 系统本地时区偏移（分钟，东正） */
static int local_offset_min(void) { return qlcg_platform_local_offset(); }

static int creator_zone(void) {
    const MacroWorld *w=g_app.world;
    return w && !qlcg_world_flat(w)?qlcg_timezone_offset_min((float)w->spawn_cx*CHUNK_SIZE,w->circumference):0;
}

int app_creator_month_days(WorldCreatorOptions *opt) {
    if (opt->calendar_mode==CALENDAR_YUAN) return 30;
    if (opt->calendar_mode!=CALENDAR_LUNAR) return qlcg_days_in_month(opt->start_year,opt->start_month);
    const QlcgLunarMonth *m=qlcg_lunar_month(opt->start_year,abs(opt->start_month),opt->start_month<0);
    if (!m && opt->start_month<0) {
        opt->start_month=-opt->start_month;
        m=qlcg_lunar_month(opt->start_year,opt->start_month,false);
    }
    return m?m->days:29;
}

/* 依选定历法换算日期 */
int app_creator_date_jdn(const WorldCreatorOptions *opt) {
    int year=opt->start_year,month=opt->start_month,day=opt->start_day;
    if (opt->calendar_mode==CALENDAR_YUAN) return qlcg_yuan_to_jdn(year,month,day);
    if (opt->calendar_mode==CALENDAR_LUNAR) {
        const QlcgLunarMonth *m=qlcg_lunar_month(year,abs(month),month<0);
        return (m?m->start_jdn:qlcg_spring_festival_jdn(year))+day-1;
    }
    return qlcg_gregorian_to_jdn(year,month,day);
}

/* 新世界依所选历法确定开局日 */
static void app_new_world_clock(CalendarClock *clk, WorldCreatorOptions *opt) {
    if (qlcg_dev_world_clock(clk, opt)) return;
    if (opt->initial_civ_limit==QLCG_CIV_CONTINUOUS) {
        opt->start_day=qlcg_clampi(opt->start_day,1,app_creator_month_days(opt));
        int jdn=app_creator_date_jdn(opt);
        int zone=opt->calendar_mode==CALENDAR_LUNAR?QLCG_CHINESE_TZ_MIN:creator_zone();
        qlcg_calendar_init_jd(clk,opt->calendar_mode,jdn,.5-zone/1440.,opt->creation_time_speed);
        return;
    }
    QlLocalTime st;
    memset(&st, 0, sizeof(st));
    qlcg_platform_local_time(&st);
    bool ok = (st.year >= 1970 && st.year <= 3000);
    int jdn;
    double frac;
    if (opt->calendar_mode == CALENDAR_YUAN) {
        opt->start_year = 13; opt->start_month = 10; opt->start_day = 1;
        jdn = qlcg_yuan_to_jdn(13, 10, 1);
        frac = ok ? ((double)st.hour * 3600.0 + st.minute * 60.0 + st.second) / 86400.0
                  : 8.0 / 24.0;
    } else if (ok) {
        opt->start_year = st.year; opt->start_month = st.month; opt->start_day = st.day;
        jdn = qlcg_gregorian_to_jdn(st.year, st.month, st.day);
        frac = ((double)st.hour * 3600.0 + st.minute * 60.0 + st.second) / 86400.0;
    } else {
        opt->start_year = 1979; opt->start_month = 3; opt->start_day = 6;
        jdn = qlcg_gregorian_to_jdn(1979, 3, 6);
        frac = 8.0 / 24.0;
    }
    /* 当地钟面 → UTC 日内比例，跨日进位 */
    double f = frac - (double)local_offset_min() / 1440.0;
    while (f >= 1.0) { f -= 1.0; jdn += 1; }
    while (f < 0.0)  { f += 1.0; jdn -= 1; }
    qlcg_calendar_init_jd(clk, opt->calendar_mode, jdn, f, opt->creation_time_speed);
}

void app_ice_sync(int forced_season) {
    if (!g_app.world) return;
    int force = (forced_season >= 0 && forced_season < 4) ? forced_season : qlcg_dev_forced_season();
    IceTime t = qlcg_ice_time(&g_app.clock, &g_app.snap, force);
    qlcg_ice_set_time(g_app.world, &t);
    qlcg_precip_sync(g_app.world, g_app.clock.unix_ms);
}

static void app_dev_rain_layer(void) {
    if (!qlcg_dev_atlas_rain()) return;
    for (int i = 0; i < LAYER_ID_COUNT; i++) {
        if (g_app.atlas.display.layers[i].id == LAYER_RAIN) {
            g_app.atlas.display.layers[i].on = true;
            g_app.atlas.display.layers[i].opacity = 1.0f;
        }
    }
}

void app_toggle_world_view(void) {
    if (!g_app.world) return;
    if (g_app.view_mode == VIEW_MODE_3D) {
        qlcg_terrain_stand(&g_app.terrain,g_app.region,&g_app.settings);
        app_doll_sync_pose();
        if (g_app.world->opt.play_mode == PLAY_MODE_SURVIVAL) {
            qlcg_atlas_center_on(&g_app.atlas, g_app.world, (g_app.player_cx + 0.5) * CHUNK_SIZE,
                                 (g_app.player_cz + 0.5) * CHUNK_SIZE, true);
        }
        g_app.view_mode = VIEW_MODE_2D;
    } else if (app_doll_controlled(NULL) && g_app.region) {
        g_app.player_cx=g_app.region->center_cx;g_app.player_cz=g_app.region->center_cz;
        qlcg_atlas_vegetation_release(&g_app.atlas);
        g_app.view_mode=VIEW_MODE_3D;
    } else if (!g_app.region || g_app.player_cx != g_app.region->center_cx ||
               g_app.player_cz != g_app.region->center_cz) {
        app_airdrop_to_chunk(g_app.player_cx,g_app.player_cz,true);
    } else {
        qlcg_atlas_vegetation_release(&g_app.atlas);
        g_app.view_mode = VIEW_MODE_3D;
    }
}

void app_release_world(void) {
    game_army_ui_reset();
    app_reset_tutorial_toasts(true);
    game_build_close();
    game_doll_panel_close();
    app_doll_control_reset();
    g_app.inventory_ui = (InventoryUi){0};
    game_debug_cache_clear();
    app_lowres_release();
    qlcg_terrain_release_scene(&g_app.terrain);
    qlcg_atlas_release_world(&g_app.atlas);
    qlcg_region_free(g_app.region);
    g_app.region = NULL;
    qlcg_world_free(g_app.world);
    g_app.world = NULL;
    qlcg_building_item_fit_clear();
}

/* 空降到指定区块并采样 3D 山川（< 1s） */
static bool airdrop_world(MacroWorld *target,int cx,int cz,bool switch_to_3d) {
    if (!g_app.world || !target) return false;
    MacroWorld *old=g_app.world;
    double t0 = qlcg_time_ms();
    /* 采样前先有有效冰时刻，否则第一帧会出现完整冰 */
    app_ice_sync(-1);
    target->plant_calendar = &g_app.snap;
    qlcg_terrain_edit_clock(target,g_app.clock.unix_ms);
    if(target!=old) {
        target->plant_season_forced=old->plant_season_forced;
        target->ice_time=old->ice_time;target->ice_time_valid=old->ice_time_valid;
        target->astronomy_broadcast=old->astronomy_broadcast;
        target->spirit_walk=old->spirit_walk;
        qlcg_precip_sync(target,g_app.clock.unix_ms);
    }
    int cell = qlcg_world_cell_at_wxz(target,
                                      ((float)cx + 0.5f) * (float)CHUNK_SIZE,
                                      ((float)cz + 0.5f) * (float)CHUNK_SIZE);
    int season = target->plant_season_forced ? g_app.snap.season_index
               : qlcg_climate_season_index(target, cell, &g_app.snap);
    RegionData *region = qlcg_region_sample(target, cx, cz, season, &g_app.settings);
    if (!region) {
        app_push_toast_k(UI_TOAST_WARNING, NULL, tr("world.airdrop.noMemory"));
        if (!g_app.region) g_app.view_mode = VIEW_MODE_2D;
        return false;
    }
    qlcg_ice_visual_reset(&g_app.terrain);
    qlcg_terrain_clear_chunks(&g_app.terrain);
    qlcg_region_free(g_app.region);
    g_app.region = region;
    if(target!=old) target->inventory=old->inventory;
    g_app.world=target;
    app_doll_bind_inventory();
    g_app.player_cx = cx;
    g_app.player_cz = cz;
    qlcg_world_reveal_chunk(g_app.world, cx, cz);
    qlcg_terrain_set_season(&g_app.terrain, season);
    qlcg_terrain_place_player_at_spawn(&g_app.terrain, g_app.region, &g_app.settings);
    qlcg_terrain_upload_region(&g_app.terrain, g_app.region, &g_app.settings);
    g_app.terrain.flying = target->spirit_walk;
    g_app.airdrop_ms = qlcg_time_ms() - t0;
    if(target!=old) {
        qlcg_atlas_release_world(&g_app.atlas);qlcg_atlas_upload_world(&g_app.atlas,target);
        qlcg_atlas_center_on(&g_app.atlas,target,(cx+.5)*CHUNK_SIZE,(cz+.5)*CHUNK_SIZE,true);
        g_app.atlas.has_selection=false;g_app.atlas.hover_info=(ChunkInspectInfo){0};
        g_app.river_craft=(RiverCraft){0};g_app.road_craft=(RoadCraft){0};
        qlcg_astra_upload(&g_app.terrain.astronomy,&target->opt);
    }

    if (switch_to_3d) {
        qlcg_atlas_vegetation_release(&g_app.atlas);
        g_app.view_mode = VIEW_MODE_3D;
    }
    return true;
}

void app_airdrop_to_chunk(int cx,int cz,bool switch_to_3d) {
    airdrop_world(g_app.world,cx,cz,switch_to_3d);
}

bool app_doll_restore_chunk(MacroWorld *world,int cx,int cz) {
    return airdrop_world(world,cx,cz,false);
}

bool app_atlas_airdrop(double wx,double wz) {
    double lx,lz;MacroWorld *w=qlcg_infinite_resolve(g_app.world,wx,wz,&lx,&lz);
    if(!w)return false;
    double cx=floor(lx/CHUNK_SIZE),cz=floor(lz/CHUNK_SIZE);
    if(cx<INT_MIN || cx>INT_MAX || cz<INT_MIN || cz>INT_MAX)return false;
    if(w->opt.play_mode==PLAY_MODE_SURVIVAL && !qlcg_world_chunk_explored(w,(int)cx,(int)cz))return false;
    return airdrop_world(w,(int)cx,(int)cz,true);
}

static void app_replace_world(MacroWorld *world) {
    app_reset_tutorial_toasts(true);
    game_build_close();
    game_doll_panel_close();
    app_doll_control_reset();
    g_app.inventory_ui = (InventoryUi){0};
    game_debug_cache_clear();
    qlcg_atlas_release_world(&g_app.atlas);
    g_app.atlas.astronomy_overlay=false;
    g_app.atlas.eclipse_ready=false;
    g_app.river_craft=(RiverCraft){0};g_app.road_craft=(RoadCraft){0};
    qlcg_astra_release(&g_app.terrain.astronomy);
    if (g_app.region) qlcg_terrain_clear_chunks(&g_app.terrain);
    qlcg_region_free(g_app.region);
    g_app.region = NULL;
    qlcg_world_free(g_app.world);
    g_app.world = world;
    if (world && g_app.terrain.sky_prog && world->opt.astronomy_enabled)
        qlcg_astra_upload(&g_app.terrain.astronomy, &world->opt);
}

/* 重新生成预览世界 */
bool app_rebuild_creator_world(void) {
    bool playing = g_app.screen == SCREEN_IN_GAME;
    if (!playing) app_replace_world(NULL);
    MacroWorld *world = playing?qlcg_world_generate(&g_app.creator_opt):qlcg_world_generate_preview(&g_app.creator_opt);
    if (!world) {
        if (!playing) qlcg_atlas_release_world(&g_app.atlas);
        return false;
    }
    app_replace_world(world);
    qlcg_atlas_upload_world(&g_app.atlas, g_app.world);
    qlcg_atlas_reset_view(&g_app.atlas, g_app.world, false);
    app_refresh_creator_clock();
    return true;
}

static WorldCreatorOptions creator_normalized_options(const WorldCreatorOptions *opt) {
    WorldCreatorOptions norm = *opt;
    qlcg_creator_sync_civilization(&norm);
    qlcg_infinite_options(&norm);
    if (!isfinite(norm.axial_tilt_deg)) norm.axial_tilt_deg = 23.5f;
    norm.axial_tilt_deg = qlcg_clampf(norm.axial_tilt_deg, 0.0f, 60.0f);
    qlcg_sync_creator_dimensions(&norm);
    return norm;
}

static bool creator_needs_rebuild(const MacroWorld *w, const WorldCreatorOptions *norm) {
    return w->opt.play_mode != norm->play_mode ||
           w->opt.map_mode != norm->map_mode ||
           w->opt.seed != norm->seed ||
           w->opt.preset != norm->preset ||
           w->opt.terrain_recipe != norm->terrain_recipe ||
           w->opt.macro_size_idx != norm->macro_size_idx ||
           w->opt.columns != norm->columns ||
           w->opt.macro_scale_idx != norm->macro_scale_idx ||
           w->opt.chunks_per_cell != norm->chunks_per_cell ||
           fabsf(w->opt.land_ratio - norm->land_ratio) > 1e-4f ||
           fabsf(w->opt.precipitation - norm->precipitation) > 1e-4f ||
           w->opt.tectonic_activity != norm->tectonic_activity ||
           fabsf(w->opt.equator_temp - norm->equator_temp) > 1e-4f ||
           fabsf(w->opt.pole_temp - norm->pole_temp) > 1e-4f ||
           fabsf(w->opt.axial_tilt_deg - norm->axial_tilt_deg) > 1e-4f ||
           w->opt.prograde != norm->prograde ||
           w->opt.monsoon_direction != norm->monsoon_direction ||
           w->opt.spawn_as_flag != norm->spawn_as_flag ||
           w->opt.initial_doll != norm->initial_doll ||
           w->opt.flag_independence != norm->flag_independence ||
           w->opt.cave_generation != norm->cave_generation;
}

static bool creator_civ_changed(const MacroWorld *w, const WorldCreatorOptions *norm) {
    return qlcg_civ_progress(&w->opt) != qlcg_civ_progress(norm) ||
           w->opt.polity_depth_max != norm->polity_depth_max;
}

bool app_creator_atlas_dirty(void) {
    const MacroWorld *w = g_app.world;
    if (!w) return true;
    WorldCreatorOptions norm = creator_normalized_options(&g_app.creator_opt);
    return creator_needs_rebuild(w, &norm) || creator_civ_changed(w, &norm);
}

void app_sync_creator_clock(void) {
    const MacroWorld *w = g_app.world;
    const WorldCreatorOptions *opt = &g_app.creator_opt;
    if (!w) return;
    if (w->opt.calendar_mode != opt->calendar_mode ||
        w->opt.calendar_linked != opt->calendar_linked ||
        w->opt.start_year != opt->start_year ||
        w->opt.start_month != opt->start_month ||
        w->opt.start_day != opt->start_day)
        app_refresh_creator_clock();
}

bool app_sync_creator_preview(void) {
    MacroWorld *w = g_app.world;
    if (!w) return app_rebuild_creator_world();
    WorldCreatorOptions norm = creator_normalized_options(&g_app.creator_opt);
    if (creator_needs_rebuild(w, &norm)) return app_rebuild_creator_world();
    if (creator_civ_changed(w, &norm) &&
        !qlcg_world_preview_progress(w, qlcg_civ_progress(&norm), norm.polity_depth_max))
        return app_rebuild_creator_world();
    app_sync_creator_clock();
    return true;
}

void app_refresh_creator_clock(void) {
    app_new_world_clock(&g_app.clock, &g_app.creator_opt);
    qlcg_calendar_snapshot(&g_app.clock,creator_zone(),&g_app.snap);
    if (g_app.world) {
        WorldCreatorOptions *opt=&g_app.world->opt;
        opt->calendar_mode=g_app.creator_opt.calendar_mode;
        opt->calendar_linked=g_app.creator_opt.calendar_linked;
        opt->start_year=g_app.creator_opt.start_year;
        opt->start_month=g_app.creator_opt.start_month;
        opt->start_day=g_app.creator_opt.start_day;
        g_app.world->plant_calendar = &g_app.snap;
    }
    app_ice_sync(-1);
}

static bool finalize_entered_world(MacroWorld *world) {
    if (!world) return false;
    if (world != g_app.world) {
        app_replace_world(world);
        qlcg_atlas_upload_world(&g_app.atlas, g_app.world);
        qlcg_atlas_reset_view(&g_app.atlas, g_app.world, false);
    }
    WorldCreatorOptions *opt = &g_app.world->opt;
    ui_u8_copy(opt->world_name, sizeof(opt->world_name), g_app.creator_opt.world_name);
    ui_u8_copy(opt->ren_ming, sizeof(opt->ren_ming), g_app.creator_opt.ren_ming);
    ui_u8_copy(opt->seed_str, sizeof(opt->seed_str), g_app.creator_opt.seed_str);
    opt->creation_time_speed=g_app.creator_opt.creation_time_speed;
    opt->doll_quality = g_app.creator_opt.doll_quality;
    app_dev_rain_layer();
    g_app.atlas.layer_panel_open = false;
    g_app.atlas.layer_dragging = false;
    g_app.atlas.layer_scroll = 0.0f;
    app_refresh_creator_clock();
    g_app.world_menu_auto_pause = false;   /* 新建世界默认不自动暂停（同 base 默认玄虚） */
    snprintf(g_app.save_name, sizeof(g_app.save_name), "%s", g_app.world->opt.world_name);
    app_airdrop_to_chunk(g_app.world->spawn_cx, g_app.world->spawn_cz, false);
    for (int i=0;i<g_app.world->faction_count;i++) if (g_app.world->factions[i].is_player)
        qlcg_faction_set_name(&g_app.world->factions[i],opt->ren_ming);
    qlcg_doll_life_clock(g_app.world,g_app.clock.unix_ms);
    if (!app_doll_start()) {app_push_toast_k(UI_TOAST_ERROR,NULL,tr("doll.unavailable"));return false;}
    qlcg_atlas_reset_view(&g_app.atlas, g_app.world, true);
    g_app.view_mode  = VIEW_MODE_2D;
    g_app.screen     = SCREEN_IN_GAME;
    g_app.esc_paused = false;
    g_app.chat_log_count = 0;
    g_app.current_save_id[0] = '\0';
    g_app.save_idle_s = 0.0f;
    g_app.auto_save_flash = 0.0f;
    app_manual_slot_reset();
    return true;
}

/* 正式进入当前创建或载入的世界 */
void app_enter_world_from_creator(void) {
    if (!qlcg_civ_era_playable(g_app.creator_opt.civ_era) ||
        (g_app.world && !qlcg_civ_era_playable(g_app.world->opt.civ_era))) return;
    g_app.terrain.astronomy.observing = false;
    g_app.atlas.astronomy_overlay=false;
    if (!app_sync_creator_preview()) return;
    const QlcgCivGeneration *gen=&g_app.world->civ_generation;
    if (gen->polity_roots<gen->required_roots) {
        char message[192];
        snprintf(message,sizeof(message),tr("creator.civ.insufficient"),gen->polity_roots,gen->required_roots);
        app_push_toast_k(UI_TOAST_ERROR,NULL,message);
        return;
    }
    if (!qlcg_water_seed_sea(g_app.world)) return;
    qlcg_world_finish_preview(g_app.world);
    finalize_entered_world(g_app.world);
}

typedef enum {
    CREATOR_JOB_PREVIEW = 0,
    CREATOR_JOB_ENTER
} CreatorJobKind;

struct AppCreatorJob {
    CreatorJobKind kind;
    WorldCreatorOptions opt;
    MacroWorld *input_world;
    MacroWorld *result_world;
    QlcgGenProgress progress;
    double start_ms;
    volatile long done;
    bool ok, insufficient_roots, cancelled, from_mode_select;
    int polity_roots, required_roots;
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
    bool thread_ok;
#endif
};

static void creator_job_mark_done(struct AppCreatorJob *job) {
#ifdef _WIN32
    InterlockedExchange(&job->done, 1);
#else
    __atomic_store_n(&job->done, 1, __ATOMIC_RELEASE);
#endif
}

static bool creator_job_is_done(const struct AppCreatorJob *job) {
#ifdef _WIN32
    return InterlockedCompareExchange((volatile long *)&job->done, 0, 0) != 0;
#else
    return __atomic_load_n(&job->done, __ATOMIC_ACQUIRE) != 0;
#endif
}

static void creator_job_run(struct AppCreatorJob *job) {
    qlcg_gen_progress_bind(&job->progress);
    if (job->kind == CREATOR_JOB_PREVIEW) {
        qlcg_gen_progress_span(0, 1000);
        job->result_world = qlcg_world_generate_preview(&job->opt);
        job->ok = job->result_world != NULL;
    } else {
        MacroWorld *w = job->input_world;
        bool will_sea = job->opt.artificial_enabled && qlcg_water_sea_range(job->opt.civ_era) > 0;
        if (!w) {
            qlcg_gen_progress_span(0, will_sea ? 450 : 920);
            w = qlcg_world_generate_preview(&job->opt);
            if (!w) {
                job->ok = false;
                qlcg_gen_progress_bind(NULL);
                creator_job_mark_done(job);
                return;
            }
            if (w->civ_generation.polity_roots < w->civ_generation.required_roots) {
                job->insufficient_roots = true;
                job->polity_roots = w->civ_generation.polity_roots;
                job->required_roots = w->civ_generation.required_roots;
                job->result_world = w;
                job->ok = false;
                qlcg_gen_progress_bind(NULL);
                creator_job_mark_done(job);
                return;
            }
        }
        qlcg_gen_progress_span(job->input_world ? 0 : (will_sea ? 450 : 920), 940);
        if (!qlcg_water_seed_sea(w)) {
            job->result_world = w;
            job->ok = false;
            qlcg_gen_progress_bind(NULL);
            creator_job_mark_done(job);
            return;
        }
        qlcg_gen_progress_span(940, 1000);
        qlcg_gen_progress_report(QLCG_GEN_STAGE_PREPARE, 300);
        qlcg_world_finish_preview(w);
        qlcg_gen_progress_report(QLCG_GEN_STAGE_PREPARE, 900);
        job->result_world = w;
        job->ok = true;
    }
    qlcg_gen_progress_bind(NULL);
    creator_job_mark_done(job);
}

#ifdef _WIN32
static DWORD WINAPI creator_job_entry(void *ctx) {
    creator_job_run(ctx);
    return 0;
}
#else
static void *creator_job_entry(void *ctx) {
    creator_job_run(ctx);
    return NULL;
}
#endif

static bool creator_job_spawn(struct AppCreatorJob *job) {
    job->start_ms = qlcg_time_ms();
    qlcg_gen_progress_init(&job->progress);
#ifdef _WIN32
    job->thread = CreateThread(NULL, 0, creator_job_entry, job, 0, NULL);
    return job->thread != NULL;
#else
    job->thread_ok = pthread_create(&job->thread, NULL, creator_job_entry, job) == 0;
    return job->thread_ok;
#endif
}

static void creator_job_join(struct AppCreatorJob *job) {
#ifdef _WIN32
    if (job->thread) {
        WaitForSingleObject(job->thread, INFINITE);
        CloseHandle(job->thread);
        job->thread = NULL;
    }
#else
    if (job->thread_ok) {
        pthread_join(job->thread, NULL);
        job->thread_ok = false;
    }
#endif
}

static bool world_needs_sea_seed(const MacroWorld *w) {
    if (!w || !w->opt.artificial_enabled || qlcg_water_sea_seeded(w)) return false;
    for (int i = 0; i < w->faction_count; i++)
        if (w->factions[i].active && qlcg_water_sea_range(w->factions[i].era) > 0) return true;
    return false;
}

bool app_creator_job_active(void) {
    return g_app.creator_job != NULL;
}

bool app_creator_job_entering(void) {
    return g_app.creator_job && g_app.creator_job->kind == CREATOR_JOB_ENTER;
}

bool app_creator_job_visible(QlcgGenStage *stage, float *fraction) {
    if (!g_app.creator_job) return false;
    if (qlcg_time_ms() - g_app.creator_job->start_ms < 300.0) return false;
    qlcg_gen_progress_read(&g_app.creator_job->progress, stage, fraction);
    return true;
}

void app_creator_job_start_preview(bool from_mode_select) {
    if (g_app.creator_job) return;
    struct AppCreatorJob *job = calloc(1, sizeof(*job));
    if (!job) { app_sync_creator_preview(); return; }
    job->kind = CREATOR_JOB_PREVIEW;
    job->from_mode_select = from_mode_select;
    job->opt = creator_normalized_options(&g_app.creator_opt);
    g_app.atlas.dragging = false;
    g_app.creator_job = job;
    if (!creator_job_spawn(job)) {
        g_app.creator_job = NULL;
        free(job);
        app_sync_creator_preview();
    }
}

void app_creator_job_start_enter(void) {
    if (g_app.creator_job) return;
    app_text_focus_clear();
    if (!qlcg_civ_era_playable(g_app.creator_opt.civ_era)) return;
    bool clean = g_app.world != NULL && !app_creator_atlas_dirty();
    if (clean) {
        if (!qlcg_civ_era_playable(g_app.world->opt.civ_era)) return;
        const QlcgCivGeneration *gen = &g_app.world->civ_generation;
        if (gen->polity_roots < gen->required_roots) {
            char message[192];
            snprintf(message, sizeof(message), tr("creator.civ.insufficient"), gen->polity_roots, gen->required_roots);
            app_push_toast_k(UI_TOAST_ERROR, NULL, message);
            return;
        }
        if (!world_needs_sea_seed(g_app.world)) {
            app_enter_world_from_creator();
            return;
        }
    }
    g_app.terrain.astronomy.observing = false;
    g_app.atlas.astronomy_overlay = false;
    struct AppCreatorJob *job = calloc(1, sizeof(*job));
    if (!job) { app_enter_world_from_creator(); return; }
    job->kind = CREATOR_JOB_ENTER;
    job->opt = creator_normalized_options(&g_app.creator_opt);
    if (clean) {
        job->input_world = g_app.world;
        g_app.world = NULL;
    }
    g_app.creator_job = job;
    if (!creator_job_spawn(job)) {
        if (job->input_world) g_app.world = job->input_world;
        g_app.creator_job = NULL;
        free(job);
        app_enter_world_from_creator();
    }
}

void app_creator_job_poll(void) {
    struct AppCreatorJob *job = g_app.creator_job;
    if (!job || !creator_job_is_done(job)) return;
    creator_job_join(job);
    g_app.creator_job = NULL;
    if (job->cancelled) {
        MacroWorld *w = job->result_world ? job->result_world : job->input_world;
        if (w) qlcg_world_free(w);
        free(job);
        return;
    }
    if (job->kind == CREATOR_JOB_PREVIEW) {
        if (job->ok && job->result_world) {
            app_replace_world(job->result_world);
            qlcg_atlas_upload_world(&g_app.atlas, g_app.world);
            qlcg_atlas_reset_view(&g_app.atlas, g_app.world, false);
            app_refresh_creator_clock();
        } else if (job->from_mode_select) {
            qlcg_atlas_release_world(&g_app.atlas);
        }
    } else {
        if (job->ok && job->result_world) {
            finalize_entered_world(job->result_world);
        } else if (job->insufficient_roots) {
            if (job->result_world) {
                app_replace_world(job->result_world);
                qlcg_atlas_upload_world(&g_app.atlas, g_app.world);
                qlcg_atlas_reset_view(&g_app.atlas, g_app.world, false);
                app_refresh_creator_clock();
            }
            char message[192];
            snprintf(message, sizeof(message), tr("creator.civ.insufficient"), job->polity_roots, job->required_roots);
            app_push_toast_k(UI_TOAST_ERROR, NULL, message);
        } else {
            MacroWorld *w = job->result_world ? job->result_world : job->input_world;
            if (w && job->input_world == w) g_app.world = w;
            else if (w) qlcg_world_free(w);
        }
    }
    free(job);
}

void app_creator_job_cancel_and_join(void) {
    struct AppCreatorJob *job = g_app.creator_job;
    if (!job) return;
    job->cancelled = true;
    creator_job_join(job);
    g_app.creator_job = NULL;
    MacroWorld *w = job->result_world ? job->result_world : job->input_world;
    if (w) qlcg_world_free(w);
    free(job);
}

/* 从存档槽载入世界 */
bool app_load_from_save_slot(const SaveSlotInfo *slot, long offset, long size) {
    if (!slot || !slot->valid) return false;
    if (!qlcg_save_version_supported(slot->disk_version)) {
        app_push_toast_k(UI_TOAST_ERROR,NULL,tr("saves.unsupported"));return false;
    }
    g_app.creator_opt = slot->opt;
    if (!g_app.creator_opt.world_name[0])
        ui_u8_copy(g_app.creator_opt.world_name, sizeof(g_app.creator_opt.world_name), slot->world_name);
    MacroWorld *rivers=calloc(1,sizeof(*rivers));
    if (!rivers) return false;
    rivers->opt=g_app.creator_opt;
    qlcg_sync_creator_dimensions(&rivers->opt);rivers->columns=rivers->opt.columns;
    if (!qlcg_saves_read_rivers(rivers,slot,offset,size)) {
        qlcg_river_archive_free(rivers);free(rivers);
        app_push_toast_k(UI_TOAST_ERROR,NULL,tr("world.load.failed"));return false;
    }
    MacroWorld *loaded=qlcg_world_generate_for_load(&g_app.creator_opt,rivers->river_archive);
    free(rivers);
    if (!loaded || !qlcg_saves_restore_deltas(loaded, slot, offset, size)) {
        if (loaded) qlcg_world_free(loaded);
        app_push_toast_k(UI_TOAST_ERROR, NULL, tr("world.load.failed"));
        return false;
    }
    loaded->spirit_walk=slot->spirit_walk;
    app_replace_world(loaded);
    qlcg_faction_fill_missing_names(g_app.world);

    g_app.atlas.display = slot->atlas_display;
    qlcg_normalize_atlas_display(&g_app.atlas.display);
    g_app.atlas.layer_panel_open = false;
    qlcg_atlas_reset_view(&g_app.atlas, g_app.world, true);
    app_dev_rain_layer();
    g_app.atlas.layer_dragging = false;
    g_app.atlas.layer_scroll = 0.0f;
    qlcg_atlas_upload_world(&g_app.atlas, g_app.world);

    /* 玄虚随存档恢复，不再读全局设置 */
    qlcg_calendar_init(&g_app.clock, slot->calendar_mode, slot->year, slot->month, slot->day,
                       slot->mystery_time_speed);
    g_app.world_menu_auto_pause = slot->mystery_menu_auto_pause;
    snprintf(g_app.save_name, sizeof(g_app.save_name), "%s",
             slot->world_name[0] ? slot->world_name : slot->opt.world_name);
    g_app.clock.unix_ms = slot->unix_ms;
    qlcg_calendar_advance(&g_app.clock, 0.0f);
    qlcg_calendar_snapshot(&g_app.clock, 0, &g_app.snap);
    if (g_app.world) g_app.world->plant_calendar = &g_app.snap;
    app_ice_sync(-1);

    float wx = slot->player_x, wz = slot->player_z;
    app_airdrop_to_chunk((int)floorf(wx/CHUNK_SIZE), (int)floorf(wz/CHUNK_SIZE), false);
    if (!g_app.region) {
        app_release_world();
        return false;
    }
    g_app.terrain.x      = wx-g_app.region->center_x;
    g_app.terrain.y      = slot->player_y;
    g_app.terrain.z      = wz-g_app.region->center_z;
    if (!slot->spirit_walk) {
        float gh = qlcg_cave_support_at(g_app.region, g_app.terrain.x, g_app.terrain.z,
                                        slot->player_y - 1.6f, 1.6f);
        if (g_app.terrain.y < gh) g_app.terrain.y = gh + 1.6f;
    }
    g_app.terrain.yaw    = slot->player_yaw;
    g_app.terrain.pitch  = slot->player_pitch;
    g_app.terrain.flying = slot->flying;
    if (!qlcg_doll_reindex(g_app.world) || !app_doll_resume()) {app_push_toast_k(UI_TOAST_ERROR,NULL,tr("world.load.failed"));app_release_world();return false;}
    if (slot->spirit_walk) {
        bool allowed=g_app.world->opt.play_mode==PLAY_MODE_LEISURE || g_app.cheats_unlocked;
        qlcg_terrain_set_spirit_walk(&g_app.terrain,g_app.region,g_app.world,&g_app.settings,allowed);
    }
    qlcg_atlas_center_on(&g_app.atlas,g_app.world,wx,wz,true);

    g_app.screen     = SCREEN_IN_GAME;
    g_app.view_mode  = VIEW_MODE_3D;
    g_app.esc_paused = false;
    g_app.save_idle_s = 0.0f;
    g_app.auto_save_flash = 0.0f;
    ui_u8_copy(g_app.current_save_id,sizeof(g_app.current_save_id),slot->id);
    char msg[128];
    snprintf(msg, sizeof(msg), tr("world.load.done"), slot->world_name);
    app_push_toast(msg);
    return true;
}

/* 读档入口：文件 + 槽号 */
bool app_load_from_save_file(const SaveFileInfo *file, int slot) {
    if (file && slot >= 0 && slot < QLCG_SAVE_SLOT_COUNT && file->slots[slot].present &&
        !qlcg_save_version_supported(file->slots[slot].disk_version)) {
        app_push_toast_k(UI_TOAST_ERROR, NULL, tr("saves.unsupported")); return false;
    }
    if (!file) return false;
    SaveSlotInfo info;
    long offset = 0, size = 0;
    if (!qlcg_saves_load_slot(file, slot, &info, &offset, &size)) {
        app_push_toast_k(UI_TOAST_ERROR, NULL, tr("world.load.failed"));
        return false;
    }
    if (!app_load_from_save_slot(&info, offset, size)) return false;
    app_manual_slot_reset();
    return true;
}
