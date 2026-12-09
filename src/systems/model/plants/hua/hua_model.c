#include "hua_model.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>

typedef struct {
    const HuaProfile *p;
    LpRgb leaf, shade, stem, flower;
    LpRng rng;
    double height, spread, bloom_size, seed_scale, foliage, phase;
    int stems, simple, bloom, seed_count, seed_visible, winter;
} HuaPlant;

static void stem_rot(LpBuilder *b, const double start[3], const double end[3],
                     double radius, double taper, double rot, LpRgb color) {
    qlcg_part_stem(b, STEM_TRUNK, 2, start, end, radius, taper, rot, color);
}

static void stem_to(LpBuilder *b, const double start[3], const double end[3],
                    double radius, double taper, LpRgb color) {
    qlcg_part_stem(b, STEM_HERB, 1, start, end, radius, taper, 0.0, color);
}

int qlcg_pa_hua_seed_count(const PdDef *def, int season) {
    if (def->state != PD_STATE_FRUITING &&
        (def->state != PD_STATE_NORMAL || season != PD_SEASON_AUTUMN)) return 0;
    return qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "seedCount", 0), 0, 8));
}

static void seed_body(LpBuilder *b, PlantFruitKind kind, const double at[3], double x, double y, double z, LpRgb color) {
    qlcg_part_fruit(b, kind, 0, at, x, y, z, 0.0, color, LP_MAT_FRUIT);
}

void qlcg_pa_hua_seed(LpBuilder *b, const double at[3], const HuaSeedProfile *p,
                      double scale, int visible) {
    qlcg_lp_socket(b, at, LP_SOCKET_SEED);
    if (!visible) return;
    double r = p->radius * scale, h = r * p->aspect;
    LpRgb color = qlcg_lp_hex(p->color, 132, 100, 50);
    if (p->form == HUA_RECEPTACLE) {
        qlcg_part_lotus_pod(b, at, r, h, 0.0, color, LP_MAT_FRUIT);
        return;
    }
    if (p->form == HUA_DRUPE || p->form == HUA_HIP) {
        double ctr[3] = {at[0], at[1] - h * .74, at[2]};
        seed_body(b, p->form == HUA_DRUPE ? FRUIT_DRUPE : FRUIT_POME, ctr, r, h, r * .91, color);
        if (p->form == HUA_DRUPE && p->divisions == 2) {
            double cheek[3] = {ctr[0] + r * .33, ctr[1], ctr[2]};
            seed_body(b, FRUIT_DRUPE, cheek, r * .72, h * .94, r * .84, qlcg_lp_lighten(color, .21));
        } else if (p->form == HUA_HIP) {
            double tip[3] = {ctr[0], ctr[1] - h * .84, ctr[2]};
            for (int i = 0; i < 5; i++)
                qlcg_part_leaf(b, LEAF_LANCE, 0, tip, TAU * i / 5, r * .55, r * .19,
                               sin(-.38) * r * .55, 0.0, qlcg_lp_rgb(99, 91, 44), LP_MAT_FRUIT);
        }
        return;
    }
    double axis = p->form == HUA_CONE ? -h : h;
    double ctr[3] = {at[0], at[1] + axis * .43, at[2]};
    if (p->form == HUA_CAPSULE || p->form == HUA_CONE)
        seed_body(b, p->form == HUA_CONE ? FRUIT_CONE : FRUIT_CAPSULE, ctr, r * .73, h * .52, r * .73, qlcg_pa_deepen(color, .18));
    if (p->form == HUA_ACHENES || p->form == HUA_GRAINS)
        seed_body(b, FRUIT_GRAIN, ctr, r * .46, h * .50, r * .46, qlcg_pa_deepen(color, .24));
    if (p->form == HUA_FOLLICLES)
        seed_body(b, FRUIT_POD, ctr, r * .49, h * .55, r * .49, qlcg_pa_deepen(color, .37));
    for (int i = 0; i < p->divisions; i++) {
        double a = i * GOLDEN;
        double reach = r * .50;
        double y = at[1] + axis * .50;
        double width = r * .49, length = h * .47;
        if (p->form == HUA_GRAINS || p->form == HUA_CONE) {
            double t = (i + .5) / p->divisions;
            reach *= 1.15 - .72 * t;
            y = at[1] + axis * (.22 + .69 * t);
            width *= .71;
            length *= .30;
        } else if (p->form == HUA_ACHENES) {
            reach *= 1.12;
            width *= .48;
            length *= .70;
        }
        double part[3] = {at[0] + cos(a) * reach, y, at[2] + sin(a) * reach};
        PlantFruitKind kind = p->form == HUA_FOLLICLES ? FRUIT_POD : FRUIT_GRAIN;
        seed_body(b, kind, part, width, length, width * .87, qlcg_pa_deepen(color, .13 * (i % 3)));
        if (p->form == HUA_FOLLICLES) {
            part[1] += length * .81;
            seed_body(b, FRUIT_GRAIN, part, width * .25, length * .19, width * .25, qlcg_lp_rgb(53, 40, 33));
        }
    }
}

