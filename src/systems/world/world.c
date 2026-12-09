#include "systems/world/settlement/world_town.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "world_gen_progress.h"
#include "systems/world/hydrology/hydrology_oxbow.h"
/* planet */
#include "planet_macro.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/surface/local_terrain_edits.h"

#include "systems/civilization/world_civ_growth.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/water/world_water_claims.h"
#include "systems/civilization/world_civ_habitat.h"
#include "systems/civilization/world_polity.h"
#include "systems/civilization/world_governance.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/surface/surface_islands.h"
#include "world_internal.h"
#include "systems/world/road/world_road.h"
#include "world_infinite.h"
#include "systems/civilization/world_chronicle.h"
#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "systems/world/surface/surface_detail.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_water.h"
#include "systems/world/caves/cave_works.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/world/surface/surface_foundation.h"
#include "systems/world/ecology/ice_runtime.h"
#include "systems/world/astronomy/astronomy_events.h"
#include "systems/world/climate/precip.h"
#include "systems/world/gen/gen_height.h"
#include "systems/world/gen/gen_tectonics.h"
#include "systems/world/gen/gen_mountain.h"
#include "systems/world/gen/gen_recipes.h"
#include "systems/world/gen/gen_islands.h"
#include "systems/world/gen/gen_valleys.h"
#include "systems/world/climate/climate_zone.h"
#include "systems/world/hydrology/hydrology_dimensions.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

static QlcgWorldDollHooks g_world_doll_hooks;

void qlcg_world_set_doll_hooks(const QlcgWorldDollHooks *hooks) {
    if (!hooks) return;
    #define QLCG_SET_HOOK(field) if (hooks->field) g_world_doll_hooks.field = hooks->field
    QLCG_SET_HOOK(family_node_exists);
    QLCG_SET_HOOK(governance_patrol_slot);
    QLCG_SET_HOOK(crop_harvest_pending);
    QLCG_SET_HOOK(camp_chair);
    QLCG_SET_HOOK(camp_seat_occupied);
    QLCG_SET_HOOK(annex_merge_detached);
    QLCG_SET_HOOK(faction_needs_attention);
    QLCG_SET_HOOK(construction_crew_masks);
    QLCG_SET_HOOK(daily_labor);
    QLCG_SET_HOOK(offer_harvest);
    QLCG_SET_HOOK(mine_forecast);
    QLCG_SET_HOOK(is_festival_day);
    QLCG_SET_HOOK(appoint_priest);
    QLCG_SET_HOOK(spend_away_food);
    QLCG_SET_HOOK(starve_resident);
    QLCG_SET_HOOK(reclaim_count);
    QLCG_SET_HOOK(sync_population);
    QLCG_SET_HOOK(caravan_site);
    QLCG_SET_HOOK(temporary_site_at);
    QLCG_SET_HOOK(caravan_flag_at);
    QLCG_SET_HOOK(caravan_centers_advance);
    QLCG_SET_HOOK(expedition_site_key);
    QLCG_SET_HOOK(life_free);
    QLCG_SET_HOOK(armies_revalidate);
    QLCG_SET_HOOK(resolve_host_faction);
    QLCG_SET_HOOK(life_clock);
    QLCG_SET_HOOK(caravans_day);
    QLCG_SET_HOOK(armies_day);
    QLCG_SET_HOOK(armies_move_clock);
    QLCG_SET_HOOK(life_step);
    QLCG_SET_HOOK(life_calendar);
    QLCG_SET_HOOK(caravan_follow);
    QLCG_SET_HOOK(life_jump);
    QLCG_SET_HOOK(life_write);
    QLCG_SET_HOOK(armies_write);
    QLCG_SET_HOOK(life_read);
    QLCG_SET_HOOK(armies_read);
    QLCG_SET_HOOK(armies_restore);
    QLCG_SET_HOOK(family_reindex);
    #undef QLCG_SET_HOOK
}

const QlcgWorldDollHooks *qlcg_world_doll_hooks(void) {
    return &g_world_doll_hooks;
}

