#include "nong_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(nong, ma, FORB, HERBACEOUS, 4, 4, FORM_SITE_FIBER | FORM_SITE_SNOW, 0);

void qlcg_plant_nong_ma(LpBuilder *b, const PdDef *def, int season, int form) {
    static const struct {
        double height, spread;
        int stems, branches;
    } shapes[] = {
        {1, 1, 4, 0},
        {1.16, .82, 3, 0},
        {.89, 1.19, 5, 0},
    };
    unsigned variant = qlcg_pa_shape_variant(def);
    CropProfile profile = {
        .habit = CROP_FIBER_HERB, .produce = CROP_BAST, .leaf_form = CROP_LEAF_PALMATE,
        .cold = 3, .heat = 2, .bloom_season = PD_SEASON_SUMMER, .winter_leaf = .04,
        .stems = shapes[variant].stems, .branches = shapes[variant].branches,
        .height_scale = shapes[variant].height, .spread_scale = shapes[variant].spread,
        .stem_r = .03, .leaf_len = .41, .leaf_w = .27,
        .bloom_size = .039, .fruit_size = .05, .fiber = 1,
    };
    qlcg_pa_build_crop(b, def, season, form, &profile);
}
