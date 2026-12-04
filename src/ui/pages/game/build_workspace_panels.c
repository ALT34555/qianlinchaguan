#include "build_workspace.h"
#include "ui/ui_sprite.h"
#include "systems/dolls/doll_life.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const build_zone_names[]={"未定用途","住宅","农业","商业","工坊","公共用地"};

static float build_scale(const UiContext *ui) {
    float viewport = qlcg_clampf(fminf(ui->win_w / 1280.f, ui->win_h / 720.f), .85f, 2.f);
    float touch = ui->pointer_touch ? .72f * ui->device_density : 0;
    return .5f * fmaxf(viewport, touch);
}

float build_workspace_font(UiContext *ui, float size, float height) {
    return fminf(size * ui->met.scale * build_scale(ui), height * .72f);
}

void build_workspace_text(UiContext *ui, UiRect box, float size, bool bold, int align, const char *text, uint32_t ink) {
    if (!text || box.w <= 0 || box.h <= 0) return;
    float px = build_workspace_font(ui, size, box.h);
    ui_draw_text_ellipsis(ui, UI_FACE_BODY, px, bold, box.x, box.y + (box.h - ui_line_height(UI_FACE_BODY, px)) * .5f,
                          box.w, align, qlcg_i18n_content_text(text), ink);
}

void build_workspace_panel(UiContext *ui, UiRect box, QlToken fill, bool accent_top) {
    if (fill == QL_SURFACE_GLASS) ui_draw_rect_glass(ui, box.x, box.y, box.w, box.h, tk_of(ui, fill));
    else ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, fill));
    ui_draw_border(ui, box.x, box.y, box.w, box.h, 1, tk_of(ui, QL_LINE));
    if (accent_top && box.h > 4) ui_draw_rect(ui, box.x, box.y, box.w, 2.5f, tk_of(ui, QL_PRIMARY_UI));
}

bool build_workspace_button(UiContext *ui, UiRect box, const char *label, BuildIcon icon, bool active, bool primary) {
    bool hover = build_hit(ui, box);
    bool on = active || primary;
    uint32_t ink = tk_of(ui, on ? QL_ON_PRIMARY : QL_INK);
    QlToken fill = primary ? QL_ACCENT_UI : active ? QL_PRIMARY_UI : QL_SURFACE_HI;
    ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, fill));
    if (hover) ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, on ? QL_ACCENT_SOFT : QL_PRIMARY_SOFT));
    ui_draw_border(ui, box.x, box.y, box.w, box.h, active ? 1.5f : 1.f,
                   tk_of(ui, primary ? QL_ACCENT_UI : active ? QL_PRIMARY_UI : hover ? QL_LINE_PRIMARY : QL_LINE));
    float pad = box.h * .16f;
    UiRect text = { box.x + pad, box.y + box.h * .08f, box.w - 2 * pad, box.h * .84f };
    if (icon != BI_NONE) {
        float size = fminf(box.h * .48f, box.w * .60f), gap = 4 * size / 14;
        float px = build_workspace_font(ui, 12.5f, text.h);
        float label_w = label ? (float)ui_text_width_px(ui, UI_FACE_BODY, px, on, qlcg_i18n_content_text(label)) : 0;
        float room = text.w - size - gap;
        bool with_label = label && label[0] && room >= fminf(label_w, px * 1.6f);
        float span = with_label ? size + gap + fminf(room, label_w) : size;
        float x = box.x + (box.w - span) * .5f;
        build_icon(ui, icon, x, box.y + (box.h - size) * .5f, size, ink);
        if (with_label) build_workspace_text(ui, (UiRect){ x + size + gap, text.y, span - size - gap, text.h }, 12.5f, on, 1, label, ink);
    } else {
        build_workspace_text(ui, text, 12.5f, on, 1, label, ink);
    }
    if (!hover || !ui->mouse_clicked) return false;
    ui_pointer_consume(ui);
    return true;
}

static bool build_workspace_sub_tab(UiContext *ui, UiRect box, const char *label, bool active) {
    bool hover = build_hit(ui, box);
    uint32_t ink = tk_of(ui, active ? QL_ON_PRIMARY : QL_INK_2);
    QlToken fill = active ? QL_ACCENT_UI : QL_SURFACE;
    ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, fill));
    if (hover && !active) ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, QL_ACCENT_SOFT));
    ui_draw_border(ui, box.x, box.y, box.w, box.h, active ? 1.2f : 1.f,
                   tk_of(ui, active ? QL_ACCENT_UI : hover ? QL_LINE_PRIMARY : QL_LINE_SOFT));
    float pad = box.h * .14f;
    build_workspace_text(ui, (UiRect){ box.x + pad, box.y + box.h * .08f, box.w - 2 * pad, box.h * .84f },
                11.5f, active, 1, label, ink);
    if (!hover || !ui->mouse_clicked) return false;
    ui_pointer_consume(ui);
    return true;
}

void build_workspace_draw_rail_item(UiContext *ui, UiRect r, const BuildRailItem *item, bool hover, float u) {
    bool on = item->active;
    uint32_t ink = tk_of(ui, on ? QL_ON_PRIMARY : QL_INK);
    if (on || hover) ui_draw_rect(ui, r.x, r.y, r.w, r.h, tk_of(ui, on ? QL_PRIMARY_UI : QL_PRIMARY_SOFT));
    ui_draw_rect(ui, r.x, r.y + r.h - 1, r.w, 1, tk_of(ui, QL_LINE_SOFT));
    float size = fminf(r.h * .38f, 20 * u);
    float x = r.x + (r.w - size) * .5f, y = r.y + r.h * .12f;
    if (item->sprite) ui_sprite_icon4(ui, ui_sprite_by_name(item->sprite), x, y, size, ink, ink, ink);
    else build_icon(ui, item->icon, x, y, size, ink);
    build_workspace_text(ui, (UiRect){ r.x + 2 * u, r.y + r.h * .52f, r.w - 4 * u, r.h * .42f }, 10.5f, on, 1, item->label, ink);
    if (item->key && r.h >= 28 * u) {
        build_workspace_text(ui, (UiRect){ r.x + 2 * u, r.y + u, r.w - 4 * u, 12 * u }, 9, true, 2, item->key,
                    tk_of(ui, on ? QL_ON_PRIMARY : QL_INK_2));
    }
}

static UiRect build_slot(UiRect row, int index, int count, float gap) {
    float step = (row.w + gap) / count;
    return (UiRect){ row.x + index * step, row.y, step - gap, row.h };
}

static int build_edit_tools(BuildRailItem items[]);

BuildHud build_hud_layout(UiContext *ui) {
    BuildHud hud = {0};
    float x = ui->safe_edges[0], y = ui->safe_edges[1];
    float w = ui->win_w - x - ui->safe_edges[2], h = ui->win_h - y - ui->safe_edges[3];
    if (w <= 0 || h <= 0) return hud;
    float u = fminf(ui->met.size * build_scale(ui), fminf(w / 660.f, h / 660.f));
    hud.safe = (UiRect){ x, y, w, h };
    hud.unit = u;
    hud.top = (UiRect){ x, y, w, 46 * u };
    float bottom = y + h;

    if (!build.compact) {
        float dock_h = fminf(242 * u, h * .34f);
        hud.dock = (UiRect){ x, bottom - dock_h, w, dock_h };
        float insp_w = fminf(264 * u, w * .24f);
        hud.inspector = (UiRect){ hud.dock.x + 8 * u, hud.dock.y + 7 * u, insp_w, hud.dock.h - 14 * u };
        bottom = hud.dock.y;
    }

    float work_top = hud.top.y + hud.top.h + 8 * u;
    float work_bottom = bottom - 8 * u;

    UiRect column = { x + 8 * u, work_top, 58 * u, fmaxf(0, work_bottom - work_top - 34 * u) };
    hud.edit_count = build_edit_tools(hud.edit_tools);
    float row = build_nav_layout(&hud, column);
    hud.left = (UiRect){ column.x + column.w + 5 * u, work_top, column.w, hud.edit_count * row };

    float right_w = (!build.mode && !build.plan_map && !workspace.radar_collapsed) ? fminf(204 * u, w * .20f) : 214 * u;
    bool room_tools = build.mode == BUILD_HOUSE || build.mode == BUILD_BUY;
    float right_h = (140 + (room_tools ? 26 : 0) - (workspace.room_mode == BUILD_ROOM_EDIT ? 52 : 0)) * u;
    if (build.mode == BUILD_MACRO) {
        if (build.plan_map) right_h = 62 * u;
        else if (workspace.radar_collapsed) right_h = 60 * u;
        else {
            float side = fminf(right_w - 16 * u, 152 * u);
            right_h = 64 * u + side + 34 * u;
            hud.radar = (UiRect){ x + w - 10 * u - right_w + (right_w - side) * .5f, work_top + 62 * u, side, side };
        }
    }
    hud.right = (UiRect){ x + w - 10 * u - right_w, work_top, right_w, right_h };
    float map_x=hud.left.x+hud.left.w+8*u,map_y=hud.top.y+hud.top.h+4*u;
    hud.map=(UiRect){map_x,map_y,hud.right.x-map_x-8*u,bottom-map_y-6*u};

    float banner_x = hud.left.x + hud.left.w + 12 * u;
    float banner_r = hud.right.x - 12 * u;
    float banner_w = fminf(600 * u, fmaxf(200 * u, banner_r - banner_x));
    hud.status = (UiRect){ banner_x + (banner_r - banner_x - banner_w) * .5f, work_top, banner_w, 28 * u };

    float tog_w = 98 * u, tog_h = 26 * u;
    hud.toggle = (UiRect){ x + 10 * u, bottom - tog_h - (build.compact ? 10 * u : 6 * u), tog_w, tog_h };
    return hud;
}

