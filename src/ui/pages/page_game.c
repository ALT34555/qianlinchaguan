/* 游戏内页面骨架：按视图分发并叠加各层 HUD */
#include "app/app_state.h"
#include "game/hud_layout.h"
#include "game/terrain_tunnel.h"
#include "game/army_ui.h"

bool game_scene_over_ui(UiContext *ui) {
    UiRect menu=game_menu_bounds(ui);
    return game_build_open() || game_civ_deficit_open() || game_tunnel_over(ui) || game_build_prompt_over(ui) || ui_pointer_blocked(ui) || g_app.esc_paused || g_app.settings_in_drawer ||
           g_app.chat_open || g_app.touch_layout_edit || settings_confirm_active() ||
           game_chat_over_ui(ui) || game_debug_over_ui(ui) || game_inventory_over_ui(ui) ||
           game_doll_panel_over_ui(ui) || ui_pointer_in_rect(ui,menu.x,menu.y,menu.w,menu.h) ||
           ui_pointer_in_rect(ui, 0, 0, (float)ui->win_w,
                              ui->safe_y_px + game_top_bar_height(ui));
}

bool render_screen_in_game(UiContext *ui) {
    if(game_build_open()) {game_build_draw(ui);return false;}
    if (!g_app.esc_paused || g_app.settings_in_drawer) g_app.manual_slots_open = false;
    InventoryUi *inventory = &g_app.inventory_ui;
    bool quick = inventory->open && inventory->quick && !g_app.esc_paused && !g_app.settings_in_drawer;
    if (quick) inventory->slide = ui->reduce_motion ? 1 : fminf(1, inventory->slide + ui->dt/.24f);
    bool covered = quick && (inventory->pointer_owned || game_inventory_over_ui(ui));
    bool saved_blocked = ui->input_blocked;
    ui->input_blocked = covered || game_scene_over_ui(ui);
    if (g_app.view_mode == VIEW_MODE_ATLAS) {
        game_doll_panel_close();
        if (game_view_atlas(ui)) {
            ui->input_blocked = saved_blocked;
            return false;
        }
    } else {
        game_view_terrain(ui);
    }
    ui->input_blocked = saved_blocked;

    if (game_inventory_modal() && !g_app.esc_paused && !g_app.settings_in_drawer) {
        game_inventory_panel(ui);
        return false;
    }

    /* 状态层在场景之上、HUD 之下 */
    ui_status_feedback_draw(ui, &g_app.status_feedback);

    hud_reset(ui);
    hud_reserve_top(ui, game_top_bar_height(ui));   /* 通栏顶栏先让位 */
    ui->input_blocked = saved_blocked || g_app.esc_paused || g_app.settings_in_drawer ||
                        covered || game_inventory_modal();
    if (game_doll_panel_open()) {
        ui->input_blocked=saved_blocked;
        game_doll_panel_draw(ui);
        return false;
    }
    game_character_status_draw(ui);
    render_debug_overlay_f12(ui);
    if(g_app.view_mode==VIEW_MODE_TERRAIN) game_doll_panel_draw(ui);
    game_build_prompt(ui);
    game_army_orders(ui);
    ui_touch_draw(&g_app.touch, ui);   /* 虚拟按键压在 HUD 之上 */
    ui->input_blocked = saved_blocked || settings_confirm_active() || g_app.touch_layout_edit ||
                        covered || game_inventory_modal();
    game_tunnel_draw(ui);
    if (!g_app.esc_paused && !g_app.settings_in_drawer && !game_inventory_modal() && game_civ_deficit_open())
        game_civ_deficit_draw(ui);
    game_chat_panel(ui);
    ui->input_blocked = saved_blocked;
    /* 抽屉叠于场景与聊天之上，取代ESC菜单 */
    bool saved_outline = ui->menu_outline;
    ui->menu_outline = g_app.esc_paused || g_app.settings_in_drawer;
    if (g_app.settings_in_drawer) render_screen_settings(ui);
    else                          game_esc_menu(ui);
    ui->menu_outline = saved_outline;

    if (ui->select_id == 9101 && g_app.view_mode == VIEW_MODE_ATLAS &&
        !g_app.esc_paused && !g_app.settings_in_drawer && !game_inventory_modal()) {
        ui->input_blocked = saved_blocked || covered;
        int picked = ui_select_popup(ui);
        if (picked >= 0) qlcg_atlas_set_projection(&g_app.atlas, g_app.world, (PlanetView)picked);
        ui->input_blocked = saved_blocked;
    }

    if (quick) {
        ui->input_blocked = saved_blocked || covered;
        ui_toast_render(ui, &g_app.toasts);
        ui->input_blocked = saved_blocked;
        bool saved_toast = ui->toast_blocked;
        bool saved_select = ui->select_input;
        if (covered) {
            ui->toast_blocked = false;
            ui->select_input = true;
        }
        UiRect dock = game_inventory_quick_bounds(ui);
        if (dock.w > 0 && dock.h > 0) {
            ui->input_blocked = saved_blocked || (ui->mouse_clicked && !inventory->pointer_owned);
            ui_clip_push(ui, dock.x, dock.y, dock.w, dock.h);
            game_inventory_panel(ui);
            ui_clip_pop(ui);
            ui->input_blocked = saved_blocked;
        }
        ui->toast_blocked = saved_toast;
        ui->select_input = saved_select;
    }

    if (!g_app.settings_in_drawer) game_top_bar(ui);
    /* 自动存档图标贴右上角 */
    game_save_indicator(ui);
    /* 菜单钮常驻最上层，展开时点它即关 */
    ui->input_blocked = saved_blocked || settings_confirm_active() || g_app.touch_layout_edit ||
                        covered || game_inventory_modal();
    game_menu_button(ui);
    ui->input_blocked = saved_blocked;
    return quick;
}