static bool reveal_spawn(MacroWorld *w) {
    if (w->opt.play_mode == PLAY_MODE_SURVIVAL && (!qlcg_world_flat(w) || (!w->opt.plane_x && !w->opt.plane_z))) {
        int r = QLCG_SPAWN_REVEAL_RADIUS;
        for (int dz = -r; dz <= r; ++dz) {
            int cz = w->spawn_cz + dz;
            if (cz < -w->equator_chunks / (qlcg_world_flat(w)?2:4) || cz >= w->equator_chunks / (qlcg_world_flat(w)?2:4)) continue;
            for (int dx = -r; dx <= r; ++dx) {
                if (!qlcg_world_reveal_chunk(w, w->spawn_cx + dx, cz)) return false;
            }
        }
    }
    return true;
}

static MacroWorld *generate_world(const WorldCreatorOptions *opt,struct RiverArchive *archive,bool preview,bool load_saved_state) {
    double t0 = qlcg_now_ms();
    MacroWorld *w = (MacroWorld *)calloc(1, sizeof(MacroWorld));
    if(!w) { qlcg_river_archive_dispose(archive); return NULL; }
    w->river_archive=archive;
    if (preview) {
        w->creator_regions=calloc(1,sizeof(*w->creator_regions));
        if (!w->creator_regions) {qlcg_world_free(w);return NULL;}
    }
    w->river_archive_preloaded=archive!=NULL;
    w->opt = *opt;
    qlcg_creator_sync_civilization(&w->opt);
    if (w->opt.play_mode == PLAY_MODE_SURVIVAL) inventory_seed_survival(&w->inventory);
    qlcg_infinite_options(&w->opt);
    if (!isfinite(w->opt.axial_tilt_deg)) w->opt.axial_tilt_deg = 23.5f;
    w->opt.axial_tilt_deg = qlcg_clampf(w->opt.axial_tilt_deg, 0.0f, 60.0f);
    qlcg_sync_creator_dimensions(&w->opt);

    /* 规模 64..1024 列、4 的倍数，不降档 */
    int cols = w->opt.columns;
    if (cols < 64) cols = 64;
    if (cols > 1024) cols = 1024;
    if (cols % 4) cols -= cols % 4;
    w->columns        = cols;
    w->rows           = qlcg_world_flat(w) ? cols : cols / 2;
    w->cell_count     = w->columns * w->rows;
    w->equator_chunks = w->opt.equator_chunks;
    w->circumference  = (float)w->equator_chunks * (float)CHUNK_SIZE;
    w->radius         = w->circumference / QLCG_TAU;
    /* 无量纲高度倍率 */
    w->height_scale   = qlcg_height_scale_for(&w->opt);

    int N = w->cell_count;
    w->plate_id       = (uint16_t *)calloc((size_t)N, sizeof(uint16_t));
    w->ridge_push_e   = (float *)calloc((size_t)N, sizeof(float));
    w->ridge_push_n   = (float *)calloc((size_t)N, sizeof(float));
    w->hydro_friction = (float *)calloc((size_t)N, sizeof(float));
    w->climate_zone   = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->basin          = (float *)calloc((size_t)N, sizeof(float));
    w->boundary       = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->points         = malloc((size_t)N * 3 * sizeof(*w->points));
    w->areas          = malloc((size_t)N * sizeof(*w->areas));
    w->neighbors      = malloc((size_t)N * 8 * sizeof(*w->neighbors));
    w->lengths        = malloc((size_t)N * 8 * sizeof(*w->lengths));

    w->uplift         = (float *)calloc((size_t)N, sizeof(float));
    w->rift           = (float *)calloc((size_t)N, sizeof(float));
    w->shear          = (float *)calloc((size_t)N, sizeof(float));
    w->height         = (float *)calloc((size_t)N, sizeof(float));
    w->spill          = (float *)calloc((size_t)N, sizeof(float));
    w->level          = (float *)calloc((size_t)N, sizeof(float));
    w->flow           = (double *)calloc((size_t)N, sizeof(double));
    w->catchment      = (double *)calloc((size_t)N, sizeof(double));
    w->lake_id        = (int32_t *)malloc((size_t)N * sizeof(int32_t));
    w->river_width    = (float *)calloc((size_t)N, sizeof(float));
    w->main_river_width = (float *)calloc((size_t)N, sizeof(float));
    w->river_level    = (float *)calloc((size_t)N,sizeof(float));
    w->receiver       = (int32_t *)calloc((size_t)N, sizeof(int32_t));
    w->rank           = (uint32_t *)calloc((size_t)N, sizeof(uint32_t));

    w->temperature    = (float *)calloc((size_t)N, sizeof(float));
    w->rainfall       = (float *)calloc((size_t)N, sizeof(float));
    w->evaporation    = (float *)calloc((size_t)N, sizeof(float));
    w->moisture       = (float *)calloc((size_t)N, sizeof(float));
    w->desert_factor  = (float *)calloc((size_t)N, sizeof(float));
    w->forest_bonus   = (float *)calloc((size_t)N, sizeof(float));

    w->water          = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->saline         = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->wetland_flag   = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->landform       = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));
    w->chunk_type     = (int16_t *)calloc((size_t)N, sizeof(int16_t));
    w->base_rgb       = malloc((size_t)N * 3 * sizeof(*w->base_rgb));
    w->sat_rgb        = malloc((size_t)N * 3 * sizeof(*w->sat_rgb));
    w->shade          = malloc((size_t)N * sizeof(*w->shade));

    w->claim_faction  = (int16_t *)calloc((size_t)N, sizeof(int16_t));
    w->claim_type     = (uint8_t *)calloc((size_t)N, sizeof(uint8_t));

    w->river_cap      = MAX_RIVERS + MAX_MACRO_DELTAS;
    w->rivers         = (RiverSegment *)calloc((size_t)w->river_cap, sizeof(RiverSegment));

    if (!w->points || !w->areas || !w->neighbors || !w->lengths ||
        !w->base_rgb || !w->sat_rgb || !w->shade) {
        qlcg_world_free(w);
        return NULL;
    }
    qlcg_gen_progress_subspan(0, 300);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_TERRAIN, 50);
    QlcgGenWorkers workers = { .lanes=qlcg_clampi(N/4096,1,qlcg_batch_worker_lanes()) };
    if (workers.lanes>1) workers.pool=qlcg_frame_workers_create_n(workers.lanes);
    build_sphere_grid(w);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_TERRAIN, 200);
    if (!qlcg_gen_tectonics(w,&workers)) goto failed;
    /* 山脊在抬升海平面之前叠加（对齐 base 顺序） */
    if(!qlcg_world_flat(w)) {
        qlcg_build_mountain_ridges(w);
        qlcg_apply_recipes(w);
    }
    qlcg_gen_progress_report(QLCG_GEN_STAGE_TERRAIN, 450);
    calibrate_sea_level(w);
    /* 取岛与河谷在海平面后、气候前（对齐 base） */
    if(!qlcg_world_flat(w)) qlcg_raise_macro_islands(w);
    qlcg_macro_valleys(w,&workers);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_TERRAIN, 650);
    if (!solve_climate_and_hydrology(w)) goto failed;
    int mild=-1,warm=-1,dry[2]={-1,-1};
    /* 水文之后同步放大高度与湖面 */
    for (int i = 0; i < N; i++) {
        float old = w->height[i];
        if(w->water[i]==0 || w->water[i]==3) w->generated_land_cells++;
        w->height[i] = old > 0 ? old * w->height_scale : fmaxf(-3000, old * w->height_scale);
        float climate_weight=qlcg_world_flat(w)?qlcg_infinite_climate_weight(i%cols,i/cols,cols,w->rows):1;
        w->temperature[i] -= fmaxf(0, w->height[i] - old) * 0.0065f*climate_weight;
        if (qlcg_world_border(w,i)) w->temperature[i]=15.0f;
        if (qlcg_world_flat(w) && !w->opt.plane_x && !w->opt.plane_z && !w->water[i]) {
            if(climate_weight>0) {
                if(dry[0]<0 || w->height[i]<w->height[dry[0]]) { dry[1]=dry[0]; dry[0]=i; }
                else if(dry[1]<0 || w->height[i]<w->height[dry[1]]) dry[1]=i;
            }
            if (w->temperature[i]>=8 && w->temperature[i]<18) mild=i;
            if (w->temperature[i]>=18 && w->temperature[i]<24) warm=i;
        }
        w->spill[i] *= w->height_scale;
        if (w->river_level && isfinite(w->river_level[i])) w->river_level[i] *= w->height_scale;
        if (w->water[i] == 2) w->level[i] *= w->height_scale;
    }
    for (int i = 0; i < w->lake_count; i++) {
        w->lakes[i].level *= w->height_scale;
        w->lakes[i].max_depth *= w->height_scale;
    }
    if (qlcg_world_flat(w) && !w->opt.plane_x && !w->opt.plane_z) {
        if(mild<0) {
            mild=dry[0]==warm?dry[1]:dry[0];
            if(mild>=0) w->temperature[mild]=12.0f;
        }
        if(warm<0) {
            warm=dry[0]==mild?dry[1]:dry[0];
            if(warm>=0) w->temperature[warm]=21.0f;
        }
    }
    qlcg_climate_zone_build_generated(w,&workers);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_TERRAIN, 950);

    /* 水文定稿后才允许建岛岸目录：之前不介入采样 */
    w->islands_ready = true;
    qlcg_gen_progress_subspan(300, 550);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_CIV, 0);
    bool civ_ready=load_saved_state?build_initial_civilizations_for_load(w):build_initial_civilizations(w);
    bool post_ok=civ_ready && qlcg_caves_capture_geology(w);
    if (post_ok && !load_saved_state) {
        qlcg_gen_progress_subspan(550, 980);
        qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 0);
        post_ok=qlcg_road_seed(w);
    }
    if (!post_ok || (!load_saved_state && !reveal_spawn(w))) goto failed;

    w->auto_events = true;
    if(w->spawn_cell<0)
        snprintf(w->last_event_msg,sizeof(w->last_event_msg),tr("world.infinite.ready"),w->opt.plane_x,w->opt.plane_z);
    else snprintf(w->last_event_msg, sizeof(w->last_event_msg),
             tr("world.ready"),
             w->opt.seed, qlcg_world_preset_name(w->opt.preset), w->spawn_cx, w->spawn_cz);

    w->ice_state = qlcg_ice_world_create();
    if(w->opt.astronomy_enabled) w->astra_events=qlcg_astra_events_create(w->opt.seed);
    if(w->astra_events) w->astra_events->flat=qlcg_world_flat(w);
    w->precip = qlcg_precip_create(w);
    /* 选址采样缓存随舆图重建失效 */
    qlcg_source_rivers_free(w);
    qlcg_river_surface_free(w);
    qlcg_terrain_detail_free(w);
    w->gen_ms = qlcg_now_ms() - t0;
    qlcg_gen_progress_subspan(980, 1000);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 500);
    qlcg_world_rebuild_atlas_generated(w,&workers);
    qlcg_frame_workers_free(workers.pool);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 1000);
    w->decor_ready=true;
    return w;