static void seed_at(LpBuilder *b, const HuaPlant *c, const double at[3]) {
    qlcg_pa_hua_seed(b, at, &c->p->seed, c->seed_scale, c->seed_visible);
}

static void bloom_petal(LpBuilder *b, PlantLeafShape shape, const double at[3], double a, double len,
                        double width, double pitch, LpRgb color) {
    qlcg_part_leaf(b, shape, 0, at, a, len, width, sin(pitch) * len, 0.0, color, LP_MAT_BLOOM);
}

static void flower(LpBuilder *b, const HuaPlant *c, const double at[3], double angle) {
    unsigned first = b->plant_instance_count;
    const HuaProfile *p = c->p;
    double r = c->bloom_size;
    int petals = c->simple ? 5 : p->petals;
    int rings = c->simple ? 1 : p->rings;
    if (p->flower == HUA_LIP) {
        for (int i = 0; i < 5; i++) {
            double a = angle + TAU * i / 5;
            double dp = .035 * sin(a * 2.7 + (double)i * 1.7);
            double pitch = (i == 0 ? .70 : .32) + dp;
            double width = i % 2 ? .48 : .28;
            bloom_petal(b, i % 2 ? LEAF_ELLIPTIC : LEAF_LANCE, at, a, r, r * width, pitch, c->flower);
        }
        bloom_petal(b, LEAF_OBOVATE, at, angle + PI, r * .72, r * .48, -.32 + .03 * sin(angle), qlcg_lp_deepen(c->flower, .34));
    } else {
        for (int ring = 0; ring < rings; ring++) {
            double t = (double)ring / rings;
            double base[3] = {at[0], at[1] + r * (.045 + .17 * t), at[2]};
            double length = r * (1 - .49 * t);
            double width = length * (p->flower == HUA_RAY ? .24 : p->flower == HUA_DOUBLE ? .68 : .82);
            double pitch = (p->flower == HUA_DOUBLE ? .32 : p->flower == HUA_OPEN ? .44 : .15) + t * .74;
            LpRgb color = qlcg_lp_deepen(c->flower, t * .24);
            for (int j = 0; j < petals; j++) {
                double a = angle + TAU * (j + .45 * ring) / petals
                           + .035 * (double)(((j * 3 + ring) % 5) - 2);
                double ph = a * 2.7 + (double)(ring * 5 + j) * 1.7 + at[0] * 13.0 + at[2] * 17.0;
                double dp = .05 * sin(ph);
                bloom_petal(b, p->petal_shape, base, a, length, width, pitch + dp, color);
            }
        }
    }
    LpRgb gold = qlcg_lp_rgb(241, 181, 56);
    double core[3] = {at[0], at[1], at[2]};
    qlcg_part_center(b, p->center, core, r * .21, r * .20, gold, LP_MAT_BLOOM);
    if (p->flower == HUA_COLUMN) {
        double tip[3] = {at[0], at[1] + r * .68, at[2]};
        stem_to(b, core, tip, r * .046, .62, qlcg_lp_deepen(c->flower, .45));
        qlcg_part_center(b, CENTER_DISC, tip, r * .13, r * .075, gold, LP_MAT_BLOOM);
    }
    qlcg_lp_flower_group(b, first);
}

