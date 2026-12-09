/* shu.masan */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, masan, CONIFER, NEEDLE, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_SEED, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.12, 0.81, 1.14, -1},
    {0.88, 1.28, 0.89, 1},
};

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.87, 2, 1);
}

/* 简模迎客倾斜伞松 */
static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", 14.0));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", h * 0.28)) * season_growth(def, season).size;
    LpRgb leaf = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliage", "conifer", "#3a5f39"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "bark", "barkWarm", "#7d5c3d"), LP_WIND_BARK);

    /* 微斜主干 */
    double s1[3] = { 0, 0, 0 };
    double d1[3] = { 0.08, 0.56, 0.0 };
    double l1 = sqrt(d1[0] * d1[0] + d1[1] * d1[1]);
    double nd1[3] = { d1[0] / l1, d1[1] / l1, 0 };
    LpOpts ol1 = qlcg_lp_opts(); ol1.sides = 5; ol1.tip_ratio = 0.45; ol1.cap = 1.0;
    qlcg_pa_woody_stem(b, s1, nd1, h * l1, h * 0.042, bark, &ol1);

    /* 舒展飞云伞盖 */
    double c2[3] = { h * 0.08, h * 0.52, 0 };
    LpOpts od = qlcg_lp_opts(); od.floor_on = 1.0; od.squash = 0.35;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 5, c2, r, h * 0.24, r, 6, leaf, &od);

    /* 雪片挂点 */
    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double cs[3] = { h * 0.08, h * 0.68, 0 };
        qlcg_lp_socket(b, cs, LP_SOCKET_SNOW_CANOPY);
    }
}

