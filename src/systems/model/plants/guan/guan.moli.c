#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, moli, SHRUB, HERBACEOUS, 7, 11, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_moli(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_WOODY, .stems = 7, .forks = 3,
        .reach = .83, .bend = -.31, .leaf = .20, .width = .52,
        .winter_leaf = .35, .cold = 4, .heat = 3,
        .bloom_season = PD_SEASON_SUMMER, .bloom_size = .07,
        .crown_height = 0.45, .leaf_sites = 11,
        .build_fruit = qlcg_pa_shrub_berry,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.1;
        profile.spread_scale = 0.81;
        profile.stems = 6;
        profile.reach = 0.73;
        profile.bend = -0.2;
        profile.leaf_sites = 10;
        break;
    case 2:
        profile.height_scale = 0.85;
        profile.spread_scale = 1.28;
        profile.stems = 8;
        profile.reach = 0.92;
        profile.bend = -0.42;
        profile.leaf_sites = 12;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
