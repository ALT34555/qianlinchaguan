#include "plant_parts.h"

#include <math.h>

#define PART_TAU 6.28318530717958647692

typedef struct {
    double at[3], dx, dz;
    double length, width, rise, droop;
} LeafFrame;

typedef struct {
    double lower, upper;
    double lower_width, upper_width;
    double tip_width;
} LeafOutline;

/* 叶片双站宽度轮廓 */
static const LeafOutline outlines[] = {
    [LEAF_OVATE]    = { .32, .67, 1.00, .66, .00 },
    [LEAF_HEART]    = { .05, .36, .59, 1.00, .00 },
    [LEAF_LANCE]    = { .25, .59, 1.00, .64, .00 },
    [LEAF_NEEDLE]   = { .12, .53, 1.00, .54, .00 },
    [LEAF_ELLIPTIC] = { .29, .71, 1.00, 1.00, .00 },
    [LEAF_LINEAR]   = { .13, .78, 1.00, .88, .00 },
    [LEAF_OBOVATE]  = { .38, .77, .56, 1.00, .22 },
};

static void leaf_point(const LeafFrame *f, double t, double side, double lift, double out[3]) {
    double y = f->at[1] + f->rise * t - f->droop * t * t + lift;
    out[0] = f->at[0] + f->dx * f->length * t - f->dz * f->width * side * .5;
    out[1] = y;
    out[2] = f->at[2] + f->dz * f->length * t + f->dx * f->width * side * .5;
}

static void leaf_outline(LpBuilder *b, const LeafFrame *f, const double (*outline)[2],
                         int count, double middle, LpRgb color, int mat) {
    double edge[8][3], ridge[3];
    leaf_point(f, middle, 0.0, f->width * .09, ridge);
    for (int i = 0; i < count; i++)
        leaf_point(f, outline[i][0], outline[i][1], 0.0, edge[i]);
    for (int i = 0; i < count; i++)
        qlcg_lp_triangle(b, ridge, edge[(i + 1) % count], edge[i], color, mat);
}

static double blade_width(LeafOutline o, double t) {
    if (t < o.lower) return o.lower_width * t / o.lower;
    if (t < o.upper)
        return o.lower_width + (o.upper_width - o.lower_width) * (t - o.lower) / (o.upper - o.lower);
    return o.upper_width + (o.tip_width - o.upper_width) * (t - o.upper) / (1.0 - o.upper);
}

static void lobed_leaf(LpBuilder *b, const LeafFrame *f, LeafOutline outline,
                       unsigned lobes, LpRgb color, int mat) {
    double left[3], right[3];
    /* 裂片交替缩窄生成羽裂叶 */
    for (unsigned i = 1; i < lobes; i++) {
        double t = (double)i / (double)lobes;
        double w = blade_width(outline, t) * (i % 2 ? 1.0 : .37);
        double next_left[3], next_right[3];
        double roll = f->width * .09 * w * sin(t * PART_TAU * .5);
        leaf_point(f, t, -w, roll, next_left);
        leaf_point(f, t, w, -roll, next_right);
        if (i == 1)
            qlcg_lp_triangle(b, f->at, next_right, next_left, color, mat);
        else
            qlcg_lp_quad(b, left, right, next_right, next_left, color, mat);
        for (int axis = 0; axis < 3; axis++) {
            left[axis] = next_left[axis];
            right[axis] = next_right[axis];
        }
    }
    double tip[3];
    leaf_point(f, 1.0, 0.0, 0.0, tip);
    qlcg_lp_triangle(b, left, right, tip, color, mat);
}

