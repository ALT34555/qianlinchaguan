/* shu.shuiqueliu */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, shuiqueliu, COLUMN_TREE, DECIDUOUS, 8, 3, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.16, 0.80, 1.16, -1},
    {0.91, 1.25, 0.88, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    LpRgb color = qlcg_pa_tone(def, "fruit", 1);
    double bearing = qlcg_lp_rng_next(rng) * TAU;
    /* 保留原五边形果的随机消耗次数 */
    for (int i = 1; i < 5; i++) qlcg_lp_rng_next(rng);
    qlcg_part_fruit(b, FRUIT_GRAIN, 0, point, radius * .38, radius * .29, radius * .38,
                    bearing, color, LP_MAT_FRUIT);
    for (int i = 0; i < 1; i++) {
        qlcg_part_leaf(b, LEAF_LANCE, 0, point, bearing + (i ? 1.10 : -.55),
                       radius * 2.1, radius * .54, -radius * .46, radius * .24,
                       qlcg_lp_lighten(color, .18), LP_MAT_FRUIT);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, int form) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    static const ShuProfile profile = {
        .limbs = 8, .leaf_style = SHU_LEAF_COMPOUND, .bloom_season = PD_SEASON_SPRING,
        .cold = 0, .heat = 3, .winter_leaf = 0,
        .crown_base = .57, .reach = .90, .rise = .51, .hang = .14, .lean = .03,
        .cluster = .29, .leaf_width = .27,
    };
    qlcg_pa_shu_broadleaf(b, def, season, form, &profile, shape, build_fruit);
}

void qlcg_plant_shu_shuiqueliu(LpBuilder *b, const PdDef *def, int season, int form) {
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season, form); break;
    }
}
