#include "shore_plants.h"
#include "../plant_formula_data.h"
#include "../items/plant_parts.h"

#include <math.h>
#include <string.h>

#define SHORE_TAU 6.28318530717958647692

enum { KELP, WAKAME, SARGASSUM, SEA_LETTUCE, RED_ALGA, HORNWORT, HYDRILLA, PONDWEED };

typedef struct {
    const char *id;
    const char *dark, *body, *light;
} ShorePlant;

static const ShorePlant plants[] = {
    [KELP]        = {"shui.haidai",    "403523", "927445", "c1a665"},
    [WAKAME]      = {"shui.qundaicai", "353926", "747d42", "b3a55e"},
    [SARGASSUM]   = {"shui.maweizao",  "3e4227", "777644", "c29b50"},
    [SEA_LETTUCE] = {"shui.shichun",   "20452e", "4e9440", "9dbe57"},
    [RED_ALGA]    = {"shui.shihuacai", "552c37", "9e4654", "cf8180"},
    [HORNWORT]    = {"shui.jinyuzao",  "274930", "558348", "a3ad57"},
    [HYDRILLA]    = {"shui.heizao",    "173e31", "306f48", "84a653"},
    [PONDWEED]    = {"shui.zhucao",    "3d4230", "76834e", "b59b64"},
};
_Static_assert(sizeof plants / sizeof *plants == SHORE_PLANT_COUNT, "shore plant count");

typedef struct {
    LpBuilder *builder;
    LpRgb stem, leaf, tip;
    double variant;
    double branch_factor, blade_factor, reach_factor;
    int simple, young;
} ShoreGrowth;

typedef struct {
    double point[4][3];
    int segments;
} ShoreShoot;

static const double origin[3] = {0, 0, 0};

static int tier_count(const ShoreGrowth *g, int adult_count) {
    double fill = g->branch_factor;
    return (int)fmin(adult_count, fmax(1, floor(adult_count * fill + .5)));
}

static void offset(double out[3], const double at[3], double angle,
                   double reach, double rise, double side) {
    out[0] = at[0] + cos(angle) * reach - sin(angle) * side;
    out[1] = at[1] + rise;
    out[2] = at[2] + sin(angle) * reach + cos(angle) * side;
}

static void strand(const ShoreGrowth *g, const double from[3], const double to[3],
                   double radius, double tip_radius, unsigned shape, double phase) {
    qlcg_part_stem(g->builder, STEM_HERB, shape, from, to,
                   radius, tip_radius / radius, phase, g->stem);
}

static ShoreShoot shoot(const ShoreGrowth *g, double bearing, double height, double bend,
                        double sway, double phase, double base_radius) {
    double base[3];
    offset(base, origin, bearing, .036, 0, 0);
    ShoreShoot path = {.segments = g->simple ? 2 : 3};
    for (int i = 0; i <= path.segments; i++) {
        double t = (double)i / path.segments;
        offset(path.point[i], base, bearing, bend * g->reach_factor * t * t, height * t,
               sway * t * sin(4.0 * t + phase));
        if (i) {
            double r = base_radius * (1.0 - .77 * (i - 1) / path.segments);
            double tip = base_radius * (1.0 - .77 * t);
            strand(g, path.point[i - 1], path.point[i], r, tip, 0, bearing);
        }
    }
    return path;
}

static void node_at(const ShoreShoot *s, double t, double out[3]) {
    double progress = t * s->segments;
    int node = (int)progress;
    if (node >= s->segments) node = s->segments - 1;
    double fraction = progress - node;
    for (int axis = 0; axis < 3; axis++) {
        double from = s->point[node][axis];
        out[axis] = from + fraction * (s->point[node + 1][axis] - from);
    }
}

static LpRgb leaf_tone(const ShoreGrowth *g, double t) {
    return qlcg_lp_wind_color(qlcg_lp_mix(g->leaf, g->tip, t), LP_WIND_LEAF);
}

static void blade(const ShoreGrowth *g, PlantLeafShape shape, unsigned lobes, const double at[3],
                  double bearing, double reach, double rise, double width, double ruffle, double age) {
    qlcg_part_leaf(g->builder, shape, lobes, at, bearing, reach * g->reach_factor, width * g->blade_factor, rise + ruffle,
                   ruffle, leaf_tone(g, age), LP_MAT_SOLID);
}

