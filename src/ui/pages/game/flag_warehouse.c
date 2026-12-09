#include "build_internal.h"
#include "hud_layout.h"
#include "ui/ui_scroll.h"
#include "systems/civilization/faction_naming.h"
#include "systems/world/world_infinite.h"
#include "app/app_doll_control.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { FLAG_WH_SCROLL = 0xf570, WH_FILTER_ALL = 0 };

typedef struct {
    bool selected, dragging, regrab, press_pending, pointer_owned;
    bool right_page, show_pack, magnified, src_wh;
    int grid_page, category, start_x, start_y, error;
    InventoryPosition src_pos;
    char src_id[INV_ID_BYTES];
    uint16_t src_wear;
    int filtered_count;
} WarehouseUi;

static WarehouseUi wh;

static bool pointer_in(UiContext *ui, float x, float y, float w, float h) {
    return ui_pointer_in_rect(ui, x, y, w, h);
}

static bool point_in(float px, float py, float x, float y, float w, float h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

static bool press_moved(const UiContext *ui) {
    return abs(ui->mouse_x - wh.start_x) + abs(ui->mouse_y - wh.start_y) > 5 * ui->met.size;
}

static void select_first_player_item(const Inventory *inv) {
    for (int g = INV_GRID_POCKET; g >= INV_GRID_PACK; g--) {
        int cols, rows;
        inventory_grid_dimensions(inv, g, &cols, &rows);
        for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
            if (inventory_grid_item(inv, g, x, y)) {
                wh.selected = true;wh.src_wh = false;
                wh.show_pack = (g == INV_GRID_PACK);
                wh.src_pos = (InventoryPosition){x, y, g};
                return;
            }
        }
    }
}

void flag_warehouse_open(void) {
    memset(&wh, 0, sizeof(wh));
    if (build.world) select_first_player_item(&build.world->inventory);
    ui_scroll_reset(&g_app.ui, FLAG_WH_SCROLL);
}

bool flag_warehouse_dragging(void) {
    return wh.dragging && press_moved(&g_app.ui);
}

bool flag_warehouse_pointer_down(UiContext *ui) {
    if (!game_build_stores_open() || ui_pointer_blocked(ui)) return false;
    wh.pointer_owned = true;
    if (!wh.press_pending) {
        wh.press_pending = true;
        wh.start_x = ui->mouse_x;
        wh.start_y = ui->mouse_y;
    }
    return true;
}

void flag_warehouse_pointer_cancel(void) {
    wh.pointer_owned = wh.press_pending = wh.dragging = wh.regrab = false;
}

static bool entry_matches_cat(const QlcgWarehouseEntry *e, int cat) {
    if (cat == WH_FILTER_ALL) return true;
    const InventoryItemInfo *info = inventory_item_info(inventory_item_find(e->id));
    return info && (int)info->category == cat - 1;
}

static int find_wh_index(const QlcgWarehouseEntry *entries, size_t n, const char *id, uint16_t wear) {
    for (size_t i = 0; i < n; i++)
        if (entries[i].wear == wear && !strcmp(entries[i].id, id)) return (int)i;
    return -1;
}

static void sync_wh_selection(const MacroWorld *home) {
    if (!wh.selected) return;
    if (!wh.src_wh) {
        if (!inventory_at(&build.world->inventory, &wh.src_pos)) wh.selected = false;
        return;
    }
    if (!qlcg_civ_warehouse_count(home, build.faction, wh.src_id, wh.src_wear, NULL))
        wh.selected = false;
}

static void format_qty(char *out, size_t cap, uint32_t n) {
    if (n >= 1000000u) snprintf(out, cap, "%uM", n / 1000000u);
    else if (n >= 10000u) snprintf(out, cap, "%uk", n / 1000u);
    else snprintf(out, cap, "%u", n);
}

static bool do_deposit(MacroWorld *home, InventoryPosition pos, unsigned max_cnt) {
    if (!home || !qlcg_civ_warehouse_deposit_slot(home, build.faction, &build.world->inventory, pos, max_cnt, true)) {
        wh.error = 3;return false;
    }
    wh.error = 0;
    sync_wh_selection(home);
    if (!wh.selected) select_first_player_item(&build.world->inventory);
    return true;
}

static bool do_withdraw(MacroWorld *home, const char *id, uint16_t wear, unsigned max_cnt) {
    if (!home) return false;
    bool leader = qlcg_civ_player_is_leader(home, build.faction);
    if (!qlcg_civ_warehouse_withdraw(home, build.faction, &build.world->inventory, id, wear, max_cnt, leader)) {
        wh.error = 2;return false;
    }
    wh.error = 0;
    sync_wh_selection(home);
    return true;
}

static bool do_convert(MacroWorld *home, const char *id, uint16_t wear, uint32_t cnt) {
    if (!home || !qlcg_civ_player_is_leader(home, build.faction)) return false;
    if (!qlcg_civ_warehouse_convert_entry(home, build.faction, id, wear, cnt, true)) {
        wh.error = 3;return false;
    }
    wh.error = 0;
    sync_wh_selection(home);
    return true;
}