static void ribbon(LpBuilder *b, const LeafFrame *f, LpRgb color, LpRgb rib, int mat) {
    static const double stations[] = { 0.0, .19, .41, .64, .84 };
    double previous[3][3];
    double roll = sin(f->dx * 3.1 + f->dz * 2.2 + f->at[0] * 7.3 + f->at[2] * 5.7);
    LpRgb shaded = rib.r >= 0.0 ? qlcg_lp_mix(color, rib, .32) : color;
    shaded.wind = color.wind;
    for (int i = 0; i < 5; i++) {
        double t = stations[i];
        double w = 1.0 - .62 * t;
        double twist = f->width * .26 * t * w * roll;
        double section[3][3];
        leaf_point(f, t, -w, twist, section[0]);
        leaf_point(f, t, 0.0, f->width * .13 * w, section[1]);
        leaf_point(f, t, w, -twist, section[2]);
        if (i) {
            for (int j = 0; j < 2; j++)
                qlcg_lp_quad(b, previous[j], previous[j + 1], section[j + 1], section[j], j ? shaded : color, mat);
        }
        for (int j = 0; j < 3; j++)
            for (int axis = 0; axis < 3; axis++)
                previous[j][axis] = section[j][axis];
    }
    double tip[3];
    leaf_point(f, 1.0, 0.0, 0.0, tip);
    qlcg_lp_triangle(b, previous[0], previous[1], tip, color, mat);
    qlcg_lp_triangle(b, previous[1], previous[2], tip, shaded, mat);
}

void qlcg_part_blade(LpBuilder *b, const double at[3], double bearing, double length,
                     double width, double rise, double droop, LpRgb color, LpRgb rib, int mat) {
    int first = b->count;
    if (length <= 0.0 || width <= 0.0) return;
    LeafFrame f = { { at[0], at[1], at[2] }, cos(bearing), sin(bearing), length, width,
                    2.0 * rise, droop + rise };
    ribbon(b, &f, color, rib, mat);
    qlcg_lp_plant_part(b, first, mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_LEAF, at, NULL, length);
}

static void round_leaf(LpBuilder *b, const double at[3], double radius, double bearing,
                       double rise, double rim_height, int notch, LpRgb color, LpRgb vein, int mat);

void qlcg_part_frond_segment(LpBuilder *b, const double from[3], const double to[3],
                             double bearing, double width, double end_width, LpRgb color,
                             double midpoint[3]) {
    double x = -sin(bearing), z = cos(bearing);
    double ridge[3] = {(from[0] + to[0]) * .5, (from[1] + to[1]) * .5 + width * .35,
                      (from[2] + to[2]) * .5};
    double first_left[3] = {from[0] - x * width, from[1], from[2] - z * width};
    double first_right[3] = {from[0] + x * width, from[1], from[2] + z * width};
    double ridge_left[3] = {ridge[0] - x * width * .8, ridge[1], ridge[2] - z * width * .8};
    double ridge_right[3] = {ridge[0] + x * width * .8, ridge[1], ridge[2] + z * width * .8};
    double end_left[3] = {to[0] - x * end_width, to[1], to[2] - z * end_width};
    double end_right[3] = {to[0] + x * end_width, to[1], to[2] + z * end_width};
    int first = b->count;
    qlcg_lp_quad(b, first_left, first_right, ridge_right, ridge_left, color, LP_MAT_SOLID);
    qlcg_lp_quad(b, ridge_left, ridge_right, end_right, end_left, color, LP_MAT_SOLID);
    LpPlantInstance *part = qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, from, to, width * 2);
    if (part) {
        for (int i = 0; i < 3; ++i) part->ports[2][i] = ridge[i];
        part->port_count = 3;
    }
    if (midpoint) {
        for (int i = 0; i < 3; i++) midpoint[i] = ridge[i];
    }
}

