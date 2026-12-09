/* 游戏内山川视图：3D 场景与自然工程点选 */
#include "app/app_state.h"
#include "app/app_doll_control.h"
#include "hud_layout.h"
#include "terrain_tunnel.h"
#include "terrain3d/terrain_metrics.h"
#include "terrain3d/terrain_dolls.h"
#include "terrain3d/terrain_tools.h"
#include "systems/dolls/doll_life.h"
#include "ui/ui_inventory_art.h"

static bool terrain_tools_available(void) {
    return g_app.screen == SCREEN_IN_GAME && g_app.view_mode == VIEW_MODE_3D &&
           app_doll_controlled(NULL) && g_app.world && g_app.region && !g_app.esc_paused && !g_app.settings_in_drawer &&
           !game_inventory_modal() && !g_app.chat_open && !g_app.touch_layout_edit &&
           !game_doll_panel_open() && !game_build_open() && !settings_confirm_active() && g_app.terrain.eng_tool == ENG_TOOL_NONE;
}

void game_terrain_press_hand(bool off_hand) {
    if (!terrain_tools_available() || g_app.terrain.seat.pose) return;
    g_app.terrain.tool_key_pressed |= 1u << off_hand;
    g_app.terrain.tool_key_down |= 1u << off_hand;
}

static void terrain_tool_input(UiContext *ui) {
    TerrainRenderer *terrain = &g_app.terrain;
    UiTouch *touch = &g_app.touch;
    const bool touch_pressed[] = {ui_touch_take_press(touch, UI_TOUCH_ITEM_MAIN_HAND),
                                 ui_touch_take_press(touch, UI_TOUCH_ITEM_OFF_HAND)};
    if (!terrain_tools_available() || terrain->seat.pose || (terrain->external_camera && !terrain->camera_reticle_visible)) {
        qlcg_terrain_tools_cancel(terrain);
        return;
    }
    bool quick_mouse = g_app.inventory_ui.quick && !touch->enabled && !ui->pointer_touch;
    bool mouse = (terrain->mouse_captured || quick_mouse) && !game_scene_over_ui(ui);
    for (int hand = 0; hand < 2; hand++) {
        int action = hand ? ACT_OFF_HAND : ACT_MAIN_HAND;
        unsigned key = g_app.settings.binds[action].key;
        bool left = mouse && app_action_match(action, QL_KEY_MOUSE_LEFT);
        bool right = mouse && app_action_match(action, QL_KEY_MOUSE_RIGHT);
        bool keyboard_held = (terrain->tool_key_down & (1u << hand)) && app_action_match(action, key);
        bool touch_held = touch->enabled && touch->btn_down[UI_TOUCH_ITEM_MAIN_HAND - 1 + hand];
        TerrainToolInput input = {
            .pressed = touch_pressed[hand] || (terrain->tool_key_pressed & (1u << hand)) ||
                       (left && ui->mouse_clicked) || (right && ui->right_clicked),
            .held = touch_held || keyboard_held || (left && ui->mouse_down) || (right && ui->right_down),
            .dt = ui->dt
        };
        InventorySlot slot=hand?INV_SLOT_OFF_HAND:INV_SLOT_MAIN_HAND;
        if (inventory_equipped(&g_app.world->inventory,slot)==INV_ITEM_FLAG) {
            terrain->tool_work[hand]=(TerrainToolWork){0};
            if (input.pressed && app_doll_plant_flag(slot)) {
                app_doll_worked();
                break;
            }
            continue;
        }
        bool worked;
        const char *notice_key =
            qlcg_terrain_tool_use(terrain, g_app.region, g_app.world, &g_app.settings, hand != 0, input, &worked);
        if (worked) {
            app_doll_worked();
            app_reset_tutorial_toasts(false);
        } else if (notice_key && (input.pressed || !terrain->tool_work[hand].active)) {
            app_tutorial_error(notice_key, qlcg_now_ms());
        }
    }
    terrain->tool_key_pressed = 0;
}