failed:
    qlcg_frame_workers_free(workers.pool);
    qlcg_world_free(w);
    return NULL;
}

MacroWorld *qlcg_world_generate_with_rivers(const WorldCreatorOptions *opt,struct RiverArchive *archive) {
    return generate_world(opt,archive,false,false);
}

MacroWorld *qlcg_world_generate_for_load(const WorldCreatorOptions *opt,struct RiverArchive *archive) {
    return generate_world(opt,archive,false,true);
}

static MacroWorld *new_world(const WorldCreatorOptions *opt,bool preview) {
    WorldCreatorOptions fresh=*opt;
    fresh.initial_civ_limit=QLCG_CIV_CONTINUOUS;
    MacroWorld *world=generate_world(&fresh,NULL,preview,false);
    if (world && !preview && !qlcg_water_seed_sea(world)) {
        qlcg_world_free(world);
        return NULL;
    }
    return world;
}

MacroWorld *qlcg_world_generate(const WorldCreatorOptions *opt) {return new_world(opt,false);}
MacroWorld *qlcg_world_generate_preview(const WorldCreatorOptions *opt) {return new_world(opt,true);}

void qlcg_world_finish_preview(MacroWorld *w) {
    if (w->creator_regions) {
        qlcg_civ_regions_free(w->creator_regions);
        qlcg_source_rivers_free(w);
        qlcg_caves_world_free(w);
        w->surface_revision++;
    }
    free(w->creator_regions);w->creator_regions=NULL;
    free(w->creator_links);w->creator_links=NULL;
}

