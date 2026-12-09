/* shu.bajiao */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, bajiao, PALM, TROPICAL, 9, 9, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.09, 0.80, 1.14, -1},
    {0.88, 1.22, 0.88, 2},
};

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.2, 4, 1);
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
    double height = qlcg_pa_pnum(def, "height", 11.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.86);
    height *= shape->height;
    trunk *= shape->trunk;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    LpRgb bark_light = qlcg_pa_tone(def, "barkLight", 1.0);
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", fmax(0.16, height * 0.026));
    double lean = qlcg_pa_pnum(def, "lean", 0.16);
    int fronds = qlcg_pa_js_round(qlcg_pa_pnum(def, "fronds", 9.0)) + shape->branches;
    if (fronds < 4) fronds = 4;
    int frond_slots = fronds;
    fronds = qlcg_pa_js_round(fronds * growth.density);
    if (fronds < 2) fronds = 2;
    double frond_length = qlcg_pa_pnum(def, "frondLength", height * 0.42) * 1.62 * growth.size;
    frond_length *= shape->crown;
    double droop = qlcg_pa_clampd(qlcg_pa_pnum(def, "droop", 0.55) + growth.droop + (0.18) + (shape->crown - 1.0) * 0.45, 0.0, 1.0);
    int segments = qlcg_pa_js_round(qlcg_pa_pnum(def, "segments", 7.0));
    if (segments > 5) segments = 5;
    if (segments < 1) segments = 1;
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 10.0));
    LpRgb leaf = qlcg_pa_tone(def, "palmFrond", 1.0);
    LpRgb leaf_dark = qlcg_pa_tone(def, "foliageDark", 1.0);

    int nodes = qlcg_pa_js_round(trunk / 1.1);
    if (nodes < 3) nodes = 3;
    double x = 0.0;
    double node_h = trunk / (double)nodes;
    double nr_prev = trunk_r * 1.08;
    for (int i = 0; i < nodes; i++) {
        double t = (double)i / (double)nodes;
        double t_next = (double)(i + 1) / (double)nodes;
        double nx = x + lean * node_h * (0.35 + t * 0.9);
        double p_cur[3] = { x, (double)i * node_h, 0 };
        double p_next[3] = { nx, (double)(i + 1) * node_h, 0 };
        double dir[3] = { p_next[0] - p_cur[0], p_next[1] - p_cur[1], 0.0 };
        double seg_d = sqrt(dir[0] * dir[0] + dir[1] * dir[1]);
        if (seg_d > 1e-6) { dir[0] /= seg_d; dir[1] /= seg_d; }
        else { dir[0] = 0.0; dir[1] = 1.0; }
        double ov = (i == 0) ? 0.0 : node_h * 0.06;
        double start[3] = { p_cur[0] - dir[0] * ov, p_cur[1] - dir[1] * ov, 0.0 };
        double r_start = (i == 0) ? nr_prev : nr_prev * 0.92;
        double r_end = trunk_r * (1.08 - 0.30 * t_next) * 1.03;
        LpOpts o = qlcg_lp_opts();
        o.sides = sides; o.tip_ratio = r_end / r_start; o.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, seg_d + ov, r_start, (i % 2) ? bark : bark_light, &o);
        x = nx;
        nr_prev = trunk_r * (1.08 - 0.30 * t_next);
    }
    double crown[3] = { x, trunk, 0 };
    LpOpts oc = qlcg_lp_opts();
    oc.rand = rand; oc.cap = 1.0;
    qlcg_pa_woody_upright(b, crown, -trunk_r * 0.45, trunk_r * 1.9, trunk_r * 0.68, trunk_r * 0.68, 1.0, sides, leaf_dark, &oc);

    for (int f = 0; f < fronds; f++) {
        double a = ((double)f / (double)frond_slots) * TAU + qlcg_lp_rng_next(rand) * 0.25;
        double dx = cos(a), dz = sin(a);
        double seg_len = frond_length / (double)segments;
        double frac = (fronds > 1) ? (double)f / (double)(fronds - 1) : 0.0;
        double start_y = crown[1] + trunk_r * (1.05 + 0.48 * frac + qlcg_lp_rng_next(rand) * 0.02);
        double px = crown[0] + dx * trunk_r * 0.22, py = start_y, pz = crown[2] + dz * trunk_r * 0.22;
        double r0 = fmax(0.06, trunk_r * 0.34);
        for (int i = 0; i < segments; i++) {
            double t = (double)(i + 1) / (double)segments;
            double lift = sin(((double)i / (double)segments) * PI * 0.55) * 0.55;
            double sag = -droop * pow(t, 1.7) * 2.1;
            double ny = py + (lift + sag) * seg_len * 0.62;
            double nx = px + dx * seg_len * 0.98;
            double nz = pz + dz * seg_len * 0.98;
            double w = r0 * (1.0 - t * 0.55) * 6.89 * growth.size;
            LpRgb col = qlcg_pa_deepen((i % 2) ? leaf : leaf_dark, 0.25 * t);
            double from[3] = {px, py, pz}, to[3] = {nx, ny, nz};
            qlcg_part_frond_segment(b, from, to, a, w, w * .34, col, NULL);
            px = nx; py = ny; pz = nz;
        }
        for (int s = 0; s < 2; s++) {
            double sgn = (s == 0) ? 1.0 : -1.0;
            double pc[3] = { px, py, pz };
            LpOpts o = qlcg_lp_opts();
            o.pitch = -0.3 - droop * 0.35; o.cup = 0.3; o.rand = rand;
            qlcg_pa_woody_leaf(b, LEAF_BLADE, pc, a + sgn * 0.34, seg_len * 0.8, seg_len * 0.24, qlcg_pa_deepen(leaf, 0.25), &o);
        }
        if (qlcg_pa_has_snow_target(def, "canopy") && (f % 2 == 0)) {
            double sc[3] = { crown[0] + dx * frond_length * 0.25,
                             crown[1] + trunk_r * 2.1,
                             crown[2] + dz * frond_length * 0.25 };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
    }

    int bloom_n = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0.0)), 5);
    if (bloom_n > 0) {
        double fr = pd_num(&def->params, "bloomRadius", NAN);
        double f_rad = (!isnan(fr) && isfinite(fr) && fr > 0.0)
            ? qlcg_pa_clampd(fr, 0.03, 0.6)
            : qlcg_pa_clampd(frond_length * 0.05, 0.04, 0.35);
        for (int i = 0; i < bloom_n; i++) {
            double a = ((double)i / (double)bloom_n) * TAU + qlcg_lp_rng_next(rand) * 0.4;
            double reach = trunk_r * (1.05 + qlcg_lp_rng_next(rand) * 0.32);
            double fy = crown[1] + trunk_r * (0.75 + qlcg_lp_rng_next(rand) * 0.55);
            double neck[3] = { crown[0], crown[1] + trunk_r * 0.95, crown[2] };
            double fbase[3] = { crown[0] + cos(a) * reach, fy, crown[2] + sin(a) * reach };
            double d1[3] = { fbase[0] - neck[0], fbase[1] - neck[1], fbase[2] - neck[2] };
            qlcg_pa_limb_to(b, neck, d1, sqrt(d1[0] * d1[0] + d1[1] * d1[1] + d1[2] * d1[2]),
                            fmax(0.02, trunk_r * 0.14), leaf_dark, NULL);
            qlcg_pa_limb_to(b, fbase, (double[]){ 0, 1, 0 }, f_rad * 0.45,
                            fmax(0.016, trunk_r * 0.10), leaf_dark, NULL);
            qlcg_pa_flower_at(b, def, fbase, f_rad, rand);
        }
    }
    int fruit_n = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0.0)), 3);
    if (fruit_n > 0) {
        LpRgb col = qlcg_pa_tone(def, "fruit", 1.0);
        for (int i = 0; i < fruit_n; i++) {
            double a = ((double)i / (double)fruit_n) * TAU + qlcg_lp_rng_next(rand);
            double pos[3] = { crown[0] + cos(a) * trunk_r * 1.18,
                              crown[1] + trunk_r * 0.35,
                              crown[2] + sin(a) * trunk_r * 1.18 };
            qlcg_lp_socket(b, pos, LP_SOCKET_FRUIT);
            if (def->state == PD_STATE_FRUITING) {
                double fneck[3] = { crown[0], crown[1] + trunk_r * 0.65, crown[2] };
                double fdir[3] = { pos[0] - fneck[0], pos[1] - fneck[1], pos[2] - fneck[2] };
                qlcg_pa_limb_to(b, fneck, fdir, sqrt(fdir[0] * fdir[0] + fdir[1] * fdir[1] + fdir[2] * fdir[2]),
                                fmax(0.02, trunk_r * 0.14), leaf_dark, NULL);
                double rad3[3] = { trunk_r * 0.55, trunk_r * 0.55, trunk_r * 0.55 };
                LpOpts o = qlcg_lp_opts();
                o.jitter = 0.12; o.rand = rand; o.mat = LP_MAT_FRUIT; o.rings = 1;
                qlcg_pa_woody_fruit(b, FRUIT_BERRY, pos, rad3, 5, col, &o);
            }
        }
    }
    if (qlcg_pa_has_snow_target(def, "ground")) {
        double origin[3] = {0, 0, 0};
        qlcg_lp_socket(b, origin, LP_SOCKET_SNOW_GROUND);
    }
}

