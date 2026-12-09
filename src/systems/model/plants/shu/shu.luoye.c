/* shu.luoye */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, luoye, CONIFER, DECIDUOUS_NEEDLE, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_SEED, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.17, 0.78, 1.13, -1},
    {0.88, 1.24, 0.86, 1},
};

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0, 0, 3);
}

/* 简模高裸干轻巧疏冠 */
static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", 16.0));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", h * 0.22)) * season_growth(def, season).size;
    LpRgb leaf = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliage", "larch", "#5d8a44"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "bark", "barkLight", "#725338"), LP_WIND_BARK);

    /* 高耸光洁裸干 */
    double c1[3] = { 0, 0, 0 };
    LpOpts oc1 = qlcg_lp_opts(); oc1.radius_ratio = 0.55;
    qlcg_pa_woody_upright(b, c1, 0, h * 0.54, h * 0.032, h * 0.032, oc1.radius_ratio, 5, bark, &oc1);

    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double cs[3] = { 0, h * 0.88, 0 };
        qlcg_lp_socket(b, cs, LP_SOCKET_SNOW_CANOPY);
    }

    /* 冬季落叶后保留枝干 */
    if (season == PD_SEASON_WINTER) {
        double cb[3] = { 0, h * 0.46, 0 };
        LpOpts ocb = qlcg_lp_opts(); ocb.radius_ratio = 0.25;
        qlcg_pa_woody_upright(b, cb, 0, h * 0.44, h * 0.017, h * 0.017, ocb.radius_ratio, 4, bark, &ocb);
        return;
    }

    /* 春夏秋轻盈卵形冠 */
    double c2[3] = { 0, h * 0.46, 0 };
    LpOpts oc = qlcg_lp_opts(); oc.floor_on = 1.0; oc.squash = 0.35;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 4, c2, r, h * 0.48, r, 5, leaf, &oc);
}

