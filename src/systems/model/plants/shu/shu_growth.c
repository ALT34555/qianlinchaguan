#include "shu_model.h"

#include <math.h>

void qlcg_pa_shu_simple_crown(LpBuilder *b, const PdDef *def, double foliage_size) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1.0)));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", qlcg_pa_pnum(def, "spread", h * 0.3))) * foliage_size;

    LpRgb leaf = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliage", "waterweed", "#50843b"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "bark", "barkLight", "#725338"), LP_WIND_BARK);

    double c1[3] = { 0, 0, 0 };
    qlcg_pa_woody_upright(b, c1, 0, h * 0.5, h * 0.04, h * 0.04, 1.0, 6, bark, NULL);
    double c2[3] = { 0, h * 0.28, 0 };
    qlcg_part_crown(b, CROWN_TREE, 2, c2, r, h * 0.72, r, 0, leaf);
    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double c3[3] = { 0, h * 0.62, 0 };
        qlcg_lp_socket(b, c3, LP_SOCKET_SNOW_CANOPY);
    }
}

void qlcg_pa_shu_feather_palm(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                              ShuSeason growth, double frond_scale, double droop_offset,
                              double frond_width, double leaflet_scale) {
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
    double frond_length = qlcg_pa_pnum(def, "frondLength", height * 0.42) * frond_scale * growth.size;
    frond_length *= shape->crown;
    double droop = qlcg_pa_clampd(qlcg_pa_pnum(def, "droop", 0.55) + growth.droop + droop_offset + (shape->crown - 1.0) * 0.45, 0.0, 1.0);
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
    double nr_prev = trunk_r * 1.05;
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
        double r_end = trunk_r * (1.05 - 0.28 * t_next) * 1.03;
        LpOpts o = qlcg_lp_opts();
        o.sides = sides; o.tip_ratio = r_end / r_start; o.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, seg_d + ov, r_start, (i % 2) ? bark : bark_light, &o);
        x = nx;
        nr_prev = trunk_r * (1.05 - 0.28 * t_next);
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
        double prev_mid[3] = { px, py, pz };
        for (int i = 0; i < segments; i++) {
            double t = (double)(i + 1) / (double)segments;
            double lift = sin(((double)i / (double)segments) * PI * 0.55) * 0.55;
            double sag = -droop * pow(t, 1.7) * 2.1;
            double ny = py + (lift + sag) * seg_len * 0.62;
            double nx = px + dx * seg_len * 0.98;
            double nz = pz + dz * seg_len * 0.98;
            double w = r0 * (1.0 - t * 0.55) * frond_width * growth.size;
            double t2 = (double)(i + 2) / (double)segments;
            double w2 = (i + 1 < segments)
                ? r0 * (1.0 - t2 * 0.55) * frond_width * growth.size
                : w * 0.34;
            LpRgb col = qlcg_pa_deepen((i % 2) ? leaf : leaf_dark, 0.25 * t);
            double from[3] = {px, py, pz}, to[3] = {nx, ny, nz};
            qlcg_part_frond_segment(b, from, to, a, w, w2, col, prev_mid);
            LpOpts leaflet = qlcg_lp_opts();
            leaflet.pitch = -.14 - droop * .32;
            leaflet.cup = .22;
            for (int side = -1; side <= 1; side += 2) {
                qlcg_pa_woody_leaf(b, LEAF_BLADE, prev_mid, a + side * 1.03, seg_len * leaflet_scale * (1.10 - .50 * t), seg_len * .19, col, &leaflet);
            }
            px = nx; py = ny; pz = nz;
        }
        for (int s = 0; s < 2; s++) {
            double sgn = (s == 0) ? 1.0 : -1.0;
            double pc[3] = {
                px + (prev_mid[0] - px) * 0.14,
                py + (prev_mid[1] - py) * 0.14,
                pz + (prev_mid[2] - pz) * 0.14
            };
            LpOpts o = qlcg_lp_opts();
            o.pitch = -0.95 - droop * 0.35 + sgn * 0.14; o.cup = 0.16; o.rand = rand;
            qlcg_pa_woody_leaf(b, LEAF_BLADE, pc, a + sgn * 0.76, seg_len * 0.8, seg_len * 0.24, qlcg_pa_deepen(leaf, 0.25), &o);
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
                qlcg_pa_woody_fruit(b, FRUIT_DRUPE, pos, rad3, 5, col, &o);
            }
        }
    }
    if (qlcg_pa_has_snow_target(def, "ground")) {
        double origin[3] = {0, 0, 0};
        qlcg_lp_socket(b, origin, LP_SOCKET_SNOW_GROUND);
    }
}