bool game_terrain_seat_interact(void) {
    TerrainRenderer *terrain=&g_app.terrain;
    if (!terrain_tools_available() || (terrain->external_camera && !terrain->camera_reticle_visible && !terrain->seat.pose))
        return false;
    TerrainDollRef host;
    if (!app_doll_controlled(&host)) return false;
    MacroWorld *home=NULL;
    int faction=-1;
    const QlcgDollLifeResident *resident=app_doll_lookup(host,&home,&faction);
    if (!resident || (!terrain->seat.pose && inventory_movement_blocked(&g_app.world->inventory,
        g_app.world->inventory_rules.unlimited_weight,true,false))) return false;
    if (!terrain->seat.pose)
        qlcg_terrain_update_aim_probe(terrain,g_app.region,g_app.world,&g_app.settings,false);
    const QlcgDollType *type=qlcg_doll_resident_type(home,faction>=0?home->factions+faction:NULL,resident);
    QlcgDollBody body=qlcg_doll_body(resident,type);
    if (qlcg_terrain_sit(terrain,g_app.region,&g_app.settings,body)) {
        qlcg_terrain_tools_cancel(terrain);
        app_reset_tutorial_toasts(false);
        return true;
    }
    if (terrain->aim_target.kind!=AIM_HIT_SEAT || !terrain->aim_target.seat.occupied) return false;
    app_tutorial_error("seat.occupied", qlcg_now_ms());
    return true;
}

static void terrain_seat_hint(UiContext *ui,float cx,float cy) {
    if (!terrain_tools_available()) return;
    TerrainRenderer *terrain=&g_app.terrain;
    const QlcgDollSeatInfo *pose=qlcg_doll_seat_info(terrain->seat.pose);
    QlcgSeatMount seat;
    if (!pose && (terrain->aim.kind==AIM_HIT_DOLL || terrain->aim.kind==AIM_HIT_FLAG ||
                  !qlcg_terrain_seat_offer(terrain,g_app.region,&seat))) return;
    char description[112],label[172];
    bool occupied=!pose && seat.occupied;
    if (pose) {
        char key[40];
        snprintf(key,sizeof(key),"seat.pose.%s",pose->id);
        snprintf(description,sizeof(description),tr("seat.next"),tr(key));
    } else snprintf(description,sizeof(description),"%s",tr(seat.kind==QLCG_SEAT_CHAIR?"seat.sit":"seat.ground"));
    if (g_app.settings.touch_controls) snprintf(label,sizeof(label),"%s",description);
    else {
        const QlBind *bind=&g_app.settings.binds[ACT_INTERACT];
        char key[44];qlcg_bind_key_label(bind->key,bind->mods,key,sizeof(key));
        snprintf(label,sizeof(label),"[%s] %s",key,description);
    }
    float size=ui->met.size,px=13*ui->met.scale;
    float w=fminf(fmaxf(116*size,ui_text_width_px(ui,UI_FACE_BODY,px,true,label)+22*size),ui->win_w*.76f);
    float h=(g_app.settings.touch_controls?40:27)*size;
    float footer=pose?17*size:0;
    if (pose) cx=ui->win_w*.5f;
    float x=qlcg_clampf(cx-w*.5f,ui->safe_edges[0],ui->win_w-ui->safe_edges[2]-w);
    float bottom=ui->win_h-ui->safe_edges[3]-h-footer;
    float y=qlcg_clampf(pose?bottom-38*size:cy+34*size,ui->safe_edges[1],bottom);
    ui_draw_rect(ui,x,y,w,h+footer,with_alpha(ui->pal.bg_card,.96f));
    ui_draw_border(ui,x,y,w,h+footer,1,ui->pal.border_soft);
    if (g_app.settings.touch_controls) {
        if (ui_button(ui,x,y,w,h,label,false,!occupied)) {
            game_terrain_seat_interact();ui_pointer_consume(ui);
        }
    } else {
        ui_draw_text_px_center(ui,UI_FACE_BODY,px,true,x+w*.5f,y+4*size,label,ui->pal.text_main);
    }
    if (pose) ui_draw_text_px_center(ui,UI_FACE_BODY,11*ui->met.scale,false,x+w*.5f,y+h+2*size,
                                    tr("seat.stand"),ui->pal.text_main);
}

