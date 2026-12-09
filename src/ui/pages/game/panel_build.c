#include "build_workspace.h"
#include "systems/operations/ops_army.h"
#include "systems/operations/ops_caravan.h"
#include "app/app_doll_control.h"
#include "systems/world/world_infinite.h"
#include "ui/ui_sprite.h"
#include "systems/model/plants/plant_material.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

BuildEditor build;
const QlcgLot *build_lot(void) {return qlcg_lot_at(build.world,build.cx,build.cz);}
bool game_build_open(void) {return build.region && build.world==g_app.world && g_app.screen==SCREEN_IN_GAME;}
bool game_build_editing(void) {return game_build_open() && build.flag_page==FLAG_EDIT;}
bool game_build_stores_open(void) {return game_build_open() && build.flag_page==FLAG_STORES;}
bool game_build_pointer_down(UiContext *ui) {return build_nav_pointer_down(ui) || flag_warehouse_pointer_down(ui);}
void game_build_pointer_cancel(void) {
    build_nav_cancel();workspace.radar_dragging=false;
    build_plan_cancel();build_road_cancel_pointer();flag_warehouse_pointer_cancel();
    if(!build.mode && build.plan==PLAN_PARCEL) build.area_drag=false;
    build.ui_pointer=build.catalog_moved=false;
    build.catalog_drag=0;
    build.ui_slider=0;
}
bool game_build_warehouse_dragging(void) {return flag_warehouse_dragging();}
bool build_contains(int cx,int cz) {
    if(build.parcel.width) {
        if(build.parcel.type!=LOT_CUSTOM) return false;
        QlcgParcel local=qlcg_parcel_local(build.parcel,cx,cz);
        const QlcgLot *part=qlcg_lot_at(build.world,cx,cz);
        QlcgCivTerritory t;
        if(!part || !qlcg_civ_territory_at(build.world,cx,cz,&t) || t.faction!=build.faction) return false;
        if(!part->parcel_count) return qlcg_parcel_equal(build.parcel,build_parcel_at(cx,cz,0,0));
        for(unsigned i=0;i<part->parcel_count;i++) if(qlcg_parcel_equal(local,part->parcels[i])) return true;
        return false;
    }
    const QlcgLot *lot=build_lot();
    if(!lot || lot->type!=LOT_CUSTOM || lot->parcel_count) return false;
    int dx=cx-build.cx+lot->offset_x,dz=cz-build.cz+lot->offset_z;
    if(dx<0 || dz<0 || dx>lot->extra_x || dz>lot->extra_z) return false;
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t) || t.faction!=build.faction) return false;
    const QlcgLot *cell=qlcg_lot_local(t.owner,t.cx,t.cz);
    return cell && cell->type==LOT_CUSTOM && cell->offset_x==dx && cell->offset_z==dz &&
           cell->extra_x==lot->extra_x && cell->extra_z==lot->extra_z;
}
static bool can_enter(void) {
    return g_app.screen==SCREEN_IN_GAME && g_app.view_mode==VIEW_MODE_3D && g_app.world && g_app.region &&
        g_app.world->opt.artificial_enabled && (app_doll_controlled(NULL) || g_app.world->opt.play_mode==PLAY_MODE_LEISURE) &&
        !g_app.esc_paused && !g_app.chat_open && !game_inventory_modal() && !g_app.settings_in_drawer &&
        !g_app.touch_layout_edit && !game_doll_panel_open() && !settings_confirm_active() &&
        g_app.terrain.eng_tool==ENG_TOOL_NONE && (!g_app.terrain.external_camera || g_app.terrain.camera_reticle_visible);
}
static bool can_edit(const QlcgCivTerritory *t) {
    if (!qlcg_faction_has_territory(t->faction)) return false;
    if (t->faction->is_player) return true;
    TerrainDollRef ref;MacroWorld *owner=NULL;int faction=-1;
    return app_doll_controlled(&ref) && app_doll_lookup(ref,&owner,&faction) && owner==t->owner &&
           faction==t->faction->id && qlcg_civ_player_is_leader(owner,t->faction);
}
static const QlcgLotEntry *camp_site(int cx,int cz,const MacroWorld **home,BuildSiteKind *kind) {
    const QlcgLotEntry *site=qlcg_caravan_flag_at(g_app.world,cx,cz,home);
    if (site) {*kind=BUILD_CARAVAN_SITE;return site;}
    site=qlcg_main_flag_at(g_app.world,cx,cz,home);
    *kind=site?BUILD_MAIN_FLAG:BUILD_COMMUNITY_CENTER;
    return site;
}
static const TerritoryFaction *site_owner(int cx,int cz,bool management) {
    const MacroWorld *home=NULL;
    BuildSiteKind kind;
    const QlcgLotEntry *site=camp_site(cx,cz,&home,&kind);
    if (site) {
        const TerritoryFaction *f=home->factions+site->faction;
        QlcgDollRef actor;
        if (!app_doll_controlled(&actor)) return NULL;
        if (kind==BUILD_MAIN_FLAG) return !management &&
            (f->is_player || qlcg_civ_player_is_leader(home,f))?f:NULL;
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,site->faction);
        return !management && camp && camp->caravan.leader_id==actor.id &&
            actor.plane_x==home->opt.plane_x && actor.plane_z==home->opt.plane_z &&
            !strcmp(camp->faction_uid,actor.camp_uid)?f:NULL;
    }
    QlcgCivTerritory flag;
    if (!qlcg_civ_territory_at(g_app.world,cx,cz,&flag) ||
        flag.type!=QLCG_CENTER_CHUNK ||
        (management && !can_edit(&flag) && !qlcg_doll_can_assign_home(flag.owner,flag.faction))) return NULL;
    return flag.faction;
}
MacroWorld *build_flag_home(void) {
    if(!game_build_open() || build.region!=g_app.region || !can_enter()) return NULL;
    float x=(build.flag_cx+.5f)*CHUNK_SIZE,z=(build.flag_cz+.5f)*CHUNK_SIZE;
    bool management=build.flag_page!=FLAG_ACTIONS && build.flag_page!=FLAG_HISTORY && build.flag_page!=FLAG_GOVERNANCE;
    if (management && !app_doll_controlled(NULL)) return NULL;
    BuildSiteKind kind;
    const QlcgLotEntry *site=camp_site(build.flag_cx,build.flag_cz,NULL,&kind);
    if (kind!=build.site_kind || (site && site->lot.seed!=build.site_seed)) return NULL;
    if (kind==BUILD_MAIN_FLAG && build.flag_page==FLAG_STORES) management=false;
    else if (kind!=BUILD_COMMUNITY_CENTER && build.flag_page!=FLAG_ACTIONS) return NULL;
    const TerritoryFaction *f=site_owner(build.flag_cx,build.flag_cz,management);
    if(!f || f!=build.faction || strcmp(f->uid,build.flag_uid)) return NULL;
    double lx,lz;
    return qlcg_infinite_resolve(build.world,x,z,&lx,&lz);
}
static bool expedition_prompt(float wx,float wz,bool pack) {
    const MacroWorld *home=NULL;
    const QlcgLotEntry *site=qlcg_temporary_site_at(g_app.world,(int)floorf(wx/CHUNK_SIZE),
                                                 (int)floorf(wz/CHUNK_SIZE),&home);
    QlcgDollRef actor;
    return site && site->expedition && app_doll_controlled(&actor) &&
        qlcg_army_camp_action((MacroWorld *)home,site->expedition,actor,pack);
}

