#include "shu_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

double qlcg_pa_shu_trunk_depth(double radius) {
    return qlcg_pa_clampd(radius * .9, .04, .65);
}

ShuSeason qlcg_pa_shu_season(const PdDef *def, int season, double winter_leaf, int cold, int heat) {
    double heat_stress = qlcg_pa_tolerance(def, "naire", heat) / 4.0;
    double cold_stress = qlcg_pa_tolerance(def, "naihan", cold) / 4.0;
    switch (season) {
        case PD_SEASON_NONE: return (ShuSeason){ 1, 1, 0 };
        case PD_SEASON_SPRING:
            return (ShuSeason){ .70 + .20 * winter_leaf, .75 + .10 * winter_leaf, -.09 };
        case PD_SEASON_SUMMER:
            return (ShuSeason){ 1.0 - .20 * heat_stress, 1.09 - .28 * heat_stress, .39 * heat_stress };
        case PD_SEASON_AUTUMN:
            return (ShuSeason){ .49 + .46 * winter_leaf, .86 + .08 * winter_leaf, .12 };
        default:
            return (ShuSeason){ winter_leaf, .83 - .34 * cold_stress, .18 + .36 * cold_stress };
    }
}

static void tree_segment(LpBuilder *b, const double a[3], const double z[3],
                         double radius, double taper, int sides, LpRgb color) {
    double d[3] = {z[0] - a[0], z[1] - a[1], z[2] - a[2]};
    double length = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (length <= 0) return;
    for (int i = 0; i < 3; i++) d[i] /= length;
    LpOpts o = qlcg_lp_opts();
    o.sides = sides;
    o.tip_ratio = taper;
    qlcg_pa_woody_stem(b, a, d, length, radius, color, &o);
}

static void tree_leaf(LpBuilder *b, const double tip[3], double a, double len,
                      const ShuProfile *p, const ShuSeason *s, LpRgb color) {
    LpOpts o = qlcg_lp_opts();
    o.pitch = .24 - s->droop;
    o.cup = .28;
    double width = len * p->leaf_width;
    if (p->leaf_style == SHU_LEAF_FAN || p->leaf_style == SHU_LEAF_LOBED) {
        PlantLeafShape shape = p->leaf_style == SHU_LEAF_FAN ? LEAF_FAN : LEAF_OVATE;
        unsigned lobes = p->leaf_style == SHU_LEAF_FAN ? 0 : 5;
        qlcg_part_leaf(b, shape, lobes, tip, a, len, width, len * sin(o.pitch), 0,
                       color, LP_MAT_SOLID);
    } else if (p->leaf_style == SHU_LEAF_COMPOUND) {
        double dx = cos(a), dz = sin(a);
        double rend[3] = {tip[0] + dx * len * .74, tip[1], tip[2] + dz * len * .74};
        tree_segment(b, tip, rend, fmax(.008, len * .022), .45, 3, color);
        for (int i = 0; i < 3; i++) {
            double t = (i + 1) * .23;
            double node[3] = {tip[0] + dx * len * t, tip[1], tip[2] + dz * len * t};
            for (int side = -1; side <= 1; side += 2)
                qlcg_pa_woody_leaf(b, LEAF_OVATE, node, a + side * .91, len * (.62 - t * .35), width, color, &o);
        }
    } else {
        qlcg_pa_woody_leaf(b, LEAF_OVATE, tip, a, len, width, color, &o);
    }
}

