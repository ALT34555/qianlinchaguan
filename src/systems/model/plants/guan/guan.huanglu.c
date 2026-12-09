#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, huanglu, SHRUB, HERBACEOUS, 5, 9, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_huanglu(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_PANICLE, .stems = 5, .forks = 4,
        .reach = .79, .bend = .17, .leaf = .24, .width = .89,
        .winter_leaf = 0, .cold = 2, .heat = 2,
        .bloom_season = PD_SEASON_SUMMER, .bloom_size = .055,
        .crown_height = 0.46, .leaf_sites = 9,
        .build_fruit = qlcg_pa_shrub_drupe,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.13;
        profile.spread_scale = 0.82;
        profile.stems = 4;
        profile.reach = 0.7;
        profile.bend = 0.25;
        profile.leaf_sites = 8;
        break;
    case 2:
        profile.height_scale = 0.91;
        profile.spread_scale = 1.29;
        profile.stems = 6;
        profile.reach = 0.84;
        profile.bend = 0.05;
        profile.leaf_sites = 10;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
