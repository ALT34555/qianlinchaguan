#include "jun_models.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"

#include <math.h>

enum { CAP_SECTORS = 14 };

typedef struct {
    double origin[3], radius, yaw, tilt, phase;
    double crown;
    int sides, dry;
} MushroomCap;

static LpRgb cap_color(const char *hex, int season, int dry) {
    static const double season_shift[] = {.035, 0, .045, .10};
    LpRgb color = qlcg_lp_hex(hex, 240, 229, 210);
    LpRgb straw = qlcg_lp_hex("#ad8e6d", 173, 142, 109);
    return qlcg_lp_mix(color, straw, dry ? .69 : season == PD_SEASON_NONE ? 0 : season_shift[season]);
}

/* 菌盖、盖缘和放射菌褶 */
static void draw_cap(LpBuilder *b, const MushroomShape *shape, const MushroomCap *cap, int season) {
    PlantCapStyle style = {
        .fan = shape->fan,
        .width = shape->width,
        .tilt = cap->tilt,
        .phase = cap->phase,
        .sides = cap->sides,
        .skin = cap_color(shape->cap, season, cap->dry),
        .rim = cap_color(shape->rim, season, cap->dry),
        .gills = cap_color(shape->gills, season, cap->dry),
    };
    if (shape->spots) {
        style.spot_size = shape->spot_size;
        style.spots = cap_color(shape->spots, season, cap->dry);
    }
    qlcg_part_mushroom_cap(b, cap->origin, cap->radius, cap->crown, cap->yaw, &style);
}

static int cap_sectors(double size) {
    if (size >= .76) return CAP_SECTORS;
    if (size >= .62) return 12;
    if (size >= .49) return 10;
    return 8;
}

void qlcg_pa_build_mushrooms(LpBuilder *b, const PdDef *def, int season, int form,
                             const MushroomShape *shape, const MushroomBody *bodies, int count) {
    const unsigned variant = qlcg_pa_shape_variant(def);
    const int hanging = def->state == PD_STATE_HANGING;
    const int young = def->state == PD_STATE_SEEDLING;
    const int dry = def->state == PD_STATE_WITHERED;
    const int simple = form == VEG_FORM_SIMPLE;
    const double height = fmax(.015, qlcg_pa_pnum(def, "height", .22)) * (variant == 1 ? 1.17 : variant == 2 ? .89 : 1);
    const double spread = fmax(.012, qlcg_pa_pnum(def, "spread", .14)) * (variant == 1 ? .87 : variant == 2 ? 1.16 : 1);
    const double yaw = (variant == 1 ? .36 : variant == 2 ? -.30 : 0) +
                       qlcg_pa_pnum(def, "formulaPhase", 0);
    const double leaf_factor = qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    const double reach_factor = qlcg_pa_pnum(def, "formulaBranchReach", 1);
    const int custom_seed = qlcg_pa_pnum(def, "formulaSeeded", 0) != 0;
    LpRng detail;
    qlcg_lp_rng_seed(&detail, def->build_seed ^ 0x8ac21673u);
    const LpRgb stem = cap_color(shape->stem, season, dry);
    const LpRgb veil = cap_color(shape->veil, season, dry);
    if ((young || simple) && count > 2) count = 2;
    else count = qlcg_pa_js_round(qlcg_pa_clampd(count * qlcg_pa_pnum(def, "formulaBranchFactor", 1), 1, count));
    for (int i = 0; i < count; i++) {
        const MushroomBody *body = &bodies[i];
        double r = spread * body->size * (young ? .86 : 1) * leaf_factor;
        double h = height * body->height;
        if (custom_seed) {
            r *= .88 + .24 * qlcg_lp_rng_next(&detail);
            h *= .91 + .18 * qlcg_lp_rng_next(&detail);
        }
        double base[3] = {spread*(body->x*cos(yaw)-body->z*sin(yaw)),
                          variant ? r*shape->stem_width*.14 : 0,
                          spread*(body->x*sin(yaw)+body->z*cos(yaw))};
        double face = body->angle + yaw;
        double dx = r * reach_factor * (variant || custom_seed ? body->lean*cos(face) : .15);
        double dz = r * reach_factor * (variant || custom_seed ? body->lean*sin(face) : .04);
        double bend[3] = {base[0]+dx*.34, h*.56, base[2]+dz*.34-r*.10};
        MushroomCap cap = {{base[0]+dx, h, base[2]+dz}, r, face,
                           .10, i*.61+variant*.73, shape->crown*body->crown*(young ? 1.20 : dry ? .67 : 1),
                           simple ? 6 : cap_sectors(body->size), dry};
        if (hanging) {
            base[0] = base[1] = base[2] = 0;
            cap.origin[0] = spread*(.58 + body->x*.46 + body->size*(shape->fan > 0 ? .27 : 1.04)
                                    + body->lean*.20);
            cap.origin[1] = height*(body->height-.51)*.91;
            cap.origin[2] = spread*(body->z*.89 + variant*.033*(i%2 ? 1 : -1));
            bend[0] = cap.origin[0]*.68;
            bend[1] = cap.origin[1] - h*.33;
            bend[2] = cap.origin[2]*.78;
            cap.yaw = .36*body->z + (variant ? .29 : .10)*body->angle;
            cap.tilt = shape->fan > 0 ? .13 : -.27 - .15*(body->lean-.15);
        }
        int first = b->count;
        draw_cap(b, shape, &cap, season);
        unsigned cap_instance = first < b->count ? b->faces[first].plant_instance : 0;
        double neck[3] = {cap.origin[0],cap.origin[1]+r*.06,cap.origin[2]};
        double stem_r = r * shape->stem_width;
        qlcg_part_stem(b, STEM_HERB, shape->bulb ? 1 : 0, base, bend,
                       stem_r*(shape->bulb ? 1.75 : 1.18), .72, cap.yaw, stem);
        qlcg_part_stem(b, STEM_HERB, 1, bend, neck, stem_r, .80, cap.yaw, stem);
        if (shape->bulb) {
            double bulb[3] = {base[0] + bend[0]*.14 - base[0]*.14,
                              base[1] + stem_r*.52,
                              base[2] + (bend[2]-base[2])*.14};
            qlcg_part_root(b, ROOT_BASE, 2, bulb, stem_r*1.55, stem_r*.75, cap.yaw, veil);
        }
        if (shape->skirt > 0 && !young && !simple)
            qlcg_part_stipe_skirt(b, bend, neck, stem_r, r*shape->skirt, veil, shape->bulb ? 8 : 6);
        /* 同归菌盖实例，保留各部材质标记 */
        if (cap_instance)
            for (int member = first + 1; member < b->count; ++member)
                b->faces[member].plant_instance = cap_instance;
    }
}