QLCG_SPECIES_FORMULA_TONES(shui, haidai, SEA_BLADE, MARINE_BROWN, 6, 1, 0, 0,
                          "#403523", "#927445", "#c1a665");

static void kelp(const ShoreGrowth *g) {
    static const double leaves[][4] = {
        {-.55, 2.12, .56, .42}, {1.84, 1.68, .81, .35},
        {3.63, 1.38, .65, .36}, {4.82, 1.03, .66, .29},
        {.71, 1.53, .64, .37}, {2.80, .72, .51, .24},
    };
    const double neck[3] = {.024, .18, .012}, top[3] = {.043, .33, .019};
    if (g->simple) {
        strand(g, origin, top, .057, .021, 0, 0);
    } else {
        strand(g, origin, neck, .066, .042, 1, 0);
        strand(g, neck, top, .042, .021, 1, 0);
    }
    int count = tier_count(g, g->simple ? 2 : g->variant < 0 ? 5 : 6);
    for (int i = 0; i < count; i++) {
        double at[3], a = leaves[i][0];
        offset(at, origin, a, .035, .22 + .041 * cos(a), 0);
        double rise = leaves[i][1] * (1 + .12 * g->variant * cos(a));
        double reach = leaves[i][2] * (1 - .22 * g->variant);
        double width = leaves[i][3] * (1 + .20 * g->variant);
        blade(g, LEAF_BLADE, 0, at, a + .32 * g->variant, reach, rise, width,
              .19 * rise, .14 + .06 * i);
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, qundaicai, SEA_BLADE, MARINE_BROWN, 3, 1, 0, 0,
                          "#353926", "#747d42", "#b3a55e");

static void wakame(const ShoreGrowth *g) {
    const double collar[3] = {.011, .12, 0}, top[3] = {.031, .28, .026};
    strand(g, origin, collar, .047, .027, 0, 0);
    strand(g, collar, top, .027, .020, 0, 0);
    blade(g, LEAF_LINEAR, g->simple ? 5 : 7, top, 1.1, .37 + .18 * g->variant,
          1.42, .74 - .17 * g->variant, .31, .37);
    if (!g->young)
        blade(g, LEAF_LINEAR, 5, (double[]){-.012, .105, .015}, -.8, .42, .67, .25, .15, .19);
    if (!g->simple && !g->young && g->branch_factor > .90)
        blade(g, LEAF_BLADE, 0, (double[]){.017, .144, -.01}, 2.8, .32, .45, .22, .10, .25);
}

QLCG_SPECIES_FORMULA_TONES(shui, maweizao, SEA_BRANCH, MARINE_BROWN, 4, 3, 0, 0,
                          "#3e4227", "#777644", "#c29b50");

static void sargassum(const ShoreGrowth *g) {
    static const double stalks[][2] = {{.30,.93}, {2.63,1.12}, {4.66,.73}, {1.31,.63}};
    int count = tier_count(g, g->simple ? 1 : g->variant < 0 ? 3 : 4);
    int leaves = g->young ? 2 : g->simple ? 4 : 3;
    for (int i = 0; i < count; i++) {
        int k = g->simple ? 1 : i;
        double a = stalks[k][0], h = stalks[k][1];
        ShoreShoot stem = shoot(g, a, h, .33 + .14 * g->variant, .06, i, .027);
        for (int j = 0; j < leaves; j++) {
            double at[3], bearing = a + (j % 2 ? 1.64 : -1.16);
            node_at(&stem, .28 + .19 * j, at);
            double reach = .18 - .019 * j;
            blade(g, LEAF_LANCE, 0, at, bearing, reach, .095, .052 - .006 * j, .021, .24);
            if (!g->young && (j == 1 || (g->simple && j == 2))) {
                double air[3], r = .036 + .007 * g->variant;
                offset(air, at, bearing, reach * .50, .052, 0);
                qlcg_part_fruit(g->builder, FRUIT_BERRY, 0, air, r, r * 1.20, r,
                                 bearing, leaf_tone(g, .59), LP_MAT_SOLID);
            }
        }
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, shichun, SEA_FAN, AQUATIC, 7, 1, 0, 0,
                          "#20452e", "#4e9440", "#9dbe57");

static void sea_lettuce(const ShoreGrowth *g) {
    static const double fronds[][4] = {
        {.3,.53,.49,.43}, {1.38,.47,.55,.38}, {2.49,.65,.44,.41},
        {3.48,.47,.48,.39}, {4.71,.58,.52,.42}, {5.6,.44,.43,.37}, {1.86,.32,.40,.35},
    };
    int count = tier_count(g, g->simple ? 4 : g->variant < 0 ? 5 : 7);
    for (int i = 0; i < count; i++) {
        int k = g->simple ? (i * 2 + 1) % 7 : i;
        double at[3], a = fronds[k][0];
        offset(at, origin, a, .027, .013, 0);
        double height = fronds[k][1] * (1 + .23 * g->variant);
        double reach = fronds[k][2] * (1 - .20 * g->variant);
        blade(g, g->simple ? LEAF_OBOVATE : LEAF_FAN, g->simple ? 0 : 5,
              at, a, reach, height, fronds[k][3], .55 * height, .31 + .04 * (i % 3));
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, shihuacai, SEA_BRANCH, MARINE_RED, 5, 2, 0, 0,
                          "#552c37", "#9e4654", "#cf8180");

static void red_alga(const ShoreGrowth *g) {
    int count = tier_count(g, g->simple ? 3 : g->variant < 0 ? 4 : 5);
    for (int i = 0; i < count; i++) {
        double a = i * SHORE_TAU / count + .28;
        double h = .37 + .22 * (.5 + .5 * sin(i * 2.44 + g->variant));
        double root[3], elbow[3], shoulder[3], tip[3], branch[3];
        offset(root, origin, a, .019, 0, 0);
        offset(elbow, root, a, .14, h * .46, .018);
        offset(shoulder, root, a, .24, h * .72, -.023);
        offset(tip, root, a, .29 + .09 * g->variant, h, .04 + .054 * g->variant);
        strand(g, root, elbow, .033, .028, 2, a);
        if (g->simple || g->young) {
            strand(g, elbow, tip, .028, .007, 2, a);
        } else {
            strand(g, elbow, shoulder, .028, .019, 2, a);
            strand(g, shoulder, tip, .019, .007, 2, a);
            double first = a - .94 * (1 + .21 * g->variant);
            double second = a + .88 * (1 + .21 * g->variant);
            offset(branch, elbow, first, .13, h * .32, 0);
            strand(g, elbow, branch, .019, .005, 2, first);
            offset(branch, shoulder, second, .095, h * .21, 0);
            strand(g, shoulder, branch, .019, .005, 2, second);
        }
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, jinyuzao, SEA_WHORL, AQUATIC, 3, 6, 0, 0,
                          "#274930", "#558348", "#a3ad57");

static void hornwort(const ShoreGrowth *g) {
    static const double heights[] = {.86, .76, 1.06};
    int count = tier_count(g, g->simple ? 1 : 3);
    for (int i = 0; i < count; i++) {
        double a = i * SHORE_TAU / 3 + .39;
        ShoreShoot stem = shoot(g, a, heights[g->simple ? 2 : i],
                              .245 + .13 * g->variant, .045, i, .018);
        int levels = !g->simple && !g->young && i == 2 ? 3 : 2;
        for (int level = 0; level < levels; level++) {
            double at[3], reach = .192 - .024 * level;
            node_at(&stem, .26 + level * (g->simple ? .40 : .25), at);
            for (int j = 0; j < 2; j++) {
                double bearing = a + j * SHORE_TAU / 2 + (.78 + .31 * g->variant) * level;
                blade(g, LEAF_NEEDLE, 3, at, bearing, reach, .086, .061, .018, .22 + .08 * level);
            }
        }
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, heizao, SEA_WHORL, AQUATIC, 2, 12, 0, 0,
                          "#173e31", "#306f48", "#84a653");

static void hydrilla(const ShoreGrowth *g) {
    int count = tier_count(g, g->simple ? 1 : 2);
    for (int i = 0; i < count; i++) {
        double a = i * SHORE_TAU / 3 + .35, height = i == 0 ? 1.24 : (.93 + .10 * g->variant);
        ShoreShoot stem = shoot(g, a, height, .164, .04, i, .021);
        int levels = g->simple || g->young ? 2 : 4;
        for (int level = 0; level < levels; level++) {
            double at[3];
            node_at(&stem, .24 + level * (g->simple ? .37 : .19), at);
            for (int j = 0; j < 3; j++) {
                double bearing = a + j * SHORE_TAU / 3 + level * .64;
                double reach = (.234 - .026 * level) * (1 + .11 * sin(j + i) + .19 * g->variant);
                blade(g, LEAF_LANCE, 0, at, bearing, reach, .074 + .016 * level + .04 * g->variant,
                      .061 - .008 * level, .014, .17 + .07 * level);
            }
        }
    }
}

QLCG_SPECIES_FORMULA_TONES(shui, zhucao, SEA_WHORL, AQUATIC, 3, 4, 0, 0,
                          "#3d4230", "#76834e", "#b59b64");

static void pondweed(const ShoreGrowth *g) {
    static const double heights[] = {.78, 1.24, 1.03};
    int count = tier_count(g, g->simple ? 1 : 3);
    for (int i = 0; i < count; i++) {
        int n = g->simple ? 1 : i;
        double a = n * SHORE_TAU / 3 + .38;
        ShoreShoot stem = shoot(g, a, heights[n], .253 + .15 * g->variant, .089, n, .021);
        int leaves = g->young ? 2 : g->simple ? 3 : 4;
        for (int j = 0; j < leaves; j++) {
            double at[3], bearing = a + (j % 2 ? -1.58 : 1.15) + .12 * n;
            node_at(&stem, .21 + j * .186, at);
            blade(g, LEAF_LINEAR, 3, at, bearing, .30 - .022 * j, .17 + .088 * cos(j * .72),
                  .086 - .007 * j + .019 * g->variant, .085, .29 + .09 * (j % 2));
        }
    }
}

int qlcg_shore_plant_index(const char *id) {
    if (!id || strncmp(id, "shui.", 5)) return -1;
    size_t len = strcspn(id, "@");
    for (int i = 0; i < SHORE_PLANT_COUNT; i++) {
        const char *key = plants[i].id;
        if (strlen(key) == len && !memcmp(id, key, len)) return i;
    }
    return -1;
}

int qlcg_shore_plant_assemble_formula(LpBuilder *b, int index, int form, double variation,
                                      const PlantFormula *formula) {
    if ((unsigned)index >= SHORE_PLANT_COUNT || (unsigned)form >= SHORE_FORM_COUNT) return 0;
    static void (*const build[])(const ShoreGrowth *) = {
        [KELP] = kelp, [WAKAME] = wakame, [SARGASSUM] = sargassum, [SEA_LETTUCE] = sea_lettuce,
        [RED_ALGA] = red_alga, [HORNWORT] = hornwort, [HYDRILLA] = hydrilla, [PONDWEED] = pondweed,
    };
    const ShorePlant *plant = &plants[index];
    ShoreGrowth growth = {
        .builder = b,
        .stem = qlcg_lp_wind_color(qlcg_lp_hex(plant->dark, 0, 0, 0), LP_WIND_LEAF),
        .leaf = qlcg_lp_hex(plant->body, 0, 0, 0),
        .tip = qlcg_lp_hex(plant->light, 0, 0, 0),
        .variant = variation,
        .branch_factor = formula ? formula->branch_factor : 1,
        .blade_factor = formula ? formula->leaf_factor : 1,
        .reach_factor = formula ? formula->branch_reach : 1,
        .simple = form == SHORE_SIMPLE,
        .young = formula && formula->stage == PD_STATE_SEEDLING,
    };
    build[index](&growth);
    double bottom = INFINITY;
    for (int i = 0; i < b->count; i++)
        for (int j = 0; j < b->faces[i].n; j++)
            bottom = fmin(bottom, b->faces[i].pos[3 * j + 1]);
    if (isfinite(bottom) && bottom != 0) {
        for (int i = 0; i < b->count; i++)
            for (int j = 0; j < b->faces[i].n; j++)
                b->faces[i].pos[3 * j + 1] -= bottom;
    }
    return b->count > 0;
}