/* 成年态微倾舒展迎客马尾松 */
static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 14.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.36);
    height *= shape->height;
    trunk *= shape->trunk;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    LpRgb bark_light = qlcg_pa_tone(def, "barkWarm", 1.0);
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", fmax(0.2, height * 0.038));
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.28);
    double base_radius = qlcg_pa_pnum(def, "layerRadius", canopy);
    base_radius *= shape->crown;
    double span = height - trunk;
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 4.0, 7.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.15);
    double lean = qlcg_pa_pnum(def, "lean", 0.12);

    /* 微倾曲折红褐主干 */
    double top_y = trunk + span * 0.82;
    double p0[3] = { 0, 0, 0 };
    LpOpts ot0 = qlcg_lp_opts();
    ot0.jitter = jitter * 0.4; ot0.rand = rand; ot0.radius_ratio = 0.72;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.44, trunk_r * 1.3, trunk_r * 1.3, ot0.radius_ratio, sides, bark, &ot0);

    double p1_s[3] = { 0, trunk * 0.36, 0 };
    double p1_e[3] = { lean * trunk * 0.40, trunk * 1.04, 0 };
    double p1_d[3] = { p1_e[0] - p1_s[0], p1_e[1] - p1_s[1], 0 };
    double p1_len = sqrt(p1_d[0] * p1_d[0] + p1_d[1] * p1_d[1]);
    double p1_nd[3] = { p1_d[0] / p1_len, p1_d[1] / p1_len, 0 };
    LpOpts ot1 = qlcg_lp_opts(); ot1.sides = sides; ot1.tip_ratio = 0.72; ot1.cap = 1.0;
    qlcg_pa_woody_stem(b, p1_s, p1_nd, p1_len, trunk_r * 0.88, bark, &ot1);

    /* 树冠延伸倾斜主干 */
    double tc[3] = { lean * top_y * 0.5, top_y, 0 };
    double p2_s[3] = { p1_e[0] - p1_nd[0] * trunk_r * 0.35, p1_e[1] - p1_nd[1] * trunk_r * 0.35, 0 };
    double p2_e[3] = { tc[0], top_y + span * 0.10, 0 };
    double p2_d[3] = { p2_e[0] - p2_s[0], p2_e[1] - p2_s[1], 0 };
    double p2_len = sqrt(p2_d[0] * p2_d[0] + p2_d[1] * p2_d[1]);
    double p2_nd[3] = { p2_d[0] / p2_len, p2_d[1] / p2_len, 0 };
    LpOpts ot2 = qlcg_lp_opts(); ot2.sides = sides; ot2.tip_ratio = 0.30; ot2.cap = 1.0;
    qlcg_pa_woody_stem(b, p2_s, p2_nd, p2_len, trunk_r * 0.62, bark, &ot2);

    /* 长伸迎客斜展分枝 */
    int boughs = 4 + shape->branches;
    double tips[5][3];
    for (int k = 0; k < boughs; k++) {
        double a = ((double)k / (double)boughs) * TAU + qlcg_lp_rng_next(rand) * 0.6;
        double up = 0.28 + qlcg_lp_rng_next(rand) * 0.32;
        double dir[3] = { cos(a) * cos(up) + lean * 0.4, sin(up), sin(a) * cos(up) };
        double dlen = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        double by = trunk + span * (0.18 + (double)k * 0.14);
        double frac = (by - p2_s[1]) / (p2_e[1] - p2_s[1]);
        double start[3] = {
            p2_s[0] + (p2_e[0] - p2_s[0]) * frac,
            by,
            p2_s[2] + (p2_e[2] - p2_s[2]) * frac
        };
        double blen = base_radius * (0.85 + qlcg_lp_rng_next(rand) * 0.35);
        LpOpts ol = qlcg_lp_opts(); ol.sides = 4; ol.tip_ratio = 0.42; ol.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, blen, trunk_r * 0.38, bark_light, &ol);
        tips[k][0] = start[0] + dir[0] / dlen * blen;
        tips[k][1] = start[1] + dir[1] / dlen * blen;
        tips[k][2] = start[2] + dir[2] / dlen * blen;
    }

    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb dark = qlcg_pa_tone(def, "foliageDark", 1.0);

    /* 枝头嵌合扁平云球 */
    double bough_r[5] = { 0 };
    for (int k = 0; k < boughs; k++) {
        double *tip = tips[k];
        double cr = (base_radius * 0.44 * (0.85 + qlcg_lp_rng_next(rand) * 0.3)) * growth.size;
        bough_r[k] = cr;
        double dc[3] = { tip[0], tip[1] - cr * 0.06, tip[2] };
        LpOpts od = qlcg_lp_opts();
        od.jitter = 0.18; od.rand = rand; od.floor_on = 1.0; od.squash = 0.38;
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 5, dc, cr, cr * 0.48, cr, 5, (k % 2 == 0) ? fol : dark, &od);

        /* 雪片挂点 */
        if (qlcg_pa_has_snow_target(def, "canopy")) {
            double sc[3] = { tip[0], tip[1] + cr * 0.22, tip[2] };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
    }

    /* 树冠顶部主松伞 */
    double top_r = base_radius * 0.68 * growth.size;
    LpOpts otop = qlcg_lp_opts();
    otop.jitter = 0.16; otop.rand = rand; otop.floor_on = 1.0; otop.squash = 0.35;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 5, tc, top_r, span * 0.22, top_r, 6, fol, &otop);

    /* 雪片挂点 */
    if (qlcg_pa_has_snow_target(def, "top")) {
        double sc[3] = { tc[0], top_y + span * 0.14, tc[2] };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }

    /* 结实期松塔贴挂云球 */
    if (def->fruit) {
        int fc = qlcg_pa_fruit_count_for(def, 6, 8);
        LpRgb cone_col = qlcg_pa_deepen(bark, 0.25);
        for (int k = 0; k < fc; k++) {
            int bi = k % boughs;
            double *tip = tips[bi];
            double cr = bough_r[bi];
            double a = (double)k * GOLDEN + qlcg_lp_rng_next(rand);
            double dy = -0.22 - 0.08 * (double)(k / boughs) - 0.03 * (double)(k % 2);
            double dlen = sqrt(0.88 * 0.88 + dy * dy);
            double dir[3] = { cos(a) * 0.88 / dlen, dy / dlen, sin(a) * 0.88 / dlen };
            double flen = cr * (0.66 + 0.09 * (double)((k / boughs) % 2));
            double fp[3] = {
                tip[0] + dir[0] * flen,
                tip[1] + dir[1] * flen,
                tip[2] + dir[2] * flen
            };
            qlcg_lp_socket(b, fp, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                LpOpts ol = qlcg_lp_opts();
                ol.sides = 3; ol.tip_ratio = 0.65; ol.cap = 1.0;
                qlcg_pa_woody_stem(b, tip, dir, flen, 0.024, cone_col, &ol);
                double sz[3] = { 0.12, 0.2, 0.12 };
                LpOpts of = qlcg_lp_opts();
                of.mat = LP_MAT_FRUIT; of.rand = rand;
                of.rot_y = a + (double)k * 0.6;
                qlcg_pa_woody_fruit(b, FRUIT_CONE, fp, sz, 3, cone_col, &of);
            }
        }
    }

    /* 开花期云球雄球花 */
    int pollen = qlcg_pa_bloom_count_for(def, 0, 16);
    if (pollen > 0) {
        LpRgb pcol = qlcg_pa_tone(def, "pollen", 1.0);
        LpRgb twig_c = qlcg_pa_deepen(fol, 0.2);
        for (int k = 0; k < pollen; k++) {
            int bi = k % (boughs + 1);
            double sp[3] = {
                (bi < boughs) ? tips[bi][0] : tc[0],
                (bi < boughs) ? tips[bi][1] : (top_y + span * 0.04),
                (bi < boughs) ? tips[bi][2] : tc[2]
            };
            double cr = (bi < boughs) ? bough_r[bi] : top_r;
            double a = (double)k * GOLDEN + 0.35;
            double dlen = sqrt(0.82 * 0.82 + 0.42 * 0.42);
            double dir[3] = { cos(a) * 0.82 / dlen, 0.42 / dlen, sin(a) * 0.82 / dlen };
            double plen = cr * 0.68;
            double gp[3] = {
                sp[0] + dir[0] * plen,
                sp[1] + dir[1] * plen,
                sp[2] + dir[2] * plen
            };
            LpOpts ol = qlcg_lp_opts();
            ol.sides = 3; ol.tip_ratio = 0.65; ol.cap = 1.0;
            qlcg_pa_woody_stem(b, sp, dir, plen, 0.020, twig_c, &ol);
            double sz[3] = { 0.08, 0.10, 0.08 };
            LpOpts op = qlcg_lp_opts();
            op.mat = LP_MAT_BLOOM; op.rand = rand;
            qlcg_pa_woody_fruit(b, FRUIT_CONE, gp, sz, 3, pcol, &op);
        }
    }
}