typedef struct {
    int id;
    const char *label;
    BuildIcon icon;
} BuildTabDef;

static void build_draw_thumbnail(UiContext *ui, BuildCard card, UiRect box, float u) {
    ui_draw_rect(ui, box.x, box.y, box.w, box.h, tk_of(ui, QL_BG));
    ui_draw_border(ui, box.x, box.y, box.w, box.h, 1, tk_of(ui, QL_LINE_SOFT));
    if (card.kind == CAT_ZONE) {
        ui_draw_rect(ui, box.x + box.w * .14f, box.y + box.h * .16f, box.w * .72f, box.h * .68f, build_purpose_color(card.value, 235));
        return;
    }
    if (card.kind == CAT_ROAD) {
        static const unsigned char color[][3] = {
            {131,91,67},{198,151,70},{136,151,158},{203,178,126},
            {140,93,68},{139,139,133},{112,133,150},{178,154,117}
        };
        const unsigned char *c = color[card.value & 7];
        ui_draw_line(ui, box.x + box.w * .14f, box.y + box.h * .76f, box.x + box.w * .85f, box.y + box.h * .24f,
                     box.h * (card.value < 4 ? .16f : .26f), ui_rgba(c[0], c[1], c[2], 255));
        return;
    }
    int val = card.kind == CAT_MODEL ? (build_card_selected(card) ? build.model : (card.model ? card.model : card.value)) : card.value;
    if (card.name) build_thumbnail(ui, (UiRect){ box.x + 2 * u, box.y + 2 * u, box.w - 4 * u, box.h - 4 * u },
                                   card.kind, val, card.land, card.parcel);
}

static void build_draw_top_bar(UiContext *ui,const BuildHud *hud,float u) {
    UiRect r=hud->top;
    build_workspace_panel(ui,r,QL_SURFACE_GLASS,false);
    float pad=8*u,gap=4*u,bh=r.h-10*u,by=r.y+5*u;
    float left=r.x+pad;
    if (build_workspace_button(ui,(UiRect){left,by,52*u,bh},tr("doll.back"),BI_BACK,false,false))
        game_build_key(QL_KEY_ESCAPE,false);
    left+=52*u+gap;
    char materials[48];
    snprintf(materials,sizeof(materials),"建材 %d",qlcg_civ_materials(build_material_owner(),build.faction));
    UiRect stock={left,by,73*u,bh};
    build_workspace_panel(ui,stock,QL_SURFACE_HI,false);
    build_workspace_text(ui,stock,11.5f,true,1,materials,tk_of(ui,QL_INK));
    left+=stock.w+2*gap;

    float right=r.x+r.w-pad;
    right-=63*u;
    if (build_workspace_button(ui,(UiRect){right,by,63*u,bh},tr("inv.cancel"),BI_CLOSE,false,false))
        build_dialog_open(BUILD_DIALOG_CANCEL);
    right-=82*u+gap;
    if (build_workspace_button(ui,(UiRect){right,by,82*u,bh},
                      tr(build.mode?"game.pause.save":"build.confirm"),BI_CHECK,false,true))
        build_dialog_open(BUILD_DIALOG_CONFIRM);
    right-=52*u+gap;
    if (build_workspace_button(ui,(UiRect){right,by,52*u,bh},tr("build.redo"),BI_REDO,false,false)) build_workspace_history(true);
    right-=52*u+gap;
    if (build_workspace_button(ui,(UiRect){right,by,52*u,bh},tr("build.undo"),BI_UNDO,false,false)) build_workspace_history(false);

    right-=2*gap;
    float tab_w=fminf(416*u,right-left);
    UiRect strip={left+(right-left-tab_w)*.5f,by,tab_w,bh};
    static const char *const labels[]={"1 · 领地规划","2 · 房屋框架","3 · 室内家具"};
    static const BuildIcon icons[]={BI_BLOCK,BI_HOUSE,BI_CHAIR};
    for (int i=0;i<BUILD_STAGE_COUNT;i++) {
        UiRect tab=build_slot(strip,i,BUILD_STAGE_COUNT,gap);
        bool on=(int)workspace.stage==i;
        if (build_workspace_button(ui,tab,labels[i],icons[i],on,false) && !on) build_workspace_switch_stage((BuildStage)i);
        if (on) ui_draw_rect(ui,tab.x,tab.y+tab.h-3*u,tab.w,3*u,tk_of(ui,QL_ACCENT_UI));
    }
}

static int build_edit_tools(BuildRailItem items[]) {
    int n = 0;

    if (build.mode == BUILD_MACRO) {
        if (build.plan == PLAN_TERRITORY) {
            items[n++] = (BuildRailItem){ BI_BLOCK, "扩张", NULL, build.action == B_EXPAND, 101 };
            items[n++] = (BuildRailItem){ BI_REMOVE, "收回", NULL, build.action == B_RELEASE, 102 };
            items[n++] = (BuildRailItem){ BI_ACTION, "迁中心", NULL, build.action == B_FLAG, 103 };
            if (build.action != B_FLAG) {
                items[n++] = (BuildRailItem){ BI_HAND, "点选", NULL, build.plan_tool == PLAN_POINT, 104 };
                items[n++] = (BuildRailItem){ BI_GRID, "框选", NULL, build.plan_tool == PLAN_BOX, 105 };
                items[n++] = (BuildRailItem){ BI_BRUSH, "涂抹", NULL, build.plan_tool == PLAN_BRUSH, 106 };
            }
        } else if (build.plan == PLAN_ZONE) {
            items[n++] = (BuildRailItem){ BI_HAND, "点选", NULL, build.plan_tool == PLAN_POINT, 104 };
            items[n++] = (BuildRailItem){ BI_GRID, "框选", NULL, build.plan_tool == PLAN_BOX, 105 };
            items[n++] = (BuildRailItem){ BI_BRUSH, "涂抹", NULL, build.plan_tool == PLAN_BRUSH, 106 };
        } else if (build.plan == PLAN_PARCEL) {
            items[n++] = (BuildRailItem){ BI_HAND, "选/拖", "V", build.action == B_SELECT, 110 };
            if (build_parcel_selected() && build.parcel.type == LOT_CUSTOM)
                items[n++] = (BuildRailItem){ BI_GRID, "改尺寸", NULL, build.action == B_RESIZE, 111 };
            if (build.action == B_PLACE && build.lot_type == LOT_PRESET)
                items[n++] = (BuildRailItem){ BI_ROTATE, "旋转", "R", false, 202 };
        } else if (build.plan == PLAN_ROAD) {
            items[n++] = (BuildRailItem){ BI_BRUSH, "铺路", NULL, build.action == B_ROAD && build.road_tool == ROAD_DRAW, 120 };
            items[n++] = (BuildRailItem){ BI_HAND, "改线", "V", build.action == B_ROAD && build.road_tool == ROAD_GRAB, 121 };
            items[n++] = (BuildRailItem){ BI_REMOVE, "拆路", "X", build.action == B_ROAD && build.road_tool == ROAD_DELETE, 122 };
            if (build.road_points >= 2)
                items[n++] = (BuildRailItem){ BI_CHECK, "成路", NULL, false, 123 };
        }
        items[n++] = (BuildRailItem){ BI_TOP, build.plan_map ? "3D视图" : "2D全域", "M", build.plan_map, 130 };
    } else {
        bool terrain = build.mode == BUILD_TERRAIN;
        items[n++] = (BuildRailItem){ BI_BLOCK, "放置", NULL, build.action == B_PLACE, 200 };
        items[n++] = (BuildRailItem){ terrain ? BI_TRANSPLANT : BI_HAND, terrain ? "移栽" : "移动", "V", build.action == B_MOVE, 201 };
        if (!terrain) items[n++] = (BuildRailItem){ BI_ROTATE, "旋转", "R", false, 202 };
        items[n++] = (BuildRailItem){ BI_COPY, "吸管", "K", build.action == B_COPY, 203 };
        if (!terrain) items[n++] = (BuildRailItem){ BI_ACTION, "材质", "T", build_surface_tool(), 204 };
        items[n++] = (BuildRailItem){ terrain ? BI_UPROOT : BI_REMOVE, terrain ? "拔除" : "拆除", "X", build.action == B_REMOVE, 205 };
    }

    return n;
}