static void move_player_cursor(int step) {
    const Inventory *inv = &build.world->inventory;
    int grid = wh.show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
    int cols, rows;
    inventory_grid_dimensions(inv, grid, &cols, &rows);
    InventoryPosition list[INV_MAX_W * INV_MAX_H];
    int n = 0, cur = -1;
    for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
        if (!inventory_grid_item(inv, grid, x, y)) continue;
        if (wh.selected && !wh.src_wh && wh.src_pos.slot == grid && wh.src_pos.x == x && wh.src_pos.y == y) cur = n;
        list[n++] = (InventoryPosition){x, y, grid};
    }
    if (!n) {wh.selected = false;return;}
    int next = cur < 0 ? 0 : (cur + n + step) % n;
    wh.selected = true;wh.src_wh = false;wh.src_pos = list[next];
}

static void move_wh_cursor(const MacroWorld *home, int step) {
    size_t count=0;
    const QlcgWarehouseEntry *entries=qlcg_civ_warehouse_entries(home,build.faction,&count);
    size_t first=count,last=count,previous=count,next=count;
    bool found=false;
    for (size_t i=0;i<count;i++) {
        const QlcgWarehouseEntry *entry=entries+i;
        if (!entry_matches_cat(entry,wh.category)) continue;
        if (first==count) first=i;
        if (found && next==count) next=i;
        if (wh.selected && wh.src_wh && entry->wear==wh.src_wear && !strcmp(entry->id,wh.src_id)) {
            previous=last;
            found=true;
        }
        last=i;
    }
    if (first==count) {wh.selected=false;return;}
    size_t destination=first;
    if (found && step>0 && next<count) destination=next;
    if (found && step<0) destination=previous<count?previous:last;
    const QlcgWarehouseEntry *entry=entries+destination;
    wh.selected=true;wh.src_wh=true;
    snprintf(wh.src_id,sizeof(wh.src_id),"%s",entry->id);
    wh.src_wear=entry->wear;
}

void flag_warehouse_key(unsigned key) {
    MacroWorld *home = build_flag_home();
    if (key == QL_KEY_ESCAPE) {
        build.flag_page = FLAG_ACTIONS;build.message[0] = 0;
        flag_warehouse_pointer_cancel();
        return;
    }
    if (!home) return;
    if (key == QL_KEY_TAB) {
        wh.src_wh = !wh.src_wh;wh.right_page = wh.src_wh;wh.selected = false;wh.error = 0;
        if (wh.src_wh) move_wh_cursor(home, 0);
        else move_player_cursor(0);
        return;
    }
    int step = (key == QL_KEY_RIGHT || key == QL_KEY_DOWN) ? 1 :
               (key == QL_KEY_LEFT || key == QL_KEY_UP) ? -1 : 0;
    if (step) {
        if (wh.src_wh) move_wh_cursor(home, step);
        else move_player_cursor(step);
        return;
    }
    if (key == QL_KEY_RETURN) {
        sync_wh_selection(home);
        if (!wh.selected) select_first_player_item(&build.world->inventory);
        if (!wh.selected) return;
        if (!wh.src_wh) do_deposit(home, wh.src_pos, 1);
        else do_withdraw(home, wh.src_id, wh.src_wear, 1);
    }
}

static int grid_used_cells(const Inventory *inv, int grid, int cols, int rows) {
    int used = 0;
    for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
        const InventoryItemInfo *info = inventory_item_info(inventory_grid_item(inv, grid, x, y));
        if (info) used += info->width * info->height;
    }
    return used;
}

static const char *wh_stock_display_name(const char *id) {
    if (!strcmp(id, "ore.copper")) return tr("inv.item.copper_ore.name");
    if (!strcmp(id, "ore.iron")) return tr("inv.item.iron_ore.name");
    InventoryItem item = inventory_item_find(id);
    const InventoryItemInfo *info = inventory_item_info(item);
    return info ? tr(info->name_key) : id;
}

