#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, aili, SHRUB, HERBACEOUS, 7, 8, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_aili(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_WOODY, .stems = 7, .forks = 4,
        .reach = 1.00, .bend = -0.18, .leaf = .12, .width = .80,
        .winter_leaf = 0, .cold = 0, .heat = 4,
        .bloom_season = -1, .bloom_size = .04,
        .crown_height = 0.38, .leaf_sites = 8,
        .build_fruit = qlcg_pa_shrub_capsule,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.17;
        profile.spread_scale = 0.79;
        profile.stems = 6;
        profile.reach = 0.92;
        profile.bend = -0.08;
        profile.leaf_sites = 7;
        break;
    case 2:
        profile.height_scale = 0.87;
        profile.spread_scale = 1.24;
        profile.stems = 8;
        profile.reach = 1.08;
        profile.bend = -0.3;
        profile.leaf_sites = 9;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