static void build_draw_left_rail(UiContext *ui, const BuildHud *hud, float u) {
    const BuildRailItem *items = hud->edit_tools;
    int n = hud->edit_count;
    UiRect panel = hud->left;
    float row = panel.h / n;
    build_workspace_panel(ui, panel, QL_SURFACE_GLASS, true);
    for (int i = 0; i < n; i++) {
        UiRect r = { panel.x, panel.y + i * row, panel.w, row };
        bool hover = build_hit(ui, r);
        build_workspace_draw_rail_item(ui, r, &items[i], hover, u);
        if (!hover || !ui->mouse_clicked) continue;
        ui_pointer_consume(ui);
        int cmd = items[i].cmd;
        if (cmd == 101) { build_set_action(B_EXPAND); }
        else if (cmd == 102) { build_set_action(B_RELEASE); }
        else if (cmd == 103 && build_flags_leader()) { build_set_action(B_FLAG); }
        else if (cmd >= 104 && cmd <= 106) { build_plan_cancel(); build.plan_tool = cmd - 104; if (build.action == B_FLAG) build_set_action(B_EXPAND); }
        else if (cmd == 110) { build_grab_parcel(); }
        else if (cmd == 111) {
            if (build_parcel_selected() && build.parcel.type == LOT_CUSTOM) {
                build.width = build.parcel.width;
                build.depth = build.parcel.depth;
                build_set_action(B_RESIZE);
            }
        }
        else if (cmd >= 120 && cmd <= 122 && build_flags_leader()) {
            if (build.action!=B_ROAD) build_set_action(B_ROAD);
            build_road_set_tool(cmd-120);
        }
        else if (cmd == 123) { build_road_finish(); }
        else if (cmd == 130) build_workspace_toggle_map();
        else if (cmd == 200) build_set_action(B_PLACE);
        else if (cmd == 201) build_set_action(build.action == B_MOVE ? B_PLACE : B_MOVE);
        else if (cmd == 202) build_rotate();
        else if (cmd == 203) build_set_action(build.action == B_COPY ? B_PLACE : B_COPY);
        else if (cmd == 204) build_surface_tool_set();
        else if (cmd == 205) build_set_action(build.action == B_REMOVE ? B_PLACE : B_REMOVE);
    }
}

static void build_draw_dim_row(UiContext *ui, UiRect r, float u, const char *label, int *val, int id) {
    float btn_w = 24 * u, lbl_w = 48 * u;
    build_workspace_text(ui, (UiRect){ r.x, r.y, lbl_w, r.h }, 11, true, 0, label, tk_of(ui, QL_INK));
    if (build_workspace_button(ui, (UiRect){ r.x + lbl_w, r.y, btn_w, r.h }, "−", BI_NONE, false, false))
        *val = qlcg_clampi(*val - 1, QLCG_PARCEL_MIN, QLCG_PARCEL_MAX);
    float fv = (float)*val;
    if (build_slider(ui, (UiRect){ r.x + lbl_w + btn_w + 3 * u, r.y, r.w - lbl_w - 2 * btn_w - 6 * u, r.h },
                     id, &fv, QLCG_PARCEL_MIN, QLCG_PARCEL_MAX))
        *val = (int)lroundf(fv);
    if (build_workspace_button(ui, (UiRect){ r.x + r.w - btn_w, r.y, btn_w, r.h }, "+", BI_NONE, false, false))
        *val = qlcg_clampi(*val + 1, QLCG_PARCEL_MIN, QLCG_PARCEL_MAX);
}

static void build_draw_floor_controls(UiContext *ui, UiRect row, float u) {
    float gap = 3 * u, third = (row.w - 2 * gap) / 3;
    float x = row.x;
    static const char *const modes[] = { "全部", "仅本层", "显示至本层" };
    for (int i = 0; i < 3; i++) {
        float w = third + (i - 1) * 14 * u;
        if (build_workspace_button(ui, (UiRect){x, row.y, w, row.h}, modes[i], BI_NONE, (int)workspace.floor_mode == i, false))
            workspace.floor_mode = (BuildFloorMode)i;
        x += w + gap;
    }
    row.y += 26 * u;
    float step = 34 * u;
    int change = 0;
    if (build_workspace_button(ui, (UiRect){row.x, row.y, step, row.h}, "−", BI_NONE, false, false)) change = -1;
    if (build_workspace_button(ui, (UiRect){row.x + row.w - step, row.y, step, row.h}, "+", BI_NONE, false, false)) change = 1;
    if (change) {
        int highest = build_layers_highest();
        workspace.floor = qlcg_clampi(workspace.floor + change, 0, highest > 0 ? highest : 1);
        if (workspace.floor_mode == BUILD_FLOOR_ALL) workspace.floor_mode = BUILD_FLOOR_THROUGH;
    }
    char label[32];
    snprintf(label, sizeof(label), "第 %d 层", workspace.floor);
    build_workspace_text(ui, (UiRect){row.x + step, row.y, row.w - 2 * step, row.h}, 12.5f, true, 1, label, tk_of(ui, QL_INK));
}