static void leaves_on(LpBuilder *b, const HuaPlant *c, const double start[3], const double end[3],
                      double bearing, int sites) {
    int count = qlcg_pa_js_round(sites * c->foliage);
    for (int i = 0; i < count; i++) {
        double t = .26 + .65 * (i + 1) / count;
        double at[3] = {start[0] + (end[0] - start[0]) * t,
                        start[1] + (end[1] - start[1]) * t,
                        start[2] + (end[2] - start[2]) * t};
        double len = c->spread * c->p->leaf_size * (1 - .34 * t) * (.65 + .35 * c->foliage);
        double side = i % 2 ? 1.0 : -1.0;
        double seed = bearing * 3.7 + (double)i * 1.9 + at[0] * 11.3 + at[1] * 17.7 + at[2] * 13.1;
        double pitch = .16 + .08 * (double)((i * 2) % 4) + .06 * sin(seed) + (side > 0 ? .06 : -.05);
        double yaw = (side > 0 ? 1.21 : -1.04) + (double)(((i * 3) % 5) - 2) * .065;
        double ang_j = .09 * cos(seed * 0.9);
        qlcg_part_leaf(b, c->p->leaf_shape, c->p->leaf_lobes, at, bearing + yaw + ang_j,
                       len, len * c->p->leaf_width, sin(pitch) * len, 0.0,
                       i % 2 ? c->leaf : c->shade, LP_MAT_SOLID);
    }
}

static void woody(LpBuilder *b, const PdDef *def, HuaPlant *c) {
    const HuaProfile *p = c->p;
    double h = c->height, r = c->spread;
    double origin[3] = {0, 0, 0};
    double fork[3] = {r * p->crown_base * .23, h * p->crown_base, 0};
    double root_radius = fmin(h, r) * (p->habit == HUA_TREE ? .14 : .064);
    stem_rot(b, origin, fork, root_radius, .63, 0.0, c->stem);
    double phase = qlcg_lp_rng_next(&c->rng) * TAU;
    for (int i = 0; i < c->stems; i++) {
        double a = phase + GOLDEN * i;
        double dx = cos(a), dz = sin(a);
        double scale = .78 + .22 * qlcg_lp_rng_next(&c->rng);
        double brot = (double)i * .47 + .19;
        double mid[3] = {fork[0] + dx * r * .45, fork[1] + h * p->rise * .62 * scale, dz * r * .45};
        double tip[3] = {fork[0] + dx * r * scale, fork[1] + h * p->rise * scale, dz * r * scale};
        stem_rot(b, fork, mid, root_radius * .57, .64, brot + .31, c->stem);
        stem_rot(b, mid, tip, root_radius * .39, .43, brot + .73, c->stem);
        leaves_on(b, c, fork, mid, a, c->simple ? 2 : 5);
        leaves_on(b, c, mid, tip, a, c->simple ? 2 : 7);
        if (!c->simple) {
            double smid[3] = {mid[0] - (mid[0] - fork[0]) * .08,
                              mid[1] - (mid[1] - fork[1]) * .08,
                              mid[2] - (mid[2] - fork[2]) * .08};
            double side[3] = {mid[0] + cos(a + .85) * r * .45, mid[1] + h * p->rise * .23,
                              mid[2] + sin(a + .85) * r * .45};
            stem_rot(b, smid, side, root_radius * .26, .37, brot + 1.19, c->stem);
            leaves_on(b, c, smid, side, a + .85, 4);
            if (c->bloom) flower(b, c, side, a + .53);
        }
        if (c->bloom) {
            flower(b, c, tip, a);
            if (p->habit == HUA_TREE && !c->simple) {
                for (int j = 0; j < 3; j++) {
                    double t = .18 + .27 * j;
                    double node[3] = {mid[0] + (tip[0] - mid[0]) * t,
                                      mid[1] + (tip[1] - mid[1]) * t,
                                      mid[2] + (tip[2] - mid[2]) * t};
                    double bearing = a + (j % 2 ? -.91 : .91);
                    double at[3] = {node[0] + cos(bearing) * c->bloom_size * .48,
                                    node[1] + c->bloom_size * .22,
                                    node[2] + sin(bearing) * c->bloom_size * .48};
                    stem_rot(b, node, at, c->bloom_size * .055, .48,
                             brot + (double)j * .41 + .23, c->stem);
                    flower(b, c, at, bearing + (double)j * .17);
                }
            }
        }
        if (i < c->seed_count) seed_at(b, c, tip);
        if (c->winter && qlcg_pa_has_snow_target(def, "canopy"))
            qlcg_lp_socket(b, tip, LP_SOCKET_SNOW_CANOPY);
    }
}

