#include "nong_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* 农作物季节结构 */
typedef struct {
    double height, spread, leaf_len, leaf_w, density, droop, dry;
    int bloom, fruit;
} CropSeason;

/* 农作物配色 */
typedef struct {
    LpRgb leaf, dark, stem, dry, bloom, fruit;
} CropTone;

/* 挂点集合 */
enum { CROP_FRUIT_CAPACITY = 16 };
typedef struct {
    double fruit_pts[CROP_FRUIT_CAPACITY][3];
    int fruit_count;
    double snow_pts[16][3];
    int snow_count;
} CropSockets;

/* 构建上下文 */
typedef struct {
    const PdDef *def;
    const CropProfile *p;
    const CropSeason *s;
    const CropTone *t;
    LpRng *rng;
    CropSockets *sockets;
    double h, sp;
    int season;
} CropCtx;

/* 枯草色混合 */
static LpRgb crop_dry_of(LpRgb c, double amount) {
    LpRgb straw = qlcg_lp_rgb(168.0, 138.0, 78.0);
    double t = qlcg_pa_clampd(amount, 0.0, 1.0) * 0.75;
    return qlcg_lp_deepen(qlcg_lp_mix(c, straw, t), 0.15 * amount);
}

/* 计算季节形变参数 */
static CropSeason crop_season_of(const PdDef *def, int season, const CropProfile *p) {
    int cold_level = qlcg_pa_tolerance(def, "naihan", p->cold);
    int heat_level = qlcg_pa_tolerance(def, "naire", p->heat);
    double chill = (4.0 - qlcg_pa_clampd((double)cold_level, 0.0, 4.0)) / 4.0;
    double warmth = (4.0 - qlcg_pa_clampd((double)heat_level, 0.0, 4.0)) / 4.0;
    double win = 1.0 - chill;
    double sum = 1.0 - warmth;
    double keep = qlcg_pa_clampd(p->winter_leaf, 0.02, 0.90);

    CropSeason s;
    memset(&s, 0, sizeof(s));
    s.height = 1.0;
    s.spread = 1.0;
    s.leaf_len = 1.0;
    s.leaf_w = 1.0;
    s.density = 1.0;

    if (season == PD_SEASON_SPRING) {
        s.height = 0.72 + 0.22 * chill + 0.06 * keep;
        s.spread = 0.85 + 0.12 * chill;
        s.leaf_len = 0.75 + 0.20 * chill;
        s.leaf_w = 0.85 + 0.12 * chill;
        s.density = 0.60 + 0.30 * chill + 0.10 * keep;
        s.droop = 0.08;
        s.dry = 0.04;
    } else if (season == PD_SEASON_SUMMER) {
        s.height = 1.02 - 0.10 * sum;
        s.leaf_len = 1.0 - 0.08 * sum;
        s.leaf_w = 1.0 - 0.15 * sum;
        s.density = 1.0 - 0.25 * sum;
        s.droop = 0.12 + 0.40 * sum;
        s.dry = 0.02 + 0.25 * sum;
    } else if (season == PD_SEASON_AUTUMN) {
        s.height = 0.96 - 0.06 * win;
        s.spread = 0.96 + 0.08 * win;
        s.leaf_len = 0.88 - 0.12 * win;
        s.leaf_w = 0.90 - 0.12 * win;
        s.density = 0.76 - 0.24 * win;
        s.droop = 0.20 + 0.30 * win;
        s.dry = 0.32 + 0.45 * win;
    } else if (season == PD_SEASON_WINTER) {
        double keep_w = keep * (1.0 - 0.35 * win);
        s.height = 0.65 - 0.25 * win;
        s.spread = 0.68 - 0.20 * win;
        s.leaf_len = keep_w * (0.80 - 0.15 * win);
        s.leaf_w = keep_w * (0.75 - 0.10 * win);
        s.density = keep_w * 0.75;
        s.droop = 0.30 + 0.35 * win;
        s.dry = 0.40 + 0.55 * win;
    }

    s.bloom = season == p->bloom_season;
    s.fruit = def->state == PD_STATE_FRUITING ||
              (p->produce == CROP_COIX && def->state == PD_STATE_NORMAL && season == PD_SEASON_AUTUMN);
    if (def->state == PD_STATE_FLOWERING) s.bloom = 1;
    if (s.fruit || def->state == PD_STATE_SUBADULT) s.bloom = 0;
    return s;
}

/* 作物颜色提取 */
static void crop_tones_of(const PdDef *def, const CropSeason *s, CropTone *t) {
    t->leaf = qlcg_pa_tone(def, "foliage", 1.0);
    t->dark = qlcg_pa_tone(def, "foliageDark", 1.0);
    if (pd_str(&def->palette, "barkLight", NULL)) {
        t->stem = qlcg_pa_tone(def, "barkLight", 1.0);
    } else if (pd_str(&def->palette, "sorghum", NULL)) {
        t->stem = qlcg_pa_tone(def, "sorghum", 1.0);
    } else {
        t->stem = qlcg_lp_mix(t->leaf, crop_dry_of(t->leaf, 0.45), 0.55);
        t->stem.wind = LP_WIND_BARK;
    }
    t->dry = crop_dry_of(t->leaf, 0.35 + 0.55 * s->dry);
    t->bloom = qlcg_pa_tone(def, "bloom", 1.0);
    t->fruit = qlcg_pa_tone(def, "fruit", 1.0);
}

/* 记录果实挂点 */
static void crop_record_fruit(CropCtx *c, const double pt[3]) {
    if (c->sockets->fruit_count < CROP_FRUIT_CAPACITY) {
        memcpy(c->sockets->fruit_pts[c->sockets->fruit_count++], pt, sizeof(double) * 3);
    }
}

/* 记录雪花挂点 */
static void crop_record_snow(CropCtx *c, const double pt[3]) {
    if (c->sockets->snow_count < 16) {
        memcpy(c->sockets->snow_pts[c->sockets->snow_count++], pt, sizeof(double) * 3);
    }
}

/* 直立茎段建模 */
static void crop_stem_seg(LpBuilder *b, const double p0[3], const double p1[3],
                          double r, double taper, int sides, LpRgb col) {
    qlcg_part_stem(b, STEM_HERB, (unsigned)(sides - 3), p0, p1, r, taper, 0, col);
}

static void cereal_point(double out[3], const double base[3], const double dir[2],
                         double reach, double rise, double side) {
    out[0] = base[0] + dir[0] * reach - dir[1] * side;
    out[1] = base[1] + rise;
    out[2] = base[2] + dir[1] * reach + dir[0] * side;
}

/* 秆叶在同一节点受风 */
static void cereal_stem(LpBuilder *b, const double nodes[4][3], const double dir[2],
                        double radius, LpRgb col) {
    const double radii[] = {1.0, .83, .67, .43};
    double bearing = atan2(dir[1], dir[0]);
    for (int i = 0; i < 3; i++)
        qlcg_part_stem(b, STEM_HERB, 3, nodes[i], nodes[i+1], radius*radii[i],
                       radii[i+1]/radii[i], bearing, col);
}

/* 折脊剑叶 */
static void cereal_blade(LpBuilder *b, const double root[3], double angle, double len,
                         double width, double lift, double tip_lift, LpRgb col, int rows) {
    qlcg_part_leaf(b, rows > 1 ? LEAF_BLADE : LEAF_LINEAR, 0, root, angle,
                   len, width, lift, lift - tip_lift, col, LP_MAT_SOLID);
}

/* 整穗归入单一器官实例 */
static void finish_cereal_head(LpBuilder *b, int first, const double at[3], double width, int ripe) {
    for (int i = first; i < b->count; ++i)
        b->faces[i].plant_instance = 0;
    qlcg_lp_plant_part(b, first, ripe ? LP_ORGAN_FRUIT : LP_ORGAN_PETAL, at, NULL, width);
}

/* 稻穗的弧形穗轴与垂粒 */
static void rice_panicle(LpBuilder *b, const double at[3], double angle, double size,
                         LpRgb grain, int ripe, int simple) {
    int first = b->count;
    int step = simple ? 2 : 1;
    int intervals = 4 / step;
    double dir[2] = {cos(angle), sin(angle)};
    const double reaches[] = {0, .22, .49, .76, .96};
    const double rises[] = {0, .22, ripe ? .27 : .44, ripe ? .13 : .51, ripe ? -.19 : .48};
    const double branch_nodes[] = {1.08, 1.55, 2.10, 2.53, 3.08, 3.59};
    LpRgb rachis = qlcg_lp_deepen(grain, .10);
    double axis[5][3];
    for (int i = 0; i <= intervals; i++) {
        cereal_point(axis[i], at, dir, size * reaches[i*step], size * rises[i*step], 0);
        if (i)
            qlcg_part_stem(b, STEM_HERB, 7, axis[i-1], axis[i],
                           size*(.05 - (i-1)*step*.009), i == intervals ? 0 : .8, angle, rachis);
    }
    for (int i = 0; i < 6; i += step) {
        double t = branch_nodes[i] / step;
        int segment = (int)t;
        t -= segment;
        double root[3], center[3];
        for (int k = 0; k < 3; k++)
            root[k] = axis[segment][k] + (axis[segment + 1][k] - axis[segment][k]) * t;
        double side = (i / step) % 2 ? -1.0 : 1.0;
        double yaw = angle + side * (1.23 - .13 * i);
        double husk[2] = {cos(yaw), sin(yaw)};
        double len = size * (.35 - i * .027);
        double drop = len * (ripe ? .87 : .52);
        cereal_point(center, root, husk, len*.54, -drop*.55, 0);
        qlcg_part_stem(b, STEM_HERB, 7, root, center, size*.017, 0, yaw, rachis);
        LpRgb tone = i % 2 ? grain : qlcg_lp_lighten(grain, .17);
        if (ripe)
            qlcg_part_fruit(b, FRUIT_GRAIN, 0, center, len*.32, drop*.44, len*.16, yaw,
                            tone, LP_MAT_FRUIT);
        else
            qlcg_part_leaf(b, LEAF_LANCE, 0, center, yaw, len*.55, len*.32, drop*.38,
                           0, tone, LP_MAT_BLOOM);
    }
    finish_cereal_head(b, first, at, size*.21, ripe);
}

