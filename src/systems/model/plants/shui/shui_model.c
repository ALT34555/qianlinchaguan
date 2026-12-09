#include "shui_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>
#include <string.h>

/* 水生配色 */
typedef struct {
    LpRgb leaf, dark, stem, dry, bloom, fruit, rib, vein;
} ShuiTone;

/* 单株构建上下文 */
typedef struct {
    const PdDef *def;
    const ShuiProfile *p;
    const ShuiSeason *s;
    const ShuiTone *t;
    LpRng *rng;
    double h, sp;
    int season;
} ShuiCtx;

/* 无中脉标记 */
static const LpRgb NO_RIB = { -1.0, 0.0, 0.0, 0 };

/* 寒温带冬季结冰 */
static int frozen_climate(const PdDef *def) {
    const char *c = def->climate ? def->climate : "temperate";
    return !strcmp(c, "cold") || !strcmp(c, "temperate");
}

/* 枯色：向草黄过渡 */
static LpRgb dry_of(LpRgb c, double amount) {
    LpRgb straw = qlcg_lp_rgb(163.0, 133.0, 72.0);
    double t = qlcg_pa_clampd(amount, 0.0, 1.0) * 0.80;
    return qlcg_lp_deepen(qlcg_lp_mix(c, straw, t), 0.18 * amount);
}

/* 由耐寒耐热推四季结构 */
ShuiSeason qlcg_pa_shui_season(const PdDef *def, int season, const ShuiProfile *p) {
    int cold_level = qlcg_pa_tolerance(def, "naihan", p->cold);
    int heat_level = qlcg_pa_tolerance(def, "naire", p->heat);
    double chill = (4.0 - qlcg_pa_clampd((double)cold_level, 0.0, 4.0)) / 4.0;
    double warmth = (4.0 - qlcg_pa_clampd((double)heat_level, 0.0, 4.0)) / 4.0;
    double win = 1.0 - chill;
    double sum = 1.0 - warmth;
    double keep = qlcg_pa_clampd(p->winter_leaf, 0.02, 0.95);
    ShuiSeason s;
    memset(&s, 0, sizeof(s));
    s.height = 1.0;
    s.blade = 1.0;
    s.density = 1.0;
    if (season == PD_SEASON_SPRING) {
        s.height = 0.74 + 0.16 * chill + 0.05 * keep;
        s.blade = 0.62 + 0.20 * chill;
        s.density = 0.55 + 0.20 * chill + 0.10 * keep;
        s.droop = 0.08;
        s.dry = 0.03;
        s.sprout = 2 + qlcg_pa_js_round(3.0 * chill);
    } else if (season == PD_SEASON_SUMMER) {
        s.height = 1.00 - 0.10 * sum;
        s.blade = 1.00 - 0.12 * sum;
        s.density = 1.00 - 0.30 * sum;
        s.droop = 0.18 + 0.35 * sum;
        s.dry = 0.05 + 0.50 * sum;
        s.stress = sum;
    } else if (season == PD_SEASON_AUTUMN) {
        s.height = 0.92 - 0.06 * win;
        s.blade = 0.86 - 0.08 * win;
        s.density = 0.84 - 0.18 * win;
        s.droop = 0.22 + 0.16 * win;
        s.dry = 0.35 + 0.35 * win;
        s.stress = 0.35 + 0.25 * win;
    } else if (season == PD_SEASON_WINTER) {
        double keep_w = keep * (1.0 - 0.35 * win);
        s.height = 0.80 - 0.38 * win;
        s.blade = 0.76 - 0.40 * win;
        s.density = keep_w * 0.80;
        s.droop = 0.35 + 0.30 * win;
        s.dry = 0.18 + 0.74 * win;
        s.stress = win;
        s.standing = keep_w >= 0.10;
        s.dormant = keep_w < 0.10;
        s.frozen = frozen_climate(def);
    }
    s.bloom = p->bloom_form != SHUI_HEAD_NONE && season == p->bloom_season;
    s.seed_head = p->seed_form != SHUI_HEAD_NONE && season == PD_SEASON_AUTUMN;
    if (def->state == PD_STATE_FLOWERING) {
        s.bloom = p->bloom_form != SHUI_HEAD_NONE;
        s.seed_head = 0;
        s.dormant = 0;
    }
    if (def->state == PD_STATE_FRUITING) {
        s.bloom = 0;
        s.seed_head = p->seed_form != SHUI_HEAD_NONE;
        s.fruit = 1;
        s.dormant = 0;
    }
    if (def->state == PD_STATE_SUBADULT) {
        s.bloom = 0;
        s.seed_head = 0;
    }
    return s;
}

/* 色板键是否存在 */
static int has_tone(const PdDef *def, const char *key) {
    return key && pd_str(&def->palette, key, NULL) != NULL;
}

/* 统一配色 */
static void tones_of(const PdDef *def, const ShuiSeason *s, ShuiTone *t) {
    t->leaf = qlcg_pa_tone(def, "foliage", 1.0);
    t->dark = has_tone(def, "foliageDark") ? qlcg_pa_tone(def, "foliageDark", 1.0)
                                           : qlcg_pa_tone(def, "foliageDeep", 1.0);
    if (has_tone(def, "barkLight")) {
        t->stem = qlcg_pa_tone(def, "barkLight", 1.0);
    } else if (has_tone(def, "reedCulm")) {
        t->stem = qlcg_pa_tone(def, "reedCulm", 1.0);
    } else if (has_tone(def, "waterweed")) {
        t->stem = qlcg_lp_mix(t->leaf, qlcg_pa_tone(def, "waterweed", 1.0), 0.5);
        t->stem.wind = LP_WIND_BARK;
    } else {
        t->stem = qlcg_lp_mix(t->leaf, dry_of(t->leaf, 0.40), 0.45);
        t->stem.wind = LP_WIND_BARK;
    }
    t->dry = dry_of(t->leaf, 0.35 + 0.55 * s->dry);
    t->bloom = qlcg_pa_tone(def, "bloom", 1.0);
    t->fruit = qlcg_pa_tone(def, "fruit", 1.0);
    t->rib = qlcg_lp_lighten(t->leaf, 0.14);
    t->vein = qlcg_lp_lighten(t->leaf, 0.24);
}

/* 两点间茎段 */
static void segment(LpBuilder *b, const double a[3], const double z[3],
                    double radius, double taper, int sides, LpRgb col, int mat) {
    qlcg_part_stem_mat(b, STEM_HERB, sides == 3 ? 0 : 1, a, z, radius, taper, 0.0, col, mat);
}

/* 带旋向和盖面茎段 */
static void seg_rot(LpBuilder *b, const double a[3], const double z[3],
                    double radius, double taper, int sides, double rot,
                    LpRgb col, int mat) {
    qlcg_part_stem_mat(b, STEM_HERB, sides == 3 ? 0 : 1, a, z, radius, taper, rot, col, mat);
}

