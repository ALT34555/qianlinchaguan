#include "guan_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(guan, zhen, SHRUB, HERBACEOUS, 6, 7, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_plant_guan_zhen(LpBuilder *b, const PdDef *def, int season, int form) {
    ShrubProfile profile = {
        .habit = SHRUB_CATKIN, .stems = 6, .forks = 3,
        .reach = .63, .bend = .37, .leaf = .29, .width = .76,
        .winter_leaf = 0, .cold = 1, .heat = 3,
        .bloom_season = PD_SEASON_SPRING, .bloom_size = .04,
        .crown_height = 0.73, .leaf_sites = 7,
        .build_fruit = qlcg_pa_shrub_drupe,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.17;
        profile.spread_scale = 0.78;
        profile.stems = 5;
        profile.reach = 0.55;
        profile.bend = 0.46;
        profile.leaf_sites = 6;
        break;
    case 2:
        profile.height_scale = 0.91;
        profile.spread_scale = 1.28;
        profile.stems = 7;
        profile.reach = 0.72;
        profile.bend = 0.25;
        profile.leaf_sites = 8;
        break;
    }
    qlcg_pa_build_shrub(b, def, season, form, &profile);
}
