#include "plant_parts.h"

#include <math.h>

#define FRUIT_TAU 6.2831853071795864769

/* 单位果实坐标，末步施加朝向缩放 */
typedef struct {
    const double *at;
    double rx, ry, rz, cosine, sine;
    LpRgb skin;
    int mat;
} FruitFrame;

static void fruit_point(const FruitFrame *f, double x, double y, double z, double p[3]) {
    x *= f->rx;
    z *= f->rz;
    p[0] = f->at[0] + x * f->cosine - z * f->sine;
    p[1] = f->at[1] + y * f->ry;
    p[2] = f->at[2] + x * f->sine + z * f->cosine;
}

typedef struct {
    int sides;
    double waist, width, depth, tip_y, base_y, tip_x, base_x, rib;
} FruitOutline;

/* 单环双极构型，奇偶瓣凹槽 */
static void single_ring(LpBuilder *b, const FruitFrame *f, const FruitOutline *shape) {
    double ring[6][3], top[3], bottom[3];
    fruit_point(f, shape->tip_x, shape->tip_y, 0, top);
    fruit_point(f, shape->base_x, shape->base_y, 0, bottom);
    for (int i = 0; i < shape->sides; ++i) {
        double a = FRUIT_TAU * i / shape->sides;
        double radial = (i % 2) ? 1.0 - shape->rib : 1.0;
        fruit_point(f, radial * shape->width * cos(a), shape->waist,
                    radial * shape->depth * sin(a), ring[i]);
    }
    for (int i = 0; i < shape->sides; ++i) {
        int next = (i + 1) % shape->sides;
        qlcg_lp_triangle(b, ring[i], top, ring[next], f->skin, f->mat);
        qlcg_lp_triangle(b, ring[i], ring[next], bottom, f->skin, f->mat);
    }
}

/* 错位双三角环构造肩颈缝线 */
typedef struct {
    double low_y, low_r, low_x, high_y, high_r, high_x, twist, depth, base_x, tip_x;
} FruitSections;

static void paired_rings(LpBuilder *b, const FruitFrame *f, const FruitSections *s) {
    double low[3][3], high[3][3], bottom[3], top[3];
    fruit_point(f, s->base_x, -1, 0, bottom);
    fruit_point(f, s->tip_x, 1, 0, top);
    for (int i = 0; i < 3; ++i) {
        double a = FRUIT_TAU * i / 3;
        fruit_point(f, s->low_x + s->low_r * cos(a), s->low_y,
                    s->depth * s->low_r * sin(a), low[i]);
        fruit_point(f, s->high_x + s->high_r * cos(a + s->twist), s->high_y,
                    s->depth * s->high_r * sin(a + s->twist), high[i]);
    }
    for (int i = 0; i < 3; ++i) {
        int next = (i + 1) % 3;
        qlcg_lp_triangle(b, low[i], low[next], bottom, f->skin, f->mat);
        qlcg_lp_triangle(b, low[i], high[i], low[next], f->skin, f->mat);
        qlcg_lp_triangle(b, low[next], high[i], high[next], f->skin, f->mat);
        qlcg_lp_triangle(b, high[i], top, high[next], f->skin, f->mat);
    }
}

static void aggregate(LpBuilder *b, const FruitFrame *f, unsigned variant) {
    /* 三核果聚合体 */
    static const double clusters[3][3][4] = {
        { {-.40, .12, -.19, .65}, {.35, .21, -.22, .69}, { .03,-.23,.36,.65} },
        { {-.24, .49, -.12, .59}, {.23, .01,  .13, .65}, {-.13,-.48,.02,.53} },
        { {-.43,-.18,  .16, .62}, {.39,-.12,  .20, .63}, { .03, .32,-.28,.66} }
    };
    for (int lobe = 0; lobe < 3; ++lobe) {
        const double *p = clusters[variant % 3][lobe];
        double ring[3][3], top[3], bottom[3];
        fruit_point(f, p[0], p[1] + p[3], p[2], top);
        fruit_point(f, p[0], p[1] - p[3], p[2], bottom);
        LpRgb color = qlcg_lp_deepen(f->skin, lobe * .09);
        for (int i = 0; i < 3; ++i) {
            double a = FRUIT_TAU * (i + .28*lobe) / 3;
            fruit_point(f, p[0] + p[3]*cos(a), p[1], p[2] + p[3]*sin(a), ring[i]);
        }
        for (int i = 0; i < 3; ++i) {
            int next = (i + 1) % 3;
            qlcg_lp_triangle(b, ring[i], top, ring[next], color, f->mat);
            qlcg_lp_triangle(b, ring[i], ring[next], bottom, color, f->mat);
        }
    }
}