static void terrain_tool_bars(UiContext *ui, float cx, float cy) {
    if (!g_app.settings.aim_highlight) return;
    float scale = qlcg_clampf(ui->met.size, .85f, 1.6f);
    float width = 64*scale, height = 5*scale, line = scale;
    float x = cx - width*.5f, y = cy + 23*scale;
    for (int hand = 0; hand < 2; hand++) {
        float progress = qlcg_terrain_tool_progress(&g_app.terrain, hand != 0);
        if (progress < 0) continue;
        ui_draw_rect(ui, x, y, width, height, ui_rgba(36, 29, 23, 220));
        if (progress > 0)
            ui_draw_rect(ui, x + line, y + line, (width - 2*line)*progress, height - 2*line, tk_of(ui, QL_GOLD));
        y += height + 3*scale;
    }
}

void game_view_terrain(UiContext *ui) {
    g_app.terrain.viewport_w = ui->win_w;
    g_app.terrain.viewport_h = ui->win_h;
    qlcg_terrain_prepare_frame(&g_app.terrain,g_app.region,&g_app.settings);
    TerrainHandSprite hand_sprites[2];
    unsigned mask=app_doll_controlled(NULL) && !g_app.terrain.seat.pose && g_app.settings.camera_view==CAMERA_FIRST_PERSON
        ? qlcg_terrain_hand_sprites(&g_app.terrain,g_app.world,(float)g_app.settings.fov,
                                   (float)ui->win_w,(float)ui->win_h,hand_sprites) : 0;
    GLuint hand_art[2] = {0, 0};
    for (int i = 0; i < 2; ++i) if (mask & (1u << i)) {
        hand_art[i] = ui_inventory_art_texture(ui, hand_sprites[i].item, UI_INV_ART_NORMAL);
        if (!hand_art[i]) mask &= ~(1u << i);
    }
    g_app.terrain.tool_sprite_mask=mask;
    /* 3D 山川场景渲染与交互 */
    ui_flush(ui);
    /* 场景抗锯齿与分辨率缩放 */
    qlcg_metrics.samples=0;
    bool offscreen = g_app.region && app_lowres_begin(ui->win_w, ui->win_h);
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);qlcg_metrics.width=viewport[2];qlcg_metrics.height=viewport[3];
    g_app.terrain.msaa_active = offscreen && app_lowres_msaa();
    if(g_app.terrain.msaa_active)qlcg_metrics.samples=qlcg_gl_caps.max_samples>=4?4:2;
    g_app.terrain.dolls_paused = g_app.clock.paused || g_app.esc_paused || g_app.settings_in_drawer;
    g_app.terrain.tunnel_preview_visible=game_tunnel_editing();
    qlcg_terrain_render(&g_app.terrain, g_app.region, g_app.world, &g_app.clock,
                        g_app.snap.utc_offset_min, &g_app.settings, ui->win_w, ui->win_h);
    g_app.terrain.tool_sprite_mask=0;
    QlcgDollSpeech speech;
    while (qlcg_terrain_dolls_take_speech(&g_app.terrain,&speech)) {
        char line[QLCG_CHAT_LINE_BYTES];
        snprintf(line,sizeof(line),"【%s】%s",qlcg_i18n_content_text(speech.speaker),qlcg_i18n_content_text(speech.text));
        app_push_chat(line);
    }
    if (offscreen) {
        app_lowres_end(ui->win_w, ui->win_h, ui->pix_w, ui->pix_h, app_lowres_pixelated());
    }
    /* 501：模糊场景，准心与 HUD 保持清晰 */
    float sfx_blur = ui_status_feedback_blur(&g_app.status_feedback);
    if (sfx_blur > 0.0f) ui_backdrop_blur_overlay(ui, sfx_blur);
    ui_backdrop_capture(ui);
    for (int i = 0; i < 2; ++i) if (hand_art[i]) {
        const TerrainHandSprite *sprite = &hand_sprites[i];
        ui_use_sprite_tex(ui, hand_art[i]);
        ui_draw_sprite_rect_rot(ui, sprite->cx, sprite->cy, sprite->size, sprite->size, sprite->radians,
                                0, 0, 1, 1, 0xFFFFFFFFu);
    }
    game_doll_panel_input(ui);
    terrain_tool_input(ui);
    if (!game_build_open()) game_doll_combat_overlay(ui);

    /* 处理 3D 山川内自然工程点击改造 */
    if (app_doll_controlled(NULL) && !game_scene_over_ui(ui) && ui->mouse_clicked &&
        (!g_app.terrain.external_camera || g_app.terrain.camera_reticle_visible) &&
        g_app.terrain.eng_tool != ENG_TOOL_NONE && g_app.terrain.eng_tool != ENG_TOOL_TUNNEL && g_app.terrain.has_hover) {
        int season = g_app.region->climate_season;
        if (g_app.terrain.eng_tool == ENG_TOOL_RIVER) {
            int idx = g_app.terrain.river_pt_count ? 1 : 0;
            g_app.terrain.river_pts_x[idx] = g_app.terrain.hover_lx;
            g_app.terrain.river_pts_z[idx] = g_app.terrain.hover_lz;
            g_app.terrain.river_pt_count = idx+1;
            if (g_app.terrain.river_pt_count >= 2) {
                EngResult result=qlcg_eng_region_river(g_app.region, g_app.world,
                                      g_app.terrain.river_pts_x, g_app.terrain.river_pts_z,
                                      g_app.terrain.river_pt_count,
                                      g_app.terrain.river_width_m, g_app.terrain.river_depth_m,
                                      g_app.terrain.river_meander, season, &g_app.settings);
                if (result==ENG_APPLIED) {
                    qlcg_terrain_upload_region(&g_app.terrain, g_app.region, &g_app.settings);
                    g_app.terrain.river_pt_count = 0;
                    app_push_toast_k(UI_TOAST_SUCCESS, NULL, tr("terrain.river.done"));
                } else {
                    app_push_toast_k(UI_TOAST_WARNING,NULL,tr(result==ENG_CAPACITY?
                                     "engineering.capacity":"engineering.river.noChange"));
                }
            } else {
                app_push_toast_k(UI_TOAST_WARNING, NULL, tr("terrain.river.src"));
            }
        } else {
            EngResult result=qlcg_eng_region_brush(g_app.region, g_app.world, g_app.terrain.eng_tool,
                                  g_app.terrain.hover_lx, g_app.terrain.hover_lz,
                                  g_app.terrain.brush_radius, season, &g_app.settings);
            if (result==ENG_APPLIED) qlcg_terrain_upload_region(&g_app.terrain,g_app.region,&g_app.settings);
            if (result==ENG_CAPACITY) app_push_toast_k(UI_TOAST_WARNING,NULL,tr("engineering.capacity"));
        }
    }

    /* base：暂停或设置抽屉打开时准星隐藏 */
    if (!g_app.esc_paused && !g_app.settings_in_drawer && !game_doll_panel_open() &&
        (!g_app.terrain.external_camera || g_app.terrain.camera_reticle_visible)) {
        const TerrainRenderer *terrain = &g_app.terrain;
        float cx = (terrain->external_camera ? terrain->camera_reticle[0] : .5f)*ui->win_w;
        float cy = (terrain->external_camera ? terrain->camera_reticle[1] : .5f)*ui->win_h;
        ui_draw_crosshair_at(ui, g_app.settings.crosshair, cx, cy);
        if (terrain->camera_reticle_on_flag && g_app.settings.crosshair!=CROSSHAIR_NONE)
            ui_draw_circle(ui, cx, cy, 2.5f, ui->pal.accent_gold);
        terrain_tool_bars(ui, cx, cy);
        terrain_seat_hint(ui,cx,cy);
    }
}