/* 簇生分蘖的水稻 */
static void build_crop_rice(LpBuilder *b, CropCtx *c, int simple) {
    int state = c->def->state;
    int young = state == PD_STATE_SEEDLING;
    int ripe = c->s->fruit;
    int stubble = state == PD_STATE_NORMAL && c->season >= PD_SEASON_AUTUMN;
    int dry = stubble || state == PD_STATE_WITHERED;
    int stalks = simple ? (c->p->stems + 1) / 2 : c->p->stems;
    double height = c->h * c->s->height;
    double spread = c->sp * c->s->spread;
    double leaf_width = c->p->leaf_w * (.74 + .26 * c->s->leaf_w);
    double leaf_reach = c->p->leaf_len * c->p->spread_scale * (.82 + .18 * c->s->leaf_len);
    double bearing = qlcg_lp_rng_next(c->rng) * TAU;
    LpRgb color = c->t->leaf;
    LpRgb gold = qlcg_lp_mix(c->t->fruit, c->t->bloom, .34);
    if (ripe) color = qlcg_lp_mix(color, qlcg_lp_rgb(107, 142, 66), .65);
    if (dry) color = c->t->dry;
    LpRgb leaf = qlcg_lp_wind_color(color, LP_WIND_LEAF);
    LpRgb stem = qlcg_lp_mix(leaf, c->t->stem, .20);
    if (ripe) stem = qlcg_lp_mix(leaf, gold, .47);
    LpRgb head = qlcg_lp_wind_color(ripe ? gold : qlcg_lp_mix(leaf, c->t->bloom, .36), LP_WIND_LEAF);

    int fans = young ? 4 : stalks;
    int rows = dry || simple ? 1 : 3;
    for (int i = 0; i < fans; i++) {
        double angle = bearing + i * TAU / fans + .25 * qlcg_lp_rng_next(c->rng);
        double dir[2] = {cos(angle), sin(angle)};
        double rad = spread * (.075 + .08 * qlcg_lp_rng_next(c->rng));
        double root[3] = {dir[0] * rad, 0, dir[1] * rad};
        double grow = qlcg_lp_rng_next(c->rng);
        double reach = leaf_reach * (.76 + .36 * grow);
        double lift = height * (.55 + .21 * (1 - grow));
        double width = leaf_width * (.85 + .27 * grow);
        double fall = .26 + .12 * grow;
        if (state == PD_STATE_SUBADULT) { reach *= .67; width *= .73; }
        if (young) { reach = lift * (.31 + .44 * grow); width = lift * .14; fall = .08; }
        if (dry) { reach *= .40; lift *= stubble ? .19 : .45; width *= .5; fall = .53; }
        LpRgb blade = qlcg_lp_mix(leaf, c->t->dark, .16 * grow);
        cereal_blade(b, root, angle, reach, width, lift, lift * (1 - fall), blade, rows);
    }
    if (young) return;

    for (int i = 0; i < stalks; i++) {
        double angle = bearing + i * GOLDEN + .42 + .26 * qlcg_lp_rng_next(c->rng);
        double dir[2] = {cos(angle), sin(angle)};
        double reach = spread * (i == 0 ? .21 : .47 + .30 * qlcg_lp_rng_next(c->rng));
        double h = height * (i == 0 ? .99 : .73 + .23 * qlcg_lp_rng_next(c->rng));
        double rad = spread * (.043 + .057 * qlcg_lp_rng_next(c->rng));
        double nodes[4][3] = {{dir[0] * rad, 0, dir[1] * rad}};
        const double *base = nodes[0];
        if (dry) {
            h *= stubble ? (c->season == PD_SEASON_WINTER ? .12 : .21) : .37;
            cereal_point(nodes[3], base, dir, reach * .34, h, 0);
            crop_stem_seg(b, base, nodes[3], c->p->stem_r * .74, .58, 3, stem);
            continue;
        }
        cereal_point(nodes[1], base, dir, reach * .12, h * .31, 0);
        cereal_point(nodes[2], base, dir, reach * .47, h * .69, 0);
        cereal_point(nodes[3], base, dir, reach, h, 0);
        cereal_stem(b, nodes, dir, c->p->stem_r, stem);
        double length = leaf_reach * (state == PD_STATE_SUBADULT ? .38 : .64);
        double flag_lift = h * (i % 2 ? .24 : .36);
        cereal_blade(b, nodes[2], angle + (i % 2 ? -.83 : 1.12), length, leaf_width * .74,
                     flag_lift, flag_lift * .84, leaf, simple ? 1 : 2);
        if (ripe || c->s->bloom) {
            if (ripe) qlcg_lp_socket(b, nodes[3], LP_SOCKET_FRUIT_CROP);
            double size = c->p->fruit_size * (ripe ? 1.0 : .83) * c->p->height_scale;
            rice_panicle(b, nodes[3], angle + .08, size, head, ripe, simple);
        }
    }
    if (stubble && c->season == PD_SEASON_WINTER)
        crop_record_snow(c, (double[3]){0, 0, 0});
}

/* 麦穗的交错小穗与细芒 */
static void wheat_ear(LpBuilder *b, const double at[3], double angle, double size, LpRgb grain,
                      int ripe) {
    double dir[2] = {cos(angle), sin(angle)};
    double core[3];
    cereal_point(core, at, dir, size*.04, size*.46, 0);
    if (ripe)
        qlcg_part_fruit(b, FRUIT_GRAIN, 0, core, size*.157, size*.50, size*.157,
                        angle, grain, LP_MAT_FRUIT);
    else
        qlcg_part_stem(b, STEM_HERB, 7, at, core, size*.10, .28, angle, grain);
    LpRgb glume = qlcg_lp_lighten(grain, .22);
    LpRgb awn = qlcg_lp_lighten(grain, .40);
    for (int tier = 0; tier < 3; tier++) {
        double y = .045 + tier*.23;
        double width = size*(1 - tier*.12);
        for (int i = 0; i < 2; i++) {
            double turn = angle + tier*PI/3 + i*PI;
            double radial[2] = {cos(turn), sin(turn)}, root[3], tip[3], point[3];
            cereal_point(root, at, dir, size*.10*y, size*(y+i*.05), 0);
            cereal_point(tip, root, radial, width*.123, size*(.46 - tier*.055), 0);
            qlcg_part_leaf(b, LEAF_LANCE, 0, root, turn, width*.21, width*.252,
                           size*(.46 - tier*.055), 0, glume, ripe ? LP_MAT_SOLID : LP_MAT_BLOOM);
            if (tier) {
                cereal_point(point, tip, radial, size*(.12 + .022*i), size*(.41 + .03*tier), 0);
                qlcg_part_stem(b, STEM_HERB, 7, tip, point, width*.012, 0, turn, awn);
            }
        }
    }
}

static void build_crop_wheat(LpBuilder *b, CropCtx *c, int simple) {
    int ripe = c->s->fruit;
    int seedling = c->def->state == PD_STATE_SEEDLING;
    int withered = c->def->state == PD_STATE_WITHERED;
    int stubble = c->def->state == PD_STATE_NORMAL && c->season >= PD_SEASON_AUTUMN;
    int stalks = simple ? (c->p->stems + 1) / 2 : c->p->stems;
    if (seedling) stalks = (stalks + 2) / 2;
    double h = c->h * c->s->height;
    double spread = c->sp * c->s->spread;
    LpRgb gold = qlcg_lp_mix(c->t->fruit, c->t->bloom, .27);
    gold = qlcg_lp_mix(gold, qlcg_lp_rgb(232, 171, 104), .43);
    LpRgb straw = qlcg_lp_mix(c->t->dry, gold, .77);
    LpRgb foliage = qlcg_lp_wind_color(c->t->leaf, LP_WIND_LEAF);
    LpRgb stem = qlcg_lp_wind_color(qlcg_lp_mix(c->t->stem, foliage, .54), LP_WIND_LEAF);
    LpRgb head = qlcg_lp_wind_color(ripe ? gold : qlcg_lp_mix(foliage, c->t->bloom, .42), LP_WIND_LEAF);
    if (ripe) {
        foliage = qlcg_lp_mix(foliage, straw, .86);
        stem = qlcg_lp_mix(stem, straw, .90);
    }
    if (stubble || withered) foliage = stem = qlcg_lp_wind_color(c->t->dry, LP_WIND_LEAF);
    for (int i = 0; i < stalks; i++) {
        double angle = i * GOLDEN + qlcg_lp_rng_next(c->rng) * .48;
        double rad = spread * (.10 + qlcg_lp_rng_next(c->rng) * .44);
        double height = h * (.79 + .23 * qlcg_lp_rng_next(c->rng));
        double lean = spread * .16 * (.67 + .66 * qlcg_lp_rng_next(c->rng));
        double dir[2] = {cos(angle), sin(angle)};
        double nodes[4][3] = {{dir[0] * rad, 0, dir[1] * rad}};
        const double *base = nodes[0];
        if (seedling) {
            double len = height * .49;
            cereal_blade(b, base, angle, len, height * .11, height * .83, height * .95, foliage, 2);
            continue;
        }
        if (stubble || withered) {
            height *= withered ? .45 : c->season == PD_SEASON_AUTUMN ? .23 : .16;
            lean *= withered ? .9 : .32;
        }
        cereal_point(nodes[1], base, dir, lean * .23, height * .23, 0);
        cereal_point(nodes[2], base, dir, lean * .56, height * .56, 0);
        cereal_point(nodes[3], base, dir, lean, height, 0);
        if (stubble || withered)
            crop_stem_seg(b, base, nodes[3], c->p->stem_r, stubble ? .76 : .49, 3, stem);
        else
            cereal_stem(b, nodes, dir, c->p->stem_r, stem);
        int leaves = stubble || withered || simple ? 1 : 2;
        for (int j = 0; j < leaves; j++) {
            double len = c->p->leaf_len * (j ? .74 : 1.0) * (.78 + .22 * c->s->leaf_len);
            double width = c->p->leaf_w * (j ? .81 : 1.0) * (.65 + .35 * c->s->leaf_w);
            if (c->def->state == PD_STATE_SUBADULT) { len *= .65; width *= .74; }
            if (stubble || withered) { len *= .49; width *= .61; }
            double lift = len * .74;
            double end = lift - len * .23;
            if (stubble || withered) { lift *= .32; end = -height * .13; }
            LpRgb color = j ? qlcg_lp_lighten(foliage, .12) : foliage;
            int rows = !simple && !j && !stubble && !withered ? 2 : 1;
            cereal_blade(b, nodes[j + 1], angle + (j ? 2.08 : -.33), len, width, lift, end, color, rows);
        }
        if (ripe || (!withered && c->s->bloom)) {
            if (ripe) qlcg_lp_socket(b, nodes[3], LP_SOCKET_FRUIT_CROP);
            double size = c->p->fruit_size * (ripe ? 1.0 : .78) * c->p->height_scale;
            wheat_ear(b, nodes[3], angle, size, head, ripe);
        }
        if (stubble && c->season == PD_SEASON_WINTER && i == 0) crop_record_snow(c, base);
    }
}