static bool prompted(void) {
    AimProbeResult *aim=&g_app.terrain.aim;
    return can_enter() && aim->kind==AIM_HIT_FLAG && aim->dist_m<=QLCG_FLAG_INTERACT_REACH &&
        (site_owner((int)floorf(aim->wx/CHUNK_SIZE),(int)floorf(aim->wz/CHUNK_SIZE),false) ||
         expedition_prompt(aim->wx,aim->wz,false));
}
static UiRect prompt_rect(UiContext *ui) {
    float w=fminf(164*ui->met.size,ui->win_w*.7f),h=38*ui->met.size;
    float x=g_app.terrain.external_camera?g_app.terrain.camera_reticle[0]:.5f;
    float y=g_app.terrain.external_camera?g_app.terrain.camera_reticle[1]:.5f;
    return (UiRect){qlcg_clampf(x*ui->win_w-w*.5f,0,ui->win_w-w),fminf(ui->win_h-h,y*ui->win_h+24*ui->met.size),w,h};
}
bool game_build_prompt_over(UiContext *ui) {
    if(!g_app.settings.touch_controls || !prompted()) return false;
    UiRect r=prompt_rect(ui);return ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);
}
void game_build_prompt(UiContext *ui) {
    if(!prompted()) return;
    UiRect r=prompt_rect(ui);
    int cx=(int)floorf(g_app.terrain.aim.wx/CHUNK_SIZE),cz=(int)floorf(g_app.terrain.aim.wz/CHUNK_SIZE);
    const char *label=expedition_prompt(g_app.terrain.aim.wx,g_app.terrain.aim.wz,false)?tr("gov.withdraw"):
        qlcg_site_display_name(g_app.world,cx,cz);
    if(g_app.settings.touch_controls) {
        if(ui_button(ui,r.x,r.y,r.w,r.h,label,true,false)) {
            game_build_interact();ui_pointer_consume(ui);
        }
        const SpriteDef *sprite=ui_sprite_by_name("btn-interact");
        if(sprite) ui_sprite_icon4(ui,sprite,r.x+4,r.y+4,r.h-8,tk_of(ui,QL_SURFACE),tk_of(ui,QL_PRIMARY_UI),tk_of(ui,QL_ACCENT_UI));
    } else {
        const QlBind *bind=&g_app.settings.binds[ACT_INTERACT];
        char key[64], hint[128];
        qlcg_bind_key_label(bind->key,bind->mods,key,sizeof(key));
        snprintf(hint,sizeof(hint),"[%s] %s",key,label);
        ui_draw_rect(ui,r.x,r.y,r.w,r.h,with_alpha(ui->pal.bg_card,.94f));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,14*ui->met.scale,true,r.x+4*ui->met.size,r.y+r.h*.21f,
            r.w-8*ui->met.size,1,hint,ui->pal.text_main);
    }
}
static bool open_editor(const TerritoryFaction *f,int cx,int cz,int flag_x,int flag_z,bool remote) {
    RegionData *region=g_app.region;
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
    if (!remote) {
        qlcg_region_stream_require(region,x-region->center_x,z-region->center_z);
        if (!qlcg_region_chunk_at(region,x-region->center_x,z-region->center_z,NULL,NULL)) return false;
    }
    if (g_app.inventory_ui.quick) game_inventory_quick_toggle();
    build=(BuildEditor){.world=g_app.world,.region=region,.faction=f,.cx=cx,.cz=cz,.flag_cx=flag_x,.flag_cz=flag_z,.from_atlas=remote,
        .flag_page=remote?FLAG_EDIT:FLAG_ACTIONS,.flag_choice=0,
        .fx=x,.fz=z,.pitch=-.96f,.yaw=.32f,.distance=90,.grid=true,
        .lot_type=LOT_CUSTOM,.plan=PLAN_ZONE,.action=B_ZONE,.moving=-1,.width=32,.depth=32,.brush=4,.strength=.75f,.season=-1,
        .seed=g_app.world->opt.seed,.entered_ms=qlcg_time_ms(),.last_x=g_app.ui.mouse_x,.last_y=g_app.ui.mouse_y};
    build_workspace_reset();
    memcpy(build.flag_uid,f->uid,sizeof(build.flag_uid));
    app_key_track_clear();ui_touch_reset(&g_app.touch);app_set_mouse_lock(false);
    return true;
}
bool game_build_interact(void) {
    TerrainToolHit hit;
    if (game_build_open() || !can_enter() ||
        !qlcg_terrain_tool_target(&g_app.terrain,g_app.region,g_app.world,QLCG_FLAG_INTERACT_REACH,&hit) || hit.kind!=AIM_HIT_FLAG) return false;
    if (expedition_prompt(hit.wx,hit.wz,true)) {
        qlcg_region_stream_sync_changed(g_app.region,g_app.region->climate_season,&g_app.settings);
        return true;
    }
    int cx=(int)floorf(hit.wx/CHUNK_SIZE),cz=(int)floorf(hit.wz/CHUNK_SIZE);
    const TerritoryFaction *f=site_owner(cx,cz,false);
    if (!f || !open_editor(f,cx,cz,cx,cz,false)) return false;
    const QlcgLotEntry *site=camp_site(cx,cz,NULL,&build.site_kind);
    if (site) build.site_seed=site->lot.seed;
    return true;
}
bool game_build_remote_at(double x,double z) {
    QlcgCivTerritory t;
    int cx=(int)floor(x/CHUNK_SIZE),cz=(int)floor(z/CHUNK_SIZE);
    if (game_build_open() || !g_app.region || !app_doll_controlled(NULL) || g_app.view_mode!=VIEW_MODE_2D ||
        !g_app.world) return false;
    if (qlcg_main_flag_at(g_app.world,cx,cz,NULL) || qlcg_temporary_site_at(g_app.world,cx,cz,NULL)) return false;
    double lx,lz;
    MacroWorld *owner=qlcg_infinite_resolve(g_app.world,x,z,&lx,&lz);
    QlcgWaterTarget target;
    if (owner && qlcg_water_target(owner,lx,lz,&target)) {
        int id=qlcg_water_owner(owner,&target);
        if (id<0) return false;
        t=(QlcgCivTerritory){.owner=owner,.faction=owner->factions+id,
            .cx=(int)floor(lx/CHUNK_SIZE),.cz=(int)floor(lz/CHUNK_SIZE)};
        if (!qlcg_claims_canonical(owner,&t.cx,t.cz)) return false;
    } else if (!qlcg_civ_territory_at(g_app.world,cx,cz,&t)) return false;
    if (!can_edit(&t)) return false;
    app_toggle_world_view();
    if (!can_enter()) {g_app.view_mode=VIEW_MODE_2D;return false;}
    qlcg_lot_models_init();
    return open_editor(t.faction,cx,cz,cx+(t.faction->cx-t.cx),cz+(t.faction->cz-t.cz),true);
}
bool game_build_remote(int cx,int cz) {
    return game_build_remote_at((cx+.5)*CHUNK_SIZE,(cz+.5)*CHUNK_SIZE);
}
void game_build_close(void) {
    if(!build.region || !build_session_revert()) return;
    flag_warehouse_pointer_cancel();
    flag_history_close();
    flag_governance_close();
    build_forget();
    build_workspace_reset();
    app_text_focus_clear();
    build_preview_release();
    build_thumbnail_release(&g_app.ui);
    if (build.from_atlas) g_app.view_mode=VIEW_MODE_2D;
    if (build.region==g_app.region)
        qlcg_region_stream_require(build.region,g_app.terrain.x,g_app.terrain.z);
    build=(BuildEditor){0};
    g_app.terrain.probe_cache.valid=false;app_key_track_clear();
}
void build_enter_planning(void) {
    if (build.site_kind!=BUILD_COMMUNITY_CENTER || !qlcg_faction_has_territory(build.faction)) return;
    build_workspace_reset();
    build.flag_page=FLAG_EDIT;
    build.plan=PLAN_ZONE;build.plan_tool=PLAN_POINT;
    build_set_action(B_ZONE);
    build.entered_ms=qlcg_time_ms();
    qlcg_lot_models_init();
}
void build_saved_return(void) {
    build.dialog=BUILD_DIALOG_NONE;
    if(build.mode!=BUILD_MACRO) {
        build.plan=PLAN_PARCEL;
        build_mode(BUILD_MACRO);
    } else if(build.from_atlas) {
        game_build_close();
    } else {
        build.plan_map=build.plan_assign=false;
        build.parcel=(QlcgParcel){0};
        build.catalog_scroll=0;
        build.flag_page=FLAG_ACTIONS;
    }
}
void build_grab_parcel(void) {
    if(build.mode!=BUILD_MACRO || build.plan!=PLAN_PARCEL) return;
    build.plan_assign=false;
    build_set_action(B_SELECT);
}
void build_mode(int mode) {
    build_stroke_end();
    if(mode && (!build_parcel_selected() || !qlcg_parcel_intersects(build.parcel,(QlcgParcel){build.cx*32,build.cz*32,32,32}))) build.parcel=build_parcel_at(build.cx,build.cz,0,0);
    if(mode && (!build_lot() || build_lot()->type!=LOT_CUSTOM || (build.parcel.width && build.parcel.type!=LOT_CUSTOM))) {
        snprintf(build.message,sizeof(build.message),"先选择己方区块，再点“编辑此用地”");return;
    }
    build_plan_cancel();build.plan_map=false;build.plan_assign=false;
    bool changed_layer=(!mode)!=(!build.mode);
    build.surface.sources=0;build.energy_cached=false;build.copy_appearance=(QlcgBuildingAppearance){0};
    build.copy_planting_count=0;
    build.copy_scale=1;build.mode=mode;build.action=mode?B_PLACE:B_SELECT;build.moving=-1;build.moving_plant=false;build.has_start=false;
    build.filter=mode==BUILD_HOUSE?CATALOG_ROOMS:mode==BUILD_BUY?QLCG_ITEM_SEAT:0;
    build.catalog_scroll=0;
    build.manual_yaw=false;build.area_drag=false;build.styles=false;build.message[0]=0;
    if(changed_layer) {
        build.entered_ms=0;
        build.fx=(build.cx+.5f)*32;build.fz=(build.cz+.5f)*32;
        QlcgParcel r=build_active_bounds();
        if(mode) {build.fx=r.x+r.width*.5f;build.fz=r.z+r.depth*.5f;}
        build.distance=mode?fmaxf(12,1.22f*fmaxf(r.width,r.depth)):90;build.pitch=-.96f;build.view=0;
    }
    if(mode==BUILD_BUY) build.model=qlcg_building_item_handle("item_seating_slatbackchair_1");
    if(mode==BUILD_HOUSE) for(int ordinal=0;;ordinal++) {
        int i=qlcg_lot_style_unit(build.pack,ordinal);
        if(i<0) break;
        const QlcgBuildingModel *model=qlcg_lot_model(i);
        if(model&&model->kind==QLCG_BUILDING_ROOM) {build.model=i;break;}
    }
}
void build_back(void) {
    if(build.plan_drag) {build_plan_cancel();return;}
    build_stroke_end();
    if(build.action==B_ROAD && build.area_drag) {build_road_cancel_pointer();return;}
    if(build.road_points) {build.road_points=build.road_redo_points=0;return;}
    if(build.styles) {build.styles=false;return;}
    if(build.plan_assign) {build.plan_assign=false;return;}
    if(!build.mode && build.action==B_RESIZE) {build_grab_parcel();return;}
    if(build.plan_map) {build.plan_map=false;return;}
    if(build_surface_tool()) {
        if(build.surface.texture_picker) build.surface.texture_picker=false;
        else if(build.surface.sources && build.surface.picker) build.surface.picker=SURFACE_CLOSED;
        else build_surface_tool_set();
        return;
    }
    if(build.moving>=0 || build.moving_plant || build.has_start || build.area_drag) {build.moving=-1;build.moving_plant=false;build.has_start=false;build.area_drag=false;}
    else if(build.mode) build_mode(BUILD_MACRO);
    else build_dialog_open(BUILD_DIALOG_CANCEL);
}
void build_rotate(void) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(build.model);
    bool furniture=build.mode==BUILD_BUY && (!item || item->category!=QLCG_ITEM_DOOR);
    float step=furniture?(qlcg_platform_key_down(QL_KEY_MENU)?1:45):90;
    build.angle=fmodf(build.angle+step,360);build.manual_yaw=true;
}
void game_build_key(unsigned key,bool repeat) {
    if(build.flag_page!=FLAG_EDIT) {if(!repeat) flag_actions_key(key);return;}
    if(build.dialog) {
        if (!repeat && key==QL_KEY_ESCAPE) build.dialog=BUILD_DIALOG_NONE;
        else if (!repeat && key==QL_KEY_RETURN) build_dialog_accept(false);
        return;
    }
    if(key==QL_KEY_ESCAPE && !repeat) {
        build_nav_cancel();
        if (workspace.room_mode!=BUILD_ROOM_OFF && !build.styles && !build.surface.picker) build_room_exit();
        else build_back();
        return;
    }
    bool ctrl=qlcg_platform_key_down(QL_KEY_CONTROL);
    if (!repeat && ctrl && key=='S') {build_dialog_open(BUILD_DIALOG_CONFIRM);return;}
    if(!repeat && ctrl && (key=='Z'||key=='Y')) {
        build_workspace_history(key=='Y');
        return;
    }
    if (!repeat && !ctrl) {
        if (key>='1' && key<='3') {build_workspace_switch_stage((BuildStage)(key-'1'));return;}
        if (key=='H' && build.mode) {build_cycle_shell();return;}
        if (key=='M' && !build.mode) {build_workspace_toggle_map();return;}
        if (key=='T' && build_can_edit_surface()) {build_surface_tool_set();return;}
    }
    if(build.action==B_ROAD && !repeat) {
        if(key=='V') {build_road_set_tool(ROAD_GRAB);return;}
        if(key=='X' || key==QL_KEY_DELETE) {build_road_set_tool(ROAD_DELETE);return;}
        if(key==QL_KEY_BACK && build.road_points) {build.road_points--;return;}
        if(key==QL_KEY_RETURN) {build_road_finish();return;}
    }
    if(!repeat && key=='R') build_rotate();
    if(!repeat && key=='G') build.grid=!build.grid;
    if(!build.mode && !repeat && key=='V') build_grab_parcel();
    if(build.mode && !repeat && (key=='V'||key=='X'||key=='K'||key==QL_KEY_DELETE)) {
        build_set_action(key=='V'?B_MOVE:key=='K'?B_COPY:B_REMOVE);
    }
}
MacroWorld *build_water_at(double x,double z,QlcgWaterTarget *target) {
    double lx,lz;
    MacroWorld *w=qlcg_infinite_resolve(build.world,x,z,&lx,&lz);
    return w && qlcg_water_target(w,lx,lz,target)?w:NULL;
}
bool build_candidate(int cx,int cz) {
    QlcgCivTerritory t;
    if(qlcg_civ_territory_at(build.world,cx,cz,&t)) return false;
    double lx,lz;
    MacroWorld *w=qlcg_infinite_resolve(build.world,(cx+.5)*32,(cz+.5)*32,&lx,&lz);
    if(!w) return false;
    for(int i=0;i<4;i++)
        if(qlcg_civ_territory_at(build.world,cx+qlcg_claim_directions[i][0],cz+qlcg_claim_directions[i][1],&t) &&
           t.owner==w && t.faction==build.faction) return qlcg_claims_land(w,(int)floor(lx/32),(int)floor(lz/32));
    return false;
}
bool build_plan_lot(int cx,int cz,QlcgLot *next) {
    BuildAction action={0};
    bool reset_ground=next->type==LOT_LAND;
    if(!build_capture(&action,cx,cz,true,reset_ground) || !qlcg_lot_commit(build.world,cx,cz,next)) {
        build_discard(&action,false);
        return false;
    }
    build.message[0]=0;
    if(reset_ground) qlcg_chd_lot_reset(build.world,cx,cz);
    build_remember(action);
    return true;
}
static QlcgParcel selected_preset(void) {
    if(build.parcel.width) {
        if(build.parcel.type!=LOT_PRESET || !build_parcel_selected()) return (QlcgParcel){0};
        int cx=(int)floor((build.parcel.x+build.parcel.width*.5)/32.),cz=(int)floor((build.parcel.z+build.parcel.depth*.5)/32.);
        return build_parcel_at(cx,cz,(float)(build.parcel.x+build.parcel.width*.5-(cx+.5)*32),
            (float)(build.parcel.z+build.parcel.depth*.5-(cz+.5)*32));
    }
    return build_parcel_at(build.cx,build.cz,0,0);
}
int build_tent_upgrade_target(void) {
    QlcgParcel r=selected_preset();
    if(r.type!=LOT_PRESET) return -1;
    int cx=(int)floor((r.x+r.width*.5)/32.),cz=(int)floor((r.z+r.depth*.5)/32.);
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot) return -1;
    int target=qlcg_lot_tent_upgrade(r.pack);
    QlcgParcel local=qlcg_parcel_local(r,cx,cz);
    for(int i=0;target>=0 && i<lot->count;i++)
        if(qlcg_parcel_contains(local,lot->parts[i].x,lot->parts[i].z) &&
           (lot->parts[i].work_left || lot->parts[i].planned)) return -1;
    return target;
}
void build_upgrade_tent(void) {
    QlcgParcel r=selected_preset();
    int pack=build_tent_upgrade_target();
    if(pack<0) return;
    QlcgParcel grown=build_preset_size(pack,r.seed,r.turn);
    if(!grown.width) return;
    grown.x=r.x+(r.width-grown.width)/2;grown.z=r.z+(r.depth-grown.depth)/2;
    if(build_parcel_change(grown,&r)) {build.pack=pack;build.seed=r.seed;build.angle=(float)r.turn*90;build_set_action(B_SELECT);}
}
static void macro_click(int cx,int cz,float x,float z,bool twice) {
    double wx=(cx+.5)*32+x,wz=(cz+.5)*32+z;
    if(build.action==B_ROAD) {build_road_point(wx,wz,twice);return;}
    if (build.action==B_EXPAND || build.action==B_RELEASE) {
        QlcgWaterTarget target;
        MacroWorld *water=build_water_at((cx+.5)*(double)CHUNK_SIZE+x,(cz+.5)*(double)CHUNK_SIZE+z,&target);
        if (water) {
            if (build_change_water(water,&target,build.action==B_EXPAND)) {build.cx=cx;build.cz=cz;}
            return;
        }
    }
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t)) {
        if(build.action==B_SELECT) build.parcel=(QlcgParcel){0};
        if(build.action!=B_EXPAND || !build_candidate(cx,cz)) return;
        if(build_change_claim(cx,cz,true)) {build.cx=cx;build.cz=cz;}
        return;
    }
    if(t.faction!=build.faction) {
        if(build.action==B_SELECT) build.parcel=(QlcgParcel){0};
        return;
    }
    if(build.action==B_ZONE) {build_change_purpose(cx,cz,build.purpose);return;}
    if(build.action==B_RESIZE) return;
    build.cx=cx;build.cz=cz;
    QlcgParcel hit=build_parcel_at(cx,cz,x,z);
    const QlcgLot *old=build_lot();
    if(t.type==QLCG_CENTER_CHUNK || build_flag_target(cx,cz)) {build.parcel=(QlcgParcel){0};return;}
    if(build.action==B_RELEASE) {
        if((!old || (!old->extra_x && !old->extra_z)) && build_change_claim(cx,cz,false)) build.parcel=(QlcgParcel){0};
        return;
    }
    if(build.action!=B_PLACE) {
        if(!qlcg_parcel_equal(hit,build.parcel)) {
            build.plan_assign=false;
        }
        build.parcel=hit;build.energy_cached=false;
        if(hit.type==LOT_CUSTOM) {
            build.width=hit.width;build.depth=hit.depth;
        }
        return;
    }
    if(build.lot_type==LOT_LAND) {
        if(hit.width) build_parcel_change((QlcgParcel){0},&hit);
        else if(!old || !old->parcel_count) {QlcgLot land={.type=LOT_LAND};build_plan_lot(cx,cz,&land);}
        return;
    }
    QlcgParcel proposed=build_footprint(wx,wz);
    bool exact=hit.width && hit.x==proposed.x && hit.z==proposed.z && hit.width==proposed.width && hit.depth==proposed.depth;
    if(exact && hit.type==LOT_PRESET && proposed.type==LOT_PRESET && hit.pack==proposed.pack &&
       hit.seed==proposed.seed && hit.turn==proposed.turn) {build.parcel=hit;return;}
    bool same_center=hit.width && 2*hit.x+hit.width==2*proposed.x+proposed.width && 2*hit.z+hit.depth==2*proposed.z+proposed.depth;
    const QlcgParcel *before=exact || (same_center && (hit.type==LOT_PRESET || proposed.type==LOT_PRESET))?&hit:NULL;
    if(proposed.type!=LOT_CUSTOM || !build.lot_purpose || build_parcel_purpose(proposed)==build.lot_purpose)
        build_parcel_change(proposed,before);
}
static RegionData *selected_chunk(void) {
    return qlcg_region_chunk_at(build.region,(build.cx-build.region->center_cx)*32.f,(build.cz-build.region->center_cz)*32.f,NULL,NULL);
}
static bool neighbors_clear(int cx,int cz,const QlcgSettlementPart *p) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot || (!lot->parcel_count && !lot->extra_x && !lot->extra_z)) return true;
    for(int z=-1;z<=1;z++) for(int x=-1;x<=1;x++) {
        if((!x && !z) || !build_contains(cx+x,cz+z)) continue;
        QlcgSettlementPart local=*p;local.x-=x*32;local.z-=z*32;
        int ignore=cx+x==build.move_cx && cz+z==build.move_cz?build.moving:-1;
        if(qlcg_lot_overlaps(qlcg_lot_at(build.world,cx+x,cz+z),&local,ignore)) return false;
    }
    return true;
}
static bool anchored_room_frame(const QlcgSettlementPart *p) {
    return p->flags==QLCG_PART_ANCHOR && p->slot==QLCG_FRAME_SUPPORT_SLOT && qlcg_lot_is_room_frame(p->model);
}