static void herb(LpBuilder *b, const HuaPlant *c) {
    double h = c->height, r = c->spread;
    double origin[3] = {0, 0, 0};
    qlcg_part_root(b, ROOT_BASE, 0, origin, r * .19, h * .09, 0.0, c->stem);
    for (int i = 0; i < c->stems; i++) {
        double a = c->phase + GOLDEN * i, dx = cos(a), dz = sin(a);
        double variation = .73 + .27 * (double)(i % 4) / 3;
        double base[3] = {dx * r * .10, h * .055, dz * r * .10};
        double tip[3] = {dx * r * .46 * variation, h * variation, dz * r * .46 * variation};
        stem_rot(b, base, tip, fmin(r, h) * .045, .55, (double)i * .43 + .19, c->stem);
        leaves_on(b, c, base, tip, a, c->simple ? 3 : 7);
        if (c->bloom) flower(b, c, tip, a);
        if (i < c->seed_count) seed_at(b, c, tip);
    }
}

static void orchid(LpBuilder *b, const HuaPlant *c) {
    double h = c->height, r = c->spread;
    double origin[3] = {0, 0, 0};
    int leaves = qlcg_pa_js_round(c->foliage * (c->simple ? 5 : 12));
    qlcg_part_root(b, ROOT_BASE, 0, origin, r * .14, h * .07, 0.0, c->stem);
    for (int i = 0; i < leaves; i++) {
        double pitch = .44 + .18 * (i % 4);
        double len = r * (1.58 - .14 * (i % 3)) * (.71 + .29 * c->foliage);
        qlcg_part_leaf(b, LEAF_BLADE, 0, origin, i * GOLDEN, len, r * .16,
                       sin(pitch) * len, len * .08, i % 2 ? c->leaf : c->shade, LP_MAT_SOLID);
    }
    if (!c->bloom && !c->seed_count) return;
    double tip[3] = {r * .45, h, 0};
    stem_to(b, origin, tip, r * .034, .56, c->stem);
    for (int i = 0; i < c->stems; i++) {
        double t = .48 + .51 * (i + 1) / c->stems;
        double angle = i * GOLDEN;
        double node[3] = {tip[0] * t, tip[1] * t, 0};
        double at[3] = {node[0] + cos(angle) * r * .22, node[1] + h * .036, sin(angle) * r * .22};
        stem_to(b, node, at, r * .021, .52, c->stem);
        if (c->bloom) flower(b, c, at, angle);
        if (i < c->seed_count) seed_at(b, c, at);
    }
}

static void lotus(LpBuilder *b, const HuaPlant *c) {
    double h = c->height, r = c->spread;
    double origin[3] = {0, 0, 0};
    qlcg_part_root(b, ROOT_BASE, 0, origin, r * .15, h * .055, 0.0, c->stem);
    for (int i = 0; i < c->stems; i++) {
        double a = c->phase + i * GOLDEN, dx = cos(a), dz = sin(a);
        double base[3] = {dx * r * .07, 0, dz * r * .07};
        double tip[3] = {dx * r * .50, h * (.46 + .09 * (i % 4)), dz * r * .50};
        stem_to(b, base, tip, r * c->p->leaf_stem_width, .62, c->stem);
        if (c->foliage > .12) {
            double width = r * (.38 + .07 * (i % 3)) * sqrt(c->foliage);
            qlcg_part_lotus_leaf(b, tip, width, width * .17, a, i % 2 ? c->leaf : c->shade, c->shade);
        }
    }
    if (!c->bloom && !c->seed_count) return;
    int stems = c->simple ? 1 : 2;
    for (int i = 0; i < stems; i++) {
        double x = r * (i ? -.33 : .22);
        double base[3] = {x, 0, 0}, tip[3] = {x, h * (i ? .84 : 1.04), 0};
        stem_to(b, base, tip, r * c->p->flower_stem_width, .68, c->stem);
        if (c->bloom) flower(b, c, tip, i * GOLDEN);
        if (i < c->seed_count) seed_at(b, c, tip);
    }
}