static void crop_between(double p[3], const double a[3], const double b[3], double t) {
    for (int k = 0; k < 3; k++) p[k] = a[k] + (b[k] - a[k]) * t;
}

static LpRgb crop_leaf_tone(const CropCtx *c) {
    LpRgb color = qlcg_lp_wind_color(c->t->leaf, LP_WIND_LEAF);
    return qlcg_lp_mix(color, c->t->dry, c->s->dry * .30);
}

static void crop_berry(LpBuilder *b, const double at[3], double x, double y, double z,
                       int sides, double angle, LpRgb color, int mat) {
    PlantFruitKind kind = y > 1.38*x ? FRUIT_CAPSULE : FRUIT_BERRY;
    qlcg_part_fruit(b, kind, (unsigned)(sides - 3), at, x, y, z, angle, color, mat);
}

/* 锥度变化的连环截面 */
static void crop_rings(LpBuilder *b, const double centers[][3], const double radius[],
                       int count, int sides, double angle, const LpRgb colors[], int mat) {
    for (int i = 0; i < count - 1; i++)
        qlcg_part_stem_mat(b, sides >= 5 ? STEM_TRUNK : STEM_HERB, (unsigned)(sides - 3),
                           centers[i], centers[i+1], radius[i], radius[i+1]/radius[i],
                           angle, colors[i], mat);
}

typedef enum { LEAF_OVAL, LEAF_TOOTH, LEAF_THREE, LEAF_LYRE } FieldLeaf;

static void crop_outline(LpBuilder *b, const double root[3], double angle,
                         double len, double width, double lift, LpRgb col, FieldLeaf shape) {
    static const PlantLeafShape outlines[] = {LEAF_OVATE, LEAF_OVATE, LEAF_HEART, LEAF_OBOVATE};
    static const unsigned lobes[] = {0, 7, 3, 5};
    qlcg_part_leaf(b, outlines[shape], lobes[shape], root, angle,
                   len, width, lift, 0, col, LP_MAT_SOLID);
}

/* 细枝和花梗 */
static void crop_twig(LpBuilder *b, const double a[3], const double tip[3],
                      double angle, double width, LpRgb col) {
    qlcg_part_stem(b, STEM_HERB, 7, a, tip, width, 0, angle, col);
}

static void crop_petal(LpBuilder *b, const double root[3], double angle, double len,
                       double width, double lift, LpRgb color, int mat) {
    qlcg_part_leaf(b, mat == LP_MAT_BLOOM ? LEAF_OBOVATE : LEAF_LANCE, 0, root, angle,
                   len, width, lift, 0, color, mat);
}

static void crop_corolla(LpBuilder *b, const double root[3], double angle, double size,
                         int petals, LpRgb color, double cup) {
    LpRgb pale = qlcg_lp_lighten(color, .22);
    unsigned first = b->plant_instance_count;
    for (int i = 0; i < petals; i++) {
        double a = angle + i * TAU / petals;
        double tilt = .23 * cos(i * TAU / petals);
        crop_petal(b, root, a, size, size * .88, size * (cup + tilt),
                   i % 2 ? color : pale, LP_MAT_BLOOM);
    }
    qlcg_lp_flower_group(b, first);
}

static void crop_umbel(LpBuilder *b, const double root[3], double angle, double size,
                       int rays, int flat, LpRgb stem, LpRgb flower, int ripe) {
    for (int i = 0; i < rays; i++) {
        double a = angle + i * GOLDEN;
        double dir[2] = {cos(a), sin(a)}, at[3];
        double r = size * (.37 + .51 * (i % 3) / 2.0);
        double up = size * (flat ? .52 + .048 * (i % 2) : .62 + .31 * cos(i * 1.37));
        cereal_point(at, root, dir, r, up, 0);
        crop_twig(b, root, at, a, .026 * size, stem);
        if (ripe)
            crop_berry(b, at, size * .17, size * .22, size * .17, 3, a, flower, LP_MAT_FRUIT);
        else
            crop_corolla(b, at, a, size * (flat ? .31 : .37), 3, flower, .32);
    }
}

static void crop_pod(LpBuilder *b, const double root[3], double angle, double len,
                     double width, double fall, LpRgb col) {
    double dir[2] = {cos(angle), sin(angle)}, middle[3];
    cereal_point(middle, root, dir, len*.50, fall*.50, 0);
    /* 豆荚以中心绘制，近株端贴根 */
    qlcg_part_fruit(b, FRUIT_POD, 1, middle, len*.5, fmax(width*.33, fabs(fall)*.5),
                    width*.5, angle, col, LP_MAT_FRUIT);
}

static int crop_count(int count, int divisor, int sparse) {
    return sparse ? (count + divisor - 1) / divisor : count;
}

/* 粟的紧实穗轴与细芒 */
static void crop_foxtail(LpBuilder *b, const double below[3], const double root[3], double angle,
                         double size, double stem_radius, LpRgb col, int flower, int simple) {
    int first = b->count;
    double dir[2] = {cos(angle), sin(angle)};
    double points[5][3];
    crop_between(points[0], below, root, .94);
    cereal_point(points[1], root, dir, size * .047, size * .092, 0);
    cereal_point(points[2], root, dir, size * .12, size * .23, 0);
    cereal_point(points[3], root, dir, size * .32, size * .73, 0);
    cereal_point(points[4], root, dir, size * .61, size * 1.02, 0);
    double r[] = {stem_radius, size * .055, size * .165, size * .126, 0};
    LpRgb colors[] = {col, qlcg_lp_lighten(col, .15), qlcg_lp_lighten(col, .25)};
    qlcg_part_stem(b, STEM_HERB, 1, points[0], points[1], r[0], r[1]/r[0], angle, col);
    crop_rings(b, points+1, r+1, 4, 4, angle, colors, flower ? LP_MAT_BLOOM : LP_MAT_FRUIT);
    int awns = simple ? 4 : 6;
    for (int i = 0; i < awns; i++) {
        double yaw = angle + i * GOLDEN;
        double outward[2] = {cos(yaw), sin(yaw)}, at[3], tip[3];
        double node[3];
        crop_between(node, points[2], points[3], .07 + .87 * i / awns);
        cereal_point(at, node, outward, (r[2] + (r[3] - r[2]) * i / awns) * .66, 0, 0);
        cereal_point(tip, at, outward, size * (.105 + .024 * (i % 3)), size * .24, 0);
        crop_twig(b, at, tip, yaw, size * .017, qlcg_lp_lighten(col, flower ? .22 : .38));
    }
    finish_cereal_head(b, first, root, size*.19, !flower);
}

static void build_crop_millet(LpBuilder *b, CropCtx *c, int small) {
    int ripe = c->s->fruit, bloom = c->s->bloom;
    int stubble = c->def->state == PD_STATE_NORMAL && c->season >= PD_SEASON_AUTUMN;
    int stems = crop_count(c->p->stems, 2, small);
    double turn = qlcg_lp_rng_next(c->rng) * TAU;
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb gold = qlcg_lp_mix(c->t->fruit, c->t->bloom, .27);
    LpRgb heads = qlcg_lp_mix(leaf, ripe ? gold : c->t->bloom, ripe ? .80 : .31);
    if (ripe || stubble) leaf = qlcg_lp_mix(leaf, gold, stubble ? .67 : .43);
    for (int i = 0; i < stems; i++) {
        double a = turn + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double spread = c->sp * (.16 + .38 * qlcg_lp_rng_next(c->rng));
        double height = c->h * c->s->height * (.80 + .23 * qlcg_lp_rng_next(c->rng));
        double lean = c->sp * (.26 + .12 * (i % 3));
        double nodes[4][3] = {{dir[0] * spread, 0, dir[1] * spread}};
        if (stubble) height *= .22;
        cereal_point(nodes[1], nodes[0], dir, lean * .20, height * .28, 0);
        cereal_point(nodes[2], nodes[0], dir, lean * .54, height * .62, 0);
        cereal_point(nodes[3], nodes[0], dir, lean, height, 0);
        unsigned head = 0;
        if (ripe || bloom) {
            int first = b->count;
            if (ripe) qlcg_lp_socket(b, nodes[3], LP_SOCKET_FRUIT_CROP);
            crop_foxtail(b, nodes[2], nodes[3], a, c->p->fruit_size * (ripe ? 1.0 : .74),
                         c->p->stem_r * .50, heads, bloom, small);
            if (b->count > first) head = b->faces[first].plant_instance;
        }
        int stalk = b->count;
        cereal_stem(b, nodes, dir, c->p->stem_r * (small ? .91 : 1), leaf);
        double len = c->p->leaf_len * (stubble ? .32 : .78 + .22 * c->s->leaf_len);
        cereal_blade(b, nodes[1], a - .54, len, c->p->leaf_w, len * .56,
                     len * .23, leaf, small || stubble ? 1 : 2);
        if (!small && !stubble)
            cereal_blade(b, nodes[2], a + 1.63, len * .66, c->p->leaf_w * .82,
                         len * .39, len * .34, leaf, 1);
        /* 果穗与旗叶合并归属同一器官实例 */
        if (head)
            for (int f = stalk; f < b->count; ++f)
                b->faces[f].plant_instance = head;
        if (stubble && i == 0) crop_record_snow(c, nodes[0]);
    }
}

