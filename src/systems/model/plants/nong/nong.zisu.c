#include "nong_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(nong, zisu, FORB, HERBACEOUS, 4, 4, FORM_SITE_FRUIT | FORM_SITE_SNOW, 0);

void qlcg_plant_nong_zisu(LpBuilder *b, const PdDef *def, int season, int form) {
    static const struct {
        double height, spread;
        int stems, branches;
    } shapes[] = {
        {1, 1, 3, 0},
        {1.16, .82, 2, 0},
        {.83, 1.24, 3, 0},
    };
    unsigned variant = qlcg_pa_shape_variant(def);
    CropProfile profile = {
        .habit = CROP_STEM_HERB, .produce = CROP_PERILLA_HEAD, .leaf_form = CROP_LEAF_LOBED,
        .cold = 3, .heat = 2, .bloom_season = PD_SEASON_COUNT, .winter_leaf = .05,
        .stems = shapes[variant].stems, .branches = shapes[variant].branches,
        .height_scale = shapes[variant].height, .spread_scale = shapes[variant].spread,
        .stem_r = .025, .leaf_len = .24, .leaf_w = .182,
        .bloom_size = .041, .fruit_size = .047,
    };
    qlcg_pa_build_crop(b, def, season, form, &profile);
}
