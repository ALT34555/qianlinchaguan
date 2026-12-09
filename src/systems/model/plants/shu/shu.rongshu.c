/* shu.rongshu */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, rongshu, WIDE_TREE, EVERGREEN, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.15, 0.80, 1.19, -1},
    {0.86, 1.28, 0.82, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius * .86, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_BERRY, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.67, 4, 1);
}

static void build_buttresses(LpBuilder *b, uint32_t seed, int count,
                             double trunk, double radius, LpRgb bark) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, seed ^ UINT32_C(0xf9415a37));
    double phase = qlcg_lp_rng_next(&rng) * TAU;
    for (int i = 0; i < count; i++) {
        double a = phase + i * TAU / count + (qlcg_lp_rng_next(&rng) - .5) * .31;
        double reach = radius * (2.9 + .75 * qlcg_lp_rng_next(&rng) + .32 * (i % 2));
        double rise = fmin(trunk * .41, radius * (1.95 + .63 * qlcg_lp_rng_next(&rng)));
        double anchor[3] = {cos(a) * radius * .78, -radius * .13, sin(a) * radius * .78};
        qlcg_part_root(b, ROOT_BUTTRESS, (unsigned)i, anchor, reach, rise, a, bark);
    }
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    qlcg_pa_shu_simple_crown(b, def, season_growth(def, season).size);
    double h = fmax(.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1)));
    build_buttresses(b, def->build_seed, 3, h * .5, h * .04, qlcg_pa_tone(def, "bark", 1));
}