void qlcg_pa_shu_wide_crown(LpBuilder *b, const PdDef *def, const ShuShape *shape, int season,
                            ShuSeason growth, unsigned crown_variant, PlantCrownKind top_kind,
                            unsigned top_variant, PlantLeafShape tip_leaf, PaFruitBuilder draw_fruit) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 8.0);
    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.52);
    height *= shape->height;
    trunk *= shape->trunk;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1.0);
    LpRgb bark_light = qlcg_pa_tone(def, "barkLight", 1.0);
    double trunk_r = qlcg_pa_pnum(def, "trunkRadius", fmax(0.18, height * 0.055));
    double canopy = qlcg_pa_pnum(def, "canopy", height * 0.5);
    canopy *= shape->crown;
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 10.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.16);
    int limb_count = qlcg_pa_js_round(qlcg_pa_pnum(def, "limbCount", 4.0)) + shape->branches;
    if (limb_count < 2) limb_count = 2;
    double limb_length = qlcg_pa_pnum(def, "limbLength", trunk * 0.55);
    LpRgb fol = qlcg_pa_tone(def, "foliage", 1.0);
    LpRgb fol_dark = qlcg_pa_tone(def, "foliageDark", 1.0);

    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = fmin(0.10, jitter * 0.4); o0.rand = rand; o0.radius_ratio = 0.78;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.22, trunk_r * 1.35, trunk_r * 1.35, o0.radius_ratio, sides, bark, &o0);

    double p1[3] = { 0, trunk * 0.16, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.jitter = fmin(0.10, jitter * 0.5); o1.rand = rand; o1.radius_ratio = 0.76;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.84, trunk_r * 0.90, trunk_r * 0.90, o1.radius_ratio, sides, bark_light, &o1);

    int bloom_count = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0.0)), 5);
    if (season == PD_SEASON_WINTER || growth.density <= 0.0) bloom_count = 0;
    int bloom_used = 0;
    double b_rad = pd_num(&def->params, "bloomRadius", NAN);
    double limb_starts[16][3];
    double limb_tips[16][3];
    double limb_r[16];
    int saved_limbs = 0;
    for (int i = 0; i < limb_count; i++) {
        double a = ((double)i / (double)limb_count) * TAU + qlcg_lp_rng_next(rand) * 0.5;
        double up = qlcg_pa_pnum(def, "branchAngle", 0.62);
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double y = trunk - trunk_r * 1.4 - qlcg_lp_rng_next(rand) * trunk * 0.12;
        double start[3] = { 0, y, 0 };
        double len = limb_length * (0.85 + qlcg_lp_rng_next(rand) * 0.35);
        double tip[3];
        qlcg_pa_limb_to(b, start, dir, len, trunk_r * 0.55, bark_light, tip);
        double r = (canopy * (0.42 + qlcg_lp_rng_next(rand) * 0.16)) * growth.size;
        if (saved_limbs < 16) {
            for (int k = 0; k < 3; k++) {
                limb_starts[saved_limbs][k] = start[k];
                limb_tips[saved_limbs][k] = tip[k];
            }
            limb_r[saved_limbs] = r;
            saved_limbs++;
        }
        if (growth.density > 0.0) {
            double dc[3] = { tip[0], tip[1] + r * 0.04, tip[2] };
            LpOpts od = qlcg_lp_opts();
            od.jitter = fmin(0.12, jitter * 0.7); od.squash = 0.70; od.rand = rand;
            qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def) + crown_variant, dc, r, r * 0.34, r, sides, (i % 2) ? fol : fol_dark, &od);
        }
        if (bloom_used < bloom_count) {
            double fr = (!isnan(b_rad) && isfinite(b_rad) && b_rad > 0.0)
                ? qlcg_pa_clampd(b_rad, 0.03, 0.6)
                : qlcg_pa_clampd(r * 0.22, 0.04, 0.4);
            double pstart[3] = {
                start[0] + (tip[0] - start[0]) * 0.88,
                start[1] + (tip[1] - start[1]) * 0.88,
                start[2] + (tip[2] - start[2]) * 0.88
            };
            double pbase[3] = { tip[0], tip[1] + r * 0.24, tip[2] };
            double sd[3] = { pbase[0] - pstart[0], pbase[1] - pstart[1], pbase[2] - pstart[2] };
            double slen = sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
            double srad = fmax(0.016, trunk_r * 0.10);
            double fc[3] = { tip[0], tip[1] + r * 0.32, tip[2] };
            qlcg_pa_limb_to(b, pstart, sd, slen, srad, bark_light, NULL);
            qlcg_pa_limb_to(b, (double[]){ tip[0], tip[1] + r * 0.22, tip[2] },
                            (double[]){ 0, 1, 0 }, r * 0.10 + fr * 0.35, srad, bark_light, NULL);
            qlcg_pa_flower_at(b, def, fc, fr, rand);
            bloom_used++;
        }
        if (qlcg_pa_has_snow_target(def, "canopy")) {
            double sc[3] = { tip[0], tip[1] + r * 0.3, tip[2] };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
    }
    double top_r = (canopy * 0.6) * growth.size;
    if (growth.density > 0.0) {
        double tc[3] = { 0, trunk + top_r * 0.04, 0 };
        LpOpts ot = qlcg_lp_opts();
        ot.jitter = fmin(0.12, jitter * 0.6); ot.squash = 0.85; ot.rand = rand;
        qlcg_pa_woody_crown(b, top_kind, qlcg_pa_shape_variant(def) + top_variant, tc, top_r, top_r * 0.32, top_r, sides, fol, &ot);
        if (bloom_used < bloom_count) {
            double fr = (!isnan(b_rad) && isfinite(b_rad) && b_rad > 0.0)
                ? qlcg_pa_clampd(b_rad, 0.03, 0.6)
                : qlcg_pa_clampd(top_r * 0.22, 0.04, 0.4);
            double fc[3] = { 0, trunk + top_r * 0.31, 0 };
            qlcg_pa_limb_to(b, (double[]){ 0, trunk - top_r * 0.04, 0 },
                            (double[]){ 0, 1, 0 }, top_r * 0.35 + fr * 0.35,
                            fmax(0.016, trunk_r * 0.10), bark_light, NULL);
            qlcg_pa_flower_at(b, def, fc, fr, rand);
        }
        int leaf_base = qlcg_pa_js_round(qlcg_pa_pnum(def, "leafPetals",
                                         (double)qlcg_pa_js_round((double)limb_count * 3.0)));
        int leaf_n = qlcg_pa_js_round((double)leaf_base * growth.density);
        for (int i = 0; i < leaf_n; i++) {
            double a = (double)i * GOLDEN + (double)def->build_seed * 0.0011 + qlcg_lp_rng_next(rand) * 0.5;
            double rad_scale = 0.35 + 0.12 * qlcg_lp_rng_next(rand);
            double pos[3];
            double rk;
            if (i % 4 == 0 || saved_limbs == 0) {
                rk = top_r;
                pos[0] = cos(a) * rk * rad_scale;
                pos[1] = trunk + rk * (0.06 + (double)(i % 3) * 0.025);
                pos[2] = sin(a) * rk * rad_scale;
            } else {
                int k = i % saved_limbs;
                rk = limb_r[k];
                pos[0] = limb_tips[k][0] + cos(a) * rk * rad_scale;
                pos[1] = limb_tips[k][1] + rk * (0.06 + (double)(i % 3) * 0.025);
                pos[2] = limb_tips[k][2] + sin(a) * rk * rad_scale;
            }
            double plen = fmax(0.32, rk * (0.80 + 0.16 * qlcg_lp_rng_next(rand)));
            LpRgb col = qlcg_pa_deepen((i % 2) ? fol : fol_dark, qlcg_lp_rng_next(rand) * 0.25);
            LpOpts ol = qlcg_lp_opts();
            ol.pitch = 0.08 + (double)(i % 3) * 0.05; ol.cup = 0.28; ol.rand = rand;
            qlcg_pa_woody_leaf(b, tip_leaf, pos, a, plen, plen * 0.36, col, &ol);
        }
    }

    int fruit_n = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0.0)), 3);
    if (fruit_n > 0 && saved_limbs > 0
            && (def->state == PD_STATE_FRUITING || def->state == PD_STATE_NORMAL)) {
        double efr = pd_num(&def->params, "fruitRadius", NAN);
        double fr = (!isnan(efr) && isfinite(efr) && efr > 0.0)
            ? qlcg_pa_clampd(efr, 0.02, 0.5)
            : qlcg_pa_clampd(canopy * 0.08, 0.035, 0.24);
        double drop = fmax(0.06, fr * 1.45);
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
                                fmax(0.014, trunk_r * 0.08), bark_light, NULL);
                draw_fruit(b, def, pos, fr, rand);
            }
        }
    }
    if (qlcg_pa_has_snow_target(def, "ground")) {
        double origin[3] = {0, 0, 0};
        qlcg_lp_socket(b, origin, LP_SOCKET_SNOW_GROUND);
    }
}

