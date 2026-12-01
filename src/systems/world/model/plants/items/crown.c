#include "plant_parts.h"

#include <math.h>
#include <stddef.h>

#define PART_TAU 6.28318530717958647692

typedef struct {
    int sides;
    double skirt, shoulder, shoulder_width, tip_width;
    double wave, lean;
} CrownProfile;

/* 松层、林冠与灌丛轮廓参数 */
static const CrownProfile pines[] = {
    {6, .24, .76, .92, .42, .08, .04},
    {7, .18, .82, .86, .34, .12, .12},
    {8, .35, .68, .79, .28, .16, .15},
    {5, .19, .79, .91, .49, .19, .21},
};
static const CrownProfile trees[] = {
    {5, .20, .70, .66, 0, .09, .04},
    {6, .27, .68, .79, 0, .11, .08},
    {6, .22, .58, .58, 0, .14, .08},
    {7, .23, .72, .72, 0, .17, .14},
    {5, .17, .57, .55, 0, .16, .24},
    {7, .32, .72, .74, 0, .19, .13},
    {6, .30, .62, .66, .18, .13, .17},
    {8, .22, .74, .78, .25, .09, .06},
};
static const CrownProfile shrubs[] = {
    {5, .12, .55, .56, 0, .13, .12},
    {5, .14, .70, .66, 0, .19, .20},
    {6, .18, .58, .61, 0, .21, .18},
    {7, .19, .72, .64, .15, .20, .22},
    {6, .28, .68, .76, .20, .17, .09},
};

static void crown_point(double out[3], const double at[3], double ca, double sa,
                        double x, double y, double z) {
    out[0] = at[0] + x * ca - z * sa;
    out[1] = at[1] + y;
    out[2] = at[2] + x * sa + z * ca;
}

static void needle_spray(LpBuilder *b, unsigned variant, const double at[3],
                         double rx, double height, double rz, double bearing, LpRgb color) {
    static const struct { int count; double arc, width, droop; } profiles[] = {
        {5, .90, .105, .22}, {7, 1.55, .075, .06},
        {9, 2.65, .050, .48}, {6, 1.14, .092, .70},
    };
    unsigned v = variant % (sizeof profiles / sizeof *profiles);
    int count = profiles[v].count;
    double ca = cos(bearing), sa = sin(bearing);
    for (int i = 0; i < count; i++) {
        double t = 2.0 * i / (count - 1) - 1.0;
        double a = t * profiles[v].arc;
        double reach = 1.0 - .27 * fabs(t) - .07 * (i % 2);
        double dx = cos(a) * rx * reach, dz = sin(a) * rz * reach;
        double w = fmin(rx, rz) * profiles[v].width;
        double joint = height * (.08 + .12 * (i % 3));
        double y = height * (1.0 - .35 * fabs(t));
        double base[3], left[3], right[3], tip[3], ridge[3];
        crown_point(base, at, ca, sa, 0, joint, 0);
        crown_point(left, at, ca, sa, dx * .47 - sin(a) * w, y * .65, dz * .47 + cos(a) * w);
        crown_point(right, at, ca, sa, dx * .47 + sin(a) * w, y * .65, dz * .47 - cos(a) * w);
        crown_point(ridge, at, ca, sa, dx * .47, y * .65 + w * .32, dz * .47);
        crown_point(tip, at, ca, sa, dx, y * (1.0 - profiles[v].droop), dz);
        qlcg_lp_quad(b, base, left, tip, ridge, color, LP_MAT_SOLID);
        qlcg_lp_quad(b, base, ridge, tip, right, color, LP_MAT_SOLID);
    }
}

static void pine_tier(LpBuilder *b, unsigned variant, const double at[3],
                      double rx, double height, double rz, double bearing, LpRgb color) {
    static const double shoulders[] = {0.0, .21, .34, .47};
    double shoulder = shoulders[variant - PINE_SPIRE];
    enum { SIDES = 6 };
    double base[SIDES][3], top[SIDES][3], tip[3] = {at[0], at[1] + height, at[2]};
    double ca = cos(bearing), sa = sin(bearing);
    for (int i = 0; i < SIDES; i++) {
        double a = i * PART_TAU / SIDES;
        double wave = 1 + .06 * cos(a * 3 + .71);
        double x = cos(a) * rx * wave, z = sin(a) * rz * wave;
        crown_point(base[i], at, ca, sa, x, 0, z);
        crown_point(top[i], at, ca, sa, x * shoulder, height, z * shoulder);
    }
    for (int i = 0; i < SIDES; i++) {
        int next = (i + 1) % SIDES;
        if (shoulder > 0)
            qlcg_lp_quad(b, base[i], top[i], top[next], base[next], color, LP_MAT_SOLID);
        else
            qlcg_lp_triangle(b, base[i], tip, base[next], color, LP_MAT_SOLID);
    }
    for (int i = 1; i < SIDES - 1; i++) {
        if (shoulder > 0)
            qlcg_lp_triangle(b, top[0], top[i + 1], top[i], color, LP_MAT_SOLID);
        else
            qlcg_lp_triangle(b, base[0], base[i], base[i + 1], color, LP_MAT_SOLID);
    }
}