void qlcg_pa_shu_broadleaf(LpBuilder *b, const PdDef *def, int season, int form,
                           const ShuProfile *p, const ShuShape *shape, PaFruitBuilder draw_fruit) {
    ShuSeason s = qlcg_pa_shu_season(def, season, p->winter_leaf, p->cold, p->heat);
    double leaf_factor = qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    s.size *= leaf_factor;
    if (season == PD_SEASON_SUMMER && p->summer_fullness > 0) {
        s.size *= p->summer_fullness;
        s.density = fmin(1.0, s.density * p->summer_fullness);
    }
    double h = fmax(.25, qlcg_pa_pnum(def, "height", 10));
    double r = fmax(.10, qlcg_pa_pnum(def, "canopy", h * .36));
    double trunk = qlcg_pa_clampd((qlcg_pa_pnum(def, "trunk", h * p->crown_base)
                                 + h * p->crown_base) * .5, h * .20, h * .71);
    double radius = fmin(h * .12, qlcg_pa_pnum(def, "trunkRadius", h * .044));
    h *= shape->height;
    r *= shape->crown;
    trunk *= shape->trunk;
    double lean = r * p->lean;
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    LpRgb twig = qlcg_pa_tone(def, "barkLight", 1);
    LpRgb leaf = qlcg_pa_tone(def, "foliage", 1);
    LpRgb dark = qlcg_pa_tone(def, "foliageDark", 1);
    LpRng skeleton, detail, dome_rng;
    qlcg_lp_rng_seed(&skeleton, def->build_seed);
    qlcg_lp_rng_seed(&detail, def->build_seed ^ 0x6f3d8ab1u);
    qlcg_lp_rng_seed(&dome_rng, def->build_seed ^ 0x9e3779b9u);
    double phase = qlcg_lp_rng_next(&skeleton) * TAU + qlcg_pa_pnum(def, "formulaPhase", 0);

    double root[3] = {0, 0, 0};
    double base[3] = {0, -qlcg_pa_shu_trunk_depth(radius), 0};
    double fork[3] = {lean, trunk, 0};
    double leader[3] = {lean * .82, trunk + (h - trunk) * (.57 + p->rise * .48), r * .07};
    tree_segment(b, base, fork, radius, .57, 7, bark);
    qlcg_part_root(b, ROOT_WOOD, qlcg_pa_shape_variant(def), root, radius * 1.48,
                   radius * .93, phase, bark);
    tree_segment(b, fork, leader, radius * .58, .10, 5, twig);

    int simple = form == VEG_FORM_SIMPLE;
    int umbrella = p->hang > 1.0;
    int fan = p->leaf_style == SHU_LEAF_FAN;
    double branch_factor = qlcg_pa_pnum(def, "formulaBranchFactor", 1);
    double branch_reach = qlcg_pa_pnum(def, "formulaBranchReach", 1);
    int limb_count = qlcg_pa_js_round(qlcg_pa_clampd((p->limbs + shape->branches) * branch_factor, 2, 14));
    int limbs = simple ? (limb_count + 1) / 2 : limb_count;
    int flowers = qlcg_pa_bloom_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 0)), 6);
    int fruits = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0)), 3);
    int sites = (int)ceil(fmax(flowers, fruits) / (double)limbs);
    int min_sites = qlcg_pa_js_round(fmax(2, (fan ? 4 : 3) * leaf_factor));
    if (sites < min_sites) sites = min_sites;
    if (sites > 6) sites = 6;
    if (def->state == PD_STATE_NORMAL && season != p->bloom_season) flowers = 0;
    if (season == PD_SEASON_SPRING && flowers > 0 && p->winter_leaf < .2) s.density *= .62;
    if (simple) {
        sites = 2;
        flowers = flowers > 0;
        fruits = fruits > 0;
    }
    int snow_canopy = qlcg_pa_has_snow_target(def, "canopy");
    double fruit_size = qlcg_pa_pnum(def, "fruitRadius", 0);
    fruit_size = fruit_size > 0 ? qlcg_pa_clampd(fruit_size, .02, .5)
                               : qlcg_pa_clampd(r * .08, .035, .24);
    double bloom_size = qlcg_pa_pnum(def, "bloomRadius", 0);
    bloom_size = bloom_size > 0 ? qlcg_pa_clampd(bloom_size, .03, .6)
                               : qlcg_pa_clampd(r * .12, .04, .4);
    double umbrella_size = r * p->cluster * s.size;
    LpOpts crown = qlcg_lp_opts();
    crown.rings = 1;
    crown.squash = .18;
    if (umbrella && s.density > 0) {
        double center[3] = {leader[0], trunk + (leader[1] - trunk) * .67, leader[2] * .67};
        qlcg_pa_woody_crown(b, CROWN_PINE, qlcg_pa_shape_variant(def), center, umbrella_size * 1.60, umbrella_size * .48, umbrella_size * 1.52, 7, dark, &crown);
    }

    for (int i = 0; i < limbs; i++) {
        double t = (i + .22 + .56 * qlcg_lp_rng_next(&skeleton)) / limbs;
        double a = phase + i * GOLDEN + .30 * qlcg_lp_rng_next(&skeleton);
        double dx = cos(a), dz = sin(a);
        double variation = .75 + .25 * qlcg_lp_rng_next(&skeleton);
        double reach = r * p->reach * branch_reach * variation * (1.10 - .30 * t);
        double branch_range = fan ? .91 : .64;
        double start[3] = {lean + (leader[0] - lean) * t * branch_range,
                           trunk + (leader[1] - trunk) * t * branch_range, leader[2] * t * branch_range};
        double lift = (h - trunk) * p->rise * variation * (1.0 - .46 * t);
        double elbow[3] = {start[0] + dx * reach * .52, start[1] + lift * .64, start[2] + dz * reach * .52};
        double end[3] = {start[0] + dx * reach, start[1] + lift, start[2] + dz * reach};
        double branch_r = radius * (.49 - .25 * t);
        tree_segment(b, start, elbow, branch_r, .57, 5, bark);

        if (umbrella && s.density > 0) {
            double center[3] = {(elbow[0] + end[0]) * .5, (elbow[1] + end[1]) * .5,
                                (elbow[2] + end[2]) * .5};
            crown.rot_y = a;
            qlcg_pa_woody_crown(b, CROWN_PINE, (unsigned)i + qlcg_pa_shape_variant(def), center, umbrella_size * 1.16, umbrella_size * .44, umbrella_size, 6, i % 2 ? leaf : dark, &crown);
        }

        for (int j = 0; j < sites; j++) {
            double u = .40 + .60 * (j + 1) / sites;
            double bearing = a + (j % 2 ? 1 : -1) * (1.12 - .54 * u);
            double vx = cos(bearing), vz = sin(bearing);
            double node[3] = {elbow[0] + (end[0] - elbow[0]) * u,
                              elbow[1] + (end[1] - elbow[1]) * u,
                              elbow[2] + (end[2] - elbow[2]) * u};
            double tip[3] = {node[0] + vx * r * .23, node[1] + r * (.12 - p->hang * u),
                             node[2] + vz * r * .23};
            if (j == 0)
                qlcg_part_fork(b, (unsigned)i + qlcg_pa_shape_variant(def), elbow, node,
                               end, tip, branch_r * .58, twig);
            else
                tree_segment(b, node, tip, branch_r * .23, .26, 3, twig);
            double fill = (j + .5) / sites;
            int has_dome = 0;
            double clump = 0.0, top = 0.0;
            if (umbrella && s.density > 0) {
                int leaves = simple ? 2 : qlcg_pa_js_round(2 + s.density * 4);
                double length = r * .19 * s.size;
                for (int k = 0; k < leaves; k++) {
                    double v = (k + .45) / leaves;
                    double point[3] = {node[0] + (tip[0] - node[0]) * v,
                                       node[1] + (tip[1] - node[1]) * v,
                                       node[2] + (tip[2] - node[2]) * v};
                    tree_leaf(b, point, bearing + (k % 2 ? 1.12 : -1.12),
                              length * (1.04 - .32 * v), p, &s, k % 2 ? leaf : dark);
                }
            } else if (fill <= s.density) {
                has_dome = 1;
                clump = r * p->cluster * s.size * (.81 + .24 * u);
                top = clump * (.72 - .34 * p->hang) * (.95 + .05 * (double)((i * 2 + j) % 3));
                LpOpts o = qlcg_lp_opts();
                o.rot_y = bearing + (double)j * .29 + (double)i * .43;
                o.squash = .22 + .06 * (double)((i + j) % 3);
                o.jitter = .14;
                o.rand = &dome_rng;
                qlcg_pa_woody_crown(b, CROWN_TREE, (unsigned)(p->leaf_style * 2 + (p->hang > .45) + qlcg_pa_shape_variant(def)), tip, clump, top, clump * .83, 5, i % 2 ? leaf : dark, &o);
                double point[3] = {tip[0] + vx * clump * .24, tip[1] + top * .18,
                                   tip[2] + vz * clump * .24};
                if (!simple) {
                    tree_leaf(b, point, bearing, clump * 1.18, p, &s, leaf);
                    if (fan) {
                        for (int k = 1; k <= 3; k++) {
                            double v = k * .23;
                            double sprig[3] = {node[0] + (tip[0] - node[0]) * v,
                                               node[1] + (tip[1] - node[1]) * v,
                                               node[2] + (tip[2] - node[2]) * v};
                            tree_leaf(b, sprig, bearing + (k % 2 ? 1.05 : -1.05),
                                      clump * (.84 + .24 * v), p, &s, k % 2 ? dark : leaf);
                        }
                    } else if (p->hang > .7) {
                        for (int k = 1; k <= 3; k++) {
                            double v = k * .23;
                            double sprig[3] = {node[0] + (tip[0] - node[0]) * v,
                                               node[1] + (tip[1] - node[1]) * v,
                                               node[2] + (tip[2] - node[2]) * v};
                            tree_leaf(b, sprig, bearing + (k % 2 ? .92 : -.92),
                                      clump * 1.07, p, &s, dark);
                        }
                    }
                }
            }

            int slot = j * limbs + i;
            if (slot < flowers) {
                double fpos[3] = {tip[0], tip[1], tip[2]};
                if (has_dome) {
                    fpos[0] = tip[0] + vx * clump * .56;
                    fpos[1] = tip[1] + top * .68;
                    fpos[2] = tip[2] + vz * clump * .56;
                    tree_segment(b, tip, fpos, fmax(.008, bloom_size * .07), .65, 4, twig);
                }
                double fbot[3] = {fpos[0], fpos[1] - bloom_size * .05, fpos[2]};
                double ftop[3] = {fpos[0], fpos[1] + bloom_size * .36, fpos[2]};
                tree_segment(b, fbot, ftop, fmax(.008, bloom_size * .08), .5, 5, twig);
                qlcg_pa_flower_at(b, def, fpos, bloom_size, &detail);
            }
            if (slot < fruits) {
                qlcg_lp_socket(b, tip, LP_SOCKET_FRUIT);
                if (def->state == PD_STATE_FRUITING) draw_fruit(b, def, tip, fruit_size, &detail);
            }
            if (j == sites - 1 && i % 2 == 0 && snow_canopy)
                qlcg_lp_socket(b, tip, LP_SOCKET_SNOW_CANOPY);
        }
    }
    if (qlcg_pa_has_snow_target(def, "ground"))
        qlcg_lp_socket(b, root, LP_SOCKET_SNOW_GROUND);
}

