#include "teng_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include <math.h>

QLCG_SPECIES_FORMULA(teng, qianniuhua, VINE, HERBACEOUS, 4, 6, FORM_SITE_SNOW | FORM_SITE_FRUIT, FORM_HOST_TRUNK);

/* 浅喉、五条折线与外翻花冠 */
static void trumpet(LpBuilder *b, const TengShoot *p, const double at[3], double a, double size) {
    qlcg_part_bell(b, 0, at, a, size, p->bloom);
}

static void heart_leaf(LpBuilder *b, const TengShoot *p, const double at[3], double a,
                        double length, double rise) {
    qlcg_part_leaf(b, LEAF_HEART, 0, at, a, length, length*.98, rise, 0,
                   qlcg_lp_mix(p->leaf, p->shade, .23), LP_MAT_SOLID);
}

static void node(LpBuilder *b, const TengShoot *p, const double at[3], double a, int n) {
    if (p->bare) return;
    double len = p->span * (.17 + .026*(n % 3));
    heart_leaf(b, p, at, a, len*1.14, len*(.23+.17*(n%3)));
    int flower = p->flowering && n % 2 == 0;
    int fruit = p->fruiting && n % 2 == 0;
    if (!flower && !fruit) return;
    double dir = a + 1.88, r = len*.58;
    double bud[3] = {at[0] + cos(dir)*r*.80, at[1] + r*.86, at[2] + sin(dir)*r*.80};
    if (flower) {
        qlcg_pa_vine_ribbon(b, at, bud, dir, r*.073, p->stem);
        trumpet(b, p, bud, dir, r);
    }
    if (fruit) {
        qlcg_pa_vine_twig(b, at, bud, r*.073, .75, p->stem);
        qlcg_pa_vine_fruit(b, bud, (double[3]){r*.32,r*.40,r*.32}, p->fruit);
    }
}

void qlcg_plant_teng_qianniuhua(LpBuilder *b, const PdDef *def, int season, int form) {
    static const TengHabit habit = {
        4, 9, PD_SEASON_SUMMER, 0, .009, node,
        {{1, .56, .28, 1.12, GOLDEN, .46, 1, .09},
         {1.22, .35, .18, .82, GOLDEN, .28, 1.28, -.07},
         {.83, 1.04, .48, 1.32, .58, .78, .72, .09}}
    };
    (void)form;
    qlcg_pa_vine(b, def, season, &habit);
}