QLCG_SPECIES_FORMULA_TONES(jun, pinggu, FUNGUS, FUNGAL, 4, 1, FORM_SITE_FIXED_LAYOUT, FORM_HOST_LOG,
                          "#c8bfb1", "#5d697e", "#e3dfd6");

void qlcg_plant_jun_pinggu(LpBuilder *b, const PdDef *def, int season, int form) {
    static const MushroomShape shape = {"#5d697e","#a5adbd","#e3dfd6","#c8bfb1","#e3dfd6",NULL,
                                        .27, 1, 1.00, .22, 0, 0, 0};
    static const MushroomBody bodies[3][4] = {
        {{.06,-.07,1,1.02,.17,1,.15}, {.24,-.77,.62,.82,-.56,1,.15},
         {.40,.85,.71,.91,.60,1,.15}, {-.58,.31,.42,.68,2.19,1,.15}},
        {{-.45,.10,1.22,1.02,.06,1.03,.23}, {.06,-.18,.89,.91,-.29,1.08,.22},
         {.43,.23,.54,.87,.17,.91,.30}, {.79,-.29,.32,.61,-.31,.86,.25}},
        {{.03,.07,.94,.91,.02,.81,.22}, {-.22,-1.16,.48,.88,-.95,.80,.18},
         {.14,1.07,.54,.92,.84,.83,.27}, {.65,-.05,.28,.71,.12,.69,.36}}
    };
    qlcg_pa_build_mushrooms(b, def, season, form, &shape, bodies[qlcg_pa_shape_variant(def)], 4);
}

QLCG_SPECIES_FORMULA_TONES(jun, koumo, FUNGUS, FUNGAL, 3, 1, FORM_SITE_FIXED_LAYOUT, FORM_HOST_LOG,
                          "#e5d7bd", "#eadfc7", "#c3b39d");

void qlcg_plant_jun_koumo(LpBuilder *b, const PdDef *def, int season, int form) {
    static const MushroomShape shape = {"#eadfc7","#fff0d5","#c3b39d","#e5d7bd","#e5d7bd",NULL,
                                        .57, 0, .95, .35, 0, 0, 0};
    static const MushroomBody bodies[3][3] = {
        {{0,0,1,.77,.27,1,.15}, {.70,1.12,.57,.52,.83,1,.15}, {-.83,-.94,.75,.61,1.46,1,.15}},
        {{-.30,-.23,1.27,.79,.30,1.19,.12}, {.65,.48,.51,.57,.91,1.13,.11},
         {.25,-.97,.32,.43,-.45,1.27,.12}},
        {{-.23,-.65,.68,.77,-.20,.72,.15}, {.75,.01,.51,.67,.75,.70,.21},
         {-.36,1.03,.59,.70,2.15,.76,.18}}
    };
    qlcg_pa_build_mushrooms(b, def, season, form, &shape, bodies[qlcg_pa_shape_variant(def)], 3);
}

