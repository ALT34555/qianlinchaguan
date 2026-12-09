#include "yao_model.h"
#include "systems/model/plants/plant_formula_data.h"

QLCG_SPECIES_FORMULA(yao, qian, PAD, AQUATIC, 5, 1, FORM_SITE_FRUIT, 0);

#include <math.h>

static void pad_point(double out[3], const double at[3], double a, double radius, double lift) {
    out[0] = at[0] + cos(a) * radius;
    out[1] = at[1] + lift;
    out[2] = at[2] + sin(a) * radius;
}

static void draw_pad(LpBuilder *b, const double at[3], double a, double r, const YaoPlant *p) {
    qlcg_part_leaf(b, LEAF_PAD, 0, at, a, 2*r, 2*r, 0, 0,
                   qlcg_lp_mix(p->leaf, p->shade, .20), LP_MAT_SOLID);
}

static void draw_fruit(LpBuilder *b, const double at[3], double r, LpRgb color, int simple) {
    qlcg_pa_yao_berry(b, at, r, .91, color);
    int count = simple ? 4 : 10;
    for (int i = 0; i < count; i++) {
        double a = i * GOLDEN;
        double y = r * (.15 + .19 * (i % 3));
        double pos[3];
        pad_point(pos, at, a, r * (.66 - .08 * (i % 3)), y);
        qlcg_part_center(b, CENTER_CONE, pos, r*.15, r*.67, qlcg_lp_lighten(color, .17), LP_MAT_FRUIT);
    }
}

void qlcg_plant_yao_qian(LpBuilder *b, const PdDef *def, int season, int form) {
    YaoPlant p = qlcg_pa_yao_plant(def, season, form, PD_SEASON_SUMMER);
    const double root[3] = {0, 0, 0};
    int pads = p.dry || p.seedling ? 2 : p.simple ? 3 : 5;
    for (int i = 0; i < pads; i++) {
        double a = p.phase + TAU * i / pads;
        double r = p.spread * (.42 + .045 * (i % 3)) * p.leaf_scale;
        double at[3];
        pad_point(at, root, a, p.spread * (.77 + .085 * (i % 3)),
                  p.height * (.18 + .115 * (i % 3)));
        qlcg_part_stem(b, STEM_HERB, 3, root, at, p.height * .027, .52, a, p.stem);
        draw_pad(b, at, a, r, &p);
    }
    if (!p.bloom && !p.fruit) return;
    int count = p.simple ? 1 : 2;
    for (int i = 0; i < count; i++) {
        double a = p.phase + i * PI;
        double size = p.spread * (i ? .21 : .28);
        double at[3];
        pad_point(at, root, a, p.spread * (i ? .37 : .19), p.height * (i ? .65 : .85));
        qlcg_part_stem(b, STEM_HERB, 3, root, at, p.height * .026, .61, a, p.stem);
        if (p.bloom) {
            LpRgb violet = qlcg_pa_tone(def, "bloom", 1);
            qlcg_pa_yao_flower(b, at, a, p.simple ? 6 : 9, size, size * .39, .43, violet);
            qlcg_pa_yao_flower(b, at, a + .31, 6, size * .72, size * .35, .82,
                               qlcg_lp_mix(violet, qlcg_lp_rgb(255, 243, 242), .74));
            qlcg_part_center(b, CENTER_DOME, at, size*.20, size*.22,
                             qlcg_lp_rgb(228, 183, 86), LP_MAT_BLOOM);
        } else {
            draw_fruit(b, at, size * .57, qlcg_pa_tone(def, "fruit", 1), p.simple);
        }
    }
}