static bool foundation_supported(const QlcgLot *lot,const QlcgSettlementPart *p) {
    if(!lot || p->parent>=lot->count) return false;
    bool mounted=p->parent>=0;
    while(p->parent>=0) p=lot->parts+p->parent;
    return anchored_room_frame(p) || (mounted && (qlcg_building_foundation_info(p->model,NULL) || qlcg_lot_is_room_frame(p->model)));
}

static bool build_room_support(const QlcgLot *lot,int cx,int cz,QlcgSettlementPart *p,int parent_limit) {
    QlcgFrameSupport support=qlcg_lot_frame_support(build.world,build.region,cx,cz,p,NULL);
    p->parent=p->slot=-1;
    p->flags=QLCG_PART_FLAT;
    p->y=0;
    if(!support.on_deck) return true;
    if(!isfinite(support.high)) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(p->model);
    p->slot=QLCG_FRAME_SUPPORT_SLOT;
    p->flags=QLCG_PART_ANCHOR;
    p->base_y=support.high;
    p->slope_x=p->slope_z=0;
    p->y=-model->bounds_min[1]*p->scale;
    if(support.high-support.low>QLCG_FRAME_SUPPORT_TOLERANCE) return false;
    if(support.parent>=0 && support.parent<parent_limit) {
        p->parent=support.parent;
        return qlcg_lot_socket(lot->parts+p->parent,p);
    }
    return true;
}