bool qlcg_world_preview_civilization(MacroWorld *w,int era,int depth) {
    if (!w) return false;
    WorldCreatorOptions opt=w->opt;
    qlcg_creator_set_civilization(&opt,era,depth);
    return qlcg_world_preview_progress(w,qlcg_civ_progress(&opt),opt.polity_depth_max);
}

bool qlcg_world_preview_degree(MacroWorld *w,int degree,int depth) {
    return qlcg_world_preview_progress(w,degree,depth);
}

bool qlcg_world_preview_progress(MacroWorld *w,double degree,int depth) {
    if (!w || !w->creator_regions) return false;
    double old_degree=qlcg_civ_progress(&w->opt);
    int old_depth=w->opt.polity_depth_max;
    qlcg_creator_set_progress(&w->opt,degree,depth);
    if (old_degree==qlcg_civ_progress(&w->opt) && old_depth==w->opt.polity_depth_max) return true;
    free(w->creator_links);w->creator_links=NULL;
    if (g_world_doll_hooks.life_free) g_world_doll_hooks.life_free(w);
    free(w->polity_ties);w->polity_ties=NULL;w->polity_tie_count=0;
    free(w->annex_owners);w->annex_owners=NULL;
    qlcg_chronicle_free(w);
    qlcg_governance_free(w);
    qlcg_civ_growth_free(w);
    qlcg_civ_economy_free(w);
    qlcg_lot_free(w);
    qlcg_district_free(w);
    qlcg_road_free(w);
    qlcg_water_claims_free(w);
    if (w->jurisdiction) {free(w->jurisdiction);w->jurisdiction=NULL;w->jurisdiction_revision++;}
    qlcg_claims_clear(w);
    memset(w->factions,0,sizeof(w->factions));
    memset(w->civ_sites,0,sizeof(w->civ_sites));
    w->civ_generation=(QlcgCivGeneration){0};
    w->decor_ready=false;
    qlcg_gen_progress_subspan(0, 400);
    qlcg_gen_progress_report(QLCG_GEN_STAGE_CIV, 0);
    bool ok=build_initial_civilizations(w);
    if (ok) {
        qlcg_gen_progress_subspan(400, 1000);
        qlcg_gen_progress_report(QLCG_GEN_STAGE_ROADS, 0);
        ok=qlcg_road_seed(w);
    }
    w->decor_ready=true;
    w->explored_count=0;
    if (!ok || !reveal_spawn(w)) return false;
    qlcg_faction_fill_missing_names(w);
    qlcg_caves_refresh_reservations(w);
    return true;
}