/* 带花萼锚定花冠 */
static void shui_flower_at(LpBuilder *b, const PdDef *def, const double at[3],
                           double r, LpRng *rng) {
    double c0[3] = { at[0], at[1] - fmax(r * 0.08, 0.004), at[2] };
    double c1[3] = { at[0], at[1] + fmax(r * 0.36, 0.006), at[2] };
    seg_rot(b, c0, c1, fmax(r * 0.16, 0.005), 0.70, 5, 0.0,
            qlcg_pa_tone(def, "foliage", 1.0), LP_MAT_SOLID);
    qlcg_pa_flower_at(b, def, at, r, rng);
}

/* 干叶散列挑选 */
static int pick_dry(int index, int stride, double amount) {
    double u = fmod((double)index * 0.6180339887 + (double)stride * 0.19 + 0.27, 1.0);
    return u < amount;
}

/* 叶色：干叶与常叶 */
static LpRgb leaf_col(const ShuiCtx *c, int index, int stride) {
    if (pick_dry(index, stride, c->s->dry)) return c->t->dry;
    return (index % 2) ? c->t->leaf : c->t->dark;
}

/* 籽粒 */
static void grain(LpBuilder *b, const double at[3], double size, LpRgb col, int mat) {
    qlcg_part_fruit(b, FRUIT_GRAIN, 0, at, size, size * 0.75, size, 0.0, col, mat);
}

/* 小穗 */
static void spikelet(LpBuilder *b, const double at[3], double bearing, double len,
                     LpRgb col, int mat) {
    for (int i = 0; i < 2; i++) {
        double length = len * (1.0 - .20 * (double)i);
        qlcg_part_leaf(b, LEAF_LANCE, 0, at, bearing, length, len * .18,
                       sin(.50 + .22 * (double)i) * length, 0.0, col, mat);
    }
}

/* 花序主轴 */
static void rachis(LpBuilder *b, const double base[3], double height, double lean,
                   double radius, LpRgb col, int mat, double tip[3]) {
    double dir[3] = { lean, 1.0, lean * 0.5 };
    double len = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    dir[0] /= len; dir[1] /= len; dir[2] /= len;
    double embed = fmin(radius * 0.8, height * 0.15);
    if (base[1] - dir[1] * embed < 0.0) embed = fmax(0.0, base[1]);
    double sub[3] = {
        base[0] - dir[0] * embed,
        base[1] - dir[1] * embed,
        base[2] - dir[2] * embed
    };
    tip[0] = base[0] + dir[0] * height;
    tip[1] = base[1] + dir[1] * height;
    tip[2] = base[2] + dir[2] * height;
    seg_rot(b, sub, tip, radius, 0.45, 4, lean, col, mat);
}

/* 花穗/果穗 */
static void build_head(LpBuilder *b, const ShuiCtx *c, int form, const double origin[3],
                       double spread, double size, int bloom) {
    if (form == SHUI_HEAD_NONE) return;
    if (!bloom && !c->s->seed_head) return;
    int fruit = !bloom && c->s->fruit;
    LpRgb col = bloom ? c->t->bloom : fruit ? qlcg_lp_mix(c->t->dry, c->t->fruit, .32) : c->t->dry;
    int mat = bloom ? LP_MAT_BLOOM : fruit ? LP_MAT_FRUIT : LP_MAT_SOLID;
    double tip[3];
    double height = size * 2.6;
    rachis(b, origin, height, 0.05, size * 0.16, c->t->stem, LP_MAT_SOLID, tip);
    if (form == SHUI_HEAD_PANICLE) {
        for (int i = 0; i < 5; i++) {
            double t = (double)(i + 1) / 6.0;
            double angle = (double)i * GOLDEN + 0.4;
            double blen = spread * (0.85 - 0.35 * t);
            double node[3] = { origin[0] + (tip[0] - origin[0]) * t,
                               origin[1] + (tip[1] - origin[1]) * t,
                               origin[2] + (tip[2] - origin[2]) * t };
            double end[3] = { node[0] + cos(angle) * blen,
                              node[1] + blen * 0.50 + size * 0.4,
                              node[2] + sin(angle) * blen };
            seg_rot(b, node, end, size * 0.08, 0.45, 4, angle, col, LP_MAT_SOLID);
            for (int j = 0; j < 2; j++) {
                double u = 0.72 + 0.28 * (double)j;
                double at[3] = { node[0] + (end[0] - node[0]) * u,
                                 node[1] + (end[1] - node[1]) * u,
                                 node[2] + (end[2] - node[2]) * u };
                spikelet(b, at, angle + (j == 0 ? -0.55 : 0.55), size * 0.9, col, mat);
            }
        }
        grain(b, tip, size * .22, col, mat);
        if (fruit) qlcg_lp_socket(b, tip, LP_SOCKET_FRUIT);
    } else if (form == SHUI_HEAD_SPIKE) {
        for (int i = 0; i < 8; i++) {
            double t = (double)(i + 1) / 9.0;
            double at[3] = { origin[0] + (tip[0] - origin[0]) * t,
                             origin[1] + (tip[1] - origin[1]) * t,
                             origin[2] + (tip[2] - origin[2]) * t };
            spikelet(b, at, ((i % 2) ? 1.0 : -1.0) * 1.15, size, col, mat);
            if (i % 3 == 0) {
                grain(b, at, size * .22, col, mat);
                if (fruit && i == 6) qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
            }
        }
    } else if (form == SHUI_HEAD_SPADIX) {
        for (int i = 0; i < 10; i++) {
            double t = 0.20 + 0.78 * (double)i / 9.0;
            double at[3] = { origin[0] + (tip[0] - origin[0]) * t,
                             origin[1] + (tip[1] - origin[1]) * t,
                             origin[2] + (tip[2] - origin[2]) * t };
            double angle = (double)i * GOLDEN;
            if (fruit) {
                qlcg_part_fruit(b, FRUIT_BERRY, (unsigned)i, at,
                                size * .26, size * .24, size * .26, angle, col, mat);
                if (i == 8) qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
            } else {
                grain(b, at, size * .30, col, mat);
            }
            spikelet(b, at, angle, size * 0.55, col, mat);
        }
    } else if (form == SHUI_HEAD_UMBEL) {
        double ubase[3] = { origin[0] + (tip[0] - origin[0]) * 0.90,
                            origin[1] + (tip[1] - origin[1]) * 0.90,
                            origin[2] + (tip[2] - origin[2]) * 0.90 };
        for (int i = 0; i < 5; i++) {
            double angle = (double)i * (TAU / 5.0) + 0.4;
            double at[3] = { tip[0] + cos(angle) * spread * 0.40,
                             tip[1] - spread * 0.15,
                             tip[2] + sin(angle) * spread * 0.40 };
            seg_rot(b, ubase, at, size * 0.07, 0.5, 4, angle, c->t->stem, mat);
            spikelet(b, at, angle, size * 0.9, col, mat);
            grain(b, at, size * 0.20, col, mat);
        }
    }
}

