#include "bamboo_growth.h"

#include "systems/model/plants/items/plant_parts.h"

#include <math.h>
#include <string.h>

int qlcg_pa_bamboo_culms(LpBuilder *b, const BambooGrowth *g, LpRng *rand,
                        BambooTwig *twigs, double (*tops)[3]) {
    double height = g->height, spread = g->spread, culm_r = g->culm_radius;
    double node_step = g->node_step, leaf_len = g->leaf_length, jitter = g->jitter;
    int culms = g->culms, blades = g->blades, sides = g->sides;
    LpRgb stem = g->stem, node = g->node, leaf = g->leaf, leaf_dark = g->leaf_dark;
    int twig_count = 0;
    for (int c = 0; c < culms; c++) {
        double a = ((double)c / (double)culms) * TAU + qlcg_lp_rng_next(rand) * 0.9;
        double rad = spread * (0.25 + qlcg_lp_rng_next(rand) * 0.75);
        double x0 = cos(a) * rad;
        double z0 = sin(a) * rad;
        double h = height * (0.62 + qlcg_lp_rng_next(rand) * 0.4);
        double lean = g->lean * (qlcg_lp_rng_next(rand) - 0.5) * 2.0;
        int nodes = qlcg_pa_js_round(h / node_step);
        if (nodes < 3) nodes = 3;
        double node_h = h / (double)nodes;
        double r = culm_r * (0.85 + qlcg_lp_rng_next(rand) * 0.4);
        double cur[3] = { x0, 0.0, z0 };
        for (int i = 0; i < nodes; i++) {
            double t = (double)i / (double)nodes;
            double t1 = (double)(i + 1) / (double)nodes;
            double y1 = (double)(i + 1) * node_h;
            double x1 = x0 + lean * y1 * 0.35 * (0.4 + t1);
            double nxt[3] = { x1, y1, z0 };
            double rn0 = r * (1.0 - t * 0.2);
            double rn1 = r * (1.0 - t1 * 0.2);
            double r_base = i > 0 ? rn0 * 0.88 : rn0;
            double r_tip = rn1 * 1.02;
            double dx = nxt[0] - cur[0], dy = nxt[1] - cur[1], dz = nxt[2] - cur[2];
            double sl = sqrt(dx * dx + dy * dy + dz * dz);
            if (sl > 0.0) {
                double d[3] = { dx / sl, dy / sl, dz / sl };
                double ov = i > 0 ? sl * 0.04 : 0.0;
                double st[3] = { cur[0] - d[0] * ov, cur[1] - d[1] * ov, cur[2] - d[2] * ov };
                double stem_tip[3] = { st[0] + d[0] * (sl + ov),
                                       st[1] + d[1] * (sl + ov),
                                       st[2] + d[2] * (sl + ov) };
                qlcg_part_stem(b, STEM_HERB, 1, st, stem_tip, r_base, r_tip / r_base, 0.0, stem);
                if (i < nodes - 1) {
                    double width = rn1 * 1.28 * (1.0 + jitter * .3 * (2.0 * qlcg_lp_rng_next(rand) - 1.0));
                    /* 维持既有竹种随机序列 */
                    for (int n = 1; n < sides; n++) qlcg_lp_rng_next(rand);
                    double collar[3] = { nxt[0], nxt[1] + node_h * .07, nxt[2] };
                    qlcg_part_stem(b, STEM_HERB, 1, nxt, collar, width, .76, i * .25, node);
                }
                if (i >= nodes / 2 && i >= nodes - 4) {
                    double back = i == nodes - 1 ? fmin(0.03, r_tip * 0.5) : 0.0;
                    double twb[3] = { nxt[0] - d[0] * back, nxt[1] - d[1] * back, nxt[2] - d[2] * back };
                    int cnt = i >= nodes - 2 ? 2 : 1;
                    for (int k = 0; k < cnt; k++) {
                        double ba = a + (double)c * 0.7 + (((i + k) % 2) ? 0.9 : -0.9)
                                    + (qlcg_lp_rng_next(rand) - 0.5) * 0.8;
                        double up = 0.38 + qlcg_lp_rng_next(rand) * 0.34;
                        double bd[3] = { cos(ba) * cos(up), sin(up), sin(ba) * cos(up) };
                        double blen = leaf_len * (0.45 + qlcg_lp_rng_next(rand) * 0.35);
                        double twig_tip[3] = { twb[0] + bd[0] * (blen),
                                               twb[1] + bd[1] * (blen),
                                               twb[2] + bd[2] * (blen) };
                        qlcg_part_stem(b, STEM_HERB, 0, twb, twig_tip, fmax(0.010, r_tip * 0.28), 0.4, 0.0, node);
                        if (twigs) {
                            BambooTwig *twig = &twigs[twig_count++];
                            memcpy(twig->base, twb, sizeof(twb));
                            memcpy(twig->dir, bd, sizeof(bd));
                            twig->len = blen;
                            twig->angle = ba;
                        }
                    }
                }
            }
            cur[0] = nxt[0]; cur[1] = nxt[1]; cur[2] = nxt[2];
        }
        if (tops) memcpy(tops[c], cur, sizeof(cur));
    }
    if (!twig_count) return 0;
    int per_tw = blades / twig_count + 1;
    for (int i = 0; i < blades; i++) {
        const BambooTwig *tw = &twigs[i % twig_count];
        int ring_idx = i / twig_count;
        double u = 0.35 + 0.58 * (((double)ring_idx + 0.5) / (double)per_tw);
        double anc[3] = { tw->base[0] + tw->dir[0] * tw->len * u,
                          tw->base[1] + tw->dir[1] * tw->len * u,
                          tw->base[2] + tw->dir[2] * tw->len * u };
        double la = tw->angle + (double)ring_idx * GOLDEN * 0.5 + (qlcg_lp_rng_next(rand) - 0.5) * 0.7;
        double len = leaf_len * (0.45 + qlcg_lp_rng_next(rand) * 0.35);
        double rise = len * (0.18 + 0.12 * qlcg_lp_rng_next(rand));
        LpRgb col = (i % 2) ? leaf : leaf_dark;
        double drop = len * (0.5 + qlcg_lp_rng_next(rand) * 0.4);
        qlcg_part_leaf(b, LEAF_LANCE, 0, anc, la, len, leaf_len * 0.15, rise, drop, col, LP_MAT_SOLID);
    }
    return twig_count;
}