static void build_branch_between(LpBuilder *b, const double start[3], const double end[3],
                                 double radius, LpRgb color) {
    double dir[3] = {end[0] - start[0], end[1] - start[1], end[2] - start[2]};
    double length = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    qlcg_pa_limb_to(b, start, dir, length, radius, color, NULL);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    double height = qlcg_pa_pnum(def, "height", 9.2);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.42);
    height *= shape->height;
    trunk *= shape->trunk;
    double radius = qlcg_pa_pnum(def, "trunkRadius", height * 0.065);
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.55);
    canopy *= shape->crown;
    double length = qlcg_pa_pnum(def, "limbLength", canopy * 0.72);
    int limbs = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "limbCount", 6) + shape->branches, 4, 16));
    int blobs = (int)fmax(4, qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 8)));
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    LpRgb light = qlcg_pa_tone(def, "barkLight", 1);
    LpRgb crown = qlcg_pa_tone(def, "canopy", 1);
    LpRgb leaf = qlcg_pa_tone(def, "foliage", 1);
    LpRgb shade = qlcg_pa_tone(def, "foliageDark", 1);
    LpOpts opts = qlcg_lp_opts();
    opts.rand = &rng;
    opts.jitter = 0.06;
    opts.radius_ratio = 0.68;
    qlcg_pa_woody_upright(b, (double[]){0, 0, 0}, 0, trunk * 0.28, radius * 1.8, radius * 1.8, opts.radius_ratio, 6, bark, &opts);
    opts.radius_ratio = 0.0;
    opts.cap = 1.0;
    qlcg_pa_woody_upright(b, (double[]){0, trunk * 0.22, 0}, 0, trunk * 0.78, radius * 1.15, radius * 1.05, 1.0, 6, bark, &opts);
    build_buttresses(b, def->build_seed, 5 + shape->branches, trunk, radius, bark);

    double tips[16][3], forks[16][3], boughs[16][3], tip_r[16];
    double cy = trunk + height * 0.22;
    for (int i = 0; i < limbs; i++) {
        double a = i * TAU / limbs + (qlcg_lp_rng_next(&rng) - 0.5) * 0.35;
        double up = qlcg_pa_pnum(def, "branchAngle", 0.42) + (qlcg_lp_rng_next(&rng) - 0.5) * 0.12;
        double dir[3] = {cos(a) * cos(up), sin(up), sin(a) * cos(up)};
        double y = trunk - radius * 1.2 - qlcg_lp_rng_next(&rng) * trunk * 0.1;
        double len = length * (0.85 + qlcg_lp_rng_next(&rng) * 0.3);
        double split = 0.43 + (i % 3) * 0.08;
        double bend = radius * (i % 2 ? 0.45 : -0.35);
        double stagger = i * GOLDEN / TAU;
        double start[3] = {0, trunk * (0.56 + 0.34 * (stagger - floor(stagger))), 0};
        for (int axis = 0; axis < 3; axis++) {
            tips[i][axis] = dir[axis] * len + (axis == 1 ? y : 0);
            forks[i][axis] = dir[axis] * len * split + (axis == 1 ? y : 0);
        }
        forks[i][0] -= sin(a) * bend;
        forks[i][2] += cos(a) * bend;
        build_branch_between(b, start, forks[i], radius * 0.65, bark);
        build_branch_between(b, forks[i], tips[i], radius * 0.30, light);
        double upper_a = a + (i % 2 ? 0.24 : -0.20);
        double upper_r = canopy * (0.32 + (i % 3) * 0.04);
        double upper[3] = {cos(upper_a) * upper_r, cy + height * (0.03 + (i % 3) * 0.025),
                           sin(upper_a) * upper_r};
        double junction = 0.50 + (i % 3) * 0.08;
        double root[3];
        for (int axis = 0; axis < 3; axis++) {
            boughs[i][axis] = forks[i][axis] + (upper[axis] - forks[i][axis]) * junction;
            root[axis] = forks[i][axis] + (tips[i][axis] - forks[i][axis]) * (0.22 + (i % 2) * 0.28);
        }
        double sway = radius * (i % 2 ? 0.55 : -0.45);
        boughs[i][0] -= sin(upper_a) * sway;
        boughs[i][2] += cos(upper_a) * sway;
        build_branch_between(b, forks[i], boughs[i], radius * 0.31, light);
        build_branch_between(b, boughs[i], upper, radius * 0.14, light);
        double root_r = radius * (i % 2 == 0 ? 0.22 : 0.14);
        const double foot[3] = {root[0], 0.0, root[2]};
        qlcg_part_root(b, ROOT_AERIAL, (unsigned)i, foot, root_r, root[1], upper_a, bark);
        /* 保留原根基四角随机消耗 */
        for (int corner = 0; corner < 4; corner++) qlcg_lp_rng_next(&rng);
    }

    opts.floor_on = 1;
    opts.squash = 0.55;
    opts.jitter = fmin(0.10, qlcg_pa_pnum(def, "jitter", 0.10));
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), (double[]){0, cy - height * 0.02, 0}, canopy * growth.size, fmax(0.25, height * 0.32 * growth.density), canopy * growth.size, 6, crown, &opts);
    for (int i = 0; i < blobs; i++) {
        double t = (i + 0.5) / blobs;
        double a = i * GOLDEN + def->build_seed * 0.0011;
        double rad = canopy * growth.size * (0.38 + 0.44 * sqrt(t));
        double y = cy + height * growth.density * (0.14 * (1 - t) - 0.04)
            + (qlcg_lp_rng_next(&rng) - 0.5) * height * 0.06 * growth.density;
        double r = (canopy * (0.32 + qlcg_lp_rng_next(&rng) * 0.18)) * growth.size;
        double bearing = a / TAU - floor(a / TAU);
        int parent = (int)floor(bearing * limbs + 0.5) % limbs;
        double target[3] = {cos(a) * rad, y + r * 0.16, sin(a) * rad};
        double fork[3];
        double bend = r * (i % 2 ? 0.12 : -0.10);
        for (int axis = 0; axis < 3; axis++)
            fork[axis] = boughs[parent][axis] + (target[axis] - boughs[parent][axis]) * 0.62;
        fork[0] -= sin(a) * bend;
        fork[2] += cos(a) * bend;
        build_branch_between(b, boughs[parent], fork, radius * 0.16, light);
        for (int side = 0; side < 2; side++) {
            double spread = r * (side ? 0.25 : -0.20);
            double twig[3] = {target[0] - sin(a) * spread, y + r * (side ? 0.24 : 0.12),
                              target[2] + cos(a) * spread};
            build_branch_between(b, fork, twig, radius * (side ? 0.065 : 0.08), light);
        }
        LpRgb color = qlcg_pa_deepen(i % 2 ? leaf : shade, t * 0.7);
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), (double[]){cos(a) * rad, y, sin(a) * rad}, r, r * 0.65, r, 6, color, &opts);
    }
    opts.jitter = 0.08;
    opts.squash = 0.58;
    for (int i = 0; i < limbs; i++) {
        double r = (canopy * (0.3 + qlcg_lp_rng_next(&rng) * 0.15)) * growth.size;
        tip_r[i] = r;
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), (double[]){tips[i][0], tips[i][1] - r * 0.08, tips[i][2]}, r, r * 0.6, r, 6, crown, &opts);
    }
    int flowers = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0)), 6);
    if (flowers > 0) {
        double er = pd_num(&def->params, "bloomRadius", NAN);
        double fr = (!isnan(er) && isfinite(er) && er > 0.0)
            ? qlcg_pa_clampd(er, 0.03, 0.6)
            : qlcg_pa_clampd(canopy * 0.1, 0.04, 0.4);
        for (int i = 0; i < flowers; i++) {
            int k = i % limbs;
            double a = (double)i * GOLDEN + qlcg_lp_rng_next(&rng) * 0.6;
            double r_k = tip_r[k];
            double reach = r_k * (0.24 + 0.20 * qlcg_lp_rng_next(&rng));
            double fc[3] = {
                tips[k][0] + cos(a) * reach,
                tips[k][1] + r_k * 0.22,
                tips[k][2] + sin(a) * reach
            };
            qlcg_pa_limb_to(b, (double[]){fc[0], tips[k][1] - r_k * 0.04, fc[2]},
                            (double[]){0, 1, 0}, r_k * 0.26 + fr * 0.45,
                            fmax(0.014, radius * 0.07), light, NULL);
            qlcg_pa_flower_at(b, def, fc, fr, &rng);
        }
    }
    int fruit = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0)), 8);
    if (fruit > 0 && (def->state == PD_STATE_FRUITING || def->state == PD_STATE_NORMAL)) {
        double er = pd_num(&def->params, "fruitRadius", NAN);
        double fr = (!isnan(er) && isfinite(er) && er > 0.0)
            ? qlcg_pa_clampd(er, 0.02, 0.5)
            : qlcg_pa_clampd(0.08, 0.035, 0.24);
        double drop = fmax(0.04, fr * 1.15);
        for (int i = 0; i < fruit; i++) {
            int k = i % limbs;
            int slot = i / limbs;
            double u = 0.40 + 0.18 * (double)(slot % 3) + 0.06 * qlcg_lp_rng_next(&rng);
            double anchor[3] = {
                forks[k][0] + (boughs[k][0] - forks[k][0]) * u,
                forks[k][1] + (boughs[k][1] - forks[k][1]) * u,
                forks[k][2] + (boughs[k][2] - forks[k][2]) * u
            };
            double pos[3] = {anchor[0], anchor[1] - drop, anchor[2]};
            qlcg_lp_socket(b, pos, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                qlcg_pa_limb_to(b, anchor, (double[]){0, -1, 0}, drop,
                                fmax(0.012, radius * 0.06), light, NULL);
                build_fruit(b, def, pos, fr, &rng);
            }
        }
    }
}

void qlcg_plant_shu_rongshu(LpBuilder *b, const PdDef *def, int season, int form) {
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