void qlcg_world_free(MacroWorld *w) {
    if (!w) return;
    qlcg_world_finish_preview(w);
    qlcg_road_free(w);
    qlcg_water_claims_free(w);
    if (g_world_doll_hooks.life_free) g_world_doll_hooks.life_free(w);
    free(w->polity_ties);w->polity_ties=NULL;w->polity_tie_count=0;
    free(w->annex_owners);w->annex_owners=NULL;
    qlcg_governance_free(w);
    qlcg_civ_growth_free(w);
    qlcg_civ_economy_free(w);
    qlcg_infinite_free_others(w);
    qlcg_chronicle_free(w);
    qlcg_precip_free(w->precip);
    w->precip = NULL;
    free(w->astra_events);
    free(w->event_cells);
    qlcg_ice_world_free(w->ice_state);
    w->ice_state = NULL;
    qlcg_lakes_free(w);
    qlcg_islands_free(w);
    qlcg_source_rivers_free(w);
    qlcg_oxbow_free(w);
    qlcg_river_surface_free(w);
    qlcg_river_archive_free(w);
    qlcg_terrain_detail_free(w);
    qlcg_cave_works_free(w);
    qlcg_cave_water_free(w);
    qlcg_caves_world_free(w);
    free(w->cave_geology);
    free(w->cave_discoveries);
    free(w->cave_deposits);
    qlcg_lot_free(w);
    qlcg_chd_free(w);
    qlcg_local_edits_free(w);
    qlcg_surface_deltas_free(w);
    qlcg_world_atlas_rivers_free(w);
    free(w->plate_id); free(w->ridge_push_e); free(w->ridge_push_n);
    free(w->hydro_friction); free(w->climate_zone); free(w->climate_type); free(w->basin); free(w->boundary); free(w->points); free(w->areas);
    free(w->neighbors); free(w->lengths); free(w->uplift); free(w->rift);
    free(w->shear); free(w->height); free(w->spill); free(w->level);
    free(w->flow); free(w->catchment); free(w->lake_id); free(w->river_width);
    free(w->main_river_width); free(w->receiver);
    free(w->river_level);
    free(w->rank); free(w->temperature); free(w->rainfall); free(w->evaporation);
    free(w->moisture); free(w->season_amp); free(w->monsoon_amp);
    free(w->desert_factor); free(w->forest_bonus);
    free(w->water); free(w->saline); free(w->wetland_flag);
    free(w->landform); free(w->chunk_type); free(w->base_rgb); free(w->sat_rgb);
    qlcg_district_free(w);
    free(w->shade); free(w->jurisdiction); free(w->claim_faction); free(w->claim_type); free(w->explored_chunks);
    qlcg_claims_free(w);
    free(w->rivers); free(w->lakes); free(w->macro_islands);
    free(w);
}