static void draw_player_grid(UiContext *ui, float ax, float ay, float aw, float ah, float u,
                             InventoryPosition *hit_pos, bool *hit_valid, InventoryPosition *orig_pos) {
    Inventory *inv = &build.world->inventory;
    bool packed = inventory_equipped(inv, INV_SLOT_PACK) != INV_ITEM_NONE;
    if (!packed) wh.show_pack = false;
    int grid = wh.show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
    int cols, rows;
    inventory_grid_dimensions(inv, grid, &cols, &rows);
    char dims[24];
    snprintf(dims, sizeof(dims), "%d × %d", cols, rows);
    game_inventory_section(ui, ax, ay, aw - 65 * u, u, tr(wh.show_pack ? "inv.pack.extra" : "inv.pack.base"));
    ui_draw_text_px_right(ui, UI_FACE_MONO, 14 * u, true, ax + aw, ay + 1 * u, dims, tk_of(ui, QL_PRIMARY_TEXT));
    float tab_y = ay + 25 * u, tab_h = 25 * u, gap = 4 * u, tw = (aw - gap) * .5f;
    if (game_inventory_action_btn(ui, ax, tab_y, tw, tab_h, tr("inv.pack.base"), 12 * u, !wh.show_pack, false) ||
        (wh.dragging && press_moved(ui) && pointer_in(ui, ax, tab_y, tw, tab_h))) {
        wh.show_pack = false;wh.grid_page = 0;
    }
    if (packed) {
        if (game_inventory_action_btn(ui, ax + tw + gap, tab_y, tw, tab_h, tr("inv.pack.extra"), 12 * u, wh.show_pack, false) ||
            (wh.dragging && press_moved(ui) && pointer_in(ui, ax + tw + gap, tab_y, tw, tab_h))) {
            wh.show_pack = true;wh.grid_page = 0;
        }
    } else {
        ui_draw_rect(ui, ax + tw + gap, tab_y, tw, tab_h, tk_of(ui, QL_SURFACE_LO));
        ui_draw_border(ui, ax + tw + gap, tab_y, tw, tab_h, 1, tk_of(ui, QL_LINE_SOFT));
        ui_draw_text_ellipsis(ui, UI_FACE_BODY, 11 * u, false, ax + tw + gap + 3 * u, tab_y + 4 * u,
                              tw - 6 * u, 1, tr("inv.pack.disabled"), ui->pal.text_sub);
    }
    grid = wh.show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
    inventory_grid_dimensions(inv, grid, &cols, &rows);
    if (!cols || !rows) return;
    float top = tab_y + tab_h + 7 * u, bottom = ay + ah - 28 * u, inset = 6 * u;
    float well_h = fmaxf(20 * u, bottom - top);
    ui_draw_rect_grad(ui, ax, top, aw, well_h, tk_of(ui, QL_BG_DEEP), tk_of(ui, QL_SURFACE_LO));
    ui_draw_border(ui, ax, top, aw, well_h, 1, tk_of(ui, QL_LINE));
    int vis_w = cols, vis_h = rows;
    if (wh.magnified && wh.show_pack) {
        vis_w = (int)fminf((float)cols, fmaxf(4.f, floorf((aw - 2 * inset) / (40 * u))));
        vis_h = (int)fminf((float)rows, fmaxf(4.f, floorf((well_h - 2 * inset) / (40 * u))));
    }
    int px_pages = (cols + vis_w - 1) / vis_w, py_pages = (rows + vis_h - 1) / vis_h;
    int pages = px_pages * py_pages;
    if (wh.grid_page >= pages) wh.grid_page = 0;
    int fx = (wh.grid_page % px_pages) * vis_w, fy = (wh.grid_page / px_pages) * vis_h;
    float cell = fminf((aw - 2 * inset) / vis_w, (well_h - 2 * inset) / vis_h);
    if (cell < 2) return;
    float cw = (float)fminf(vis_w, cols - fx) * cell, ch = (float)fminf(vis_h, rows - fy) * cell;
    float cx0 = ax + (aw - vis_w * cell) * .5f, cy0 = top + (well_h - vis_h * cell) * .5f;
    float seam = cell > 22 * u ? 2 * u : 1;
    ui_clip_push(ui, cx0, cy0, cw, ch);
    for (int y = fy; y < fy + vis_h && y < rows; y++) {
        for (int x = fx; x < fx + vis_w && x < cols; x++) {
            float px = cx0 + (x - fx) * cell, py = cy0 + (y - fy) * cell;
            ui_draw_rect_grad(ui, px, py, cell - seam, cell - seam,
                              tk_of(ui, (x + y) % 2 ? QL_SURFACE : QL_SURFACE_HI), tk_of(ui, QL_SURFACE));
            ui_draw_border(ui, px, py, cell - seam, cell - seam, 1, tk_of(ui, QL_LINE_SOFT));
        }
    }
    for (int y = 0; y < fy + vis_h && y < rows; y++) {
        for (int x = 0; x < fx + vis_w && x < cols; x++) {
            InventoryItem item = inventory_grid_item(inv, grid, x, y);
            const InventoryItemInfo *info = inventory_item_info(item);
            if (!info) continue;
            InventoryPosition anchor = {x, y, grid};
            bool rot = inventory_anchor_rotated(inv, anchor);
            InventorySize sz = inventory_footprint(info, rot);
            if (x + sz.width <= fx || y + sz.height <= fy) continue;
            float rx = cx0 + (x - fx) * cell, ry = cy0 + (y - fy) * cell;
            float rw = cell * sz.width - seam, rh = cell * sz.height - seam;
            bool sel = wh.selected && !wh.src_wh && wh.src_pos.slot == grid && wh.src_pos.x == x && wh.src_pos.y == y;
            ui_draw_rect_grad(ui, rx, ry, rw, rh, tk_of(ui, QL_SURFACE_HI), tk_of(ui, QL_SURFACE_LO));
            ui_draw_border(ui, rx, ry, rw, rh, sel ? 2 * u : 1, tk_of(ui, sel ? QL_PRIMARY_TEXT : QL_ACCENT_UI));
            float bar = game_inventory_durability_bar_raw(ui, info, inventory_anchor_wear(inv, anchor), rx, ry, rw, rh, u);
            game_inventory_art_rot(ui, item, rx + 1, ry + 1, rw - 2, rh - 2 - bar, false, rot);
            unsigned qty = inventory_quantity(inv, anchor);
            if (qty > 1 && cell >= 12 * u) {
                char count[16];
                snprintf(count, sizeof(count), "%u", qty);
                float qpx = fminf(11 * u, cell * .5f);
                float lw = ui_text_width_px(ui, UI_FACE_MONO, qpx, true, count) + 3 * u;
                ui_draw_rect(ui, rx + rw - lw, ry, lw, qpx * 1.35f, tk_of(ui, QL_SURFACE_LO));
                ui_draw_text_px_right(ui, UI_FACE_MONO, qpx, true, rx + rw - u, ry, count, ui->pal.text_main);
            }
        }
    }
    if (point_in((float)wh.start_x, (float)wh.start_y, cx0, cy0, cw, ch))
        *orig_pos = (InventoryPosition){fx + (int)((wh.start_x - cx0) / cell), fy + (int)((wh.start_y - cy0) / cell), grid};
    if (pointer_in(ui, cx0, cy0, cw, ch)) {
        int gx = fx + (int)((ui->mouse_x - cx0) / cell), gy = fy + (int)((ui->mouse_y - cy0) / cell);
        if (gx < cols && gy < rows) {
            *hit_pos = (InventoryPosition){gx, gy, grid};
            *hit_valid = true;
            InventoryPosition a = *hit_pos;
            const InventoryItemInfo *at = inventory_item_info(inventory_at(inv, &a));
            InventorySize sz = at ? inventory_footprint(at, inventory_anchor_rotated(inv, a)) : (InventorySize){1, 1};
            ui_draw_border(ui, cx0 + (a.x - fx) * cell, cy0 + (a.y - fy) * cell,
                           sz.width * cell - seam, sz.height * cell - seam, 1.5f * u, tk_of(ui, QL_PRIMARY_TEXT));
        }
    }
    ui_clip_pop(ui);
    int used = grid_used_cells(inv, grid, cols, rows);
    char usage[32];
    snprintf(usage, sizeof(usage), "%d / %d", used, cols * rows);
    float fy_text = bottom + 4 * u;
    ui_draw_text_px(ui, UI_FACE_MONO, 12 * u, true, ax, fy_text + u, usage, ui->pal.text_main);
    if (wh.show_pack) {
        if (game_inventory_action_btn(ui, ax + aw - 58 * u, fy_text, 58 * u, 19 * u,
                                      tr(wh.magnified ? "inv.grid.overview" : "inv.grid.zoom"), 10 * u, false, false)) {
            wh.magnified = !wh.magnified;wh.grid_page = 0;ui_pointer_consume(ui);
        }
        if (pages > 1) {
            char ptxt[24];
            snprintf(ptxt, sizeof(ptxt), "%d/%d", wh.grid_page + 1, pages);
            float pbx = ax + aw - 146 * u;
            if (game_inventory_action_btn(ui, pbx, fy_text, 21 * u, 19 * u, "‹", 11 * u, false, false)) {
                wh.grid_page = (wh.grid_page + pages - 1) % pages;ui_pointer_consume(ui);
            }
            ui_draw_text_px_center(ui, UI_FACE_MONO, 10 * u, false, pbx + 42 * u, fy_text + 2 * u, ptxt, ui->pal.text_main);
            if (game_inventory_action_btn(ui, pbx + 63 * u, fy_text, 21 * u, 19 * u, "›", 11 * u, false, false)) {
                wh.grid_page = (wh.grid_page + 1) % pages;ui_pointer_consume(ui);
            }
        }
    }
    ui_draw_rect(ui, ax, ay + ah - 2 * u, aw, 2 * u, tk_of(ui, QL_LINE));
    if (used) ui_draw_rect(ui, ax, ay + ah - 2 * u, aw * (float)used / (cols * rows), 2 * u, tk_of(ui, QL_PRIMARY_UI));
}

