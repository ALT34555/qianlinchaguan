#include "cao_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>
#include <string.h>

/* 草本季节结构量 */
typedef struct {
    double height, spread, leaf_len, density, droop, plump, dry;
    int sprout, seed_head, bloom, fruit, dormant, standing, frozen;
} HerbSeason;

/* 草本配色 */
typedef struct {
    LpRgb leaf, dark, stem, soil, dry, bloom, rib;
} HerbTone;

typedef struct {
    double points[64][3];
    int count;
} HerbFruitSites;

/* 单株构建上下文 */
typedef struct {
    const PdDef *def;
    const HerbProfile *p;
    const HerbSeason *s;
    const HerbTone *t;
    LpRng *rng;
    HerbFruitSites *fruit_sites;
    double h, sp;
    int season;
} HerbCtx;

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
static HerbSeason season_of(const PdDef *def, int season, const HerbProfile *p) {
    int cold_level = qlcg_pa_tolerance(def, "naihan", p->cold);
    int heat_level = qlcg_pa_tolerance(def, "naire", p->heat);
    double chill = (4.0 - qlcg_pa_clampd((double)cold_level, 0.0, 4.0)) / 4.0;
    double warmth = (4.0 - qlcg_pa_clampd((double)heat_level, 0.0, 4.0)) / 4.0;
    double win = 1.0 - chill;
    double sum = 1.0 - warmth;
    double keep = qlcg_pa_clampd(p->winter_leaf, 0.02, 0.95);
    HerbSeason s;
    memset(&s, 0, sizeof(s));
    s.height = 1.0;
    s.spread = 1.0;
    s.leaf_len = 1.0;
    s.density = 1.0;
    s.plump = 1.0;
    if (season == PD_SEASON_SPRING) {
        s.height = 0.70 + 0.24 * chill + 0.06 * keep;
        s.spread = 0.86 + 0.12 * chill;
        s.leaf_len = 0.72 + 0.22 * chill;
        s.density = 0.55 + 0.30 * chill + 0.10 * keep;
        s.droop = 0.10;
        s.plump = 0.86 + 0.12 * chill;
        s.dry = 0.03;
        s.sprout = 2 + qlcg_pa_js_round(3.0 * chill);
    } else if (season == PD_SEASON_SUMMER) {
        s.height = 1.03 - 0.12 * sum;
        s.leaf_len = 1.0 - 0.10 * sum;
        s.density = 1.0 - 0.30 * sum;
        s.droop = 0.10 + 0.55 * sum;
        s.plump = 1.10 - 0.35 * sum;
        s.dry = 0.02 + 0.30 * sum;
    } else if (season == PD_SEASON_AUTUMN) {
        s.height = 0.95 - 0.05 * win;
        s.spread = 0.97 + 0.08 * win;
        s.leaf_len = 0.88 - 0.10 * win;
        s.density = 0.78 - 0.26 * win;
        s.droop = 0.18 + 0.30 * win;
        s.plump = 0.92 - 0.15 * win;
        s.dry = 0.30 + 0.45 * win;
    } else if (season == PD_SEASON_WINTER) {
        double keep_w = keep * (1.0 - 0.35 * win);
        s.height = 0.78 - 0.30 * win;
        s.spread = 0.72 - 0.18 * win;
        s.leaf_len = keep_w * (0.85 - 0.15 * win);
        s.density = keep_w * (keep_w >= 0.55 ? 0.70 : 0.80);
        s.droop = 0.35 + 0.35 * win;
        s.plump = 0.55 + 0.35 * keep_w;
        s.dry = 0.35 + 0.60 * win;
        s.standing = keep_w >= 0.10;
        s.dormant = keep_w < 0.10;
        s.frozen = frozen_climate(def);
    }
    s.bloom = p->bloom_form != HERB_HEAD_NONE && season == p->bloom_season;
    s.seed_head = p->fruit_form != HERB_HEAD_NONE && season == PD_SEASON_AUTUMN;
    if (def->state == PD_STATE_FLOWERING) s.bloom = p->bloom_form != HERB_HEAD_NONE;
    if (def->state == PD_STATE_FRUITING) {
        s.bloom = 0;
        s.seed_head = p->fruit_form != HERB_HEAD_NONE;
        s.fruit = 1;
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
static void tones_of(const PdDef *def, const HerbSeason *s, HerbTone *t) {
    t->leaf = qlcg_pa_tone(def, "foliage", 1.0);
    t->dark = qlcg_pa_tone(def, "foliageDark", 1.0);
    if (has_tone(def, "barkLight")) {
        t->stem = qlcg_pa_tone(def, "barkLight", 1.0);
    } else if (has_tone(def, "grassDry")) {
        t->stem = qlcg_lp_mix(t->leaf, qlcg_pa_tone(def, "grassDry", 1.0), 0.45);
        t->stem.wind = LP_WIND_BARK;
    } else {
        t->stem = qlcg_lp_mix(t->leaf, dry_of(t->leaf, 0.45), 0.50);
        t->stem.wind = LP_WIND_BARK;
    }
    t->soil = has_tone(def, "soil") ? qlcg_pa_tone(def, "soil", 1.0)
                                    : qlcg_lp_deepen(t->stem, 0.55);
    t->dry = dry_of(t->leaf, 0.35 + 0.55 * s->dry);
    t->bloom = qlcg_pa_tone(def, "bloom", 1.0);
    t->rib = qlcg_lp_lighten(t->leaf, 0.12);
}

/* 两点间茎段 */
static void segment(LpBuilder *b, const double a[3], const double z[3],
                    double radius, double taper, int sides, LpRgb col, int mat) {
    qlcg_part_stem_mat(b, STEM_HERB, sides == 3 ? 0 : 1, a, z, radius, taper, 0.0, col, mat);
}

static void seg_rot(LpBuilder *b, const double a[3], const double z[3],
                    double radius, double taper, int sides, double rot,
                    LpRgb col, int mat) {
    qlcg_part_stem_mat(b, STEM_HERB, sides == 3 ? 0 : 1, a, z, radius, taper, rot, col, mat);
}

/* 弯曲叶片，可带中脉 */
static void fruit_site(const HerbCtx *c, const double at[3]) {
    HerbFruitSites *sites = c->fruit_sites;
    if (sites && sites->count < sizeof(sites->points) / sizeof(sites->points[0]))
        memcpy(sites->points[sites->count++], at, sizeof(sites->points[0]));
}

static void flower_on_stem(LpBuilder *b, const HerbCtx *c, const double at[3], double radius) {
    double sb[3] = { at[0], fmax(0.0, at[1] - radius * 0.08), at[2] };
    double st[3] = { at[0], at[1] + radius * 0.36, at[2] };
    segment(b, sb, st, radius * 0.14, 0.70, 5, c->t->stem, LP_MAT_BLOOM);
    qlcg_pa_flower_at(b, c->def, at, radius, c->rng);
}

/* 干叶散列挑选 */
static int pick_dry(int index, int stride, double amount) {
    double u = fmod((double)index * 0.6180339887 + (double)stride * 0.17 + 0.31, 1.0);
    return u < amount;
}

/* 叶色：干叶与常叶 */
static LpRgb leaf_col(const HerbCtx *c, int index, int stride) {
    if (pick_dry(index, stride, c->s->dry)) return c->t->dry;
    return (index % 2) ? c->t->leaf : c->t->dark;
}

/* 小穗 */
static void spikelet(LpBuilder *b, const double at[3], double bearing, double len,
                     LpRgb col, int mat) {
    for (int i = 0; i < 2; i++) {
        double length = len * (1.0 - .22 * (double)i);
        qlcg_part_leaf(b, LEAF_LANCE, 0, at, bearing + (double)i * .11, length, len * .20,
                       sin(.55 + .22 * (double)i) * length, 0.0, col, mat);
    }
}

/* 籽粒 */
static void grain(LpBuilder *b, const double at[3], double size, LpRgb col, int mat) {
    qlcg_part_fruit(b, FRUIT_GRAIN, 0, at, size, size * 0.72, size, 0.0, col, mat);
}

/* 花序主轴 */
static void rachis(LpBuilder *b, const double base[3], double height, double lean,
                   double radius, LpRgb col, int mat, double tip[3]) {
    double dir[3] = { lean, 1.0, lean * 0.6 };
    double len = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    dir[0] /= len; dir[1] /= len; dir[2] /= len;
    double embed = fmin(radius * 0.8, height * 0.15);
    double start[3] = {
        base[0] - dir[0] * embed,
        fmax(0.0, base[1] - dir[1] * embed),
        base[2] - dir[2] * embed
    };
    tip[0] = base[0] + dir[0] * height;
    tip[1] = base[1] + dir[1] * height;
    tip[2] = base[2] + dir[2] * height;
    qlcg_part_stem_mat(b, STEM_HERB, 0, start, tip, radius * .35, .50 / .35, .35, col, mat);
}

/* 花穗/果穗 */
static void build_head(LpBuilder *b, const HerbCtx *c, int form, const double origin[3],
                       double spread, double size, int bloom) {
    if (form == HERB_HEAD_NONE) return;
    if (!bloom && !c->s->seed_head) return;
    LpRgb col = bloom ? c->t->bloom : c->t->dry;
    int mat = bloom ? LP_MAT_BLOOM : LP_MAT_SOLID;
    double tip[3];
    double height = size * 2.6;
    if (form == HERB_HEAD_RACEME) height = size * 6.0;
    if (form == HERB_HEAD_CYME) height = size * 4.2;
    rachis(b, origin, height, 0.06, size * 0.18, c->t->stem, mat, tip);
    if (form == HERB_HEAD_SPIKE) {
        int rows = 8;
        for (int i = 0; i < rows; i++) {
            double t = (double)(i + 1) / (double)(rows + 1);
            double at[3] = { origin[0] + (tip[0] - origin[0]) * t,
                             origin[1] + (tip[1] - origin[1]) * t,
                             origin[2] + (tip[2] - origin[2]) * t };
            double side = (i % 2) ? 1.0 : -1.0;
            spikelet(b, at, side * 1.1, size, col, mat);
            if (i % 4 == 0) grain(b, at, size * 0.22, bloom ? c->t->bloom : c->t->dry, mat);
            if (i % 2 == 0) fruit_site(c, at);
        }
    } else if (form == HERB_HEAD_PANICLE) {
        int branches = 5;
        double ha = origin[0] * 11.3 + origin[2] * 7.9;
        for (int i = 0; i < branches; i++) {
            double t = (double)(i + 1) / (double)(branches + 1);
            double angle = (double)i * GOLDEN + 0.4 + ha;
            double blen = spread * (0.85 - 0.35 * t);
            double node[3] = { origin[0] + (tip[0] - origin[0]) * t,
                               origin[1] + (tip[1] - origin[1]) * t,
                               origin[2] + (tip[2] - origin[2]) * t };
            double end[3] = { node[0] + cos(angle) * blen,
                              node[1] + blen * 0.55 + size * 0.4,
                              node[2] + sin(angle) * blen };
            seg_rot(b, node, end, size * 0.09, 0.45, 5,
                    (double)i * 0.53 + origin[0] * 7.1 + origin[2] * 5.3, col, mat);
            fruit_site(c, end);
            for (int j = 0; j < 2; j++) {
                double u = 0.78 + 0.22 * j;
                double at[3] = { node[0] + (end[0] - node[0]) * u,
                                 node[1] + (end[1] - node[1]) * u,
                                 node[2] + (end[2] - node[2]) * u };
                spikelet(b, at, angle + (j == 0 ? -0.63 : 0.41) + (double)i * 0.17,
                         size * (j == 0 ? 0.92 : 0.78), col, mat);
            }
        }
        grain(b, tip, size * 0.24, bloom ? c->t->bloom : c->t->dry, mat);
    } else if (form == HERB_HEAD_RACEME) {
        int nodes = bloom ? 4 : 3;
        for (int i = 0; i < nodes; i++) {
            double t = (double)(i + 1) / (double)(nodes + 1);
            double at[3] = { origin[0] + (tip[0] - origin[0]) * t,
                             origin[1] + (tip[1] - origin[1]) * t,
                             origin[2] + (tip[2] - origin[2]) * t };
            double side = (i % 2) ? 1.0 : -1.0;
            double ped[3] = { at[0] + side * size * 0.30, at[1] + size * 0.16, at[2] };
            segment(b, at, ped, size * 0.06, 0.5, 3, c->t->stem, mat);
            fruit_site(c, ped);
            if (bloom) {
                flower_on_stem(b, c, ped, size * 0.62);
            } else {
                spikelet(b, ped, side * 1.2, size * 0.8, col, mat);
                grain(b, ped, size * 0.20, c->t->dry, mat);
            }
        }
    } else if (form == HERB_HEAD_CYME) {
        double anchor[3] = { origin[0] + (tip[0] - origin[0]) * 0.88,
                             origin[1] + (tip[1] - origin[1]) * 0.88,
                             origin[2] + (tip[2] - origin[2]) * 0.88 };
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * (TAU / 3.0) + 0.5;
            double at[3] = { tip[0] + cos(angle) * spread * 0.28,
                             tip[1] - spread * 0.16,
                             tip[2] + sin(angle) * spread * 0.28 };
            segment(b, anchor, at, size * 0.06, 0.5, 3, c->t->stem, mat);
            fruit_site(c, at);
            if (bloom) {
                flower_on_stem(b, c, at, size * 0.60);
            } else {
                spikelet(b, at, angle, size * 0.7, col, mat);
                grain(b, at, size * 0.20, c->t->dry, mat);
            }
        }
    } else if (form == HERB_HEAD_DIGITATE) {
        for (int i = 0; i < 4; i++) {
            double angle = 1.5707963 + ((double)i - 1.5) * 0.42;
            double dir[3] = { cos(angle) * 0.9, 0.55, sin(angle) * 0.9 };
            double dlen = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            dir[0] /= dlen; dir[1] /= dlen; dir[2] /= dlen;
            double blen = size * 3.4;
            double sb[3] = { tip[0] - dir[0] * size * 0.08, tip[1] - dir[1] * size * 0.08,
                             tip[2] - dir[2] * size * 0.08 };
            double se[3] = { tip[0] + dir[0] * blen, tip[1] + dir[1] * blen,
                             tip[2] + dir[2] * blen };
            segment(b, sb, se, size * 0.08, 0.45, 3, col, mat);
            for (int j = 1; j <= 4; j++) {
                double t = (double)j / 4.0;
                double at[3] = { tip[0] + dir[0] * blen * t,
                                 tip[1] + dir[1] * blen * t,
                                 tip[2] + dir[2] * blen * t };
                spikelet(b, at, angle + (j % 2 ? 0.9 : -0.9), size * 0.7, col, mat);
                if (bloom) grain(b, at, size * 0.18, c->t->bloom, LP_MAT_BLOOM);
            }
        }

    }
}

/* 果实网格 */
static void draw_fruit(LpBuilder *b, const PdDef *def, const double at[3], double radius, LpRng *rng) {
    double angle = TAU * qlcg_lp_rng_next(rng);
    double scale = .92 + .16 * qlcg_lp_rng_next(rng);
    for (int i = 2; i < 5; i++) qlcg_lp_rng_next(rng);
    qlcg_part_fruit(b, FRUIT_BERRY, 0, at, radius * scale, radius * .85, radius, angle,
                    qlcg_pa_tone(def, "fruit", 1.0), LP_MAT_FRUIT);
}

/* 丛生禾草 */
static void build_tussock(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.30, h * 0.07, 0.0, c->t->soil);
    int blades = qlcg_pa_js_round((double)c->p->blades * c->s->density);
    if (blades < 3) blades = 3;
    int sheaths = blades / 3;
    for (int i = 0; i < blades; i++) {
        double a_off = 0.07 * (double)(i % 11);
        double angle = (double)i * GOLDEN + a_off + (qlcg_lp_rng_next(c->rng) - 0.5) * 0.05;
        double ring = 0.18 + 0.82 * (double)(i % 4) / 3.0;
        double len = h * c->p->leaf_len * (0.72 + 0.38 * ring) * (0.85 + 0.25 * qlcg_lp_rng_next(c->rng));
        double wid = c->p->leaf_width * c->s->plump * (0.85 + 0.3 * qlcg_lp_rng_next(c->rng));
        double base[3] = { cos(angle) * sp * 0.22 * ring,
                           h * (0.018 + 0.008 * (double)(i % 6)),
                           sin(angle) * sp * 0.22 * ring };
        double rise = len * (0.92 - 0.38 * c->s->droop) * (1.04 - 0.10 * ring) * (1.08 - 0.05 * (double)(i % 5)) * c->p->arch;
        double drop = len * (0.10 + 1.05 * c->s->droop) * (0.95 + 0.03 * (double)(i % 7));
        qlcg_part_blade(b, base, angle, len, wid,
                        rise, drop, leaf_col(c, i, 1), c->t->rib, LP_MAT_SOLID);
        if (i < sheaths) {
            double sc = 0.52 + 0.05 * (double)(i % 3);
            double so[3] = { base[0] * sc, 0.0, base[2] * sc };
            double sh = h * (0.13 + 0.016 * (double)i);
            double top[3] = { so[0], so[1] + sh, so[2] };
            double width = sp * .11 * (1.0 + .12 * (2.0 * qlcg_lp_rng_next(c->rng) - 1.0));
            for (int j = 1; j < 4; j++) qlcg_lp_rng_next(c->rng);
            qlcg_part_stem(b, STEM_HERB, 4, so, top, width, .56 + .045 * (i % 4),
                           i * GOLDEN + .49, c->t->stem);
        }
    }
    for (int i = 0; i < c->s->sprout; i++) {
        double angle = (double)i * (TAU / (double)c->s->sprout) + 0.4;
        double pos[3] = { cos(angle) * sp * 0.10, h * 0.03, sin(angle) * sp * 0.10 };
        double top[3] = { pos[0], pos[1] + h * 0.20, pos[2] };
        qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.035, .32, 0.0, c->t->rib);
    }
    int tillers = 3 + qlcg_pa_js_round(3.0 * c->s->density);
    int winter_tillers = c->season == PD_SEASON_WINTER && !(c->s->frozen && c->s->standing);
    for (int i = 0; i < tillers; i++) {
        double angle = (double)i * (TAU / (double)tillers) + 0.2;
        double pos[3] = { cos(angle) * sp * 0.20, 0.0, sin(angle) * sp * 0.20 };
        double yaw = TAU * qlcg_lp_rng_next(c->rng);
        for (int j = 1; j < 10; j++) qlcg_lp_rng_next(c->rng);
        qlcg_part_root(b, ROOT_BASE, 1, pos, sp * .16, h * .10, yaw, c->t->stem);
        if (winter_tillers) {
            double top[3] = { pos[0], h * 0.10, pos[2] };
            fruit_site(c, top);
        }
    }
    if (c->s->frozen && c->s->standing) {
        int culms = 4 + qlcg_pa_js_round(3.0 * c->s->density);
        if (c->fruit_sites) culms++;
        for (int i = 0; i < culms; i++) {
            double angle = (double)i * GOLDEN + 0.2;
            double base[3] = { cos(angle) * sp * 0.16, 0.0, sin(angle) * sp * 0.16 };
            double tip[3] = { base[0] + cos(angle) * sp * 0.12,
                              h * (0.55 + 0.10 * (double)(i % 3)),
                              base[2] + sin(angle) * sp * 0.12 };
            segment(b, base, tip, h * 0.006, 0.30, 3, c->t->dry, LP_MAT_SOLID);
            fruit_site(c, tip);
        }
    }
    int heads = 1;
    if (c->s->density > 0.70) heads = 2;
    if (c->p->blades >= 12) heads = 3;
    if (c->s->dormant) heads = 0;
    int form = c->s->bloom ? c->p->bloom_form : c->p->fruit_form;
    if (form == HERB_HEAD_NONE) form = c->p->bloom_form;
    int has_head = (c->s->bloom || c->s->seed_head) && form != HERB_HEAD_NONE;
    if (!has_head && c->fruit_sites && c->season != PD_SEASON_WINTER) heads = 6;
    else if (!has_head) heads = 0;
    for (int i = 0; i < heads; i++) {
        double angle = (double)i * (TAU / (double)heads) + 0.35;
        double base[3] = { cos(angle) * sp * 0.10, h * 0.035, sin(angle) * sp * 0.10 };
        double top[3] = { cos(angle) * sp * 0.16, h * (0.72 + 0.04 * (i % 3)),
                          sin(angle) * sp * 0.16 };
        seg_rot(b, base, top, h * 0.008, 0.6, 5, (double)i * 0.61 + 0.59, c->t->stem, LP_MAT_SOLID);
        if (has_head) build_head(b, c, form, top, sp * 0.55, c->p->bloom_size, c->s->bloom);
        else fruit_site(c, top);
    }
}