int qlcg_world_cell_at_wxz(const MacroWorld *w, float wx, float wz) {
    return qlcg_macro_cell_at(w,wx,wz);
}

void qlcg_world_cell_center(const MacroWorld *w, int cell, float *wx, float *wz) {
    int col = cell % w->columns;
    int row = cell / w->columns;
    *wx = (((float)col + 0.5f) / (float)w->columns - 0.5f) * w->circumference;
    *wz = (((float)row + 0.5f) / (float)w->rows - 0.5f) * qlcg_world_depth(w);
}

/* 九点样本与分类计算分离 */
static void inspect_sampled_chunk(const MacroWorld *w,int cx,int cz,const QlcgNaturalSurfacePoint ground[9],
                                  const SurfaceWater *center,bool with_artificial,ChunkInspectInfo *out) {
    memset(out, 0, sizeof(*out));
    out->cx = cx;
    out->cz = cz;
    float wx = ((float)cx + 0.5f) * (float)CHUNK_SIZE;
    float wz = ((float)cz + 0.5f) * (float)CHUNK_SIZE;
    const MacroWorld *root=w;
    if (qlcg_world_flat(w)) {
        double lx=wx,lz=wz;const MacroWorld *owner=qlcg_infinite_resolve(w,wx,wz,&lx,&lz);
        if (owner) {w=owner;wx=(float)lx;wz=(float)lz;}
    }
    int cell = qlcg_world_cell_at_wxz(w, wx, wz);
    out->cell_id   = cell;
    out->macro_col = cell % w->columns;
    out->macro_row = cell / w->columns;
    out->climate_zone = (uint8_t)qlcg_climate_zone_cell(w, cell);

    SurfaceWater water=*center;
    float hs[9];
    bool is_fall=false;
    for (int i=0;i<9;i++) {
        hs[i]=ground[i].height;
        is_fall|=ground[i].water_kind==WATER_KIND_FALL;
    }
    float relief,slope,relative;
    qlcg_chunk_shape(hs,&relief,&slope,&relative);

    float aridity = w->rainfall[cell] / fmaxf(150.0f, w->evaporation[cell]);
    float temp = w->temperature[cell];
    /* 区块水体以点级采样为准 */
    int kind=ground[4].water_kind;
    bool is_riv = kind == WATER_KIND_RIVER || kind == WATER_KIND_FALL;
    bool is_wat = kind == WATER_KIND_SEA || kind == WATER_KIND_LAKE || kind == WATER_KIND_STATIC;

    out->natural_type_id = qlcg_classify_chunk(is_wat, is_riv, is_fall,
                                         w->wetland_flag[cell] != 0 && !ground[4].salt_source,
                                         ground[4].salt_source || (!water.fresh && w->saline[cell] != 0),
                                         hs[4], temp, aridity, relief, slope, relative);
    out->natural_type_def=qlcg_get_chunk_type(out->natural_type_id);
    out->elevation = water.bed;
    out->water_level = water.level;
    out->temperature = temp;
    out->moisture    = w->moisture[cell];
    out->lon_deg = (wx / w->circumference) * 360.0f;
    out->lat_deg = -(wz / qlcg_world_depth(w)) * 180.0f;
    out->discharge   = water.discharge;
    out->river_width = water.width_m * 0.5f;
    out->river_depth = water.depth;
    out->landform    = (SpecialLandform)w->landform[cell];

    if (is_riv && hypotf(ground[4].flow_x,ground[4].flow_z)>.1f) {
        float ang = atan2f(-ground[4].flow_z,ground[4].flow_x);
        int dir8 = ((int)roundf(ang / (QLCG_PI * 0.25f)) + 8) % 8;
        out->flow_dir_name = FLOW_DIR_NAMES[dir8];
    } else {
        out->flow_dir_name = "无流动 (静水或高地)";
    }

    if (!with_artificial) return;
    out->artificial_type_id=qlcg_civ_artificial_chunk_type(root,cx,cz,-1);
    if (root->opt.artificial_enabled && kind!=WATER_KIND_DRY) {
        QlcgWaterTarget target;
        if (out->artificial_type_id!=QLCG_CHUNK_COMMUNITY_CENTER && !qlcg_chunk_is_farm(out->artificial_type_id) &&
            qlcg_water_target(w,wx,wz,&target)) {
            int owner=qlcg_water_owner(w,&target);
            out->artificial_type_id=owner>=0?QLCG_CHUNK_OWNED:0;
            if (owner>=0) out->territory=w->factions+owner;
            return;
        }
    }
    int local_cx=(int)floorf(wx/CHUNK_SIZE),local_cz=(int)floorf(wz/CHUNK_SIZE);
    const QlcgChunkClaim *claim=qlcg_claims_at(w,local_cx,local_cz);
    int fid=claim?claim->faction:(!w->chunk_claims&&w->claim_faction?w->claim_faction[cell]:-1);
    if (w->districts) fid=qlcg_district_owner(w,local_cx,local_cz);
    else if (!claim && w->jurisdiction && !is_wat) fid=w->jurisdiction[cell];
    if (root->opt.artificial_enabled && w->opt.artificial_enabled && fid >= 0 && fid < w->faction_count && w->factions[fid].active) {
        out->territory = &w->factions[fid];
    }
}

