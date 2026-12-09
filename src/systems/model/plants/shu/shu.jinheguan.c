/* shu.jinheguan */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, jinheguan, WIDE_TREE, TROPICAL, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.14, 0.80, 1.16, -1},
    {0.87, 1.26, 0.85, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_POD, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0.53, 4, 0);
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    double h = fmax(0.1, qlcg_pa_pnum(def, "height", qlcg_pa_pnum(def, "trunk", 1.0)));
    double r = fmax(0.05, qlcg_pa_pnum(def, "canopy", qlcg_pa_pnum(def, "spread", h * 0.3))) * season_growth(def, season).size;

    LpRgb leaf = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "foliage", "waterweed", "#50843b"), LP_WIND_LEAF);
    LpRgb bark = qlcg_lp_wind_color(qlcg_pa_palette_fallback(&def->palette, "bark", "barkLight", "#725338"), LP_WIND_BARK);

    double c1[3] = { 0, 0, 0 };
    qlcg_pa_woody_upright(b, c1, 0, h * 0.5, h * 0.04, h * 0.04, 1.0, 6, bark, NULL);
    double c2[3] = { 0, h * 0.28, 0 };
    LpOpts oc = qlcg_lp_opts(); oc.cap = 1;
    qlcg_part_crown(b, CROWN_PINE, qlcg_pa_shape_variant(def), c2, r, h * 0.72, r, 0, leaf);
    if (qlcg_pa_has_snow_target(def, "canopy") || qlcg_pa_has_snow_target(def, "top")) {
        double c3[3] = { 0, h * 0.62, 0 };
        qlcg_lp_socket(b, c3, LP_SOCKET_SNOW_CANOPY);
    }
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    qlcg_pa_shu_wide_crown(b, def, shape, season, season_growth(def, season), 5, CROWN_PINE, 0, LEAF_BLADE, build_fruit);
}

void qlcg_plant_shu_jinheguan(LpBuilder *b, const PdDef *def, int season, int form) {
    if (form == VEG_FORM_SIMPLE && def->state == PD_STATE_NORMAL) {
        build_simple(b, def, season);
        return;
    }
    switch (def->state) {
        case PD_STATE_SEEDLING: qlcg_pa_shu_seedling_tropical(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        case PD_STATE_WITHERED: qlcg_pa_shu_withered_tropical(b, def, &shapes[qlcg_pa_shape_variant(def)]); break;
        default: build_adult(b, def, season); break;
    }
}