/* 甘蔗蔗节和高冠 */
static void build_crop_cane(LpBuilder *b, CropCtx *c, int small) {
    static const double height_at[][7] = {
        {0,.25,.27,.54,.56,.76,1},
        {0,.30,.321,.59,.61,.83,1},
        {0,.19,.216,.47,.50,.72,1},
    };
    int shape = qlcg_pa_crop_shape(c->def);
    static const double taper[] = {1.02,.91,1.02,.77,.90,.67,.38};
    double h = c->h * c->s->height;
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    int culms = crop_count(c->p->stems, 2, small);
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb purple = qlcg_lp_mix(c->t->stem, c->t->leaf, .19);
    LpRgb cane = qlcg_lp_wind_color(c->s->fruit ? purple : qlcg_lp_mix(c->t->leaf, purple, .43),
                                     LP_WIND_LEAF);
    double phase = qlcg_lp_rng_next(c->rng);
    for (int i = 0; i < culms; i++) {
        double angle = i * GOLDEN + phase, dir[2] = {cos(angle), sin(angle)};
        double height = h * (.78 + .24 * qlcg_lp_rng_next(c->rng));
        double rad = c->sp * (.12 + .27 * qlcg_lp_rng_next(c->rng));
        double base[3] = {dir[0] * rad, 0, dir[1] * rad};
        if (winter) {
            double tip[3] = {base[0], height * .20, base[2]};
            crop_stem_seg(b, base, tip, c->p->stem_r, .87, 4, c->t->dry);
            crop_record_fruit(c, tip);
            crop_record_snow(c, tip);
            continue;
        }
        double centers[7][3], radius[7];
        LpRgb colors[6];
        for (int j = 0; j < 7; j++) {
            double t = height_at[shape][j];
            cereal_point(centers[j], base, dir, c->sp * .31 * t * t, height * t, 0);
            radius[j] = c->p->stem_r * taper[j];
            if (j < 6) colors[j] = j == 1 || j == 3 ? qlcg_lp_lighten(cane, .32) : cane;
        }
        crop_rings(b, centers, radius, 7, 4, angle, colors, LP_MAT_SOLID);
        crop_record_fruit(c, centers[6]);
        for (int j = 0; j < (small ? 2 : 3); j++) {
            double len = c->p->leaf_len * (.73 + .18 * j) * (.78 + .22 * c->s->leaf_len);
            if (shape == 1) len *= .86;
            if (shape == 2) len *= 1.14;
            double lift = len * .39, tip_lift = -len * (.15 + .10 * j);
            if (shape == 1) { lift = len * .54; tip_lift = len * (.13 + .06 * j); }
            if (shape == 2) { lift = len * .27; tip_lift = -len * (.32 + .08 * j); }
            cereal_blade(b, centers[4 + j], angle + .58 + j * GOLDEN, len,
                         c->p->leaf_w * 1.75, lift, tip_lift,
                         j == 1 ? qlcg_lp_lighten(leaf, .16) : leaf, small || j == 2 ? 1 : 2);
        }
        if (i == 0 && (c->s->bloom || c->s->fruit)) {
            double axis[3];
            cereal_point(axis, centers[6], dir, height * .038, height * .145, 0);
            crop_stem_seg(b, centers[6], axis, c->p->stem_r * .28, .41, 3, cane);
            LpRgb plume = qlcg_lp_wind_color(c->s->bloom ? c->t->bloom : c->t->fruit, LP_WIND_LEAF);
            double size = c->p->bloom_size;
            for (int j = 0; j < 6; j++) {
                double at[3], tip[3], a = angle + j * GOLDEN;
                double outward[2] = {cos(a), sin(a)};
                crop_between(at, centers[6], axis, .28 + j * .10);
                cereal_point(tip, at, outward, size * (.34 - j * .028), size * (.51 + j * .043), 0);
                if (c->s->bloom) {
                    qlcg_part_stem_mat(b, STEM_HERB, 7, at, tip, size * .052, 0, a,
                                       plume, LP_MAT_BLOOM);
                    qlcg_part_stem_mat(b, STEM_HERB, 7, at, tip, size * .038, 0, a + PI * .50,
                                       qlcg_lp_lighten(plume, .19), LP_MAT_BLOOM);
                } else {
                    crop_twig(b, at, tip, a, size * .034, plume);
                    double grain = c->p->fruit_size * .16;
                    qlcg_part_fruit(b, FRUIT_GRAIN, 0, tip, grain*.67, grain, grain*.55,
                                    a, plume, LP_MAT_FRUIT);
                }
            }
        }
    }
}

static void crop_brassica_spray(LpBuilder *b, CropCtx *c, const double at[3],
                                double angle, double length, int small) {
    double dir[2] = {cos(angle), sin(angle)}, top[3];
    cereal_point(top, at, dir, length * .18, length, 0);
    crop_twig(b, at, top, angle, c->p->stem_r * .39, c->t->stem);
    int sites = small ? 2 : 3;
    for (int i = 0; i < sites; i++) {
        double yaw = angle + i * GOLDEN;
        double branch[2] = {cos(yaw), sin(yaw)}, node[3], end[3];
        crop_between(node, at, top, (.15 + .83 * i / (sites - 1)));
        cereal_point(end, node, branch, length * (.24 - i * .065), length * .10, 0);
        crop_twig(b, node, end, yaw, c->p->stem_r * .13, c->t->stem);
        if (c->s->fruit)
            crop_pod(b, end, yaw, c->p->fruit_size * .62, c->p->fruit_size * .15,
                     c->p->fruit_size * 1.30, c->t->fruit);
        else
            crop_corolla(b, end, yaw, c->p->bloom_size * (1.0 - .12 * i), 4, c->t->bloom, .26);
    }
}

/* 油菜的莲座和分叉花序 */
static void build_crop_brassica(LpBuilder *b, CropCtx *c, int small) {
    double base[3] = {0, 0, 0};
    double h = c->h * c->s->height;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    int shape = qlcg_pa_crop_shape(c->def);
    int n = shape == 1 ? (small ? 3 : 4) : (small ? 4 : 6);
    LpRgb leaf = crop_leaf_tone(c);
    for (int i = 0; i < n; i++) {
        double length = c->p->leaf_len * (.65 + .18 * (i % 3));
        if (shape == 1) {
            double yaw = phase + TAU * i / n;
            qlcg_part_leaf(b, LEAF_LANCE, 0, base, yaw, length * .61, c->p->leaf_w * .83,
                           length * (.88 + .19 * (i % 3)), 0, leaf, LP_MAT_SOLID);
        } else {
            crop_outline(b, base, phase + i * GOLDEN, length, c->p->leaf_w,
                         length * (.21 + .18 * (i % 3)), leaf, shape == 2 ? LEAF_LYRE : LEAF_OVAL);
        }
    }
    if (c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL) {
        crop_record_snow(c, base);
        crop_record_fruit(c, base);
        return;
    }
    double tip[3] = {c->sp * .10, h * .86, 0};
    LpRgb stalk = qlcg_lp_mix(leaf, c->t->stem, .28);
    crop_stem_seg(b, base, tip, c->p->stem_r, .34, 3, stalk);
    int flowering = c->s->bloom || c->s->fruit;
    int branches = crop_count(c->p->branches, 2, small);
    crop_record_fruit(c, tip);
    if (flowering) crop_brassica_spray(b, c, tip, phase, h * .18, small);
    for (int i = 0; i < branches; i++) {
        double t = .41 + .49 * i / branches;
        if (shape == 1) t = .56 + .32 * i / branches;
        if (shape == 2) t = .27 + .54 * i / branches;
        double a = phase + i * GOLDEN;
        if (shape == 1) a = phase + (i % 2) * PI + .27 * (i / 2);
        double dir[2] = {cos(a), sin(a)};
        double node[3], at[3];
        crop_between(node, base, tip, t);
        double reach = c->sp * (.64 - .41 * t), rise = h * (.24 - .10 * t);
        if (shape == 1) { reach *= .61; rise *= 1.48; }
        if (shape == 2) { reach *= 1.14; rise *= .70; }
        cereal_point(at, node, dir, reach, rise, 0);
        if (!flowering || i < 2)
            crop_outline(b, node, a + .44, c->p->leaf_len * (.73 - .38 * t),
                          c->p->leaf_w * .60, .071, leaf, LEAF_OVAL);
        crop_twig(b, node, at, a, c->p->stem_r * .50, stalk);
        crop_record_fruit(c, at);
        if (flowering) crop_brassica_spray(b, c, at, a, h * (.12 + .05 * t), small);
    }
}

static void crop_palm(LpBuilder *b, const double root[3], double angle,
                      double len, double width, LpRgb leaf, int small) {
    double dir[2] = {cos(angle), sin(angle)}, hub[3];
    cereal_point(hub, root, dir, len * .28, len * .13, 0);
    crop_twig(b, root, hub, angle, width * .064, leaf);
    int wings = small ? 1 : 2;
    for (int i = -wings; i <= wings; i++) {
        double scale = 1 - .21 * abs(i);
        double yaw = angle + i * .58;
        crop_petal(b, hub, yaw, len * .80 * scale, width * .24 * scale,
                   len * (.31 - .077 * abs(i)), i == 0 ? qlcg_lp_lighten(leaf, .15) : leaf,
                   LP_MAT_SOLID);
    }
}

static void crop_trifoliate(LpBuilder *b, const double root[3], double angle,
                             double len, double width, LpRgb leaf) {
    double dir[2] = {cos(angle), sin(angle)}, hub[3];
    cereal_point(hub, root, dir, len * .35, len * .22, 0);
    crop_twig(b, root, hub, angle, width * .038, leaf);
    for (int i = -1; i <= 1; i++) {
        double scale = i ? .71 : .91;
        cereal_blade(b, hub, angle + i * 1.02, len * scale, width * .59 * scale,
                     len * .19, len * .12, i == 0 ? qlcg_lp_lighten(leaf, .12) : leaf,
                     i == 0 ? 2 : 1);
    }
}

static void crop_fiber_strip(LpBuilder *b, const double at[3], double angle, double len,
                             double skin, LpRgb col) {
    double base[3] = {at[0]+cos(angle)*skin*.65, at[1]-len*.43, at[2]+sin(angle)*skin*.65};
    double tip[3] = {base[0]+cos(angle)*skin*.52, base[1]+len*1.01, base[2]+sin(angle)*skin*.52};
    qlcg_part_stem_mat(b, STEM_HERB, 3, base, tip, skin*.55, .68, angle, col, LP_MAT_FRUIT);
}

