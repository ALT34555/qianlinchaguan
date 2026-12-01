#include "plant_parts.h"

#include <math.h>

typedef struct {
    unsigned sides;
    double flatten, twist, middle, bend, swell;
} StemProfile;

static const StemProfile herbs[] = {
    {3, 1, 0, 0, 0, 0}, {4, 1, .09, 0, 0, 0},
    {3, .69, .30, 0, 0, 0}, {4, .53, 0, 0, 0, 0},
    {4, .78, -.40, 0, 0, 0}, {3, 1.12, -.32, 0, 0, 0},
    {4, 1.35, .16, 0, 0, 0}, {3, .44, .58, 0, 0, 0}
};

static const StemProfile trunks[] = {
    {5, 1, .12, .29, .03, .98}, {6, .86, -.24, .42, .05, 1.12},
    {5, .73, .22, .35, .09, .91}, {6, 1.10, .13, .21, -.04, 1.21},
    {5, .87, -.38, .63, -.07, 1.04}, {6, .65, .33, .38, .06, 1.13},
    {5, 1.21, .36, .61, .09, .90}, {6, .94, -.29, .54, -.11, .93}
};

static const StemProfile vines[] = {
    {3, 1, .10, 0, 0, 0}, {3, .72, .48, .48, .09, .98},
    {4, .74, -.31, .35, -.06, .89}, {3, .54, -.37, .66, .10, 1.10},
    {4, .53, .26, .54, .08, 1.15}, {3, 1.06, -.60, .39, -.09, 1.10},
    {4, .94, .52, .60, -.08, .94}, {3, .43, .76, .30, .08, .90}
};

#define STEM_TAU 6.28318530717958647693

static void stem_cross(double out[3], const double a[3], const double b[3]) {
    out[0] = a[1]*b[2] - a[2]*b[1];
    out[1] = a[2]*b[0] - a[0]*b[2];
    out[2] = a[0]*b[1] - a[1]*b[0];
}

static double stem_length(const double v[3]) {
    return sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
}

static void stem_frame(const double axis[3], double pole, double u[3], double v[3]) {
    const double y[3] = {0, 1, 0}, x[3] = {1, 0, 0};
    stem_cross(u, fabs(axis[1]) < pole ? y : x, axis);
    double length = stem_length(u);
    for (unsigned k = 0; k < 3; ++k) u[k] /= length;
    stem_cross(v, axis, u);
}

static void stem_ring(double out[][3], unsigned sides, const double center[3],
                      const double u[3], const double v[3], double phase,
                      double radius, double flatten) {
    for (unsigned i = 0; i < sides; ++i) {
        double a = phase + STEM_TAU*i/sides;
        for (unsigned k = 0; k < 3; ++k)
            out[i][k] = center[k] + radius*(u[k]*cos(a) + v[k]*sin(a)*flatten);
    }
}

static void stem_join(LpBuilder *b, double low[][3], double high[][3],
                      unsigned sides, LpRgb color, int pointed, int mat) {
    for (unsigned i = 0; i < sides; ++i) {
        unsigned j = (i + 1) % sides;
        if (pointed)
            qlcg_lp_triangle(b, low[i], low[j], high[0], color, mat);
        else
            qlcg_lp_quad(b, low[i], low[j], high[j], high[i], color, mat);
    }
}

void qlcg_part_stem_lod(LpBuilder *b, unsigned instance, int triangles, LpRgb color) {
    if (!instance || instance > b->plant_instance_count) return;
    const LpPlantInstance *part = &b->plant_instances[instance - 1];
    if (part->port_count != 2) return;
    const double *from = part->ports[0], *to = part->ports[1];
    double axis[3] = {to[0]-from[0], to[1]-from[1], to[2]-from[2]};
    double length = stem_length(axis);
    if (length <= 0) return;
    for (int k = 0; k < 3; ++k) axis[k] /= length;
    double u[3] = {-axis[2], 0, axis[0]}, v[3];
    if (fabs(axis[1]) > .95) {
        u[0] = 0; u[1] = -axis[2]; u[2] = axis[1];
    }
    double unit = stem_length(u);
    for (int k = 0; k < 3; ++k) u[k] /= unit;
    stem_cross(v, axis, u);
    int first = b->count;
    if (triangles == PETIOLE_LOD_TRIANGLES) {
        /* 远景叶柄交叉双面片 */
        const double *directions[] = {u, v};
        for (int i = 0; i < 2; ++i) {
            double points[4][3];
            for (int k = 0; k < 3; ++k) {
                double offset = directions[i][k] * part->radius;
                points[0][k] = from[k] - offset;
                points[1][k] = from[k] + offset;
                points[2][k] = to[k] + .63 * offset;
                points[3][k] = to[k] - .63 * offset;
            }
            qlcg_lp_quad(b, points[0], points[1], points[2], points[3], color, LP_MAT_SOLID);
        }
    } else {
        double low[3][3], high[3][3];
        stem_ring(low, 3, from, u, v, 0, part->radius, 1);
        stem_ring(high, 3, to, u, v, 0, part->radius * .63, 1);
        stem_join(b, low, high, 3, color, 0, LP_MAT_SOLID);
    }
    for (int i = first; i < b->count; ++i) {
        b->faces[i].plant_organ = LP_ORGAN_STEM;
        b->faces[i].plant_instance = instance;
    }
}

