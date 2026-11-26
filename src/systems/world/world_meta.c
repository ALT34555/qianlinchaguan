/* planet_meta */
#include "planet_macro.h"
#include "world_caves.h"
#include "../../core/i18n.h"
#include "world_internal.h"
#include "../../core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

const int MACRO_SIZES[3] = {256, 512, 1024};
const int MACRO_SCALES[7] = {128, 200, 320, 500, 720, 960, 1250};
const char *FLOW_DIR_NAMES[8] = {"东","东北","北","西北","西","西南","南","东南"};

const char *qlcg_world_preset_name(WorldPresetId p) {
    static const char *const KEYS[5] = {
        "creator.preset.habitable", "creator.preset.primordial", "creator.preset.frozen",
        "creator.preset.archipelago", "creator.preset.redhot"
    };
    return tr(KEYS[qlcg_clampi((int)p, 0, 4)]);
}

const char *qlcg_terrain_recipe_name(MacroTerrainRecipe r) {
    static const char *const KEYS[4] = {
        "creator.macroTerrain.balanced", "creator.macroTerrain.archipelago",
        "creator.macroTerrain.mountains", "creator.macroTerrain.rift"
    };
    return tr(KEYS[qlcg_clampi((int)r, 0, 3)]);
}

const char *qlcg_climate_rule_name(MacroClimateRule c) {
    static const char *const KEYS[7] = {
        "climate.rule.0", "climate.rule.1", "climate.rule.2",
        "climate.rule.3", "climate.rule.4", "climate.rule.5", "climate.rule.6"
    };
    return tr(KEYS[qlcg_clampi((int)c, 0, 6)]);
}

const char *qlcg_macro_size_label(int idx) {
    static char buf[64];
    static const char *const KEYS[3] = {
        "creator.macroSize.0", "creator.macroSize.1", "creator.macroSize.2"
    };
    static const int SZ[3] = {256, 512, 1024};
    int i = qlcg_clampi(idx, 0, 2);
    snprintf(buf, sizeof(buf), "%s (%d)", tr(KEYS[i]), SZ[i]);
    return buf;
}

const char *qlcg_monsoon_name(int mode) {
    static const char *const KEYS[MONSOON_MODE_COUNT] = {
        "creator.monsoon.realistic", "creator.monsoon.reversed",
        "creator.monsoon.easterly", "creator.monsoon.westerly",
        "creator.monsoon.polarCyclone", "creator.monsoon.equatorCyclone"
    };
    int index = mode - MONSOON_REALISTIC;
    if (index >= 0 && index < MONSOON_MODE_COUNT) return tr(KEYS[index]);
    static char legacy[24];
    snprintf(legacy, sizeof(legacy), "%d°", mode);
    return legacy;
}

int qlcg_macro_scale_chunks(int idx) {
    return MACRO_SCALES[qlcg_clampi(idx, 0, 6)];
}

int qlcg_civ_degree_era(int degree) {
    static const uint8_t eras[]={0,1,2,3,4,4,5,5,6,6};
    return eras[qlcg_clampi(degree,0,QLCG_CIV_DEGREE_MAX)];
}

int qlcg_civ_depth_limit(int degree) {
    static const uint8_t limits[]={0,2,5,6,7,7,9,9,9,9};
    return limits[qlcg_clampi(degree,0,QLCG_CIV_DEGREE_MAX)];
}

const char *qlcg_civ_era_name(int era) {
    static const char *const keys[]={
        "creator.civ.none","creator.civ.primitive","creator.civ.early","creator.civ.ancient",
        "creator.civ.premodern","creator.civ.modern","creator.civ.future"
    };
    return tr(keys[qlcg_clampi(era,QLCG_CIV_NONE,QLCG_CIV_FUTURE)]);
}

bool qlcg_civ_era_playable(int era) {
    return era>=QLCG_CIV_NONE && era<=QLCG_CIV_FUTURE;
}

void qlcg_creator_set_degree(WorldCreatorOptions *opt,int degree,int depth) {
    opt->civ_fraction=0;
    opt->civ_degree=(uint8_t)qlcg_clampi(degree,0,QLCG_CIV_DEGREE_MAX);
    opt->civ_era=(uint8_t)qlcg_civ_degree_era(opt->civ_degree);
    opt->artificial_enabled=opt->civ_degree!=0;
    opt->polity_depth_max=degree>0?(uint8_t)qlcg_clampi(depth,1,qlcg_civ_depth_limit(opt->civ_degree)):0;
}

