#include "build_workspace.h"
#include <math.h>
#include <string.h>

static const float pole = 1.5707963f;
static UiRect drawn[BUILD_NAV_COUNT];
static struct {
    int tool, axis, x, y, last_y;
    bool moved;
    float threshold, yaw, pitch, focus_x, focus_z, height;
} drag = { .tool = -1 };

static bool plan_map(void) {
    return build.mode == BUILD_MACRO && build.plan_map;
}

float build_nav_layout(BuildHud *hud, UiRect column) {
    bool map = plan_map();
    int count = map ? 2 : BUILD_NAV_COUNT;
    float row = fminf(48 * hud->unit, column.h / fmaxf(hud->edit_count, count));
    float y = column.y;
    for (int i = 0; i < BUILD_NAV_COUNT; ++i) {
        if (map && i != BUILD_NAV_PAN && i != BUILD_NAV_ZOOM) continue;
        hud->nav[i] = (UiRect){ column.x, y, column.w, row };
        y += row;
    }
    return row;
}

static int tool_at(const UiRect boxes[], int x, int y) {
    for (int i = 0; i < BUILD_NAV_COUNT; ++i) {
        UiRect r = boxes[i];
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return i;
    }
    return -1;
}

bool build_nav_over(const UiContext *ui, const BuildHud *hud) {
    return drag.tool >= 0 || tool_at(hud->nav, ui->mouse_x, ui->mouse_y) >= 0;
}

void build_nav_cancel(void) {
    if (drag.tool < 0) return;
    drag.tool = -1;
}

void build_nav_reset(void) {
    build_nav_cancel();
    memset(drawn, 0, sizeof(drawn));
    workspace.ortho_pitch = -pole;
    workspace.orbit_height = 0;
    workspace.eye_fov = 52;
    workspace.orbit_view = 0;
}

float build_nav_pitch(void) {
    if (build.view == 2) return -.04f;
    return build.view == 1 ? workspace.ortho_pitch : build.pitch;
}

int build_nav_preset(void) {
    if (build.view == 2) return 2;
    return fabsf(build_nav_pitch() + pole) < .001f ? 1 : 0;
}

void build_nav_set_preset(int view) {
    if (view == 2 && build.view != 2) workspace.orbit_view = build.view;
    if (view == 1) workspace.ortho_pitch = -pole;
    if (view == 0 && fabsf(fabsf(build.pitch) - pole) < .001f) build.pitch = -.96f;
    build.view = view;
}

void build_nav_zoom(float factor) {
    if (!plan_map() && build.view == 2) {
        float half_angle = workspace.eye_fov * (QLCG_PI / 360.f);
        workspace.eye_fov = qlcg_clampf(atanf(tanf(half_angle) * factor) * (360.f / QLCG_PI), 30, 120);
    } else game_build_gesture(factor, 0);
}

typedef struct { int axis, sign; float x, y, depth; } AxisTip;

static void axis_tips(UiRect box, AxisTip tips[6]) {
    float radius = fminf(box.w, box.h) * .33f;
    for (int i = 0; i < 6; ++i) {
        int axis = i / 2, sign = i % 2 ? 1 : -1;
        AxisTip tip = { axis, sign, box.x + box.w * .5f + sign * radius * build.right[axis],
                        box.y + box.h * .5f - sign * radius * build.up[axis], -sign * build.forward[axis] };
        int j = i;
        while (j > 0 && tips[j - 1].depth > tip.depth) { tips[j] = tips[j - 1]; --j; }
        tips[j] = tip;
    }
}

static int nearest_tip(const UiContext *ui, UiRect box, const AxisTip tips[6]) {
    float best = fminf(box.w, box.h) * .135f;
    int hit = -1;
    for (int i = 0; i < 6; ++i) {
        float distance = hypotf(ui->mouse_x - tips[i].x, ui->mouse_y - tips[i].y);
        if (distance <= best + .01f) { best = distance; hit = i; }
    }
    return hit;
}

static uint32_t axis_color(int axis) {
    if (axis == 0) return ui_rgba(171, 54, 69, 255);
    if (axis == 1) return ui_rgba(53, 112, 72, 255);
    return ui_rgba(53, 98, 158, 255);
}