/* 麻的掌叶与苎麻的阔叶 */
static void build_crop_fiber(LpBuilder *b, CropCtx *c, int small) {
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    int palm = c->p->leaf_form == CROP_LEAF_PALMATE;
    int stems = crop_count(c->p->stems, 2, small);
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb stem = qlcg_lp_mix(leaf, c->t->stem, .59);
    if (winter) stem = qlcg_lp_mix(stem, c->t->dry, .83);
    double h = c->h * c->s->height;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    for (int i = 0; i < stems; i++) {
        double a = phase + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double rad = c->sp * (.13 + .21 * qlcg_lp_rng_next(c->rng));
        double height = h * (.83 + .23 * qlcg_lp_rng_next(c->rng));
        double lean = c->sp * (palm ? .16 : .30) * (.70 + .39 * qlcg_lp_rng_next(c->rng));
        double nodes[4][3] = {{dir[0] * rad, 0, dir[1] * rad}};
        if (winter) {
            cereal_point(nodes[1], nodes[0], dir, lean * .40, height * .23, 0);
            crop_stem_seg(b, nodes[0], nodes[1], c->p->stem_r, .68, 3, stem);
            crop_record_fruit(c, nodes[1]);
            if (i < 2) crop_record_snow(c, nodes[1]);
            continue;
        }
        cereal_point(nodes[1], nodes[0], dir, lean * .18, height * .38, 0);
        cereal_point(nodes[2], nodes[0], dir, lean * .57, height * .70, 0);
        cereal_point(nodes[3], nodes[0], dir, lean, height, 0);
        cereal_stem(b, nodes, dir, c->p->stem_r * .62, stem);
        crop_record_fruit(c, nodes[1]);
        if (c->s->fruit)
            crop_fiber_strip(b, nodes[1], a, h * .22, c->p->stem_r * .64, c->t->fruit);
        for (int j = 1; j <= (small ? 2 : 3); j++) {
            double yaw = a + j * (palm ? 2.41 : 2.69);
            double size = (1.16 - .19 * j) * (.71 + .29 * c->s->leaf_len);
            double len = c->p->leaf_len * size, width = c->p->leaf_w * size;
            if (palm) {
                crop_palm(b, nodes[j], yaw, len, width, leaf, small);
            } else {
                LpRgb tone = j % 2 ? leaf : qlcg_lp_mix(leaf, qlcg_lp_rgb(206, 221, 196), .38);
                crop_outline(b, nodes[j], yaw, len, width, len * (j == 2 ? .37 : -.17),
                             tone, LEAF_TOOTH);
            }
        }
        if (c->s->bloom) {
            double at[3], tip[3];
            double size = c->p->bloom_size;
            cereal_point(at, nodes[3], dir, size * .22, size * 1.12, 0);
            crop_twig(b, nodes[3], at, a, c->p->stem_r * .26, stem);
            for (int j = 0; j < 3; j++) {
                double yaw = a + j * TAU / 3, rays[2] = {cos(yaw), sin(yaw)};
                cereal_point(tip, at, rays, size * (.47 + j * .10), size * (.31 - j * .22), 0);
                qlcg_part_stem_mat(b, STEM_HERB, 7, at, tip, size * .19, 0, yaw,
                                   qlcg_lp_mix(c->t->bloom, leaf, palm ? .34 : .49), LP_MAT_BLOOM);
            }
        }
    }
}

static void crop_open_boll(LpBuilder *b, const double at[3], double angle, double size, LpRgb col) {
    LpRgb husk = qlcg_lp_rgb(120, 86, 57);
    LpRgb ivory = qlcg_lp_mix(col, qlcg_lp_rgb(255, 246, 218), .27);
    for (int i = 0; i < 3; i++) {
        double a = angle + i * TAU / 3, dir[2] = {cos(a), sin(a)};
        double center[3], base[3];
        cereal_point(center, at, dir, size * .26, size * (.39 + .065 * i), 0);
        cereal_point(base, at, dir, size*.36, size*.13, 0);
        qlcg_part_leaf(b, LEAF_LANCE, 0, base, a, size*.43, size*.50,
                       size*.25, 0, husk, LP_MAT_SOLID);
        crop_berry(b, center, size * .38, size * (.39 - i * .035), size * .36, 4, a, ivory, LP_MAT_FRUIT);
    }
}

/* 棉花的分层枝和吐絮棉铃 */
static void build_crop_cotton(LpBuilder *b, CropCtx *c, int small) {
    double base[3] = {0, 0, 0};
    double h = c->h * c->s->height;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    double top[3] = {c->sp * .066, h * .92, c->sp * .051};
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb stem = qlcg_lp_mix(leaf, c->t->stem, .79);
    crop_stem_seg(b, base, top, c->p->stem_r * .78, .30, 4, stem);
    if (!c->s->fruit) crop_record_fruit(c, top);
    int shape = qlcg_pa_crop_shape(c->def);
    int branches = crop_count(c->p->branches, 2, small);
    for (int i = 0; i < branches; i++) {
        double t = .30 + .57 * i / branches;
        if (shape == 1) t = .42 + .47 * i / branches;
        if (shape == 2) t = .23 + .59 * i / branches;
        double angle = phase + i * GOLDEN, dir[2] = {cos(angle), sin(angle)};
        double node[3], at[3];
        crop_between(node, base, top, t);
        double reach = c->sp * (.74 - .45 * t) * (.89 + .19 * qlcg_lp_rng_next(c->rng));
        double rise = h * (.11 + .035 * (i % 3));
        if (shape == 1) { reach *= .85; rise *= 1.24; }
        if (shape == 2) { reach *= 1.12; rise *= .63; }
        cereal_point(at, node, dir, reach, rise, 0);
        crop_stem_seg(b, node, at, c->p->stem_r * .34, .26, 3, stem);
        crop_record_fruit(c, at);
        if (winter) {
            crop_record_snow(c, at);
            continue;
        }
        double len = c->p->leaf_len * (1.10 - .36 * t);
        crop_outline(b, at, angle + (i % 2 ? .54 : -.49), len,
                      c->p->leaf_w * 1.11, len * (i % 2 ? -.09 : .38), leaf, LEAF_THREE);
        if (i < 2 && !small)
            crop_outline(b, node, angle + 2.09, len * .93, c->p->leaf_w, len * .12, leaf, LEAF_THREE);
        if (c->s->fruit) {
            crop_open_boll(b, at, angle, c->p->fruit_size, c->t->fruit);
        } else if (c->s->bloom) {
            crop_corolla(b, at, angle, c->p->bloom_size * .82, 5, c->t->bloom, .48);
            double center[3] = {at[0], at[1] + .025, at[2]};
            crop_berry(b, center, .013, .023, .013, 3, angle, qlcg_lp_rgb(213, 173, 74), LP_MAT_BLOOM);
        }
    }
}

static void crop_perilla_spike(LpBuilder *b, CropCtx *c, const double at[3], double angle) {
    double dir[2] = {cos(angle), sin(angle)}, top[3];
    double len = c->p->bloom_size * (c->s->fruit ? 3.65 : 4.26);
    cereal_point(top, at, dir, len * .12, len, 0);
    crop_twig(b, at, top, angle, c->p->stem_r * .22, c->t->stem);
    for (int i = 0; i < 5; i++) {
        double a = angle + i * GOLDEN, side[2] = {cos(a), sin(a)};
        double node[3], tip[3];
        crop_between(node, at, top, (.18 + i * .19));
        double size = c->p->bloom_size * (.36 - i * .024);
        cereal_point(tip, node, side, size * .71, size * .22, 0);
        crop_twig(b, node, tip, a, size * .11, c->t->stem);
        if (c->s->fruit)
            crop_berry(b, tip, size * .43, size * .60, size * .43, 3, a, c->t->fruit, LP_MAT_FRUIT);
        else
            crop_corolla(b, tip, a, size, 3, c->t->bloom, .50);
    }
}

/* 大豆、胡麻和紫苏 */
static void build_crop_herb(LpBuilder *b, CropCtx *c, int small) {
    int soy = c->p->produce == CROP_POD;
    int sesame = c->p->produce == CROP_SESAME;
    int stems = crop_count(c->p->stems, 2, small);
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb stem = qlcg_lp_mix(leaf, c->t->stem, .34);
    if (!soy && !sesame) stem = qlcg_lp_mix(stem, c->t->dark, .31);
    for (int i = 0; i < stems; i++) {
        double a = phase + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double r = c->sp * (.07 + .11 * qlcg_lp_rng_next(c->rng));
        double h = c->h * c->s->height * (.80 + .20 * qlcg_lp_rng_next(c->rng));
        double lean = c->sp * (soy ? .63 : sesame ? .19 : .44);
        double nodes[4][3] = {{dir[0] * r, 0, dir[1] * r}};
        cereal_point(nodes[1], nodes[0], dir, lean * .30, h * .38, 0);
        cereal_point(nodes[2], nodes[0], dir, lean * .66, h * .69, 0);
        cereal_point(nodes[3], nodes[0], dir, lean, h, 0);
        cereal_stem(b, nodes, dir, c->p->stem_r * (soy ? .68 : .58), stem);
        for (int j = 1; j <= (small ? 2 : 3); j++) {
            double yaw = a + j * (sesame ? PI * .57 : GOLDEN);
            double len = c->p->leaf_len * (1.17 - .18 * j) * (.76 + .24 * c->s->leaf_len);
            double width = c->p->leaf_w * (1.11 - .14 * j);
            if (soy) {
                crop_trifoliate(b, nodes[j], yaw, len, width, leaf);
            } else if (sesame) {
                crop_outline(b, nodes[j], yaw, len, width * .76, len * .32, leaf, LEAF_OVAL);
                if (j == 1 && !small)
                    crop_outline(b, nodes[1], yaw + PI, len * .93, width * .73,
                                 len * .25, leaf, LEAF_OVAL);
            } else if (j < 3) {
                crop_outline(b, nodes[j], yaw, len, width, len * .30, leaf, LEAF_TOOTH);
                if (!small)
                    crop_outline(b, nodes[j], yaw + PI, len * .88, width,
                                 -len * .17, qlcg_lp_lighten(leaf, .11), LEAF_TOOTH);
            }
            if (soy || sesame) {
                crop_record_fruit(c, nodes[j]);
                if (c->s->fruit && (sesame || j < 3)) {
                    double size = c->p->fruit_size;
                    if (soy) {
                        crop_pod(b, nodes[j], yaw - .51, size * 1.43, size * .51, -size * 1.37, c->t->fruit);
                        if (!small)
                            crop_pod(b, nodes[j], yaw + .71, size * 1.12, size * .44, -size * 1.59, c->t->fruit);
                    } else {
                        double out[2] = {cos(yaw), sin(yaw)}, at[3];
                        cereal_point(at, nodes[j], out, size * .32, size * .68, 0);
                        crop_berry(b, at, size * .39, size * 1.10, size * .39, 4, yaw, c->t->fruit, LP_MAT_FRUIT);
                    }
                } else if (c->s->bloom && (sesame || j > 1)) {
                    double out[2] = {cos(yaw), sin(yaw)}, at[3];
                    double size = c->p->bloom_size;
                    cereal_point(at, nodes[j], out, size * .45, -size * (sesame ? .41 : .09), 0);
                    crop_twig(b, nodes[j], at, yaw, size * .14, stem);
                    if (sesame) {
                        double throat[3] = {at[0], at[1] + size * .17, at[2]};
                        crop_berry(b, throat, size * .23, size * .37, size * .23, 3, yaw,
                                   qlcg_lp_mix(c->t->bloom, qlcg_lp_rgb(149, 106, 159), .42), LP_MAT_BLOOM);
                    }
                    crop_corolla(b, at, yaw, size * (sesame ? .64 : .59), sesame ? 5 : 3,
                                 c->t->bloom, sesame ? .69 : .33);
                }
            }
        }
        if (!soy && !sesame) {
            crop_record_fruit(c, nodes[3]);
            if (c->s->bloom || c->s->fruit) crop_perilla_spike(b, c, nodes[3], a);
        }
    }
}