void qlcg_pa_shu_seedling_broadleaf(LpBuilder *b, const PdDef *def, const ShuShape *shape) {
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

    double stem_r = fmax(0.012, height * 0.05);
    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.rand = rand; o0.jitter = 0.1; o0.cap = 1;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.5, stem_r * 1.3, stem_r * 1.3, 1.0, 4, stem, &o0);
    double p1[3] = { 0, trunk * 0.45, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.rand = rand; o1.jitter = 0.12; o1.cap = 1; o1.rot_y = 0.78;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.56, stem_r, stem_r, 1.0, 4, stem, &o1);

    for (int i = 0; i < 2; i++) {
        double a = (double)i * PI + qlcg_lp_rng_next(rand) * 0.5;
        double pos[3] = { cos(a) * stem_r * 0.25, trunk * (0.44 + (double)i * 0.05), sin(a) * stem_r * 0.25 };

        double plen = leaf_r * (0.95 + qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.06 + qlcg_lp_rng_next(rand) * 0.2; o.cup = 0.35; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, plen, leaf_r * 0.75, i ? fol : fol_dark, &o);
    }
    for (int i = 0; i < 4; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017 + qlcg_lp_rng_next(rand) * 0.4;
        double len = leaf_r * (0.7 + qlcg_lp_rng_next(rand) * 0.4);
        double pos[3] = { cos(a) * stem_r * 0.25, trunk * (0.62 + (double)i * 0.08), sin(a) * stem_r * 0.25 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.12 + qlcg_lp_rng_next(rand) * 0.3; o.cup = 0.4; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, len, len * 0.52, (i % 2) ? fol : fol_dark, &o);
    }
    double dc[3] = { 0, trunk + leaf_r * 0.3, 0 };
    LpOpts od = qlcg_lp_opts();
    od.jitter = 0.22; od.rand = rand;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), dc, leaf_r * 0.5, leaf_r * 0.62, leaf_r * 0.5, 5, fol_dark, &od);

    int bud_blobs = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 2.0));
    if (bud_blobs > 2) bud_blobs = 2;
    int buds = 2 + (bud_blobs > 0 ? bud_blobs : 0);
    for (int i = 0; i < buds; i++) {
        double a = (double)i * GOLDEN + qlcg_lp_rng_next(rand);
        double len = leaf_r * (0.55 + qlcg_lp_rng_next(rand) * 0.35);
        double pos[3] = { 0, trunk + leaf_r * (0.34 + qlcg_lp_rng_next(rand) * 0.16), 0 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.45 + qlcg_lp_rng_next(rand) * 0.3; o.cup = 0.42; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, len, len * 0.55, (i % 2) ? fol : fol_dark, &o);
    }
    if (qlcg_pa_has_snow_target(def, "canopy")) {
        double sc[3] = { 0, trunk + leaf_r * 0.5, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }
}