static void build_draw_right_panel(UiContext *ui, const BuildHud *hud, bool surface_active, float u) {
    UiRect box = hud->right;
    float pad = 8 * u, gap = 4 * u;
    static const char *const shell[] = { "显示屋顶 (H)", "隐藏屋顶 (H)", "隐藏屋顶和墙面 (H)" };
    bool editing = workspace.room_mode == BUILD_ROOM_EDIT;
    const char *room = editing ? "退出房间编辑" : "房间编辑";
    if (surface_active) {
        UiRect compact = { box.x, box.y, box.w, box.h - 28 * u };
        build_workspace_panel(ui, compact, QL_SURFACE_GLASS, true);
        float y = compact.y + 6 * u, w = compact.w - 2 * pad;
        UiRect r1 = { compact.x + pad, y, w, 22 * u };
        static const char *const vnames[3] = { "斜视", "顶视", "实景" };
        for (int i = 0; i < 3; i++) {
            if (build_workspace_button(ui, build_slot(r1, i, 3, gap), vnames[i], BI_NONE, build_nav_preset() == i, false)) build_nav_set_preset(i);
        }
        UiRect r2 = { compact.x + pad, y + 26 * u, w, 22 * u };
        if (build_workspace_button(ui, r2, shell[workspace.shell_mode], BI_EYE, workspace.shell_mode != BUILD_ROOFS_SHOW, false)) build_cycle_shell();
        r2.y += 26 * u;
        if (!editing) { build_draw_floor_controls(ui, r2, u); r2.y += 52 * u; }
        if (build_workspace_button(ui, build_slot(r2, 0, 2, gap), room, BI_NONE, workspace.room_mode != BUILD_ROOM_OFF, false))
            build_room_toggle();
        if (build_workspace_button(ui, build_slot(r2, 1, 2, gap), "完成材质编辑", BI_NONE, false, true))
            build_surface_tool_set();
        return;
    }

    build_workspace_panel(ui, box, QL_SURFACE_GLASS, true);
    float x = box.x + pad, y = box.y + 6 * u, w = box.w - 2 * pad;

    if (!build.mode && build.plan_map) {
        UiRect vrow = { x, y, w, 24 * u };
        if (build_workspace_button(ui, build_slot(vrow, 0, 2, 3 * u), "3D视图", BI_VIEW, false, true))
            build.plan_map = false;
        if (build_workspace_button(ui, build_slot(vrow, 1, 2, 3 * u), "全览居中", BI_TOP, false, false))
            build.plan_fit = true;
        y += 28 * u;
        UiRect erow = { x, y, w, 22 * u };
        if (build_workspace_button(ui, build_slot(erow, 0, 2, 3 * u), "放大 +", BI_ZOOM_IN, false, false)) build_nav_zoom(.8f);
        if (build_workspace_button(ui, build_slot(erow, 1, 2, 3 * u), "缩小 -", BI_ZOOM_OUT, false, false)) build_nav_zoom(1.25f);
        return;
    }

    bool has_radar = (build.mode == BUILD_MACRO);
    float fold_w = has_radar ? 24 * u : 0;
    if (has_radar) {
        if (build_workspace_button(ui, (UiRect){ x + w - fold_w, y, fold_w, 24 * u }, workspace.radar_collapsed ? "▾" : "▸", BI_NONE, false, false))
            workspace.radar_collapsed = !workspace.radar_collapsed;
    }
    UiRect vtabs = { x, y, w - (has_radar ? fold_w + gap : 0), 24 * u };
    static const char *const vnames[3] = { "斜视", "顶视", "实景" };
    for (int i = 0; i < 3; i++) {
        if (build_workspace_button(ui, build_slot(vtabs, i, 3, 3 * u), vnames[i], BI_NONE, build_nav_preset() == i, false))
            build_nav_set_preset(i);
    }
    y += 28 * u;

    UiRect erow = { x, y, w, 22 * u };
    if (build_workspace_button(ui, build_slot(erow, 0, 5, 2 * u), "网格", BI_NONE, build.grid, false)) build.grid = !build.grid;
    if (build_workspace_button(ui, build_slot(erow, 1, 5, 2 * u), build.day ? "夜" : "昼", BI_NONE, build.day, false)) build.day = !build.day;
    static const char *const snames[4] = { "春", "夏", "秋", "冬" };
    if (build_workspace_button(ui, build_slot(erow, 2, 5, 2 * u), snames[build.season < 0 ? 0 : build.season], BI_NONE, build.season >= 0, false))
        build.season = build.season == 3 ? -1 : build.season + 1;
    if (build_workspace_button(ui, build_slot(erow, 3, 5, 2 * u), "＋", BI_NONE, false, false)) build_nav_zoom(.8f);
    if (build_workspace_button(ui, build_slot(erow, 4, 5, 2 * u), "－", BI_NONE, false, false)) build_nav_zoom(1.25f);
    y += 26 * u;

    if (build.mode == BUILD_MACRO) {
        if (workspace.radar_collapsed || hud->radar.w <= 0) return;
        UiRect rbox = { x + (w - hud->radar.w) * .5f, y, hud->radar.w, hud->radar.h };
        build_radar_draw(ui, rbox, u);
        y += rbox.h + 6 * u;
        UiRect toggles = { x, y, w, 22 * u };
        if (build_workspace_button(ui, build_slot(toggles, 0, 2, gap), "分区着色", BI_NONE, workspace.show_zone_overlay, false))
            workspace.show_zone_overlay = !workspace.show_zone_overlay;
        if (build_workspace_button(ui, build_slot(toggles, 1, 2, gap), "用地铭牌", BI_NONE, workspace.show_parcel_badges, false))
            workspace.show_parcel_badges = !workspace.show_parcel_badges;
    } else {
        if (build_workspace_button(ui, (UiRect){ x, y, w, 24 * u }, shell[workspace.shell_mode],
                          BI_EYE, workspace.shell_mode != BUILD_ROOFS_SHOW, false)) build_cycle_shell();
        UiRect row = {x, y + 28 * u, w, 22 * u};
        if (!editing) { build_draw_floor_controls(ui, row, u); row.y += 52 * u; }
        if ((build.mode == BUILD_HOUSE || build.mode == BUILD_BUY) &&
            build_workspace_button(ui, row, room, BI_NONE, workspace.room_mode != BUILD_ROOM_OFF, false)) build_room_toggle();
    }
}

static void build_draw_compact_stepper(UiContext *ui, UiRect r, float u, const char *txt, int axis) {
    float bw = 20 * u;
    if (build_workspace_button(ui, (UiRect){ r.x, r.y, bw, r.h }, "−", BI_NONE, false, false)) build_frame_step(axis, -1);
    build_workspace_text(ui, (UiRect){ r.x + bw, r.y, r.w - 2 * bw, r.h }, 10.5f, true, 1, txt, tk_of(ui, QL_INK));
    if (build_workspace_button(ui, (UiRect){ r.x + r.w - bw, r.y, bw, r.h }, "+", BI_NONE, false, false)) build_frame_step(axis, 1);
}

