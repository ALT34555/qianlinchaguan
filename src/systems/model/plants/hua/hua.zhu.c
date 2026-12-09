/* hua.zhu */

#include "hua_model.h"
#include "systems/model/plants/bamboo_growth.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>

QLCG_SPECIES_FORMULA(hua, zhu, BAMBOO, EVERGREEN, 4, 7, FORM_SITE_SNOW | FORM_SITE_SEED, 0);

typedef struct {
    const char *culm, *leaf;
    double height, spread;
    int culms;
} GardenBambooShape;

static const GardenBambooShape shapes[] = {
    {"#508551", "#3F8149", 1.0, 1.0, 0},
    {"#88AE58", "#78A541", 1.10, .90, -1},
    {"#398477", "#2D7561", .93, 1.14, 1},
};

static const HuaSeedProfile bamboo_seed = {HUA_GRAINS, 8, .046, 2.65, "#C1A674"};

static void build_simple(LpBuilder *b, const PdDef *def) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1.0)));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", qlcg_pa_pnum(def, "spread", h * 0.3)));

    const GardenBambooShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    LpRgb leaf = qlcg_lp_wind_color(qlcg_lp_hex(shape->leaf, 65, 130, 74), LP_WIND_LEAF);
    LpRgb culm = qlcg_lp_wind_color(qlcg_lp_hex(shape->culm, 78, 129, 76), LP_WIND_BARK);

    double o[3] = { 0, 0, 0 };

    double tree_top[3] = { 0, h * .84, 0 };
    qlcg_part_stem(b, STEM_HERB, 1, o, tree_top, h * .025, 1.0, 0.0, culm);
    double crown[3] = {0, h * .64, 0};
    qlcg_part_crown(b, CROWN_SHRUB, 0, crown, r, h * .29, r, 0.0, leaf);
    if (def->state == PD_STATE_FRUITING) {
        double yaw = qlcg_pa_pnum(def, "formulaPhase", 0) + 1.2;
        double tip[3] = {cos(yaw) * r * .78, h * .91, sin(yaw) * r * .78};
        qlcg_part_stem(b, STEM_HERB, 0, tree_top, tip, h * .011, .32, yaw, culm);
        HuaSeedProfile grain = bamboo_seed;
        grain.divisions = 2;
        double size = shape->spread * qlcg_pa_pnum(def, "formulaFruitFactor", 1);
        qlcg_pa_hua_seed(b, tip, &grain, size, 1);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    static const double density[] = {.72, 1.0, .83, .57};
    const GardenBambooShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 6.0) * shape->height;
    int culms = qlcg_pa_js_round(qlcg_pa_pnum(def, "culms", 4.0)) + shape->culms;
    if (culms < 2) culms = 2;
    double culm_r = qlcg_pa_pnum(def, "trunkRadius", height * 0.022);
    if (culm_r < 0.04) culm_r = 0.04;
    double spread = qlcg_pa_pnum(def, "spread", height * 0.16) * shape->spread;
    double node_step = qlcg_pa_pnum(def, "nodeStep", height * 0.18);
    if (node_step < 0.35) node_step = 0.35;
    int blades = qlcg_pa_js_round(qlcg_pa_pnum(def, "blades", 12.0) * (season == PD_SEASON_NONE ? 1.0 : density[season]));
    if (blades < 3) blades = 3;
    double leaf_len = qlcg_pa_pnum(def, "frondLength", height * 0.16);
    LpRgb stem = qlcg_lp_wind_color(qlcg_lp_hex(shape->culm, 78, 129, 76), LP_WIND_BARK);
    LpRgb node = qlcg_pa_deepen(stem, 0.3);
    LpRgb leaf = qlcg_lp_wind_color(qlcg_lp_hex(shape->leaf, 65, 130, 74), LP_WIND_LEAF);
    LpRgb leaf_dark = qlcg_pa_deepen(leaf, season == PD_SEASON_AUTUMN ? .28 : .19);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 6.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.1);

    const BambooGrowth growth = {
        .height = height, .spread = spread, .culm_radius = culm_r, .node_step = node_step,
        .leaf_length = leaf_len, .lean = qlcg_pa_pnum(def, "lean", 0.08), .jitter = jitter,
        .culms = culms, .blades = blades, .sides = sides,
        .stem = stem, .node = node, .leaf = leaf, .leaf_dark = leaf_dark,
    };
    BambooTwig *twigs = malloc((size_t)culms * BAMBOO_TWIGS_PER_CULM * sizeof(*twigs));
    double (*tops)[3] = malloc((size_t)culms * sizeof(*tops));
    qlcg_pa_bamboo_culms(b, &growth, rand, twigs, tops);
    int top_count = tops ? culms : 0;
    for (int i = 0; i < 2; i++) {
        double a = qlcg_lp_rng_next(rand) * TAU;
        double rad = spread * (0.3 + qlcg_lp_rng_next(rand) * 0.5);
        double sc[3] = { cos(a) * rad, 0, sin(a) * rad };
        double width = culm_r * .9 * (.8 + .4 * qlcg_lp_rng_next(rand));
        for (int j = 1; j < 4; j++) qlcg_lp_rng_next(rand);
        double shoot_tip[3] = { sc[0], sc[1] + height * .07, sc[2] };
        qlcg_part_stem(b, STEM_HERB, 1, sc, shoot_tip, width, 0.0, a, stem);
    }
    if (season == PD_SEASON_WINTER && qlcg_pa_has_snow_target(def, "canopy"))
        for (int i = 0; i < top_count; i++) qlcg_lp_socket(b, tops[i], LP_SOCKET_SNOW_CANOPY);
    int seeds = qlcg_pa_hua_seed_count(def, season);
    for (int i = 0; i < top_count && i < seeds; i++) {
        if (def->state == PD_STATE_FRUITING) {
            double sb[3] = { tops[i][0], tops[i][1] - 0.02, tops[i][2] };
            double up[3] = { 0.0, 1.0, 0.0 };
            double stem_tip[3] = { sb[0] + up[0] * (0.046 * shape->spread * 2.65 * 0.50 + 0.02),
                                   sb[1] + up[1] * (0.046 * shape->spread * 2.65 * 0.50 + 0.02),
                                   sb[2] + up[2] * (0.046 * shape->spread * 2.65 * 0.50 + 0.02) };
            qlcg_part_stem(b, STEM_HERB, 0, sb, stem_tip, fmax(0.008, culm_r * 0.25), 0.45, 0.0, stem);
        }
        qlcg_pa_hua_seed(b, tops[i], &bamboo_seed, shape->spread, def->state == PD_STATE_FRUITING);
    }
    free(twigs);
    free(tops);
}

static void build_seedling(LpBuilder *b, const PdDef *def) {
    double snow_at[3];
    double leaf_r = qlcg_pa_bamboo_seedling(b, def, 1.0, 1.0, snow_at);
    if (qlcg_pa_wants_snow_on(def, "canopy"))
        qlcg_pa_snow_cap(b, def, snow_at, leaf_r * .8, .7);
}

static void build_withered(LpBuilder *b, const PdDef *def) {
    double height = qlcg_pa_pnum(def, "height", 4.0);
    if (height < 1.3)
        qlcg_pa_bamboo_withered_short(b, def, height);
    else
        qlcg_pa_bamboo_withered(b, def, 1.0, 1.0, 0);
}

void qlcg_plant_hua_zhu(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && (def->state == PD_STATE_NORMAL || def->state == PD_STATE_FRUITING)) {
        build_simple(b, def);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: build_seedling(b, def); break;
        case PD_STATE_WITHERED: build_withered(b, def); break;
        default: build_adult(b, def, season); break;
    }
}