static void withered_low_tree(LpBuilder *b, const PdDef *def, double height, int sides,
                              double jitter, LpRgb wood, LpRgb stem, LpRgb dry_leaf,
                              LpRng *rand) {
    double spread = qlcg_pa_pnum(def, "spread", fmax(0.18, height * 0.45));
    double ridge_h = fmin(0.14, fmax(0.025, height * 0.25));
    double ridge_r = fmax(0.06, spread * 0.5);
    double dc[3] = { 0, 0, 0 };
    LpOpts od = qlcg_lp_opts();
    od.floor_on = 0; od.jitter = jitter * 0.3; od.rand = rand;
    qlcg_pa_woody_root(b, dc, ridge_r, ridge_h * 0.6, (sides > 4 ? sides : 4), wood, &od);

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
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.04 + qlcg_lp_rng_next(rand) * 0.12; o.cup = 0.25; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, stub_len, stub_w, col, &o);
    }
}

void qlcg_pa_shu_withered_broadleaf(LpBuilder *b, const PdDef *def, const ShuShape *shape) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 4.0);
    height *= shape->height;
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(def, "withered", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 8.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.2);

    if (height < 1.3) {
        withered_low_tree(b, def, height, sides, jitter, wood, stem, dry_leaf, rand);
        return;
    }

    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.42) * 0.42;
    if (trunk > height * 0.52) trunk = height * 0.52;
    double trunk_r = fmax(0.06, qlcg_pa_pnum(def, "trunkRadius", height * 0.04));
    if (trunk_r > height * 0.1) trunk_r = height * 0.1;
    int limbs = qlcg_pa_js_round(qlcg_pa_pnum(def, "limbCount", 4.0));
    if (limbs < 2) limbs = 2;
    if (limbs > 5) limbs = 5;
    double lean = qlcg_pa_pnum(def, "lean", 0.06);
    double off = lean * trunk * 0.2;
    if (fabs(off) > trunk_r * 0.35) off = (off < 0.0 ? -1.0 : 1.0) * trunk_r * 0.35;

    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = jitter * 0.5; o0.rand = rand; o0.cap = 1;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.3, trunk_r * 1.4, trunk_r * 1.4, 1.0, sides, wood, &o0);
    double p1[3] = { off, trunk * 0.22, 0 };
    LpOpts o1 = qlcg_lp_opts();
    o1.jitter = jitter; o1.rand = rand; o1.cap = 1; o1.rot_y = 0.55;
    qlcg_pa_woody_upright(b, p1, 0, trunk * 0.62, trunk_r * 1.05, trunk_r * 1.05, 1.0, sides, stem, &o1);

    double anchors[10][3];
    double angles[10];
    int n_anc = 0;
    for (int i = 0; i < limbs; i++) {
        double a = ((double)i / (double)limbs) * TAU + qlcg_lp_rng_next(rand) * 0.8;
        double up = 0.28 + qlcg_lp_rng_next(rand) * 0.75;
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double y = trunk * (0.3 + qlcg_lp_rng_next(rand) * 0.5);
        double len = height * (0.2 + qlcg_lp_rng_next(rand) * 0.2);
        if (len > height * 0.35) len = height * 0.35;
        double start[3] = { off, y, 0 };
        double rad = trunk_r * (0.34 + qlcg_lp_rng_next(rand) * 0.24);
        LpOpts ol = qlcg_lp_opts();
        ol.sides = 3; ol.tip_ratio = 0.42; ol.cap = 1;
        qlcg_pa_woody_stem(b, start, dir, len, rad, stem, &ol);
        if (n_anc < 10) {
            anchors[n_anc][0] = start[0] + dir[0] * len * 0.65;
            anchors[n_anc][1] = start[1] + dir[1] * len * 0.65;
            anchors[n_anc][2] = start[2] + dir[2] * len * 0.65;
            angles[n_anc++] = a;
        }
        if (qlcg_lp_rng_next(rand) < 0.65) {
            double a2 = a + (qlcg_lp_rng_next(rand) - 0.5) * 1.4;
            double up2 = up * (0.6 + qlcg_lp_rng_next(rand) * 0.7);
            double dir2[3] = { cos(a2) * cos(up2), sin(up2), sin(a2) * cos(up2) };
            double len2 = len * (0.35 + qlcg_lp_rng_next(rand) * 0.3);
            double fk[3] = { start[0] + dir[0] * len * 0.85,
                             start[1] + dir[1] * len * 0.85,
                             start[2] + dir[2] * len * 0.85 };
            qlcg_pa_woody_stem(b, fk, dir2, len2, trunk_r * 0.22, wood, &ol);
            if (n_anc < 10) {
                anchors[n_anc][0] = fk[0] + dir2[0] * len2 * 0.6;
                anchors[n_anc][1] = fk[1] + dir2[1] * len2 * 0.6;
                anchors[n_anc][2] = fk[2] + dir2[2] * len2 * 0.6;
                angles[n_anc++] = a2;
            }
        }
    }

    int clumps = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 3.0) * 0.5);
    if (clumps < 2) clumps = 2;
    if (clumps > 5) clumps = 5;
    for (int i = 0; i < clumps; i++) {
        double len = fmin(height * 0.085 * (0.8 + qlcg_lp_rng_next(rand) * 0.5), 0.5);
        double bearing = angles[i % n_anc] + (qlcg_lp_rng_next(rand) - 0.5) * 0.8;
        LpRgb col = qlcg_pa_deepen(dry_leaf, qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.25 + qlcg_lp_rng_next(rand) * 0.4; o.cup = 0.5; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, anchors[i % n_anc], bearing, len, len * 0.5, col, &o);
    }
}

