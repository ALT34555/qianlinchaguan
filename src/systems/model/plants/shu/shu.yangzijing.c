/* shu.yangzijing */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, yangzijing, WIDE_TREE, TROPICAL, 7, 3, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.10, 0.79, 1.18, -1},
    {0.88, 1.28, 0.84, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_POD, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, int form) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    static const ShuProfile profile = {
        .limbs = 7, .leaf_style = SHU_LEAF_LOBED, .bloom_season = PD_SEASON_SPRING,
        .cold = 4, .heat = 1, .winter_leaf = .68,
        .crown_base = .36, .reach = 1.08, .rise = .31, .hang = .15, .lean = .08,
        .cluster = .34, .leaf_width = .96,
    };
    qlcg_pa_shu_broadleaf(b, def, season, form, &profile, shape, build_fruit);
}

void qlcg_plant_shu_yangzijing(LpBuilder *b, const PdDef *def, int season, int form) {
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season, form); break;
    }
}
