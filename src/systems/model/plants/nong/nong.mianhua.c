#include "nong_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(nong, mianhua, SHRUB, HERBACEOUS, 5, 6, FORM_SITE_FIBER | FORM_SITE_SNOW, 0);

/* 棉花：南方分枝经济作物 */
void qlcg_plant_nong_mianhua(LpBuilder *b, const PdDef *def, int season, int form) {
    CropProfile profile = {
        .habit = CROP_BOLL_SHRUB, .fiber = 1, .cold = 3, .heat = 2,
        .bloom_season = PD_SEASON_SUMMER, .winter_leaf = 0.05,
        .stems = 1, .branches = 6, .stem_r = 0.035,
        .leaf_len = 0.28, .leaf_w = 0.23,
        .bloom_size = 0.09, .fruit_size = 0.10,
    };
    switch (qlcg_pa_crop_shape(def)) {
    case 1:
        profile.height_scale = 1.15;
        profile.spread_scale = 0.82;
        profile.branches = 5;
        profile.leaf_w *= .90;
        break;
    case 2:
        profile.height_scale = 0.88;
        profile.spread_scale = 1.25;
        profile.branches = 6;
        profile.leaf_w *= 1.12;
        break;
    }
    qlcg_pa_build_crop(b, def, season, form, &profile);
}