static void build_draw_dock_inspector(UiContext *ui, const BuildHud *hud, float u) {
    UiRect panel = hud->inspector;
    if (panel.w <= 0 || panel.h <= 0) return;

    float pad = 8 * u, gap = 4 * u;
    ui_draw_rect(ui, panel.x, panel.y, panel.w, panel.h, tk_of(ui, QL_SURFACE_LO));
    ui_draw_border(ui, panel.x, panel.y, panel.w, panel.h, 1, tk_of(ui, QL_LINE_SOFT));

    float x = panel.x + pad, y = panel.y + 6 * u, w = panel.w - 2 * pad;

    if (build.mode == BUILD_MACRO) {
        if (build.plan==PLAN_PARCEL && build.plan_assign && build_can_manage_parcel()) {
            build_assignment_rows(ui,(UiRect){x,y,w,panel.y+panel.h-y-6*u},u);
            return;
        }
        if (build.plan==PLAN_PARCEL && (build.action==B_SELECT || build.action==B_RESIZE) &&
            build_can_manage_parcel()) {
            char title[64];
            snprintf(title, sizeof(title), "%s · %dx%dm",
                     build.parcel.type == LOT_PRESET ? "营地院落" : "自定义用地",
                     build.parcel.width, build.parcel.depth);
            build_workspace_text(ui, (UiRect){ x, y, w, 18 * u }, 11.5f, true, 0, title, tk_of(ui, QL_INK));
            y += 22 * u;

            if (build_can_open_parcel()) {
                UiRect enter_row = { x, y, w, 24 * u };
                if (build_workspace_button(ui, build_slot(enter_row, 0, 2, gap), "建房屋框架 →", BI_HOUSE, false, true))
                    build_workspace_switch_stage(BUILD_STAGE_HOUSE);
                if (build_workspace_button(ui, build_slot(enter_row, 1, 2, gap), "摆室内家具 →", BI_CHAIR, false, false))
                    build_workspace_switch_stage(BUILD_STAGE_BUY);
                y += 28 * u;
            }

            if (build.parcel.type == LOT_CUSTOM) {
                char wlbl[24], dlbl[24];
                snprintf(wlbl, sizeof(wlbl), "宽 %dm", build.width);
                snprintf(dlbl, sizeof(dlbl), "长 %dm", build.depth);
                build_draw_dim_row(ui, (UiRect){ x, y, w, 20 * u }, u, wlbl, &build.width, 901);
                y += 23 * u;
                build_draw_dim_row(ui, (UiRect){ x, y, w, 20 * u }, u, dlbl, &build.depth, 902);
                y += 23 * u;
                UiRect apply_row = { x, y, w, 22 * u };
                bool dirty = build.width != build.parcel.width || build.depth != build.parcel.depth;
                if (build_workspace_button(ui, apply_row, "应用新尺寸", BI_NONE, dirty, dirty) && dirty) {
                    QlcgParcel next = build.parcel;
                    next.width = build.width;
                    next.depth = build.depth;
                    if (build_parcel_change(next, &build.parcel)) build_grab_parcel();
                }
                y += 26 * u;
            }

            int upgrade = build.parcel.type == LOT_PRESET ? build_tent_upgrade_target() : -1;
            if (upgrade >= 0) {
                char up[64];
                snprintf(up, sizeof(up), "升级为 %d 级营帐", qlcg_lot_style_level(upgrade));
                if (build_workspace_button(ui, (UiRect){ x, y, w, 22 * u }, up, BI_NONE, false, false))
                    build_upgrade_tent();
                y += 26 * u;
            }

            if (y + 22 * u <= panel.y + panel.h - 4 * u) {
                const MacroWorld *h = build_material_owner();
                const QlcgDollLifeResident *res = h && build.parcel.assignee
                                                ? qlcg_doll_life_find(h, build.faction, build.parcel.assignee) : NULL;
                char rname[64] = "指派住户/工匠";
                if (res && qlcg_doll_named(res)) qlcg_doll_display_name(res, rname, sizeof(rname));
                if (build_workspace_button(ui, (UiRect){ x, y, w, 22 * u }, rname, BI_NONE, build.plan_assign, false))
                    {build.plan_assign=true;build.plan_assign_scroll=0;}
            }
        } else if (build.plan == PLAN_PARCEL && build.action == B_PLACE && build.lot_type == LOT_CUSTOM) {
            build_workspace_text(ui, (UiRect){ x, y, w, 18 * u }, 11.5f, true, 0, "新建自定义用地尺寸", tk_of(ui, QL_INK));
            y += 22 * u;
            static const int presets[4] = { 16, 24, 32, 48 };
            UiRect prow = { x, y, w, 22 * u };
            for (int i = 0; i < 4; i++) {
                char ptxt[16];
                snprintf(ptxt, sizeof(ptxt), "%dx%d", presets[i], presets[i]);
                if (build_workspace_button(ui, build_slot(prow, i, 4, 2 * u), ptxt, BI_NONE,
                                  build.width == presets[i] && build.depth == presets[i], false))
                    build.width = build.depth = presets[i];
            }
            y += 26 * u;
            char wlbl[24], dlbl[24];
            snprintf(wlbl, sizeof(wlbl), "宽 %dm", build.width);
            snprintf(dlbl, sizeof(dlbl), "长 %dm", build.depth);
            build_draw_dim_row(ui, (UiRect){ x, y, w, 22 * u }, u, wlbl, &build.width, 903);
            y += 25 * u;
            build_draw_dim_row(ui, (UiRect){ x, y, w, 22 * u }, u, dlbl, &build.depth, 904);
        } else if (build.plan == PLAN_ZONE) {
            build_workspace_text(ui, (UiRect){ x, y, w, 18 * u }, 11.5f, true, 0, "分区色彩图例", tk_of(ui, QL_INK));
            y += 22 * u;
            float cw = (w - gap) * .5f;
            for (int i = 0; i < LAND_PURPOSE_COUNT; i++) {
                int col = i & 1, row = i >> 1;
                float rx = x + col * (cw + gap), ry = y + row * 22 * u;
                ui_draw_rect(ui, rx, ry + 3 * u, 13 * u, 13 * u, build_purpose_color(i, 240));
                ui_draw_border(ui, rx, ry + 3 * u, 13 * u, 13 * u, 1, tk_of(ui, QL_LINE));
                build_workspace_text(ui, (UiRect){ rx + 18 * u, ry, cw - 18 * u, 19 * u }, 11, build.purpose == i, 0,
                            build_zone_names[i], tk_of(ui, QL_INK));
            }
        } else if (build.plan==PLAN_PARCEL && build.action==B_PLACE && build.lot_type==LOT_PRESET) {
            QlcgParcel size=build_preset_size(build.pack,build.seed,(int)(build.angle/90)%4);
            BuildCard card={.kind=CAT_LOT,.value=-1-build.pack,.name=build_style_name(build.pack)};
            build_draw_thumbnail(ui,card,(UiRect){x,y,50*u,50*u},u);
            char title[96];
            snprintf(title,sizeof(title),"%s · %d×%dm",card.name,size.width,size.depth);
            build_workspace_text(ui,(UiRect){x+56*u,y,w-56*u,22*u},11,true,0,title,tk_of(ui,QL_INK));
            if (build_workspace_button(ui,(UiRect){x+56*u,y+26*u,w-56*u,22*u},"换种子",BI_ROTATE,false,false))
                build.seed=build.seed*1664525u+1013904223u;
        }
        return;
    }

    if (build.mode == BUILD_TERRAIN) {
        build_workspace_text(ui, (UiRect){ x, y, w, 18 * u }, 11.5f, true, 0, "地形笔刷调整", tk_of(ui, QL_INK));
        y += 22 * u;
        if (build_workspace_button(ui, (UiRect){ x, y, w, 22 * u }, build.square ? "笔刷形状: 方形" : "笔刷形状: 圆形",
                          BI_NONE, build.square, false))
            build.square = !build.square;
        y += 26 * u;
        char rtxt[32], stxt[32];
        snprintf(rtxt, sizeof(rtxt), "半径: %.0f m", build.brush);
        snprintf(stxt, sizeof(stxt), "力度: %.2f", build.strength);
        build_workspace_text(ui, (UiRect){ x, y, w, 16 * u }, 10.5f, true, 0, rtxt, tk_of(ui, QL_INK));
        y += 17 * u;
        if (build_slider(ui, (UiRect){ x, y, w, 18 * u }, 910, &build.brush, 2.f, 12.f)) build.brush = roundf(build.brush);
        y += 22 * u;
        build_workspace_text(ui, (UiRect){ x, y, w, 16 * u }, 10.5f, true, 0, stxt, tk_of(ui, QL_INK));
        y += 17 * u;
        if (build_slider(ui, (UiRect){ x, y, w, 18 * u }, 911, &build.strength, .25f, 2.f)) build.strength = roundf(build.strength * 20.f) / 20.f;
        return;
    }

    if (build.action==B_TEMPLATE) {
        char price[48];
        snprintf(price,sizeof(price),"建材 %d",build_template_price(build.pack,build.rooms));
        build_workspace_text(ui,(UiRect){x,y,w,21*u},11,true,0,price,tk_of(ui,QL_INK));
        y+=24*u;
    }
    const QlcgBuildingModel *m = build.action==B_TEMPLATE?NULL:qlcg_lot_model(build.model);
    if (m) {
        float art = 36 * u;
        build_draw_thumbnail(ui, (BuildCard){ .kind = CAT_MODEL, .value = build.model, .model = build.model, .name = m->name },
                           (UiRect){ x, y, art, art }, u);
        build_workspace_text(ui, (UiRect){ x + art + 6 * u, y, w - art - 6 * u, 17 * u }, 11.5f, true, 0, m->name, tk_of(ui, QL_INK));
        char meta[96];
        int price = qlcg_lot_part_price(build.model, build.copy_scale > 0 ? build.copy_scale : 1);
        snprintf(meta, sizeof(meta), "建材 %d · %.1f×%.1fm", price,
                 m->bounds_max[0] - m->bounds_min[0], m->bounds_max[2] - m->bounds_min[2]);
        build_workspace_text(ui, (UiRect){ x + art + 6 * u, y + 18 * u, w - art - 6 * u, 16 * u }, 10, false, 0, meta, tk_of(ui, QL_INK_2));
        y += art + 5 * u;
    }

    if (qlcg_building_item_next_spec(build.model) >= 0) {
        if (build_workspace_button(ui, (UiRect){ x, y, w, 21 * u }, "切换尺寸/款式变体", BI_NONE, false, false)) {
            int next = qlcg_building_item_next_spec(build.model);
            if (next >= 0) build.model = next;
        }
        y += 24 * u;
    }

    unsigned cm[4] = {0};
    int frame = build_frame_target(cm, NULL);
    if (frame >= 0) {
        bool is_roof = qlcg_building_roof_info(frame, NULL);
        bool is_foundation = qlcg_building_foundation_info(frame, NULL);
        char wval[32], lval[32], hval[40];
        snprintf(wval, sizeof(wval), "宽 %.2g m", cm[0] * .01);
        snprintf(lval, sizeof(lval), "长 %.2g m", cm[2] * .01);
        UiRect dim_row = { x, y, w, 21 * u };
        build_draw_compact_stepper(ui, build_slot(dim_row, 0, 2, gap), u, wval, 0);
        build_draw_compact_stepper(ui, build_slot(dim_row, 1, 2, gap), u, lval, 2);
        y += 24 * u;

        if (is_foundation) {
            snprintf(hval, sizeof(hval), "抬升高度 %u cm", cm[1]);
            build_draw_compact_stepper(ui, (UiRect){ x, y, w, 21 * u }, u, hval, 1);
            y += 24 * u;
            static const int deltas[6] = { -100, -10, -1, 1, 10, 100 };
            static const char *const dlbls[6] = { "-1m", "-10", "-1", "+1", "+10", "+1m" };
            UiRect lrow = { x, y, w, 20 * u };
            for (int i = 0; i < 6; i++) {
                if (build_workspace_button(ui, build_slot(lrow, i, 6, 2 * u), dlbls[i], BI_NONE, false, false))
                    build_foundation_lift(deltas[i]);
            }
            y += 23 * u;
            bool lvl = build.foundation_level;
            if (ui_checkbox_row(ui, x, y, w, 20 * u, "自动找平周围地基", build_workspace_font(ui, 11.f, 20 * u), &lvl)) {
                ui_pointer_consume(ui);
                build_foundation_level_set(lvl);
            }
            y += 23 * u;
        } else if (is_roof) {
            char eval[32];
            snprintf(hval, sizeof(hval), "高 %.2g m", cm[1] * .01);
            snprintf(eval, sizeof(eval), "出檐 %.2g m", cm[3] * .01);
            UiRect r2 = { x, y, w, 21 * u };
            build_draw_compact_stepper(ui, build_slot(r2, 0, 2, gap), u, hval, 1);
            build_draw_compact_stepper(ui, build_slot(r2, 1, 2, gap), u, eval, 3);
            y += 24 * u;
        } else {
            snprintf(hval, sizeof(hval), "高 %.2g m", cm[1] * .01);
            build_draw_compact_stepper(ui, (UiRect){ x, y, w, 21 * u }, u, hval, 1);
            y += 24 * u;
        }
    }

    char ang[28];
    snprintf(ang, sizeof(ang), "朝向 %.0f°", build.angle);
    float albl_w = 50 * u;
    build_workspace_text(ui, (UiRect){ x, y, albl_w, 22 * u }, 10.5f, true, 0, ang, tk_of(ui, QL_INK));
    UiRect rrow = { x + albl_w + 2 * u, y, w - albl_w - 2 * u, 22 * u };
    static const int rvals[5] = { -45, 0, 90, 180, 45 };
    static const char *const rlbls[5] = { "-45°", "0°", "90°", "180°", "+45°" };
    for (int i = 0; i < 5; i++) {
        bool on = (i >= 1 && i <= 3) && fabsf(fmodf(build.angle, 360.f) - rvals[i]) < 1.f;
        if (build_workspace_button(ui, build_slot(rrow, i, 5, 2 * u), rlbls[i], BI_NONE, on, false)) {
            if (i == 0 || i == 4) build.angle = fmodf(build.angle + rvals[i] + 360.f, 360.f);
            else build.angle = (float)rvals[i];
            build.manual_yaw = true;
        }
    }
    y += 25 * u;

    if (build_can_edit_surface()) {
        if (build_workspace_button(ui, (UiRect){ x, y, w, 21 * u }, build.foundation ? "房间地基: 整平地面" : "房间地基: 随坡贴合",
                          BI_NONE, build.foundation, false))
            build.foundation = !build.foundation;
    }
}