double qlcg_pa_bamboo_seedling(LpBuilder *b, const PdDef *def, double height_scale,
                               double leaf_scale, double snow_at[3]) {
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
    height *= height_scale;
    trunk *= height_scale;
    leaf_r *= leaf_scale;

    double stem_r = fmax(0.012, height * 0.05);
    double p0[3] = { 0, 0, 0 };
    double yaw = TAU * qlcg_lp_rng_next(rand);
    for (int j = 1; j < 4; j++) qlcg_lp_rng_next(rand);
    qlcg_part_root(b, ROOT_WOOD, 0, p0, stem_r * 1.3, trunk * .50, yaw, stem);
    double p1[3] = { 0, trunk * 0.45, 0 };
    double width = stem_r * (.88 + .24 * qlcg_lp_rng_next(rand));
    for (int j = 1; j < 4; j++) qlcg_lp_rng_next(rand);
    double upper[3] = { p1[0], p1[1] + trunk * .56, p1[2] };
    qlcg_part_stem(b, STEM_HERB, 1, p1, upper, width, 1.0, .78, stem);

    for (int i = 0; i < 2; i++) {
        double a = (double)i * PI + qlcg_lp_rng_next(rand) * 0.5;
        double pos[3] = { cos(a) * stem_r * 0.25, trunk * (0.44 + (double)i * 0.05), sin(a) * stem_r * 0.25 };

        double plen = leaf_r * (0.95 + qlcg_lp_rng_next(rand) * 0.3);
        double pitch = -0.06 + qlcg_lp_rng_next(rand) * 0.2;
        qlcg_part_leaf(b, LEAF_LANCE, 0, pos, a, plen, leaf_r * 0.75,
                       sin(pitch) * plen, 0.0, i ? fol : fol_dark, LP_MAT_SOLID);
    }
    for (int i = 0; i < 4; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017 + qlcg_lp_rng_next(rand) * 0.4;
        double len = leaf_r * (0.7 + qlcg_lp_rng_next(rand) * 0.4);
        double pos[3] = { cos(a) * stem_r * 0.25, trunk * (0.62 + (double)i * 0.08), sin(a) * stem_r * 0.25 };
        double pitch = 0.12 + qlcg_lp_rng_next(rand) * 0.3;
        qlcg_part_leaf(b, LEAF_LANCE, 0, pos, a, len, len * 0.52,
                       sin(pitch) * len, 0.0, (i % 2) ? fol : fol_dark, LP_MAT_SOLID);
    }
    double dc[3] = { 0, trunk + leaf_r * 0.3, 0 };
    double bearing = TAU * qlcg_lp_rng_next(rand);
    for (int j = 1; j < 5; j++) qlcg_lp_rng_next(rand);
    qlcg_part_crown(b, CROWN_SHRUB, 0, dc, leaf_r * .5, leaf_r * .62, leaf_r * .5, bearing, fol_dark);

    int bud_blobs = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 2.0));
    if (bud_blobs > 2) bud_blobs = 2;
    int buds = 2 + (bud_blobs > 0 ? bud_blobs : 0);
    for (int i = 0; i < buds; i++) {
        double a = (double)i * GOLDEN + qlcg_lp_rng_next(rand);
        double len = leaf_r * (0.55 + qlcg_lp_rng_next(rand) * 0.35);
        double pos[3] = { 0, trunk + leaf_r * (0.34 + qlcg_lp_rng_next(rand) * 0.16), 0 };
        double pitch = 0.45 + qlcg_lp_rng_next(rand) * 0.3;
        qlcg_part_leaf(b, LEAF_LANCE, 0, pos, a, len, len * 0.55,
                       sin(pitch) * len, 0.0, (i % 2) ? fol : fol_dark, LP_MAT_SOLID);
    }
    snow_at[0] = snow_at[2] = 0;
    snow_at[1] = trunk + leaf_r * .5;
    return leaf_r;
}

