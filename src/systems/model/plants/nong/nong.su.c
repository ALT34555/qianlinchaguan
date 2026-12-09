#include "nong_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(nong, su, GRAIN, HERBACEOUS, 5, 3, FORM_SITE_CROP | FORM_SITE_SNOW, 0);

void qlcg_plant_nong_su(LpBuilder *b, const PdDef *def, int season, int form) {
    static const struct {
        double height, spread;
        int stems, branches;
    } shapes[] = {
        {1, 1, 4, 0},
        {1.14, .86, 4, 0},
        {.87, 1.26, 5, 0},
    };
    unsigned variant = qlcg_pa_shape_variant(def);
    CropProfile profile = {
        .habit = CROP_GRAIN, .produce = CROP_MILLET, .leaf_form = CROP_LEAF_OVATE,
        .cold = 2, .heat = 1, .bloom_season = PD_SEASON_SUMMER, .winter_leaf = .03,
        .stems = shapes[variant].stems, .branches = shapes[variant].branches,
        .height_scale = shapes[variant].height, .spread_scale = shapes[variant].spread,
        .stem_r = .014, .leaf_len = .31, .leaf_w = .048,
        .bloom_size = .045, .fruit_size = .30,
    };
    qlcg_pa_build_crop(b, def, season, form, &profile);
}
