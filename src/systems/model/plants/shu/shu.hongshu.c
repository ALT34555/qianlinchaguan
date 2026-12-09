/* shu.hongshu */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, hongshu, WIDE_TREE, EVERGREEN, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.11, 0.82, 1.15, -1},
    {0.89, 1.24, 0.85, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius * .37, radius * 2.65, radius * .37};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_POD, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.63, 3, 1);
}

static void build_roots(LpBuilder *b, LpRng *rng, int count, int breath_roots,
                        double trunk, double radius, double spread, LpRgb bark, LpRgb light) {
    for (int i = 0; i < count; i++) {
        double a = i * TAU / count + (qlcg_lp_rng_next(rng) - .5) * .35;
        double dx = cos(a), dz = sin(a);
        double y = fmin(trunk * .16, radius * (.82 + (i % 3) * .28));
        double knee_r = spread * (.30 + qlcg_lp_rng_next(rng) * .16);
        double foot_r = spread * (.65 + qlcg_lp_rng_next(rng) * .26);
        double start[3] = {dx * radius * .52, y, dz * radius * .52};
        double knee[3] = {dx * knee_r, y * .44, dz * knee_r};
        double foot[3] = {dx * foot_r, -radius * .34, dz * foot_r};
        qlcg_part_prop_root(b, (unsigned)i, start, knee, foot, radius * .32, .48, a, bark);
        if (!breath_roots) continue;

        double reach = foot_r * (.91 + qlcg_lp_rng_next(rng) * .14);
        double top_y = .16 + qlcg_lp_rng_next(rng) * .18;
        double direction = a + (i % 2 ? -.12 : .12);
        double top[3] = {cos(direction) * reach, top_y, sin(direction) * reach};
        double below[3] = {top[0], -radius * .31, top[2]};
        qlcg_part_prop_root(b, (unsigned)i + 2, foot, below, top,
                            radius * .14, .16, a, light);
    }
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    qlcg_pa_shu_simple_crown(b, def, season_growth(def, season).size);
    double h = fmax(.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1)));
    double spread = qlcg_pa_pnum(def, "spread", h * .24);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    build_roots(b, &rng, 2, 0, h * .5, h * .04, spread, bark, bark);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    double height = qlcg_pa_pnum(def, "height", 8.6);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.44);
    height *= shape->height;
    trunk *= shape->trunk;
    double radius = qlcg_pa_pnum(def, "trunkRadius", height * 0.042);
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.42);
    canopy *= shape->crown;
    double spread = qlcg_pa_pnum(def, "spread", canopy * 0.58);
    double canopy_height = fmax(0.35, qlcg_pa_pnum(def, "canopyRatio", 0.46)) * height;
    double length = qlcg_pa_pnum(def, "limbLength", canopy * 0.58);
    int roots = (int)fmax(4, qlcg_pa_js_round(qlcg_pa_pnum(def, "stems", 7)));
    int limbs = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "limbCount", 5) + shape->branches, 3, 16));
    int blobs = (int)fmax(4, qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 8)));
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5), 3, 8));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.18);
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    LpRgb light = qlcg_pa_tone(def, "barkLight", 1);
    LpRgb crown = qlcg_pa_tone(def, "canopy", 1);
    LpRgb leaf = qlcg_pa_tone(def, "foliage", 1);
    LpRgb shade = qlcg_pa_tone(def, "foliageDark", 1);
    LpOpts opts = qlcg_lp_opts();
    opts.rand = &rng;
    opts.jitter = jitter;
    opts.cap = 1.0;

    qlcg_pa_woody_upright(b, (double[]){0, 0, 0}, -radius * .28, trunk,
                           radius * 1.15, radius * 1.15, 1.0, sides, bark, &opts);
    build_roots(b, &rng, roots, 1, trunk, radius, spread, bark, light);

    double limb_start[16][3];
    double tips[16][3];
    double tip_r[16];
    for (int i = 0; i < limbs; i++) {
        double a = i * TAU / limbs + qlcg_lp_rng_next(&rng) * 0.45;
        double up = qlcg_pa_pnum(def, "branchAngle", 0.68);
        double dir[3] = {cos(a) * cos(up), sin(up), sin(a) * cos(up)};
        double y = trunk - radius * 1.2 - qlcg_lp_rng_next(&rng) * trunk * 0.12;
        double len = length * (0.85 + qlcg_lp_rng_next(&rng) * 0.28);
        limb_start[i][0] = 0.0; limb_start[i][1] = y; limb_start[i][2] = 0.0;
        qlcg_pa_limb_to(b, limb_start[i], dir, len, radius * 0.46, light, tips[i]);
    }

    double cy = trunk + canopy_height * 0.34;
    double c_rx = canopy * growth.size;
    double c_ry = fmax(0.22, canopy_height * 0.56 * growth.density);
    opts.rings = 1;
    opts.squash = 0.55;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 2, (double[]){0, cy, 0}, c_rx, c_ry, c_rx, sides, leaf, &opts);
    opts.rings = NAN;
    opts.jitter = jitter * 1.3;
    for (int i = 0; i < blobs; i++) {
        double t = (i + 0.5) / blobs;
        double a = i * GOLDEN + def->build_seed * 0.0007;
        double rad = canopy * growth.size * (0.35 + 0.45 * sqrt(t));
        double y = cy + canopy_height * growth.density * (0.28 * (1.0 - t) - 0.08)
            + (qlcg_lp_rng_next(&rng) - 0.5) * canopy_height * 0.16 * growth.density;
        double r = (canopy * (0.34 + qlcg_lp_rng_next(&rng) * 0.2)) * growth.size;
        LpRgb color = qlcg_pa_deepen(i % 2 ? crown : shade, t * 0.85);
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 2, (double[]){cos(a) * rad, y, sin(a) * rad}, r, r * 0.78, r, sides, color, &opts);
    }
    opts.jitter = jitter * 1.2;
    opts.squash = 0.60;
    for (int i = 0; i < limbs; i++) {
        double r = (canopy * (0.34 + qlcg_lp_rng_next(&rng) * 0.16)) * growth.size;
        tip_r[i] = r;
        double dc[3] = {tips[i][0], tips[i][1] - r * 0.10, tips[i][2]};
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 2, dc, r, r * 0.76, r, sides, crown, &opts);
    }
    int leaves = qlcg_pa_js_round(qlcg_pa_pnum(def, "leafPetals", blobs + 5));
    int leaf_n = qlcg_pa_js_round(leaves * growth.density);
    for (int i = 0; i < leaf_n; i++) {
        int k = i % limbs;
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0011 + qlcg_lp_rng_next(&rng) * 0.5;
        double r_k = tip_r[k];
        double rad = r_k * (0.38 + 0.16 * qlcg_lp_rng_next(&rng));
        double pos[3] = {
            tips[k][0] + cos(a) * rad,
            tips[k][1] + r_k * (-0.12 + (double)(i % 3) * 0.02),
            tips[k][2] + sin(a) * rad
        };
        double plen = fmax(0.28, r_k * (0.86 + qlcg_lp_rng_next(&rng) * 0.16));
        LpRgb col = qlcg_pa_deepen((i % 2) ? leaf : shade, qlcg_lp_rng_next(&rng) * 0.28);
        LpOpts ol = qlcg_lp_opts();
        ol.pitch = 0.08 - growth.droop + (double)(i % 3) * 0.05;
        ol.cup = 0.36; ol.rand = &rng;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, plen, plen * 0.45, col, &ol);
    }
    int flowers = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0)), 6);
    if (flowers > 0) {
        double er = pd_num(&def->params, "bloomRadius", NAN);
        double fr = (!isnan(er) && isfinite(er) && er > 0.0)
            ? qlcg_pa_clampd(er, 0.03, 0.6)
            : qlcg_pa_clampd(canopy * 0.11, 0.04, 0.4);
        for (int i = 0; i < flowers; i++) {
            int k = i % limbs;
            double a = (double)i * GOLDEN + qlcg_lp_rng_next(&rng) * 0.6;
            double r_k = tip_r[k];
            double reach = r_k * (0.30 + 0.24 * qlcg_lp_rng_next(&rng));
            double fc[3] = {
                tips[k][0] + cos(a) * reach,
                tips[k][1] + r_k * 0.34,
                tips[k][2] + sin(a) * reach
            };
            double stem_p[3] = {fc[0], tips[k][1] - r_k * 0.04, fc[2]};
            qlcg_pa_limb_to(b, stem_p, (double[]){0, 1, 0},
                            r_k * 0.38 + fr * 0.45, fmax(0.015, radius * 0.08), light, NULL);
            qlcg_pa_flower_at(b, def, fc, fr, &rng);
        }
    }
    int fruit = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0)), 4);
    if (fruit > 0 && (def->state == PD_STATE_FRUITING || def->state == PD_STATE_NORMAL)) {
        double er = pd_num(&def->params, "fruitRadius", NAN);
        double fr = (!isnan(er) && isfinite(er) && er > 0.0)
            ? qlcg_pa_clampd(er, 0.02, 0.5)
            : qlcg_pa_clampd(canopy * 0.08, 0.035, 0.24);
        double drop = fmax(0.06, fr * 1.45);
        for (int i = 0; i < fruit; i++) {
            int k = i % limbs;
            int slot = i / limbs;
            double u = 0.62 + 0.13 * (double)(slot % 3) + 0.08 * qlcg_lp_rng_next(&rng);
            double anchor[3] = {
                limb_start[k][0] + (tips[k][0] - limb_start[k][0]) * u,
                limb_start[k][1] + (tips[k][1] - limb_start[k][1]) * u,
                limb_start[k][2] + (tips[k][2] - limb_start[k][2]) * u
            };
            double pos[3] = {anchor[0], anchor[1] - drop, anchor[2]};
            qlcg_lp_socket(b, pos, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                qlcg_pa_limb_to(b, anchor, (double[]){0, -1, 0}, drop,
                                fmax(0.015, radius * 0.08), light, NULL);
                build_fruit(b, def, pos, fr, &rng);
            }
        }
    }
}

void qlcg_plant_shu_hongshu(LpBuilder *b, const PdDef *def, int season, int form) {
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