void qlcg_part_leaf(LpBuilder *b, PlantLeafShape shape, unsigned lobes, const double at[3],
                    double bearing, double length, double width, double rise, double droop,
                    LpRgb color, int mat) {
    int first = b->count;
    if (length <= 0.0 || width <= 0.0) return;
    LeafFrame f = { { at[0], at[1], at[2] }, cos(bearing), sin(bearing), length, width,
                    rise, droop };
    if (shape == LEAF_BLADE) {
        qlcg_part_blade(b, at, bearing, length, width, rise, droop, color, color, mat);
        return;
    }
    if (shape == LEAF_PAD) {
        round_leaf(b, at, width * .5, bearing, rise - droop, 0.0, 0, color, color, mat);
        qlcg_lp_plant_part(b, first, mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_LEAF, at, NULL, length);
        return;
    }
    if (shape == LEAF_FAN && !(lobes == 3 || lobes == 5 || lobes == 7)) {
        static const double fan[][2] = {
            {0, 0}, {.49, -1}, {.83, -.89}, {1, -.45},
            {.82, 0}, {1, .45}, {.83, .89}, {.49, 1}
        };
        leaf_outline(b, &f, fan, 8, .44, color, mat);
        qlcg_lp_plant_part(b, first, mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_LEAF, at, NULL, length);
        return;
    }
    if ((unsigned)shape > LEAF_OBOVATE) return;
    LeafOutline o = shape == LEAF_FAN ? (LeafOutline){ .43, .83, 1.0, .95, 0.0 } : outlines[shape];
    if (lobes == 3 || lobes == 5 || lobes == 7) {
        lobed_leaf(b, &f, o, lobes, color, mat);
        qlcg_lp_plant_part(b, first, mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_LEAF, at, NULL, length);
        return;
    }
    double contour[8][2] = {
        {0, 0}, {o.lower, -o.lower_width}, {o.upper, -o.upper_width},
        {1, -o.tip_width}, {1, o.tip_width}, {o.upper, o.upper_width},
        {o.lower, o.lower_width}
    };
    int count = 7;
    if (o.tip_width == 0.0) {
        contour[4][0] = o.upper;
        contour[4][1] = o.upper_width;
        contour[5][0] = o.lower;
        contour[5][1] = o.lower_width;
        count = 6;
    }
    if (shape == LEAF_HEART) {
        contour[1][0] = -.06;
        contour[count - 1][0] = -.06;
    }
    leaf_outline(b, &f, contour, count, .47, color, mat);
    qlcg_lp_plant_part(b, first, mat == LP_MAT_BLOOM ? LP_ORGAN_PETAL : LP_ORGAN_LEAF, at, NULL, length);
}

void qlcg_part_center(LpBuilder *b, PlantCenterKind kind, const double at[3],
                      double radius, double height, LpRgb color, int mat) {
    int first = b->count;
    if (radius <= 0.0 || height <= 0.0) return;
    double rim[6][3], lower[6][3], tip[3] = { at[0], at[1] + height, at[2] };
    int count = kind == CENTER_CONE || kind == CENTER_CUP ? 6 : 4;
    double rim_y = kind == CENTER_DOME ? .58 : 1.0;
    double rim_radius = kind == CENTER_DOME ? .76 : 1.0;
    for (int i = 0; i < count; i++) {
        double a = PART_TAU * (i + .5) / count;
        double x = cos(a) * radius, z = sin(a) * radius;
        lower[i][0] = at[0] + x;
        lower[i][1] = at[1];
        lower[i][2] = at[2] + z;
        rim[i][0] = at[0] + x * rim_radius;
        rim[i][1] = at[1] + height * rim_y;
        rim[i][2] = at[2] + z * rim_radius;
    }
    if (kind == CENTER_CUP) tip[1] = at[1] + height * .36;
    for (int i = 0; i < count; i++) {
        int next = (i + 1) % count;
        if (kind == CENTER_CONE) {
            qlcg_lp_triangle(b, lower[i], tip, lower[next], color, mat);
        } else {
            if (kind == CENTER_CUP)
                qlcg_lp_triangle(b, at, rim[i], rim[next], color, mat);
            else
                qlcg_lp_quad(b, lower[i], rim[i], rim[next], lower[next], color, mat);
            qlcg_lp_triangle(b, tip, rim[next], rim[i], color, mat);
        }
    }
    qlcg_lp_plant_part(b, first, mat == LP_MAT_FRUIT ? LP_ORGAN_FRUIT : LP_ORGAN_CENTER, at, NULL, radius);
}