/* 成年态高裸干疏朗轻羽冠 */
static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    ShuSeason growth = season_growth(def, season);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 16.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.44);
    height *= shape->height;
    trunk *= shape->trunk;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    LpRgb bark_light = qlcg_pa_tone(def, "barkWarm", 1.0);
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", fmax(0.18, height * 0.032));
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.22);
    double base_radius = qlcg_pa_pnum(def, "layerRadius", canopy);
    base_radius *= shape->crown;
    double span = height - trunk;
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 4.0, 7.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.16);
    int is_winter = season == PD_SEASON_WINTER &&
                    def->state != PD_STATE_FLOWERING && def->state != PD_STATE_FRUITING;

    /* 锥化挺拔裸露主干 */
    double top_y = trunk + span * 0.84;
    double st_h = span * 0.18;
    double p0[3] = { 0, 0, 0 };
    LpOpts ot0 = qlcg_lp_opts();
    ot0.jitter = jitter * 0.4; ot0.rand = rand; ot0.radius_ratio = 0.72;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.45, trunk_r * 1.25, trunk_r * 1.25, ot0.radius_ratio, sides, bark, &ot0);

    double p1[3] = { 0, trunk * 0.38, 0 };
    LpOpts ot1 = qlcg_lp_opts();
    ot1.jitter = jitter * 0.4; ot1.rand = rand; ot1.radius_ratio = 0.70;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.68, trunk_r * 0.88, trunk_r * 0.88, ot1.radius_ratio, sides, bark, &ot1);

    /* 树冠延伸锥化中轴 */
    double p2_top = is_winter ? (trunk + span * 0.88) : (top_y + st_h * 0.25);
    double p2[3] = { 0, trunk * 0.96, 0 };
    LpOpts ot2 = qlcg_lp_opts();
    ot2.jitter = jitter * 0.2; ot2.rand = rand; ot2.radius_ratio = 0.16;
    qlcg_pa_woody_upright(b, p2, 0, p2_top - p2[1], trunk_r * 0.60, trunk_r * 0.60, ot2.radius_ratio, sides, bark, &ot2);

    /* 中上部斜展大骨干分枝 */
    int limb_count = 5 + shape->branches;
    double tips[6][3];
    for (int k = 0; k < limb_count; k++) {
        double a = ((double)k / (double)limb_count) * TAU + qlcg_lp_rng_next(rand) * 0.6;
        double up = 0.45 + qlcg_lp_rng_next(rand) * 0.35;
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double dlen = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        double ly = trunk + span * (0.12 + (double)k * 0.13) + (qlcg_lp_rng_next(rand) - 0.5) * 0.3;
        double start[3] = { 0, ly, 0 };
        double llen = base_radius * (0.85 + qlcg_lp_rng_next(rand) * 0.35) * (1.0 - (double)k * 0.12);
        double rad = trunk_r * 0.38;
        LpOpts ol = qlcg_lp_opts(); ol.sides = 4; ol.tip_ratio = 0.42; ol.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, llen, rad, bark_light, &ol);
        tips[k][0] = start[0] + dir[0] / dlen * llen;
        tips[k][1] = start[1] + dir[1] / dlen * llen;
        tips[k][2] = start[2] + dir[2] / dlen * llen;

        /* 冬季落叶期次级光秃枝桠 */
        if (is_winter) {
            double a2 = a + (qlcg_lp_rng_next(rand) - 0.5) * 0.9;
            double up2 = up * 0.6 - 0.15;
            double dir2[3] = { cos(a2) * cos(up2), sin(up2), sin(a2) * cos(up2) };
            double s2[3] = {
                tips[k][0] - dir[0] / dlen * rad * 0.55,
                tips[k][1] - dir[1] / dlen * rad * 0.55,
                tips[k][2] - dir[2] / dlen * rad * 0.55
            };
            LpOpts ol2 = qlcg_lp_opts(); ol2.sides = 3; ol2.tip_ratio = 0.40; ol2.cap = 1.0;
            qlcg_pa_woody_stem(b, s2, dir2, llen * 0.5, trunk_r * 0.18, bark, &ol2);
        }
    }

    /* 冬季落叶形态与枝头落雪 */
    if (is_winter) {
        if (qlcg_pa_has_snow_target(def, "canopy")) {
            for (int k = 0; k < limb_count; k++) {
                double sc[3] = { tips[k][0], tips[k][1] + 0.08, tips[k][2] };
                qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
            }
            double tc[3] = { 0, trunk + span * 0.88, 0 };
            qlcg_lp_socket(b, tc, LP_SOCKET_SNOW_CANOPY);
        }
        return;
    }

    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb dark = qlcg_pa_tone(def, "foliageDark", 1.0);

    /* 骨干枝端嵌合叶丛团 */
    double tip_r[6] = { 0 };
    for (int k = 0; k < limb_count; k++) {
        double *tip = tips[k];
        double cr = (base_radius * 0.42 * (0.85 + qlcg_lp_rng_next(rand) * 0.3)) * growth.size;
        tip_r[k] = cr;
        double dc[3] = { tip[0], tip[1] - cr * 0.08, tip[2] };
        LpOpts od = qlcg_lp_opts();
        od.jitter = 0.2; od.rand = rand; od.floor_on = 1.0; od.squash = 0.42;
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 4, dc, cr, cr * 0.65, cr, 5, (k % 2 == 0) ? fol : dark, &od);

        /* 羽毛状下垂小枝片 */
        int feathers = 3;
        for (int f = 0; f < feathers; f++) {
            double fa = (double)f * 2.1 + qlcg_lp_rng_next(rand) * 0.4;
            double fpos[3] = { tip[0] + cos(fa) * cr * 0.18, tip[1] - cr * 0.02, tip[2] + sin(fa) * cr * 0.18 };
            LpOpts of = qlcg_lp_opts();
            of.pitch = -0.38; of.cup = 0.35; of.rand = rand;
            qlcg_pa_woody_leaf(b, LEAF_NEEDLE, fpos, fa, cr * 1.05, cr * 0.42, fol, &of);
        }
    }

    /* 主轴中上部透气叶簇 */
    int central_puffs = 4;
    for (int c = 0; c < central_puffs; c++) {
        double ct = (double)c / (double)central_puffs;
        double cy = trunk + span * (0.35 + ct * 0.55);
        double cr = (base_radius * (0.65 - ct * 0.35) * (0.85 + qlcg_lp_rng_next(rand) * 0.3)) * growth.size;
        double a = (double)c * GOLDEN + (double)def->build_seed * 0.01;
        double cpos[3] = { cos(a) * cr * 0.22, cy, sin(a) * cr * 0.22 };
        LpOpts oc = qlcg_lp_opts();
        oc.jitter = 0.18; oc.rand = rand; oc.floor_on = 1.0; oc.squash = 0.42;
        qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 4, cpos, cr, cr * 0.72, cr, 5, (c % 2 == 0) ? fol : dark, &oc);
    }

    /* 梢头轻柔窄尖顶 */
    double st[3] = { 0, top_y, 0 };
    LpOpts os = qlcg_lp_opts();
    os.jitter = 0.10; os.rand = rand; os.cap = 1.0; os.radius_ratio = 0.0;
    qlcg_pa_woody_pine_tier(b, st, base_radius * 0.25, st_h, 4, fol, &os);

    /* 雪片挂点 */
    if (qlcg_pa_has_snow_target(def, "canopy")) {
        double sc[3] = { 0, top_y + st_h * 0.45, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }

    if (def->state == PD_STATE_FRUITING) {
        int cones = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 3)), 3);
        LpRgb color = qlcg_lp_mix(bark_light, qlcg_pa_tone(def, "fruit", 1), .46);
        for (int k = 0; k < cones && k < 6; k++) {
            int branch = k % limb_count;
            const double *tip = tips[branch];
            double bearing = k * GOLDEN + .37;
            double size = fmax(.085, tip_r[branch] * .13);
            double at[3] = {tip[0] + cos(bearing) * size, tip[1] + size * .70,
                            tip[2] + sin(bearing) * size};
            qlcg_part_stem(b, STEM_HERB, 0, tip, at, size * .17, .44, bearing, bark_light);
            qlcg_part_fruit(b, FRUIT_CONE, (unsigned)k, at, size, size * 1.36, size,
                            bearing, color, LP_MAT_FRUIT);
            qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
        }
    }

    /* 开花期叶丛雄球花 */
    int pollen = qlcg_pa_bloom_count_for(def, 0, 14);
    if (pollen > 0) {
        LpRgb pcol = qlcg_pa_tone(def, "pollen", 1.0);
        LpRgb twig_c = qlcg_pa_deepen(fol, 0.2);
        for (int k = 0; k < pollen; k++) {
            int bi = k % limb_count;
            double *tip = tips[bi];
            double cr = tip_r[bi];
            double a = (double)k * GOLDEN + 0.33;
            double dlen = sqrt(0.85 * 0.85 + 0.38 * 0.38);
            double dir[3] = { cos(a) * 0.85 / dlen, 0.38 / dlen, sin(a) * 0.85 / dlen };
            double plen = cr * 0.72;
            double gp[3] = {
                tip[0] + dir[0] * plen,
                tip[1] + dir[1] * plen,
                tip[2] + dir[2] * plen
            };
            LpOpts ol = qlcg_lp_opts();
            ol.sides = 3; ol.tip_ratio = 0.65; ol.cap = 1.0;
            qlcg_pa_woody_stem(b, tip, dir, plen, 0.020, twig_c, &ol);
            double sz[3] = { 0.08, 0.10, 0.08 };
            LpOpts op = qlcg_lp_opts();
            op.mat = LP_MAT_BLOOM; op.rand = rand;
            qlcg_pa_woody_fruit(b, FRUIT_CONE, gp, sz, 3, pcol, &op);
        }
    }
}

/* 枯萎态干瘦裸枝桩 */
static void build_withered(LpBuilder *b, const PdDef *def) {
    static const ShuWitheredNeedles profile = {
        .height_default = 15.0, .trunk_default = .42, .trunk_scale = .60,
        .radius_min = .08, .radius_default = .032, .base_length = .36,
        .base_width = 1.3, .upper_at = .28, .upper_taper = .36,
        .upper_length = .72, .upper_width = .92, .branch_pitch = .25,
        .branch_pitch_range = .40, .branch_at = .35, .branch_at_range = .50,
        .branch_length = .20, .branch_length_range = .18, .branch_width = .32,
        .fork_chance = .65, .fork_turn = 1.2, .fork_pitch = .65,
        .fork_drop = .10, .fork_length = .42, .fork_width = .20,
    };
    qlcg_pa_shu_withered_needles(b, def, &shapes[qlcg_pa_shape_variant(def)], &profile);
}

/* 落叶松物种构建主入口 */
void qlcg_plant_shu_luoye(LpBuilder *b, const PdDef *def, int season, int form) {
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