void qlcg_pa_shu_withered_needles(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                                 const ShuWitheredNeedles *p) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", p->height_default);
    height *= shape->height;
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(def, "withered", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 8.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.2);

    double trunk = qlcg_pa_pnum(def, "trunk", height * p->trunk_default) * p->trunk_scale;
    double trunk_r = fmax(p->radius_min, qlcg_pa_pnum(def, "trunkRadius", height * p->radius_default));
    int limbs = 4;

    /* 枯立主干高桩 */
    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = jitter * 0.4; o0.rand = rand; o0.radius_ratio = 0.72;
    qlcg_pa_woody_upright(b, p0, 0, trunk * p->base_length, trunk_r * p->base_width, trunk_r * p->base_width, o0.radius_ratio, sides, wood, &o0);
    double p1[3] = { 0, trunk * p->upper_at, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.jitter = jitter * 0.5; o1.rand = rand; o1.radius_ratio = p->upper_taper;
    qlcg_pa_woody_upright(b, p1, 0, trunk * p->upper_length, trunk_r * p->upper_width, trunk_r * p->upper_width, o1.radius_ratio, sides, stem, &o1);

    /* 稀疏枯硬斜枝 */
    double tips[4][3];
    for (int i = 0; i < limbs; i++) {
        double a = ((double)i / (double)limbs) * TAU + qlcg_lp_rng_next(rand) * 0.8;
        double up = p->branch_pitch + qlcg_lp_rng_next(rand) * p->branch_pitch_range;
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double dlen = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        double y = trunk * (p->branch_at + qlcg_lp_rng_next(rand) * p->branch_at_range);
        double len = height * (p->branch_length + qlcg_lp_rng_next(rand) * p->branch_length_range);
        double start[3] = { 0, y, 0 };
        double rad = trunk_r * p->branch_width;
        LpOpts ol = qlcg_lp_opts(); ol.sides = 4; ol.tip_ratio = 0.42; ol.cap = 1.0;
        qlcg_pa_woody_stem(b, start, dir, len, rad, stem, &ol);
        tips[i][0] = start[0] + dir[0] / dlen * len;
        tips[i][1] = start[1] + dir[1] / dlen * len;
        tips[i][2] = start[2] + dir[2] / dlen * len;
        if (qlcg_lp_rng_next(rand) < p->fork_chance) {
            double a2 = a + (qlcg_lp_rng_next(rand) - 0.5) * p->fork_turn;
            double up2 = up * p->fork_pitch - p->fork_drop;
            double dir2[3] = { cos(a2) * cos(up2), sin(up2), sin(a2) * cos(up2) };
            double len2 = len * p->fork_length;
            double s2[3] = {
                tips[i][0] - dir[0] / dlen * rad * 0.6,
                tips[i][1] - dir[1] / dlen * rad * 0.6,
                tips[i][2] - dir[2] / dlen * rad * 0.6
            };
            LpOpts ol2 = qlcg_lp_opts(); ol2.sides = 3; ol2.tip_ratio = 0.40; ol2.cap = 1.0;
            qlcg_pa_woody_stem(b, s2, dir2, len2, trunk_r * p->fork_width, wood, &ol2);
        }
    }

    /* 少数残存枯死细片 */
    for (int i = 0; i < 3; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017;
        double len = fmin(height * 0.08, 0.45);
        double bearing = a + (qlcg_lp_rng_next(rand) - 0.5) * 0.8;
        LpRgb col = qlcg_pa_deepen(dry_leaf, qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.25; o.cup = 0.5; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_NEEDLE, tips[i], bearing, len, len * 0.5, col, &o);
    }
}