static void round_leaf(LpBuilder *b, const double at[3], double radius, double bearing,
                       double rise, double rim_height, int notch, LpRgb color, LpRgb vein, int mat) {
    enum { SECTORS = 8 };
    if (radius <= 0.0) return;
    int sectors = rim_height > 0.0 ? 6 : SECTORS;
    double gap = notch ? .62 : 0.0;
    double arc = PART_TAU - gap;
    double skin[SECTORS + 1][3], lip[SECTORS + 1][3];
    LpRgb shade = qlcg_lp_mix(color, vein, .18);
    LpRgb edge = qlcg_lp_deepen(color, .12);
    shade.wind = edge.wind = color.wind;
    for (int i = 0; i <= sectors; i++) {
        double a = bearing + gap * .5 + arc * i / sectors;
        double x = cos(a) * radius, z = sin(a) * radius;
        skin[i][0] = at[0] + x;
        skin[i][1] = at[1] + rise;
        skin[i][2] = at[2] + z;
        lip[i][0] = at[0] + x * 1.02;
        lip[i][1] = at[1] + rim_height;
        lip[i][2] = at[2] + z * 1.02;
    }
    for (int i = 0; i < sectors; i++) {
        qlcg_lp_triangle(b, at, skin[i + 1], skin[i], i % 2 ? shade : color, mat);
        if (rim_height > 0.0)
            qlcg_lp_quad(b, skin[i], lip[i], lip[i + 1], skin[i + 1], edge, mat);
    }
}

void qlcg_part_lotus_leaf(LpBuilder *b, const double at[3], double radius,
                          double rise, double bearing, LpRgb leaf, LpRgb vein) {
    int first = b->count;
    enum { INNER = 3, OUTER = 12 };
    if (radius <= 0.0 || rise <= 0.0) return;
    double trough[INNER][3], edge[OUTER][3];
    for (int i = 0; i < OUTER; i++) {
        double a = bearing + PART_TAU * i / OUTER;
        double ripple = i % 2 ? 1.0 : -1.0;
        double extent = radius * (1.0 + .04 * ripple);
        double x = cos(a), z = sin(a);
        edge[i][0] = at[0] + x * extent;
        edge[i][1] = at[1] + rise * (1.0 + .22 * ripple);
        edge[i][2] = at[2] + z * extent;
        if (i % 4 == 0) {
            trough[i / 4][0] = at[0] + x * radius * .43;
            trough[i / 4][1] = at[1] + rise * .16;
            trough[i / 4][2] = at[2] + z * radius * .43;
        }
    }
    LpRgb shaded = qlcg_lp_mix(leaf, vein, .14);
    shaded.wind = leaf.wind;
    for (int i = 0; i < INNER; i++) {
        int next = (i + 1) % INNER;
        int start = i * 4;
        qlcg_lp_triangle(b, at, trough[next], trough[i], shaded, LP_MAT_SOLID);
        for (int j = 0; j < 4; j++) {
            int a = start + j, z = (a + 1) % OUTER;
            const double *inside = j < 2 ? trough[i] : trough[next];
            qlcg_lp_triangle(b, inside, edge[z], edge[a], j % 2 ? leaf : shaded, LP_MAT_SOLID);
        }
        qlcg_lp_triangle(b, trough[i], trough[next], edge[start + 2], leaf, LP_MAT_SOLID);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, at, NULL, radius);
}

void qlcg_part_pad(LpBuilder *b, const double at[3], double radius, double bearing,
                   double rim_height, int notch, LpRgb color, LpRgb vein, int mat) {
    int first = b->count;
    double rise = notch || rim_height > 0.0 ? 0.0 : radius * .17;
    round_leaf(b, at, radius, bearing, rise, rim_height, notch, color, vein, mat);
    qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, at, NULL, radius);
}