/* 枯萎态孤松斜立残干 */
static void build_withered(LpBuilder *b, const PdDef *def) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 14.0);
    height *= shape->height;
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(def, "withered", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 8.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.2);

    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.36) * 0.55;
    double trunk_r = fmax(0.09, qlcg_pa_pnum(def, "trunkRadius", height * 0.038));
    int limbs = 4;

    /* 斜立主干基柱 */
    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = jitter * 0.4; o0.rand = rand; o0.radius_ratio = 0.72;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.38, trunk_r * 1.35, trunk_r * 1.35, o0.radius_ratio, sides, wood, &o0);

    double p1_s[3] = { 0, trunk * 0.28, 0 };
    double p1_e[3] = { 0.08 * trunk, trunk * 0.96, 0 };
    double p1_d[3] = { p1_e[0] - p1_s[0], p1_e[1] - p1_s[1], 0 };
    double p1_len = sqrt(p1_d[0] * p1_d[0] + p1_d[1] * p1_d[1]);
    double p1_nd[3] = { p1_d[0] / p1_len, p1_d[1] / p1_len, 0 };
    LpOpts o1 = qlcg_lp_opts(); o1.sides = sides; o1.tip_ratio = 0.40; o1.cap = 1.0;
    qlcg_pa_woody_stem(b, p1_s, p1_nd, p1_len, trunk_r * 0.92, stem, &o1);

    /* 枯萎横斜大枝 */
    double tips[4][3];
    for (int i = 0; i < limbs; i++) {
        double a = ((double)i / (double)limbs) * TAU + qlcg_lp_rng_next(rand) * 0.8;
        double up = 0.15 + qlcg_lp_rng_next(rand) * 0.35;
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double dlen = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        double y = trunk * (0.35 + qlcg_lp_rng_next(rand) * 0.5);
        double frac = (y - p1_s[1]) / (p1_e[1] - p1_s[1]);
        double start[3] = { p1_s[0] + (p1_e[0] - p1_s[0]) * frac, y, 0 };
        double len = height * (0.2 + qlcg_lp_rng_next(rand) * 0.18);
        double rad = trunk_r * 0.36;
        LpOpts ol = qlcg_lp_opts(); ol.sides = 4; ol.tip_ratio = 0.42; ol.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, len, rad, stem, &ol);
        tips[i][0] = start[0] + dir[0] / dlen * len;
        tips[i][1] = start[1] + dir[1] / dlen * len;
        tips[i][2] = start[2] + dir[2] / dlen * len;
        if (qlcg_lp_rng_next(rand) < 0.65) {
            double a2 = a + (qlcg_lp_rng_next(rand) - 0.5) * 1.2;
            double up2 = up * 0.65 - 0.1;
            double dir2[3] = { cos(a2) * cos(up2), sin(up2), sin(a2) * cos(up2) };
            double len2 = len * 0.42;
            double s2[3] = {
                tips[i][0] - dir[0] / dlen * rad * 0.6,
                tips[i][1] - dir[1] / dlen * rad * 0.6,
                tips[i][2] - dir[2] / dlen * rad * 0.6
            };
            LpOpts ol2 = qlcg_lp_opts(); ol2.sides = 3; ol2.tip_ratio = 0.40; ol2.cap = 1.0;
            qlcg_pa_woody_stem(b, s2, dir2, len2, trunk_r * 0.22, wood, &ol2);
        }
    }

    /* 少数残存枯针叶簇 */
    for (int i = 0; i < 3; i++) {
        int li = i % limbs;
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017;
        double len = fmin(height * 0.08, 0.45);
        double bearing = a + (qlcg_lp_rng_next(rand) - 0.5) * 0.8;
        LpRgb col = qlcg_pa_deepen(dry_leaf, qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.25; o.cup = 0.5; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_NEEDLE, tips[li], bearing, len, len * 0.5, col, &o);
    }
}

/* 马尾松物种构建主入口 */
void qlcg_plant_shu_masan(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, season);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_needles(b, def, &shapes[qlcg_pa_shape_variant(def)], .35); break;
        case PD_STATE_WITHERED: build_withered(b, def); break;
        default: build_adult(b, def, season); break;
    }
}
