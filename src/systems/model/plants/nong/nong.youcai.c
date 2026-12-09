#include "nong_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(nong, youcai, FORB, HERBACEOUS, 4, 4, FORM_SITE_FRUIT | FORM_SITE_SNOW, 0);

/* 油菜：南方越冬油料作物 */
void qlcg_plant_nong_youcai(LpBuilder *b, const PdDef *def, int season, int form) {
    CropProfile profile = {
        .habit = CROP_BRASSICA, .cold = 2, .heat = 3,
        .bloom_season = PD_SEASON_SPRING, .winter_leaf = 0.65,
        .stems = 1, .branches = 5, .stem_r = 0.025,
        .leaf_len = 0.35, .leaf_w = 0.12,
        .bloom_size = 0.062, .fruit_size = 0.08,
    };
    switch (qlcg_pa_crop_shape(def)) {
    case 1:
        profile.height_scale = 1.15;
        profile.spread_scale = 0.82;
        profile.branches = 4;
        profile.leaf_len *= .94;
        profile.leaf_w *= .76;
        break;
    case 2:
        profile.height_scale = 0.85;
        profile.spread_scale = 1.28;
        profile.branches = 7;
        profile.leaf_len *= 1.08;
        profile.leaf_w *= 1.18;
        break;
    }
    qlcg_pa_build_crop(b, def, season, form, &profile);
}