void qlcg_pa_shu_seedling_needles(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                                 double stem_taper) {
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
    leaf_r *= shape->crown * qlcg_pa_pnum(def, "formulaLeafFactor", 1);

    /* 幼茎基柱 */
    double stem_r = fmax(0.012, height * 0.05);
    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.rand = rand; o0.jitter = 0.1; o0.radius_ratio = stem_taper;
    qlcg_pa_woody_upright(b, p0, 0, trunk + leaf_r * 0.22, stem_r * 1.25, stem_r * 1.25, o0.radius_ratio, 4, stem, &o0);

    /* 侧展子叶针瓣 */
    for (int i = 0; i < 2; i++) {
        double a = (double)i * PI + qlcg_lp_rng_next(rand) * 0.5;
        double pos[3] = { cos(a) * stem_r * 0.45, trunk * 0.52, sin(a) * stem_r * 0.45 };
        double plen = leaf_r * (0.95 + qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.06 + qlcg_lp_rng_next(rand) * 0.2; o.cup = 0.35; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_NEEDLE, pos, a, plen, leaf_r * 0.75, i ? fol : fol_dark, &o);
    }
    for (int i = 0; i < 4; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017 + qlcg_lp_rng_next(rand) * 0.4;
        double len = leaf_r * (0.7 + qlcg_lp_rng_next(rand) * 0.4);
        double pos[3] = { cos(a) * stem_r * 0.40, trunk * (0.62 + (double)i * 0.06), sin(a) * stem_r * 0.40 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.12 + qlcg_lp_rng_next(rand) * 0.3; o.cup = 0.4; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_NEEDLE, pos, a, len, len * 0.52, (i % 2) ? fol : fol_dark, &o);
    }
    double dc[3] = { 0, trunk + leaf_r * 0.24, 0 };
    LpOpts od = qlcg_lp_opts();
    od.jitter = 0.18; od.rand = rand; od.floor_on = 1.0; od.squash = 0.45;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), dc, leaf_r * 0.5, leaf_r * 0.62, leaf_r * 0.5, 5, fol_dark, &od);

    /* 顶端聚生直立叶芽 */
    int bud_blobs = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 2.0));
    if (bud_blobs > 2) bud_blobs = 2;
    int buds = 2 + (bud_blobs > 0 ? bud_blobs : 0);
    for (int i = 0; i < buds; i++) {
        double a = (double)i * GOLDEN + qlcg_lp_rng_next(rand);
        double len = leaf_r * (0.55 + qlcg_lp_rng_next(rand) * 0.35);
        double pos[3] = { 0, trunk + leaf_r * (0.34 + qlcg_lp_rng_next(rand) * 0.18), 0 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.45 + qlcg_lp_rng_next(rand) * 0.3; o.cup = 0.42; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_NEEDLE, pos, a, len, len * 0.55, (i % 2) ? fol : fol_dark, &o);
    }
    if (qlcg_pa_has_snow_target(def, "canopy")) {
        double sc[3] = { 0, trunk + leaf_r * 0.5, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }
}
