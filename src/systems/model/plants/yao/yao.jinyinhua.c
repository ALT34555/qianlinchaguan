#include "yao_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/teng/teng_model.h"
#include "systems/model/plants/plant_forms.h"

QLCG_SPECIES_FORMULA(yao, jinyinhua, VINE, HERBACEOUS, 4, 6, FORM_SITE_FRUIT, 0);

#include <math.h>

static void honeysuckle_bell(LpBuilder *b, const double base[3], double a, double size, LpRgb color) {
    qlcg_part_bell(b, 1, base, a, size, color);
}

static void honeysuckle_node(LpBuilder *b, const TengShoot *shoot, const double at[3], double a, int n) {
    if (shoot->bare) return;
    double len = shoot->span * (.22 + .015 * (n % 3));
    qlcg_part_leaf(b, LEAF_OVATE, 0, at, a, len, len * .54, (len)*sin(.29), 0, shoot->leaf, LP_MAT_SOLID);
    qlcg_part_leaf(b, LEAF_OVATE, 0, at, a + PI, len * .91, len * .52, (len * .91)*sin(.43), 0, shoot->shade, LP_MAT_SOLID);
    if (n != 3 && n != 6) return;
    if (shoot->flowering) {
        LpRgb pale = qlcg_lp_rgb(255, 245, 216);
        double size = len * (n == 3 ? .71 : .82);
        for (int j = 0; j < 2; j++) {
            double dir = a + .83 + j * .87;
            double bud[3] = {at[0] + cos(dir) * size * .36, at[1] + size * (.31 + .18 * j),
                             at[2] + sin(dir) * size * .36};
            qlcg_pa_yao_twig(b, at, bud, size * .047, shoot->stem);
            honeysuckle_bell(b, bud, dir, size * (1 - .13 * j), j == 0 ? pale : shoot->bloom);
        }
    } else if (shoot->fruiting) {
        double r = len * .155;
        for (int j = 0; j < 2; j++) {
            double dir = a + .69 + j * 1.51;
            double fruit[3] = {at[0] + cos(dir) * r * 2.1, at[1] - r * 1.35,
                               at[2] + sin(dir) * r * 2.1};
            qlcg_pa_yao_twig(b, at, fruit, r * .15, shoot->stem);
            qlcg_pa_yao_berry(b, fruit, r, .92, shoot->fruit);
        }
    }
}

void qlcg_plant_yao_jinyinhua(LpBuilder *b, const PdDef *def, int season, int form) {
    TengHabit habit = {
        .canes = 4, .nodes = 7, .bloom_season = PD_SEASON_SUMMER, .twined_canes = 1,
        .thickness = .015, .draw_node = honeysuckle_node,
        .forms = {
            {.reach = 1, .arch = .64, .tip_height = .48, .bearing_step = GOLDEN, .bend = .46},
            {.reach = .80, .arch = .94, .tip_height = .55, .bearing_step = 1.47, .bend = .64},
            {.reach = 1.25, .arch = .43, .tip_height = .33, .bearing_step = GOLDEN, .bend = .31},
        },
    };
    if (form == VEG_FORM_SIMPLE) {
        habit.canes = 2;
        habit.nodes = 4;
    }
    qlcg_pa_vine(b, def, season, &habit);
}