static bool in_removal_area(const QlcgLot *lot,int cx,int cz,int index,const BuildRemoval *r) {
    float ax=r->start_x,az=r->start_z;
    float bx=r->x+(r->cx-r->start_cx)*32,bz=r->z+(r->cz-r->start_cz)*32;
    float px=lot->parts[index].x+(cx-r->start_cx)*32,pz=lot->parts[index].z+(cz-r->start_cz)*32;
    return px>=fminf(ax,bx) && px<=fmaxf(ax,bx) && pz>=fminf(az,bz) && pz<=fmaxf(az,bz) &&
        build_part_pickable(lot,cx,cz,index);
}

static bool skipped_by_removal(const QlcgLot *lot,int cx,int cz,int index,const void *context) {
    const BuildRemoval *removal=context;
    return build_contains(cx,cz) && in_removal_area(lot,cx,cz,index,removal);
}

static bool foundation_keeps_frames(int cx,int cz,const QlcgSettlementPart *before,
                                    const QlcgSettlementPart *after,const BuildRemoval *removal) {
    QlcgFoundationSpec spec;
    if(!qlcg_building_foundation_info(before->model,&spec)) return true;
    QlcgFoundationChange change={.cx=cx,.cz=cz,.before=before,.after=after,
        .skip=removal?skipped_by_removal:NULL,.context=removal};
    float top=before->base_y+before->y;
    float reach=48.f+hypotf(spec.width,spec.depth)*.005f+128.f*.70710678f;
    int west=(int)ceilf((before->x-reach)/CHUNK_SIZE),east=(int)floorf((before->x+reach)/CHUNK_SIZE);
    int north=(int)ceilf((before->z-reach)/CHUNK_SIZE),south=(int)floorf((before->z+reach)/CHUNK_SIZE);
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        const QlcgLot *lot=qlcg_lot_at(build.world,cx+x,cz+z);
        if(!lot || lot->type!=LOT_CUSTOM) continue;
        for(int i=0;i<lot->count;i++) {
            const QlcgSettlementPart *frame=lot->parts+i;
            if(!anchored_room_frame(frame) || fabsf(frame->base_y-top)>QLCG_FRAME_SUPPORT_TOLERANCE ||
               (removal && skipped_by_removal(lot,cx+x,cz+z,i,removal))) continue;
            QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
            int count=qlcg_lot_frame_feet(frame,feet);
            bool affected=false;
            for(int j=0;!affected && j<count;j++) {
                float px=feet[j].x+x*CHUNK_SIZE,pz=feet[j].z+z*CHUNK_SIZE;
                affected=qlcg_lot_foundation_covers_foot(before,px,pz) &&
                    (!after || fabsf(after->base_y+after->y-frame->base_y)>QLCG_FRAME_SUPPORT_TOLERANCE ||
                     !qlcg_lot_foundation_covers_foot(after,px,pz));
            }
            if(!affected) continue;
            QlcgFrameSupport support=qlcg_lot_frame_support(build.world,build.region,cx+x,cz+z,frame,&change);
            if(!(support.low>=frame->base_y-QLCG_FRAME_SUPPORT_TOLERANCE &&
                 support.high<=frame->base_y+QLCG_FRAME_SUPPORT_TOLERANCE)) return false;
        }
    }
    return true;
}

static bool ground_allows(const RegionData *chunk,const QlcgSettlementPart *p,bool supported,const QlcgLot *pending) {
    if(!chunk || !neighbors_clear(chunk->center_cx,chunk->center_cz,p)) return false;
    const QlcgLot *lot=pending?pending:qlcg_lot_at(build.world,chunk->center_cx,chunk->center_cz);
    if(build.parcel.width && !qlcg_lot_fits_rect(lot,p,
        qlcg_parcel_local(build.parcel,chunk->center_cx,chunk->center_cz))) return false;
    if(supported || (p->parent>=0 && qlcg_lot_decoration_surface(qlcg_building_item_from_handle(p->model)))) return true;
    if(chunk->flag_count) {
        QlcgLot one={.parts=(QlcgSettlementPart *)p,.count=1};
        if(qlcg_lot_pick(&one,chunk->flags[0].x,chunk->flags[0].z,.85f)>=0) return false;
    }
    /* 平台与台阶可跨越池塘 */
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(p->model);
    if(qlcg_building_item_handmade(item) &&
       (item->category==QLCG_ITEM_PLATFORM || item->category==QLCG_ITEM_STAIRS || item->category==QLCG_ITEM_FOUNDATION)) return true;
    return qlcg_region_water_at(chunk,p->x,p->z)<=qlcg_region_height_at(chunk,p->x,p->z)+.45f;
}
int build_frame_target(unsigned cm[4],int *index) {
    if(build.mode!=BUILD_HOUSE) return -1;
    int handle=build.model,root=-1;
    float scale=build.copy_scale>0?build.copy_scale:1;
    if(build.action==B_MOVE && build.moving>=0) {
        const QlcgLot *lot=qlcg_lot_at(build.world,build.move_cx,build.move_cz);
        if(!lot || build.moving>=lot->count) return -1;
        const QlcgSettlementPart *picked=lot->parts+build.moving;
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(picked->model);
        root=build.moving;
        if(picked->parent>=0 && item && (item->category==QLCG_ITEM_WALL ||
           item->category==QLCG_ITEM_ROOF || item->category==QLCG_ITEM_PILLAR))
            root=picked->parent;
        if(root>=lot->count) return -1;
        handle=lot->parts[root].model;scale=lot->parts[root].scale;
    } else if(build.action!=B_PLACE) return -1;
    QlcgRoofSpec roof;
    QlcgFoundationSpec foundation;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(handle);
    if(item && item->subtype==QLCG_ITEM_ROOF_FRAME && qlcg_building_roof_info(handle,&roof)) {
        cm[0]=roof.width;cm[1]=roof.height;cm[2]=roof.depth;cm[3]=roof.eave;
    } else if(qlcg_building_foundation_info(handle,&foundation)) {
        cm[0]=foundation.width;cm[1]=foundation.lift;cm[2]=foundation.depth;cm[3]=0;
    } else if(!qlcg_lot_frame_dimensions(handle,scale,cm)) return -1;
    if(index) *index=root;
    return handle;
}

static bool build_update_frame(int cx,int cz,int index,QlcgSettlementPart part) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    bool foundation=qlcg_building_foundation_info(part.model,NULL);
    if(foundation && !foundation_keeps_frames(cx,cz,lot->parts+index,&part,NULL)) return false;
    QlcgLot edited={0};
    if(!qlcg_lot_copy(&edited,lot)) return false;
    int moving=build.moving;
    bool ok=foundation?qlcg_lot_put(&edited,part,index):qlcg_lot_resize_frame(&edited,part,index,&moving);
    const RegionData *chunk=build_chunk(cx,cz);
    for(int i=index;ok && i<edited.count;i++)
        if(qlcg_lot_branch_contains(&edited,index,i))
            ok=ground_allows(chunk,edited.parts+i,foundation_supported(&edited,edited.parts+i),NULL);
    if(ok) ok=build_plan_lot(cx,cz,&edited);
    if(ok) {build.moving=moving;build.model=edited.parts[moving].model;}
    free(edited.parts);
    return ok;
}