static void trumpet(LpBuilder *b, const double at[3], double a, double size, LpRgb color) {
    double c = cos(a), s = sin(a);
    double throat[5][3], rim[10][3];
    LpRgb cream = qlcg_lp_hex("#fff0d6", 255, 240, 214);
    LpRgb pale = qlcg_lp_mix(color, cream, .43);
    for (int i = 0; i < 10; i++) {
        double phi = PART_TAU*i/10, lateral = cos(phi), vertical = sin(phi);
        double radius = size*(i % 2 ? .91 : 1.05);
        double forward = size*(i % 2 ? .91 : 1.0);
        if (i % 2 == 0) {
            double *inner = throat[i/2];
            inner[0] = at[0] + size*(.29*c - .29*s*lateral - .22*c*vertical);
            inner[1] = at[1] + size*(.28 + .23*vertical);
            inner[2] = at[2] + size*(.29*s + .29*c*lateral - .22*s*vertical);
        }
        rim[i][0] = at[0] + forward*c + radius*(-s*lateral - .70*c*vertical);
        rim[i][1] = at[1] + forward*.97 + radius*.71*vertical;
        rim[i][2] = at[2] + forward*s + radius*(c*lateral - .70*s*vertical);
    }
    for (int i = 0; i < 5; i++) {
        int j = (i+1)%5;
        const double *crest = rim[2*i], *valley = rim[2*i+1];
        qlcg_lp_triangle(b, at, throat[i], throat[j], cream, LP_MAT_BLOOM);
        qlcg_lp_triangle(b, throat[i], crest, valley, color, LP_MAT_BLOOM);
        qlcg_lp_triangle(b, throat[j], valley, rim[2*j], color, LP_MAT_BLOOM);
        qlcg_lp_triangle(b, throat[i], valley, throat[j], pale, LP_MAT_BLOOM);
    }
}

static void honeysuckle_bell(LpBuilder *b, const double base[3], double a, double size, LpRgb color) {
    enum { SIDES = 8 };
    double inner[SIDES][3], rim[SIDES][3];
    double x = cos(a), z = sin(a);
    LpRgb throat = qlcg_lp_mix(color, qlcg_lp_rgb(226, 158, 62), .56);
    for (int i = 0; i < SIDES; i++) {
        double phi = PART_TAU * i / SIDES;
        double u = cos(phi), v = sin(phi);
        double lip = i % 2 == 0 ? .83 : .72;
        inner[i][0] = base[0] + size * (.57 * x - .21 * z * u - .12 * x * v);
        inner[i][1] = base[1] + size * (.41 + .17 * v);
        inner[i][2] = base[2] + size * (.57 * z + .21 * x * u - .12 * z * v);
        rim[i][0] = base[0] + size * (1.17 * x - lip * z * u - .56 * lip * x * v);
        rim[i][1] = base[1] + size * (.79 + .83 * lip * v);
        rim[i][2] = base[2] + size * (1.17 * z + lip * x * u - .56 * lip * z * v);
    }
    for (int i = 0; i < SIDES; i++) {
        int j = (i + 1) % SIDES;
        qlcg_lp_triangle(b, base, inner[i], inner[j], throat, LP_MAT_BLOOM);
        qlcg_lp_quad(b, inner[i], rim[i], rim[j], inner[j],
                    i % 2 == 0 ? color : qlcg_lp_lighten(color, .09), LP_MAT_BLOOM);
    }
}

void qlcg_part_bell(LpBuilder *b, unsigned variant, const double at[3],
                    double bearing, double size, LpRgb color) {
    int first = b->count;
    if (size <= 0.0) return;
    if (variant == 1)
        honeysuckle_bell(b, at, bearing, size, color);
    else
        trumpet(b, at, bearing, size, color);
    qlcg_lp_plant_part(b, first, LP_ORGAN_PETAL, at, NULL, size);
}

