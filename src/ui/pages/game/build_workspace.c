#include "build_workspace.h"
#include <math.h>

BuildWorkspace workspace;

static const uint8_t house_groups[CATALOG_TEMPLATES+1]={
    [CATALOG_ROOMS]=BUILD_HG_STRUCTURE,
    [CATALOG_YARDS]=BUILD_HG_STRUCTURE,
    [CATALOG_TEMPLATES]=BUILD_HG_STRUCTURE,
    [QLCG_ITEM_FRAME]=BUILD_HG_STRUCTURE,
    [QLCG_ITEM_TENT]=BUILD_HG_STRUCTURE,
    [QLCG_ITEM_PILLAR]=BUILD_HG_STRUCTURE,
    [QLCG_ITEM_WALL]=BUILD_HG_WALLS,
    [QLCG_ITEM_FENCE]=BUILD_HG_WALLS,
    [QLCG_ITEM_DOOR]=BUILD_HG_OPENINGS,
    [QLCG_ITEM_WINDOW]=BUILD_HG_OPENINGS,
    [QLCG_ITEM_ROOF_FRAME]=BUILD_HG_ROOF,
    [QLCG_ITEM_ROOF]=BUILD_HG_ROOF,
    [QLCG_ITEM_ROOF_DECOR]=BUILD_HG_ROOF
};
static const uint8_t furniture_groups[CATALOG_TEMPLATES+1]={
    [QLCG_ITEM_RESTING]=BUILD_BG_RESTING,
    [QLCG_ITEM_LIGHT]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_PENDANT]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_FLOOR_LAMP]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_TABLE_LAMP]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_WALL_LAMP]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_FIRE]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_COOKING_FIRE]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_TORCH]=BUILD_BG_LIGHT_FIRE,
    [QLCG_ITEM_DECORATING]=BUILD_BG_DECOR,
    [QLCG_ITEM_FLOOR_DECOR]=BUILD_BG_DECOR,
    [QLCG_ITEM_TABLE_DECOR]=BUILD_BG_DECOR,
    [QLCG_ITEM_WALL_DECOR]=BUILD_BG_DECOR,
    [QLCG_ITEM_WORKBENCH]=BUILD_BG_WORK_YARD,
    [QLCG_ITEM_GARDEN]=BUILD_BG_WORK_YARD,
    [QLCG_ITEM_LIVESTOCK]=BUILD_BG_WORK_YARD,
    [CATALOG_YARDS]=BUILD_BG_WORK_YARD
};

void build_workspace_reset(void) {
    build_layers_reset();
    workspace=(BuildWorkspace){.show_zone_overlay=true,.show_parcel_badges=true,.floor=1};
    build_nav_reset();
    build_radar_reset();
}

void build_plan_switch(int plan) {
    static const int actions[]={B_SELECT,B_ZONE,B_EXPAND,B_ROAD};
    if (plan==build.plan || ((plan==PLAN_ZONE || plan==PLAN_ROAD) && !build_flags_leader())) return;
    build.plan=plan;
    build.plan_tool=PLAN_POINT;
    build.plan_assign=false;
    if (plan==PLAN_PARCEL) build.plan_map=false;
    build_set_action(actions[plan]);
    build.catalog_scroll=0;
}

void build_workspace_toggle_map(void) {
    build_plan_cancel();
    build.plan_map=!build.plan_map;
    build.plan_fit=build.plan_map;
    build.plan_pan_tool=false;
}

void build_workspace_sync(void) {
    BuildStage stage=!build.mode?BUILD_STAGE_MACRO:build.mode==BUILD_BUY?BUILD_STAGE_BUY:BUILD_STAGE_HOUSE;
    if (build.mode==BUILD_TERRAIN) workspace.house_group=BUILD_HG_SITE;
    if ((unsigned)build.filter<=CATALOG_TEMPLATES) {
        if (build.mode==BUILD_HOUSE) workspace.house_group=house_groups[build.filter];
        if (build.mode==BUILD_BUY) workspace.buy_group=furniture_groups[build.filter];
    }
    if (stage==workspace.stage) return;
    workspace.stage=stage;
    build.catalog_scroll=0;
    workspace.search[0]=0;
}

static bool enter_parcel(void) {
    if (build_can_open_parcel()) return build_open_parcel();
    int cx=(int)floorf(build.fx/32),cz=(int)floorf(build.fz/32);
    QlcgParcel parcel=build_parcel_at(cx,cz,build.fx-(cx+.5f)*32,build.fz-(cz+.5f)*32);
    QlcgParcel previous=build.parcel;
    build.parcel=parcel;
    if (build_open_parcel()) return true;
    build.parcel=previous;
    return false;
}

bool build_workspace_switch_stage(BuildStage target) {
    if (target==workspace.stage) return true;
    if (target==BUILD_STAGE_MACRO) {
        build_room_exit();
        workspace.orbit_height=0;
        build.plan=PLAN_PARCEL;
        build_mode(BUILD_MACRO);
    } else {
        if (!build.mode && !enter_parcel()) return false;
        int mode=target==BUILD_STAGE_BUY?BUILD_BUY:BUILD_HOUSE;
        if (build.mode!=mode) build_mode(mode);
        if (build.mode!=mode) return false;
    }
    build_workspace_sync();
    app_text_focus_clear();
    return true;
}

void build_cycle_shell(void) {
    workspace.shell_mode=(BuildShellMode)((workspace.shell_mode+1)%3);
}