/* 叶柄 */
static void petiole(LpBuilder *b, const double top[3], double bend, LpRgb col) {
    double dl = sqrt(top[0] * top[0] + top[2] * top[2]);
    double dx = dl > 1e-4 ? top[0] / dl : 0.0;
    double dz = dl > 1e-4 ? top[2] / dl : 0.0;
    double az = dl > 1e-4 ? atan2(top[2], top[0]) : 0.0;
    double r_in = dl > 1e-4 ? fmin(0.016, dl * 0.35) * (0.72 + 0.28 * sin(az * 7.3 + dl * 11.0)) : 0.0;
    double by = fmin(0.004, top[1] * 0.28) * fabs(sin(az * 5.0 + dl * 9.0 + 0.3));
    double base[3] = { dx * r_in, by, dz * r_in };
    double ym = (bend == 0.0 ? 0.36 : 0.62) + (top[1] > 0.005 ? 0.04 * sin(az * 5.3 + dl * 17.0) : 0.0);
    double tb = bend == 0.0 ? -fmax(dl * 0.18, 0.015) : bend * 0.35;
    double mid[3] = {
        base[0] * 0.3 + top[0] * 0.45 - dz * tb,
        fmax(by + 0.002, top[1] * ym),
        base[2] * 0.3 + top[2] * 0.45 + dx * tb
    };
    double brad = dl > 1e-4 ? fmin(0.009, fmax(0.0035, 0.0035 + top[1] * 0.012)) : 0.009;
    double r1 = 0.17 + az * 1.73 + dl * 19.0 + top[1] * 11.0 + (bend == 0.0 ? 0.53 : 0.0);
    double r2 = r1 + 0.57;
    int ps = top[1] > 0.08 ? 6 : 5;
    r2 = r1 + (ps == 6 ? 0.5236 : 0.6283);
    seg_rot(b, base, mid, brad, 0.85, ps, r1, col, LP_MAT_SOLID);
    double sub[3] = {
        base[0] + (mid[0] - base[0]) * 0.94,
        base[1] + (mid[1] - base[1]) * 0.94,
        base[2] + (mid[2] - base[2]) * 0.94
    };
    seg_rot(b, sub, top, brad * 0.92, 0.62, ps, r2, col, LP_MAT_SOLID);
}

static void ribbon_reproduction(LpBuilder *b, const ShuiCtx *c, double root_y) {
    int flowering = c->s->bloom;
    if (c->p->bloom_form != SHUI_HEAD_VALLISNERIA || (!flowering && !c->s->fruit)) return;
    double phase = qlcg_pa_pnum(c->def, "formulaPhase", 0);
    double previous[3] = {0, root_y, 0};
    double height = c->h * (flowering ? .91 : .60);
    for (int i = 1; i <= 4; i++) {
        double t = i * .25;
        double bearing = phase + t * (flowering ? 2.7 : 5.8);
        double radius = c->sp * t * .14;
        double node[3] = {cos(bearing) * radius, root_y + height * t, sin(bearing) * radius};
        qlcg_part_stem(b, STEM_HERB, 0, previous, node, fmax(.002, c->h * .006),
                       .79, bearing, c->t->stem);
        memcpy(previous, node, sizeof(previous));
    }
    if (flowering) {
        double size = c->p->bloom_size;
        LpRgb pale = qlcg_lp_mix(c->t->bloom, qlcg_lp_rgb(236, 239, 213), .76);
        for (int i = 0; i < 3; i++) {
            qlcg_part_leaf(b, LEAF_LANCE, 0, previous, phase + i * TAU / 3,
                           size, size * .52, size * .24, 0, pale, LP_MAT_BLOOM);
        }
        qlcg_part_center(b, CENTER_CUP, previous, size * .29, size * .21,
                         c->t->bloom, LP_MAT_BLOOM);
    } else {
        double radius = c->p->seed_size;
        double fruit[3] = {previous[0], previous[1] + radius * .86, previous[2]};
        qlcg_part_fruit(b, FRUIT_CAPSULE, 0, fruit, radius * .38, radius * 1.48,
                        radius * .43, phase, qlcg_lp_mix(c->t->stem, c->t->fruit, .50), LP_MAT_FRUIT);
        qlcg_lp_socket(b, fruit, LP_SOCKET_FRUIT);
    }
}

