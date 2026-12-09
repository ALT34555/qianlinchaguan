/* shu.shazao */

#include "shu_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QLCG_SPECIES_FORMULA(shu, shazao, WIDE_TREE, DECIDUOUS, 6, 6, FORM_SITE_CLING | FORM_SITE_SNOW | FORM_SITE_FRUIT, 0);

static const ShuShape shapes[] = {
    {1.0, 1.0, 1.0, 0},
    {1.13, 0.82, 1.18, -1},
    {0.89, 1.25, 0.87, 1},
};

static void build_fruit(LpBuilder *b, const PdDef *def, const double point[3],
                        double radius, LpRng *rng) {
    double size[3] = {radius, radius, radius};
    LpOpts opts = qlcg_lp_opts();
    opts.jitter = 0.15; opts.rand = rng; opts.mat = LP_MAT_FRUIT; opts.rings = 1;
    qlcg_pa_woody_fruit(b, FRUIT_DRUPE, point, size, 5, qlcg_pa_tone(def, "fruit", 1), &opts);
}

static ShuSeason season_growth(const PdDef *def, int season) {
    return qlcg_pa_shu_season(def, season, 0, 1, 1);
}

static void build_simple(LpBuilder *b, const PdDef *def, int season) {
    qlcg_pa_shu_simple_crown(b, def, season_growth(def, season).size);
}

static void build_adult(LpBuilder *b, const PdDef *def, int season) {
    const ShuShape *shape = &shapes[qlcg_pa_shape_variant(def)];
    qlcg_pa_shu_wide_crown(b, def, shape, season, season_growth(def, season), 4, CROWN_TREE, 4, LEAF_OVATE, build_fruit);
}

void qlcg_plant_shu_shazao(LpBuilder *b, const PdDef *def, int season, int form) {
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
