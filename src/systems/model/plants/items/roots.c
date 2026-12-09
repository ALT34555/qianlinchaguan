#include "plant_parts.h"

#include <math.h>
#include <stddef.h>

#define PART_TAU 6.28318530717958647692

static void root_point(double out[3], const double at[3], double bearing,
                       double forward, double y, double side) {
    double ca = cos(bearing), sa = sin(bearing);
    out[0] = at[0] + ca * forward - sa * side;
    out[1] = at[1] + y;
    out[2] = at[2] + sa * forward + ca * side;
}

static void foot_mesh(LpBuilder *b, const double at[3], double r, double h,
                      double bearing, unsigned variant, int woody, LpRgb color) {
    static const struct { int sides; double oval, swell, shift; } profiles[] = {
        {4, 1.00, .44, 0}, {5, .80, .57, .13}, {6, 1.05, .48, -.13}, {7, .70, .62, .19},
    };
    unsigned v = variant % (sizeof profiles / sizeof *profiles);
    int n = woody ? 4 + (int)(v % 2) : profiles[v].sides;
    double base[7][3], shoulder[7][3], top[3];
    root_point(top, at, bearing, profiles[v].shift * r, h, 0);
    for (int i = 0; i < n; i++) {
        double a = PART_TAU * i / n;
        double s = 1.0 + .13 * cos(a * 3.0 + v);
        double x = cos(a) * r * s;
        double z = sin(a) * r * s * profiles[v].oval;
        root_point(base[i], at, bearing, x, 0, z);
        root_point(shoulder[i], at, bearing, x * profiles[v].swell,
                   h * (.61 + .13 * sin(a + v)), z * profiles[v].swell);
    }
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        if (woody) {
            qlcg_lp_quad(b, base[i], shoulder[i], shoulder[j], base[j], color, LP_MAT_SOLID);
        }
        qlcg_lp_triangle(b, woody ? shoulder[i] : base[i], top,
                         woody ? shoulder[j] : base[j], color, LP_MAT_SOLID);
    }
}

static void root_wedge(LpBuilder *b, const double at[3], double bearing,
                       double reach, double height, double width, double bend, LpRgb color) {
    double crest[3], toe[3], knee[3], left[3], right[3];
    root_point(crest, at, bearing, 0, height, 0);
    root_point(knee, at, bearing, reach * .38, height * bend, 0);
    root_point(toe, at, bearing, reach, 0, 0);
    root_point(left, at, bearing, 0, 0, width);
    root_point(right, at, bearing, 0, 0, -width);
    qlcg_lp_quad(b, left, toe, knee, crest, color, LP_MAT_SOLID);
    qlcg_lp_quad(b, right, crest, knee, toe, color, LP_MAT_SOLID);
}

static void aerial_mesh(LpBuilder *b, const double from[3], const double to[3], const double knee[3],
                        double radius, double taper, double bearing, unsigned variant,
                        int grounded, LpRgb color) {
    static const struct { double sway, knee, base, top; } profiles[] = {
        { .28, .47, 1.8, .78}, {-.40, .65, 1.45, .62},
        { .07, .58, 1.17, .73}, { .54, .33, 1.24, .52},
    };
    unsigned v = variant % (sizeof profiles / sizeof *profiles);
    double dir[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    double distance = js_hypot3(dir[0], dir[1], dir[2]);
    if (radius <= 0 || taper <= 0 || distance <= 1e-6) return;
    double axis[3] = {dir[0] / distance, dir[1] / distance, dir[2] / distance};
    double u[3] = {cos(bearing), 0, sin(bearing)};
    double along = u[0] * axis[0] + u[2] * axis[2];
    if (fabs(along) > .96) {
        u[0] = -sin(bearing);
        u[2] = cos(bearing);
        along = u[0] * axis[0] + u[2] * axis[2];
    }
    for (int k = 0; k < 3; k++) u[k] -= along * axis[k];
    double span = js_hypot3(u[0], u[1], u[2]);
    for (int k = 0; k < 3; k++) u[k] /= span;
    double side[3] = {
        u[1] * axis[2] - u[2] * axis[1],
        u[2] * axis[0] - u[0] * axis[2],
        u[0] * axis[1] - u[1] * axis[0],
    };
    double t[] = {0, profiles[v].knee, 1};
    double widths[] = {radius, radius * (1 + (taper - 1) * t[1]), radius * taper};
    if (grounded) {
        widths[0] *= profiles[v].base;
        widths[1] = radius;
        widths[2] = radius * profiles[v].top;
    }
    double rings[3][4][3];
    for (int k = 0; k < 3; k++) {
        double bend = k == 1 ? radius * profiles[v].sway : 0;
        for (int i = 0; i < 4; i++) {
            double a = PART_TAU * i / 4;
            double along_u = cos(a) * widths[k] + bend;
            double along_side = sin(a) * widths[k];
            for (int j = 0; j < 3; j++) {
                double center = k == 1 && knee ? knee[j] : from[j] + dir[j] * t[k];
                rings[k][i][j] = center + u[j] * along_u + side[j] * along_side;
            }
        }
    }
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) % 4;
            qlcg_lp_quad(b, rings[k][i], rings[k + 1][i], rings[k + 1][j],
                         rings[k][j], color, LP_MAT_SOLID);
        }
    }
}