/* 葱管、韭带和薤的叶脊 */
static void build_crop_allium(LpBuilder *b, CropCtx *c, int small) {
    int tube = c->p->leaf_form == CROP_LEAF_TUBE;
    int flat = c->p->leaf_form == CROP_LEAF_FLAT;
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    int count = crop_count(c->p->stems, 2, small || winter);
    double h = c->h * c->s->height;
    double spread = c->sp * c->s->spread;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    LpRgb leaf = crop_leaf_tone(c);
    for (int i = 0; i < count; i++) {
        double a = phase + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double rad = spread * (.06 + .33 * qlcg_lp_rng_next(c->rng));
        double height = h * (.68 + .31 * qlcg_lp_rng_next(c->rng));
        double reach = spread * (tube ? .62 : flat ? 1.22 : .94) * (.75 + .32 * (i % 4));
        double base[3] = {dir[0] * rad, 0, dir[1] * rad};
        LpRgb color = i % 2 ? qlcg_lp_lighten(leaf, .13) : leaf;
        double width = c->p->leaf_w * (.71 + .29 * c->s->leaf_w);
        if (tube) {
            double nodes[4][3];
            memcpy(nodes[0], base, sizeof(base));
            cereal_point(nodes[1], base, dir, reach * .12, height * .23, 0);
            cereal_point(nodes[2], base, dir, reach * .42, height * .74, 0);
            cereal_point(nodes[3], base, dir, reach, height, 0);
            double radii[] = {width * .42, width * .46, width * .33, 0};
            LpRgb pale = qlcg_lp_mix(color, qlcg_lp_rgb(228, 237, 203), .82);
            LpRgb colors[] = {pale, color, qlcg_lp_lighten(color, .13)};
            crop_rings(b, nodes, radii, 4, 3, a, colors, LP_MAT_SOLID);
        } else {
            double top = height * (flat ? .68 : 1.01);
            double tip = top * (flat ? .62 : .80);
            cereal_blade(b, base, a, reach, width * (flat ? 1.12 : .84), top, tip, color, small ? 1 : 3);
        }
    }
    int heads = crop_count(c->p->branches, 2, small);
    for (int i = 0; i < heads; i++) {
        double a = phase + .15 + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double base[3] = {dir[0] * spread * .25, 0, dir[1] * spread * .25};
        if (!c->s->bloom && !c->s->fruit) {
            crop_record_fruit(c, base);
            continue;
        }
        double tip[3];
        cereal_point(tip, base, dir, spread * (.14 + .08 * i), h * (1.03 + .11 * i), 0);
        crop_stem_seg(b, base, tip, c->p->stem_r, .48, 3, leaf);
        crop_record_fruit(c, tip);
        crop_umbel(b, tip, a, c->p->bloom_size * (tube ? 1.05 : .84),
                   small ? 4 : 6, flat, leaf, c->s->fruit ? c->t->fruit : c->t->bloom, c->s->fruit);
    }
}

static void crop_carrot_leaf(LpBuilder *b, const double root[3], double angle,
                             double len, double width, double lift, LpRgb leaf, int small) {
    double dir[2] = {cos(angle), sin(angle)}, tip[3];
    cereal_point(tip, root, dir, len, lift, 0);
    crop_twig(b, root, tip, angle, width * .050, leaf);
    int pairs = small ? 2 : 4;
    for (int i = 0; i < pairs; i++) {
        double t = .30 + .52 * i / pairs;
        double at[3];
        crop_between(at, root, tip, t);
        for (int j = -1; j <= 1; j += 2) {
            double a = angle + j * (1.25 - .22 * t);
            double size = width * (1.35 - i * .19);
            crop_petal(b, at, a, size, size * .45, size * .72,
                       j > 0 ? leaf : qlcg_lp_lighten(leaf, .21), LP_MAT_SOLID);
        }
    }
    double at[3];
    crop_between(at, root, tip, .80);
    crop_petal(b, at, angle, len * .29, width * .26, len * .20, leaf, LP_MAT_SOLID);
}

static void crop_taproot(LpBuilder *b, const double base[3], double angle,
                         double r, int carrot, LpRgb color) {
    double top[3] = {base[0], base[1] + r*(carrot ? .39 : .57), base[2]};
    qlcg_part_taproot(b, top, r*.89, r*(carrot ? 4.69 : 3.91),
                      carrot ? .16 : .87, angle, color, LP_MAT_FRUIT);
}

/* 菘的抱心叶与根菜叶冠 */
static void build_crop_rosette(LpBuilder *b, CropCtx *c, int small) {
    int carrot = c->p->produce == CROP_CARROT;
    int radish = c->p->produce == CROP_RADISH;
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    int count = crop_count(c->p->stems, 2, small || winter);
    double base[3] = {0, 0, 0};
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    double leaf_scale = (.73 + .27 * c->s->leaf_len) * (c->p->spread_scale > 0 ? c->p->spread_scale : 1);
    LpRgb leaf = crop_leaf_tone(c);
    double r = c->p->fruit_size;
    if ((carrot || radish) && c->s->fruit) base[1] = r * (carrot ? .31 : .51);
    for (int i = 0; i < count; i++) {
        double t = (i + .5) / count;
        double angle = phase + i * GOLDEN;
        double len = c->p->leaf_len * leaf_scale * (1.27 - .53 * t);
        double width = c->p->leaf_w * leaf_scale * (1.02 - .18 * t);
        double rise = len * (.34 + t * 1.14);
        if (carrot) {
            crop_carrot_leaf(b, base, angle, len * .76, width * .79, rise, leaf, small);
        } else if (radish) {
            crop_outline(b, base, angle, len, width, rise * .68, leaf, LEAF_LYRE);
        } else {
            LpRgb col = qlcg_lp_mix(leaf, qlcg_lp_rgb(206, 220, 137), .60 * t);
            cereal_blade(b, base, angle, len * (1.04 - .52 * t), width * (1.18 - .44 * t),
                         rise, rise * (t < .38 ? .43 : .98), col, small ? 2 : 3);
        }
    }
    if (c->s->fruit && (carrot || radish))
        crop_taproot(b, (double[3]){0, 0, 0}, phase, r, carrot, c->t->fruit);
    if (c->s->bloom || (c->s->fruit && !carrot && !radish)) {
        double h = c->h * c->s->height;
        int sprays = small ? 2 : 3;
        for (int i = 0; i < sprays; i++) {
            double angle = phase + i * GOLDEN, dir[2] = {cos(angle), sin(angle)}, top[3];
            cereal_point(top, base, dir, c->sp * (.04 + .29 * i), h * (.94 + .22 * (i == 0)), 0);
            crop_stem_seg(b, base, top, c->p->stem_r * .63, .30, 3, leaf);
            if (carrot)
                crop_umbel(b, top, angle, c->p->bloom_size * 1.04, small ? 4 : 5,
                           1, leaf, c->t->bloom, 0);
            else
                crop_brassica_spray(b, c, top, angle, h * .29, 1);
            if (c->s->fruit) crop_record_fruit(c, top);
        }
    }
    if (!c->s->fruit || carrot || radish) crop_record_fruit(c, base);
    if (winter) crop_record_snow(c, base);
}

/* 莼菜水面椭圆叶 */
static void build_crop_floating(LpBuilder *b, CropCtx *c, int small) {
    int count = crop_count(c->p->stems, 2, small);
    int winter = c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    if (winter) count = (count + 1) / 2;
    double h = c->h * c->s->height;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    LpRgb leaf = crop_leaf_tone(c);
    LpRgb stem = qlcg_lp_mix(leaf, qlcg_lp_rgb(112, 65, 81), .44);
    for (int i = 0; i < count; i++) {
        double angle = phase + i * GOLDEN, dir[2] = {cos(angle), sin(angle)};
        double reach = c->sp * (.31 + .38 * qlcg_lp_rng_next(c->rng));
        double base[3] = {dir[0] * reach * .12, 0, dir[1] * reach * .12};
        double at[3];
        cereal_point(at, base, dir, reach, h * (.77 + .10 * (i % 3)), 0);
        crop_stem_seg(b, base, at, c->p->stem_r, .48, 3, stem);
        double len = c->p->leaf_len * (.78 + .25 * (i % 3));
        double width = c->p->leaf_w * (.81 + .13 * (i % 3));
        qlcg_part_leaf(b, LEAF_PAD, 0, at, angle, len*2, width*2, 0, 0, leaf, LP_MAT_SOLID);
        if (i % 2 == 0) {
            double end[3];
            cereal_point(end, at, dir, len * .77, width * .49, width * .95);
            crop_record_fruit(c, end);
            if (c->s->bloom || c->s->fruit)
                crop_twig(b, at, end, angle, c->p->stem_r * .33, stem);
            if (c->s->bloom) {
                crop_corolla(b, end, angle, c->p->bloom_size * .58, 4, c->t->bloom, .43);
            } else if (c->s->fruit) {
                crop_berry(b, end, c->p->fruit_size * .42, c->p->fruit_size * .63,
                           c->p->fruit_size * .42, 3, angle, c->t->fruit, LP_MAT_FRUIT);
            }
        }
    }
}

/* 错落的冠叶色块 */
static void crop_canopy(LpBuilder *b, const double at[3], double angle, double x,
                        double y, double z, LpRgb leaf) {
    double base[3] = {at[0], at[1] - y*.51, at[2]};
    qlcg_part_crown(b, CROWN_TREE, 2, base, x, y*1.27, z, angle, leaf);
}