void qlcg_pa_bamboo_withered(LpBuilder *b, const PdDef *def, double height_scale,
                             double spread_scale, int culm_delta) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 4.0);
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int culms = qlcg_pa_js_round(qlcg_pa_pnum(def, "culms", 4.0)) + culm_delta;
    if (culms < 2) culms = 2;
    if (culms > 5) culms = 5;
    double spread = qlcg_pa_pnum(def, "spread", height * 0.18) * spread_scale;
    height *= height_scale;
    double culm_r = qlcg_pa_pnum(def, "trunkRadius", height * 0.025);
    culm_r = fmax(0.02, fmin(0.08, culm_r));
    for (int c = 0; c < culms; c++) {
        double a = ((double)c / (double)culms) * TAU + qlcg_lp_rng_next(rand) * 0.8;
        double rad = spread * (0.2 + qlcg_lp_rng_next(rand) * 0.8);
        double cx = cos(a) * rad;
        double cz = sin(a) * rad;
        double h = height * (0.28 + qlcg_lp_rng_next(rand) * 0.18);
        double lean = (qlcg_lp_rng_next(rand) - 0.5) * 0.12;
        double pc[3] = { cx, 0, cz };
        double dx = lean * h, dy = h;
        double sl = sqrt(dx * dx + dy * dy);
        double dir[3] = { dx / sl, dy / sl, 0.0 };
        double end[3] = { pc[0] + dir[0] * (sl),
                          pc[1] + dir[1] * (sl),
                          pc[2] + dir[2] * (sl) };
        qlcg_part_stem(b, STEM_HERB, 1, pc, end, culm_r, 0.82, 0.0, wood);
        double leaf_len = h * 0.45;
        double pos[3] = { cx + lean * h * 0.85, h * 0.85, cz };
        double bearing = a + qlcg_lp_rng_next(rand) * 0.5;
        double pitch = -0.4 + qlcg_lp_rng_next(rand) * 0.2;
        qlcg_part_leaf(b, LEAF_LANCE, 0, pos, bearing, leaf_len, leaf_len * 0.2,
                       sin(pitch) * leaf_len, 0.0, dry_leaf, LP_MAT_SOLID);
    }
}

void qlcg_pa_bamboo_withered_short(LpBuilder *b, const PdDef *def, double height) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(def, "withered", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 8.0));
    double spread = qlcg_pa_pnum(def, "spread", fmax(0.18, height * 0.45));
    double ridge_h = fmin(0.14, fmax(0.025, height * 0.25));
    double ridge_r = fmax(0.06, spread * 0.5);
    double dc[3] = { 0, 0, 0 };
    double yaw = TAU * qlcg_lp_rng_next(rand);
    for (int j = 1; j < (sides > 4 ? sides : 4); j++) qlcg_lp_rng_next(rand);
    qlcg_part_root(b, ROOT_BASE, 2, dc, ridge_r, ridge_h * .60, yaw, wood);

    double base_n = qlcg_pa_pnum(def, "blades", qlcg_pa_pnum(def, "blobs", 5.0)) * 0.6;
    int stub_count = qlcg_pa_js_round(base_n);
    if (stub_count < 3) stub_count = 3;
    if (stub_count > 6) stub_count = 6;
    for (int i = 0; i < stub_count; i++) {
        double a = ((double)i / (double)stub_count) * TAU + (qlcg_lp_rng_next(rand) - 0.5) * 0.5;
        double stub_len = fmax(0.05, fmin(spread * 0.45, height * 0.4));
        double stub_w = fmax(0.02, stub_len * 0.28);
        double bx = cos(a) * ridge_r * 0.35;
        double bz = sin(a) * ridge_r * 0.35;
        LpRgb col = (i % 2 == 0) ? stem : dry_leaf;
        double pos[3] = { bx, ridge_h * 0.45, bz };
        double pitch = -0.04 + qlcg_lp_rng_next(rand) * 0.12;
        qlcg_part_leaf(b, LEAF_LANCE, 0, pos, a, stub_len, stub_w,
                       sin(pitch) * stub_len, 0.0, col, LP_MAT_SOLID);
    }
}