static void build_seedling(LpBuilder *b, const PdDef *def) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double species_h = qlcg_pa_pnum(def, "height", 0.5);
    double height = fmin(species_h, fmax(0.08, species_h * 0.42));
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.52);
    if (trunk > height * 0.62) trunk = height * 0.62;
    LpRgb stem = qlcg_pa_tone(def, "barkLight", 1.0);
    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb fol_dark = qlcg_pa_tone(def, "foliageDark", 1.0);
    double leaf_r = qlcg_pa_pnum(def, "canopy", height * 0.3);
    if (leaf_r > height * 0.4) leaf_r = height * 0.4;
    height *= shape->height;
    trunk *= shape->trunk;
    leaf_r *= shape->crown;

    double stem_r = fmax(0.012, height * 0.05);
    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.rand = rand; o0.jitter = 0.1; o0.cap = 1.0;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.5, stem_r * 1.3, stem_r * 1.3, 1.0, 4, stem, &o0);
    double p1[3] = { 0, trunk * 0.44, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.rand = rand; o1.jitter = 0.1; o1.cap = 1.0;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.60, stem_r, stem_r, 1.0, 4, stem, &o1);

    for (int i = 0; i < 2; i++) {
        double a = (double)i * PI + qlcg_lp_rng_next(rand) * 0.5;
        double pos[3] = { cos(a) * stem_r * 0.45, trunk * (0.54 + (double)i * 0.04), sin(a) * stem_r * 0.45 };

        double plen = leaf_r * (0.95 + qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.02 + (double)i * 0.10 + qlcg_lp_rng_next(rand) * 0.14; o.cup = 0.35; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_BLADE, pos, a, plen, leaf_r * 0.75, i ? fol : fol_dark, &o);
    }
    for (int i = 0; i < 4; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017 + qlcg_lp_rng_next(rand) * 0.4;
        double len = leaf_r * (0.7 + qlcg_lp_rng_next(rand) * 0.4);
        double pos[3] = { cos(a) * stem_r * 0.45, trunk * (0.66 + (double)i * 0.06), sin(a) * stem_r * 0.45 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.14 + (double)(i % 2) * 0.09 + qlcg_lp_rng_next(rand) * 0.22; o.cup = 0.4; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_BLADE, pos, a, len, len * 0.52, (i % 2) ? fol : fol_dark, &o);
    }
    double dc[3] = { 0, trunk + leaf_r * 0.22, 0 };
    LpOpts od = qlcg_lp_opts();
    od.jitter = 0.22; od.rand = rand;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + 2, dc, leaf_r * 0.5, leaf_r * 0.62, leaf_r * 0.5, 5, fol_dark, &od);

    int bud_blobs = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 2.0));
    if (bud_blobs > 2) bud_blobs = 2;
    int buds = 2 + (bud_blobs > 0 ? bud_blobs : 0);
    for (int i = 0; i < buds; i++) {
        double a = (double)i * GOLDEN + qlcg_lp_rng_next(rand);
        double len = leaf_r * (0.55 + qlcg_lp_rng_next(rand) * 0.35);
        double pos[3] = { 0, dc[1] + leaf_r * (0.14 + (double)i * 0.04), 0 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.45 + (double)(i % 2) * 0.09 + qlcg_lp_rng_next(rand) * 0.22; o.cup = 0.42; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_BLADE, pos, a, len, len * 0.55, (i % 2) ? fol : fol_dark, &o);
    }
    if (qlcg_pa_has_snow_target(def, "canopy")) {
        double sc[3] = { 0, trunk + leaf_r * 0.5, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }
}

void qlcg_plant_shu_bajiao(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, season);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: build_seedling(b, def); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_tropical(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season); break;
    }
}