/* 匍匐走茎 */
static void build_stolon(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    int runners = c->p->stems > 0 ? c->p->stems : 5;
    runners = 2 + qlcg_pa_js_round((double)(runners - 2) * (0.40 + 0.60 * c->s->density));
    if (c->s->dormant) runners = 2;
    int leaves_per = 1 + qlcg_pa_js_round(1.5 * c->s->density);
    for (int r = 0; r < runners; r++) {
        double angle = (double)r * (TAU / (double)runners) + 0.25;
        int nodes = c->s->dormant ? 2 : 2 + qlcg_pa_js_round(2.0 * c->s->density);
        double prev[3] = { 0.0, 0.0, 0.0 };
        for (int n = 1; n <= nodes; n++) {
            double t = (double)n / (double)nodes;
            double rad = sp * 0.95 * t;
            double na = angle + 0.08 * sin((double)n * 1.7);
            double next[3] = { cos(na) * rad, h * 0.05 * sin(t * 1.3), sin(na) * rad };
            seg_rot(b, prev, next, h * 0.016, 0.85, 5,
                    0.23 + (double)r * 0.83 + (double)n * 0.59, c->t->stem, LP_MAT_SOLID);
            if (!c->s->dormant) {
                for (int l = 0; l < leaves_per; l++) {
                    double ph = (double)r * 2.13 + (double)n * 1.37 + (double)l * 0.79;
                    double la = angle + ((double)l - 1.0) * 1.2 + TAU * 0.25 + 0.14 * sin(ph * 1.7);
                    double lb[3] = {
                        next[0] + cos(la) * h * 0.004,
                        next[1] + h * 0.0025 * (double)l,
                        next[2] + sin(la) * h * 0.004
                    };
                    double len = h * 0.34 * c->s->leaf_len * (0.8 + 0.3 * qlcg_lp_rng_next(c->rng));
                    double lr = len * (0.80 + 0.16 * cos(ph * 1.3)) * c->p->arch;
                    double ld = fmin(len * (0.18 + 0.65 * c->s->droop) * (1.0 + 0.10 * sin(ph * 1.9)),
                                     lr * 0.90 + lb[1] * 0.75);
                    qlcg_part_blade(b, lb, la, len, c->p->leaf_width * c->s->plump,
                        lr, ld, leaf_col(c, r * 4 + n, 3), c->t->rib, LP_MAT_SOLID);
                }
            }
            memcpy(prev, next, sizeof(next));
        }
        if ((c->s->bloom || c->s->seed_head) && (r % 2 == 0)) {
            double head[3] = { prev[0], prev[1] + h * 0.12, prev[2] };
            segment(b, prev, head, h * 0.014, 0.8, 3, c->t->stem, LP_MAT_SOLID);
            rachis(b, head, h * 0.20, 0.02, h * 0.012, c->t->stem, LP_MAT_SOLID, head);
            for (int d = 0; d < 4; d++) {
                double da = 1.5707963 + ((double)d - 1.5) * 0.40;
                double dir[3] = { cos(da) * 0.85, 0.5, sin(da) * 0.85 };
                double dl = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
                dir[0] /= dl; dir[1] /= dl; dir[2] /= dl;
                double blen = h * 0.16;
                double sb[3] = { head[0] - dir[0] * h * 0.01, head[1] - dir[1] * h * 0.01,
                                 head[2] - dir[2] * h * 0.01 };
                double se[3] = { head[0] + dir[0] * blen, head[1] + dir[1] * blen,
                                 head[2] + dir[2] * blen };
                segment(b, sb, se, h * 0.006, 0.45, 3, c->t->dry, LP_MAT_SOLID);
                for (int j = 1; j <= 3; j++) {
                    double at[3] = { head[0] + dir[0] * blen * (double)j / 3.0,
                                     head[1] + dir[1] * blen * (double)j / 3.0,
                                     head[2] + dir[2] * blen * (double)j / 3.0 };
                    spikelet(b, at, da + (j % 2 ? 0.8 : -0.8), h * 0.06,
                             c->t->bloom, LP_MAT_BLOOM);
                    if (j == 3) fruit_site(c, at);
                }
            }
        } else if (!c->s->bloom && !c->s->seed_head) fruit_site(c, prev);
        if (c->season == PD_SEASON_SPRING) {
            double pos[3] = { prev[0], prev[1] + h * 0.02, prev[2] };
            double top[3] = { pos[0], pos[1] + h * 0.14, pos[2] };
            qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.03, .32, 0.0, c->t->rib);
        }
    }
}

