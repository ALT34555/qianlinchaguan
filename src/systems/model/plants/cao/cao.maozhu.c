/* cao.maozhu */

#include "cao_model.h"
#include "systems/model/plants/bamboo_growth.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(cao, maozhu, BAMBOO, EVERGREEN, 4, 7, FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static LpRgb pick_color(const PdDict *pal, const char *k1, const char *k2, const char *fallback) {
    const char *v = k1 ? pd_str(pal, k1, NULL) : NULL;
    if (!v && k2) v = pd_str(pal, k2, NULL);
    if (!v) v = fallback;
    return qlcg_lp_hex(v, 255, 0, 255);
}

/* 毛竹季节结构量 */
typedef struct {
    double height, density, leaf, dry;
    int shoots, frozen;
} BambooSeason;

typedef struct {
    double height_scale, spread_scale, leaf_scale;
    int culm_delta;
} BambooShape;

/* 毛竹按耐性 tag 推四季 */
static BambooSeason bamboo_season(const PdDef *def, int season) {
    int cold = 2;
    char tag[16];
    for (int i = 0; i < 4; i++) {
        snprintf(tag, sizeof(tag), "naihan_%d", i);
        if (qlcg_pa_tag_has(def, tag)) { cold = i; break; }
    }
    double chill = (3.0 - (double)cold) / 3.0;
    double win = 1.0 - chill;
    BambooSeason s = { 1.0, 1.0, 1.0, 0.02, 0, 0 };
    if (season == PD_SEASON_SPRING) {
        s.height = 0.74; s.density = 0.55; s.leaf = 0.86; s.dry = 0.05; s.shoots = 3;
    } else if (season == PD_SEASON_SUMMER) {
        s.height = 1.00; s.density = 1.00; s.leaf = 1.00; s.dry = 0.02;
    } else if (season == PD_SEASON_AUTUMN) {
        s.height = 0.98; s.density = 0.82; s.leaf = 0.94; s.dry = 0.30;
    } else if (season == PD_SEASON_WINTER) {
        double keep = 0.55 * (1.0 - 0.35 * win);
        const char *c = def->climate ? def->climate : "subtropical";
        s.height = 0.95; s.density = keep; s.leaf = 0.72; s.dry = 0.55 + 0.25 * win;
        s.frozen = !strcmp(c, "cold") || !strcmp(c, "temperate");
    }
    return s;
}

