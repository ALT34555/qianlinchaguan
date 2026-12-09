/* shu.mumian */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, mumian, WIDE_TREE, DECIDUOUS, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.14, 0.80, 1.18, -1},
    {0.89, 1.23, 0.87, 1},
};

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0, 4, 1);
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    qlcg_pa_shu_simple_crown(b, def, season_growth(def, season).size);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    int subadult = def->state == PD_STATE_SUBADULT;
    double height = subadult ? 6.2 : 12.0;
    double trunk = subadult ? 3.4 : 6.6;
    height *= shape->height;
    trunk *= shape->trunk;
    double radius = subadult ? 0.26 : 0.48;
    double canopy = subadult ? 2.4 : 4.6;
    canopy *= shape->crown;
    int limbs = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "limbCount", 4) + shape->branches, 3, 16));
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    LpRgb light = qlcg_pa_tone(def, "barkLight", 1);
    LpRgb dark = qlcg_pa_tone(def, "barkDark", 1);
    LpOpts opts = qlcg_lp_opts();
    opts.rand = &rng;
    opts.jitter = 0.04;
    opts.radius_ratio = 0.56;
    qlcg_pa_woody_upright(b, (double[]){0, 0, 0}, 0, trunk * 0.24, radius * 1.75, radius * 1.75, opts.radius_ratio, 6, bark, &opts);
    opts.radius_ratio = 0.65;
    qlcg_pa_woody_upright(b, (double[]){0, trunk * 0.18, 0}, 0, trunk * 0.82, radius * 0.88, radius * 0.80, opts.radius_ratio, 6, bark, &opts);

    int spines = (int)fmax(4, qlcg_pa_js_round(height * 1.2));
    double sp_norm = 1.0 / sqrt(1.0 + 0.18 * 0.18);
    for (int i = 0; i < spines; i++) {
        double a = qlcg_lp_rng_next(&rng) * TAU;
        double y = trunk * (0.24 + qlcg_lp_rng_next(&rng) * 0.58);
        double t_y = (y - trunk * 0.18) / (trunk * 0.82);
        double sc = 1.0 - 0.35 * t_y;
        double rx_y = radius * 0.88 * sc;
        double rz_y = radius * 0.80 * sc;
        double c = cos(a), s = sin(a);
        double start[3] = {c * rx_y * 0.55, y, s * rz_y * 0.55};
        double dir[3] = {c * sp_norm, 0.18 * sp_norm, s * sp_norm};
        double r_a = sqrt(c * rx_y * c * rx_y + s * rz_y * s * rz_y);
        LpOpts spine = qlcg_lp_opts();
        spine.sides = 3;
        spine.tip_ratio = 0.02;
        spine.cap = 0;
        qlcg_pa_woody_stem(b, start, dir, r_a * 0.45 + 0.10, 0.045, dark, &spine);
    }

    double tips[3][16][3], nodes[3 * 16 * 3][3];
    int node_count = 0;
    for (int tier = 0; tier < 3; tier++) {
        double y = trunk * (0.62 + 0.42 * (tier + 1) / 4);
        double length = canopy * (1 - tier * 0.22);
        for (int i = 0; i < limbs; i++) {
            double a = tier * (PI / limbs + 0.3) + i * TAU / limbs + (qlcg_lp_rng_next(&rng) - 0.5) * 0.25;
            double up = 0.12 + tier * 0.08 + (qlcg_lp_rng_next(&rng) - 0.5) * 0.06;
            double dir[3] = {cos(a) * cos(up), sin(up), sin(a) * cos(up)};
            double len = length * (0.85 + qlcg_lp_rng_next(&rng) * 0.25);
            qlcg_pa_limb_to(b, (double[]){0, y, 0}, dir, len, radius * (0.38 - tier * 0.08),
                            light, tips[tier][i]);
            double *mid = nodes[node_count++];
            mid[0] = dir[0] * len * 0.55;
            mid[1] = y + dir[1] * len * 0.55;
            mid[2] = dir[2] * len * 0.55;
            double *tip = nodes[node_count++];
            for (int axis = 0; axis < 3; axis++) tip[axis] = tips[tier][i][axis];
            double fork = a + (i % 2 == 0 ? 0.65 : -0.65);
            qlcg_pa_limb_to(b, mid, (double[]){cos(fork) * 0.92, 0.18, sin(fork) * 0.92},
                            len * 0.38, radius * 0.18, light, nodes[node_count++]);
        }
    }

    if (def->state == PD_STATE_NORMAL || def->state == PD_STATE_FRUITING) {
        LpRng fruit_rng;
        qlcg_lp_rng_seed(&fruit_rng, def->build_seed ^ 0x62b9c431u);
        LpOpts fruit = qlcg_lp_opts();
        fruit.mat = LP_MAT_FRUIT;
        fruit.rand = &fruit_rng;
        fruit.jitter = 0.15;
        LpRgb cotton = qlcg_lp_hex("#f5f5f0", 245, 245, 240);
        for (int i = 0; i < node_count; i++) {
            if (qlcg_lp_rng_next(&fruit_rng) >= 0.65) continue;
            double point[3] = {nodes[i][0], nodes[i][1] - 0.28, nodes[i][2]};
            qlcg_lp_socket(b, point, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                qlcg_pa_woody_stem(b, nodes[i], (double[]){0, -1, 0}, 0.24, 0.022, dark, NULL);
                qlcg_pa_woody_fruit(b, FRUIT_BERRY, point, (double[]){0.16, 0.16, 0.16}, 4, cotton, &fruit);
            }
        }
    }

    int flowering = def->state == PD_STATE_FLOWERING ||
        (def->state == PD_STATE_NORMAL && season == PD_SEASON_SPRING);
    if (flowering) {
        double size = 0.22;
        for (int i = 0; i < node_count; i++) {
            const double *p = nodes[i];
            double flower_radius = size * (0.85 + qlcg_lp_rng_next(&rng) * 0.3);
            qlcg_pa_limb_to(b, p, (double[]){0, 1, 0}, 0.14, 0.02, dark, NULL);
            qlcg_pa_flower_at(b, def, (double[]){p[0], p[1] - 0.02, p[2]}, flower_radius, &rng);
            if (qlcg_lp_rng_next(&rng) < 0.45) {
                double dx = (qlcg_lp_rng_next(&rng) - 0.5) * 0.18;
                double dz = (qlcg_lp_rng_next(&rng) - 0.5) * 0.18;
                double sp[3] = {p[0] + dx, p[1] + 0.03, p[2] + dz};
                double d2[3] = {sp[0] - p[0], sp[1] - p[1], sp[2] - p[2]};
                double l2 = sqrt(d2[0] * d2[0] + d2[1] * d2[1] + d2[2] * d2[2]);
                qlcg_pa_limb_to(b, p, d2, l2, 0.018, light, NULL);
                qlcg_pa_limb_to(b, sp, (double[]){0, 1, 0}, 0.12, 0.015, dark, NULL);
                qlcg_pa_flower_at(b, def, (double[]){sp[0], sp[1] - 0.02, sp[2]}, size * 0.8, &rng);
            }
        }
        qlcg_pa_limb_to(b, (double[]){0, trunk - 0.04, 0}, (double[]){0, 1, 0}, 0.18, 0.025, dark, NULL);
        qlcg_pa_flower_at(b, def, (double[]){0, trunk - 0.02, 0}, size * 1.1, &rng);
        return;
    }
    if (season == PD_SEASON_WINTER) return;

    opts.radius_ratio = 0.0;
    opts.squash = 0.55;
    opts.jitter = 0.06;
    LpRgb crown = qlcg_pa_tone(def, "canopy", 1);
    LpRgb shaded = qlcg_pa_tone(def, "foliageDark", 1);
    for (int tier = 0; tier < 3; tier++) for (int i = 0; i < limbs; i++) {
        double r = (canopy * (0.32 - tier * 0.05 + qlcg_lp_rng_next(&rng) * 0.08)) * growth.size;
        double dc[3] = {tips[tier][i][0], tips[tier][i][1] - r * 0.08, tips[tier][i][2]};
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 5, dc, r, r * 0.55, r, 6, tier % 2 == 0 ? crown : shaded, &opts);
    }
    double top = canopy * 0.42 * growth.size;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 5, (double[]){0, trunk - top * 0.04, 0}, top, top * 0.45, top, 6, qlcg_pa_tone(def, "foliage", 1), &opts);


}

void qlcg_plant_shu_mumian(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, season);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_tropical(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_tropical(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season); break;
    }
}
