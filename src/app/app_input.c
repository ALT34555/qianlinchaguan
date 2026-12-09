#include "app/app_doll_control.h"
#include "app/app_state.h"
#include "ui/pages/game/army_ui.h"
#include "core/dev_tools.h"
#include "ui/pages/game/terrain_tunnel.h"
#include "systems/world/climate/climate_season.h"

UiEditField *app_text_target(void) {
    static UiEditField f;
    UiContext *ui = &g_app.ui;
    if (ui->input_id != 0) {
        size_t cap = (ui->input_max_bytes > 0) ? ui->input_max_bytes + 1
                                               : sizeof(ui->input_buf);
        if (cap > sizeof(ui->input_buf)) cap = sizeof(ui->input_buf);
        f.buf       = ui->input_buf;
        f.cap       = cap;
        f.max_chars = ui->input_max_chars;
        f.ed        = &ui->edit_field;
        return &f;
    }
    if (g_app.chat_open) {
        f.buf       = g_app.chat_input;
        f.cap       = sizeof(g_app.chat_input);
        f.max_chars = QLCG_CHAT_MAX_CHARS;
        f.ed        = &ui->edit_chat;
        return &f;
    }
    return NULL;
}

void app_input_push_utf16(UiContext *ui, uint32_t unit) {
    uint32_t cp = unit;
    if (unit >= 0xD800u && unit <= 0xDBFFu) {   /* 高位代理：等低位 */
        ui->input_utf16_hi = unit;
        return;
    }
    if (unit >= 0xDC00u && unit <= 0xDFFFu) {   /* 低位代理：与高位拼合 */
        if (ui->input_utf16_hi == 0) return;
        cp = 0x10000u + ((ui->input_utf16_hi - 0xD800u) << 10) + (unit - 0xDC00u);
    }
    ui->input_utf16_hi = 0;
    if (cp < 0x20u || cp == 0x7Fu) return;      /* 控制字符不收 */

    UiEditField *f = app_text_target();
    if (f && ui_edit_insert_cp(f, cp)) ui->input_dirty = true;
}

static bool app_text_key_edit(unsigned int vk) {
    UiEditField *f = app_text_target();
    if (!f) return false;
    bool shift = qlcg_platform_key_down(QL_KEY_SHIFT) != 0;
    bool ctrl  = qlcg_platform_key_down(QL_KEY_CONTROL) != 0;
    bool changed = false;
    bool handled = true;

    switch (vk) {
        case QL_KEY_LEFT:   ui_edit_move(f, -1, shift, ctrl); break;
        case QL_KEY_RIGHT:  ui_edit_move(f, +1, shift, ctrl); break;
        case QL_KEY_HOME:   ui_edit_home(f, shift);           break;
        case QL_KEY_END:    ui_edit_end(f, shift);            break;
        case QL_KEY_DELETE: changed = ui_edit_delete_forward(f); break;
        case QL_KEY_INSERT:
            if (ctrl)       ui_edit_copy(f);
            else if (shift) changed = ui_edit_paste(f);
            break;
        case 'A': if (ctrl) { ui_edit_select_all(f); } else handled = false; break;
        case 'C': if (ctrl) { ui_edit_copy(f); }       else handled = false; break;
        case 'X': if (ctrl) { changed = ui_edit_cut(f); }   else handled = false; break;
        case 'V': if (ctrl) { changed = ui_edit_paste(f); } else handled = false; break;
        default: handled = false; break;
    }
    if (!handled) return false;
    if (f->ed) {
        QLCG_DEV_INPUT_LOG("[in] key vk %u caret %u anchor %u len %u\n",
               vk, f->ed->caret, f->ed->anchor, (unsigned)strlen(f->buf));
    }
    if (changed) g_app.ui.input_dirty = true;
    return true;
}

bool app_want_mouse_lock(void) {
    return g_app.screen == SCREEN_IN_GAME
        && g_app.view_mode == VIEW_MODE_3D
        && !g_app.inventory_ui.open && !game_doll_panel_open() && !game_build_open() && !game_civ_deficit_open()
        && !g_app.esc_paused
        && !g_app.settings_in_drawer
        && !g_app.touch.enabled;
}