/* 沉水带状叶 */
static void build_ribbon(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h, sp = c->sp;
    int basal = c->p->form == 0;
    double root_y = basal ? h * 0.035 + 0.004 : 0.0;
    if (basal) {
        double origin[3] = { 0.0, 0.0, 0.0 };
        qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.21, root_y * 1.6, 0.0, c->t->stem);
    }
    for (int i = 0; i < 3; i++) {
        double angle = (double)i * (TAU / 3.0) + 0.4;
        double sy = basal ? root_y * 0.35 : 0.0;
        double base[3] = { 0.0, sy, 0.0 };
        double end[3] = { cos(angle) * sp * 0.55, sy + (basal ? 0.0 : 0.01), sin(angle) * sp * 0.55 };
        seg_rot(b, base, end, h * 0.012, 0.4, 5, (double)i * 0.67 + 0.31, c->t->stem, LP_MAT_SOLID);
    }
    int n = qlcg_pa_js_round((double)c->p->blades * c->s->density);
    if (n < 3) n = 3;
    if (c->p->form == 1) {
        for (int i = 0; i < n / 2; i++) {
            double angle = (double)i * GOLDEN + 0.3;
            double base[3] = { cos(angle) * sp * 0.16, 0.0, sin(angle) * sp * 0.16 };
            double stem_len = h * c->p->blade_len * (0.8 + 0.3 * qlcg_lp_rng_next(c->rng));
            double tip[3] = { base[0] + cos(angle) * sp * 0.18, base[1] + stem_len,
                              base[2] + sin(angle) * sp * 0.18 };
            double stem_radius = fmax(h * .006, .004);
            double previous[3] = { base[0], base[1], base[2] };
            double previous_t = 0.0;
            const int nodes = 8;
            for (int j = 0; j < nodes; j++) {
                double t = .15 + .80 * (double)j / (nodes - 1)
                           + .014 * sin((double)i * 2.37 + (double)j * 1.13);
                double node[3] = { base[0] + (tip[0] - base[0]) * t,
                                   base[1] + (tip[1] - base[1]) * t,
                                   base[2] + (tip[2] - base[2]) * t };
                double radius = 1.0 - .65 * previous_t;
                qlcg_part_stem(b, STEM_HERB, 0, previous, node, stem_radius * radius,
                               (1.0 - .65 * t) / radius, angle, c->t->stem);
                memcpy(previous, node, sizeof(previous));
                previous_t = t;
                for (int side = -1; side <= 1; side += 2) {
                    double ph = (double)i * 2.13 + (double)j * 1.37 + (double)side * 0.41;
                    double yaw = side > 0 ? 1.51 : -1.40;
                    double dir = angle + yaw + 0.11 * sin(ph * 1.73);
                    double plen = h * 0.10 * c->p->blade_len * (1.0 - 0.5 * t);
                    double rl = plen * (0.18 + (side > 0 ? 0.05 : 0.0) + 0.06 * fabs(sin(ph * 2.31)));
                    double dl = plen * (0.04 + 0.035 * fabs(cos(ph * 1.91)));
                    qlcg_part_leaf(b, LEAF_LINEAR, 0, node, dir, plen, c->p->blade_width * 3.0,
                                   rl, dl, leaf_col(c, i * nodes + j, 2), LP_MAT_SOLID);
                }
            }
            double radius = 1.0 - .65 * previous_t;
            qlcg_part_stem(b, STEM_HERB, 0, previous, tip, stem_radius * radius,
                           .35 / radius, angle, c->t->stem);
        }
    } else {
        for (int i = 0; i < n; i++) {
            double ph = (double)i * 2.13 + 0.47;
            double frac = (double)i / (double)n;
            double angle = (double)i * GOLDEN + (qlcg_lp_rng_next(c->rng) - 0.5) * 0.14;
            double ring = 0.20 + 0.80 * frac;
            double base[3] = { cos(angle) * sp * 0.14 * ring,
                               fmax(0.002, root_y * (0.28 + 0.72 * frac)),
                               sin(angle) * sp * 0.14 * ring };
            double len = h * c->p->blade_len * (0.80 + 0.30 * qlcg_lp_rng_next(c->rng));
            double wid = c->p->blade_width * c->s->blade;
            double rise = len * (1.02 - 0.36 * frac - 0.40 * c->s->droop) * c->p->arch;
            double drop = fmin(len * (0.30 + 0.78 * c->s->droop) * (1.0 + 0.05 * cos(ph * 0.89)),
                               rise * 0.90 + base[1] * 0.80);
            qlcg_part_blade(b, base, angle, len, wid,
                        rise, drop, leaf_col(c, i, 1), c->t->rib, LP_MAT_SOLID);
        }
    }
    for (int i = 0; i < c->s->sprout; i++) {
        double angle = (double)i * (TAU / (double)c->s->sprout) + 0.5;
        double pos[3] = { cos(angle) * sp * 0.10, root_y, sin(angle) * sp * 0.10 };
        double top[3] = { pos[0], pos[1] + h * 0.16, pos[2] };
        qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.020, .32, 0.0, c->t->rib);
    }
    ribbon_reproduction(b, c, root_y);
    if (c->season == PD_SEASON_AUTUMN) {
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.7 + 0.9;
            double reach = sp * (basal ? 0.14 : 0.30);
            double base[3] = { cos(angle) * reach, basal ? root_y : 0.0, sin(angle) * reach };
            double len = h * 0.55;
            double drop = fmin(len * 0.28 + (basal ? root_y * 0.60 : 0.0), len * 0.32);
            qlcg_part_blade(b, base, angle, len, c->p->blade_width * 1.2,
                        len * 0.35, drop, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
    }
}

/* 挺水剑叶 */
static void build_sword(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.24, h * 0.05, 0.0, c->t->stem);
    int n = qlcg_pa_js_round((double)c->p->blades * c->s->density);
    if (n < 3) n = 3;
    for (int rank = 0; rank < 2; rank++) {
        int cnt = n - rank * (n / 3);
        for (int i = 0; i < cnt; i++) {
            double angle = (double)i * GOLDEN + (double)rank * 1.17 + 0.04 * (double)((i + rank) % 5);
            double layer = (double)(i % 3) / 2.0 + 0.2 * (double)rank;
            double ro = sp * (0.07 + 0.025 * (double)(i % 2) + 0.065 * (double)rank);
            double base[3] = { cos(angle) * ro, h * (0.011 + 0.005 * (double)(i % 3) + 0.004 * (double)rank),
                               sin(angle) * ro };
            double len = h * c->p->blade_len * (1.00 - 0.20 * layer) * (0.90 + 0.15 * qlcg_lp_rng_next(c->rng));
            double wid = c->p->blade_width * c->s->blade * (1.10 - 0.25 * layer);
            double lv = 0.04 * (double)(i % 2);
            double lift = (1.14 - 0.36 * layer + lv) * (1.0 - 0.45 * c->s->droop) * c->p->arch;
            double dv = 0.03 * (double)(i % 2);
            qlcg_part_blade(b, base, angle, len, wid,
                        len * lift, len * (0.10 + 0.50 * c->s->droop + dv), leaf_col(c, rank * 9 + i, 3), c->t->rib, LP_MAT_SOLID);
        }
    }
    int form = c->s->bloom ? c->p->bloom_form : c->p->seed_form;
    if (form != SHUI_HEAD_NONE) {
        double sb[3] = { 0.0, 0.0, 0.0 };
        double top[3] = { 0.0, h * 0.74, 0.0 };
        seg_rot(b, sb, top, h * 0.012, 0.60, 5, 0.2, c->t->stem, LP_MAT_SOLID);
        build_head(b, c, form, top, sp * 0.45, c->p->bloom_size, c->s->bloom);
    }
    for (int i = 0; i < c->s->sprout; i++) {
        double angle = (double)i * (TAU / (double)c->s->sprout) + 0.2;
        double pos[3] = { cos(angle) * sp * 0.14, h * 0.02, sin(angle) * sp * 0.14 };
        double top[3] = { pos[0], pos[1] + h * 0.20, pos[2] };
        qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.022, .32, 0.0, c->t->rib);
    }
}

