/* shu.longnao */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, longnao, WIDE_TREE, EVERGREEN, 7, 3, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.14, 0.80, 1.16, -1},
    {0.91, 1.22, 0.88, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    LpRgb color = qlcg_pa_tone(def, "fruit", 1);
    double bearing = qlcg_lp_rng_next(rng) * TAU;
    for (int i = 1; i < 5; i++) qlcg_lp_rng_next(rng);
    qlcg_part_fruit(b, FRUIT_GRAIN, 0, point, radius * .48, radius * .49, radius * .48,
                    bearing, color, LP_MAT_FRUIT);
    for (int side = -1; side <= 1; side += 2) {
        qlcg_part_leaf(b, LEAF_LANCE, 0, point, bearing + side * .78, radius * 1.24,
                       radius * .59, radius * 2.82, radius * .35,
                       qlcg_lp_lighten(color, .19), LP_MAT_FRUIT);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, int form) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    static const ShuProfile profile = {
        .limbs = 7, .leaf_style = SHU_LEAF_SIMPLE, .bloom_season = PD_SEASON_SUMMER,
        .cold = 4, .heat = 1, .winter_leaf = .79,
        .crown_base = .67, .reach = .97, .rise = .28, .hang = .13, .lean = .03,
        .cluster = .36, .leaf_width = .45,
    };
    qlcg_pa_shu_broadleaf(b, def, season, form, &profile, shape, build_fruit);
}

void qlcg_plant_shu_longnao(LpBuilder *b, const PdDef *def, int season, int form) {
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season, form); break;
    }
}
