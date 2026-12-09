#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, yueju, DENSE_SHRUB, EVERGREEN, 9, 12, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_yueju(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_WOODY, .stems = 9, .forks = 2,
        .reach = .71, .bend = .18, .leaf = .16, .width = .63,
        .winter_leaf = .79, .cold = 1, .heat = 4,
        .bloom_season = PD_SEASON_SPRING, .bloom_size = .045,
        .crown_height = 0.34, .leaf_sites = 12,
        .build_fruit = qlcg_pa_shrub_berry,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.14;
        profile.spread_scale = 0.83;
        profile.stems = 7;
        profile.reach = 0.63;
        profile.bend = 0.3;
        profile.leaf_sites = 11;
        break;
    case 2:
        profile.height_scale = 0.87;
        profile.spread_scale = 1.24;
        profile.stems = 10;
        profile.reach = 0.79;
        profile.bend = 0.08;
        profile.leaf_sites = 13;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