void build_foundation_level_set(bool enabled) {
    build.foundation_level=enabled;
    if(!enabled || build.action!=B_MOVE || build.moving<0) return;
    int cx=build.move_cx,cz=build.move_cz,index=build.moving;
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot || index>=lot->count || !qlcg_building_foundation_info(lot->parts[index].model,NULL) || !build_chunk(cx,cz)) return;
    const QlcgSettlementPart *original=lot->parts+index;
    QlcgSettlementPart part=*original;
    QlcgFoundationLeveling level={.world=build.world,.ignore=original};
    if(qlcg_lot_ground_position(build.region,cx,cz,&part,&level) && level.matched && part.base_y!=original->base_y)
        build_update_frame(cx,cz,index,part);
}

static bool build_frame_resize(int axis,int direction,int lift_delta) {
    unsigned cm[4]={0};
    int index,base=build_frame_target(cm,&index);
    QlcgRoofSpec roof;
    QlcgFoundationSpec foundation,original_foundation;
    bool is_roof=base>=0 && qlcg_building_roof_info(base,&roof);
    bool is_foundation=base>=0 && qlcg_building_foundation_info(base,&foundation);
    if(base<0 || (unsigned)axis>=(is_roof?4u:3u) || (direction!=1 && direction!=-1)) return false;
    bool flat_height=is_roof && roof.shape==ROOF_FLAT && axis==1;
    bool lift=is_foundation && axis==1;
    if (lift_delta && !lift) return false;
    int step=axis==3?25:flat_height?10:lift?
        (qlcg_platform_key_down(QL_KEY_CONTROL)?100:qlcg_platform_key_down(QL_KEY_SHIFT)?10:1):100;
    int next=direction>0?((int)cm[axis]/step+1)*step:cm[axis]?((int)cm[axis]-1)/step*step:-step;
    int max=axis==3?ROOF_EAVE_MAX_CM:lift?QLCG_FOUNDATION_MAX_LIFT_CM:3200;
    if (lift_delta) {
        next=qlcg_clampi((int)cm[1]+lift_delta,0,max);
        if (next==(int)cm[1]) return false;
    }
    if(next<(axis==3 || lift?0:flat_height?10:100) || next>max) return false;
    cm[axis]=(unsigned)next;
    int fitted;
    if(is_roof) {
        roof.width=(uint16_t)cm[0];roof.height=(uint16_t)cm[1];roof.depth=(uint16_t)cm[2];roof.eave=(uint16_t)cm[3];
        if(axis==0) roof.manual|=ROOF_MANUAL_WIDTH;
        if(axis==2) roof.manual|=ROOF_MANUAL_DEPTH;
        fitted=qlcg_building_roof_fitted(base,roof);
    } else if(is_foundation) {
        original_foundation=foundation;
        foundation.width=(uint16_t)cm[0];foundation.lift=(uint16_t)cm[1];foundation.depth=(uint16_t)cm[2];
        if(foundation.drop<foundation.lift) foundation.drop=foundation.lift;
        fitted=qlcg_building_foundation_fitted(base,foundation);
    } else fitted=qlcg_building_item_fitted(base,cm[0],cm[1],cm[2]);
    if(fitted<0) return false;
    if(build.action==B_MOVE) {
        int cx=build.move_cx,cz=build.move_cz;
        const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
        if(!lot || (unsigned)index>=(unsigned)lot->count) return false;
        QlcgSettlementPart frame=lot->parts[index];
        frame.model=fitted;frame.scale=1;
        if(is_foundation) {
            float dx=((float)foundation.width-original_foundation.width)*.005f;
            float dz=((float)foundation.depth-original_foundation.depth)*.005f;
            float c=cosf(frame.yaw),s=sinf(frame.yaw);
            frame.x+=c*dx-s*dz;frame.z+=s*dx+c*dz;
            QlcgFoundationLeveling level={.world=build.world,.ignore=lot->parts+index};
            if(!build_chunk(cx,cz) || !qlcg_lot_ground_position(build.region,cx,cz,&frame,
                    build.foundation_level && !lift?&level:NULL)) return false;
        } else if(qlcg_lot_is_room_frame(frame.model)) {
            bool stacked=frame.parent>=0 && qlcg_lot_is_room_frame(lot->parts[frame.parent].model);
            if(!(stacked?qlcg_lot_socket(lot->parts+frame.parent,&frame):build_room_support(lot,cx,cz,&frame,index))) return false;
        }
        if(!build_update_frame(cx,cz,index,frame)) return false;
    } else {
        build.model=fitted;build.copy_scale=1;
    }
    if(lift) build.foundation_level=false;
    return true;
}
bool build_frame_step(int axis,int direction) {return build_frame_resize(axis,direction,0);}
bool build_foundation_lift(int delta) {return delta && build_frame_resize(1,delta>0?1:-1,delta);}

static const uint8_t *build_hidden(const QlcgLot *lot,int cx,int cz) {
    return lot && build.hidden_parts?build.hidden_parts(cx,cz,lot->count,NULL):NULL;
}

bool build_line_tool(int cx,int cz,float x,float z) {
    if(!build.mode || build.action!=B_PLACE) return false;
    if(build.mode==BUILD_TERRAIN) return !build.prop && build.brush_tool==LOT_RECT;
    if(!qlcg_lot_is_wall(build.model)) return false;
    if(build.mount_pick.hit && build.mount_pick.roof) return false;
    if(build.has_start) return true;
    QlcgSettlementPart wall={.model=build.model,.parent=-1,.slot=-1,.x=x,.z=z,.scale=1};
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    return !qlcg_lot_attach_visible(lot,&wall,-1,build_hidden(lot,cx,cz));
}
static bool occupied_foundation(const QlcgLot *lot,int index) {
    if(!qlcg_building_foundation_info(lot->parts[index].model,NULL)) return false;
    for(int i=index+1;i<lot->count;i++) if(lot->parts[i].parent==index) return true;
    return false;
}

static void request_foundation_removal(BuildRemoval removal) {
    build_dialog_open(BUILD_DIALOG_REMOVE_FOUNDATION);
    removal.revision=build.world->territory_revision;
    build.removal=removal;
}

static void remove_area(BuildRemoval removal,bool confirmed) {
    int west=removal.cx<removal.start_cx?removal.cx:removal.start_cx;
    int east=removal.cx>removal.start_cx?removal.cx:removal.start_cx;
    int north=removal.cz<removal.start_cz?removal.cz:removal.start_cz;
    int south=removal.cz>removal.start_cz?removal.cz:removal.start_cz;
    bool occupied=false;
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        if(!build_contains(x,z)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,x,z);
        for(int i=0;lot && i<lot->count;i++) if(in_removal_area(lot,x,z,i,&removal)) {
            if(!foundation_keeps_frames(x,z,lot->parts+i,NULL,&removal)) return;
            occupied|=occupied_foundation(lot,i);
        }
    }
    if(!confirmed && occupied) {request_foundation_removal(removal);return;}
    BuildAction a={0};
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        if(!build_contains(x,z)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,x,z);
        if(!lot || !lot->count) continue;
        QlcgLot next;
        if(!qlcg_lot_copy(&next,lot)) {build_discard(&a,true);return;}
        for(int k=next.count-1;k>=0;k--)
            if(in_removal_area(lot,x,z,k,&removal)) qlcg_lot_remove(&next,k);
        bool ok=next.count==lot->count || (build_capture(&a,x,z,true,false) && qlcg_lot_commit(build.world,x,z,&next));
        free(next.parts);
        if(!ok) {build_discard(&a,true);return;}
    }
    if(a.count) build_remember(a);else build_discard(&a,false);
}

void build_remove_area(int cx,int cz,float x,float z) {
    remove_area((BuildRemoval){.cx=cx,.cz=cz,.x=x,.z=z,.area=true,
        .start_cx=build.start_cx,.start_cz=build.start_cz,.start_x=build.start_x,.start_z=build.start_z},false);
}