/* 蕨类 */
static void build_fern(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 2, origin, sp * 0.16, h * 0.10, 0.0, c->t->stem);
    int fronds = c->p->leaves + qlcg_pa_js_round(4.0 * c->s->density);
    if (c->s->dormant) fronds = 2;
    for (int f = 0; f < fronds; f++) {
        double angle = (double)f * GOLDEN + 0.3;
        double start[3] = { cos(angle) * sp * 0.12, h * 0.06, sin(angle) * sp * 0.12 };
        double reach = sp * (0.72 + 0.25 * qlcg_lp_rng_next(c->rng));
        double rise = h * (0.86 - 0.25 * c->s->droop) * c->p->arch;
        double tip[3] = { start[0] + cos(angle) * reach, start[1] + rise, start[2] + sin(angle) * reach };
        segment(b, start, tip, h * 0.018, 0.35, 3, c->t->stem, LP_MAT_SOLID);
        int pinnae = c->s->dormant ? 2 : 3 + (int)ceil(5.0 * c->s->density);
        for (int i = 0; i < pinnae; i++) {
            double denom = pinnae > 1 ? (double)(pinnae - 1) : 1.0;
            double t = 0.22 + 0.66 * (double)i / denom;
            double node[3] = { start[0] + (tip[0] - start[0]) * t,
                               start[1] + (tip[1] - start[1]) * t,
                               start[2] + (tip[2] - start[2]) * t };
            double plen = reach * (0.34 - 0.10 * t) * (0.8 + 0.3 * qlcg_lp_rng_next(c->rng));
            for (int side = -1; side <= 1; side += 2) {
                double dir = angle + side * 1.25 + (double)((f + i) % 3 - 1) * .04;
                double rv = 0.24 + (side > 0 ? 0.04 : -0.02) + 0.03 * (double)(i % 2);
                double dv = 0.30 + (side > 0 ? -0.02 : 0.03) + 0.03 * (double)(f % 2);
                qlcg_part_leaf(b, LEAF_LANCE, 0, node, dir, plen, plen * 0.34,
                       plen * rv, plen * dv, leaf_col(c, f * 7 + i * 2 + side, 5), LP_MAT_SOLID);
            }
        }
    }
    for (int i = 0; i < c->s->sprout; i++) {
        double angle = (double)i * (TAU / (double)c->s->sprout) + 1.1;
        double pos[3] = { cos(angle) * sp * 0.12, h * 0.05, sin(angle) * sp * 0.12 };
        double top[3] = { pos[0], pos[1] + h * 0.26, pos[2] };
        qlcg_part_stem(b, STEM_HERB, 1, pos, top, h * 0.05, .32, 0.0, c->t->rib);
    }
    if (c->fruit_sites) {
        double at[3] = { cos(0.3) * sp * 0.40, h * 0.45, sin(0.3) * sp * 0.40 };
        fruit_site(c, at);
    }
}