static void build_simple(LpBuilder *b, const PdDef *def, const BambooShape *shape) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1.0)));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", qlcg_pa_pnum(def, "spread", h * 0.3)));
    h *= shape->height_scale;
    r *= shape->spread_scale;

    LpRgb leaf = qlcg_lp_wind_color(pick_color(&def->palette, "foliage", "waterweed", "#50843b"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(pick_color(&def->palette, "bark", "barkLight", "#725338"), LP_WIND_BARK);

    double c1[3] = { 0, 0, 0 };
    double tree_top[3] = { 0, h * .5, 0 };
    qlcg_part_stem(b, STEM_TRUNK, 1, c1, tree_top, h * .04, 1.0, 0.0, bark);
    double c2[3] = { 0, h * 0.28, 0 };
    qlcg_part_crown(b, CROWN_TREE, 0, c2, r, h * .72, r, 0.0, leaf);
    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double c3[3] = { 0, h * 0.62, 0 };
        qlcg_lp_socket(b, c3, LP_SOCKET_SNOW_CANOPY);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, const BambooShape *shape) {
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);
    LpRng *rand = &rng;
    BambooSeason bs = bamboo_season(def, season);
    double height = qlcg_pa_pnum(def, "height", 6.0) * bs.height;
    int culms = qlcg_pa_js_round(qlcg_pa_pnum(def, "culms", 4.0)) + shape->culm_delta;
    if (culms < 2) culms = 2;
    double culm_r = qlcg_pa_pnum(def, "trunkRadius", height * 0.022);
    if (culm_r < 0.04) culm_r = 0.04;
    double spread = qlcg_pa_pnum(def, "spread", height * 0.16);
    double node_step = qlcg_pa_pnum(def, "nodeStep", height * 0.18);
    if (node_step < 0.35) node_step = 0.35;
    int blades = qlcg_pa_js_round(qlcg_pa_pnum(def, "blades", 12.0) * 5.0 * bs.density);
    if (blades < 2) blades = 2;
    double leaf_len = qlcg_pa_pnum(def, "frondLength", height * 0.16) * bs.leaf;
    height *= shape->height_scale;
    spread *= shape->spread_scale;
    leaf_len *= shape->leaf_scale;
    LpRgb stem = qlcg_pa_tone(def, "bambooCulm", 1.0);
    LpRgb node = qlcg_pa_deepen(stem, 0.3);
    LpRgb leaf = qlcg_pa_tone(def, "bamboo", 1.0);
    LpRgb leaf_dark = qlcg_pa_tone(def, "foliageDeep", 1.0);
    if (bs.dry > 0.01) {
        LpRgb straw = qlcg_lp_rgb(163.0, 133.0, 72.0);
        double t = bs.dry * 0.80;
        leaf = qlcg_lp_deepen(qlcg_lp_mix(leaf, straw, t), 0.16 * bs.dry);
        leaf_dark = qlcg_lp_deepen(qlcg_lp_mix(leaf_dark, straw, t), 0.16 * bs.dry);
    }
    int sides = qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "sides", 5.0), 3.0, 6.0));
    double jitter = qlcg_pa_pnum(def, "jitter", 0.1);

    const BambooGrowth growth = {
        .height = height, .spread = spread, .culm_radius = culm_r, .node_step = node_step,
        .leaf_length = leaf_len, .lean = qlcg_pa_pnum(def, "lean", 0.08), .jitter = jitter,
        .culms = culms, .blades = blades, .sides = sides,
        .stem = stem, .node = node, .leaf = leaf, .leaf_dark = leaf_dark,
    };
    BambooTwig *twigs = malloc((size_t)culms * BAMBOO_TWIGS_PER_CULM * sizeof(*twigs));
    int twig_count = qlcg_pa_bamboo_culms(b, &growth, rand, twigs, NULL);
    for (int i = 0; i < 2; i++) {
        double a = (double)i * PI + qlcg_lp_rng_next(rand) * 1.2;
        double rad = spread * (0.42 + qlcg_lp_rng_next(rand) * 0.48);
        double sc[3] = { cos(a) * rad, 0, sin(a) * rad };
        double width = culm_r * .9 * (.8 + .4 * qlcg_lp_rng_next(rand));
        for (int j = 1; j < 4; j++) qlcg_lp_rng_next(rand);
        double shoot_tip[3] = { sc[0], sc[1] + height * .07, sc[2] };
        qlcg_part_stem(b, STEM_HERB, 1, sc, shoot_tip, width, 0.0, a, stem);
    }
    if (def->bloom && twig_count > 0) {
        int sparse = qlcg_pa_js_round(qlcg_pa_pnum(def, "bloomCount", 2.0));
        if (sparse < 1) sparse = 1;
        double fr = leaf_len * 0.24;
        int support_period = twig_count / (twig_count % 3 == 0 ? 3 : 1);
        for (int i = 0; i < sparse; i++) {
            const BambooTwig *tw = &twigs[(i * 3 + 1) % twig_count];
            double fpos[3] = { tw->base[0] + tw->dir[0] * tw->len * 0.88,
                               tw->base[1] + tw->dir[1] * tw->len * 0.88,
                               tw->base[2] + tw->dir[2] * tw->len * 0.88 };
            double fbot[3] = { fpos[0], fpos[1] - fr * 0.05, fpos[2] };
            double up[3] = { 0.0, 1.0, 0.0 };
            if (i < support_period) {
                double tip[3] = { fbot[0] + up[0] * fr * .41, fbot[1] + up[1] * fr * .41,
                                  fbot[2] + up[2] * fr * .41 };
                qlcg_part_stem(b, STEM_HERB, 0, fbot, tip, fmax(.008, fr * .08), .5, 0.0, node);
            }
            qlcg_pa_flower_at(b, def, fpos, fr, rand);
        }
    }
    if (def->state == PD_STATE_FRUITING && twig_count) {
        int sites = qlcg_pa_fruit_count_for(def, qlcg_pa_js_round(qlcg_pa_pnum(def, "fruitCount", 4)), 4);
        if (sites > twig_count) sites = twig_count;
        LpRgb grain = qlcg_pa_tone(def, "cropGold", 1);
        double length = leaf_len * .115;
        for (int i = 0; i < sites; i++) {
            const BambooTwig *twig = &twigs[i * twig_count / sites];
            double at[3], end[3];
            for (int k = 0; k < 3; ++k) at[k] = twig->base[k] + twig->dir[k] * twig->len;
            end[0] = at[0] + cos(twig->angle) * length * .4;
            end[1] = at[1] - length;
            end[2] = at[2] + sin(twig->angle) * length * .4;
            qlcg_part_stem(b, STEM_HERB, 0, at, end, length * .07, .5, twig->angle, node);
            qlcg_part_fruit(b, FRUIT_GRAIN, 0, end, length * .22, length * .56, length * .19,
                            twig->angle, grain, LP_MAT_FRUIT);
            qlcg_lp_socket(b, end, LP_SOCKET_FRUIT);
        }
    }
    for (int i = 0; i < bs.shoots; i++) {
        double a = (double)i * GOLDEN + 0.4;
        double rad = spread * (0.55 + 0.22 * (double)i);
        double pos[3] = { cos(a) * rad, 0.0, sin(a) * rad };
        LpRgb shoot = qlcg_lp_mix(stem, leaf, .55);
        double width = culm_r * 1.6 * (.92 + .16 * qlcg_lp_rng_next(rand));
        for (int j = 1; j < 5; j++) qlcg_lp_rng_next(rand);
        double shoot_tip[3] = { pos[0], pos[1] + height * (.09 + .03 * i), pos[2] };
        qlcg_part_stem(b, STEM_HERB, 1, pos, shoot_tip, width, 0.0, a, shoot);
    }
    free(twigs);
    if (bs.frozen) {
        if (qlcg_pa_has_snow_target(def, "canopy")) {
            double sc[3] = { 0, height * 0.72, 0 };
            qlcg_lp_socket(b, sc, LP_SOCKET_SNOW_CANOPY);
        }
        if (qlcg_pa_has_snow_target(def, "ground")) {
            double gc[3] = { 0, 0.02, 0 };
            qlcg_lp_socket(b, gc, LP_SOCKET_SNOW_GROUND);
        }
    }
}

static void build_seedling(LpBuilder *b, const PdDef *def, const BambooShape *shape) {
    double snow_at[3];
    qlcg_pa_bamboo_seedling(b, def, shape->height_scale, shape->leaf_scale, snow_at);
    if (qlcg_pa_has_snow_target(def, "canopy"))
        qlcg_lp_socket(b, snow_at, LP_SOCKET_SNOW_CANOPY);
}

void qlcg_plant_cao_maozhu(LpBuilder *b, const PdDef *def, int season, int form) {
    BambooShape shape = {1.0, 1.0, 1.0, 0};
    switch (qlcg_pa_herb_shape(def)) {
    case HERB_SHAPE_A: shape = (BambooShape){1.17, 0.74, 0.85, -1}; break;
    case HERB_SHAPE_B: shape = (BambooShape){0.86, 1.32, 1.16, 1}; break;
    }
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, &shape);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: build_seedling(b, def, &shape); break;
        case PD_STATE_WITHERED:
            qlcg_pa_bamboo_withered(b, def, shape.height_scale, shape.spread_scale, shape.culm_delta);
            break;
        default: build_adult(b, def, season, &shape); break;
    }
}