static void capture_binding(int act, unsigned key, uint8_t mods) {
    QlBind *binds = g_app.settings.binds;
    int conflict = qlcg_bind_conflict(binds, act, (uint16_t)key, mods);
    if (conflict >= 0) {
        unsigned previous = binds[act].key;
        if (conflict != ACT_MAIN_HAND && conflict != ACT_OFF_HAND &&
            (previous == QL_KEY_MOUSE_LEFT || previous == QL_KEY_MOUSE_RIGHT)) {
            app_push_toast_k(UI_TOAST_WARNING, NULL, tr("bind.occupied"));
            return;
        }
        qlcg_bind_swap_key(binds, act, conflict);
        app_push_toast_k(UI_TOAST_WARNING, NULL, tr("bind.conflict"));
    } else {
        binds[act].key = (uint16_t)key;
        binds[act].mods = mods;
    }
    g_app.ui.capture_action = -1;
    qlcg_save_settings_disk(&g_app.settings);
}

static bool binding_capture_active(void) {
    return (g_app.screen == SCREEN_SETTINGS || g_app.settings_in_drawer) &&
           g_app.set_tab == SET_TAB_CONTROLS && !g_app.touch_layout_edit &&
           g_app.ui.capture_action >= 0 && g_app.ui.capture_action < ACT_COUNT;
}

bool app_capture_hand_mouse(unsigned key) {
    if (!binding_capture_active() || settings_confirm_active()) return false;
    int act = g_app.ui.capture_action;
    if (act != ACT_MAIN_HAND && act != ACT_OFF_HAND) return false;
    capture_binding(act, key, 0);
    return true;
}

static bool quick_inventory_key(unsigned key) {
    return key == 'B' && !qlcg_platform_key_down(QL_KEY_CONTROL) &&
           !qlcg_platform_key_down(QL_KEY_SHIFT) && !qlcg_platform_key_down(QL_KEY_MENU) &&
           qlcg_bind_conflict(g_app.settings.binds, ACT_INVENTORY, (uint16_t)key, 0) < 0;
}