/* 直立草本 */
static void build_forb(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.15, h * 0.04, 0.0, c->t->stem);
    int stems = c->p->stems > 0 ? c->p->stems : 3;
    for (int s = 0; s < stems; s++) {
        double angle = (double)s * GOLDEN + 0.2;
        double base[3] = { cos(angle) * sp * 0.10, 0.0, sin(angle) * sp * 0.10 };
        double top[3] = { base[0] + cos(angle) * sp * 0.22,
                          h * (0.78 + 0.055 * (double)(s % 4)),
                          base[2] + sin(angle) * sp * 0.22 };
        segment(b, base, top, h * 0.014, 0.55, 4, c->t->stem, LP_MAT_SOLID);
        int nodes = c->s->dormant ? 1 : 1 + qlcg_pa_js_round(3.5 * c->s->density);
        for (int n = 0; n < nodes; n++) {
            double denom = nodes > 1 ? (double)(nodes - 1) : 1.0;
            double base_t = 0.31 + 0.045 * (double)(s % 3) + 0.52 * (double)n / denom;
            double len = h * 0.26 * c->s->leaf_len * (0.85 + 0.3 * qlcg_lp_rng_next(c->rng));
            for (int side = -1; side <= 1; side += 2) {
                double ph = (double)s * 2.31 + (double)n * 1.57 + (double)side * 0.41;
                double t = fmin(0.95, fmax(0.20, base_t + (double)side * 0.035));
                double node[3] = { base[0] + (top[0] - base[0]) * t,
                                   base[1] + (top[1] - base[1]) * t,
                                   base[2] + (top[2] - base[2]) * t };
                double dir = angle + side * (1.28 + 0.12 * (double)(s % 3)) + 0.14 * sin(ph);
                qlcg_part_leaf(b, LEAF_OVATE, 0, node, dir, len, c->p->leaf_width * c->s->plump,
                       len * (0.40 + 0.07 * (double)side + 0.05 * cos(ph * 1.3)) * c->p->arch, len * (0.25 + 0.5 * c->s->droop + 0.04 * sin(ph * 1.7)), leaf_col(c, s * 5 + n * 2 + side, 7), LP_MAT_SOLID);
            }
        }
        if (c->s->bloom) {
            flower_on_stem(b, c, top, c->p->bloom_size);
            fruit_site(c, top);
        } else if (c->s->seed_head) {
            double hub[3] = { base[0] + (top[0] - base[0]) * 0.96,
                              base[1] + (top[1] - base[1]) * 0.96,
                              base[2] + (top[2] - base[2]) * 0.96 };
            for (int f = 0; f < 3; f++) {
                double fa = angle + (double)f * 1.3;
                double fp[3] = { top[0] + cos(fa) * sp * 0.10, top[1] - h * 0.04, top[2] + sin(fa) * sp * 0.10 };
                segment(b, hub, fp, h * 0.008, 0.5, 3, c->t->stem, LP_MAT_SOLID);
                spikelet(b, fp, fa, h * 0.05, c->t->dry, LP_MAT_SOLID);
                fruit_site(c, fp);
            }
        } else fruit_site(c, top);
    }
}

