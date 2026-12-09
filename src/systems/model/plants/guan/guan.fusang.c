#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, fusang, DENSE_SHRUB, TROPICAL, 4, 10, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_fusang(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_WOODY, .stems = 4, .forks = 3,
        .reach = .52, .bend = .33, .leaf = .28, .width = .71,
        .winter_leaf = .13, .cold = 4, .heat = 2,
        .bloom_season = PD_SEASON_SUMMER, .bloom_size = .17,
        .crown_height = 0.72, .leaf_sites = 10,
        .build_fruit = qlcg_pa_shrub_capsule,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.19;
        profile.spread_scale = 0.78;
        profile.stems = 3;
        profile.reach = 0.48;
        profile.bend = 0.44;
        profile.leaf_sites = 9;
        break;
    case 2:
        profile.height_scale = 0.91;
        profile.spread_scale = 1.31;
        profile.stems = 5;
        profile.reach = 0.58;
        profile.bend = 0.2;
        profile.leaf_sites = 11;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