double qlcg_civ_progress(const WorldCreatorOptions *opt) {
    return opt->civ_degree+opt->civ_fraction/10000.;
}

double qlcg_civ_coverage(const WorldCreatorOptions *opt) {
    static const int percent[]={0,3,10,30,60,65,90,95,97,100};
    int d=opt->civ_degree;
    return d>=9?100:percent[d]+(percent[d+1]-percent[d])*opt->civ_fraction/10000.;
}

void qlcg_creator_set_progress(WorldCreatorOptions *opt,double degree,int depth) {
    int units=(int)lround(fmin(9.,fmax(0.,degree))*10000.);
    if (units<10000) units=units<5000?0:10000;
    qlcg_creator_set_degree(opt,units/10000,depth);
    opt->civ_fraction=(uint16_t)(units%10000);
}

static int year_anchor(CalendarMode mode,int degree,int modern) {
    static const int yuan[]={0,0,500,1000,1500,1750,2000,2250,2500,2750};
    if (mode==CALENDAR_YUAN) return yuan[degree];
    const int civil[]={modern,-2999,-999,1000,1800,(1800+modern)/2,modern,(modern+2500)/2,2500,2750};
    return civil[degree];
}

int qlcg_civ_start_year(CalendarMode mode,double degree,int modern) {
    if (degree<.5) return year_anchor(mode,0,modern);
    degree=fmin(9.,fmax(1.,degree));
    int d=(int)degree,a=year_anchor(mode,d,modern);
    int b=d==9?a:year_anchor(mode,d+1,modern);
    return a+(int)lround((degree-d)*(b-a));
}

double qlcg_civ_from_year(CalendarMode mode,int year,int modern,int prior) {
    if (!prior && year==year_anchor(mode,0,modern)) return 0;
    for (int d=1;d<9;d++) {
        int lo=year_anchor(mode,d,modern),hi=year_anchor(mode,d+1,modern);
        if (year<=lo) return d;
        if (year<hi) return d+(double)(year-lo)/(hi-lo);
    }
    return 9;
}

void qlcg_creator_set_civilization(WorldCreatorOptions *opt,int era,int depth) {
    static const uint8_t first_degree[]={0,1,2,3,4,6,8};
    era=qlcg_clampi(era,0,QLCG_CIV_FUTURE);
    int degree=opt->civ_degree;
    if (degree>QLCG_CIV_DEGREE_MAX || qlcg_civ_degree_era(degree)!=era) degree=first_degree[era];
    uint16_t fraction=opt->civ_fraction;
    bool same=degree==opt->civ_degree && degree>0 && degree<9 && fraction<10000;
    qlcg_creator_set_degree(opt,degree,depth);
    if (same && opt->initial_civ_limit<=QLCG_CIV_LEGACY_CONTINUOUS) opt->civ_fraction=fraction;
}

void qlcg_creator_sync_civilization(WorldCreatorOptions *opt) {
    int era=opt->civ_era,depth=opt->polity_depth_max;
    if (era<=QLCG_CIV_PRIMITIVE && opt->artificial_enabled!=(era!=QLCG_CIV_NONE))
        era=opt->artificial_enabled?QLCG_CIV_PRIMITIVE:QLCG_CIV_NONE;
    qlcg_creator_set_civilization(opt,era,depth);
    if (opt->initial_civ_limit>QLCG_CIV_USE_HABITABILITY && era>QLCG_CIV_PRIMITIVE)
        opt->polity_depth_max=(uint8_t)qlcg_clampi(depth,1,QLCG_POLITY_DEPTH_MAX);
}

void qlcg_sync_creator_dimensions(WorldCreatorOptions *opt) {
    opt->columns = opt->map_mode == WORLD_MAP_INFINITE ? 100 : MACRO_SIZES[qlcg_clampi(opt->macro_size_idx, 0, 2)];
    opt->chunks_per_cell = MACRO_SCALES[qlcg_clampi(opt->macro_scale_idx, 0, 6)];
    opt->equator_chunks = opt->columns * opt->chunks_per_cell;
}