/* 多刺灌木状草本 */
static void build_bramble(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    int canes = c->p->stems > 0 ? c->p->stems : 5;
    canes = 2 + qlcg_pa_js_round((double)(canes - 2) * (0.45 + 0.55 * c->s->density));
    int leaves_per = 1 + qlcg_pa_js_round(1.0 * c->s->density);
    for (int k = 0; k < canes; k++) {
        double angle = (double)k * GOLDEN + 0.15;
        double prev[3] = { 0.0, 0.0, 0.0 };
        int segs = c->s->dormant ? 2 : 3 + qlcg_pa_js_round(c->s->density);
        for (int s = 0; s < segs; s++) {
            double t = (double)(s + 1) / (double)segs;
            double dir = angle + ((s % 2) ? 1.0 : -1.0) * 1.02;
            double next[3] = { prev[0] + cos(dir) * sp * 0.34,
                               prev[1] + h * 0.30 * (1.0 - 0.12 * t) * (1.0 + 0.07 * (double)((k * 3 + s) % 5)),
                               prev[2] + sin(dir) * sp * 0.34 };
            seg_rot(b, prev, next, h * 0.018 * (1.0 - 0.35 * t), 0.6, 5,
                    (double)k * 0.47 + (double)s * 0.61 + 0.19,
                    s == 0 ? c->t->stem : c->t->dry, LP_MAT_SOLID);
            if (!c->s->dormant) {
                for (int l = 0; l < leaves_per; l++) {
                    double la = dir + ((double)l ? 1.0 : -1.0) * (1.18 + 0.07 * (double)(k % 3));
                    double len = h * 0.16 * c->s->leaf_len;
                    qlcg_part_leaf(b, LEAF_OVATE, 0, next, la, len, c->p->leaf_width * c->s->plump,
                       len * (0.28 + 0.05 * (double)((k + l) % 4)) * c->p->arch, len * (0.2 + 0.6 * c->s->droop), leaf_col(c, k * 6 + s * 2 + l, 9), LP_MAT_SOLID);
                }
            }
            double side_dir = dir + 1.5707963;
            double thorn[3] = { next[0] + cos(side_dir) * h * 0.035,
                                next[1] + h * 0.02,
                                next[2] + sin(side_dir) * h * 0.035 };
            seg_rot(b, next, thorn, h * 0.006, 0.05, 4, dir + (double)s * 0.53,
                    c->t->rib, LP_MAT_SOLID);
            memcpy(prev, next, sizeof(next));
        }
        if (c->s->bloom) {
            flower_on_stem(b, c, prev, c->p->bloom_size);
        }
        fruit_site(c, prev);
    }
}

/* 剑叶莲座 */
static void build_strap(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.20, h * 0.06, 0.0, c->t->soil);
    int leaves = qlcg_pa_js_round((double)c->p->blades * 2.20 * c->s->density);
    if (leaves < 3) leaves = 3;
    for (int i = 0; i < leaves; i++) {
        double ph = (double)i * 2.13 + 0.47;
        double angle = (double)i * GOLDEN + 0.09 * sin(ph);
        double layer = (double)(i % 3) / 2.0;
        double len = h * c->p->leaf_len * (1.02 - 0.22 * layer) * (0.9 + 0.15 * qlcg_lp_rng_next(c->rng));
        double wid = c->p->leaf_width * c->s->plump * (1.10 - 0.25 * layer);
        double ro = sp * (0.08 + 0.04 * (double)(i % 3));
        double base[3] = { cos(angle) * ro, h * (0.025 + 0.012 * (double)(i % 4)), sin(angle) * ro };
        double lift = (1.30 - 0.55 * layer + 0.14 * cos(ph * 1.37)) * (1.0 - 0.45 * c->s->droop) * c->p->arch;
        double drop = len * (0.10 + 0.55 * c->s->droop + 0.06 * sin(ph * 1.71));
        qlcg_part_blade(b, base, angle, len, wid,
                        len * lift, drop, leaf_col(c, i, 2), c->t->rib, LP_MAT_SOLID);
    }
    int form = c->s->bloom ? c->p->bloom_form : c->p->fruit_form;
    if ((c->s->bloom || c->s->seed_head) && form != HERB_HEAD_NONE) {
        double base[3] = { 0.0, h * 0.03, 0.0 };
        double top[3] = { 0.0, h * 0.55, 0.0 };
        segment(b, base, top, h * 0.013, 0.65, 4, c->t->stem, LP_MAT_SOLID);
        build_head(b, c, form, top, sp * 0.5, c->p->bloom_size, c->s->bloom);
    } else if (c->s->fruit && c->fruit_sites) {
        double base[3] = { 0.0, h * 0.03, 0.0 };
        double top[3] = { 0.0, h * 0.62, 0.0 };
        segment(b, base, top, h * 0.013, 0.65, 4, c->t->stem, LP_MAT_SOLID);
        for (int i = 0; i < 4; i++) {
            double t = 0.68 + 0.10 * (double)i;
            double ang = (double)i * GOLDEN;
            double at[3] = { 0.0, base[1] + (top[1] - base[1]) * t, 0.0 };
            double ped[3] = { cos(ang) * sp * 0.12, at[1] + h * 0.04, sin(ang) * sp * 0.12 };
            segment(b, at, ped, h * 0.007, 0.55, 3, c->t->stem, LP_MAT_SOLID);
            fruit_site(c, ped);
        }
    }
    if (c->season == PD_SEASON_SPRING) {
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * (TAU / 3.0) + 0.2;
            double pos[3] = { cos(angle) * sp * 0.12, h * 0.06, sin(angle) * sp * 0.12 };
            double top[3] = { pos[0], pos[1] + h * 0.22, pos[2] };
            qlcg_part_stem(b, STEM_HERB, 1, pos, top, sp * 0.06, .32, 0.0, c->t->rib);
        }
    } else if (c->season == PD_SEASON_AUTUMN) {
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.8 + 1.0;
            double base[3] = { cos(angle) * sp * 0.18, h * 0.05, sin(angle) * sp * 0.18 };
            double len = h * 0.70;
            qlcg_part_blade(b, base, angle, len, c->p->leaf_width * 0.9,
                        len * 0.40, len * 0.60, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
    }
}