void qlcg_pa_shu_withered_tropical(LpBuilder *b, const PdDef *def, const ShuShape *shape) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    double height = qlcg_pa_pnum(def, "height", 4.0);
    height *= shape->height;
    LpRgb wood = qlcg_pa_tone(def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(def, "withered", 1.0);
    LpRgb dry_leaf = qlcg_pa_tone(def, "witheredStem", 1.0);
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 8.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.2);

    if (height < 1.3) {
        withered_low_tree(b, def, height, sides, jitter, wood, stem, dry_leaf, rand);
        return;
    }

    double trunk = qlcg_pa_pnum(def, "trunk", height * 0.42) * 0.42;
    if (trunk > height * 0.52) trunk = height * 0.52;
    double trunk_r = fmax(0.06, qlcg_pa_pnum(def, "trunkRadius", height * 0.04));
    if (trunk_r > height * 0.1) trunk_r = height * 0.1;
    int limbs = qlcg_pa_js_round(qlcg_pa_pnum(def, "limbCount", 4.0));
    if (limbs < 2) limbs = 2;
    if (limbs > 5) limbs = 5;
    double lean = qlcg_pa_pnum(def, "lean", 0.06);

    double p0[3] = { 0, 0, 0 };
    LpOpts o0 = qlcg_lp_opts();
    o0.jitter = jitter * 0.4; o0.rand = rand; o0.cap = 1.0;
    qlcg_pa_woody_upright(b, p0, 0, trunk * 0.3, trunk_r * 1.4, trunk_r * 1.4, 1.0, sides, wood, &o0);
    double p1_end[3] = { lean * trunk * 0.2, trunk * 0.84, 0 };
    double p1_start[3] = { 0, trunk * 0.24, 0 };
    double p1_d[3] = { p1_end[0] - p1_start[0], p1_end[1] - p1_start[1], 0.0 };
    double p1_len = sqrt(p1_d[0] * p1_d[0] + p1_d[1] * p1_d[1]);
    double p1_dir[3] = { (p1_len > 1e-6) ? p1_d[0] / p1_len : 0.0,
                         (p1_len > 1e-6) ? p1_d[1] / p1_len : 1.0, 0.0 };
    if (p1_len < 1e-6) p1_len = 1e-6;
    LpOpts o1 = qlcg_lp_opts();
    o1.sides = sides; o1.tip_ratio = 0.82; o1.cap = 1.0;
    qlcg_pa_woody_stem(b, p1_start, p1_dir, p1_len, trunk_r * 1.05, stem, &o1);

    double attach[5][3];
    for (int i = 0; i < limbs; i++) {
        double a = ((double)i / (double)limbs) * TAU + qlcg_lp_rng_next(rand) * 0.8;
        double up = 0.28 + qlcg_lp_rng_next(rand) * 0.75;
        double dir[3] = { cos(a) * cos(up), sin(up), sin(a) * cos(up) };
        double y = trunk * (0.32 + qlcg_lp_rng_next(rand) * 0.48);
        double frac_y = (trunk > 1e-6) ? (y - trunk * 0.24) / (trunk * 0.60) : 0.0;
        double len = height * (0.2 + qlcg_lp_rng_next(rand) * 0.2);
        if (len > height * 0.35) len = height * 0.35;
        double start[3] = { lean * trunk * 0.2 * frac_y, y, 0 };
        double rad = trunk_r * (0.34 + qlcg_lp_rng_next(rand) * 0.24);
        double tip[3];
        qlcg_pa_limb_to(b, start, dir, len, rad, stem, tip);
        for (int k = 0; k < 3; k++) attach[i][k] = start[k] + (tip[k] - start[k]) * 0.85;
        if (qlcg_lp_rng_next(rand) < 0.65) {
            double mid_back[3];
            for (int k = 0; k < 3; k++) mid_back[k] = start[k] + (tip[k] - start[k]) * 0.86;
            double a2 = a + (qlcg_lp_rng_next(rand) - 0.5) * 1.4;
            double up2 = up * (0.6 + qlcg_lp_rng_next(rand) * 0.7);
            double dir2[3] = { cos(a2) * cos(up2), sin(up2), sin(a2) * cos(up2) };
            double len2 = len * (0.38 + qlcg_lp_rng_next(rand) * 0.3);
            double tip2[3];
            qlcg_pa_limb_to(b, mid_back, dir2, len2, rad * 0.62, wood, tip2);
            for (int k = 0; k < 3; k++) attach[i][k] = mid_back[k] + (tip2[k] - mid_back[k]) * 0.78;
        }
    }

    int clumps = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 3.0) * 0.5);
    if (clumps < 2) clumps = 2;
    if (clumps > 5) clumps = 5;
    for (int i = 0; i < clumps; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017;
        double len = fmin(height * 0.085 * (0.8 + qlcg_lp_rng_next(rand) * 0.5), 0.5);
        const double *ap = attach[i % limbs];
        double pos[3] = { ap[0], ap[1], ap[2] };
        double bearing = a + (qlcg_lp_rng_next(rand) - 0.5) * 0.8;
        LpRgb col = qlcg_pa_deepen(dry_leaf, qlcg_lp_rng_next(rand) * 0.3);
        LpOpts o = qlcg_lp_opts();
        o.pitch = -0.25 + (double)i * 0.11 + qlcg_lp_rng_next(rand) * 0.16; o.cup = 0.5; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, bearing, len, len * 0.5, col, &o);
    }
}