void qlcg_world_inspect_sampled_chunk(const MacroWorld *w,int cx,int cz,const QlcgNaturalSurfacePoint ground[9],
                                      const SurfaceWater *center,ChunkInspectInfo *out) {
    inspect_sampled_chunk(w,cx,cz,ground,center,true,out);
}

static void inspect_chunk(const MacroWorld *w,int cx,int cz,bool with_artificial,ChunkInspectInfo *out) {
    QlcgNaturalSurfacePoint ground[9];
    SurfaceWater water={0};
    const float step=CHUNK_SIZE*.5f;
    float base_x=(float)cx*CHUNK_SIZE,base_z=(float)cz*CHUNK_SIZE;
    QlcgFoundations sites;
    if (with_artificial) qlcg_foundations_collect(w,base_x+step,base_z+step,false,&sites);
    for(int oz=0;oz<3;oz++) for(int ox=0;ox<3;ox++) {
        int i=oz*3+ox;
        qlcg_sample_surface_water_prepared(w,i==4 && with_artificial?&sites:NULL,base_x+ox*step,base_z+oz*step,0,
            NULL,NULL,NULL,NULL,NULL,NULL,NULL,NULL,i==4?&water:NULL,NULL,ground+i);
    }
    inspect_sampled_chunk(w,cx,cz,ground,&water,with_artificial,out);
}
void qlcg_world_inspect_chunk(const MacroWorld *w,int cx,int cz,ChunkInspectInfo *out) {
    inspect_chunk(w,cx,cz,true,out);
}
void qlcg_world_inspect_natural_chunk(const MacroWorld *w,int cx,int cz,ChunkInspectInfo *out) {
    inspect_chunk(w,cx,cz,false,out);
}