static void pine(LpBuilder *b, const PdDef *def, const HuaPlant *c) {
    double h = c->height, r = c->spread;
    double origin[3] = {0, 0, 0};
    double bend[3] = {r * .19, h * .40, 0}, leader[3] = {r * .34, h * .91, 0};
    double joint[3] = {bend[0] * .94, bend[1] * .94, 0};
    stem_to(b, origin, bend, r * .14, .66, c->stem);
    stem_rot(b, joint, leader, r * .086, .42, 0.37, c->stem);
    double denom = c->stems > 1 ? (double)(c->stems - 1) : 1.0;
    for (int i = 0; i < c->stems; i++) {
        double t = 0.15 + 0.75 * (double)i / denom;
        double a = c->phase + i * GOLDEN + .6;
        double base[3] = {bend[0] + (leader[0] - bend[0]) * t, bend[1] + (leader[1] - bend[1]) * t, 0};
        double reach = r * (1.15 - .81 * t);
        double tip[3] = {base[0] + cos(a) * reach, base[1] + h * .055, sin(a) * reach};
        stem_rot(b, base, tip, r * .047 * (1 - .57 * t), .32, 0.31 * i + 0.17, c->stem);
        if (i < c->seed_count) seed_at(b, c, tip);
        if (c->foliage < .12) continue;
        double width = r * (.38 - .14 * t) * c->foliage;
        qlcg_part_crown(b, CROWN_NEEDLE, 0, tip, width, width * .54, width * .72, a, c->leaf);
        if (!c->simple) {
            double spray[3] = {tip[0] - cos(a) * width * .36, tip[1], tip[2] - sin(a) * width * .36};
            qlcg_part_crown(b, CROWN_NEEDLE, 1, spray, width * .65, width * .31, width * .54, a, c->shade);
        }
        if (c->winter && qlcg_pa_has_snow_target(def, "canopy")) {
            double snow[3] = {tip[0], tip[1] + width * .49, tip[2]};
            qlcg_lp_socket(b, snow, LP_SOCKET_SNOW_CANOPY);
        }
    }
}

void qlcg_pa_build_ornamental(LpBuilder *b, const PdDef *def, int season, int form,
                               const HuaProfile *p, const HuaShape *shape) {
    static const double density[] = {.70, 1.0, .76, 0};
    int dead = def->state == PD_STATE_WITHERED;
    int juvenile = def->state == PD_STATE_SEEDLING;
    int simple = form == VEG_FORM_SIMPLE;
    double h = fmax(.14, qlcg_pa_pnum(def, "height", 1.0));
    double r = fmax(.09, qlcg_pa_pnum(def, "spread", h * .46));
    HuaPlant c = {0};
    c.p = p;
    c.simple = simple;
    c.height = h * shape->height;
    c.spread = r * shape->spread;
    c.phase = qlcg_pa_pnum(def, "formulaPhase", 0);
    c.stems = qlcg_pa_js_round(fmax(1, (p->stems + shape->stems) * qlcg_pa_pnum(def, "formulaBranchFactor", 1)));
    if (juvenile || dead || simple) c.stems = (c.stems + 1) / 2;
    c.bloom_size = p->bloom_size * shape->bloom_size * qlcg_pa_pnum(def, "formulaFlowerFactor", 1);
    c.seed_scale = shape->bloom_size * qlcg_pa_pnum(def, "formulaFruitFactor", 1);
    c.winter = season == PD_SEASON_WINTER;
    c.bloom = !juvenile && !dead && def->bloom &&
        (def->state == PD_STATE_FLOWERING || (def->state == PD_STATE_NORMAL && season == p->bloom_season));
    c.seed_count = qlcg_pa_hua_seed_count(def, season);
    c.seed_visible = def->state == PD_STATE_FRUITING;
    c.foliage = dead ? .06 : c.winter ? p->winter_leaf :
                season == PD_SEASON_NONE ? 1.0 : density[season];
    c.foliage *= qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    if (c.bloom && p->habit == HUA_TREE) c.foliage *= .24;
    if ((p->habit == HUA_HERB || p->habit == HUA_LOTUS) && c.foliage < .12) {
        c.height *= .39;
        c.stems = (c.stems + 1) / 2;
    }
    c.flower = qlcg_lp_hex(shape->color, 217, 101, 116);
    c.leaf = qlcg_pa_tone(def, dead ? "withered" : "foliage", 1);
    if (p->habit == HUA_PINE && !dead)
        c.leaf = qlcg_lp_wind_color(qlcg_lp_mix(c.leaf, c.flower, .62), LP_WIND_LEAF);
    c.shade = qlcg_pa_deepen(c.leaf, .25);
    c.stem = qlcg_pa_tone(def, dead ? "witheredStem" :
                          p->habit == HUA_TREE || p->habit == HUA_SHRUB || p->habit == HUA_PINE
                              ? "barkLight" : "foliageDark", 1);
    qlcg_lp_rng_seed(&c.rng, def->build_seed);

    switch (p->habit) {
    case HUA_TREE:
    case HUA_SHRUB: woody(b, def, &c); break;
    case HUA_ORCHID: orchid(b, &c); break;
    case HUA_LOTUS: lotus(b, &c); break;
    case HUA_PINE: pine(b, def, &c); break;
    default: herb(b, &c); break;
    }
}
