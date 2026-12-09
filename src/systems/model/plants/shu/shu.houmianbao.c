/* shu.houmianbao */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, houmianbao, WIDE_TREE, DECIDUOUS, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.15, 0.79, 1.16, -1},
    {0.86, 1.24, 0.87, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_CAPSULE, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.18, 4, 0);
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    qlcg_pa_shu_simple_crown(b, def, season_growth(def, season).size);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 9.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.56);
    height *= shape->height;
    trunk *= shape->trunk;
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", height * 0.13);
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    LpRgb bark_light = qlcg_pa_tone(def, "barkLight", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 6.0), 3.0, 12.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.2);
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.34);
    canopy *= shape->crown;
    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb fol_dark = qlcg_pa_tone(def, "foliageDark", 1.0);

    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = 0.06; o0.rand = rand; o0.radius_ratio = 0.72;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.16, trunk_r * 1.45, trunk_r * 1.35, o0.radius_ratio, sides, bark, &o0);
    for (int k = 0; k < 4; k++) {
        qlcg_part_root(b, ROOT_BUTTRESS, (unsigned)k, p0, trunk_r * 1.70,
                       trunk_r * .76, k * TAU / 4, bark);
    }

    double p1[3] = { 0, trunk * 0.12, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.jitter = 0.08; o1.rand = rand; o1.radius_ratio = 0.78;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.52, trunk_r * 0.88, trunk_r * 0.82, o1.radius_ratio, sides, bark, &o1);

    double p2[3] = { 0, trunk * 0.58, 0 };
    LpOpts o2 = qlcg_lp_opts();
    o2.jitter = 0.08; o2.rand = rand; o2.radius_ratio = 0.70;
    qlcg_pa_woody_upright(b, p2, 0, trunk * 0.46, trunk_r * 0.58, trunk_r * 0.54, o2.radius_ratio, sides, bark_light, &o2);

    int limbs = qlcg_pa_js_round(qlcg_pa_pnum(def, "limbCount", 6.0)) + shape->branches;
    if (limbs < 3) limbs = 3;
    int bloom_count = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0.0)), 4);
    double limb_starts[24][3];
    double limb_tips[24][3];
    int saved_limbs = 0;
    double b_rad = pd_num(&def->params, "bloomRadius", NAN);
    for (int i = 0; i < limbs; i++) {
        double a = ((double)i / (double)limbs) * TAU + qlcg_lp_rng_next(rand) * 0.4;
        double up = qlcg_pa_pnum(def, "branchAngle", 0.85);
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double start[3] = { 0, trunk - trunk_r * 0.8 - qlcg_lp_rng_next(rand) * trunk * 0.16, 0 };
        double len = trunk_r * (1.1 + qlcg_lp_rng_next(rand) * 0.6);
        double tip[3];
        qlcg_pa_limb_to(b, start, dir, len, trunk_r * 0.32, bark_light, tip);
        if (saved_limbs < 24) {
            for (int k = 0; k < 3; k++) {
                limb_starts[saved_limbs][k] = start[k];
                limb_tips[saved_limbs][k] = tip[k];
            }
            saved_limbs++;
        }
        double r = (canopy * (0.36 + qlcg_lp_rng_next(rand) * 0.2)) * growth.size;
        LpOpts od = qlcg_lp_opts();
        od.jitter = fmin(0.14, jitter * 0.7); od.squash = 0.55; od.rand = rand;
        od.rot_y = a + (double)i * 0.53;
        double dc[3] = { tip[0], tip[1] - r * (0.04 + (double)(i % 3) * 0.025), tip[2] };
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 3, dc, r, r * 0.68, r, sides, (i % 2) ? fol : fol_dark, &od);
        int leaflets = qlcg_pa_js_round(3 * growth.density);
        for (int j = 0; j < leaflets; j++) {
            double angle = a + (j - 1) * .68 + (double)(i % 3) * .11;
            double base[3] = {tip[0] + cos(angle) * r * .50,
                              tip[1] + r * (.04 + (double)j * .03),
                              tip[2] + sin(angle) * r * .50};
            LpOpts ol = qlcg_lp_opts();
            ol.pitch = .14 - growth.droop + (double)j * .09 + (double)(i % 3) * .06;
            ol.cup = .32 + (double)(j % 2) * .10;
            qlcg_pa_woody_leaf(b, LEAF_OVATE, base, angle, r * .68, r * .24, fol, &ol);
        }
        if (i < bloom_count) {
            double fr = (!isnan(b_rad) && isfinite(b_rad) && b_rad > 0.0)
                ? qlcg_pa_clampd(b_rad, 0.03, 0.6)
                : qlcg_pa_clampd(r * 0.22, 0.04, 0.4);
            double fc[3] = { tip[0], tip[1] + r * 0.44, tip[2] };
            qlcg_pa_limb_to(b, (double[]){ tip[0], tip[1] + r * 0.14, tip[2] },
                            (double[]){ 0, 1, 0 }, r * 0.30 + fr * 0.45,
                            fmax(0.014, trunk_r * 0.04), fol_dark, NULL);
            qlcg_pa_flower_at(b, def, fc, fr, rand);
        }
        if (qlcg_pa_has_snow_target(def, "canopy")) {
            double sc[3] = { tip[0], tip[1] + r * 0.25, tip[2] };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
    }
    int fruit_n = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0.0)), 3);
    if (fruit_n > 0 && saved_limbs > 0
            && (def->state == PD_STATE_FRUITING || def->state == PD_STATE_NORMAL)) {
        double efr = pd_num(&def->params, "fruitRadius", NAN);
        double fr = (!isnan(efr) && isfinite(efr) && efr > 0.0)
            ? qlcg_pa_clampd(efr, 0.02, 0.5)
            : qlcg_pa_clampd(trunk_r * 0.5, 0.035, 0.24);
        double drop = fmax(0.08, fr * 1.45);
        for (int i = 0; i < fruit_n; i++) {
            int k = i % saved_limbs;
            int slot = i / saved_limbs;
            double u = 0.58 + 0.14 * (double)(slot % 3) + 0.06 * qlcg_lp_rng_next(rand);
            double anchor[3] = {
                limb_starts[k][0] + (limb_tips[k][0] - limb_starts[k][0]) * u,
                limb_starts[k][1] + (limb_tips[k][1] - limb_starts[k][1]) * u,
                limb_starts[k][2] + (limb_tips[k][2] - limb_starts[k][2]) * u
            };
            double pos[3] = { anchor[0], anchor[1] - drop, anchor[2] };
            qlcg_lp_socket(b, pos, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                qlcg_pa_limb_to(b, anchor, (double[]){ 0, -1, 0 }, drop,
                                fmax(0.015, trunk_r * 0.045), bark_light, NULL);
                build_fruit(b, def, pos, fr, rand);
            }
        }
    }
}

void qlcg_plant_shu_houmianbao(LpBuilder *b, const PdDef *def, int season, int form) {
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
