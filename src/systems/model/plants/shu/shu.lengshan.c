/* shu.lengshan */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, lengshan, CONIFER, NEEDLE, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_SEED, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.15, 0.76, 1.10, 1},
    {0.88, 1.28, 0.87, -1},
};

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.94, 0, 4);
}

/* 简模圆柱厚实柱体 */
static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", 18.0));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", h * 0.22)) * season_growth(def, season).size;
    LpRgb leaf = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliage", "coniferDark", "#2b4a2d"), LP_WIND_LEAF);
    LpRgb dark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliageDark", "coniferDeep", "#24402a"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "bark", "barkLight", "#725338"), LP_WIND_BARK);

    /* 短粗基部树干 */
    double c1[3] = { 0, 0, 0 };
    LpOpts oc1 = qlcg_lp_opts(); oc1.radius_ratio = 0.25;
    qlcg_pa_woody_upright(b, c1, 0, h * 0.84, h * 0.042, h * 0.042, oc1.radius_ratio, 6, bark, &oc1);

    /* 直立圆柱树身 */
    double c2[3] = { 0, h * 0.15, 0 };
    qlcg_pa_woody_pine_tier(b, c2, r, h * 0.62, 6, leaf, NULL);

    /* 顶部圆钝穹顶 */
    double c3[3] = { 0, h * 0.74, 0 };
    LpOpts od = qlcg_lp_opts(); od.floor_on = 1.0; od.squash = 0.35;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 3, c3, r, h * 0.20, r, 6, dark, &od);

    /* 雪片挂点 */
    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double cs[3] = { 0, h * 0.88, 0 };
        qlcg_lp_socket(b, cs, LP_SOCKET_SNOW_CANOPY);
    }
}