/* 林冠与菌盖共用裙缘肩顶轮廓 */
static void crown_shell(LpBuilder *b, const CrownProfile *p, const double at[3],
                        double rx, double height, double rz, double bearing, LpRgb color,
                        const PlantCapStyle *fungus) {
    double ca = cos(bearing), sa = sin(bearing);
    double phase = fungus ? fungus->phase : 0;
    double shift = fungus ? rx * fungus->fan * .56 : 0;
    double tilt = fungus ? fungus->tilt : 0;
    LpRgb rim = fungus ? qlcg_lp_mix(color, fungus->rim, .55) : color;
    LpRgb underside = fungus ? fungus->gills : color;
    double skirt[8][3], upper[8][3], cap[8][3], top[3], bottom[3];
    crown_point(bottom, at, ca, sa, 0, 0, 0);
    crown_point(top, at, ca, sa, p->lean * rx, height, 0);
    for (int i = 0; i < p->sides; i++) {
        double angle = i * PART_TAU / p->sides;
        double dx = cos(angle) * rx, dz = sin(angle) * rz;
        double wave = p->wave * (cos(angle * 3.0 + .65 + phase) + .32 * sin(angle));
        double x = dx * (1.0 + wave) + shift;
        crown_point(skirt[i], at, ca, sa, x, height * (p->skirt + wave * .28) + x * tilt,
                    dz * (1.0 + wave));
        x = dx * (p->shoulder_width - wave * .35) + p->lean * rx * .52 + shift * p->shoulder_width;
        crown_point(upper[i], at, ca, sa, x, height * (p->shoulder + wave * .44) + x * tilt,
                    dz * (p->shoulder_width - wave * .35));
        crown_point(cap[i], at, ca, sa, dx * p->tip_width + p->lean * rx,
                    height * (.95 + wave * .16), dz * p->tip_width);
    }
    for (int i = 0; i < p->sides; i++) {
        int j = (i + 1) % p->sides;
        LpRgb gill = fungus && i % 2 ? qlcg_lp_deepen(underside, .19) : underside;
        qlcg_lp_triangle(b, skirt[i], skirt[j], bottom, gill, LP_MAT_SOLID);
        qlcg_lp_quad(b, skirt[i], upper[i], upper[j], skirt[j], rim, LP_MAT_SOLID);
        if (p->tip_width > 0) {
            qlcg_lp_quad(b, upper[i], cap[i], cap[j], upper[j], color, LP_MAT_SOLID);
            qlcg_lp_triangle(b, cap[i], top, cap[j], color, LP_MAT_SOLID);
        } else {
            qlcg_lp_triangle(b, upper[i], top, upper[j], color, LP_MAT_SOLID);
        }
        if (fungus && fungus->spot_size > 0 && i % 2 == 0) {
            /* 斑点三角内收贴合斜面 */
            const double *panel[] = {upper[i], top, upper[j]};
            double patch[3][3], center[3];
            for (int axis = 0; axis < 3; ++axis)
                center[axis] = (panel[0][axis] + panel[1][axis] + panel[2][axis]) / 3;
            for (int v = 0; v < 3; ++v)
                for (int axis = 0; axis < 3; ++axis)
                    patch[v][axis] = center[axis] + (panel[v][axis] - center[axis]) * fungus->spot_size * 3.8
                                   + (axis == 1 ? height * .006 : 0);
            qlcg_lp_triangle(b, patch[0], patch[1], patch[2], fungus->spots, LP_MAT_SOLID);
        }
    }
}

void qlcg_part_crown(LpBuilder *b, PlantCrownKind kind, unsigned variant, const double at[3],
                     double rx, double height, double rz, double bearing, LpRgb color) {
    int first = b->count;
    if (!(rx > 0 && height > 0 && rz > 0)) return;
    if (kind == CROWN_NEEDLE) {
        needle_spray(b, variant, at, rx, height, rz, bearing, qlcg_lp_wind_color(color, LP_WIND_LEAF));
        qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, at, NULL, fmax(rx, rz));
        return;
    }
    if (kind == CROWN_PINE && variant >= PINE_SPIRE && variant <= PINE_BROAD_TIER) {
        pine_tier(b, variant, at, rx, height, rz, bearing, qlcg_lp_wind_color(color, LP_WIND_CROWN));
        qlcg_lp_plant_part(b, first, LP_ORGAN_CROWN, at, NULL, fmax(rx, rz));
        return;
    }
    const CrownProfile *p = &trees[variant % (sizeof trees / sizeof *trees)];
    if (kind == CROWN_PINE) p = &pines[variant % (sizeof pines / sizeof *pines)];
    if (kind == CROWN_SHRUB) p = &shrubs[variant % (sizeof shrubs / sizeof *shrubs)];
    crown_shell(b, p, at, rx, height, rz, bearing, qlcg_lp_wind_color(color, LP_WIND_CROWN), NULL);
    qlcg_lp_plant_part(b, first, LP_ORGAN_CROWN, at, NULL, fmax(rx, rz));
}

void qlcg_part_mushroom_cap(LpBuilder *b, const double at[3], double radius, double crown_ratio,
                            double bearing, const PlantCapStyle *style) {
    int first = b->count;
    if (!(radius > 0 && crown_ratio > 0 && style->width > 0)) return;
    double under = .10 + .17 * style->fan;
    double height = (under + crown_ratio) * radius;
    double base[3] = {at[0], at[1] - radius * under, at[2]};
    int sides = style->sides > 8 ? 8 : style->sides < 4 ? 4 : style->sides;
    CrownProfile cap = {sides, under * radius / height, (under + .65*crown_ratio) * radius / height,
                        .68, 0, .045, 0};
    crown_shell(b, &cap, base, radius * (1.0 - .36 * style->fan), height, radius * style->width,
                bearing, style->skin, style);
    qlcg_lp_plant_part(b, first, LP_ORGAN_CROWN, at, NULL, radius);
}