static void cone(LpBuilder *b, const FruitFrame *f, unsigned variant) {
    /* 错位鳞片层，上唇外翘 */
    static const struct { int sides, rows; double width, shoulder, twist; } forms[] = {
        {4, 3, .82, .62, .45}, {5, 2, 1.00, .78, .48},
        {4, 3, .67, .44, .62}, {5, 2, .89, .49, .27}
    };
    unsigned v = variant % 4;
    int sides = forms[v].sides, rows = forms[v].rows;
    double rings[3][5][3], top[3], bottom[3];
    fruit_point(f, 0, 1, 0, top);
    fruit_point(f, 0, -1, 0, bottom);
    for (int row = 0; row < rows; ++row) {
        double t = (double)row / (rows - 1);
        double radius = forms[v].width * (1.0 - (1.0 - forms[v].shoulder) * t);
        for (int i = 0; i < sides; ++i) {
            double a = FRUIT_TAU * (i + row * forms[v].twist) / sides;
            fruit_point(f, radius*cos(a), -.64 + 1.15*t, radius*sin(a), rings[row][i]);
        }
    }
    for (int i = 0; i < sides; ++i) {
        int next = (i + 1) % sides;
        qlcg_lp_triangle(b, rings[0][i], rings[0][next], bottom, f->skin, f->mat);
        for (int row = 0; row < rows - 1; ++row) {
            double (*low)[3] = rings[row], (*high)[3] = rings[row+1];
            qlcg_lp_triangle(b, low[i], high[i], low[next], f->skin, f->mat);
            qlcg_lp_triangle(b, low[next], high[i], high[next], f->skin, f->mat);
        }
        double (*last)[3] = rings[rows - 1];
        qlcg_lp_triangle(b, last[i], top, last[next], f->skin, f->mat);
        int row = 1 + (i % (rows - 1));
        double a = FRUIT_TAU * (i + .5 + row*forms[v].twist) / sides;
        double y = -.64 + 1.15*row/(rows-1);
        double lip[3];
        fruit_point(f, forms[v].width*1.13*cos(a), y-.35,
                    forms[v].width*1.13*sin(a), lip);
        qlcg_lp_triangle(b, rings[row][i], rings[row][next], lip,
                         qlcg_lp_lighten(f->skin, .10), f->mat);
    }
}

/* 垂挂瓜果轮廓，腰缩或弯曲 */
void qlcg_part_gourd(LpBuilder *b, unsigned variant, const double at[3], double length,
                     double bearing, LpRgb color, int simple) {
    int first = b->count;
    if (!(length > 0)) return;
    static const double cucumber[][2] = {{.14,.14}, {.80,.15}};
    static const double bottle[][2] = {{.15,.19}, {.40,.095}, {.73,.30}};
    const double (*profile)[2] = variant ? bottle : cucumber;
    int rows = variant ? 3 : 2, sides = simple ? 3 : 4;
    double bend = variant ? .025 : .22;
    FruitFrame f = {at,length,length,length,cos(bearing),sin(bearing),color,LP_MAT_FRUIT};
    double rings[3][4][3], tip[3];
    fruit_point(&f, bend, -1, 0, tip);
    for (int j = 0; j < rows; ++j) {
        double t = profile[j][0], radius = profile[j][1];
        for (int i = 0; i < sides; ++i) {
            double a = FRUIT_TAU * i / sides;
            fruit_point(&f, bend*t*t + radius*cos(a), -t, radius*sin(a), rings[j][i]);
        }
    }
    for (int i = 0; i < sides; ++i) {
        int next = (i + 1) % sides;
        qlcg_lp_triangle(b, rings[0][i], at, rings[0][next], color, LP_MAT_FRUIT);
        for (int j = 1; j < rows; ++j)
            qlcg_lp_quad(b, rings[j][i], rings[j-1][i], rings[j-1][next],
                         rings[j][next], color, LP_MAT_FRUIT);
        qlcg_lp_triangle(b, rings[rows-1][i], rings[rows-1][next], tip, color, LP_MAT_FRUIT);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_FRUIT, at, NULL, length*.30);
}