static void crop_tea_branch(LpBuilder *b, CropCtx *c, const double node[3],
                             const double at[3], double angle, LpRgb leaf, int small) {
    double len = c->p->leaf_len * (.76 + .24 * c->s->leaf_len);
    double width = c->p->leaf_w * (.70 + .30 * c->s->leaf_w);
    LpRgb shade = qlcg_lp_mix(leaf, c->t->dark, .46);
    double shoulder[3];
    crop_between(shoulder, node, at, .84);
    crop_canopy(b, shoulder, angle, len * 1.08, len * .39, len * .84, shade);
    crop_outline(b, at, angle, len, width * .69, len * .28, leaf, LEAF_OVAL);
    crop_outline(b, at, angle - 1.18, len * .79, width * .77, len * .18, leaf, LEAF_OVAL);
    if (!small)
        crop_outline(b, shoulder, angle + 1.13, len * .87, width * .83,
                     len * .37, qlcg_lp_lighten(leaf, .15), LEAF_OVAL);
    crop_record_fruit(c, at);
    if (c->s->bloom)
        crop_corolla(b, at, angle, c->p->bloom_size * .94, 5, c->t->bloom, .31);
    else if (c->s->fruit)
        crop_berry(b, at, c->p->fruit_size * .86, c->p->fruit_size * .78,
                   c->p->fruit_size * .86, 4, angle, c->t->fruit, LP_MAT_FRUIT);
}

/* 茶蓬、桑冠和楮的疏叉 */
static void build_crop_woody(LpBuilder *b, CropCtx *c, int small) {
    int tea = c->p->produce == CROP_CAPSULE;
    int paper = c->p->produce == CROP_BARK;
    int bare = !tea && c->season == PD_SEASON_WINTER && c->def->state == PD_STATE_NORMAL;
    double h = c->h * c->s->height;
    double spread = c->sp * c->s->spread;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    double ray[2] = {cos(phase), sin(phase)};
    double base[3] = {0, 0, 0};
    double trunk[3][3] = {{0,0,0}};
    cereal_point(trunk[1], base, ray, spread * .071, h * .36, 0);
    cereal_point(trunk[2], base, ray, spread * .15, h * .78, 0);
    LpRgb stem = qlcg_lp_wind_color(c->t->stem, LP_WIND_BARK);
    LpRgb leaf = crop_leaf_tone(c);
    if (!tea && !paper) {
        double widths[] = {c->p->stem_r, c->p->stem_r * .69, c->p->stem_r * .22};
        LpRgb tones[] = {qlcg_lp_deepen(stem, .09), stem};
        crop_rings(b, trunk, widths, 3, 5, phase, tones, LP_MAT_SOLID);
    }
    double forks[2][3];
    if (paper) {
        for (int i = 0; i < 2; i++) {
            cereal_point(forks[i], trunk[1], ray, spread * .12, h * (.24 + .085 * i),
                         spread * (i ? .35 : -.32));
        }
        qlcg_part_fork(b, 10, trunk[0], trunk[1], forks[0], forks[1], c->p->stem_r, stem);
        qlcg_part_stem(b, STEM_TRUNK, 2, trunk[1], trunk[2], c->p->stem_r*.69, .32, phase, stem);
    }
    int count = crop_count(c->p->branches, 2, small);
    for (int i = 0; i < count; i++) {
        double t = (i + .5) / count;
        double angle = phase + i * GOLDEN + .45 * qlcg_lp_rng_next(c->rng);
        double dir[2] = {cos(angle), sin(angle)};
        double start[3], node[3], at[3];
        if (tea) {
            cereal_point(start, base, dir, spread * .07, 0, 0);
            cereal_point(at, start, dir, spread * (.43 + .18 * (i % 3)), h * (.57 + .20 * t), 0);
            qlcg_part_stem(b, STEM_TRUNK, 1, start, at, c->p->stem_r * .51, .23, angle, stem);
            crop_tea_branch(b, c, start, at, angle, leaf, small);
        } else {
            crop_between(start, trunk[1], paper ? forks[i % 2] : trunk[2], .10 + t * .62);
            double width = spread * (paper ? .82 - .19 * t : .87 - .37 * t);
            cereal_point(node, start, dir, width * .54, h * (.06 + t * .032), -width * .11);
            cereal_point(at, node, dir, width * .45, h * (paper ? .21 + .048 * (i % 2) : .16 - .045 * t),
                         width * (i % 2 ? .16 : -.06));
            double r = c->p->stem_r * (.50 - .21 * t);
            qlcg_part_stem(b, STEM_TRUNK, 3, start, node, r, .62, angle, stem);
            qlcg_part_stem(b, STEM_TRUNK, 4, node, at, r * .63, .23, angle, stem);
            if (!bare) {
                double canopy[3], crown[3];
                cereal_point(canopy, at, dir, width * .05, h * .047, 0);
                cereal_point(crown, canopy, dir, -width * .34, h * (.061 + .012 * (i % 2)), width * .23);
                LpRgb shade = qlcg_lp_mix(leaf, c->t->dark, paper ? .27 : .38);
                double layer = h * (paper ? .117 : .115);
                crop_canopy(b, canopy, angle, width * .77, layer, width * (paper ? .52 : .77), shade);
                crop_canopy(b, crown, angle + .47, width * .69, layer * .94,
                            width * (paper ? .63 : .74), qlcg_lp_lighten(leaf, .10));
                if (!small) {
                    double mark[3];
                    cereal_point(mark, at, dir, width * .39, h * .047, 0);
                    crop_outline(b, mark, angle - .20, c->p->leaf_len, c->p->leaf_w, -h * .028,
                                 leaf, paper ? LEAF_THREE : LEAF_TOOTH);
                }
            }
            if (paper) {
                double slot[3];
                crop_between(slot, trunk[0], trunk[1], .31 + .55 * t);
                crop_record_fruit(c, slot);
                if (c->s->fruit)
                    crop_fiber_strip(b, slot, angle, h * .15, c->p->stem_r * .89, c->t->fruit);
                if (c->s->bloom && i % 2 == 0) {
                    double size = c->p->bloom_size;
                    double catkin[3] = {at[0] + dir[0] * size * .24, at[1] - size * .43,
                                        at[2] + dir[1] * size * .24};
                    double end[3] = {catkin[0], catkin[1] - size * .81, catkin[2]};
                    crop_twig(b, at, catkin, angle, size * .08, stem);
                    qlcg_part_stem_mat(b, STEM_HERB, 0, catkin, end, size * .13, .39,
                                       angle, c->t->bloom, LP_MAT_BLOOM);
                }
            } else {
                crop_record_fruit(c, at);
                if (i % 2 == 0 && (c->s->bloom || c->s->fruit)) {
                    double berry[3] = {at[0], at[1] - c->p->fruit_size * .49, at[2]};
                    double size = c->s->fruit ? c->p->fruit_size : c->p->bloom_size;
                    LpRgb tone = c->s->fruit ? c->t->fruit : c->t->bloom;
                    crop_berry(b, berry, size * .48, size * .97, size * .48, 4, angle, tone,
                               c->s->fruit ? LP_MAT_FRUIT : LP_MAT_BLOOM);
                }
            }
        }
        if (i % 2 == 0) crop_record_snow(c, at);
    }
}

static void build_crop_sprout(LpBuilder *b, CropCtx *c) {
    double base[3] = {0, 0, 0};
    double h = c->h * (.80 + .20 * c->s->height);
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    double len = h * .60;
    double width = len * .61;
    LpRgb leaf = crop_leaf_tone(c);
    int stalked = c->p->habit == CROP_WOODY || c->p->habit == CROP_BOLL_SHRUB;
    double collar[3] = {0, h * .32, 0};
    if (stalked) crop_stem_seg(b, base, collar, c->p->stem_r * .21, .36, 3, leaf);
    for (int i = 0; i < 4; i++) {
        double a = phase + i * GOLDEN;
        double scale = .70 + .14 * i;
        const double *at = stalked ? collar : base;
        if (c->p->habit == CROP_GRAIN || c->p->habit == CROP_ALLIUM || c->p->habit == CROP_CANE) {
            cereal_blade(b, at, a, len * scale * .68, width * .36, len * (.83 + .22 * i),
                         len * (.75 + .24 * i), leaf, 2);
        } else if (c->p->produce == CROP_CARROT) {
            crop_carrot_leaf(b, at, a, len * scale, width * .46, len * .63, leaf, 1);
        } else {
            LpRgb tone = i % 2 ? qlcg_lp_lighten(leaf, .15) : leaf;
            crop_outline(b, at, a, len * scale, width * (1 - .14 * i),
                         len * (.34 + .19 * i), tone, LEAF_OVAL);
        }
    }
}

static void build_crop_wilt(LpBuilder *b, CropCtx *c) {
    int woody = c->p->habit == CROP_WOODY || c->p->habit == CROP_BOLL_SHRUB;
    double phase = qlcg_lp_rng_next(c->rng) * TAU;
    double h = c->h * c->s->height;
    int count = woody ? 4 : crop_count(c->p->stems + 1, 2, 1);
    LpRgb dry = qlcg_lp_wind_color(c->t->dry, woody ? LP_WIND_BARK : LP_WIND_LEAF);
    double origin[3] = {0, 0, 0}, trunk[3] = {c->sp * .09, h * .61, 0};
    if (woody) crop_stem_seg(b, origin, trunk, c->p->stem_r * .76, .29, 4, dry);
    for (int i = 0; i < count; i++) {
        double a = phase + i * GOLDEN, dir[2] = {cos(a), sin(a)};
        double base[3] = {0,0,0}, top[3];
        if (woody) crop_between(base, origin, trunk, .38 + i * .13);
        cereal_point(top, base, dir, c->sp * (.17 + .11 * (i % 3)), h * (.23 + .074 * (i % 3)), 0);
        crop_stem_seg(b, base, top, c->p->stem_r * (woody ? .43 : .64), .28, 3, dry);
        double len = c->p->leaf_len * (woody ? .26 : .46);
        cereal_blade(b, top, a + .48, len, c->p->leaf_w * .52,
                     len * .11, -fmin(len * .43, top[1] * .79), dry, 1);
    }
}

/* 带旋向和盖面茎段 */
static void crop_seg_rot(LpBuilder *b, const double p0[3], const double p1[3],
                         double r, double taper, int sides, double rot,
                         LpRgb col, int mat) {
    qlcg_part_stem_mat(b, STEM_HERB, (unsigned)(sides - 3), p0, p1, r, taper, rot, col, mat);
}

/* 带弧度叶片 */
static void crop_blade(LpBuilder *b, const double base[3], double dir, double len,
                       double w, double rise, double fall, LpRgb col) {
    qlcg_part_leaf(b, LEAF_BLADE, 0, base, dir, len, w, rise, fall, col, LP_MAT_SOLID);
}

static void crop_body_rot(LpBuilder *b, const double at[3], double x, double y, double z,
                          double rot_y, LpRgb color, int material) {
    qlcg_part_fruit(b, FRUIT_GRAIN, 0, at, x, y, z, rot_y, color, material);
}