void build_confirm_removal(void) {
    BuildRemoval r=build.removal;
    build.dialog=BUILD_DIALOG_NONE;
    build.removal=(BuildRemoval){0};
    if(r.revision!=build.world->territory_revision) return;
    if(r.area) {remove_area(r,true);return;}
    const QlcgLot *lot=qlcg_lot_at(build.world,r.cx,r.cz);
    if(!build_part_belongs(lot,r.cx,r.cz,r.part) || !occupied_foundation(lot,r.part)) return;
    if(!foundation_keeps_frames(r.cx,r.cz,lot->parts+r.part,NULL,NULL)) return;
    QlcgLot next;
    if(!qlcg_lot_copy(&next,lot)) return;
    qlcg_lot_remove(&next,r.part);
    build_plan_lot(r.cx,r.cz,&next);
    free(next.parts);
}
int build_wall_steps(int cx,int cz,float x,float z,float *step_x,float *step_z) {
    float dx=roundf(x/2)*2+(cx-build.start_cx)*32-build.start_x;
    float dz=roundf(z/2)*2+(cz-build.start_cz)*32-build.start_z;
    bool along_x=fabsf(dx)>=fabsf(dz);
    *step_x=along_x?copysignf(2,dx):0;
    *step_z=along_x?0:copysignf(2,dz);
    return (int)(fabsf(along_x?dx:dz)/2);
}
static void build_wall_line(int cx,int cz,float x,float z) {
    float step_x,step_z;
    int n=build_wall_steps(cx,cz,x,z,&step_x,&step_z);
    BuildAction a={0};
    if(!n) return;
    for(int i=0;i<n;i++) {
        float px=build.start_x+(i+.5f)*step_x,pz=build.start_z+(i+.5f)*step_z;
        int ox=(int)floorf((px+16)/32),oz=(int)floorf((pz+16)/32);
        int xx=build.start_cx+ox,zz=build.start_cz+oz;
        QlcgSettlementPart part={.model=build.model,.parent=-1,.scale=1,.yaw=step_x?0:1.5707963f,.x=px-ox*32,.z=pz-oz*32};
        part.appearance=build.copy_appearance;
        part.planned=true;
        QlcgLot next={0};
        bool ok=build_contains(xx,zz) && ground_allows(build_chunk(xx,zz),&part,false,NULL) && build_capture(&a,xx,zz,true,false) &&
            qlcg_lot_copy(&next,qlcg_lot_at(build.world,xx,zz)) && qlcg_lot_put(&next,part,-1) && qlcg_lot_commit(build.world,xx,zz,&next);
        free(next.parts);
        if(!ok) {build_discard(&a,true);snprintf(build.message,sizeof(build.message),"围墙与已有物件或用地边界相交");return;}
    }
    build_remember(a);build.message[0]=0;
}
bool build_preview(int cx,int cz,float x,float z,QlcgSettlementPart *out) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot) return false;
    const QlcgLot *src=build.moving>=0?qlcg_lot_at(build.world,build.move_cx,build.move_cz):NULL;
    const QlcgSettlementPart *original=src && build.moving<src->count?src->parts+build.moving:NULL;
    QlcgSettlementPart p=original?*original:
        (QlcgSettlementPart){.model=build.model,.slot=-1,.parent=-1,.scale=build.copy_scale>0?build.copy_scale:1,
            .appearance=build.copy_appearance};
    /* 离墙后窗体还原目录原模型 */
    QlcgWindowOpening previous_opening;
    if(qlcg_building_window_opening(p.model,&previous_opening)) {
        int base;
        unsigned option;
        if(qlcg_building_item_fit_info(p.model,&base,&option,NULL,NULL)) {
            p.model=option?qlcg_building_item_fitted(base,option,0,0):base;
        }
    }
    if(!src && build.copy_planting_count) {
        p.planting_count=build.copy_planting_count;
        memcpy(p.planting,build.copy_planting,p.planting_count*sizeof(*p.planting));
    }
    const QlcgBuildingModel *m=qlcg_lot_model(p.model);
    if(!m) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(p.model);
    const bool foundation=item && item->category==QLCG_ITEM_FOUNDATION;
    const bool floor_tile=item && item->category==QLCG_ITEM_FLOOR_TILE;
    const bool room_frame=qlcg_lot_is_room_frame(p.model);
    const bool accessory=qlcg_building_item_socket(item)!=NULL;
    const bool frame_part=item && (item->category==QLCG_ITEM_WALL || item->category==QLCG_ITEM_PILLAR);
    const bool chair=item && item->subtype==QLCG_ITEM_CHAIR;
    const bool surface_fixture=item && (item->category==QLCG_ITEM_DOOR || item->category==QLCG_ITEM_WINDOW);
    const QlcgBuildingItemKind decor=qlcg_lot_decoration_surface(item);
    const bool roof_part=qlcg_building_roof_info(p.model,NULL) || (build.mode==BUILD_HOUSE && qlcg_roof_ornament_role(p.model));
    const bool roof_hit=build.mount_pick.roof && build.mount_pick.hit;
    const uint8_t *hidden=build_hidden(lot,cx,cz);
    const bool deck_hit=floor_tile && build.mount_pick.foundation && build.mount_pick.hit;
    const bool inside_floor=build.mount_pick.room_floor && build.mount_pick.hit && qlcg_lot_room_floor_item(p.model) &&
        cx==build.mount_pick.cx && cz==build.mount_pick.cz;
    const bool exact_surface=!inside_floor && (decor || roof_hit || deck_hit) && build.mount_pick.hit && !build.mount_pick.selection &&
        cx==build.mount_pick.cx && cz==build.mount_pick.cz;
    if(src && p.parent>=0 && (p.flags&QLCG_PART_SURFACE) && p.slot==QLCG_ROOM_FLOOR_SLOT &&
       qlcg_lot_is_room_frame(src->parts[p.parent].model) && qlcg_lot_room_floor_item(p.model)) {p.slot=-1;p.y=0;}
    p.flags&=~QLCG_PART_SURFACE;
    if((chair || frame_part) && p.parent>=0) {p.slot=-1;p.y=0;}
    bool furniture=build.mode==BUILD_BUY || item;
    int level=build.faction?build.faction->level:0;
    if(build.moving<0 && !(item?qlcg_building_item_available(item,level):qlcg_lot_style_available(build.pack,level))) return false;
    float step=furniture?.5f:2;
    if(qlcg_platform_key_down(QL_KEY_MENU)) step=.01f;
    else if(!furniture && m->kind!=QLCG_BUILDING_DOOR) {
        step=p.scale>1 || m->plot_size[0]>12 || m->plot_size[2]>12?16:8;x-=step*.5f;z-=step*.5f;
    }
    p.x=roundf(x/step)*step;p.z=roundf(z/step)*step;
    if(exact_surface || floor_tile) {p.x=x;p.z=z;}
    if(step>=8) {p.x+=step*.5f;p.z+=step*.5f;}
    if(!furniture && m->kind!=QLCG_BUILDING_DOOR) {
        p.slot=qlcg_clampi((int)floorf((p.z+16)/8),0,3)*4+qlcg_clampi((int)floorf((p.x+16)/8),0,3);
        if(m->kind==QLCG_BUILDING_ROOM && (build.moving<0 || build.foundation || qlcg_compound_manor_id(p.model)))
            p.flags=build.foundation?QLCG_PART_FLAT:QLCG_PART_SLOPE;
        else if(build.moving>=0 && qlcg_compound_manor_id(p.model)) p.flags=QLCG_PART_SLOPE;
    }
    p.yaw=build.angle*.01745329252f;p.parent=-1;
    if(decor==QLCG_ITEM_PENDANT) p.slot=exact_surface?build.mount_pick.slot:-1;
    if(decor) p.y=decor==QLCG_ITEM_WALL_DECOR ?
        (exact_surface?build.mount_pick.height-(float)(m->bounds_min[1]+m->bounds_max[1])*.5f*p.scale:NAN):0;
    if(item && (item->category==QLCG_ITEM_FRAME ||
       (item->category==QLCG_ITEM_WALL && (item->mount_width>0 || item->opening_count>0))))
        p.flags=QLCG_PART_FLAT;
    int ignore=cx==build.move_cx && cz==build.move_cz?build.moving:-1;
    if(exact_surface && roof_hit && build.action==B_PLACE) ignore=build.mount_pick.replace;
    if(!build.manual_yaw && m->kind==QLCG_BUILDING_ROOM) {
        float near=12;
        for(int i=0;i<lot->count;i++) if(qlcg_lot_model(lot->parts[i].model)->kind==QLCG_BUILDING_YARD) {
            float dx=lot->parts[i].x-p.x,dz=lot->parts[i].z-p.z,d=hypotf(dx,dz);
            if(d<near) {near=d;p.yaw=roundf(atan2f(-dx,dz)/1.5707963f)*1.5707963f;}
        }
    }
    const RegionData *chunk=build_chunk(cx,cz);
    bool ground_ok=true;
    if(foundation || (floor_tile && !deck_hit && !inside_floor)) {
        QlcgFoundationLeveling level={.world=build.world,.ignore=original};
        ground_ok=qlcg_lot_ground_position(build.region,cx,cz,&p,foundation && build.foundation_level?&level:NULL);
        if(ground_ok && foundation && original) {
            QlcgSettlementPart replacement=p;
            replacement.x+=(cx-build.move_cx)*CHUNK_SIZE;
            replacement.z+=(cz-build.move_cz)*CHUNK_SIZE;
            ground_ok=foundation_keeps_frames(build.move_cx,build.move_cz,original,&replacement,NULL);
        }
    }
    if(room_frame) {
        if(build.mount_pick.frame_top && build.mount_pick.hit) {
            p.parent=build.mount_pick.host;p.slot=QLCG_FRAME_SUPPORT_SLOT;p.flags=QLCG_PART_SURFACE;
            ground_ok=cx==build.mount_pick.cx && cz==build.mount_pick.cz && (unsigned)p.parent<(unsigned)lot->count &&
                !qlcg_lot_branch_contains(lot,ignore,p.parent) && qlcg_lot_socket(lot->parts+p.parent,&p);
            if(!ground_ok) p.parent=-1;
        } else ground_ok=build_room_support(lot,cx,cz,&p,lot->count);
    }
    bool attached=false;
    if(deck_hit && exact_surface && (unsigned)build.mount_pick.host<(unsigned)lot->count &&
       !qlcg_lot_branch_contains(lot,ignore,build.mount_pick.host)) {
        p.parent=build.mount_pick.host;
        attached=qlcg_lot_socket(lot->parts+p.parent,&p);
        if(!attached) p.parent=-1;
    } else if(!deck_hit) attached=roof_hit?exact_surface && qlcg_lot_attach_roof_at(lot,build.mount_pick.host,&p,build.mount_pick.slot,
        build.mount_pick.column,build.mount_pick.row,ignore):roof_part?
        !build.mount_pick.active && qlcg_lot_attach_visible(lot,&p,ignore,hidden):decor?
        ((!build.mount_pick.active || exact_surface) &&
         (exact_surface?qlcg_lot_attach_decoration(lot,&p,ignore,build.mount_pick.host):qlcg_lot_attach_visible(lot,&p,ignore,hidden))):
        ((accessory || surface_fixture || chair || frame_part) && qlcg_lot_attach_visible(lot,&p,ignore,hidden));
    if(inside_floor && !attached && (unsigned)build.mount_pick.host<(unsigned)lot->count &&
       !qlcg_lot_branch_contains(lot,ignore,build.mount_pick.host)) {
        p.parent=build.mount_pick.host;p.slot=QLCG_ROOM_FLOOR_SLOT;p.flags=QLCG_PART_SURFACE;
        attached=qlcg_lot_socket(lot->parts+p.parent,&p);
        if(!attached) p.parent=-1;
    }
    if(floor_tile && build.action==B_PLACE && ground_ok && ((!deck_hit && !inside_floor) || attached))
        ignore=qlcg_lot_floor_tile_at(lot,&p);
    const bool required=inside_floor || deck_hit || roof_hit || roof_part || accessory || decor==QLCG_ITEM_TABLE_DECOR || decor==QLCG_ITEM_WALL_DECOR || decor==QLCG_ITEM_PENDANT;
    bool mounted=attached || (!required && (m->kind!=QLCG_BUILDING_DOOR || qlcg_lot_door_visible(lot,&p,hidden)));
    bool supported=foundation_supported(lot,&p);
    if(!isfinite(p.y)) p.y=0;
    *out=p;
    if(!ground_ok || !mounted || !qlcg_lot_placeable(lot,&p,ignore) || !ground_allows(chunk,&p,supported,NULL)) return false;
    if(src) for(int i=build.moving+1;i<src->count;i++) {
        QlcgSettlementPart child;
        if(!qlcg_lot_branch_contains(src,build.moving,i)) continue;
        if(!qlcg_lot_branch_part(src,build.moving,&p,i,&child) || !ground_allows(chunk,&child,foundation || supported,NULL)) return false;
        const QlcgBuildingItem *child_item=qlcg_building_item_from_handle(child.model);
        bool surface=(child.flags&QLCG_PART_SURFACE)!=0;
        if(ignore<0) {
            child.parent=-1;
            if(child_item && child_item->category==QLCG_ITEM_FLOOR_TILE) {
                child.flags=QLCG_PART_ANCHOR;child.base_y=p.base_y;
                child.slope_x=child.slope_z=0;child.y=0;
            }
        }
        if((qlcg_lot_is_chair(child.model) || (child_item && child_item->category==QLCG_ITEM_PILLAR) || surface) &&
           !qlcg_lot_placeable(lot,&child,ignore)) return false;
    }
    return true;
}
/* 跨格构件及其门归属同一区块。 */
void build_target_cell(int *cx,int *cz,float *x,float *z) {
    if(!build.mode || build.mode==BUILD_TERRAIN || build.moving_plant) return;
    if(build.mount_pick.hit) {
        if(build.mount_pick.foundation && qlcg_lot_is_room_frame(build.model)) return;
        *x-=32*(build.mount_pick.cx-*cx);*z-=32*(build.mount_pick.cz-*cz);
        *cx=build.mount_pick.cx;*cz=build.mount_pick.cz;
        return;
    }
    if(!build_contains(*cx,*cz) || build.mount_pick.active) return;
    const QlcgLot *current=qlcg_lot_at(build.world,*cx,*cz);
    if(!current || (!current->parcel_count && !current->extra_x && !current->extra_z)) return;
    bool select=build.moving<0 && (build.action==B_MOVE || build.action==B_REMOVE || build.action==B_COPY || build_surface_tool());
    if(select && build_pick_lot_part(current,*cx,*cz,*x,*z)>=0) return;
    const QlcgBuildingModel *model=qlcg_lot_model(build.model);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(build.model);
    const bool chair=item && item->subtype==QLCG_ITEM_CHAIR;
    const bool decor=qlcg_lot_decoration_surface(item)!=QLCG_ITEM_NONE;
    const bool accessory=qlcg_building_roof_info(build.model,NULL) || qlcg_building_item_socket(item) ||
        (item && (item->category==QLCG_ITEM_DOOR || item->category==QLCG_ITEM_WINDOW ||
                  item->category==QLCG_ITEM_WALL || item->category==QLCG_ITEM_PILLAR)) || chair || decor;
    bool mount=(build.mode==BUILD_HOUSE ||
        (build.mode==BUILD_BUY && (chair || decor || (item && item->category==QLCG_ITEM_DOOR)))) &&
        (build.action==B_PLACE || build.moving>=0) &&
        model && (accessory || model->kind==QLCG_BUILDING_DOOR);
    if(!select && !mount) return;
    int best_x=0,best_z=0;
    float best=INFINITY;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) {
        const QlcgLot *lot=current->parcel_count?(build_contains(*cx+i,*cz+j)?qlcg_lot_at(build.world,*cx+i,*cz+j):NULL):
            qlcg_lot_neighbor(build.world,current,*cx,*cz,i,j);
        if(!lot || !lot->count) continue;
        float px=*x-i*32,pz=*z-j*32;
        if(select) {
            if(build_pick_lot_part(lot,*cx+i,*cz+j,px,pz)>=0) {best_x=i;best_z=j;best=0;}
        } else {
            QlcgSettlementPart part={.model=build.model,.slot=-1,.parent=-1,.scale=1,.x=px,.z=pz};
            int ignore=*cx+i==build.move_cx && *cz+j==build.move_cz?build.moving:-1;
            const uint8_t *hidden=build_hidden(lot,*cx+i,*cz+j);
            if(!(accessory?qlcg_lot_attach_visible(lot,&part,ignore,hidden):qlcg_lot_door_visible(lot,&part,hidden))) continue;
            float d=item && item->category==QLCG_ITEM_WALL && part.parent>=0 ?
                qlcg_lot_frame_edge_distance(lot->parts+part.parent,part.slot,px,pz):hypotf(part.x-px,part.z-pz);
            if(d<best) {best=d;best_x=i;best_z=j;}
        }
    }
    *cx+=best_x;*cz+=best_z;*x-=best_x*32;*z-=best_z*32;
}