static void draw_axes(UiContext *ui, UiRect box, bool hover) {
    AxisTip tips[6];
    axis_tips(box, tips);
    int hit = hover ? nearest_tip(ui, box, tips) : -1;
    float size = fminf(box.w, box.h);
    for (int i = 0; i < 6; ++i) {
        AxisTip p = tips[i];
        ui_draw_line(ui, box.x + box.w * .5f, box.y + box.h * .5f, p.x, p.y,
                     fmaxf(1, size * (p.sign > 0 ? .032f : .017f)), axis_color(p.axis));
    }
    static const char *const labels[] = { "X", "Y", "Z" };
    for (int i = 0; i < 6; ++i) {
        AxisTip p = tips[i];
        float side = size * (p.sign > 0 ? .245f : .15f);
        float x = p.x - side * .5f, y = p.y - side * .5f;
        uint32_t ink = axis_color(p.axis);
        ui_draw_rect(ui, x, y, side, side, p.sign > 0 ? ink : tk_of(ui, QL_SURFACE_HI));
        if (p.sign < 0 || i == hit)
            ui_draw_border(ui, x, y, side, side, fmaxf(1, size * .024f), i == hit ? tk_of(ui, QL_INK) : ink);
        if (p.sign > 0) {
            float px = side * .75f;
            ui_draw_text_px_center(ui, UI_FACE_BODY, px, true, p.x,
                                   p.y - ui_line_height(UI_FACE_BODY, px) * .5f, labels[p.axis], 0xffffffffu);
        }
    }
}

void build_nav_draw(UiContext *ui, const BuildHud *hud) {
    static const BuildRailItem items[BUILD_NAV_COUNT] = {
        [BUILD_NAV_ZOOM] = { .label = "缩放", .key = "滚轮", .sprite = "lab-nav-zoom" },
        [BUILD_NAV_PAN] = { .label = "平移", .key = "中键", .sprite = "lab-nav-pan" },
        [BUILD_NAV_CAMERA] = { .label = "实景", .sprite = "lab-nav-camera" },
        [BUILD_NAV_PROJECTION] = { .label = "正交", .sprite = "lab-nav-projection" }
    };
    memcpy(drawn, hud->nav, sizeof(drawn));
    bool map = hud->nav[BUILD_NAV_AXIS].w == 0;
    UiRect panel = hud->nav[map ? BUILD_NAV_ZOOM : BUILD_NAV_AXIS];
    UiRect last = hud->nav[map ? BUILD_NAV_PAN : BUILD_NAV_PROJECTION];
    panel.h = last.y + last.h - panel.y;
    build_workspace_panel(ui, panel, QL_SURFACE_GLASS, true);
    bool available = !ui_pointer_blocked(ui) && !build.dialog && !build.styles;
    for (int i = 0; i < BUILD_NAV_COUNT; ++i) {
        UiRect r = hud->nav[i];
        if (r.w <= 0) continue;
        bool hover = available && build_over(ui, r) && (drag.tool < 0 || drag.tool == i);
        if (i == BUILD_NAV_AXIS) {
            if (hover || drag.tool == i) ui_draw_rect(ui, r.x, r.y, r.w, r.h, tk_of(ui, QL_PRIMARY_SOFT));
            draw_axes(ui, r, hover);
            ui_draw_rect(ui, r.x, r.y + r.h - 1, r.w, 1, tk_of(ui, QL_LINE_SOFT));
            continue;
        }
        BuildRailItem item = items[i];
        if (map && i == BUILD_NAV_PAN) item.key = "右键";
        item.active = drag.tool == i || (i == BUILD_NAV_PAN && map && build.plan_pan_tool) ||
                      (i == BUILD_NAV_CAMERA && build.view == 2) ||
                      (i == BUILD_NAV_PROJECTION && build.view == 1);
        build_workspace_draw_rail_item(ui, r, &item, hover, hud->unit);
    }
}

static void snap_axis(int signed_axis) {
    int axis = abs(signed_axis) - 1, sign = signed_axis > 0 ? 1 : -1;
    if (-sign * build.forward[axis] > .9999f) sign = -sign;
    build.view = 1;
    workspace.ortho_pitch = axis == 1 ? -sign * pole : 0;
    if (axis == 0) build.yaw = -sign * pole;
    else build.yaw = axis == 2 && sign < 0 ? (float)QLCG_PI : 0;
}