void qlcg_part_lotus_pod(LpBuilder *b, const double at[3], double radius, double height,
                        double bearing, LpRgb color, int mat) {
    int first = b->count;
    if (!(radius > 0 && height > 0)) return;
    FruitFrame f = {at,radius,height,radius,cos(bearing),sin(bearing),color,mat};
    double rim[5][3], top[3] = {at[0], at[1]+height, at[2]};
    for (int i = 0; i < 5; ++i) {
        double a = FRUIT_TAU * i / 5;
        fruit_point(&f, cos(a), 1, sin(a), rim[i]);
    }
    for (int i = 0; i < 5; ++i) {
        int next = (i + 1) % 5;
        qlcg_lp_triangle(b, rim[i], rim[next], at, color, mat);
        qlcg_lp_triangle(b, rim[i], top, rim[next], qlcg_lp_lighten(color, .08), mat);
    }
    /* 莲蓬顶面七孔 */
    for (int i = 0; i < 7; ++i) {
        double a = FRUIT_TAU * i / 6, distance = i == 6 ? 0 : .55;
        double x = distance * cos(a), z = distance * sin(a), pit[3][3];
        for (int k = 0; k < 3; ++k) {
            double d = a - FRUIT_TAU * k / 3;
            fruit_point(&f, x + .175*cos(d), 1.008, z + .175*sin(d), pit[k]);
        }
        qlcg_lp_triangle(b, pit[0], pit[1], pit[2], qlcg_lp_deepen(color, .72), mat);
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_FRUIT, at, NULL, radius);
}

void qlcg_part_fruit(LpBuilder *b, PlantFruitKind kind, unsigned variant, const double at[3],
                     double rx, double ry, double rz, double bearing, LpRgb color, int mat) {
    int first = b->count;
    if (!(rx > 0 && ry > 0 && rz > 0)) return;
    FruitFrame f = {at, rx, ry, rz, cos(bearing), sin(bearing), color, mat};
    static const FruitOutline berries[] = {
        {4,  .00, 1.0, 1.0, 1.00,-1.00, .00, .00, 0},
        {4, -.16, 1.0, .97,  .84, -.81, .09, .00, 0},
        {4,  .19, .93, 1.0,  .96,-1.04, .01,-.13, 0}
    };
    static const FruitSections drupes[] = {
        {-.46,.82,-.04, .41, .96, .06, .64,.95, .13,-.07},
        {-.38,.62, .03, .30,1.00,-.05, .29,.79,-.23, .06}
    };
    static const FruitSections pods[] = {
        {-.60,.72, .20, .42, .80, .19, .10,.48,-.23,-.17},
        {-.41,.83,-.10, .39, .64, .13, .34,.38, .22, .44}
    };
    static const FruitSections pome = {-.38,1.0,0,.45,.55,.06,.57,.97,0,.11};
    static const FruitOutline capsule = {6,-.21,1,1,1,-.93,0,0,.31};
    static const FruitOutline grain = {5,-.16,.89,.54,1,-.90,.27,-.08,.06};
    switch (kind) {
    case FRUIT_BERRY:      single_ring(b, &f, &berries[variant % 3]); break;
    case FRUIT_DRUPE:      paired_rings(b, &f, &drupes[variant % 2]); break;
    case FRUIT_POD:        paired_rings(b, &f, &pods[variant % 2]); break;
    case FRUIT_POME:       paired_rings(b, &f, &pome); break;
    case FRUIT_CAPSULE:    single_ring(b, &f, &capsule); break;
    case FRUIT_GRAIN:      single_ring(b, &f, &grain); break;
    case FRUIT_AGGREGATE:  aggregate(b, &f, variant); break;
    case FRUIT_CONE:       cone(b, &f, variant); break;
    }
    qlcg_lp_plant_part(b, first, LP_ORGAN_FRUIT, at, NULL, fmax(rx, fmax(ry, rz)));
}
