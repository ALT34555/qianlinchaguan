#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, heiguo, BRAMBLE, HERBACEOUS, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_heiguo(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_THORNY, .stems = 6, .forks = 4,
        .reach = .65, .bend = .08, .leaf = .115, .width = .30,
        .winter_leaf = 0, .cold = 1, .heat = 3,
        .bloom_season = PD_SEASON_SUMMER, .bloom_size = .047,
        .build_fruit = qlcg_pa_shrub_drupe,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.11;
        profile.spread_scale = 0.79;
        profile.stems = 5;
        profile.reach = 0.58;
        profile.bend = 0.17;
        profile.leaf_sites = 6;
        break;
    case 2:
        profile.height_scale = 0.85;
        profile.spread_scale = 1.27;
        profile.stems = 7;
        profile.reach = 0.75;
        profile.bend = -0.04;
        profile.leaf_sites = 8;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