/* 螺旋莲座 */
static void build_rosette(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.26, h * 0.10, 0.0, c->t->soil);
    int leaves = qlcg_pa_js_round((double)c->p->leaves * c->s->density);
    if (leaves < 5) leaves = 5;
    for (int i = 0; i < leaves; i++) {
        double angle = (double)i * GOLDEN;
        double layer = (double)(i % 4) / 3.0;
        double len = h * c->p->leaf_len * (1.05 - 0.30 * layer) * (0.88 + 0.20 * qlcg_lp_rng_next(c->rng));
        double wid = c->p->leaf_width * c->s->plump * (1.20 - 0.30 * layer);
        double base[3] = { cos(angle) * sp * 0.10, h * 0.05 + layer * h * 0.04, sin(angle) * sp * 0.10 };
        double lift = (1.05 - 0.55 * layer) * (1.0 - 0.50 * c->s->droop) * c->p->arch;
        qlcg_part_blade(b, base, angle, len * 1.12, wid,
                        len * lift + len * .035, len * (0.12 + 0.60 * c->s->droop), leaf_col(c, i, 4), c->t->rib, LP_MAT_SOLID);
    }
    int form = c->s->bloom ? c->p->bloom_form : c->p->fruit_form;
    if ((c->s->bloom || c->s->seed_head) && form != HERB_HEAD_NONE) {
        double base[3] = { 0.0, h * 0.05, 0.0 };
        double top[3] = { 0.0, h * 0.75, 0.0 };
        segment(b, base, top, h * 0.017, 0.65, 4, c->t->stem, LP_MAT_SOLID);
        build_head(b, c, form, top, sp * 0.55, c->p->bloom_size, c->s->bloom);
    } else if (c->s->fruit && c->fruit_sites) {
        double base[3] = { 0.0, h * 0.05, 0.0 };
        double top[3] = { 0.0, h * 0.72, 0.0 };
        segment(b, base, top, h * 0.017, 0.65, 4, c->t->stem, LP_MAT_SOLID);
        for (int i = 0; i < 5; i++) {
            double t = 0.62 + 0.09 * (double)i;
            double ang = (double)i * GOLDEN;
            double at[3] = { 0.0, base[1] + (top[1] - base[1]) * t, 0.0 };
            double ped[3] = { cos(ang) * sp * 0.13, at[1] + h * 0.04, sin(ang) * sp * 0.13 };
            segment(b, at, ped, h * 0.008, 0.55, 3, c->t->stem, LP_MAT_SOLID);
            fruit_site(c, ped);
        }
    }
    if (c->season == PD_SEASON_SPRING) {
        for (int i = 0; i < 3; i++) {
            double angle = (double)i * (TAU / 3.0) + 0.4;
            double pos[3] = { cos(angle) * sp * 0.10, h * 0.10, sin(angle) * sp * 0.10 };
            double top[3] = { pos[0], pos[1] + h * 0.20, pos[2] };
            qlcg_part_stem(b, STEM_HERB, 1, pos, top, sp * 0.07, .32, 0.0, c->t->rib);
        }
    } else if (c->season == PD_SEASON_AUTUMN) {
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.6 + 0.8;
            double base[3] = { cos(angle) * sp * 0.16, h * 0.06, sin(angle) * sp * 0.16 };
            double len = h * 0.55;
            qlcg_part_blade(b, base, angle, len, c->p->leaf_width * 0.9,
                        len * 0.35, len * 0.55, c->t->dry, NO_RIB, LP_MAT_SOLID);
        }
    }
}

/* 贴地叶状地衣 */
static void build_cushion(LpBuilder *b, const HerbCtx *c, int form) {
    static const int SECTORS[] = {36, 40, 34, 28};
    int simple = form == VEG_FORM_SIMPLE;
    int young = c->def->state == PD_STATE_SEEDLING;
    int dead = c->def->state == PD_STATE_WITHERED;
    int sectors = simple ? 12 : young ? 24 : c->season == PD_SEASON_NONE ? 40 : SECTORS[c->season];
    int bands = simple ? 2 : 6;
    double spread = c->sp * (young ? .42 : dead ? .68 : 1.0);
    double depth = spread * (dead ? .060 : .12) * c->p->plump;
    int cups = c->s->bloom && !simple && !young && !dead ? 5 : 0;
    /* 按预算裁剪叶状体径向扇区 */
    int max_sectors = ((simple ? 80 : 500) - 12*cups) / (2*bands + 1);
    if (sectors > max_sectors) sectors = max_sectors;
    double base[3] = {0.0, 0.0, 0.0};
    LpRgb thallus = qlcg_lp_mix(qlcg_lp_rgb(151, 159, 125), c->t->leaf, .20);
    thallus = qlcg_lp_mix(thallus, qlcg_lp_rgb(126, 111, 86), dead ? .75 : c->s->dry * .36);
    LpRgb rim = qlcg_lp_mix(thallus, qlcg_lp_rgb(211, 213, 181), .44);
    LpRgb underside = qlcg_lp_deepen(thallus, .30);
    qlcg_part_thallus(b, base, spread, depth, bands, sectors, c->p->cushion_lobes, cups, thallus, rim, underside);
    if (!simple && (c->s->frozen || young)) {
        double center[3] = {0.0, depth * .40, 0.0};
        qlcg_lp_socket(b, center, LP_SOCKET_SNOW_CANOPY);
    }
}

/* 肉质盐生草 */
static void build_suaeda(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.14, h * 0.04, 0.0, c->t->soil);
    int stems = c->p->stems > 0 ? c->p->stems : 4;
    for (int s = 0; s < stems; s++) {
        double angle = (double)s * GOLDEN + 0.2;
        double prev[3] = { cos(angle) * sp * 0.10, 0.0, sin(angle) * sp * 0.10 };
        int joints = c->s->dormant ? 2 : 2 + qlcg_pa_js_round(3.0 * c->s->density);
        for (int j = 0; j < joints; j++) {
            double t = (double)(j + 1) / (double)joints;
            double next[3] = { prev[0] + cos(angle) * sp * 0.10,
                               prev[1] + h * 0.86 / (double)joints,
                               prev[2] + sin(angle) * sp * 0.10 };
            double rad = h * 0.022 * c->s->plump * (1.0 - 0.10 * t);
            double start[3] = { prev[0], prev[1], prev[2] };
            if (j > 0) {
                double dx = next[0] - prev[0], dy = next[1] - prev[1], dz = next[2] - prev[2];
                double d = sqrt(dx * dx + dy * dy + dz * dz);
                double emb = fmin(rad * 0.4, h * 0.008);
                if (d > 1e-6) {
                    start[0] -= (dx / d) * emb;
                    start[1] -= (dy / d) * emb;
                    start[2] -= (dz / d) * emb;
                }
            }
            seg_rot(b, start, next, rad, 0.85, (s + j) % 2 ? 5 : 6,
                    (double)s * 0.19 + (double)j * 0.37,
                    pick_dry(s * 5 + j, 6, c->s->dry) ? c->t->dry : c->t->leaf, LP_MAT_SOLID);
            if (!c->s->dormant) {
                for (int l = -1; l <= 1; l += 2) {
                    double la = angle + (double)l * 1.2;
                    double len = h * 0.10 * c->s->leaf_len;
                    qlcg_part_leaf(b, LEAF_LANCE, 0, next, la, len, h * 0.012 * c->s->plump,
                       len * 0.30, len * 0.20, c->t->dark, LP_MAT_SOLID);
                }
            }
            if (j == joints - 1) {
                if (c->s->bloom || c->s->seed_head) {
                    for (int k = 0; k < 3; k++) {
                        double u = 1.0 - 0.30 * k;
                        double at[3] = { prev[0] + (next[0] - prev[0]) * u,
                                         prev[1] + (next[1] - prev[1]) * u,
                                         prev[2] + (next[2] - prev[2]) * u };
                        spikelet(b, at, angle + 1.57, h * 0.055,
                                 c->s->bloom ? c->t->bloom : c->t->dry,
                                 c->s->bloom ? LP_MAT_BLOOM : LP_MAT_SOLID);
                        fruit_site(c, at);
                    }
                } else fruit_site(c, next);
            }
            memcpy(prev, next, sizeof(next));
        }
    }
}