/* 成年态圆柱挺拔水平枝盘 */
static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 18.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.14);
    height *= shape->height;
    trunk *= shape->trunk;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", fmax(0.22, height * 0.038));
    int layers = qlcg_pa_js_round(qlcg_pa_pnum(def, "layers", 8.0)) + shape->branches;
    if (layers < 5) layers = 5;
    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb dark = qlcg_pa_tone(def, "foliageDark", 1.0);
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.22);
    double base_radius = qlcg_pa_pnum(def, "layerRadius", canopy);
    base_radius *= shape->crown;
    double span = height - trunk;
    double step = span / (double)(layers + 1);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 7.0), 6.0, 8.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.08);

    /* 锥化主干与圆钝顶 */
    double last_y = trunk + step * (double)layers * 0.92;
    double last_prof = 0.96 + 0.14 * sin(2.5) - 0.34;
    double last_r = fmax(base_radius * 0.3, base_radius * last_prof) * growth.size;
    double last_lh = (step * 1.15) * (0.75 + 0.25 * growth.density);
    double last_base = last_y - last_lh * 0.16;
    double last_ch = last_lh * 0.96;
    double top_y = last_base + last_ch * 0.86;
    double dome_h = fmax(span * 0.10, trunk + span * 1.03 - top_y);

    double p0[3] = { 0, 0, 0 };
    LpOpts ot0 = qlcg_lp_opts();
    ot0.jitter = jitter * 0.3; ot0.rand = rand; ot0.radius_ratio = 0.74;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.36, trunk_r * 1.3, trunk_r * 1.3, ot0.radius_ratio, sides, bark, &ot0);

    double mid_top = trunk + step * 0.85;
    double p1[3] = { 0, trunk * 0.28, 0 };
    LpOpts ot1 = qlcg_lp_opts();
    ot1.jitter = jitter * 0.25; ot1.rand = rand; ot1.radius_ratio = 0.56;
    qlcg_pa_woody_upright(b, p1, 0, mid_top - p1[1], trunk_r * 0.92, trunk_r * 0.92, ot1.radius_ratio, sides, bark, &ot1);

    double p2_y = trunk + step * 0.65;
    double p2_r = fmin(trunk_r * 0.50, base_radius * 0.24);
    double p2_top_r = fmax(0.015, fmin(p2_r * 0.20, last_r * 0.08));
    double p2[3] = { 0, p2_y, 0 };
    LpOpts ot2 = qlcg_lp_opts();
    ot2.jitter = jitter * 0.12; ot2.rand = rand; ot2.radius_ratio = p2_top_r / p2_r;
    qlcg_pa_woody_upright(b, p2, 0, top_y + dome_h * 0.35 - p2_y, p2_r, p2_r, ot2.radius_ratio, sides, bark, &ot2);

    /* 圆柱状密集枝盘 */
    double lr_arr[16] = { 0 };
    double ly_arr[16] = { 0 };
    double lh_arr[16] = { 0 };
    for (int i = 1; i <= layers; i++) {
        double t = (double)i / (double)layers;
        double y = trunk + step * (double)i * 0.92;
        double profile = 0.96 + 0.14 * sin(t * 2.5) - 0.34 * t * t;
        double r = (base_radius * profile) * growth.size;
        if (r < base_radius * 0.3) r = base_radius * 0.3;
        double lh = (step * 1.15) * (.75 + .25 * growth.density);
        double rot = (double)i * 0.65;
        LpRgb c = (i % 2 == 0) ? fol : dark;

        /* 叠合横展宽台 */
        double y_base = y - lh * 0.16;
        double cone_h = lh * 0.96;
        double pc[3] = { 0, y_base, 0 };
        LpOpts oc = qlcg_lp_opts();
        oc.rot_y = rot; oc.jitter = jitter; oc.rand = rand;
        oc.radius_ratio = (i == layers) ? 0.38 : 0.48;
        qlcg_pa_woody_pine_tier(b, pc, r, cone_h, sides, c, &oc);
        if (i <= 16) { lr_arr[i - 1] = r; ly_arr[i - 1] = y_base; lh_arr[i - 1] = cone_h; }

        /* 雪片挂点 */
        if (qlcg_pa_has_snow_target(def, "canopy") && i >= layers - 4) {
            double sc[3] = { 0, y + lh * 0.42, 0 };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
    }

    /* 顶部圆钝平缓穹顶 */
    double dt[3] = { 0, top_y, 0 };
    LpOpts od = qlcg_lp_opts();
    od.jitter = 0.06; od.rand = rand; od.floor_on = 1.0; od.squash = 0.40;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 3, dt, last_r * 0.44, dome_h, last_r * 0.44, sides, fol, &od);

    /* 雪片挂点 */
    if (qlcg_pa_has_snow_target(def, "top")) {
        double sc[3] = { 0, top_y + dome_h * 0.45, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }

    /* 冷杉直立球果 */
    if (def->fruit) {
        int fc = qlcg_pa_fruit_count_for(def, 6, 8);
        LpRgb cone_col = qlcg_pa_deepen(qlcg_pa_tone(def, "barkWarm", 1.0), 0.25);
        int cap_n = layers < 16 ? layers : 16;
        for (int k = 0; k < fc; k++) {
            int li = k % (cap_n > 1 ? cap_n - 1 : 1);
            double frac = 0.32 + qlcg_lp_rng_next(rand) * 0.38;
            double r_slope = lr_arr[li] * (1.0 - frac * 0.52);
            double a = (double)k * GOLDEN + qlcg_lp_rng_next(rand);
            double fy = ly_arr[li] + lh_arr[li] * frac;
            double ftw_s[3] = { cos(a) * r_slope * 0.36, fy, sin(a) * r_slope * 0.36 };
            double ftw_dir[3] = { cos(a), 0.05, sin(a) };
            double ftw_len = r_slope * 0.76;
            double ftip[3] = {
                ftw_s[0] + ftw_dir[0] * ftw_len,
                ftw_s[1] + ftw_dir[1] * ftw_len,
                ftw_s[2] + ftw_dir[2] * ftw_len
            };
            double fp[3] = { ftip[0], ftip[1] - 0.04, ftip[2] };
            qlcg_lp_socket(b, ftip, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                LpOpts ol = qlcg_lp_opts();
                ol.sides = 3; ol.tip_ratio = 0.65; ol.cap = 1.0;
                qlcg_pa_woody_stem(b, ftw_s, ftw_dir, ftw_len, 0.024, cone_col, &ol);
                LpOpts of = qlcg_lp_opts();
                of.mat = LP_MAT_FRUIT; of.rand = rand; of.cap = 1;
                of.rot_y = a;
                qlcg_pa_woody_fruit(b, FRUIT_CONE, (double[]){fp[0], fp[1] + .16, fp[2]},
                                    (double[]){.09, .16, .09}, 4, cone_col, &of);
            }
        }
    }

    /* 开花期冠面雄球花 */
    int pollen = qlcg_pa_bloom_count_for(def, 0, 16);
    if (pollen > 0) {
        LpRgb pcol = qlcg_pa_tone(def, "pollen", 1.0);
        LpRgb twig_c = qlcg_pa_deepen(fol, 0.2);
        int cap_n = layers < 16 ? layers : 16;
        for (int k = 0; k < pollen; k++) {
            int li = k % (cap_n > 1 ? cap_n - 1 : 1);
            double frac = 0.28 + qlcg_lp_rng_next(rand) * 0.35;
            double r_slope = lr_arr[li] * (1.0 - frac * 0.52);
            double a = (double)k * GOLDEN + 0.52;
            double py = ly_arr[li] + lh_arr[li] * frac;
            double ptw_s[3] = { cos(a) * r_slope * 0.36, py, sin(a) * r_slope * 0.36 };
            double ptw_dir[3] = { cos(a), 0.12, sin(a) };
            double ptw_len = r_slope * 0.76;
            double gp[3] = {
                ptw_s[0] + ptw_dir[0] * ptw_len,
                ptw_s[1] + ptw_dir[1] * ptw_len,
                ptw_s[2] + ptw_dir[2] * ptw_len
            };
            LpOpts ol = qlcg_lp_opts();
            ol.sides = 3; ol.tip_ratio = 0.65; ol.cap = 1.0;
            qlcg_pa_woody_stem(b, ptw_s, ptw_dir, ptw_len, 0.020, twig_c, &ol);
            double sz[3] = { 0.08, 0.10, 0.08 };
            LpOpts op = qlcg_lp_opts();
            op.mat = LP_MAT_BLOOM; op.rand = rand;
            qlcg_pa_woody_fruit(b, FRUIT_CONE, gp, sz, 3, pcol, &op);
        }
    }
}

/* 枯萎态直立枯柱残肢 */
static void build_withered(LpBuilder *b, const PdDef *def) {
    static const ShuWitheredNeedles profile = {
        .height_default = 16.0, .trunk_default = .35, .trunk_scale = .50,
        .radius_min = .08, .radius_default = .038, .base_length = .34,
        .base_width = 1.4, .upper_at = .26, .upper_taper = .38,
        .upper_length = .68, .upper_width = .96, .branch_pitch = .05,
        .branch_pitch_range = .25, .branch_at = .34, .branch_at_range = .45,
        .branch_length = .18, .branch_length_range = .18, .branch_width = .36,
        .fork_chance = .65, .fork_turn = 1.1, .fork_pitch = .70,
        .fork_drop = 0.0, .fork_length = .40, .fork_width = .22,
    };
    qlcg_pa_shu_withered_needles(b, def, &shapes[qlcg_pa_shape_variant(def)], &profile);
}

/* 冷杉物种构建主入口 */
void qlcg_plant_shu_lengshan(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, season);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_needles(b, def, &shapes[qlcg_pa_shape_variant(def)], .34); break;
        case PD_STATE_WITHERED: build_withered(b, def); break;
        default: build_adult(b, def, season); break;
    }
}