QLCG_SPECIES_FORMULA_TONES(jun, chashugu, FUNGUS, FUNGAL, 6, 1, FORM_SITE_FIXED_LAYOUT, FORM_HOST_LOG,
                          "#dbbd8d", "#7b351d", "#ab8565");

void qlcg_plant_jun_chashugu(LpBuilder *b, const PdDef *def, int season, int form) {
    static const MushroomShape shape = {"#7b351d","#c08951","#ab8565","#dbbd8d","#ecd8ad",NULL,
                                        .44, 0, .96, .19, .22, 0, 0};
    static const MushroomBody bodies[3][6] = {
        {{-.44,.10,1,.55,.2,1,.15}, {.17,-.64,.83,.52,-.2,1,.15}, {.24,.77,.71,.43,.3,1,.15},
         {-.60,-1.10,.59,.40,.5,1,.15}, {-.31,1.29,.84,.41,.7,1,.15}, {.76,.01,.51,.33,1.3,1,.15}},
        {{-.38,.02,1.33,.55,.13,1.10,.09}, {-.10,-.55,1.16,.51,-.60,1.05,.12},
         {.22,.51,.99,.43,.18,1.12,.12}, {-.44,-.80,.81,.40,-.40,1.14,.11},
         {.02,.90,.77,.40,.72,1.09,.13}, {.62,.06,.59,.35,.50,1.18,.10}},
        {{-.19,.05,1.04,.55,-.26,.84,.31}, {.12,-1.04,.76,.52,-1.20,.87,.60},
         {.42,.91,.78,.47,1.08,.80,.64}, {-.36,-1.55,.54,.42,-1.73,.82,.46},
         {-.28,1.49,.56,.41,1.84,.83,.60}, {.92,.06,.52,.40,.52,.89,.57}}
    };
    qlcg_pa_build_mushrooms(b, def, season, form, &shape, bodies[qlcg_pa_shape_variant(def)], 6);
}

QLCG_SPECIES_FORMULA_TONES(jun, jinhuangegao, FUNGUS, FUNGAL, 3, 1, FORM_SITE_FIXED_LAYOUT, FORM_HOST_LOG,
                          "#dbb76c", "#d69419", "#f3e2a8");

void qlcg_plant_jun_jinhuangegao(LpBuilder *b, const PdDef *def, int season, int form) {
    static const MushroomShape shape = {"#d69419","#f7cb51","#f3e2a8","#dbb76c","#f1d28d","#f9de81",
                                        .44, 0, .99, .17, .29, .057, 1};
    static const MushroomBody bodies[3][3] = {
        {{-.30,0,1,.83,.3,1,.15}, {.50,1.15,.63,.59,.53,1,.15}, {.21,-.98,.45,.38,1.31,1,.15}},
        {{-.37,-.13,1.26,.87,.10,1.18,.12}, {.59,.73,.55,.48,.86,1.23,.24},
         {.23,-.88,.34,.36,-.78,1.31,.19}},
        {{-.36,-.62,.86,.79,-.61,.73,.24}, {.49,.63,.72,.75,.70,.76,.44},
         {1.00,-.22,.37,.40,.35,1.03,.23}}
    };
    qlcg_pa_build_mushrooms(b, def, season, form, &shape, bodies[qlcg_pa_shape_variant(def)], 3);
}

QLCG_SPECIES_FORMULA_TONES(jun, dumogu, FUNGUS, FUNGAL, 3, 1, FORM_SITE_FIXED_LAYOUT, FORM_HOST_LOG,
                          "#e3cce8", "#682cb0", "#d9bfd9");

void qlcg_plant_jun_dumogu(LpBuilder *b, const PdDef *def, int season, int form) {
    static const MushroomShape shape = {"#682cb0","#a061d1","#d9bfd9","#e3cce8","#fff3eb","#fffdf7",
                                        .69, 0, 1.02, .22, .48, .137, 1};
    static const MushroomBody bodies[3][3] = {
        {{-.34,0,1,.88,.13,1,.15}, {.37,1.26,.55,.57,.76,1,.15}, {.67,-1.24,.68,.64,.29,1,.15}},
        {{-.49,.04,1.23,.96,.21,1.16,.11}, {.28,1.03,.43,.53,1.01,1.14,.25},
         {.64,-.88,.31,.43,-.65,1.18,.25}},
        {{-.37,-.82,.78,.83,-.51,.82,.28}, {.40,.83,.84,.82,.46,.76,.51},
         {.86,-.05,.32,.44,.11,.95,.37}}
    };
    qlcg_pa_build_mushrooms(b, def, season, form, &shape, bodies[qlcg_pa_shape_variant(def)], 3);
}