void flag_warehouse_draw(UiContext *ui) {
    MacroWorld *home = build_flag_home();
    QlcgCivEconomySnapshot snap;
    if (!home || !qlcg_civ_economy_snapshot(home, build.faction, &snap)) {game_build_close();return;}
    if ((wh.press_pending || wh.dragging) && press_moved(ui)) ui->mouse_clicked = false;
    bool leader = qlcg_civ_player_is_leader(home, build.faction);
    float sw = ui->win_w - ui->safe_edges[0] - ui->safe_edges[2];
    float sh = ui->win_h - ui->safe_edges[1] - ui->safe_edges[3];
    if (sw < 100 || sh < 100) return;
    bool narrow = sw < sh * .93f || sw < 560;
    float u = qlcg_clampf(narrow ? fminf(sw / 400, sh / 605) : fminf(sw / 1010, sh / 650), .48f, 1.7f);
    float w = fminf(sw - (narrow ? 14 : 32) * u, (narrow ? 550 : 1230) * u);
    float h = fminf(sh - (narrow ? 14 : 24) * u, (narrow ? 890 : 780) * u);
    float x = ui->safe_edges[0] + (sw - w) * .5f, y = ui->safe_edges[1] + (sh - h) * .5f;
    ui_draw_rect(ui, 0, 0, (float)ui->win_w, (float)ui->win_h, tk_of(ui, QL_SHADOW_LG));
    float pad = (narrow ? 12 : 20) * u, head = 58 * u, foot = 44 * u;
    ui_draw_rect_grad(ui, x, y, w, h, with_alpha(tk_of(ui, QL_BG), .94f), with_alpha(tk_of(ui, QL_BG_DEEP), .96f));
    game_inventory_fabric(ui, x, y, w, h, u);
    ui_draw_border(ui, x, y, w, h, 1, tk_of(ui, QL_LINE));
    ui_draw_rect(ui, x + pad, y + 15 * u, 5 * u, 24 * u, tk_of(ui, QL_PRIMARY_UI));

    float btn_h = 30 * u, btn_w = (narrow ? 54 : 66) * u;
    if (game_inventory_action_btn(ui, x + w - pad - btn_w, y + 12 * u, btn_w, btn_h, tr("inv.close"), 13 * u, false, false)) {
        ui_pointer_consume(ui);game_build_close();return;
    }
    float back_x = x + w - pad - btn_w * 2 - 6 * u;
    if (game_inventory_action_btn(ui, back_x, y + 12 * u, btn_w, btn_h, tr("doll.back"), 13 * u, false, false)) {
        ui_pointer_consume(ui);flag_warehouse_key(QL_KEY_ESCAPE);return;
    }
    char title[192], stock_line[160];
    const char *stores=tr(build.site_kind==BUILD_MAIN_FLAG?"camp.stores":"civ.stores");
    snprintf(title, sizeof(title), "%s · %s", stores, qlcg_faction_display_name(build.faction));
    float tx = x + pad + 14 * u, title_w = back_x - tx - 8 * u;
    ui_draw_text_ellipsis(ui, UI_FACE_BODY, (narrow ? 19 : 21) * u, true, tx, y + 6 * u, title_w, 0, title, ui->pal.text_main);
    snprintf(stock_line, sizeof(stock_line), tr("civ.stock"), snap.food, snap.energy, snap.materials);
    ui_draw_text_ellipsis(ui, UI_FACE_MONO, 11 * u, false, tx, y + 36 * u, title_w, 0, stock_line, ui->pal.text_sub);
    ui_draw_rect(ui, x + pad, y + head - 5 * u, w - 2 * pad, 1, tk_of(ui, QL_LINE));

    float body_x = x + pad, body_y = y + head + 6 * u, body_w = w - 2 * pad, body_h = h - head - foot - 12 * u;
    if (narrow) {
        float tw = (body_w - 5 * u) * .5f;
        bool drag_mv = wh.dragging && press_moved(ui);
        if (game_inventory_action_btn(ui, body_x, body_y, tw, 28 * u, tr("inv.pack.base"), 12 * u, !wh.right_page, false) ||
            (drag_mv && pointer_in(ui, body_x, body_y, tw, 28 * u))) wh.right_page = false;
        if (game_inventory_action_btn(ui, body_x + tw + 5 * u, body_y, tw, 28 * u, stores, 12 * u, wh.right_page, false) ||
            (drag_mv && pointer_in(ui, body_x + tw + 5 * u, body_y, tw, 28 * u))) wh.right_page = true;
        body_y += 36 * u;body_h -= 36 * u;
    }

    float gutter = 20 * u;
    float left_w = narrow ? body_w : (body_w - gutter) * .43f;
    float right_x = narrow ? body_x : body_x + left_w + gutter;
    float right_w = narrow ? body_w : body_w - left_w - gutter;
    InventoryPosition hit_inv = {-1, -1, INV_GRID_POCKET}, orig_inv = {-1, -1, INV_GRID_POCKET};
    bool inv_valid = false;
    if (!narrow || !wh.right_page) {
        draw_player_grid(ui, body_x, body_y, left_w, body_h, u, &hit_inv, &inv_valid, &orig_inv);
        if (!narrow) ui_draw_rect(ui, body_x + left_w + gutter * .5f, body_y, 1, body_h, tk_of(ui, QL_LINE));
    }

    int hit_wh = -1, orig_wh = -1;
    bool over_wh_well = false;
    size_t wh_total = 0;
    const QlcgWarehouseEntry *entries = qlcg_civ_warehouse_entries(home, build.faction, &wh_total);
    if (!narrow || wh.right_page) {
        static const char *const cat_keys[6] = {
            "civ.wh.all", "inv.category.packs", "inv.category.clothing",
            "inv.category.accessories", "inv.category.tools", "inv.category.materials"
        };
        float cat_gap = 4 * u, cw = (right_w - 5 * cat_gap) / 6.f, cat_h = 26 * u;
        for (int c = 0; c < 6; c++) {
            float cx = right_x + c * (cw + cat_gap);
            if (game_inventory_action_btn(ui, cx, body_y, cw, cat_h, tr(cat_keys[c]), 11 * u, wh.category == c, false)) {
                wh.category = c;ui_scroll_reset(ui, FLAG_WH_SCROLL);ui_pointer_consume(ui);
            }
        }
        float wy = body_y + cat_h + 7 * u, wh_h = fmaxf(40 * u, body_y + body_h - wy);
        over_wh_well = pointer_in(ui, right_x, wy, right_w, wh_h);
        ui_draw_rect_grad(ui, right_x, wy, right_w, wh_h, tk_of(ui, QL_BG_DEEP), tk_of(ui, QL_SURFACE_LO));
        ui_draw_border(ui, right_x, wy, right_w, wh_h, 1, tk_of(ui, QL_LINE));
        float pad_w = 8 * u, gap = 5 * u;
        int cols = qlcg_clampi((int)floorf((right_w - 2 * pad_w + gap) / (58 * u)), 3, 12);
        float cell = (right_w - 2 * pad_w - (cols - 1) * gap) / cols;
        float gx0 = right_x + pad_w, gy0 = wy + pad_w;
        float offset = ui_scroll_begin(ui, FLAG_WH_SCROLL, right_x, wy, right_w, wh_h);
        int shown = 0;
        for (size_t i = 0; i < wh_total; i++) {
            const QlcgWarehouseEntry *e = &entries[i];
            if (!entry_matches_cat(e, wh.category)) continue;
            int col = shown % cols, row = shown / cols;
            float rx = gx0 + col * (cell + gap), ry = gy0 + row * (cell + gap) - offset;
            shown++;
            if (ry + cell <= wy || ry >= wy + wh_h) continue;
            bool in_cell = over_wh_well && pointer_in(ui, rx, ry, cell, cell);
            if (in_cell) hit_wh = (int)i;
            if (point_in((float)wh.start_x, (float)wh.start_y, right_x, wy, right_w, wh_h) &&
                point_in((float)wh.start_x, (float)wh.start_y, rx, ry, cell, cell)) orig_wh = (int)i;
            bool can_take = leader || e->player_count > 0;
            bool sel = wh.selected && wh.src_wh && wh.src_wear == e->wear && !strcmp(wh.src_id, e->id);
            uint32_t bg_hi = can_take ? tk_of(ui, QL_SURFACE_HI) : tk_of(ui, QL_SURFACE);
            uint32_t edge = tk_of(ui, sel ? QL_PRIMARY_TEXT : in_cell && can_take ? QL_ACCENT_UI : can_take ? QL_LINE : QL_LINE_SOFT);
            ui_draw_rect_grad(ui, rx, ry, cell, cell, bg_hi, tk_of(ui, QL_SURFACE_LO));
            ui_draw_border(ui, rx, ry, cell, cell, sel ? 2 * u : 1, edge);
            InventoryItem item = inventory_item_find(e->id);
            const InventoryItemInfo *info = inventory_item_info(item);
            float bar = info ? game_inventory_durability_bar_raw(ui, info, e->wear, rx, ry, cell, cell, u) : 0;
            if (item) game_inventory_art_rot(ui, item, rx + 3 * u, ry + 3 * u, cell - 6 * u, cell - 6 * u - bar, !can_take, false);
            else ui_draw_text_ellipsis(ui, UI_FACE_MONO, 10 * u, false, rx + 2 * u, ry + cell * .35f, cell - 4 * u, 1, e->id, ui->pal.text_sub);
            char qbuf[24];
            if (!leader && e->player_count > 0 && e->player_count < e->count) {
                char a[10], b[10];format_qty(a, sizeof(a), e->player_count);format_qty(b, sizeof(b), e->count);
                snprintf(qbuf, sizeof(qbuf), "%s/%s", a, b);
            } else format_qty(qbuf, sizeof(qbuf), e->count);
            float lw = ui_text_width_px(ui, UI_FACE_MONO, 10 * u, true, qbuf) + 4 * u;
            ui_draw_rect(ui, rx + cell - lw, ry, lw, 14 * u, tk_of(ui, QL_SURFACE_LO));
            ui_draw_text_px_right(ui, UI_FACE_MONO, 10 * u, true, rx + cell - 2 * u, ry, qbuf, can_take ? ui->pal.text_main : ui->pal.text_sub);
        }
        int rows = shown ? (shown + cols - 1) / cols : 0;
        float used_h = pad_w * 2 + (rows ? rows * (cell + gap) - gap : 0);
        if (wh.category == WH_FILTER_ALL) {
            size_t sc = 0;
            const QlcgCivStockEntry *stock = qlcg_civ_stock(home, build.faction, &sc);
            for (size_t i = 0; i < sc; i++) {
                if (stock[i].kind == CIV_RARE_ITEM && (!strcmp(stock[i].id, "ore.copper") || !strcmp(stock[i].id, "ore.iron"))) continue;
                float sy = wy + used_h - offset;
                if (sy + 22 * u > wy && sy < wy + wh_h) {
                    char line[128];
                    snprintf(line, sizeof(line), "%s · %s × %d", tr(stock[i].kind == CIV_CURRENCY ? "civ.currency" : "civ.rare"),
                             wh_stock_display_name(stock[i].id), stock[i].amount);
                    ui_draw_text_ellipsis(ui, UI_FACE_BODY, 11 * u, false, gx0, sy, right_w - 2 * pad_w, 0, line, ui->pal.text_main);
                }
                used_h += 24 * u;
            }
        }
        wh.filtered_count = shown;
        ui_scroll_end(ui, FLAG_WH_SCROLL, used_h);
    }

    float fy = y + h - foot;
    ui_draw_rect(ui, x + pad, fy, w - 2 * pad, 1, tk_of(ui, QL_LINE));
    sync_wh_selection(home);
    float btn_end = x + w - pad;
    float bw = (narrow ? 72 : 84) * u, bh = 27 * u, by = fy + 8 * u;
    if (wh.selected && !wh.dragging) {
        if (!wh.src_wh) {
            if (game_inventory_action_btn(ui, btn_end - bw, by, bw, bh, tr("civ.wh.putAll"), 12 * u, false, false)) {
                do_deposit(home, wh.src_pos, 0);ui_pointer_consume(ui);
            }
            btn_end -= bw + 6 * u;
            if (wh.selected && game_inventory_action_btn(ui, btn_end - bw, by, bw, bh, tr("civ.wh.put"), 12 * u, true, false)) {
                do_deposit(home, wh.src_pos, 1);ui_pointer_consume(ui);
            }
            btn_end -= bw + 8 * u;
        } else {
            int idx = find_wh_index(entries, wh_total, wh.src_id, wh.src_wear);
            if (idx >= 0) {
                const QlcgWarehouseEntry *sel_e = &entries[idx];
                const InventoryItemInfo *sinfo = inventory_item_info(inventory_item_find(sel_e->id));
                bool can_conv = leader && !sel_e->wear && sinfo && !sinfo->stock_id && (sinfo->materials || sinfo->food || sinfo->energy);
                bool can_take = leader || sel_e->player_count > 0;
                uint32_t batch = qlcg_platform_key_down(QL_KEY_SHIFT) ? sel_e->count : 1u;
                if (can_conv) {
                    if (game_inventory_action_btn(ui, btn_end - bw, by, bw, bh, tr("civ.wh.convert"), 12 * u, false, false)) {
                        do_convert(home, sel_e->id, sel_e->wear, batch);ui_pointer_consume(ui);
                    }
                    btn_end -= bw + 6 * u;
                }
                if (can_take) {
                    if (game_inventory_action_btn(ui, btn_end - bw, by, bw, bh, tr("civ.wh.take"), 12 * u, true, false)) {
                        do_withdraw(home, sel_e->id, sel_e->wear, batch);ui_pointer_consume(ui);
                    }
                } else {
                    ui_draw_rect(ui, btn_end - bw, by, bw, bh, tk_of(ui, QL_SURFACE_LO));
                    ui_draw_border(ui, btn_end - bw, by, bw, bh, 1, tk_of(ui, QL_LINE_SOFT));
                    ui_draw_text_px_center(ui, UI_FACE_BODY, 12 * u, false, btn_end - bw * .5f, by + 4 * u, tr("civ.wh.take"), ui->pal.text_muted);
                }
                btn_end -= bw + 8 * u;
            }
        }
    }

    /* 网格与仓库点按及拖放交互 */
    bool pressed = wh.press_pending;
    wh.press_pending = false;
    if (!ui_pointer_blocked(ui)) {
        if (ui->right_clicked) {
            wh.selected = wh.dragging = false;wh.error = 0;
        }
        if (pressed && orig_inv.slot < 0 && inventory_at(&build.world->inventory, &orig_inv)) {
            wh.regrab = wh.selected && !wh.src_wh && wh.src_pos.slot == orig_inv.slot && wh.src_pos.x == orig_inv.x && wh.src_pos.y == orig_inv.y;
            wh.src_wh = false;wh.src_pos = orig_inv;wh.selected = wh.dragging = true;wh.error = 0;
        } else if (pressed && orig_wh >= 0 && (size_t)orig_wh < wh_total) {
            const QlcgWarehouseEntry *e = &entries[orig_wh];
            wh.selected = true;wh.src_wh = true;
            snprintf(wh.src_id, sizeof(wh.src_id), "%s", e->id);wh.src_wear = e->wear;wh.error = 0;
            if (leader || e->player_count > 0) wh.dragging = true;
        }
        if (wh.dragging && !ui->mouse_down) {
            bool moved = press_moved(ui);
            wh.dragging = false;
            if (moved || wh.regrab) {
                if (!wh.src_wh && over_wh_well) do_deposit(home, wh.src_pos, 0);
                else if (!wh.src_wh && inv_valid) inventory_move(&build.world->inventory, wh.src_pos, hit_inv);
                else if (wh.src_wh && inv_valid) do_withdraw(home, wh.src_id, wh.src_wear, 1);
            }
        } else if (ui->mouse_clicked && !wh.dragging) {
            if (inv_valid && inventory_at(&build.world->inventory, &hit_inv)) {
                wh.selected = true;wh.src_wh = false;wh.src_pos = hit_inv;wh.error = 0;
            } else if (hit_wh >= 0 && (size_t)hit_wh < wh_total) {
                const QlcgWarehouseEntry *e = &entries[hit_wh];
                wh.selected = true;wh.src_wh = true;
                snprintf(wh.src_id, sizeof(wh.src_id), "%s", e->id);wh.src_wear = e->wear;wh.error = 0;
            }
        }
    }

    const char *footer = "";
    char detail[192] = "";
    if (wh.error == 2) footer = tr("inv.storage.full");
    else if (wh.error == 3) footer = tr("civ.submit.full");
    else if (wh.selected && !wh.src_wh) {
        InventoryItem it = inventory_at(&build.world->inventory, &wh.src_pos);
        const InventoryItemInfo *info = inventory_item_info(it);
        if (info) {
            snprintf(detail, sizeof(detail), "%s ×%u", tr(info->name_key), inventory_quantity(&build.world->inventory, wh.src_pos));
            footer = detail;
        }
    } else if (wh.selected && wh.src_wh) {
        int idx = find_wh_index(entries, wh_total, wh.src_id, wh.src_wear);
        if (idx >= 0) {
            const QlcgWarehouseEntry *e = &entries[idx];
            const InventoryItemInfo *info = inventory_item_info(inventory_item_find(e->id));
            const char *name = info ? tr(info->name_key) : e->id;
            if (info && !e->wear && (info->materials || info->food || info->energy)) {
                const char *rk = info->food ? "civ.food" : info->energy ? "civ.energy" : "civ.materials";
                int rv = info->food ? info->food : info->energy ? info->energy : info->materials;
                snprintf(detail, sizeof(detail), "%s ×%u · %s +%d", name, e->count, tr(rk), rv);
            } else snprintf(detail, sizeof(detail), "%s ×%u", name, e->count);
            footer = detail;
        }
    }
    ui_draw_text_ellipsis(ui, UI_FACE_BODY, 12 * u, false, x + pad, fy + 11 * u,
                          fmaxf(20 * u, btn_end - x - pad), 0, footer, wh.error ? tk_of(ui, QL_PRIMARY_TEXT) : ui->pal.text_sub);

    if (wh.dragging && press_moved(ui)) {
        InventoryItem drag_item = wh.src_wh ? inventory_item_find(wh.src_id) : inventory_at(&build.world->inventory, &wh.src_pos);
        if (drag_item) {
            float sz = 42 * u;
            ui_draw_rect(ui, ui->mouse_x + 8 * u, ui->mouse_y + 8 * u, sz, sz, tk_of(ui, QL_SURFACE));
            ui_draw_border(ui, ui->mouse_x + 8 * u, ui->mouse_y + 8 * u, sz, sz, 1, tk_of(ui, QL_PRIMARY_TEXT));
            game_inventory_art_rot(ui, drag_item, ui->mouse_x + 9 * u, ui->mouse_y + 9 * u, sz - 2, sz - 2, false, false);
        }
    }
    if (!ui->mouse_down) wh.pointer_owned = false;
}

