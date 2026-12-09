#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, suosuo, SUCCULENT, XERIC, 5, 4, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_suosuo(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_JOINTED, .stems = 5, .forks = 5,
        .reach = .79, .bend = .21, .leaf = .00, .width = .00,
        .winter_leaf = 0, .cold = 1, .heat = 1,
        .bloom_season = -1, .bloom_size = .04,
        .build_fruit = qlcg_pa_shrub_capsule,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.2;
        profile.spread_scale = 0.76;
        profile.stems = 4;
        profile.reach = 0.7;
        profile.bend = 0.32;
        break;
    case 2:
        profile.height_scale = 0.89;
        profile.spread_scale = 1.27;
        profile.stems = 6;
        profile.reach = 0.85;
        profile.bend = 0.1;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