/* 芦苇 */
static void build_reed(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h, sp = c->sp;
    int culms = (int)ceil((double)c->p->culms * (0.35 + 0.65 * c->s->density));
    if (culms < 2) culms = 2;
    int segs = 3;
    double head_bases[3][3];
    for (int i = 0; i < culms; i++) {
        double angle = (double)i * GOLDEN + (qlcg_lp_rng_next(c->rng) - 0.5) * 0.5;
        double rad = sp * (0.18 + 0.72 * qlcg_lp_rng_next(c->rng));
        double base[3] = { cos(angle) * rad, 0.0, sin(angle) * rad };
        double lean = (qlcg_lp_rng_next(c->rng) - 0.5) * 0.16;
        double cur[3] = { base[0], base[1], base[2] };
        double culm_h = h * (0.88 + 0.07 * (double)(i % 4));
        double step = culm_h / (double)segs;
        LpRgb culm_col = pick_dry(i, 4, c->s->dry) ? c->t->dry : c->t->stem;
        for (int sg = 0; sg < segs; sg++) {
            double t = (double)(sg + 1) / (double)segs;
            double next[3] = { base[0] + lean * culm_h * t + cos(angle) * sp * 0.05 * t,
                               step * (double)(sg + 1),
                               base[2] + sin(angle) * sp * 0.05 * t };
            double start[3] = {
                cur[0] - (sg > 0 ? (next[0] - cur[0]) * 0.03 : 0.0),
                cur[1] - (sg > 0 ? (next[1] - cur[1]) * 0.03 : 0.0),
                cur[2] - (sg > 0 ? (next[2] - cur[2]) * 0.03 : 0.0)
            };
            seg_rot(b, start, next, h * 0.012 * (1.0 - 0.4 * t), 0.85,
                    (i + sg) % 2 ? 4 : 5, (double)i * 0.23 + (double)sg * 0.41, culm_col, LP_MAT_SOLID);
            if (sg < segs - 1) {
                double top[3] = { next[0], next[1] + h * 0.020, next[2] };
                qlcg_part_stem(b, STEM_HERB, 1, next, top, h * 0.020, .32, 0.0, c->t->stem);
                int leaves = 2;
                for (int l = 0; l < leaves; l++) {
                    double ph = (double)i * 2.13 + (double)sg * 1.37 + (double)l * 0.79;
                    double la = angle + ((double)l ? 1.0 : -1.0) * (1.30 + 0.3 * qlcg_lp_rng_next(c->rng))
                                + 0.08 * sin(ph * 1.7);
                    double len = h * 0.24 * c->s->blade * c->p->blade_len;
                    qlcg_part_blade(b, next, la, len, c->p->blade_width * c->s->blade,
                        len * (0.55 - 0.30 * c->s->droop + 0.06 * cos(ph * 1.3)), len * (0.30 + 0.80 * c->s->droop + 0.04 * sin(ph * 1.9)), leaf_col(c, i * 5 + sg * 2 + l, 6), c->t->rib, LP_MAT_SOLID);
                }
            }
            memcpy(cur, next, sizeof(next));
        }
        if (i < 3) memcpy(head_bases[i], cur, sizeof(cur));
    }
    int form = c->s->bloom ? c->p->bloom_form : c->p->seed_form;
    int heads = 1 + qlcg_pa_js_round(2.0 * c->s->density);
    if (form == SHUI_HEAD_NONE) heads = 0;
    for (int i = 0; i < heads && i < 3 && i < culms; i++) {
        build_head(b, c, form, head_bases[i], sp * 0.50, c->p->bloom_size, c->s->bloom);
    }
    if (c->season == PD_SEASON_SPRING) {
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.8 + 0.5;
            double pos[3] = { cos(angle) * sp * 0.24, 0.0, sin(angle) * sp * 0.24 };
            double top[3] = { pos[0], pos[1] + h * 0.22, pos[2] };
            qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.024, .32, 0.0, c->t->rib);
        }
    }
    if (c->season == PD_SEASON_AUTUMN) {
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * 2.2 + 0.7;
            double base[3] = { cos(angle) * sp * 0.28, 0.0, sin(angle) * sp * 0.28 };
            double len = h * 0.30;
            qlcg_part_blade(b, base, angle, len, c->p->blade_width * 1.1,
                        len * 0.45, len * 0.36, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
    }
}