static void click_tool(void) {
    switch (drag.tool) {
    case BUILD_NAV_AXIS: if (drag.axis) snap_axis(drag.axis); break;
    case BUILD_NAV_ZOOM: build_nav_zoom(.8f); break;
    case BUILD_NAV_PAN:
        if (plan_map()) {build_plan_cancel();build.plan_pan_tool=!build.plan_pan_tool;}
        break;
    case BUILD_NAV_CAMERA:
        if (build.view == 2) build.view = workspace.orbit_view;
        else build_nav_set_preset(2);
        break;
    case BUILD_NAV_PROJECTION:
        if (build.view == 2) build.view = workspace.orbit_view;
        if (build.view == 1) { build.pitch = workspace.ortho_pitch; build.view = 0; }
        else { workspace.ortho_pitch = build.pitch; build.view = 1; }
        break;
    }
}

static void pan_view(const UiContext *ui, float dx, float dy) {
    if (plan_map()) {
        if (build.plan_scale>0) {
            build.plan_map_x = drag.focus_x - dx / build.plan_scale;
            build.plan_map_z = drag.focus_z - dy / build.plan_scale;
        }
    } else if (build.view == 2) {
        float scale = build.distance / fmaxf(1, (float)ui->win_h);
        float c = cosf(build.yaw), s = sinf(build.yaw);
        build.fx = drag.focus_x + (-dx * c + dy * s) * scale;
        build.fz = drag.focus_z + (-dx * s - dy * c) * scale;
    } else {
        float scale = build.distance / fmaxf(1, build.focal);
        build.fx = drag.focus_x + (-dx * build.right[0] + dy * build.up[0]) * scale;
        build.fz = drag.focus_z + (-dx * build.right[2] + dy * build.up[2]) * scale;
        workspace.orbit_height = drag.height + dy * build.up[1] * scale;
    }
}

static void move_drag(UiContext *ui) {
    float dx = (float)(ui->mouse_x - drag.x), dy = (float)(ui->mouse_y - drag.y);
    if (!drag.moved && hypotf(dx, dy) < drag.threshold) return;
    drag.moved = true;
    float gain = 4.5f / fmaxf(1, (float)ui->win_h);
    if (drag.tool == BUILD_NAV_AXIS) {
        build.yaw = drag.yaw + dx * gain;
        float pitch = qlcg_clampf(drag.pitch - dy * gain, -pole, pole);
        if (build.view == 1) workspace.ortho_pitch = pitch;
        else { build.view = 0; build.pitch = pitch; }
    } else if (drag.tool == BUILD_NAV_ZOOM) {
        build_nav_zoom(expf((ui->mouse_y - drag.last_y) * gain));
    } else if (drag.tool == BUILD_NAV_PAN) pan_view(ui, dx, dy);
    drag.last_y = ui->mouse_y;
}

bool build_nav_pointer_down(UiContext *ui) {
    if (!game_build_editing() || build.dialog || build.styles || ui_pointer_blocked(ui)) return false;
    int tool = tool_at(drawn, ui->mouse_x, ui->mouse_y);
    if (tool < 0) return false;
    drag.tool = tool;
    drag.x = ui->mouse_x;
    drag.y = drag.last_y = ui->mouse_y;
    drag.threshold = fmaxf(3, drawn[tool].h * .08f);
    drag.moved = false;
    drag.yaw = build.yaw;
    drag.pitch = build_nav_pitch();
    drag.focus_x = plan_map() ? build.plan_map_x : build.fx;
    drag.focus_z = plan_map() ? build.plan_map_z : build.fz;
    drag.height = workspace.orbit_height;
    if (tool == BUILD_NAV_AXIS) {
        AxisTip tips[6];
        axis_tips(drawn[tool], tips);
        int hit = nearest_tip(ui, drawn[tool], tips);
        drag.axis = hit < 0 ? 0 : tips[hit].sign * (tips[hit].axis + 1);
    }
    app_text_focus_clear();
    return true;
}

void build_nav_input(UiContext *ui,const BuildHud *hud) {
    if (drag.tool >= 0) {
        move_drag(ui);
        if (!ui->mouse_down) {
            if (!drag.moved && build_over(ui, hud->nav[drag.tool])) click_tool();
            build_nav_cancel();
        }
        ui_pointer_consume(ui);
    } else if (!build.dialog && !build.styles && !ui_pointer_blocked(ui) && ui->wheel_delta &&
               build_over(ui, hud->nav[BUILD_NAV_ZOOM])) {
        build_nav_zoom(powf(.83f, ui->wheel_delta / 120.f));
        ui->wheel_delta = 0;
    }
}