int qlcg_part_stem_section(LpBuilder *b, const double from[3], const double to[3],
                           double radius, double taper, int sides, double bearing,
                           LpRgb color, double normals[][3]) {
    if (sides < 3 || sides > 12 || radius <= 0) return 0;
    double axis[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    double length = stem_length(axis);
    if (length <= 0) return 0;
    for (int i = 0; i < 3; i++) axis[i] /= length;

    double u[3], v[3], low[12][3], high[12][3];
    stem_frame(axis, .99, u, v);
    stem_ring(low, (unsigned)sides, from, u, v, bearing, radius, 1.0);
    stem_ring(high, (unsigned)sides, to, u, v, bearing, radius * taper, 1.0);
    if (normals) {
        for (int i = 0; i < sides; i++) {
            int j = (i + 1) % sides;
            qlcg_lp_face_normal(low[i], low[j], high[j], normals[i]);
        }
    }
    if (b) {
        int first = b->count;
        stem_join(b, low, high, (unsigned)sides, color, taper <= 0, LP_MAT_SOLID);
        if (taper > 0) {
            for (int i = 1; i < sides - 1; i++)
                qlcg_lp_triangle(b, high[0], high[i], high[i + 1], color, LP_MAT_SOLID);
        }
        qlcg_lp_plant_part(b, first, LP_ORGAN_STEM, from, to, radius);
    }
    return sides;
}

void qlcg_part_stem_mat(LpBuilder *b, PlantStemKind kind, unsigned variant,
                    const double from[3], const double to[3], double radius, double taper,
                    double bearing, LpRgb color, int mat) {
    int first = b->count;
    taper = fmax(taper, 0);
    const StemProfile *profiles = kind == STEM_TRUNK ? trunks : kind == STEM_VINE ? vines : herbs;
    const StemProfile *p = &profiles[variant % 8];
    double axis[3] = {to[0]-from[0], to[1]-from[1], to[2]-from[2]};
    double length = stem_length(axis);
    if (length <= 1e-6 || radius <= 0) return;
    for (unsigned k = 0; k < 3; ++k) axis[k] /= length;

    double u[3], v[3], low[6][3], middle[6][3], high[6][3];
    stem_frame(axis, .94, u, v);
    stem_ring(low, p->sides, from, u, v, bearing, radius, p->flatten);
    stem_ring(high, p->sides, to, u, v, bearing + p->twist, radius*taper, p->flatten);
    if (p->middle > 0) {
        double center[3], pull = fmin(length, radius*7)*p->bend;
        for (unsigned k = 0; k < 3; ++k)
            center[k] = from[k] + axis[k]*length*p->middle + pull*(u[k]*cos(bearing) + v[k]*sin(bearing));
        double swell = (1 + (taper-1)*p->middle)*p->swell;
        stem_ring(middle, p->sides, center, u, v, bearing + p->twist*.5, radius*swell, p->flatten);
        stem_join(b, low, middle, p->sides, qlcg_lp_deepen(color, .08), 0, mat);
        stem_join(b, middle, high, p->sides, color, taper <= 0, mat);
    } else {
        stem_join(b, low, high, p->sides, color, taper <= 0, mat);
        if (p->sides == 3) {
            if (from[1] > 1e-4)
                qlcg_lp_triangle(b, low[0], low[2], low[1], color, mat);
            if (taper > 0)
                qlcg_lp_triangle(b, high[0], high[1], high[2], color, mat);
        }
    }
    LpPlantOrgan organ = mat == LP_MAT_FRUIT ? LP_ORGAN_FRUIT :
                         mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_STEM;
    qlcg_lp_plant_part(b, first, organ, from, to, radius);
}

void qlcg_part_stem(LpBuilder *b, PlantStemKind kind, unsigned variant,
                    const double from[3], const double to[3], double radius, double taper,
                    double bearing, LpRgb color) {
    qlcg_part_stem_mat(b, kind, variant, from, to, radius, taper, bearing, color, LP_MAT_SOLID);
}

typedef struct { double rotation, collar, a, b; } ForkProfile;
static const ForkProfile forks[] = {
    {0, .83, .42, .33}, {.55, .89, .31, .46}, {-.73, .72, .27, .22}, {1.18, 1.02, .49, .38},
    {-.29, .74, .48, .20}, {.86, .79, .21, .48}, {-.48, 1.07, .36, .34}, {.27, .66, .24, .25},
    {-1.1, .81, .40, .28}, {.45, 1.00, .45, .45}, {1.47, .71, .20, .33}, {-.92, .93, .47, .23},
    {.71, .76, .37, .30}, {.19, 1.08, .40, .46}, {-1.49, .88, .29, .35}, {1.1, .97, .41, .29}
};

/* 分叉双臂沿领口窄对角线分裂 */
void qlcg_part_fork(LpBuilder *b, unsigned variant, const double from[3], const double joint[3],
                    const double tip_a[3], const double tip_b[3], double radius, LpRgb color) {
    int first = b->count;
    const ForkProfile *p = &forks[variant % 16];
    double axis[3] = {joint[0]-from[0], joint[1]-from[1], joint[2]-from[2]};
    double length = stem_length(axis);
    if (length <= 1e-6 || radius <= 0) return;
    for (unsigned k = 0; k < 3; ++k) axis[k] /= length;

    double u[3], v[3], base[4][3], collar[4][3];
    double spread[3] = {tip_a[0]-tip_b[0], tip_a[1]-tip_b[1], tip_a[2]-tip_b[2]};
    stem_cross(v, axis, spread);
    double span = stem_length(v);
    if (span > 1e-6) {
        for (unsigned k = 0; k < 3; ++k) v[k] /= span;
        stem_cross(u, v, axis);
    } else {
        stem_frame(axis, .94, u, v);
    }
    stem_ring(base, 4, from, u, v, p->rotation*.25, radius, .82);
    stem_ring(collar, 4, joint, u, v, p->rotation*.17, radius*p->collar, .57 + p->a);
    for (unsigned k = 0; k < 3; ++k) {
        collar[0][k] += u[k]*radius*(p->a - .33);
        collar[2][k] -= u[k]*radius*(p->b - .33);
    }
    stem_join(b, base, collar, 4, color, 0, LP_MAT_SOLID);
    LpRgb dark = qlcg_lp_deepen(color, .11);
    qlcg_lp_triangle(b, collar[3], collar[0], tip_a, color, LP_MAT_SOLID);
    qlcg_lp_triangle(b, collar[0], collar[1], tip_a, color, LP_MAT_SOLID);
    qlcg_lp_triangle(b, collar[1], collar[3], tip_a, color, LP_MAT_SOLID);
    qlcg_lp_triangle(b, collar[1], collar[2], tip_b, dark, LP_MAT_SOLID);
    qlcg_lp_triangle(b, collar[2], collar[3], tip_b, dark, LP_MAT_SOLID);
    qlcg_lp_triangle(b, collar[3], collar[1], tip_b, dark, LP_MAT_SOLID);
    LpPlantInstance *part = qlcg_lp_plant_part(b, first, LP_ORGAN_STEM, from, joint, radius);
    if (part) {
        for (int coordinate = 0; coordinate < 3; ++coordinate) {
            part->ports[2][coordinate] = tip_a[coordinate];
            part->ports[3][coordinate] = tip_b[coordinate];
        }
        part->port_count = 4;
    }
}

/* 折边菌裙贴合上段菌柄 */
void qlcg_part_stipe_skirt(LpBuilder *b, const double bend[3], const double top[3],
                       double r, double flare, LpRgb color, int sides) {
    if (!b || !bend || !top || r <= 0 || flare <= 0) return;
    sides = sides < 3 ? 3 : sides > 8 ? 8 : sides;
    int first = b->count;
    double upper[8][3], hem[8][3];
    for (int i = 0; i < sides; i++) {
        double a = STEM_TAU*i/sides;
        double ca = cos(a), sa = sin(a), fold = (i % 2 ? .89 : 1.10);
        for (int axis = 0; axis < 3; axis++) {
            upper[i][axis] = bend[axis] + (top[axis]-bend[axis])*.62;
            hem[i][axis] = bend[axis] + (top[axis]-bend[axis])*.41;
        }
        upper[i][0] += r*.89*ca;
        upper[i][2] += r*.89*sa;
        hem[i][0] += (r+flare*fold)*ca;
        hem[i][1] -= flare*(.13 + .47*fold);
        hem[i][2] += (r+flare*fold)*sa;
    }
    for (int i = 0; i < sides; i++) {
        int next = (i+1)%sides;
        LpRgb shade = i%2 ? qlcg_lp_deepen(color, .10) : color;
        qlcg_lp_quad(b, upper[i], upper[next], hem[next], hem[i], shade, LP_MAT_SOLID);
    }
    double at[3];
    for (int k = 0; k < 3; ++k) at[k] = bend[k] + (top[k] - bend[k])*.62;
    qlcg_lp_plant_part(b, first, LP_ORGAN_STEM, at, NULL, r + flare);
}