static void build_select_house_group(int g) {
    workspace.house_group = g;
    build.catalog_scroll = 0;
    if (g == BUILD_HG_SITE) {
        build_room_exit();
        build_mode(BUILD_TERRAIN);
        build.filter = 0;
        return;
    }
    if (build.mode != BUILD_HOUSE) build_mode(BUILD_HOUSE);
    if (g == BUILD_HG_FOUNDATION) build.filter = QLCG_ITEM_FOUNDATION;
    else if (g == BUILD_HG_STRUCTURE) build.filter = CATALOG_ROOMS;
    else if (g == BUILD_HG_WALLS) build.filter = QLCG_ITEM_WALL;
    else if (g == BUILD_HG_OPENINGS) build.filter = QLCG_ITEM_DOOR;
    else if (g == BUILD_HG_ROOF) build.filter = QLCG_ITEM_ROOF_FRAME;
}

static void build_select_buy_group(int g) {
    workspace.buy_group = g;
    build.catalog_scroll = 0;
    if (build.mode != BUILD_BUY) build_mode(BUILD_BUY);
    if (g == BUILD_BG_SEAT_TABLE) build.filter = QLCG_ITEM_SEAT;
    else if (g == BUILD_BG_RESTING) build.filter = QLCG_ITEM_RESTING;
    else if (g == BUILD_BG_LIGHT_FIRE) build.filter = QLCG_ITEM_LIGHT;
    else if (g == BUILD_BG_DECOR) build.filter = QLCG_ITEM_DECORATING;
    else if (g == BUILD_BG_WORK_YARD) build.filter = QLCG_ITEM_WORKBENCH;
}

static bool build_card_corner_badge(BuildCard card, char *buf, size_t cap) {
    if (!buf || !cap || card.kind != CAT_MODEL) return false;
    int mh = build_card_selected(card) ? build.model : (card.model ? card.model : card.value);
    const QlcgBuildingItem *item = qlcg_building_item_from_handle(mh);
    if (!item) return false;
    const QlcgBuildingModel *m = &item->model;

    if (item->category == QLCG_ITEM_SEAT) {
        int seats = 0;
        for (int i = 0; i < m->socket_count; i++) {
            const char *sn = m->sockets[i].name;
            if (!sn) continue;
            if (qlcg_settlement_seat_socket(sn) != QLCG_SEAT_NONE ||
                strcmp(sn, "socket_seat_chair") == 0 ||
                strcmp(sn, "socket_seat_ground") == 0) {
                seats++;
            }
        }
        if (seats <= 0) seats = 1;
        snprintf(buf, cap, "%d位", seats);
        return true;
    }

    if (item->category == QLCG_ITEM_TABLE) {
        int chairs = 0;
        for (int i = 0; i < m->socket_count; i++) {
            const char *sn = m->sockets[i].name;
            if (sn && strncmp(sn, "socket_chair_", 13) == 0 && sn[13]) chairs++;
        }
        if (chairs <= 0) return false;
        snprintf(buf, cap, "%d椅", chairs);
        return true;
    }

    if (item->category == QLCG_ITEM_GARDEN) {
        int seen_idx[64];
        int plants = 0;
        for (int i = 0; i < m->socket_count; i++) {
            const QlcgBuildingSocket *sk = m->sockets + i;
            if (sk->plant_model || !sk->name || strncmp(sk->name, "socket_plant_", 13) != 0) continue;
            bool dup = false;
            for (int k = 0; k < plants; k++) {
                const QlcgBuildingSocket *prev = m->sockets + seen_idx[k];
                if (fabsf(sk->position[0] - prev->position[0]) < 0.01f &&
                    fabsf(sk->position[1] - prev->position[1]) < 0.01f &&
                    fabsf(sk->position[2] - prev->position[2]) < 0.01f) {
                    dup = true;
                    break;
                }
            }
            if (!dup && plants < 64) seen_idx[plants++] = i;
        }
        if (plants <= 0) return false;
        snprintf(buf, cap, "%d植", plants);
        return true;
    }

    return false;
}

static bool catalog_has_filters(void) {
    return (build.mode==BUILD_MACRO && build.plan==PLAN_PARCEL) ||
           build.mode==BUILD_TERRAIN || build.mode==BUILD_HOUSE ||
           (build.mode==BUILD_BUY && workspace.buy_group!=BUILD_BG_RESTING);
}

BuildCatalogGrid build_catalog_grid(const BuildHud *hud) {
    float u=hud->unit,gap=6*u;
    float x=hud->inspector.x+hud->inspector.w+10*u;
    float y=hud->dock.y+(catalog_has_filters()?69:41)*u;
    UiRect area={x,y,hud->dock.x+hud->dock.w-x-26*u,hud->dock.y+hud->dock.h-y-8*u};
    float preferred=fminf(104*u,fmaxf(68*u,area.h));
    int columns=qlcg_clampi((int)((area.w+gap)/fmaxf(1,preferred+gap)),2,16);
    float width=(area.w-(columns-1)*gap)/columns;
    return (BuildCatalogGrid){area,columns,width,fminf(preferred*1.05f,fmaxf(72*u,width)),gap};
}

UiRect build_catalog_tile(const BuildCatalogGrid *grid,int index,float scroll) {
    float x=grid->body.x+index%grid->columns*(grid->width+grid->gap);
    float y=grid->body.y+index/grid->columns*(grid->height+grid->gap)-scroll;
    return (UiRect){x,y,grid->width,grid->height};
}

