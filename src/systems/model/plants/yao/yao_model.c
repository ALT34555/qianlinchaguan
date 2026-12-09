#include "yao_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>

YaoPlant qlcg_pa_yao_plant(const PdDef *def, int season, int form, int bloom_season) {
    static const double height[] = {.79, 1, .93, .54};
    static const double foliage[] = {.84, 1, .87, .62};
    static const double shape_height[] = {1, 1.13, .84};
    static const double shape_spread[] = {1, .86, 1.22};
    unsigned shape = qlcg_pa_shape_variant(def);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed);

    YaoPlant p = {0};
    p.simple = form == VEG_FORM_SIMPLE;
    p.seedling = def->state == PD_STATE_SEEDLING;
    p.bloom = def->state == PD_STATE_FLOWERING ||
              (def->state == PD_STATE_NORMAL && season == bloom_season);
    p.fruit = def->state == PD_STATE_FRUITING ||
              (def->state == PD_STATE_NORMAL && season == PD_SEASON_AUTUMN && !p.bloom);
    p.dry = def->state == PD_STATE_WITHERED ||
            (def->state == PD_STATE_NORMAL && season == PD_SEASON_WINTER);
    p.height = qlcg_pa_pnum(def, "height", .7) * shape_height[shape] * (season == PD_SEASON_NONE ? 1.0 : height[season]);
    p.spread = qlcg_pa_pnum(def, "spread", .35) * shape_spread[shape];
    p.phase = qlcg_lp_rng_next(&rng) * TAU + shape * .67 + qlcg_pa_pnum(def, "formulaPhase", 0);
    p.leaf_scale = (season == PD_SEASON_NONE ? 1.0 : foliage[season]) * qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    if (def->state == PD_STATE_WITHERED) {
        p.height *= .74;
        p.spread *= .59;
    }
    if (p.dry) {
        p.leaf = qlcg_lp_wind_color(qlcg_lp_hex(pd_str(&def->palette, "withered", "#8F7548"), 143, 117, 72), LP_WIND_LEAF);
        p.shade = qlcg_lp_wind_color(qlcg_lp_hex(pd_str(&def->palette, "witheredDark", "#6A5232"), 106, 82, 50), LP_WIND_LEAF);
        p.stem = qlcg_lp_wind_color(qlcg_lp_hex(pd_str(&def->palette, "witheredStem", "#A08E6A"), 160, 142, 106), LP_WIND_BARK);
    } else {
        p.leaf = qlcg_pa_tone(def, "foliage", 1);
        p.shade = qlcg_pa_tone(def, "foliageDark", 1);
        p.stem = qlcg_pa_tone(def, "barkLight", 1);
    }
    return p;
}

void qlcg_pa_yao_twig(LpBuilder *b, const double from[3], const double to[3],
                      double radius, LpRgb color) {
    qlcg_part_stem(b, STEM_HERB, 7, from, to, radius, 0, 0, color);
}

void qlcg_pa_yao_berry(LpBuilder *b, const double at[3], double radius,
                       double aspect, LpRgb color) {
    qlcg_part_fruit(b, FRUIT_BERRY, 0, at, radius, radius*aspect, radius, 0, color, LP_MAT_FRUIT);
    qlcg_lp_socket(b, at, LP_SOCKET_FRUIT);
}

void qlcg_pa_yao_flower(LpBuilder *b, const double at[3], double a, int count,
                        double length, double width, double pitch, LpRgb color) {
    unsigned first = b->plant_instance_count;
    for (int i = 0; i < count; i++)
        qlcg_part_leaf(b, LEAF_OBOVATE, 0, at, a + TAU*i/count, length, width,
                       length*sin(pitch + .12*(i % 2)), 0,
                       qlcg_lp_lighten(color, .07*(i % 2)), LP_MAT_BLOOM);
    qlcg_lp_flower_group(b, first);
}