/* 关节肉质茎 */
static void build_salicornia(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.20, h * 0.04, 0.0, c->t->soil);
    int stems = c->p->stems > 0 ? c->p->stems : 5;
    for (int s = 0; s < stems; s++) {
        double angle = (double)s * GOLDEN + 0.3;
        double pts[10][3];
        pts[0][0] = cos(angle) * sp * 0.14;
        pts[0][1] = 0.0;
        pts[0][2] = sin(angle) * sp * 0.14;
        int joints = c->s->dormant ? 2 : 2 + (int)ceil(3.0 * c->s->density);
        if (joints > 9) joints = 9;
        double jh = h * 0.80 / (double)joints;
        for (int j = 0; j < joints; j++) {
            double rad = h * 0.028 * c->s->plump * (1.0 - 0.08 * (double)j);
            double prev[3] = { pts[j][0], pts[j][1], pts[j][2] };
            double next[3] = { prev[0] + cos(angle) * sp * 0.035,
                               prev[1] + jh,
                               prev[2] + sin(angle) * sp * 0.035 };
            double start[3] = { prev[0], prev[1], prev[2] };
            if (j > 0) {
                double dx = next[0] - prev[0], dy = next[1] - prev[1], dz = next[2] - prev[2];
                double d = sqrt(dx * dx + dy * dy + dz * dz);
                double emb = fmin(rad * 0.4, h * 0.008);
                if (d > 1e-6) {
                    start[0] -= (dx / d) * emb;
                    start[1] -= (dy / d) * emb;
                    start[2] -= (dz / d) * emb;
                }
            }
            LpRgb col = pick_dry(s * 5 + j, 8, c->s->dry) ? c->t->dry : c->t->leaf;
            seg_rot(b, start, next, rad, 0.88, (s + j) % 2 ? 5 : 6,
                    (double)s * 0.21 + (double)j * 0.43, col, LP_MAT_SOLID);
            memcpy(pts[j + 1], next, sizeof(next));
            if (s == 0 && j == joints - 1 && (c->s->bloom || c->s->seed_head)) {
                int form = c->s->bloom ? c->p->bloom_form : c->p->fruit_form;
                build_head(b, c, form, next, sp * 0.20, h * 0.06, c->s->bloom);
            }
            if (j == joints - 1) fruit_site(c, next);
            if (!c->s->dormant) {
                double mid[3] = { (prev[0] + next[0]) * 0.5, (prev[1] + next[1]) * 0.5,
                                  (prev[2] + next[2]) * 0.5 };
                for (int l = -1; l <= 1; l += 2) {
                    double la = angle + (double)l * 1.35;
                    double len = h * 0.09;
                    qlcg_part_leaf(b, LEAF_NEEDLE, 0, mid, la, len, h * 0.010,
                       len * 0.25, len * 0.18, c->t->dark, LP_MAT_SOLID);
                }
            }
        }
        int mid_j = joints / 2;
        if (c->s->frozen && c->s->standing) {
            for (int t = 0; t < 2; t++) {
                double ta = angle + ((double)t ? 1.0 : -1.0) * 1.1;
                double base2[3] = { pts[mid_j][0], pts[mid_j][1], pts[mid_j][2] };
                double tip2[3] = { base2[0] + cos(ta) * sp * 0.12,
                                   base2[1] + h * 0.16, base2[2] + sin(ta) * sp * 0.12 };
                segment(b, base2, tip2, h * 0.008, 0.25, 3, c->t->dry, LP_MAT_SOLID);
            }
        }
        if (c->season == PD_SEASON_AUTUMN) {
            for (int t = 0; t < 2; t++) {
                double ta = angle + ((double)t ? 1.0 : -1.0) * 1.2;
                double lb[3] = { pts[mid_j][0], pts[mid_j][1], pts[mid_j][2] };
                double len = h * 0.14;
                qlcg_part_leaf(b, LEAF_NEEDLE, 0, lb, ta, len, h * 0.014,
                       len * 0.30, len * 0.50, c->t->dry, LP_MAT_SOLID);
            }
        }
    }
}

/* 幼苗 */
static void build_seedling(LpBuilder *b, const HerbCtx *c) {
    double h = c->h * 0.30;
    double root[3] = { 0.0, 0.0, 0.0 };
    double crown[3] = { 0.0, h * 0.42, 0.0 };
    segment(b, root, crown, fmax(h * 0.035, 0.003), 0.7, 4, c->t->stem, LP_MAT_SOLID);
    double r0 = fmax(h * 0.015, 0.0025);
    for (int i = 0; i < 4; i++) {
        double angle = (double)i * GOLDEN + 0.24 * (double)(i == 3 ? 1 : (i % 2 ? -1 : 0));
        double base[3] = { cos(angle) * r0, h * (0.10 + 0.055 * (double)i), sin(angle) * r0 };
        double len = h * (0.55 + 0.15 * (double)(i % 2));
        qlcg_part_blade(b, base, angle, len, c->p->leaf_width * 0.7,
                        len * (0.62 + 0.09 * (double)i) * c->p->arch, len * 0.30, i % 2 ? c->t->leaf : c->t->dark, c->t->rib, LP_MAT_SOLID);
    }
    if (qlcg_pa_has_snow_target(c->def, "canopy") ||
        qlcg_pa_has_snow_target(c->def, "top")) {
        double at[3] = { 0.0, h * 0.55, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_CANOPY);
    }
}

/* 干枯株 */
static void build_withered(LpBuilder *b, const HerbCtx *c) {
    double h = c->h, sp = c->sp;
    LpRgb dry = qlcg_pa_tone(c->def, "withered", 1.0);
    LpRgb dry_dark = qlcg_pa_tone(c->def, "witheredDark", 1.0);
    LpRgb stem = qlcg_pa_tone(c->def, "witheredStem", 1.0);
    double origin[3] = { 0.0, 0.0, 0.0 };
    qlcg_part_root(b, ROOT_BASE, 0, origin, sp * 0.26, h * 0.05, 0.0, stem);
    int stems = c->p->stems > 0 ? c->p->stems : 5;
    if (stems > 7) stems = 7;
    for (int s = 0; s < stems; s++) {
        double angle = (double)s * GOLDEN + 0.15;
        double base[3] = { cos(angle) * sp * 0.15, 0.0, sin(angle) * sp * 0.15 };
        double len = h * (0.30 + 0.35 * qlcg_lp_rng_next(c->rng));
        double tip[3] = { base[0] + cos(angle) * len * 0.30,
                          base[1] + len * 0.86, base[2] + sin(angle) * len * 0.30 };
        segment(b, base, tip, h * 0.013, 0.3, 4, (s % 2) ? stem : dry_dark, LP_MAT_SOLID);
        int twigs = c->p->habit == HERB_BRAMBLE ? 3 : 1;
        for (int t = 0; t < twigs; t++) {
            double ta = angle + ((double)t - 0.5) * 1.4;
            double tl = len * 0.35;
            double tw[3] = { tip[0] + cos(ta) * tl * 0.7, tip[1] + tl * 0.35, tip[2] + sin(ta) * tl * 0.7 };
            segment(b, tip, tw, h * 0.007, 0.2, 3, dry_dark, LP_MAT_SOLID);
            if (t == 0) {
                double dl = len * 0.5;
                qlcg_part_blade(b, tw, ta, dl, sp * 0.03,
                        dl * 0.10, dl * 0.75, dry, NO_RIB, LP_MAT_SOLID);
            }
        }
    }
    if (c->p->habit == HERB_ROSETTE) {
        double at[3] = { 0.0, h * 0.10, 0.0 };
        qlcg_part_root(b, ROOT_BASE, 2, at, sp * .40, h * .16, 0.0, dry_dark);
    }
}