/* 蒲草 */
static void build_sedge(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h, sp = c->sp;
    int culms = (int)ceil((double)c->p->culms * (0.35 + 0.65 * c->s->density));
    if (culms < 2) culms = 2;
    double head_bases[3][3];
    for (int i = 0; i < culms; i++) {
        double angle = (double)i * GOLDEN + 0.2;
        double rad = sp * (0.15 + 0.55 * qlcg_lp_rng_next(c->rng));
        double base[3] = { cos(angle) * rad, 0.0, sin(angle) * rad };
        double top[3] = { base[0] + cos(angle) * sp * 0.12, h * (0.80 + 0.18 * qlcg_lp_rng_next(c->rng)),
                          base[2] + sin(angle) * sp * 0.12 };
        if (i < 3) memcpy(head_bases[i], top, sizeof(top));
        seg_rot(b, base, top, h * 0.010, 0.55, 3, (double)i * 0.63, c->t->stem, LP_MAT_SOLID);
        for (int n = 0; n < 2; n++) {
            double t = 0.35 + 0.45 * (double)n;
            double node[3] = { base[0] + (top[0] - base[0]) * t,
                               base[1] + (top[1] - base[1]) * t,
                               base[2] + (top[2] - base[2]) * t };
            double joint_top[3] = { node[0], node[1] + h * 0.018, node[2] };
            qlcg_part_stem(b, STEM_HERB, 1, node, joint_top, h * 0.018, .32, 0.0, c->t->stem);
            for (int l = 0; l < 2; l++) {
                double ph = (double)i * 2.13 + (double)n * 1.37 + (double)l * 0.79;
                double la = angle + ((double)l ? 1.0 : -1.0) * 1.35 + 0.09 * sin(ph * 1.7);
                double len = h * 0.32 * c->s->blade * c->p->blade_len;
                qlcg_part_blade(b, node, la, len, c->p->blade_width * c->s->blade,
                        len * (0.55 + 0.06 * cos(ph * 1.3)), len * (0.35 + 0.7 * c->s->droop + 0.04 * sin(ph * 1.9)), leaf_col(c, i * 4 + n * 2 + l, 5), c->t->rib, LP_MAT_SOLID);
            }
        }
    }
    int form = c->s->bloom ? c->p->bloom_form : c->p->seed_form;
    int heads = 1 + qlcg_pa_js_round(1.5 * c->s->density);
    if (form == SHUI_HEAD_NONE) heads = 0;
    for (int i = 0; i < heads && i < 3 && i < culms; i++) {
        build_head(b, c, form, head_bases[i], sp * 0.30, c->p->bloom_size, c->s->bloom);
    }
    if (c->season == PD_SEASON_AUTUMN) {
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.5 + 0.8;
            double base[3] = { cos(angle) * sp * 0.24, 0.0, sin(angle) * sp * 0.24 };
            double len = h * 0.45;
            qlcg_part_blade(b, base, angle, len, c->p->blade_width * 1.2,
                        len * 0.40, len * 0.32, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
    }
}

static void lotus_receptacle(LpBuilder *b, const ShuiCtx *c, const double at[3],
                             double height_ratio, LpRgb color) {
    double radius = c->p->seed_size;
    double height = radius * height_ratio;
    double attachment[3] = {at[0], at[1] + radius * .45, at[2]};
    petiole(b, attachment, 0, color);
    qlcg_part_lotus_pod(b, at, radius, height, 0, color, LP_MAT_SOLID);
    for (int i = 0; i < 3; i++) {
        double angle = TAU * i / 3;
        double seed[3] = {at[0] + cos(angle) * radius * .55, at[1] + height * 1.008,
                          at[2] + sin(angle) * radius * .55};
        qlcg_lp_socket(b, seed, LP_SOCKET_FRUIT);
    }
}

/* 浮叶类 */
static void build_floating(LpBuilder *b, const ShuiCtx *c) {
    double sp = c->sp;
    int pads = qlcg_pa_js_round((double)c->p->pads * c->s->density);
    int raised = c->p->habit == SHUI_LOTUS;
    unsigned lotus_shape = raised ? qlcg_pa_shape_variant(c->def) : 0;
    int rim = c->p->form == 2;
    int winter = c->season == PD_SEASON_WINTER &&
                 c->def->state != PD_STATE_FLOWERING && c->def->state != PD_STATE_FRUITING;
    if (raised && winter) {
        for (int i = 0; i < 8; i++) {
            double angle = (double)i * GOLDEN + 0.3;
            double base[3] = { cos(angle) * sp * 0.12, 0.0, sin(angle) * sp * 0.12 };
            double top[3] = { cos(angle) * sp * (0.30 + 0.18 * (double)(i % 3)),
                              c->h * (0.36 + 0.16 * (double)(i % 4)),
                              sin(angle) * sp * (0.30 + 0.18 * (double)(i % 3)) };
            segment(b, base, top, c->h * 0.008, 0.55, 3, c->t->dry, LP_MAT_SOLID);
            if (i < 4) {
                double len = c->h * 0.16;
                qlcg_part_blade(b, top, angle, len, c->p->blade_width * 0.9,
                        len * 0.30, len * 0.80, c->t->dry, NO_RIB, LP_MAT_SOLID);
            }
        }
        double at[3] = { 0.0, c->h * 0.52, 0.0 };
        lotus_receptacle(b, c, at, 1.5, c->t->dry);
        return;
    }
    if (winter && c->s->density < 0.12) pads = 0;
    if (pads < 1) {
        double spread = fmin(sp * 0.20, c->h * 0.30);
        double mound[3] = { 0.0, 0.0, 0.0 };
        LpRgb mud = qlcg_lp_mix(c->t->dry, c->t->stem, 0.35);
        qlcg_part_root(b, ROOT_BASE, 2, mound, spread, c->h * .46, 0.0, mud);
        for (int i = 0; i < 6; i++) {
            double angle = (double)i * (TAU / 6.0) + 0.4;
            double base[3] = { cos(angle) * spread * 0.45, 0.0, sin(angle) * spread * 0.45 };
            double top[3] = { base[0] + cos(angle) * spread * 0.40, c->h * (0.48 + 0.20 * (double)(i % 3)),
                              base[2] + sin(angle) * spread * 0.40 };
            segment(b, base, top, c->h * 0.008, 0.3, 3, c->t->dry, LP_MAT_SOLID);
        }
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * 2.3 + 0.6;
            double base[3] = { cos(angle) * spread * 0.6, 0.0, sin(angle) * spread * 0.6 };
            double len = c->h * 0.30;
            qlcg_part_blade(b, base, angle, len, c->p->blade_width * 1.4,
                        len * 0.20, len * 0.85, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
        return;
    }
    if (winter && pads > 3) pads = 3;
    /* 保留完整叶柄叶片对后再加第二枝 */
    int single_leaf = raised && c->p->pads <= 2 && c->s->bloom;
    if (raised) {
        int limit = single_leaf ? 1 : c->s->bloom ? 3 : 5;
        if (pads > limit) pads = limit;
    }
    double hub_r = fmax(sp * 0.08, 0.022);
    double hub_h = fmax(c->p->float_y * 0.55, 0.006);
    double hub_c[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 3, hub_c, hub_r, hub_h, 0.0, c->t->stem);
    double pad_scale = 0.55 + 0.45 * c->s->density;
    double nominal = c->p->pad_radius * c->s->blade * pad_scale;
    int ring_count = pads - 1;
    double phase = qlcg_pa_pnum(c->def, "formulaPhase", 0);
    double ring_radius = fmax(sp * 0.82, nominal * 2.0);
    double spacing = ring_count > 1
        ? fmin(ring_radius, 2.0 * ring_radius * sin(PI / ring_count)) : ring_radius;
    for (int i = 0; i < pads; i++) {
        double angle = phase + (i == 0 ? 0.0 : TAU * (i - 1) / ring_count + 0.4 + 0.07 * (double)(i % 3));
        double rad = single_leaf ? ring_radius * .75 : i == 0 ? 0.0 : ring_radius;
        if (raised && i > 0) {
            angle += lotus_shape == 1 ? .57 * i : lotus_shape == 2 ? -.43 * i : 0;
            rad *= lotus_shape == 1 ? .75 : lotus_shape == 2 ? 1.08 : 1;
        }
        double level = c->p->float_y;
        int standing = raised && (single_leaf || i % 3 != 0);
        if (standing) {
            double lift = .38 + .14 * (i % 3);
            if (lotus_shape == 1) lift += i == 2 ? .14 : -.05;
            if (lotus_shape == 2) lift *= i == 2 ? .54 : .82;
            level += c->h * lift;
        }
        else if (raised && i == 0) level += 0.014;
        else level += 0.004 + 0.0024 * (double)((i * 5) % 13);
        double at[3] = { cos(angle) * rad, level, sin(angle) * rad };
        petiole(b, at, rad * 0.25, c->t->stem);
        double r = nominal * (0.82 + 0.25 * qlcg_lp_rng_next(c->rng));
        if (pads > 1) r = fmin(r, (i == 0 ? ring_radius : spacing) * 0.47);
        LpRgb col = pick_dry(i, 3, c->s->dry) ? c->t->dry : ((i % 2) ? c->t->leaf : c->t->dark);
        if (standing)
            qlcg_part_lotus_leaf(b, at, r, r * .26, angle, col, c->t->vein);
        else
            qlcg_part_pad(b, at, r, angle, rim ? r * .16 : 0.0, !raised, col, c->t->vein, LP_MAT_SOLID);
    }
    if (raised) {
        if (c->s->bloom) {
            double angle = phase + 1.82;
            double at[3] = { cos(angle) * sp * .31, c->h * .78, sin(angle) * sp * .31 };
            petiole(b, at, 0.0, c->t->stem);
            qlcg_pa_lotus_bloom(b, c->def, at, c->p->bloom_size, c->rng);
        }
        if (c->s->seed_head || c->s->fruit) {
            double at[3] = { 0.0, c->h * 0.55, 0.0 };
            lotus_receptacle(b, c, at, 1.4, c->t->dry);
        }
    } else {
        int flowers = c->s->bloom ? 1 + (int)ceil((double)c->p->pads * 0.20) : 0;
        if (flowers < 1 && c->s->bloom) flowers = 1;
        for (int i = 0; i < flowers; i++) {
            double angle = (double)i * GOLDEN + 0.6;
            double at[3] = { cos(angle) * sp * 0.45, c->p->float_y + c->h * 0.10,
                             sin(angle) * sp * 0.45 };
            petiole(b, at, 0.0, c->t->stem);
            shui_flower_at(b, c->def, at, c->p->bloom_size, c->rng);
        }
        if (c->p->seed_form == SHUI_HEAD_BERRY && c->s->fruit) {
            double radius = c->p->seed_size;
            double at[3] = {sp * .31, c->p->float_y + c->h * .24 + radius, 0};
            double joint[3] = {at[0], at[1] - radius * .76, at[2]};
            petiole(b, joint, 0, c->t->stem);
            qlcg_part_fruit(b, FRUIT_CAPSULE, 0, at, radius * .74, radius * 1.15,
                            radius * .76, 0, qlcg_lp_mix(c->t->stem, c->t->fruit, .52), LP_MAT_FRUIT);
            qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
        }
        if (c->s->bloom) {
            for (int i = 0; i < 2; i++) {
                double angle = (double)i * 2.2 + 0.3;
                double at[3] = { cos(angle) * sp * 0.30, c->p->float_y + c->h * 0.03,
                                 sin(angle) * sp * 0.30 };
                double btop[3] = { at[0], at[1] + c->h * 0.04, at[2] };
                petiole(b, btop, 0.0, c->t->stem);
                double top[3] = { at[0], at[1] + c->h * 0.18, at[2] };
                qlcg_part_stem(b, STEM_HERB, 1, at, top, sp * 0.05, .32, 0.0, c->t->rib);
            }
        }
    }
    for (int i = 0; i < c->s->sprout; i++) {
        double angle = (double)i * (TAU / (double)c->s->sprout) + 0.5;
        double at[3] = { cos(angle) * sp * 0.20,
                         c->p->float_y + 0.003 * (double)(i + 1),
                         sin(angle) * sp * 0.20 };
        if (c->p->float_y > 0.005) {
            double stop[3] = { at[0], at[1] + sp * 0.02, at[2] };
            petiole(b, stop, 0.0, c->t->stem);
        }
        double curl = sp * (.048 + .012 * (double)i);
        double young[3] = { at[0], at[1] + curl, at[2] };
        qlcg_part_leaf(b, LEAF_PAD, 0, young, angle + .43, sp * .16, sp * .16,
                       -curl, 0.0, c->t->leaf, LP_MAT_SOLID);
    }
}

/* 凤眼蓝 */
static void build_hyacinth(LpBuilder *b, const ShuiCtx *c) {
    double sp = c->sp;
    double hub[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 1, hub, sp * .14, c->h * .08, 0.0, c->t->stem);
    int leaves = qlcg_pa_js_round((double)c->p->blades * c->s->density);
    if (leaves < 3) leaves = 3;
    for (int i = 0; i < leaves; i++) {
        double ph = (double)i * 2.31 + 0.73;
        double ring = (double)i / (double)leaves;
        double angle = (double)i * GOLDEN + 0.43;
        double ro = sp * (0.035 + 0.050 * ring);
        double hub_top = fmin(0.016, c->h * 0.060);
        double base[3] = { cos(angle) * ro, hub_top * (0.20 + 0.80 * (1.0 - ring)),
                           sin(angle) * ro };
        double len = c->h * 0.30 * (1.04 - 0.16 * ring);
        double lift = (1.50 - 0.56 * ring - 0.35 * c->s->droop) * c->p->arch;
        double dv = 0.08 * fabs(cos(ph * 0.89));
        qlcg_part_leaf(b, LEAF_OBOVATE, 0, base, angle, len, c->p->blade_width * c->s->blade,
                       len * lift, len * (0.15 + 0.45 * c->s->droop + dv), leaf_col(c, i, 2), LP_MAT_SOLID);
    }
    for (int i = 0; i < 6; i++) {
        double angle = (double)i * (TAU / 6.0) + 0.3;
        double at[3] = { cos(angle) * sp * 0.22, 0.034 + 0.005 * (double)(i % 3), sin(angle) * sp * 0.22 };
        seg_rot(b, hub, at, sp * 0.030, 0.80, 5, (double)i * 0.67 + 0.31, c->t->stem, LP_MAT_SOLID);
        double r[3] = { sp * 0.09, sp * 0.07, sp * 0.09 };
        double yaw = angle + i * .43 + .21;
        double width = r[0] * (1.0 + .15 * (2.0 * qlcg_lp_rng_next(c->rng) - 1.0));
        for (int j = 1; j < 5; j++) qlcg_lp_rng_next(c->rng);
        qlcg_part_fruit(b, FRUIT_BERRY, 0, at, width, r[1], r[2], yaw, c->t->stem, LP_MAT_SOLID);
    }
    if (c->s->bloom) {
        double base[3] = { 0.0, c->h * 0.18, 0.0 };
        double crown[3] = { 0.0, 0.0, 0.0 };
        double stem_radius = c->h * 0.012;
        seg_rot(b, crown, base, stem_radius, 1.0, 4, 0.1, c->t->stem, LP_MAT_SOLID);
        double tip[3];
        rachis(b, base, c->h * 0.62, 0.04, stem_radius, c->t->stem, LP_MAT_BLOOM, tip);
        for (int i = 0; i < 9; i++) {
            double t = (double)(i + 1) / 10.0;
            double at[3] = { base[0] + (tip[0] - base[0]) * t, base[1] + (tip[1] - base[1]) * t,
                             base[2] + (tip[2] - base[2]) * t };
            for (int j = 0; j < 3; j++) {
                double length = c->p->bloom_size * (.55 + .20 * (double)(i % 2));
                qlcg_part_leaf(b, LEAF_OBOVATE, 0, at, (double)j * (TAU / 3.0) + (double)i * .9,
                               length, c->p->bloom_size * .38, sin(.60 + .15 * (double)j) * length,
                               0.0, c->t->bloom, LP_MAT_BLOOM);
            }
        }
    }
}

/* 幼苗 */
static void build_seedling(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h;
    double sp = c->sp;
    double phase = qlcg_pa_pnum(c->def, "formulaPhase", 0);
    int pads = c->p->habit == SHUI_LOTUS || c->p->habit == SHUI_LILY ||
               c->p->habit == SHUI_FLOATING;
    double root[3] = { 0.0, 0.0, 0.0 };
    double crown[3] = { 0.0, h * 0.20, 0.0 };
    seg_rot(b, root, crown, h * 0.03, 0.7, 4, 0.0, c->t->stem, LP_MAT_SOLID);
    for (int i = 0; i < 4; i++) {
        double angle = phase + (double)i * GOLDEN;
        double base[3] = { 0.0, h * (0.05 + 0.025 * (double)i), 0.0 };
        double len = h * (0.55 + 0.15 * (double)(i % 2));
        LpRgb leaf = i % 2 ? c->t->leaf : c->t->dark;
        if (pads) {
            double reach = sp * (.19 + .17 * i);
            double at[3] = {cos(angle) * reach, h * (.12 + .12 * i), sin(angle) * reach};
            petiole(b, at, reach * .15, c->t->stem);
            qlcg_part_pad(b, at, sp * (.20 + .045 * i), angle, 0, c->p->habit != SHUI_LOTUS,
                          leaf, c->t->vein, LP_MAT_SOLID);
        } else if (c->p->habit == SHUI_HYACINTH) {
            qlcg_part_leaf(b, LEAF_OBOVATE, 0, base, angle, len, c->p->blade_width,
                           len * .78, len * .17, leaf, LP_MAT_SOLID);
        } else {
            qlcg_part_blade(b, base, angle, len, c->p->blade_width * .8,
                            len * (.70 + .04 * i), len * .24, leaf, c->t->rib, LP_MAT_SOLID);
        }
    }
    if (qlcg_pa_has_snow_target(c->def, "canopy")) {
        double at[3] = { 0.0, h * 0.50, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_CANOPY);
    }
}

/* 干枯株 */
static void build_withered(LpBuilder *b, const ShuiCtx *c) {
    double h = c->h, sp = c->sp;
    LpRgb dry = qlcg_pa_tone(c->def, "withered", 1.0);
    LpRgb dry_dark = qlcg_pa_tone(c->def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(c->def, "witheredStem", 1.0);
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 1, origin, sp * .32, h * .10, 0.0, stem);
    int stems = 4 + qlcg_pa_js_round(c->p->culms * 0.4);
    if (stems > 8) stems = 8;
    for (int i = 0; i < stems; i++) {
        double angle = (double)i * GOLDEN + 0.2;
        double base[3] = { cos(angle) * sp * 0.20, 0.0, sin(angle) * sp * 0.20 };
        double len = h * (0.25 + 0.30 * qlcg_lp_rng_next(c->rng));
        double tip[3] = { base[0] + cos(angle) * len * 0.20, base[1] + len,
                          base[2] + sin(angle) * len * 0.20 };
        seg_rot(b, base, tip, fmax(h * 0.010, 0.004), 0.30, 5, (double)i * 0.68,
                (i % 2) ? stem : dry_dark, LP_MAT_SOLID);
        double anchor[3] = { tip[0], fmax(0.01, tip[1] - h * 0.015), tip[2] };
        double dl = len * 0.55;
        qlcg_part_blade(b, anchor, angle, dl, sp * 0.03,
                        dl * 0.22, dl * 0.72, dry, NO_RIB, LP_MAT_SOLID);
    }
}

/* 挂点：雪与果 */
static void add_sockets(LpBuilder *b, const ShuiCtx *c) {
    const PdDef *def = c->def;
    if (c->s->frozen) {
        double at[3] = { 0.0, 0.006, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_GROUND);
    }
    if (c->s->frozen && qlcg_pa_wants_snow_on(def, "canopy")) {
        double at[3] = { 0.0, c->h * 0.80, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_CANOPY);
    }
    if (def->fruit && !c->s->fruit && c->p->habit != SHUI_LOTUS) {
        int count = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0)), 2);
        double ctr[3] = { 0.0, c->h * 0.55, 0.0 };
        double size = c->p->seed_size > 0 ? c->p->seed_size : 0.06;
        qlcg_pa_fruit_layout(b, def, ctr, c->sp * 0.45, count, c->rng, size, 1, NULL);
    }
}