static bool find_pending_deficit(MacroWorld **out_w, TerritoryFaction **out_f, QlcgCivDeficitPrompt *out_p) {
    MacroWorld *root = g_app.world;
    if (!root || g_app.screen != SCREEN_IN_GAME || !root->active_host.id ||
        !root->active_host.camp_uid[0]) return false;
    QlcgDollRef host = root->active_host;
    MacroWorld *w = qlcg_infinite_find(root, host.plane_x, host.plane_z);
    if (!w) return false;
    int i = (int)host.faction_hint - 1;
    if (i < 0 || i >= w->faction_count || strcmp(w->factions[i].uid, host.camp_uid)) {
        for (i = 0; i < w->faction_count && strcmp(w->factions[i].uid, host.camp_uid); i++) {}
        if (i == w->faction_count) return false;
    }
    TerritoryFaction *f = &w->factions[i];
    if (!qlcg_civ_player_is_leader(w, f) || !qlcg_civ_deficit_pending(w, f, out_p)) return false;
    if (out_w) *out_w = w;
    if (out_f) *out_f = f;
    return true;
}

bool game_civ_deficit_open(void) {
    return !game_build_open() && !g_app.esc_paused && !g_app.settings_in_drawer &&
        !game_inventory_modal() && !game_doll_panel_open() && !g_app.chat_open &&
        find_pending_deficit(NULL, NULL, NULL);
}

