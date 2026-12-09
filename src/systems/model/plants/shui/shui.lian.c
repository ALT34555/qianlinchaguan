#include "shui_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(shui, lian, LOTUS, AQUATIC, 14, 1, FORM_SITE_SNOW | FORM_SITE_FRUIT | FORM_SITE_FIXED_LAYOUT, 0);

void qlcg_pa_lotus_bloom(LpBuilder *b, const PdDef *def, const double at[3], double radius, LpRng *rng) {
    unsigned first = b->plant_instance_count;
    unsigned shape = qlcg_pa_shape_variant(def);
    int petals = shape == 1 ? 6 : shape == 2 ? 10 : 8;
    double phase = TAU * qlcg_lp_rng_next(rng);
    LpRgb pink = qlcg_pa_tone(def, "bloom", 1);
    if (shape == 1) pink = qlcg_lp_mix(pink, qlcg_lp_rgb(253, 247, 231), .93);
    if (shape == 2) pink = qlcg_lp_mix(pink, qlcg_lp_rgb(192, 61, 106), .65);
    for (int i = 0; i < petals; ++i) {
        int inner = i % 2;
        double size = radius * (.94 + .10 * qlcg_lp_rng_next(rng));
        double angle = phase + i * TAU / petals;
        double base[3] = {at[0], at[1] + size * (inner ? .11 : .02), at[2]};
        double length = size * (inner ? .65 : 1.0);
        double rise = size * (inner ? .81 : .47) * (shape == 1 ? 1.16 : shape == 2 ? .79 : 1.0);
        qlcg_part_leaf(b, LEAF_OVATE, 0, base, angle, length, size * (inner ? .65 : .92),
                       rise, 0, qlcg_lp_lighten(pink, inner ? .09 : .02), LP_MAT_BLOOM);
    }
    double center[3] = {at[0], at[1] + radius * .13, at[2]};
    qlcg_part_center(b, CENTER_DOME, center, radius * .24, radius * .18,
                     qlcg_pa_tone(def, "pollen", 1), LP_MAT_BLOOM);
    qlcg_lp_flower_group(b, first);
}

/* 莲：高低立叶，秋结莲蓬 */
void qlcg_plant_shui_lian(LpBuilder *b, const PdDef *def, int season, int form) {
    ShuiProfile profile = {
        .habit = SHUI_LOTUS, .form = 0, .cold = 2, .heat = 2,
        .bloom_season = PD_SEASON_SUMMER, .winter_leaf = 0.35,
        .pads = 14, .spread = 0.0,
        .blade_len = 1.00, .blade_width = 0.050, .arch = 1.00,
        .pad_radius = 0.30, .float_y = 0.0,
        .bloom_form = SHUI_HEAD_UMBEL, .seed_form = SHUI_HEAD_POD,
        .bloom_size = 0.20, .seed_size = 0.10,
    };
    switch (qlcg_pa_shape_variant(def)) {
    case 1:
        profile.height_scale = 1.19;
        profile.spread_scale = 0.8;
        profile.pads = 11;
        profile.pad_radius = 0.34;
        profile.blade_width = 0.052;
        profile.bloom_size = 0.22;
        break;
    case 2:
        profile.height_scale = 0.85;
        profile.spread_scale = 1.3;
        profile.pads = 16;
        profile.pad_radius = 0.27;
        profile.blade_width = 0.045;
        profile.bloom_size = 0.18;
        break;
    }
    qlcg_pa_build_shui(b, def, season, form, &profile);
}