/* 挂点：雪与果 */
static void add_sockets(LpBuilder *b, const HerbCtx *c) {
    const PdDef *def = c->def;
    if (c->s->frozen && qlcg_pa_wants_snow_on(def, "ground")) {
        double at[3] = { 0.0, 0.02, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_GROUND);
    }
    if (c->s->frozen && (qlcg_pa_wants_snow_on(def, "canopy") ||
                         qlcg_pa_wants_snow_on(def, "top"))) {
        double at[3] = { 0.0, c->h * 0.82, 0.0 };
        qlcg_lp_socket(b, at, LP_SOCKET_SNOW_CANOPY);
    }
    if (!def->fruit) return;
    int requested = qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 0));
    int count = qlcg_pa_fruit_count_for(def, requested, 3);
    double size = c->p->fruit_size > 0 ? c->p->fruit_size : c->h * 0.05;
    if (!c->fruit_sites || c->fruit_sites->count == 0) {
        double ctr[3] = { 0.0, c->h * 0.72, 0.0 };
        qlcg_pa_fruit_layout(b, def, ctr, c->sp * 0.55, count, c->rng, size, 1, NULL);
        if (c->s->fruit) {
            LpRng layout = *c->rng;
            qlcg_pa_fruit_layout(b, def, ctr, c->sp * 0.55, count, &layout, size, 0, draw_fruit);
        }
        return;
    }
    int available = c->fruit_sites->count;
    if (count > available) count = available;
    double explicit_size = qlcg_pa_pnum(def, "fruitRadius", 0.0);
    double radius = explicit_size > 0.0 ? qlcg_pa_clampd(explicit_size, 0.02, 0.5)
                                      : qlcg_pa_clampd(size, 0.035, 0.24);
    for (int i = 0; i < count; i++) {
        int site = (2 * i + 1) * available / (2 * count);
        const double *at = c->fruit_sites->points[site];
        qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
        if (c->s->fruit) draw_fruit(b, def, at, radius, c->rng);
    }
}

/* 草本模型统一入口 */
void qlcg_pa_build_herb(LpBuilder *b, const PdDef *def, int season, int form,
                        const HerbProfile *profile) {
    HerbProfile current = *profile;
    double branches = qlcg_pa_pnum(def, "formulaBranchFactor", 1);
    double leaves = qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    current.stems = qlcg_pa_js_round(current.stems * branches);
    current.blades = qlcg_pa_js_round(current.blades * leaves);
    current.leaves = qlcg_pa_js_round(current.leaves * leaves);
    current.leaf_len *= qlcg_pa_pnum(def, "formulaBranchReach", 1);
    current.bloom_size *= qlcg_pa_pnum(def, "formulaFlowerFactor", 1);
    current.fruit_size *= qlcg_pa_pnum(def, "formulaFruitFactor", 1);
    const HerbProfile *p = &current;
    HerbSeason s = season_of(def, season, p);
    HerbTone t;
    tones_of(def, &s, &t);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    HerbFruitSites fruit_sites = {0};
    double species_h = qlcg_pa_pnum(def, "height", 0.6);
    double species_sp = qlcg_pa_pnum(def, "spread", species_h * 0.45);
    HerbCtx c;
    c.def = def;
    c.p = p;
    c.s = &s;
    c.t = &t;
    c.rng = &rng;
    c.fruit_sites = def->fruit ? &fruit_sites : NULL;
    c.season = season;
    c.h = fmax(0.08, species_h) * s.height;
    c.sp = fmax(0.05, species_sp) * s.spread;
    c.h *= p->height_scale > 0 ? p->height_scale : 1.0;
    c.sp *= p->spread_scale > 0 ? p->spread_scale : 1.0;
    if (def->state == PD_STATE_SUBADULT) {
        c.h *= 0.74;
        c.sp *= 0.78;
    }
    if (p->habit == HERB_CUSHION) {
        build_cushion(b, &c, form);
        return;
    }
    if (def->state == PD_STATE_WITHERED) {
        build_withered(b, &c);
        return;
    }
    if (def->state == PD_STATE_SEEDLING) {
        build_seedling(b, &c);
        return;
    }
    int grass_like = p->habit == HERB_TUSSOCK || p->habit == HERB_STOLON ||
                     p->habit == HERB_FERN || p->habit == HERB_FORB ||
                     p->habit == HERB_BRAMBLE || p->habit == HERB_SUAEDA ||
                     p->habit == HERB_SALICORNIA;
    if (s.dormant && grass_like) {
        double spread = fmin(c.sp * 0.28, c.h * 0.40);
        double mound[3] = { 0.0, 0.0, 0.0 };
        LpRgb mud = qlcg_lp_mix(t.dry, t.stem, 0.30);
        qlcg_part_root(b, ROOT_BASE, 1, mound, spread, c.h * .30, 0.0, mud);
        int stubs = 4 + qlcg_pa_js_round(c.sp * 3.0);
        if (stubs > 7) stubs = 7;
        for (int i = 0; i < stubs; i++) {
            double angle = (double)i * (TAU / (double)stubs) + 0.3;
            double len = c.h * (0.24 + 0.22 * qlcg_lp_rng_next(&rng));
            double base[3] = { cos(angle) * spread * 0.45, c.h * 0.03, sin(angle) * spread * 0.45 };
            double tip[3] = { base[0] + cos(angle) * len * 0.25, base[1] + len, base[2] + sin(angle) * len * 0.25 };
            segment(b, base, tip, c.h * 0.010, 0.25, 3, t.dry, LP_MAT_SOLID);
            fruit_site(&c, tip);
        }
        for (int i = 0; i < 2; i++) {
            double angle = (double)i * 2.5 + 0.8;
            double base[3] = { cos(angle) * spread * 0.6, c.h * 0.03, sin(angle) * spread * 0.6 };
            double len = c.h * 0.28;
            qlcg_part_blade(b, base, angle, len, c.p->leaf_width * 1.2,
                        len * 0.15, len * 0.85, t.dry, NO_RIB, LP_MAT_SOLID);
        }
        add_sockets(b, &c);
        return;
    }
    switch (p->habit) {
    case HERB_STOLON: build_stolon(b, &c); break;
    case HERB_FERN: build_fern(b, &c); break;
    case HERB_FORB: build_forb(b, &c); break;
    case HERB_BRAMBLE: build_bramble(b, &c); break;
    case HERB_STRAP: build_strap(b, &c); break;
    case HERB_ROSETTE: build_rosette(b, &c); break;
    case HERB_SUAEDA: build_suaeda(b, &c); break;
    case HERB_SALICORNIA: build_salicornia(b, &c); break;
    case HERB_TUSSOCK:
    default: build_tussock(b, &c); break;
    }
    add_sockets(b, &c);
}