bool game_civ_deficit_key(unsigned key, bool repeat) {
    MacroWorld *w = NULL;TerritoryFaction *f = NULL;
    if (!game_civ_deficit_open() || !find_pending_deficit(&w, &f, NULL)) return false;
    if (!repeat && key == QL_KEY_RETURN) {qlcg_civ_confirm_deficit(w, f, true);return true;}
    if (!repeat && key == QL_KEY_ESCAPE) {qlcg_civ_confirm_deficit(w, f, false);return true;}
    return false;
}

void game_civ_deficit_draw(UiContext *ui) {
    MacroWorld *w = NULL;TerritoryFaction *f = NULL;QlcgCivDeficitPrompt p = {0};
    if (!find_pending_deficit(&w, &f, &p)) return;
    char body[192] = "";
    if (p.kind == CIV_DEFICIT_RATION) snprintf(body, sizeof(body), tr("civ.wh.deficitFood"), p.need_food);
    else if (p.kind == CIV_DEFICIT_EXPAND) snprintf(body, sizeof(body), tr("civ.wh.deficitExpand"), p.need_food, p.need_materials);
    else if (p.kind == CIV_DEFICIT_UPGRADE) snprintf(body, sizeof(body), tr("civ.wh.deficitUpgrade"), p.need_food, p.need_materials);
    float left = ui->safe_edges[0], top = ui->safe_edges[1];
    float width = ui->win_w - left - ui->safe_edges[2], height = ui->win_h - top - ui->safe_edges[3];
    float row = fminf(40 * ui->met.size, fminf(width * .12f, height / 6.f));
    float pad = row * .45f, gap = row * .13f, cw = fminf(420 * ui->met.size, width * .92f), inner = cw - 2 * pad;
    float ch = 4 * row + 2 * pad;
    float cx = left + (width - cw) * .5f, cy = top + (height - ch) * .5f;
    ui_draw_rect(ui, 0, 0, (float)ui->win_w, (float)ui->win_h, ui_rgba(0, 0, 0, 115));
    ui_draw_rect(ui, cx, cy, cw, ch, ui->pal.bg_card);
    ui_draw_border(ui, cx, cy, cw, ch, 1, ui->pal.border_gold);
    cx += pad;cy += pad;
    ui_draw_text_ellipsis(ui, UI_FACE_BODY, row * .52f, true, cx, cy, inner, 0, tr("civ.wh.deficitTitle"), ui->pal.text_main);
    cy += row;
    ui_draw_text_wrapped(ui, UI_FACE_BODY, row * .38f, false, cx, cy, inner, row * .54f, body, ui->pal.text_main);
    cy += row;
    if (ui_button(ui, cx, cy, inner, row - gap, tr("build.confirm"), true, false)) {
        ui_pointer_consume(ui);qlcg_civ_confirm_deficit(w, f, true);return;
    }
    cy += row;
    if (ui_button(ui, cx, cy, inner, row - gap, tr("inv.cancel"), false, false)) {
        ui_pointer_consume(ui);qlcg_civ_confirm_deficit(w, f, false);
    }
}