void qlcg_pa_shu_seedling_tropical(LpBuilder *b, const PdDef *def, const ShuShape *shape) {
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
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, plen, leaf_r * 0.75, i ? fol : fol_dark, &o);
    }
    for (int i = 0; i < 4; i++) {
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0017 + qlcg_lp_rng_next(rand) * 0.4;
        double len = leaf_r * (0.7 + qlcg_lp_rng_next(rand) * 0.4);
        double pos[3] = { cos(a) * stem_r * 0.45, trunk * (0.66 + (double)i * 0.06), sin(a) * stem_r * 0.45 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.14 + (double)(i % 2) * 0.09 + qlcg_lp_rng_next(rand) * 0.22; o.cup = 0.4; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, len, len * 0.52, (i % 2) ? fol : fol_dark, &o);
    }
    double dc[3] = { 0, trunk + leaf_r * 0.22, 0 };
    LpOpts od = qlcg_lp_opts();
    od.jitter = 0.22; od.rand = rand;
    qlcg_pa_woody_crown(b, CROWN_TREE, qlcg_pa_shape_variant(def), dc, leaf_r * 0.5, leaf_r * 0.62, leaf_r * 0.5, 5, fol_dark, &od);

    int bud_blobs = qlcg_pa_js_round(qlcg_pa_pnum(def, "blobs", 2.0));
    if (bud_blobs > 2) bud_blobs = 2;
    int buds = 2 + (bud_blobs > 0 ? bud_blobs : 0);
    for (int i = 0; i < buds; i++) {
        double a = (double)i * GOLDEN + qlcg_lp_rng_next(rand);
        double len = leaf_r * (0.55 + qlcg_lp_rng_next(rand) * 0.35);
        double pos[3] = { 0, dc[1] + leaf_r * (0.14 + (double)i * 0.04), 0 };
        LpOpts o = qlcg_lp_opts();
        o.pitch = 0.45 + qlcg_lp_rng_next(rand) * 0.3; o.cup = 0.42; o.rand = rand;
        qlcg_pa_woody_leaf(b, LEAF_OVATE, pos, a, len, len * 0.55, (i % 2) ? fol : fol_dark, &o);
    }
    if (qlcg_pa_has_snow_target(def, "canopy")) {
        double sc[3] = { 0, trunk + leaf_r * 0.5, 0 };
        qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
    }
}

static double part_option(double value, double fallback) {
    return isnan(value) ? fallback : value;
}

static void part_advance(const LpOpts *opts, double sides, int rings) {
    if (!opts || !(opts->jitter > 0) || !opts->rand) return;
    int count = qlcg_pa_js_round(fmax(3, sides)) * rings;
    for (int i = 0; i < count; i++) qlcg_lp_rng_next(opts->rand);
}

void qlcg_pa_woody_leaf(LpBuilder *b, PlantLeafShape shape, const double at[3],
                       double bearing, double length, double width, LpRgb color, const LpOpts *opts) {
    double pitch = opts ? part_option(opts->pitch, .3) : .3;
    double cup = opts ? part_option(opts->cup, .3) : .3;
    if (opts && opts->jitter > 0) {
        length *= 1 + (2 * qlcg_lp_rand_or_half(opts->rand) - 1) * opts->jitter;
        width *= 1 + (2 * qlcg_lp_rand_or_half(opts->rand) - 1) * opts->jitter;
    }
    double lift = length * sin(pitch);
    double droop = width * cup * 2;
    int mat = opts && opts->mat >= 0 ? opts->mat : LP_MAT_SOLID;
    qlcg_part_leaf(b, shape, 0, at, bearing, length, width, lift + droop, droop, color, mat);
}

void qlcg_pa_woody_crown(LpBuilder *b, PlantCrownKind kind, unsigned variant, const double center[3],
                        double rx, double height, double rz, double sides, LpRgb color, const LpOpts *opts) {
    double squash = opts ? part_option(opts->squash, 1.0) : 1.0;
    if (opts && opts->floor_on == 0) squash = 0;
    double bearing = opts ? part_option(opts->rot_y, 0) : 0;
    int rings = opts ? qlcg_pa_js_round(fmax(0, part_option(opts->rings, 0))) : 0;
    part_advance(opts, sides, rings + 1);
    double base[3] = {center[0], center[1] - height * squash, center[2]};
    qlcg_part_crown(b, kind, variant, base, rx, height * (1 + squash), rz, bearing, color);
}

void qlcg_pa_woody_fruit(LpBuilder *b, PlantFruitKind kind, const double at[3], const double radius[3],
                        double sides, LpRgb color, const LpOpts *opts) {
    double bearing = opts ? part_option(opts->rot_y, 0) : 0;
    int rings = opts ? qlcg_pa_js_round(fmax(1, part_option(opts->rings, 1))) : 1;
    int mat = opts && opts->mat >= 0 ? opts->mat : LP_MAT_SOLID;
    unsigned variant = (unsigned)qlcg_pa_js_round(fmax(0, sides - 3));
    LpRng sample;
    if (opts && opts->rand && opts->jitter > 0) {
        sample = *opts->rand;
        bearing += qlcg_lp_rng_next(&sample) * TAU;
        variant += (unsigned)(qlcg_lp_rng_next(&sample) * 4);
    }
    part_advance(opts, sides, rings);
    qlcg_part_fruit(b, kind, variant, at, radius[0], radius[1], radius[2], bearing, color, mat);
}

void qlcg_pa_woody_root(LpBuilder *b, const double at[3], double radius, double height,
                       double sides, LpRgb color, const LpOpts *opts) {
    int rings = opts ? qlcg_pa_js_round(fmax(0, part_option(opts->rings, 0))) : 0;
    part_advance(opts, sides, rings + 1);
    qlcg_part_root(b, ROOT_BASE, (unsigned)qlcg_pa_js_round(fmax(0, sides - 4)), at, radius, height, 0, color);
}