void qlcg_part_aerial_root(LpBuilder *b, unsigned variant, const double from[3], const double to[3],
                          double radius, double taper, double bearing, LpRgb color) {
    int first = b->count;
    aerial_mesh(b, from, to, NULL, radius, taper, bearing, variant, 0,
                qlcg_lp_wind_color(color, LP_WIND_BARK));
    qlcg_lp_plant_part(b, first, LP_ORGAN_ROOT, from, to, radius);
}

void qlcg_part_prop_root(LpBuilder *b, unsigned variant, const double from[3],
                         const double knee[3], const double to[3], double radius,
                         double taper, double bearing, LpRgb color) {
    int first = b->count;
    aerial_mesh(b, from, to, knee, radius, taper, bearing, variant, 0,
                qlcg_lp_wind_color(color, LP_WIND_BARK));
    LpPlantInstance *root = qlcg_lp_plant_part(b, first, LP_ORGAN_ROOT, from, knee, radius);
    if (root) {
        for (int k = 0; k < 3; ++k) root->ports[2][k] = to[k];
        root->port_count = 3;
    }
}

void qlcg_part_root(LpBuilder *b, PlantRootKind kind, unsigned variant, const double at[3],
                    double radius, double height, double bearing, LpRgb color) {
    int first = b->count;
    if (radius <= 0 || height <= 0) return;
    color = qlcg_lp_wind_color(color, LP_WIND_BARK);
    if (kind == ROOT_BASE || kind == ROOT_WOOD) {
        foot_mesh(b, at, radius, height, bearing, variant, kind == ROOT_WOOD, color);
    } else if (kind == ROOT_BUTTRESS) {
        unsigned v = variant % 2;
        root_wedge(b, at, bearing, radius, height, radius * (v ? .16 : .24), v ? .44 : .21, color);
    } else if (kind == ROOT_FORK) {
        unsigned v = variant % 4;
        double joint[3];
        double fork = .43 + .10 * v;
        root_point(joint, at, bearing, radius * .39, 0, 0);
        root_wedge(b, joint, bearing + PART_TAU * .5, radius * .54, height, radius * .22, .66, color);
        for (int side = -1; side <= 1; side += 2) {
            root_wedge(b, joint, bearing + side * fork, radius * (.63 + side * .08),
                       height * .39, radius * .12, .43, color);
        }
    } else if (kind == ROOT_AERIAL) {
        const double top[3] = {at[0], at[1] + height, at[2]};
        aerial_mesh(b, at, top, NULL, radius, 1.0, bearing, variant, 1, color);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_ROOT, at, NULL, radius);
}


void qlcg_part_taproot(LpBuilder *b, const double at[3], double radius, double depth,
                       double fullness, double bearing, LpRgb color, int mat) {
    int first = b->count;
    if (radius <= 0 || depth <= 0) return;
    fullness = qlcg_lp_clamp01(fullness);
    double neck[4][3], shoulder[4][3], tip[3];
    double neck_radius = radius * (.68 - .36 * fullness);
    double shoulder_depth = depth * (.17 + .30 * fullness);
    root_point(tip, at, bearing, radius * (.09 + .12 * (1 - fullness)), -depth, 0);
    for (int i = 0; i < 4; i++) {
        double a = PART_TAU * i / 4;
        root_point(neck[i], at, bearing, cos(a) * neck_radius, 0, sin(a) * neck_radius);
        root_point(shoulder[i], at, bearing, cos(a) * radius, -shoulder_depth, sin(a) * radius);
    }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        qlcg_lp_quad(b, shoulder[i], neck[i], neck[j], shoulder[j], color, mat);
        qlcg_lp_triangle(b, shoulder[i], shoulder[j], tip, color, mat);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_ROOT, at, NULL, radius);
}
