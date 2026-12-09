/* shu.qingtan */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, qingtan, TREE, DECIDUOUS, 6, 3, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.15, 0.79, 1.18, -1},
    {0.89, 1.29, 0.84, 1},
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
        qlcg_part_leaf(b, LEAF_OVATE, 0, point, bearing + (i ? 1.10 : -.55),
                       radius * 2.1, radius * 1.78, -radius * .46, radius * .24,
                       qlcg_lp_lighten(color, .18), LP_MAT_FRUIT);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, int form) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    static const ShuProfile profile = {
        .limbs = 6, .leaf_style = SHU_LEAF_SIMPLE, .bloom_season = PD_SEASON_SPRING,
        .cold = 2, .heat = 2, .winter_leaf = 0,
        .crown_base = .36, .reach = 1.10, .rise = .42, .hang = .33, .lean = .25,
        .cluster = .28, .leaf_width = .52,
    };
    qlcg_pa_shu_broadleaf(b, def, season, form, &profile, shape, build_fruit);
}

void qlcg_plant_shu_qingtan(LpBuilder *b, const PdDef *def, int season, int form) {
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season, form); break;
    }
}