void qlcg_part_thallus(LpBuilder *b, const double at[3], double spread, double depth,
                      int bands, int sectors, int lobes, int cups, LpRgb thallus,
                      LpRgb rim, LpRgb underside) {
    int first = b->count;
    enum { BANDS = 6, SECTORS = 40 };
    if (bands < 1 || bands > BANDS || sectors < 3 || sectors > SECTORS ||
        spread <= 0.0 || depth <= 0.0) return;
    double phase = (double)lobes * .42;
    double center[3] = {at[0], at[1] + depth * .40, at[2]};
    double surface[BANDS][SECTORS][3];
    for (int i = 0; i < sectors; i++) {
        double a = PART_TAU * i / sectors + phase;
        double lobe = .73 + .16 * cos(lobes * a + phase) + .08 * sin(3.0 * a - phase);
        double length = spread * lobe * (1.0 + .06 * sin(a * 13.0 + phase));
        for (int band = 0; band < bands; band++) {
            double t = (double)(band + 1) / bands, r = length * t;
            double *v = surface[band][i];
            v[0] = at[0] + cos(a) * r;
            v[1] = at[1] + depth * (.24 + .40 * sin(8.0 * t + 4.0 * a) * t * t
                                  + .28 * (.5 + .5 * cos(lobes * a)) + .27 * t * t);
            v[2] = at[2] + sin(a) * r * .82;
        }
    }
    for (int i = 0; i < sectors; i++) {
        int j = (i + 1) % sectors;
        qlcg_lp_triangle(b, center, surface[0][j], surface[0][i], thallus, LP_MAT_SOLID);
        for (int band = 1; band < bands; band++) {
            LpRgb col = band == bands - 1 ? rim : qlcg_lp_deepen(thallus, .04 * ((i + band * 2) % 5));
            qlcg_lp_quad(b, surface[band - 1][i], surface[band - 1][j],
                         surface[band][j], surface[band][i], col, LP_MAT_SOLID);
        }
        const double *a = surface[bands - 1][i], *z = surface[bands - 1][j];
        double low_a[3] = {a[0], at[1], a[2]}, low_z[3] = {z[0], at[1], z[2]};
        qlcg_lp_quad(b, a, z, low_z, low_a, underside, LP_MAT_SOLID);
    }
    LpRgb disc = qlcg_lp_rgb(117, 71, 44);
    for (int cup = 0; cup < cups; cup++) {
        int band = bands >= 4 ? 2 + cup % 2 : bands - 1;
        const double *base = surface[band][(cup * 7 + 2) % sectors];
        qlcg_part_center(b, CENTER_CUP, base, spread * (.036 + .008 * (cup % 3)),
                         depth * .31, qlcg_lp_mix(rim, disc, .55), LP_MAT_SOLID);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, at, NULL, spread);
}

void qlcg_part_rosette_leaf(LpBuilder *b, const double start[3], double a,
                         double length, double width, double lift, double curl, LpRgb color) {
    int first = b->count;
    double dx = cos(a), dz = sin(a);
    double section[3][3][3];
    for (int i = 0; i < 3; i++) {
        double t = i == 0 ? 0 : i == 1 ? .30 : .68;
        double half = width * (i == 0 ? .23 : i == 1 ? .50 : .31);
        double x = start[0] + dx * length * t, z = start[2] + dz * length * t;
        double y = start[1] + lift * t * (2 - t) - curl * t * t;
        double left[3] = {x - dz * half, y, z + dx * half};
        double ridge[3] = {x, y + half * .36, z};
        double right[3] = {x + dz * half, y, z - dx * half};
        for (int axis = 0; axis < 3; axis++) {
            section[i][0][axis] = left[axis];
            section[i][1][axis] = ridge[axis];
            section[i][2][axis] = right[axis];
        }
    }
    double tip[3] = {start[0] + dx * length, start[1] + lift - curl, start[2] + dz * length};
    for (int side = 0; side < 2; side++) {
        LpRgb shade = side ? qlcg_lp_deepen(color, .23 * .48) : color;
        for (int i = 0; i < 2; i++)
            qlcg_lp_quad(b, section[i][side], section[i][side + 1],
                         section[i + 1][side + 1], section[i + 1][side], shade, LP_MAT_SOLID);
        qlcg_lp_triangle(b, section[2][side], section[2][side + 1], tip, shade, LP_MAT_SOLID);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_LEAF, start, NULL, length);
}
