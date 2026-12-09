/* shu.chuiliu */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, chuiliu, WEEPING_TREE, DECIDUOUS, 8, 3, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.17, 0.79, 1.18, -1},
    {0.89, 1.24, 0.90, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_CAPSULE, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season, int form) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    static const ShuProfile profile = {
        .limbs = 8, .leaf_style = SHU_LEAF_SIMPLE, .bloom_season = PD_SEASON_SPRING,
        .cold = 1, .heat = 3, .winter_leaf = 0,
        .crown_base = .40, .reach = 1.25, .rise = .43, .hang = 1.19, .lean = .16,
        .cluster = .36, .leaf_width = .25, .summer_fullness = 1.18,
    };
    qlcg_pa_shu_broadleaf(b, def, season, form, &profile, shape, build_fruit);
}

void qlcg_plant_shu_chuiliu(LpBuilder *b, const PdDef *def, int season, int form) {
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_broadleaf(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season, form); break;
    }
}