static void build_draw_dock(UiContext *ui, const BuildHud *hud, float u) {
    if (build.compact || hud->dock.h <= 0) return;
    UiRect box = hud->dock;
    build_workspace_panel(ui, box, QL_SURFACE, true);
    if (!build.plan_assign) build_draw_dock_inspector(ui, hud, u);

    float pad = 10 * u, gap = 6 * u;
    float row1_h = 28 * u, row2_h = 22 * u;
    float x0 = hud->inspector.w > 0 ? (hud->inspector.x + hud->inspector.w + 10 * u) : (box.x + pad);
    float cw0 = box.x + box.w - pad - x0;
    float y = box.y + 7 * u;

    float right_tools_w = fminf(cw0*.32f,(build.mode == BUILD_MACRO ? 156 : 246) * u);
    UiRect tabs_area = { x0, y, cw0 - right_tools_w - gap, row1_h };

    if (build.mode == BUILD_MACRO) {
        static const BuildTabDef mtabs[4] = {
            { PLAN_ZONE, "区块用途规划", BI_GRID },
            { PLAN_TERRITORY, "领土规划", BI_BLOCK },
            { PLAN_PARCEL, "用地规划", BI_LOT },
            { PLAN_ROAD, "道路规划", BI_ACTION }
        };
        for (int i = 0; i < 4; i++) {
            UiRect tb = build_slot(tabs_area, i, 4, 4 * u);
            if (build_workspace_button(ui,tb,mtabs[i].label,mtabs[i].icon,build.plan==mtabs[i].id,false))
                build_plan_switch(mtabs[i].id);
        }
    } else if (workspace.stage == BUILD_STAGE_HOUSE) {
        static const BuildTabDef htabs[BUILD_HG_COUNT] = {
            { BUILD_HG_FOUNDATION, "地基与地面", BI_LOT },
            { BUILD_HG_STRUCTURE, "框架与院落", BI_ROOM },
            { BUILD_HG_WALLS, "墙体与围栏", BI_WALL },
            { BUILD_HG_OPENINGS, "门窗洞口", BI_DOOR },
            { BUILD_HG_ROOF, "屋顶系统", BI_HOUSE },
            { BUILD_HG_SITE, "场地与庭景", BI_TERRAIN }
        };
        for (int i = 0; i < BUILD_HG_COUNT; i++) {
            UiRect tb = build_slot(tabs_area, i, BUILD_HG_COUNT, 4 * u);
            if (build_workspace_button(ui, tb, htabs[i].label, htabs[i].icon, workspace.house_group == htabs[i].id, false))
                build_select_house_group(htabs[i].id);
        }
    } else {
        static const BuildTabDef btabs[BUILD_BG_COUNT] = {
            { BUILD_BG_SEAT_TABLE, "坐具与桌案", BI_SEAT },
            { BUILD_BG_RESTING, "卧具与起居", BI_ROOM },
            { BUILD_BG_LIGHT_FIRE, "灯火与取暖", BI_LAMP },
            { BUILD_BG_DECOR, "装饰陈设", BI_YARD },
            { BUILD_BG_WORK_YARD, "工坊与园牧", BI_PLANT }
        };
        for (int i = 0; i < BUILD_BG_COUNT; i++) {
            UiRect tb = build_slot(tabs_area, i, BUILD_BG_COUNT, 4 * u);
            if (build_workspace_button(ui, tb, btabs[i].label, btabs[i].icon, workspace.buy_group == btabs[i].id, false))
                build_select_buy_group(btabs[i].id);
        }
    }

    float sx = tabs_area.x + tabs_area.w + gap;
    float style_w=fminf(98*u,right_tools_w*.46f);
    float sw=build.mode==BUILD_MACRO?right_tools_w:right_tools_w-style_w-gap;
    ui_clip_push(ui,sx,y,sw,row1_h);
    float search_font=fminf(build_workspace_font(ui,12.5f,row1_h),row1_h/1.72f);
    if (ui_text_input_px(ui,0x4255494cu,sx,y,sw,row1_h,search_font,
                         workspace.search,sizeof(workspace.search),24,"搜索..."))
        build.catalog_scroll=0;
    ui_clip_pop(ui);
    if (build.mode != BUILD_MACRO) {
        UiRect sty = { sx + sw + gap, y, style_w, row1_h };
        const char *style=build_style_name(build.pack);
        if (build_workspace_button(ui,sty,style && style[0]?style:"风格",BI_DOWN,build.styles,false))
            build.styles = !build.styles;
    }

    y += row1_h + 6 * u;

    UiRect sub_row = { x0, y, cw0, row2_h };
    bool has_sub=catalog_has_filters();
    if (has_sub) {
        ui_draw_rect(ui, sub_row.x - 3 * u, sub_row.y - 2 * u, sub_row.w + 6 * u, sub_row.h + 4 * u, tk_of(ui, QL_SURFACE_LO));
    }

    if (build.mode == BUILD_MACRO && build.plan == PLAN_PARCEL) {
        static const char *const pf[4] = { "全部用地", "自定义空地", "预设营地院落", "农田与药圃" };
        UiRect type=sub_row,purpose=sub_row;
        type.w*=.55f;
        purpose.x+=type.w+6*u;purpose.w-=type.w+6*u;
        for (int i = 0; i < 4; i++) {
            if (build_workspace_sub_tab(ui,build_slot(type,i,4,4*u),pf[i],workspace.parcel_filter==i)) {
                workspace.parcel_filter = i;
                build.catalog_scroll = 0;
            }
        }
        for (int i=0;i<LAND_PURPOSE_COUNT;i++) {
            const char *label=i?build_zone_names[i]:"全部用途";
            if (build_workspace_sub_tab(ui,build_slot(purpose,i,LAND_PURPOSE_COUNT,2*u),label,build.lot_filter==i)) {
                build.lot_filter=i;
                build.catalog_scroll=0;
            }
        }
    } else if (build.mode == BUILD_TERRAIN) {
        static const char *const tf[3] = { "地形抬升与地表粉刷", "庭院植栽", "假山山石" };
        for (int i = 0; i < 3; i++) {
            if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 3, 4 * u), tf[i], build.filter == i)) {
                build.filter = i;
                build.catalog_scroll = 0;
            }
        }
    } else if (build.mode == BUILD_HOUSE) {
        if (workspace.house_group == BUILD_HG_FOUNDATION) {
            static const int ids[11] = { QLCG_ITEM_FOUNDATION, QLCG_ITEM_FLOOR_TILE, QLCG_ITEM_FLOOR_WOOD,
                QLCG_ITEM_FLOOR_STONE, QLCG_ITEM_FLOOR_BRICK, QLCG_ITEM_FLOOR_EARTH, QLCG_ITEM_FLOOR_OTHER, QLCG_ITEM_PLATFORM,
                QLCG_ITEM_STAIRS, QLCG_ITEM_LADDER, QLCG_ITEM_STAIRCASE };
            static const char *const lbls[11] = { "地基", "全部地砖", "木地板", "石板", "砖面", "泥沙", "其他", "平台", "梯道", "梯子", "楼梯" };
            for (int i = 0; i < 11; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 11, 3 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.house_group == BUILD_HG_STRUCTURE) {
            static const int ids[6] = { CATALOG_ROOMS, QLCG_ITEM_FRAME, QLCG_ITEM_PILLAR, CATALOG_YARDS, QLCG_ITEM_TENT, CATALOG_TEMPLATES };
            static const char *const lbls[6] = { "整房单元", "木石框架", "立柱", "庭院", "帐篷", "合院模板" };
            for (int i = 0; i < 6; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 6, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.house_group == BUILD_HG_WALLS) {
            static const int ids[2] = { QLCG_ITEM_WALL, QLCG_ITEM_FENCE };
            static const char *const lbls[2] = { "墙体", "围栏" };
            for (int i = 0; i < 2; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 2, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.house_group == BUILD_HG_OPENINGS) {
            static const int ids[2] = { QLCG_ITEM_DOOR, QLCG_ITEM_WINDOW };
            static const char *const lbls[2] = { "门", "窗" };
            for (int i = 0; i < 2; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 2, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.house_group == BUILD_HG_ROOF) {
            static const int ids[3] = { QLCG_ITEM_ROOF_FRAME, QLCG_ITEM_ROOF, QLCG_ITEM_ROOF_DECOR };
            static const char *const lbls[3] = { "屋顶木架", "屋顶瓦面", "屋脊飞檐装饰" };
            for (int i = 0; i < 3; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 3, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        }
    } else if (build.mode == BUILD_BUY) {
        if (workspace.buy_group == BUILD_BG_SEAT_TABLE) {
            static const int ids[6] = { QLCG_ITEM_SEAT, QLCG_ITEM_CHAIR, QLCG_ITEM_STOOL, QLCG_ITEM_MAT, QLCG_ITEM_BENCH, QLCG_ITEM_TABLE };
            static const char *const lbls[6] = { "全部坐具", "椅子", "小板凳", "坐垫", "长凳", "桌案" };
            for (int i = 0; i < 6; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 6, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.buy_group == BUILD_BG_LIGHT_FIRE) {
            static const int ids[8] = { QLCG_ITEM_LIGHT, QLCG_ITEM_PENDANT, QLCG_ITEM_TABLE_LAMP, QLCG_ITEM_FLOOR_LAMP,
                QLCG_ITEM_WALL_LAMP, QLCG_ITEM_FIRE, QLCG_ITEM_COOKING_FIRE, QLCG_ITEM_TORCH };
            static const char *const lbls[8] = { "全部灯具", "吊灯", "桌灯", "落地灯", "挂壁灯", "全部火源", "烹饪灶火", "火把火塘" };
            for (int i = 0; i < 8; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 8, 3 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.buy_group == BUILD_BG_DECOR) {
            static const int ids[4] = { QLCG_ITEM_DECORATING, QLCG_ITEM_FLOOR_DECOR, QLCG_ITEM_TABLE_DECOR, QLCG_ITEM_WALL_DECOR };
            static const char *const lbls[4] = { "全部装饰", "落地摆件", "桌面摆件", "墙面挂饰" };
            for (int i = 0; i < 4; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 4, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        } else if (workspace.buy_group == BUILD_BG_WORK_YARD) {
            static const int ids[4] = { QLCG_ITEM_WORKBENCH, QLCG_ITEM_GARDEN, QLCG_ITEM_LIVESTOCK, CATALOG_YARDS };
            static const char *const lbls[4] = { "工坊台具", "园艺盆景", "畜牧设施", "庭院组件" };
            for (int i = 0; i < 4; i++) {
                if (build_workspace_sub_tab(ui, build_slot(sub_row, i, 4, 4 * u), lbls[i], build.filter == ids[i])) {
                    build.filter = ids[i];
                    build.catalog_scroll = 0;
                }
            }
        }
    }

    BuildCatalogGrid tiles=build_catalog_grid(hud);
    UiRect grid=tiles.body;
    if (build.plan_assign) {
        build_draw_dock_inspector(ui,hud,u);
        return;
    }
    if (grid.w<=0 || grid.h<=0) return;
    UiRect track = { grid.x + grid.w + 4 * u, grid.y, 12 * u, grid.h };
    int cols=tiles.columns;
    float stride=tiles.height+gap;
    int first=(int)floorf(build.catalog_scroll/stride)*cols;
    int capacity=qlcg_clampi(((int)ceilf(grid.h/stride)+1)*cols,0,BUILD_CARD_PAGE_MAX);
    BuildCard cards[BUILD_CARD_PAGE_MAX];
    int total_cards=0;
    build_catalog_page(cards,first,capacity,&total_cards);
    if (!total_cards) return;
    int rows = (total_cards + cols - 1) / cols;
    build_catalog_scroll(ui,grid,track,fmaxf(0,rows*stride-gap),u,1,&build.catalog_scroll);
    int start=(int)floorf(build.catalog_scroll/stride)*cols;
    int end=qlcg_clampi(((int)ceilf((build.catalog_scroll+grid.h)/stride))*cols,start,total_cards);
    end=qlcg_clampi(end,start,start+capacity);
    if (start!=first) build_catalog_page(cards,start,end-start,&total_cards);

    ui_clip_push(ui, grid.x, grid.y, grid.w, grid.h);
    for (int i = start; i < end; i++) {
        BuildCard card=cards[i-start];
        UiRect tile=build_catalog_tile(&tiles,i,build.catalog_scroll);
        if (tile.y+tile.h<grid.y || tile.y>grid.y+grid.h) continue;
        bool hover = build_hit(ui, tile);
        bool on = build_card_selected(card);
        if (hover && ui->mouse_clicked && !build.catalog_moved) {
            build_choose_card(card);
            on = true;
            ui_pointer_consume(ui);
        }
        build_draw_thumbnail(ui, card, tile, u);

        char badge[24];
        if (build_card_corner_badge(card, badge, sizeof(badge))) {
            float bpx = build_workspace_font(ui, 9.5f, 14 * u);
            float bw = fmaxf(24 * u, (float)ui_text_width_px(ui, UI_FACE_BODY, bpx, true, badge) + 8 * u);
            UiRect vtag = { tile.x + tile.w - bw - 3 * u, tile.y + 3 * u, bw, 14 * u };
            ui_draw_rect(ui, vtag.x, vtag.y, vtag.w, vtag.h, tk_of(ui, QL_ACCENT_UI));
            build_workspace_text(ui, vtag, 9.5f, true, 1, badge, tk_of(ui, QL_ON_PRIMARY));
        }

        float cap_h = fminf(22 * u, tile.h * .28f);
        ui_draw_rect(ui, tile.x + 1, tile.y + tile.h - cap_h - 1, tile.w - 2, cap_h, with_alpha(tk_of(ui, QL_SURFACE_HI), .88f));
        const char *disp_name = card.name;
        if (card.kind == CAT_MODEL) {
            int mh = on ? build.model : (card.model ? card.model : card.value);
            const QlcgBuildingModel *bm = qlcg_lot_model(mh);
            if (bm && bm->name) disp_name = bm->name;
        }
        build_workspace_text(ui, (UiRect){ tile.x + 4 * u, tile.y + tile.h - cap_h, tile.w - 8 * u, cap_h },
                    11, on, 1, disp_name, tk_of(ui, QL_INK));
        if (on || hover)
            ui_draw_border(ui, tile.x, tile.y, tile.w, tile.h, on ? 2.2f * u : 1.2f,
                           tk_of(ui, on ? QL_PRIMARY_UI : QL_LINE_PRIMARY));
    }
    ui_clip_pop(ui);
}

static void build_draw_style_dropdown(UiContext *ui, const BuildHud *hud, float u) {
    if (!build.styles || build.mode == BUILD_MACRO) return;
    int styles = qlcg_lot_style_count(), available = 0, level = build.faction ? build.faction->level : 0;
    for (int i = 0; i < styles; i++) if (qlcg_lot_style_available(i, level)) available++;
    if (!available) return;
    float pad = 8 * u, gap = 4 * u;
    int rows = (available + 3) / 4;
    float rh = fminf(26*u,(hud->dock.y-hud->top.y-hud->top.h-2*pad-12*u)/rows-gap);
    if (rh<=0) return;
    float bw = fminf(560 * u, hud->safe.w - 20 * u);
    float bh = rows * (rh + gap) + 2 * pad;
    UiRect box = { hud->safe.x + hud->safe.w - bw - 10 * u, hud->dock.y - bh - 6 * u, bw, bh };
    build_workspace_panel(ui, box, QL_SURFACE, true);
    for (int i = 0, at = 0; i < styles; i++) {
        if (!qlcg_lot_style_available(i, level)) continue;
        int slot = at++;
        UiRect line = { box.x + pad, box.y + pad + (slot / 4) * (rh + gap), box.w - 2 * pad, rh };
        if (build_workspace_button(ui, build_slot(line, slot % 4, 4, gap), build_style_name(i), BI_NONE, i == build.pack, false)) {
            build.pack = i;
            build.catalog_scroll = 0;
            build.styles = false;
        }
    }
}

void build_workspace_draw_panels(UiContext *ui, const BuildHud *hud, bool surface_active) {
    if (hud->unit <= 0) return;
    float u = hud->unit;
    build_draw_top_bar(ui, hud, u);
    build_nav_draw(ui, hud);
    build_draw_left_rail(ui, hud, u);
    build_draw_right_panel(ui, hud, surface_active, u);

    if (build_workspace_button(ui, hud->toggle, build.compact ? "展开目录" : "收起目录",
                      build.compact ? BI_UP : BI_DOWN, false, false)) {
        build.compact = !build.compact;
        build.styles = false;
        if (build.compact) app_text_focus_clear();
    }

    build_draw_dock(ui, hud, u);
    if (!build.plan_map) build_draw_status(ui,hud->status,u);
    build_draw_style_dropdown(ui, hud, u);
}