void qlcg_pa_woody_stem(LpBuilder *b, const double at[3], const double dir[3], double length,
                        double radius, LpRgb color, const LpOpts *opts) {
    double d = js_hypot3(dir[0], dir[1], dir[2]);
    if (d <= 0 || length <= 0) return;
    double to[3];
    for (int i = 0; i < 3; i++) to[i] = at[i] + dir[i] * length;
    double taper = opts ? part_option(opts->tip_ratio, .35) : .35;
    double sides = opts ? part_option(opts->sides, 3) : 3;
    double angle = atan2(dir[2], dir[0]);
    int mat = opts && opts->mat >= 0 ? opts->mat : LP_MAT_SOLID;
    PlantStemKind kind = sides >= 5 ? STEM_TRUNK : STEM_HERB;
    unsigned variant = sides >= 5 ? (unsigned)(2 * (qlcg_pa_js_round(sides) - 5) + (taper > .5))
                                 : sides >= 4 ? 1u : 0u;
    qlcg_part_stem_mat(b, kind, variant, at, to, radius, taper, angle, color, mat);
}

void qlcg_pa_woody_upright(LpBuilder *b, const double at[3], double bottom, double top,
                           double rx, double rz, double taper, double sides, LpRgb color,
                           const LpOpts *opts) {
    double turn = opts ? part_option(opts->rot_y, 0) : 0;
    double radius = sqrt(rx * rz);
    if (opts && opts->jitter > 0) {
        LpRng copy;
        LpRng *sample = NULL;
        if (opts->rand) {
            copy = *opts->rand;
            sample = &copy;
        }
        radius *= 1 + .35 * (2 * qlcg_lp_rand_or_half(sample) - 1) * opts->jitter;
    }
    part_advance(opts, sides, 1);
    double from[3] = {at[0], at[1] + bottom, at[2]};
    double to[3] = {at[0], at[1] + top, at[2]};
    taper = part_option(taper, 0);
    qlcg_part_stem_section(b, from, to, radius, taper, qlcg_pa_js_round(fmin(12, fmax(sides, 3))),
                           PI * .5 - turn, color, NULL);
}

void qlcg_pa_woody_pine_tier(LpBuilder *b, const double at[3], double radius, double height,
                            double sides, LpRgb color, const LpOpts *opts) {
    double taper = opts ? part_option(opts->radius_ratio, 0) : .47;
    double turn = opts ? part_option(opts->rot_y, 0) : 0;
    unsigned variant = taper <= 0 ? PINE_SPIRE : taper < .28 ? PINE_NARROW_TIER :
                       taper < .42 ? PINE_MEDIUM_TIER : PINE_BROAD_TIER;
    part_advance(opts, sides, 1);
    qlcg_part_crown(b, CROWN_PINE, variant, at, radius, height, radius, turn, color);
}

/* 简模优先保留短路径原生花果实例 */
static double woody_distance_sq(const double a[3], const double b[3]) {
    double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x*x + y*y + z*z;
}

static void woody_copy_face(LpBuilder *b, const LpFace *face, LpPlantOrgan organ) {
    int first = b->count;
    LpRgb color = qlcg_lp_wind_color(qlcg_lp_rgb(face->col[0], face->col[1], face->col[2]), face->wind);
    qlcg_lp_push(b, face->pos, face->n, color, face->mat);
    if (b->count == first) return;
    memcpy(b->faces[first].col, face->col, sizeof face->col);
    b->faces[first].plant_organ = organ;
    b->faces[first].plant_instance = face->plant_instance;
}