static void crop_body(LpBuilder *b, const double at[3], double x, double y, double z,
                      LpRgb color, int material) {
    crop_body_rot(b, at, x, y, z, 0.0, color, material);
}

static void crop_coix_head(LpBuilder *b, CropCtx *c, const double at[3], double a) {
    double size = c->p->fruit_size;
    double x = cos(a), z = sin(a);
    LpRgb grain = c->t->fruit;
    if (c->p->produce == CROP_COIX) {
        double knee[3] = {at[0] + x * size * .35, at[1] + size * .66, at[2] + z * size * .35};
        double end[3] = {at[0] + x * size * 1.19, at[1] + size * .22, at[2] + z * size * 1.19};
        crop_stem_seg(b, at, knee, size * .030, .72, 3, grain);
        crop_stem_seg(b, knee, end, size * .022, .53, 3, grain);
        int branches = 4;
        for (int i = 0; i < branches; i++) {
            double t = (i + .4) / branches;
            double side = (i % 2 ? -1 : 1) * .43;
            double base[3] = {knee[0] + (end[0] - knee[0]) * t, knee[1] + (end[1] - knee[1]) * t,
                              knee[2] + (end[2] - knee[2]) * t};
            double tip[3] = {base[0] - z * size * side, base[1] - size * .22, base[2] + x * size * side};
            crop_stem_seg(b, base, tip, size * .015, .44, 3, grain);
            for (int j = 1; j <= 2; j++) {
                double u = j * .45;
                double seed[3] = {base[0] + (tip[0] - base[0]) * u, base[1] + (tip[1] - base[1]) * u,
                                  base[2] + (tip[2] - base[2]) * u};
                double radius = size * .10;
                LpRgb color = j == 2 ? qlcg_lp_lighten(grain, .12) : grain;
                crop_body(b, seed, radius, size * .12, radius, color, LP_MAT_FRUIT);
            }
        }
    }
}

static void build_crop_coix(LpBuilder *b, CropCtx *c, int simple) {
    int coix = c->p->produce == CROP_COIX;
    int stubble = c->def->state == PD_STATE_NORMAL &&
                  ((!coix && c->season == PD_SEASON_AUTUMN) || c->season == PD_SEASON_WINTER);
    int stalks = simple ? (c->p->stems + 1) / 2 : c->p->stems;
    double h = c->h * c->s->height;
    for (int i = 0; i < stalks; i++) {
        double a = i * GOLDEN + qlcg_lp_rng_next(c->rng) * .33;
        double r = c->sp * (.15 + .59 * qlcg_lp_rng_next(c->rng));
        double base[3] = {cos(a) * r, 0, sin(a) * r};
        double height = h * (.79 + .24 * qlcg_lp_rng_next(c->rng));
        if (stubble) height *= c->season == PD_SEASON_AUTUMN ? .21 : .15;
        double lean = stubble ? .02 : .10;
        double tip[3] = {base[0] + cos(a) * c->sp * lean, height, base[2] + sin(a) * c->sp * lean};
        LpRgb straw = qlcg_lp_mix(c->t->dry, c->t->fruit, .63);
        crop_stem_seg(b, base, tip, c->p->stem_r, stubble ? .9 : .44, 4, stubble || c->s->fruit ? straw : c->t->stem);
        if (stubble) {
            crop_blade(b, base, a + .64, c->sp * .39, c->p->leaf_w * .55, height * .21, height * .09, straw);
            if (c->season == PD_SEASON_WINTER && i == 0) crop_record_snow(c, base);
            continue;
        }
        int leaves = simple ? 2 : (c->season == PD_SEASON_SPRING ? 3 : 4);
        for (int j = 0; j < leaves; j++) {
            double t = .21 + .15 * j;
            double node[3] = {base[0] + (tip[0] - base[0]) * t, height * t, base[2] + (tip[2] - base[2]) * t};
            double len = c->p->leaf_len * c->s->leaf_len * (1 - .10 * j);
            crop_blade(b, node, a + j * 2.75, len, c->p->leaf_w, len * .58, len * .17,
                       c->s->fruit ? straw : j % 2 ? c->t->dark : c->t->leaf);
        }
        if (c->s->fruit) {
            qlcg_lp_socket(b, tip, LP_SOCKET_FRUIT_CROP);
            crop_coix_head(b, c, tip, a);
        } else if (c->def->state == PD_STATE_FLOWERING || (coix && c->s->bloom)) {
            crop_body(b, tip, c->p->fruit_size * .12, c->p->fruit_size * .34, c->p->fruit_size * .12,
                      c->t->bloom, LP_MAT_BLOOM);
        }
    }
}

/* 幼苗状态构建 */
static void build_coix_seedling(LpBuilder *b, CropCtx *c) {
    double base[3] = { 0.0, 0.0, 0.0 };
    double h = c->h * 0.28;
    double tip[3] = { 0.0, h, 0.0 };
    crop_stem_seg(b, base, tip, c->p->stem_r * 0.6, 0.5, 4, c->t->stem);
    int leaves = 4;
    for (int i = 0; i < leaves; i++) {
        double a = (double)i * (TAU / (double)leaves);
        double len = c->sp * 0.35;
        crop_blade(b, tip, a, len, len * 0.38, len * 0.25, len * 0.15, c->t->leaf);
    }
}

/* 枯萎状态构建 */
static void build_coix_withered(LpBuilder *b, CropCtx *c) {
    double h = c->h * 0.55;
    double sp = c->sp * 0.55;
    int stalks = c->p->stems > 1 ? c->p->stems : 3;
    for (int i = 0; i < stalks; i++) {
        double a = (double)i * (TAU / (double)stalks);
        double rad = sp * (.32 + .06 * (double)(i % 3));
        double base[3] = { cos(a) * rad, 0.0, sin(a) * rad };
        double tip[3] = {
            base[0] + cos(a + 0.6) * sp * 0.35,
            h * (0.35 + 0.35 * qlcg_lp_rng_next(c->rng)),
            base[2] + sin(a + 0.6) * sp * 0.35
        };
        crop_seg_rot(b, base, tip, c->p->stem_r * 0.8, 0.3, 5,
                     (double)i * 0.67 + 0.31, c->t->dry, LP_MAT_SOLID);
    }
}

/* 添加积雪与果实挂点 */
static void crop_add_sockets(LpBuilder *b, CropCtx *c) {
    for (int i = 0; i < c->sockets->fruit_count; i++) {
        qlcg_lp_socket(b, c->sockets->fruit_pts[i],
                      c->p->fiber ? LP_SOCKET_FRUIT_FIBER : LP_SOCKET_FRUIT);
    }
    if (c->season == PD_SEASON_WINTER) {
        for (int i = 0; i < c->sockets->snow_count && i < 4; i++) {
            int kind = (c->sockets->snow_pts[i][1] > c->h * 0.25)
                       ? LP_SOCKET_SNOW_CANOPY : LP_SOCKET_SNOW_GROUND;
            qlcg_lp_socket(b, c->sockets->snow_pts[i], kind);
        }
    }
}

/* 农作物主构建入口 */
void qlcg_pa_build_crop(LpBuilder *b, const PdDef *def, int season, int form,
                        const CropProfile *profile) {
    CropProfile current = *profile;
    double branches = qlcg_pa_pnum(def, "formulaBranchFactor", 1);
    current.stems = qlcg_pa_js_round(current.stems * branches);
    current.branches = qlcg_pa_js_round(current.branches * branches);
    current.leaf_len *= qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    current.bloom_size *= qlcg_pa_pnum(def, "formulaFlowerFactor", 1);
    current.fruit_size *= qlcg_pa_pnum(def, "formulaFruitFactor", 1);
    const CropProfile *p = &current;
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    CropSeason s = crop_season_of(def, season, p);
    CropTone t;
    crop_tones_of(def, &s, &t);
    CropSockets skts;
    memset(&skts, 0, sizeof(skts));

    double base_h = qlcg_pa_pnum(def, "height", 1.5);
    double base_sp = qlcg_pa_pnum(def, "spread", base_h * 0.4);
    if (p->height_scale > 0) base_h *= p->height_scale;
    if (p->spread_scale > 0) base_sp *= p->spread_scale;

    CropCtx c = {
        .def = def, .p = p, .s = &s, .t = &t,
        .rng = &rng, .sockets = &skts,
        .h = base_h, .sp = base_sp, .season = season
    };

    int simple = form == VEG_FORM_SIMPLE;
    if (p->produce == CROP_RICE || p->produce == CROP_WHEAT) {
        if (p->produce == CROP_RICE) build_crop_rice(b, &c, simple);
        else build_crop_wheat(b, &c, simple);
        crop_add_sockets(b, &c);
        return;
    }
    if (p->produce == CROP_COIX) {
        if (!simple && def->state == PD_STATE_WITHERED)
            build_coix_withered(b, &c);
        else if (!simple && def->state == PD_STATE_SEEDLING)
            build_coix_seedling(b, &c);
        else {
            if (def->state == PD_STATE_SUBADULT) { c.h *= .78; c.sp *= .75; }
            build_crop_coix(b, &c, simple);
        }
        crop_add_sockets(b, &c);
        return;
    }
    if (def->state == PD_STATE_SEEDLING) {
        build_crop_sprout(b, &c);
        return;
    }
    if (def->state == PD_STATE_WITHERED) {
        build_crop_wilt(b, &c);
        return;
    }
    CropProfile younger = *p;
    if (def->state == PD_STATE_SUBADULT) {
        c.h *= .78;
        c.sp *= .75;
        younger.stem_r *= .76;
        younger.leaf_len *= .68;
        younger.leaf_w *= .73;
        c.p = &younger;
    }

    switch (p->habit) {
    case CROP_CANE:       build_crop_cane(b, &c, simple); break;
    case CROP_BRASSICA:   build_crop_brassica(b, &c, simple); break;
    case CROP_FIBER_HERB: build_crop_fiber(b, &c, simple); break;
    case CROP_BOLL_SHRUB: build_crop_cotton(b, &c, simple); break;
    case CROP_GRAIN:      build_crop_millet(b, &c, simple); break;
    case CROP_STEM_HERB:  build_crop_herb(b, &c, simple); break;
    case CROP_ALLIUM:    build_crop_allium(b, &c, simple); break;
    case CROP_ROSETTE:   build_crop_rosette(b, &c, simple); break;
    case CROP_FLOATING:  build_crop_floating(b, &c, simple); break;
    case CROP_WOODY:     build_crop_woody(b, &c, simple); break;
    }
    crop_add_sockets(b, &c);
}