/* 五大星球预设，对齐 WorldPresets.ts */
void qlcg_apply_world_preset(WorldCreatorOptions *opt, WorldPresetId preset) {
    opt->preset = preset;
    /* 预设只改参数与陆比降水，不动配方 */
    switch (preset) {
        case WORLD_PRESET_PRIMORDIAL:
            opt->land_ratio        = 0.8f;
            opt->precipitation     = 0.50f;
            opt->equator_temp      = 30.0f;
            opt->pole_temp         = -25.0f;
            opt->tectonic_activity = 0;
            break;
        case WORLD_PRESET_FROZEN:
            opt->land_ratio        = 0.5f;
            opt->precipitation     = 0.30f;
            opt->equator_temp      = -20.0f;
            opt->pole_temp         = -80.0f;
            opt->tectonic_activity = 5;
            break;
        case WORLD_PRESET_HABITABLE:
            opt->land_ratio        = 0.3f;
            opt->precipitation     = 1.00f;
            opt->equator_temp      = 30.0f;
            opt->pole_temp         = -25.0f;
            opt->tectonic_activity = 5;
            break;
        case WORLD_PRESET_ARCHIPELAGO:
            opt->land_ratio        = 0.2f;
            opt->precipitation     = 0.80f;
            opt->equator_temp      = 35.0f;
            opt->pole_temp         = -15.0f;
            opt->tectonic_activity = 9;
            break;
        case WORLD_PRESET_REDHOT:
            opt->land_ratio        = 0.8f;
            opt->precipitation     = 0.0f;
            opt->equator_temp      = 90.0f;
            opt->pole_temp         = 40.0f;
            opt->tectonic_activity = 9;
            break;
        default:
            opt->preset            = WORLD_PRESET_HABITABLE;
            opt->land_ratio        = 0.3f;
            opt->precipitation     = 1.00f;
            opt->equator_temp      = 30.0f;
            opt->pole_temp         = -25.0f;
            opt->tectonic_activity = 5;
            break;
    }
}

static void default_world_name(char *buf, size_t cap) {
    QlLocalTime st;
    qlcg_platform_local_time(&st);
    snprintf(buf, cap, "%s%02d%02d", tr("creator.defaultWorldName.prefix"),
             st.month, st.day);
}

/* 默认世界创建器参数（对齐 WorldCr */
WorldCreatorOptions qlcg_default_creator_options(PlayMode mode, const GameSettings *settings) {
    WorldCreatorOptions opt;
    memset(&opt, 0, sizeof(opt));
    default_world_name(opt.world_name, sizeof(opt.world_name));
    strncpy(opt.ren_ming, settings ? settings->ren_ming : "赤", sizeof(opt.ren_ming) - 1);
    opt.height_cm = settings ? settings->profile.height_cm : 170;
    opt.play_mode = mode;

    opt.seed = 20261004u;
    snprintf(opt.seed_str, sizeof(opt.seed_str), "%u", opt.seed);
    opt.macro_size_idx  = 1;
    opt.macro_scale_idx = 3;
    opt.climate_rule    = CLIMATE_WIND_FIELD;
    opt.terrain_recipe  = TERRAIN_BALANCED;
    opt.monsoon_direction = MONSOON_REALISTIC;
    opt.axial_tilt_deg  = 23.5f;
    opt.prograde        = true;
    opt.astronomy_enabled = true;
    opt.astronomy_version = 1u;
    qlcg_apply_world_preset(&opt, WORLD_PRESET_HABITABLE);
    qlcg_sync_creator_dimensions(&opt);

    /* 玄虚归世界：流速由创建页决定，全局设置不再持有 */
    opt.creation_time_speed = 72.0f;
    (void)settings;
    opt.calendar_mode       = CALENDAR_DEFAULT;
    QlLocalTime now={0};
    qlcg_platform_local_time(&now);
    opt.start_year          = -2999;
    opt.start_month         = now.month?now.month:10;
    opt.start_day           = now.day?now.day:1;

    qlcg_creator_set_degree(&opt,1,2);
    opt.spawn_as_flag      = true;
    opt.initial_doll       = true;
    opt.doll_quality       = DOLL_QUALITY_NORMAL;
    opt.cave_generation    = QLCG_CAVES_LANDFORMS;
    snprintf(opt.culture_choices[0], sizeof(opt.culture_choices[0]), "%s", qlcg_i18n_get_locale());
    strncpy(opt.faction_name, qlcg_i18n_content_text("缀红"), sizeof(opt.faction_name) - 1);
    opt.faction_main_color = settings ? settings->profile.main_color : 0xC2333FFFu;
    opt.faction_trim_color = settings ? settings->profile.trim_color : 0xE0B04AFFu;
    opt.calendar_linked=true;
    opt.initial_civ_limit  =QLCG_CIV_CONTINUOUS;
    opt.natural_expansion  = 1.0f;
    opt.natural_evolution  = 1.0f;
    opt.flag_independence  = true;
    return opt;
}