void app_input_key_down(unsigned key, bool repeat) {
            if(game_build_open()) {
                if (game_build_editing() && g_app.ui.input_id) {
                    if (key==QL_KEY_RETURN) g_app.ui.input_commit=true;
                    else if (key==QL_KEY_ESCAPE && !repeat) app_text_focus_clear();
                    else app_text_key_edit(key);
                } else game_build_key(key,repeat);
                return;
            }
            if(game_civ_deficit_open() && game_civ_deficit_key(key,repeat)) return;
            if (settings_confirm_active()) {
                if (key == QL_KEY_ESCAPE && !repeat) settings_confirm_cancel();
                return;
            }
            QLCG_DEV_INPUT_LOG("[in] kd vk %u screen %d input %u chat %d\n",
                       (unsigned)key, (int)g_app.screen,
                       g_app.ui.input_id, (int)g_app.chat_open);
            if (binding_capture_active()) {
                unsigned normalized = qlcg_norm_key((uint16_t)key);
                if (repeat || key == QL_KEY_PROCESSKEY || key == QL_KEY_PACKET ||
                    normalized == QL_KEY_SHIFT || normalized == QL_KEY_CONTROL || normalized == QL_KEY_MENU)
                    return;
                if (key == QL_KEY_ESCAPE) {
                    g_app.ui.capture_action = -1;
                    return;
                }
                if (key == QL_KEY_OEM_2) {
                    app_push_toast_k(UI_TOAST_WARNING, NULL, tr("bind.occupied"));
                    return;
                }
                uint8_t mods = 0;
                if (qlcg_platform_key_down(QL_KEY_CONTROL)) mods |= QL_MOD_CTRL;
                if (qlcg_platform_key_down(QL_KEY_SHIFT)) mods |= QL_MOD_SHIFT;
                if (qlcg_platform_key_down(QL_KEY_MENU)) mods |= QL_MOD_ALT;
                capture_binding(g_app.ui.capture_action, key, mods);
                return;
            }
            bool quick_inventory = quick_inventory_key(key);
            if (g_app.screen == SCREEN_IN_GAME && g_app.inventory_ui.open) {
                if (key == QL_KEY_ESCAPE || quick_inventory || app_action_match(ACT_INVENTORY, key)) {
                    if (!repeat) game_inventory_toggle();
                    return;
                }
                if (key == 'R' && (game_inventory_modal() || g_app.inventory_ui.selected ||
                                   g_app.inventory_ui.catalog_item)) {
                    if (!repeat) game_inventory_rotate();
                    return;
                }
                if (game_inventory_modal()) return;
            }
            /* 1) 回车：字段提交 / 聊天发送，绝不被吞 */
            if (key == QL_KEY_RETURN) {
                if (g_app.ui.input_id != 0) {
                    g_app.ui.input_commit = true;
                    return;
                } else if (g_app.screen == SCREEN_IN_GAME && g_app.chat_open) {
                    app_chat_send();
                    return;
                }
            }
            if (game_army_key(key,repeat) || app_road_key(key,repeat) || game_tunnel_key(key,repeat)) return;
            /* 2) Esc：先放掉文本键盘占用，再关当前叠层 */
            if (key == QL_KEY_ESCAPE) {
                if (repeat) return;
                if (app_text_input_active()) {
                    app_text_focus_clear();
                    if (g_app.settings_in_drawer) {
                        g_app.settings_in_drawer    = false;
                        g_app.settings_back_to_game = false;
                        g_app.esc_paused            = true;
                    } else if (g_app.esc_paused) {
                        g_app.esc_paused = false;
                    }
                    return;
                }
                if (g_app.ui.select_id) g_app.ui.select_id = 0;
                else if (g_app.touch_layout_edit) settings_layout_cancel();
                else if (g_app.settings_in_drawer) {
                    /* 逐级退回：先收起设置抽屉回到菜单，再按一次才关菜单 */
                    g_app.settings_in_drawer    = false;
                    g_app.settings_back_to_game = false;
                    g_app.esc_paused            = true;
                }
                else if (g_app.screen == SCREEN_IN_GAME && !g_app.esc_paused && game_doll_panel_back()) return;
                else if (g_app.screen == SCREEN_IN_GAME) g_app.esc_paused = !g_app.esc_paused;
                else g_app.screen = SCREEN_START_HOME;
                return;
            }
            /* 编辑键处理 */
            if (app_text_key_edit(key)) return;
            /* 4)文本占用键盘：其余键不入玩法表 */
            if (app_text_input_active()) return;
            if (g_app.settings_in_drawer) return;
            if (game_doll_panel_open()) return;
            if (!repeat && !g_app.settings.touch_controls && app_action_match(ACT_INTERACT, key) &&
                ((g_app.terrain.seat.pose && game_terrain_seat_interact()) ||
                 game_build_interact() || game_doll_panel_interact() || game_terrain_seat_interact())) return;
            if (!repeat && g_app.screen == SCREEN_IN_GAME && !g_app.esc_paused &&
                !g_app.touch_layout_edit && (quick_inventory || app_action_match(ACT_INVENTORY, key))) {
                g_app.ui.select_id = 0;
                if (quick_inventory) game_inventory_quick_toggle();
                else game_inventory_toggle();
                return;
            }
            if (g_app.screen == SCREEN_IN_GAME && g_app.view_mode == VIEW_MODE_3D && !g_app.esc_paused) {
                bool main = app_action_match(ACT_MAIN_HAND, key);
                bool off = app_action_match(ACT_OFF_HAND, key);
                if (main || off) {
                    if (!repeat) game_terrain_press_hand(off);
                    return;
                }
            }
            app_key_track((unsigned int)key, true);
            if (app_action_match(ACT_DEBUG, key)) {
                g_app.show_debug_f12 = !g_app.show_debug_f12;
                return;
            }
            /* 斜杠键展开菜单并预填 '/'，对齐 base */
            if (key == QL_KEY_OEM_2 && g_app.screen == SCREEN_IN_GAME) {
                if (g_app.inventory_ui.quick) game_inventory_quick_toggle();
                g_app.ui.input_id = 0;   /* 打字目标切到聊天条 */
                g_app.esc_paused  = true;   /* 输入条只在展开态出现 */
                g_app.chat_open   = true;
                if (g_app.chat_input[0] == '\0') {
                    snprintf(g_app.chat_input, sizeof(g_app.chat_input), "/");
                }
                g_app.ui.edit_chat.caret  = (uint32_t)strlen(g_app.chat_input);
                g_app.ui.edit_chat.anchor = g_app.ui.edit_chat.caret;
                g_app.ui.chat_seen_frame   = g_app.ui.frame_idx;
                app_key_track_clear();
                QLCG_DEV_INPUT_LOG("[in] chat open\n");
                return;
            }
            if (app_action_match(ACT_VIEW_TOGGLE, key) && g_app.screen == SCREEN_IN_GAME) {
                app_toggle_world_view();
                return;
            }
            if (key == 'L' && g_app.screen == SCREEN_IN_GAME && g_app.view_mode == VIEW_MODE_2D &&
                g_app.world) {
                g_app.atlas.layer_panel_open = !g_app.atlas.layer_panel_open;
                return;
            }
            /* 双击跳跃由玩家模块处理 */
            if (app_action_match(ACT_UNDO, key) && g_app.screen == SCREEN_IN_GAME &&
                g_app.world && g_app.region && app_doll_controlled(NULL)) {
                int season = g_app.world->plant_season_forced ? g_app.snap.season_index
                           : qlcg_climate_season_index(g_app.world, g_app.region->site_cell, &g_app.snap);
                if (qlcg_eng_undo(g_app.region, g_app.world, season, &g_app.settings)) {
                    g_app.region->climate_season = season;
                    qlcg_terrain_set_season(&g_app.terrain, season);
                    qlcg_terrain_upload_region(&g_app.terrain, g_app.region, &g_app.settings);
                    app_push_toast_k(UI_TOAST_SUCCESS, NULL, tr("eng.undo"));
                }
                return;
            }
            if (app_action_match(ACT_QUICKSAVE, key) && !repeat) {
                app_quick_save();
                return;
            }
            if (key=='9' && !repeat && !g_app.esc_paused && !g_app.settings_in_drawer) {
                game_tunnel_begin();
                return;
            }
            if (key >= '1' && key <= '8' && app_doll_controlled(NULL) && g_app.screen == SCREEN_IN_GAME) {
                EngToolType t = (EngToolType)(key - '1');
                g_app.atlas.eng_tool   = t;
                g_app.terrain.eng_tool = t;
                return;
            }
            return;
}

void app_input_character(uint32_t unit) {
            UiEditField *f = app_text_target();
            if (f) {
                if (unit == QL_KEY_BACK) {
                    if (ui_edit_backspace(f)) g_app.ui.input_dirty = true;
                } else if (g_app.ui.input_id != 0 && g_app.ui.input_mode == UI_INPUT_NUM) {
                    if ((unit >= '0' && unit <= '9') || unit == '.') {
                        if (unit != '.' || strchr(g_app.ui.input_buf, '.') == NULL) {
                            if (ui_edit_insert_cp(f, (uint32_t)unit)) g_app.ui.input_dirty = true;
                        }
                    }
                } else {
                    app_input_push_utf16(&g_app.ui, (uint32_t)unit);
                }
                if (f->ed) {
                    QLCG_DEV_INPUT_LOG("[in] char %u caret %u len %u\n",
                           (unsigned)unit, f->ed->caret,
                           (unsigned)strlen(f->buf));
                }
            }
            return;
}