void qlcg_pa_shu_reproductive_simple(LpBuilder *b, const PdDef *def) {
    int flowering = def->state == PD_STATE_FLOWERING;
    int material = flowering ? LP_MAT_BLOOM : LP_MAT_FRUIT;
    unsigned selected = 0, group = 0;
    enum { REPRODUCTIVE_LIMIT = 53 };
    int *instance_cost = calloc((size_t)b->plant_instance_count + 1, sizeof *instance_cost);
    if (!instance_cost) return;
    for (int i = 0; i < b->count; i++) {
        const LpFace *face = &b->faces[i];
        if (face->mat == material && face->plant_instance &&
            face->plant_organ != LP_ORGAN_STEM && face->plant_organ != LP_ORGAN_ROOT)
            instance_cost[face->plant_instance] += face->n - 2;
    }
    double best = -1;
    double height = 0, reach = 0;
    for (int i = 0; i < b->count; i++) {
        const LpFace *face = &b->faces[i];
        for (int j = 0; j < face->n; j++) {
            const double *p = face->pos + j * 3;
            height = fmax(height, p[1]);
            reach = fmax(reach, js_hypot2(p[0], p[2]));
        }
        if (face->mat != material || !face->plant_instance ||
            instance_cost[face->plant_instance] > REPRODUCTIVE_LIMIT) continue;
        if (face->plant_organ == LP_ORGAN_STEM || face->plant_organ == LP_ORGAN_ROOT) continue;
        const LpPlantInstance *part = &b->plant_instances[face->plant_instance - 1];
        if (!part->port_count) continue;
        double score = part->radius;
        if (flowering && face->plant_organ == LP_ORGAN_PETAL) score += height * .30;
        if (flowering && part->flower) score += height * .15;
        if (score > best) {
            best = score;
            selected = face->plant_instance;
            group = flowering ? part->flower : 0;
        }
    }
    if (!selected) {
        free(instance_cost);
        return;
    }

    LpBuilder source = *b;
    LpPlantInstance target = source.plant_instances[selected - 1];
    double anchor[3];
    memcpy(anchor, target.ports[0], sizeof anchor);
    qlcg_lp_init(b);
    b->plant_instances = source.plant_instances;
    b->plant_instance_count = source.plant_instance_count;
    b->plant_instance_capacity = source.plant_instance_capacity;
    const LpPlantInstance *parts = source.plant_instances;

    int main_cost = 0, petal_count = 0, petal_cost = 0;
    unsigned previous_petal = 0;
    for (int i = 0; i < source.count; i++) {
        const LpFace *face = &source.faces[i];
        unsigned instance = face->plant_instance;
        if (face->mat != material || !instance) continue;
        int in_group = group && parts[instance - 1].flower == group;
        if (!in_group && instance != selected) continue;
        if (in_group && face->plant_organ == LP_ORGAN_PETAL) {
            if (instance != previous_petal) petal_count++;
            previous_petal = instance;
            petal_cost += face->n - 2;
        } else {
            main_cost += face->n - 2;
        }
    }

    /* 花瓣超限时按原始方位序抽稀 */
    int keep_petals = petal_count;
    if (petal_cost + main_cost > 45 && petal_count > 3) {
        double average = (double)petal_cost / petal_count;
        keep_petals = (int)qlcg_pa_clampd(floor((45 - main_cost) / average), 3, petal_count);
    }
    int cost = 0, petal = -1;
    previous_petal = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < source.count; i++) {
            const LpFace *face = &source.faces[i];
            unsigned instance = face->plant_instance;
            if (face->mat != material || !instance) continue;
            if (face->plant_organ == LP_ORGAN_STEM || face->plant_organ == LP_ORGAN_ROOT) continue;
            const LpPlantInstance *part = &parts[instance - 1];
            int in_group = group && part->flower == group;
            int same_fruit = !flowering && part->port_count &&
                             woody_distance_sq(part->ports[0], anchor) < target.radius * target.radius * .25;
            if (instance != selected && !in_group && !same_fruit) continue;
            int is_petal = flowering && face->plant_organ == LP_ORGAN_PETAL;
            int secondary = flowering ? is_petal : instance != selected;
            if (secondary != pass) continue;
            if (in_group && is_petal) {
                if (instance != previous_petal) petal++;
                previous_petal = instance;
                if (petal != 0 && petal * keep_petals / petal_count ==
                                  (petal - 1) * keep_petals / petal_count) continue;
            }
            /* 负耗费保留整实例，零则丢弃 */
            if (instance_cost[instance] > 0) {
                if (cost + instance_cost[instance] <= REPRODUCTIVE_LIMIT) {
                    cost += instance_cost[instance];
                    instance_cost[instance] = -instance_cost[instance];
                } else {
                    instance_cost[instance] = 0;
                }
            }
            if (!instance_cost[instance]) continue;
            LpPlantOrgan organ = !flowering ? LP_ORGAN_FRUIT : is_petal ? LP_ORGAN_PETAL : LP_ORGAN_CENTER;
            woody_copy_face(b, face, organ);
        }
    }
    if (!flowering) {
        int nearest = -1;
        double distance = INFINITY;
        for (int i = 0; i < source.socket_count; i++) {
            if (source.sockets[i].kind != LP_SOCKET_FRUIT) continue;
            double d = woody_distance_sq(source.sockets[i].translation, anchor);
            if (d < distance) {
                distance = d;
                nearest = i;
            }
        }
        double radius = fmax(.05, target.radius * 2);
        qlcg_lp_socket(b, nearest >= 0 && distance <= radius * radius ? source.sockets[nearest].translation : anchor,
                       LP_SOCKET_FRUIT);
    }
    free(instance_cost);
    source.plant_instances = NULL;
    qlcg_lp_free(&source);

    const char *habit = def->base_archetype ? def->base_archetype : "";
    int palm = !strcmp(habit, "palm"), conifer = !strcmp(habit, "conifer");
    LpRgb bark = qlcg_pa_tone(def, "bark", 1);
    LpRgb leaf = qlcg_pa_tone(def, palm ? "palmFrond" : "foliage", 1);
    double radius = qlcg_pa_clampd(qlcg_pa_pnum(def, "trunkRadius", height * .035), .015, height * .16);
    const double root[3] = {0, -qlcg_pa_shu_trunk_depth(radius), 0};
    double main_y = fmax(anchor[1] * .81, height * (palm ? .83 : .66));
    const double stem[3] = {0, main_y, 0};
    double bearing = atan2(anchor[2], anchor[0]);
    const double join[3] = {0, fmin(main_y, anchor[1] * .79), 0};
    qlcg_part_stem_section(b, root, stem, radius, .48, 4, bearing, bark, NULL);
    qlcg_part_stem_section(b, join, anchor, radius * .41, .26, 3, bearing, bark, NULL);
    int triangles = 0;
    for (int i = 0; i < b->count; i++) triangles += b->faces[i].n - 2;
    double width = fmax(reach * .43, height * .07);
    int crown_triangles = palm ? 18 : conifer ? 10 : 20;
    if (triangles + crown_triangles <= 80) {
        if (palm) {
            qlcg_part_blade(b, stem, bearing + 2.3, width * 1.9, width * .38,
                            height * .16, height * .22, leaf, leaf, LP_MAT_SOLID);
        } else {
            double radius_y = fmax(height * .07, height - main_y);
            if (conifer && triangles + 26 <= 80) {
                const double tier_top[3] = {stem[0], stem[1] + radius_y * .41, stem[2]};
                qlcg_part_crown(b, CROWN_PINE, PINE_NARROW_TIER, stem, width,
                                radius_y * .41, width * .89, bearing, leaf);
                qlcg_part_crown(b, CROWN_PINE, PINE_SPIRE, tier_top, width * .64,
                                radius_y * .59, width * .57, bearing + .24, leaf);
            } else {
                qlcg_part_crown(b, conifer ? CROWN_PINE : CROWN_TREE, conifer ? PINE_SPIRE : 0,
                                stem, width, radius_y, width * .89, bearing, leaf);
            }
        }
    } else if (triangles <= 74) {
        qlcg_part_leaf(b, conifer ? LEAF_NEEDLE : LEAF_LANCE, 0, stem,
                       bearing + 2.3, width, width * .42, height * .15, 0, leaf, LP_MAT_SOLID);
    }
}