const char *qlcg_inspect_display_name(const MacroWorld *w,const ChunkInspectInfo *info) {
    const ChunkTypeDef *type=qlcg_inspect_display_type(info);
    if (type && type->id==QLCG_CHUNK_COMMUNITY_CENTER) return qlcg_site_display_name(w,info->cx,info->cz);
    return qlcg_chunk_type_name(type);
}

static uint64_t explored_chunk_key(const MacroWorld *w, int cx, int cz) {
    int width = w->equator_chunks;
    if (qlcg_world_flat(w)) return ((uint64_t)(uint32_t)cx<<32)|(uint32_t)cz;
    int half_height = width / 4;
    if (cz < -half_height || cz >= half_height) return UINT64_MAX;
    int col = wrap_col(cx % width + width / 2, width);
    return (uint64_t)(cz + half_height) * (uint64_t)width + (uint64_t)col;
}

static size_t explored_lower_bound(const MacroWorld *w, uint64_t key) {
    size_t lo = 0, hi = w->explored_count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (w->explored_chunks[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

bool qlcg_world_chunk_explored(const MacroWorld *w, int cx, int cz) {
    if (w->opt.play_mode != PLAY_MODE_SURVIVAL) return true;
    uint64_t key = explored_chunk_key(w, cx, cz);
    size_t at = explored_lower_bound(w, key);
    return at < w->explored_count && w->explored_chunks[at] == key;
}

bool qlcg_world_reveal_chunk(MacroWorld *w, int cx, int cz) {
    if (w->opt.play_mode != PLAY_MODE_SURVIVAL) return true;
    uint64_t key = explored_chunk_key(w, cx, cz);
    if (!qlcg_world_flat(w) && key == UINT64_MAX) return false;
    size_t at = explored_lower_bound(w, key);
    if (at < w->explored_count && w->explored_chunks[at] == key) return true;
    if (w->explored_count == w->explored_capacity) {
        size_t cap = w->explored_capacity ? w->explored_capacity * 2 : 128;
        if (cap > SIZE_MAX / sizeof(*w->explored_chunks)) return false;
        uint64_t *grown = realloc(w->explored_chunks, cap * sizeof(*grown));
        if (!grown) return false;
        w->explored_chunks = grown;
        w->explored_capacity = cap;
    }
    memmove(w->explored_chunks + at + 1, w->explored_chunks + at,
            (w->explored_count - at) * sizeof(*w->explored_chunks));
    w->explored_chunks[at] = key;
    ++w->explored_count;
    return true;
}

/* 人工世界：按日历推进自然扩张、自然进化与 */