static void build_copy_catalog(const QlcgBuildingItem *item) {
    if(!item) return;
    int level=build.faction?build.faction->level:0;
    if(!qlcg_building_item_available(item,level)) return;
    if(item->category==QLCG_ITEM_DECORATING) build.mode=BUILD_BUY;
    build.filter=item->subtype==QLCG_ITEM_ROOF_TILE || item->subtype==QLCG_ITEM_GABLE_WALL?item->category:
        item->subtype?item->subtype:item->category;
    build.catalog_scroll=0;
}
int build_pick_lot_part(const QlcgLot *lot,int cx,int cz,float x,float z) {
    const uint8_t *hidden=build_hidden(lot,cx,cz);
    int pick=lot && build.mount_pick.selection && cx==build.mount_pick.cx && cz==build.mount_pick.cz?
        build.mount_pick.host:qlcg_lot_pick_visible(lot,x,z,0,hidden);
    return build_part_belongs(lot,cx,cz,pick) && !(hidden && hidden[pick])?pick:-1;
}
bool build_part_pickable(const QlcgLot *lot,int cx,int cz,int index) {
    if(!build_part_belongs(lot,cx,cz,index)) return false;
    const uint8_t *hidden=build_hidden(lot,cx,cz);
    return !hidden || !hidden[index];
}
bool build_make_template(QlcgLot *out,int pack,uint32_t seed,int turn,int rooms) {
    if(!qlcg_lot_style_available(pack,build.faction?build.faction->level:0)) return false;
    if(qlcg_lot_manor_grid(pack)) return qlcg_manor_preset(out,pack,seed,turn,rooms);
    float half=qlcg_lot_tent_half(pack);
    for (int i=0;i<(rooms?160:1);i++) {
        QlcgLot candidate={0};
        if (!qlcg_lot_preset(&candidate,pack,seed+i,turn)) return false;
        int count=0;
        for (int j=0;rooms && j<candidate.count;j++) {
            const QlcgSettlementPart *p=candidate.parts+j;
            const QlcgBuildingModel *model=qlcg_lot_model(p->model);
            if(model->kind==QLCG_BUILDING_ROOM) {
                count+=(p->scale>1 || (half>0 && model->plot_size[0]>=2*half && model->plot_size[2]>=2*half))?4:1;
            }
        }
        if (!rooms || rooms==count) {*out=candidate;return true;}
        free(candidate.parts);
    }
    return false;
}
void build_click(int cx,int cz,float x,float z,bool twice) {
    if(!build.mode) {
        if(build.action==B_FLAG) {
            bool same=cx==build.flag_cx && cz==build.flag_cz;
            build_plan_flag_move(cx,cz,same?x:0,same?z:0);
        }
        else macro_click(cx,cz,x,z,twice);
        return;
    }
    if(!build_parcel_hit(cx,cz,x,z)) return;
    build_target_cell(&cx,&cz,&x,&z);
    build.cx=cx;build.cz=cz;
    const QlcgLot *old=build_lot();
    if(!old || old->type!=LOT_CUSTOM) return;
    if(build.mode==BUILD_TERRAIN && build_edit_planting(cx,cz,x,z,NULL,NULL)) return;
    int pick=build_pick_lot_part(old,cx,cz,x,z);
    if(build_surface_tool()) {build_surface_select(cx,cz,pick,-1);return;}
    if(build.action==B_REMOVE && build.mode!=BUILD_TERRAIN && pick>=0) {
        if(!foundation_keeps_frames(cx,cz,old->parts+pick,NULL,NULL)) return;
        if(occupied_foundation(old,pick)) {
            request_foundation_removal((BuildRemoval){.cx=cx,.cz=cz,.part=pick});
            return;
        }
    }
    if((build.action==B_COPY || build.action==B_REMOVE || (build.action==B_MOVE && build.moving<0)) &&
       (build.moving_plant || build.mode==BUILD_TERRAIN || pick<0)) {
        if(build_plant_click(cx,cz,x,z)) return;
        if(build.moving_plant) {snprintf(build.message,sizeof(build.message),"此处无法移栽");return;}
        if(build.mode==BUILD_TERRAIN) return;
    }
    if(build.action==B_COPY || (build.action==B_MOVE && build.moving<0)) {
        if(pick<0) return;
        QlcgSettlementPart p=old->parts[pick];
        int source=build.action==B_COPY && qlcg_compound_manor_id(p.model)?qlcg_manor_source_model(p.model):-1;
        build.model=source>=0?source:p.model;build.angle=p.yaw*57.29578f;build.manual_yaw=true;
        const QlcgBuildingModel *model=qlcg_lot_model(p.model);
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(p.model);
        if(!item) {
            int style=qlcg_lot_style_find(model->pack);
            if(style>=0) build.pack=style;
        }
        bool structural=model->kind==QLCG_BUILDING_ROOM || model->kind==QLCG_BUILDING_DOOR;
        if(item) switch(item->category) {
        case QLCG_ITEM_WALL: case QLCG_ITEM_FENCE: case QLCG_ITEM_DOOR: case QLCG_ITEM_WINDOW:
        case QLCG_ITEM_ROOF: case QLCG_ITEM_FRAME: case QLCG_ITEM_PILLAR: case QLCG_ITEM_PLATFORM:
        case QLCG_ITEM_STAIRS: case QLCG_ITEM_TENT: case QLCG_ITEM_ROOF_DECOR:
        case QLCG_ITEM_FOUNDATION: case QLCG_ITEM_FLOOR_TILE:
            structural=true;
            break;
        default: break;
        }
        build.mode=structural?BUILD_HOUSE:BUILD_BUY;
        if(build.action==B_COPY) {
            build_copy_catalog(item);
            build.action=B_PLACE;build.copy_scale=p.scale;build.copy_appearance=p.appearance;
            build.copy_planting_count=p.planting_count;
            memcpy(build.copy_planting,p.planting,p.planting_count*sizeof(*p.planting));
        }
        else {build.moving=pick;build.move_cx=cx;build.move_cz=cz;}
        return;
    }
    bool terrain=build.mode==BUILD_TERRAIN && build.action==B_PLACE;
    bool linear=!terrain && build_line_tool(cx,cz,x,z);
    if((linear || (terrain && !build.prop && build.brush_tool==LOT_RECT)) && !build.has_start) {
        build.start_cx=cx;build.start_cz=cz;build.start_x=roundf(x/2)*2;build.start_z=roundf(z/2)*2;build.has_start=true;return;
    }
    if(terrain) {
        bool ok=build_landscape(cx,cz,x,z);
        build.has_start=false;
        snprintf(build.message,sizeof(build.message),"%s",ok?"":"此处没有可修改的地形或植栽");
        return;
    }
    if(linear) {build_wall_line(cx,cz,x,z);build.has_start=false;return;}
    BuildAction a={0};
    if(!build_capture(&a,cx,cz,true,build.foundation)) {build_discard(&a,false);return;}
    QlcgLot next;
    if(!qlcg_lot_copy(&next,old)) {build_discard(&a,false);return;}
    bool ok=false;
    if(build.action==B_REMOVE && pick>=0) {qlcg_lot_remove(&next,pick);ok=true;}
    else if(build.action==B_TEMPLATE) {
        QlcgLot prefab={0};
        if(build_make_template(&prefab,build.pack,build.seed,(int)(build.angle/90)%4,build.rooms)) {
            float ox=qlcg_clampf(roundf(x/8)*8,-8,8),oz=qlcg_clampf(roundf(z/8)*8,-8,8);
            int grid=qlcg_lot_manor_grid(build.pack);
            if(grid) {
                float margin=(4-grid)*4.f;
                ox=qlcg_clampf(roundf(x/4)*4,-margin,margin);
                oz=qlcg_clampf(roundf(z/4)*4,-margin,margin);
            }
            RegionData *chunk=build_chunk(cx,cz);
            int start=next.count;ok=true;
            for(int j=0;j<prefab.count && ok;j++) {
                QlcgSettlementPart p=prefab.parts[j];p.planned=true;p.x+=ox;p.z+=oz;if(p.parent>=0) p.parent+=start;
                ok=ground_allows(chunk,&p,false,&next) && qlcg_lot_put(&next,p,-1);
            }
            free(prefab.parts);
        }
    } else if(build.action==B_PLACE || (build.action==B_MOVE && build.moving>=0)) {
        QlcgSettlementPart p;
        bool transfer=build.moving>=0 && (cx!=build.move_cx || cz!=build.move_cz);
        ok=build_preview(cx,cz,x,z,&p);
        if(ok && build.action==B_PLACE && p.parent>=0 && !(p.flags&QLCG_PART_SURFACE)) {
            bool slotted=qlcg_lot_manor_id(old->parts[p.parent].model) || qlcg_lot_mounted_item(&p);
            for(int i=0;i<old->count;i++) if(old->parts[i].parent==p.parent && old->parts[i].model==p.model &&
               (!slotted || old->parts[i].slot==p.slot)) {
                free(next.parts);build_discard(&a,false);build.message[0]=0;return;
            }
        }
        if(ok && build.action==B_PLACE) p.planned=true;
        int index=transfer?-1:build.moving;
        if(ok && build.action==B_PLACE && build.mount_pick.roof && build.mount_pick.hit)
            index=build.mount_pick.replace;
        if(ok && build.action==B_PLACE) {
            const QlcgBuildingItem *placed=qlcg_building_item_from_handle(p.model);
            if(placed && placed->category==QLCG_ITEM_FLOOR_TILE) index=qlcg_lot_floor_tile_at(old,&p);
        }
        if(ok) ok=qlcg_lot_put(&next,p,index);
        if(ok && transfer) {
            const QlcgLot *old_source=qlcg_lot_at(build.world,build.move_cx,build.move_cz);
            QlcgLot source={0};
            ok=old_source && build_capture(&a,build.move_cx,build.move_cz,true,false) && qlcg_lot_copy(&source,old_source);
            if(ok) ok=qlcg_lot_copy_children(&source,build.moving,&next,next.count-1);
            if(ok) {
                qlcg_lot_remove(&source,build.moving);
                ok=qlcg_lot_commit(build.world,build.move_cx,build.move_cz,&source);
            }
            free(source.parts);
        }
        if(ok && build.foundation && qlcg_lot_model(p.model)->kind==QLCG_BUILDING_ROOM) {
            float half=4*p.scale;
            ChdLotBrush brush={.tool=LOT_RECT,.x=p.x-half,.z=p.z-half,.end_x=p.x+half,.end_z=p.z+half,.radius=half};
            build_clip_brush(&brush,cx,cz);
            qlcg_chd_lot_brush(build.world,selected_chunk(),&brush);
        }
    }
    build.has_start=false;
    if(ok && !terrain && !qlcg_lot_commit(build.world,cx,cz,&next)) {
        build_discard(&a,true);
        ok=false;
    }
    if(ok) {build_remember(a);build.moving=-1;build.message[0]=0;}
    else {build_discard(&a,false);snprintf(build.message,sizeof(build.message),"此处无法放置或没有可修改的目标");}
    free(next.parts);
}
void game_build_draw(UiContext *ui) {
    if(build.flag_page!=FLAG_EDIT) {game_view_terrain(ui);flag_actions_draw(ui);return;}
    build_workspace_sync();
    build_layers_prepare();
    BuildHud hud=build_hud_layout(ui);
    BuildSurfaceHud floating=build_surface_layout(ui,&hud);
    bool canvas=!build.dialog && !build.styles && !ui_pointer_blocked(ui) && build_over(ui,hud.safe) &&
        !build_nav_over(ui,&hud) && !build_over(ui,hud.top) && !build_over(ui,hud.left) &&
        !build_over(ui,hud.right) && !build_over(ui,hud.toggle) && !build_over(ui,hud.dock) &&
        !build_over(ui,floating.panel) && !build_over(ui,floating.picker) && !build_over(ui,floating.editor);
    if(ui->mouse_pressed) build.ui_pointer=!canvas;
    if(!ui->mouse_down) build.ui_slider=0;
    build_nav_input(ui,&hud);
    if(build.plan_map && !build.mode) build_plan_map_draw(ui,&hud,canvas && !build.ui_pointer);
    else build_scene(ui,&hud,canvas && !build.ui_pointer);
    if(hud.unit>0 && !ui->reduce_motion) {ui_flush(ui);ui_backdrop_capture(ui);}
    build_workspace_sync();
    bool blocked=ui->input_blocked;
    ui->input_blocked=blocked || build.dialog!=BUILD_DIALOG_NONE;
    build_workspace_draw_panels(ui,&hud,build_surface_selected()!=NULL);
    floating=build_surface_layout(ui,&hud);
    build_surface_draw(ui,&floating);
    ui->input_blocked=blocked;
    if(!ui->mouse_down) build.ui_pointer=false;
    if(build.dialog) build_dialog_draw(ui);
}