/* 水生模型统一入口 */
static int water_part_count(int count, double factor, int limit) {
    if (count <= 0) return count;
    return qlcg_pa_js_round(qlcg_pa_clampd(count * factor, 1, limit));
}

void qlcg_pa_build_shui(LpBuilder *b, const PdDef *def, int season, int form,
                        const ShuiProfile *p) {
    int simple = form == VEG_FORM_SIMPLE;
    ShuiProfile recipe = *p;
    double branches = qlcg_pa_pnum(def, "formulaBranchFactor", 1);
    double foliage = qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    recipe.blades = water_part_count(recipe.blades, branches, simple ? 3 : 40);
    recipe.culms = water_part_count(recipe.culms, branches, simple ? 2 : 18);
    recipe.pads = water_part_count(recipe.pads, branches, simple ? 2 : 24);
    recipe.blade_len *= foliage;
    recipe.blade_width *= foliage;
    recipe.pad_radius *= foliage;
    recipe.seed_size *= qlcg_pa_pnum(def, "formulaFruitFactor", 1);
    recipe.bloom_size *= qlcg_pa_pnum(def, "formulaFlowerFactor", 1);
    if (recipe.spread > 0) recipe.spread *= qlcg_pa_pnum(def, "formulaSpreadFactor", 1);
    p = &recipe;
    ShuiSeason s = qlcg_pa_shui_season(def, season, p);
    ShuiTone t;
    tones_of(def, &s, &t);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    double species_h = qlcg_pa_pnum(def, "height", 0.8);
    double species_sp = p->spread > 0 ? p->spread : qlcg_pa_pnum(def, "spread", species_h * 0.4);
    ShuiCtx c;
    c.def = def;
    c.p = p;
    c.s = &s;
    c.t = &t;
    c.rng = &rng;
    c.season = season;
    c.h = fmax(0.08, species_h) * s.height;
    c.sp = fmax(0.05, species_sp) * s.blade;
    c.h *= p->height_scale > 0 ? p->height_scale : 1.0;
    c.sp *= p->spread_scale > 0 ? p->spread_scale : 1.0;
    if (def->state == PD_STATE_WITHERED) {
        build_withered(b, &c);
        return;
    }
    if (def->state == PD_STATE_SEEDLING) {
        build_seedling(b, &c);
        return;
    }
    if (s.dormant && p->habit != SHUI_LOTUS) {
        double spread = fmin(c.sp * 0.18, c.h * 0.30);
        double mound[3] = { 0.0, 0.0, 0.0 };
        LpRgb mud = qlcg_lp_mix(t.dry, t.stem, 0.35);
        qlcg_part_root(b, ROOT_BASE, 2, mound, spread, c.h * .46, 0.0, mud);
        for (int i = 0; i < 5; i++) {
            double angle = (double)i * (TAU / 5.0) + 0.3;
            double len = c.h * (0.45 + 0.26 * qlcg_lp_rng_next(&rng));
            double base[3] = { cos(angle) * spread * 0.45, 0.0, sin(angle) * spread * 0.45 };
            double tip[3] = { base[0] + cos(angle) * len * 0.35, base[1] + len,
                              base[2] + sin(angle) * len * 0.35 };
            seg_rot(b, base, tip, fmax(c.h * 0.008, 0.004), 0.25, 4, angle,
                    t.dry, LP_MAT_SOLID);
        }
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * 2.4 + 0.7;
            double base[3] = { cos(angle) * spread * 0.6, 0.0, sin(angle) * spread * 0.6 };
            double len = c.h * 0.32;
            qlcg_part_blade(b, base, angle, len, c.p->blade_width * 1.4,
                        len * 0.20, len * 0.85, t.dry, NO_RIB, LP_MAT_SOLID);
        }
        add_sockets(b, &c);
        return;
    }
    switch (p->habit) {
    case SHUI_SWORD: build_sword(b, &c); break;
    case SHUI_REED: build_reed(b, &c); break;
    case SHUI_SEDGE: build_sedge(b, &c); break;
    case SHUI_FLOATING:
    case SHUI_LILY:
    case SHUI_LOTUS: build_floating(b, &c); break;
    case SHUI_HYACINTH: build_hyacinth(b, &c); break;
    case SHUI_RIBBON:
    default: build_ribbon(b, &c); break;
    }
    add_sockets(b, &c);
}
