#include "plant_formula.h"
#include "plant_formula_data.h"
#include "systems/model/plants/plant_arch.h"

#include <math.h>
#include <string.h>

typedef struct {
    PlantFormulaLayout layout;
    const char *spread, *branches, *leaves;
    double width_to_height, early_width, early_branches, early_leaf;
    double dry_width, dry_leaf, height_var, width_var, reach_var;
} GrowthProfile;

/* 龄期曲线调器官，缺省展幅按高宽比 */
static const GrowthProfile profiles[] = {
    [QLCG_GROWTH_BLADES]       = {PLANT_LAYOUT_RADIAL,    "spread", "blades",    NULL,     .37,.86,.72,.81, .90,.34, .11,.14,.15},
    [QLCG_GROWTH_FERN]         = {PLANT_LAYOUT_FAN,       "spread", "blades",    "pinnae", .54,.81,.68,.76, .78,.21, .09,.14,.13},
    [QLCG_GROWTH_ROSETTE]      = {PLANT_LAYOUT_RADIAL,    "spread", "blobs",     NULL,     .63,.79,.70,.83, .90,.51, .08,.11,.13},
    [QLCG_GROWTH_SUCCULENT]    = {PLANT_LAYOUT_UPRIGHT,   "spread", "stems",     "blobs",  .47,.73,.66,.86, .90,.58, .06,.12,.10},
    [QLCG_GROWTH_BAMBOO]       = {PLANT_LAYOUT_UPRIGHT,   "spread", "culms",     "blades", .19,.76,.67,.80, .86,.26, .10,.12,.13},
    [QLCG_GROWTH_REED]         = {PLANT_LAYOUT_UPRIGHT,   "spread", "culms",     "blades", .23,.77,.73,.77, .86,.48, .09,.13,.15},
    [QLCG_GROWTH_BRAMBLE]      = {PLANT_LAYOUT_ARCHING,   "spread", "stems",     "leaves", .60,.70,.59,.72, .74,.22, .11,.15,.17},
    [QLCG_GROWTH_ARCHING]      = {PLANT_LAYOUT_ARCHING,   "canopy", "stems",    "leafSites",.59,.73,.58,.70,.76,.20, .10,.17,.18},
    [QLCG_GROWTH_SHRUB]        = {PLANT_LAYOUT_RADIAL,    "canopy", "stems",    "leafSites",.58,.76,.64,.76,.77,.23, .11,.15,.15},
    [QLCG_GROWTH_DENSE_SHRUB]  = {PLANT_LAYOUT_CLUSTERED, "canopy", "stems",    "leafSites",.63,.82,.67,.80,.86,.40, .08,.12,.13},
    [QLCG_GROWTH_BLOSSOM_TREE] = {PLANT_LAYOUT_ARCHING,   "canopy", "limbCount", "blobs",  .46,.74,.59,.72, .75,.12, .09,.15,.16},
    [QLCG_GROWTH_FORB]         = {PLANT_LAYOUT_UPRIGHT,   "spread", "branches",  "leaves", .43,.76,.63,.77, .78,.26, .11,.15,.15},
    [QLCG_GROWTH_LOTUS]        = {PLANT_LAYOUT_RADIAL,    "spread", "blobs",     NULL,     .67,.78,.69,.81, .82,.43, .07,.11,.11},
    [QLCG_GROWTH_GRAIN]        = {PLANT_LAYOUT_UPRIGHT,   "spread", "culms",     "blades", .31,.80,.70,.79, .88,.55, .09,.12,.14},
    [QLCG_GROWTH_PAD]          = {PLANT_LAYOUT_RADIAL,    "spread", "blobs",     NULL,    1.06,.82,.68,.79, .84,.50, .06,.10,.12},
    [QLCG_GROWTH_ROOT_CROP]    = {PLANT_LAYOUT_RADIAL,    "spread", "blades",    "lobes",  .54,.68,.74,.78, .80,.27, .10,.14,.13},
    [QLCG_GROWTH_VINE]         = {PLANT_LAYOUT_TRAILING,  "spread", "shoots",    "leaves", .86,.68,.59,.75, .72,.22, .12,.18,.18},
    [QLCG_GROWTH_CONIFER]      = {PLANT_LAYOUT_LAYERED,   "canopy", "layers",    "blobs",  .23,.83,.62,.86, .78,.43, .08,.11,.12},
    [QLCG_GROWTH_WEEPING_TREE] = {PLANT_LAYOUT_ARCHING,   "canopy", "limbCount", "blobs",  .46,.77,.57,.68, .73,.13, .09,.16,.17},
    [QLCG_GROWTH_COLUMN_TREE]  = {PLANT_LAYOUT_UPRIGHT,   "canopy", "limbCount", "blobs",  .24,.80,.60,.73, .76,.17, .09,.11,.13},
    [QLCG_GROWTH_WIDE_TREE]    = {PLANT_LAYOUT_RADIAL,    "canopy", "limbCount", "blobs",  .49,.76,.59,.73, .78,.19, .09,.17,.17},
    [QLCG_GROWTH_PALM]         = {PLANT_LAYOUT_FAN,       "canopy", "fronds",    "leaflets",.36,.83,.63,.84,.76,.38, .08,.13,.14},
    [QLCG_GROWTH_TREE]         = {PLANT_LAYOUT_CLUSTERED, "canopy", "limbCount", "blobs",  .37,.78,.61,.73, .77,.19, .09,.14,.14},
    [QLCG_GROWTH_SUBMERGED]    = {PLANT_LAYOUT_WHORLED,   "spread", "culms",     "blades", .43,.82,.71,.83, .84,.53, .10,.14,.12},
    [QLCG_GROWTH_FUNGUS]       = {PLANT_LAYOUT_CLUSTERED, "spread", NULL,        NULL,     .62,.74,.65,.92, .83,.70, .10,.12,.13},
    [QLCG_GROWTH_SEA_BLADE]    = {PLANT_LAYOUT_FAN,       "spread", NULL,        NULL,     .32,.85,.74,.83, .90,.66, .08,.14,.13},
    [QLCG_GROWTH_SEA_BRANCH]   = {PLANT_LAYOUT_ARCHING,   "spread", NULL,        NULL,     .38,.81,.70,.80, .81,.54, .09,.15,.14},
    [QLCG_GROWTH_SEA_FAN]      = {PLANT_LAYOUT_RADIAL,    "spread", NULL,        NULL,     .88,.79,.71,.84, .84,.57, .10,.15,.16},
    [QLCG_GROWTH_SEA_WHORL]    = {PLANT_LAYOUT_WHORLED,   "spread", NULL,        NULL,     .29,.83,.75,.83, .85,.55, .08,.13,.15},
};

static double clamp(double value, double lo, double hi) {
    return fmin(hi, fmax(lo, value));
}

static double number(const PdDict *p, const char *key, double fallback) {
    double v = key ? pd_num(p, key, fallback) : fallback;
    return isfinite(v) ? v : fallback;
}

static const char *first_number(const PdDict *p, const char *primary, const char *const *aliases, int n) {
    if (!primary) return NULL;
    if (isfinite(pd_num(p, primary, NAN))) return primary;
    for (int i = 0; i < n; i++)
        if (isfinite(pd_num(p, aliases[i], NAN))) return aliases[i];
    return primary;
}

static int stage_declared(const PdSpecies *species, int state) {
    if (state <= PD_STATE_PLANTED || state >= PD_STATE_COUNT) return 0;
    if (state == PD_STATE_NORMAL) return 1;
    if (state == PD_STATE_HANGING && !qlcg_pd_category_can_hang(species->category)) return 0;
    if (species->declared_count == 0) return 1;
    const char *name = qlcg_pd_state_name(state);
    for (int i = 0; i < species->declared_count; i++)
        if (species->declared[i] && !strcmp(species->declared[i], name)) return 1;
    return 0;
}

static int list_has(const char *list, const char *key) {
    size_t length = strlen(key);
    for (const char *start = list; start && *start; ) {
        size_t n = strcspn(start, ",");
        if (n == length && !strncmp(start, key, n)) return 1;
        start += n;
        if (*start == ',') start++;
    }
    return 0;
}

static uint32_t sockets_for(const PlantSpeciesFormulaData *species, const PdDef *def, const PlantFormula *f) {
    uint32_t mask = 0;
    int crop = !strncmp(def->id, "nong.", 5);
    if ((species->sites & FORM_SITE_SNOW) && f->stage != PD_STATE_WITHERED) {
        const char *sites = pd_str(&def->params, "snowOn", "canopy");
        int winter = f->season == PD_SEASON_WINTER;
        int frosted_water = winter && !strncmp(def->id, "shui.", 5);
        if (winter && crop) mask |= (1u << LP_SOCKET_SNOW_GROUND) | (1u << LP_SOCKET_SNOW_CANOPY);
        if (number(&def->params, "snow", 0) > .01) {
            if (list_has(sites, "canopy") || list_has(sites, "top")) mask |= 1u << LP_SOCKET_SNOW_CANOPY;
            if (list_has(sites, "ground")) mask |= 1u << LP_SOCKET_SNOW_GROUND;
            if (list_has(sites, "surface")) mask |= 1u << LP_SOCKET_SNOW_SURFACE;
        }
        if (frosted_water) mask |= (1u << LP_SOCKET_SNOW_GROUND) | (1u << LP_SOCKET_SNOW_SURFACE);
    }
    if ((species->sites & FORM_SITE_CLING) && f->stage != PD_STATE_SEEDLING) mask |= 1u << LP_SOCKET_CLING;
    if (f->stage != PD_STATE_WITHERED && f->stage != PD_STATE_SEEDLING) {
        if (crop) {
            if (species->sites & FORM_SITE_FRUIT) mask |= 1u << LP_SOCKET_FRUIT;
            if (species->sites & FORM_SITE_FIBER) mask |= 1u << LP_SOCKET_FRUIT_FIBER;
        }
        /* 荷花秋冬及果期保留莲蓬挂点 */
        if (!strncmp(def->id, "shui.lian", 9) && (def->id[9] == 0 || def->id[9] == '@') &&
            (f->season == PD_SEASON_AUTUMN || f->season == PD_SEASON_WINTER ||
             f->stage == PD_STATE_FRUITING)) mask |= 1u << LP_SOCKET_FRUIT;
    }
    if (f->stage == PD_STATE_NORMAL || f->stage == PD_STATE_FRUITING || f->stage == PD_STATE_HANGING) {
        if ((species->sites & FORM_SITE_FRUIT) &&
            (def->fruit || number(&def->params, "fruitCount", 0) > 0 || species->architecture == QLCG_GROWTH_CONIFER))
            mask |= 1u << LP_SOCKET_FRUIT;
    }
    if ((species->sites & FORM_SITE_SEED) && f->stage == PD_STATE_NORMAL &&
        f->season == PD_SEASON_AUTUMN && number(&def->params, "seedCount", 0) > 0)
        mask |= 1u << LP_SOCKET_SEED;
    /* 常规农作物生长期与果期出采收挂点 */
    if ((species->sites & FORM_SITE_CROP) &&
        (f->stage == PD_STATE_NORMAL || f->stage == PD_STATE_FRUITING))
        mask |= 1u << LP_SOCKET_FRUIT_CROP;
    if (f->stage == PD_STATE_FRUITING) {
        if ((species->sites & FORM_SITE_SEED) && (number(&def->params, "seedCount", 0) > 0 ||
            species->architecture == QLCG_GROWTH_LOTUS || species->architecture == QLCG_GROWTH_CONIFER)) mask |= 1u << LP_SOCKET_SEED;
        if (species->sites & FORM_SITE_FIBER) mask |= 1u << LP_SOCKET_FRUIT_FIBER;
    }
    return mask;
}

static double random_bipolar(LpRng *rng) {
    return qlcg_lp_rng_next(rng) * 2 - 1;
}

int qlcg_plant_formula_evaluate(const PdSpecies *species, const PdDef *def, int requested_state,
                                int season, const uint32_t *seed, PlantFormula *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!species || !def || season < PD_SEASON_NONE || season >= PD_SEASON_COUNT) return 0;
    const PlantSpeciesFormulaData *spec = qlcg_plant_species_formula(species->base.id);
    if (!spec || qlcg_plant_species_formula(def->id) != spec) return 0;
    const GrowthProfile *p = &profiles[spec->architecture];
    const PdDict *params = &def->params;
    const char *const spread_alias[] = {"canopy", "spread"};
    const char *const branch_alias[] = {"branches", "limbCount", "stems", "culms", "blades", "fronds", "blobs"};
    const char *const leaf_alias[] = {"leafSites", "leaves", "blades", "leaflets", "blobs"};
    PlantFormula f = {
        .requested_stage = requested_state, .stage = def->state, .season = season,
        .declared = stage_declared(species, requested_state),
        .seed = seed ? *seed : def->build_seed, .custom_seed = seed != NULL,
        .native_dimensions = spec->architecture >= QLCG_GROWTH_SEA_BLADE,
        .layout = p->layout, .height_factor = 1, .spread_factor = 1, .branch_reach = 1,
        .stem_factor = 1, .leaf_factor = 1, .flower_factor = 1, .fruit_factor = 1,
        .spread_key = first_number(params, p->spread, spread_alias, 2),
        .branch_key = first_number(params, p->branches, branch_alias, 7),
        .leaf_key = first_number(params, p->leaves, leaf_alias, 5),
        .profile = spec->architecture, .seasonal_palette = spec->palette, .host_sockets = spec->hosts,
    };
    f.legal = f.declared && f.stage == requested_state;
    double actual_height = clamp(number(params, "height", number(params, "trunk", 1)), .015, 130);
    double actual_spread = clamp(number(params, f.spread_key, actual_height * p->width_to_height), .012, 85);
    int fixed_layout = !!(spec->sites & FORM_SITE_FIXED_LAYOUT);
    double branch_count = fixed_layout ? spec->branches : number(params, f.branch_key, spec->branches);
    double leaf_count = fixed_layout ? spec->leaves : number(params, f.leaf_key, spec->leaves);
    if (fixed_layout) f.branch_key = f.leaf_key = NULL;
    double branch_fraction = 1;
    switch (f.stage) {
    case PD_STATE_SEEDLING:
        f.spread_factor = p->early_width;
        f.leaf_factor = p->early_leaf;
        f.branch_reach = .77 + .12 * p->early_width;
        branch_fraction = p->early_branches;
        break;
    case PD_STATE_SUBADULT:
        f.spread_factor = .57 + .43 * p->early_width;
        f.leaf_factor = .59 + .41 * p->early_leaf;
        f.branch_reach = .91 + .08 * p->early_width;
        branch_fraction = .57 + .43 * p->early_branches;
        break;
    case PD_STATE_FLOWERING:
        f.flower_factor = 1.02 + .18 * p->reach_var;
        f.leaf_factor = 1 - .23 * p->reach_var;
        break;
    case PD_STATE_FRUITING:
        f.fruit_factor = 1.02 + .14 * p->width_var;
        f.branch_reach = 1 - .19 * p->width_var;
        break;
    case PD_STATE_WITHERED:
        f.spread_factor = p->dry_width;
        f.branch_reach = .72 + .22 * p->dry_width;
        f.leaf_factor = p->dry_leaf;
        branch_fraction = .64 + .29 * p->dry_width;
        break;
    case PD_STATE_HANGING:
        f.branch_reach = p->layout == PLANT_LAYOUT_TRAILING ? 1.08 : .94;
        break;
    default:
        break;
    }

    /* 阶段覆写显式展幅时保留原值 */
    if (f.stage > PD_STATE_NORMAL && f.stage < PD_STATE_COUNT && species->has_state[f.stage] &&
        f.spread_key && pd_has(&species->state[f.stage].params, f.spread_key) &&
        number(&species->state[f.stage].params, f.spread_key, NAN) !=
        number(&species->base.params, f.spread_key, NAN)) f.spread_factor = 1;
    if (seed) {
        LpRng dimensions;
        qlcg_lp_rng_seed(&dimensions, *seed ^ qlcg_lp_hash_string(species->base.id));
        f.height_factor *= 1 + p->height_var * random_bipolar(&dimensions);
        f.spread_factor *= 1 + p->width_var * random_bipolar(&dimensions);
        f.branch_phase = p->reach_var * random_bipolar(&dimensions);
        f.branch_reach *= 1 + p->reach_var * random_bipolar(&dimensions);
        f.stem_factor = 1 + .45 * p->width_var * random_bipolar(&dimensions);
        f.leaf_factor *= 1 + .65 * p->width_var * random_bipolar(&dimensions);
        f.flower_factor *= 1 + .25 * p->reach_var * random_bipolar(&dimensions);
        f.fruit_factor *= 1 + .25 * p->reach_var * random_bipolar(&dimensions);
        branch_fraction *= 1 + .75 * p->reach_var * random_bipolar(&dimensions);
    }
    f.height = actual_height * f.height_factor;
    f.spread = actual_spread * f.spread_factor;
    if (f.native_dimensions) {
        double base_height = number(&species->base.params, "height", actual_height);
        double base_spread = number(&species->base.params, "spread", actual_spread);
        if (base_height > 0) f.height_factor = f.height / base_height;
        if (base_spread > 0) f.spread_factor = f.spread / base_spread;
    }
    f.branch_factor = branch_fraction * (f.native_dimensions && f.stage == PD_STATE_SEEDLING ? .74 : 1);
    f.branches = (int)floor(clamp(branch_count * f.branch_factor, 1, 40) + .5);
    if (spec->architecture == QLCG_GROWTH_FUNGUS && f.stage == PD_STATE_SEEDLING && f.branches > 2)
        f.branches = 2;
    f.leaf_sites = (int)floor(clamp(leaf_count * f.leaf_factor, 1, 64) + .5);
    f.sockets = sockets_for(spec, def, &f);
    *out = f;
    return 1;
}

/* 季相调色盘与器官响应混合 */
typedef struct {
    const char *target[PD_SEASON_COUNT];
    double amount[PD_SEASON_COUNT];
    double woody;
} FormulaSeasonColor;

static const FormulaSeasonColor season_colors[] = {
    [QLCG_PALETTE_HERBACEOUS]       = {{"#a5b265","#577f43","#b69e54","#9b8769"}, {.07,.015,.12,.15}, .30},
    [QLCG_PALETTE_XERIC]            = {{"#a0a970","#899b63","#a99b69","#8a8d73"}, {.045,.015,.064,.055}, .32},
    [QLCG_PALETTE_AQUATIC]          = {{"#78a55f","#45765a","#819659","#728773"}, {.055,.015,.070,.083}, .31},
    [QLCG_PALETTE_MARINE_BROWN]     = {{"#9b9860","#8c8049","#957343","#817b5a"}, {.049,.014,.055,.071}, .43},
    [QLCG_PALETTE_MARINE_RED]       = {{"#aa6669","#934358","#9a5055","#835669"}, {.050,.018,.068,.073}, .43},
    [QLCG_PALETTE_FUNGAL]           = {{"#e1ddba","#bfa785","#c1a283","#a39683"}, {.029,.012,.047,.062}, .48},
    [QLCG_PALETTE_DECIDUOUS]        = {{"#a7ae60","#657c44","#c69a55","#8e8167"}, {.085,.018,.16,.19}, .27},
    [QLCG_PALETTE_DECIDUOUS_NEEDLE] = {{"#a3ac68","#75864d","#c49d54","#8d8269"}, {.069,.018,.14,.17}, .29},
    [QLCG_PALETTE_EVERGREEN]        = {{"#8ba874","#5a865b","#889566","#6b867b"}, {.060,.016,.058,.081}, .31},
    [QLCG_PALETTE_NEEDLE]           = {{"#82986a","#597355","#768764","#688480"}, {.046,.014,.052,.082}, .30},
    [QLCG_PALETTE_TROPICAL]         = {{"#92a766","#608a4d","#879865","#738b68"}, {.055,.017,.063,.069}, .34},
};

static LpRgb formula_tone(const PlantFormula *f, int organ, LpRgb color) {
    if (f->season < PD_SEASON_SPRING || f->season > PD_SEASON_WINTER ||
        organ <= LP_ORGAN_NONE || organ >= LP_ORGAN_COUNT) return color;
    const FormulaSeasonColor *pal = &season_colors[f->seasonal_palette];
    const int woody = organ == LP_ORGAN_ROOT || organ == LP_ORGAN_STEM;
    int floral = organ == LP_ORGAN_PETAL || organ == LP_ORGAN_CENTER || organ == LP_ORGAN_FRUIT;
    double amount = pal->amount[f->season] * (woody ? pal->woody : floral ? .34 : 1);
    if (f->stage == PD_STATE_WITHERED) amount *= .31;
    /* 花果保留色相，仅按季相微调明度 */
    if (floral) {
        double scale = 1 + amount * (f->season == PD_SEASON_WINTER ? -.56 : .25);
        color.r = clamp(color.r * scale, 0, 255);
        color.g = clamp(color.g * scale, 0, 255);
        color.b = clamp(color.b * scale, 0, 255);
        return color;
    }
    LpRgb target = qlcg_lp_hex(pal->target[f->season], 128, 128, 128);
    LpRgb mixed = qlcg_lp_mix(color, target, amount);
    mixed.wind = color.wind;
    return mixed;
}

static void multiply(PdDict *params, const char *key, double factor) {
    double v = number(params, key, NAN);
    if (isfinite(v) && v > 0 && factor != 1) pd_set_num(params, key, v * factor);
}

static void write_count(PdDict *params, const char *key, int count) {
    if (key && number(params, key, NAN) > 0) pd_set_num(params, key, count);
}

void qlcg_plant_formula_apply(PdDef *def, const PlantFormula *f) {
    if (!def || !f) return;
    if (f->custom_seed) {
        def->seed = f->seed;
        def->build_seed = f->seed;
    }
    if (!f->native_dimensions) {
        PdDict *params = &def->params;
        pd_set_num(params, "formulaBranchFactor", f->branch_factor);
        pd_set_num(params, "formulaLeafFactor", f->leaf_factor);
        pd_set_num(params, "formulaBranchReach", f->branch_reach);
        pd_set_num(params, "formulaPhase", f->branch_phase);
        pd_set_num(params, "formulaFlowerFactor", f->flower_factor);
        pd_set_num(params, "formulaFruitFactor", f->fruit_factor);
        pd_set_num(params, "formulaSpreadFactor", f->spread_factor);
        pd_set_num(params, "formulaSeeded", f->custom_seed);
        multiply(params, "height", f->height_factor);
        multiply(params, "trunk", f->height_factor);
        multiply(params, "canopy", f->spread_factor);
        multiply(params, "spread", f->spread_factor);
        multiply(params, "layerRadius", f->spread_factor);
        multiply(params, "limbLength", f->branch_reach);
        multiply(params, "frondLength", f->branch_reach * f->leaf_factor);
        multiply(params, "trunkRadius", f->stem_factor);
        multiply(params, "trunkTopRadius", f->stem_factor);
        multiply(params, "leafLength", f->leaf_factor);
        multiply(params, "leafWidth", f->leaf_factor);
        multiply(params, "bloomRadius", f->flower_factor);
        multiply(params, "fruitRadius", f->fruit_factor);
        write_count(params, f->branch_key, f->branches);
        if (f->leaf_key && (!f->branch_key || strcmp(f->leaf_key, f->branch_key)))
            write_count(params, f->leaf_key, f->leaf_sites);
    }

}

/* 原生配色的非调色盘器官颜色 */
static const char *native_organ_color(const PdDef *def, int organ) {
    const PlantSpeciesFormulaData *species = qlcg_plant_species_formula(def->id);
    if (!species) return NULL;
    if (organ == LP_ORGAN_STEM || organ == LP_ORGAN_ROOT) return species->native_stem;
    if (organ == LP_ORGAN_CROWN || organ == LP_ORGAN_LEAF) return species->native_body;
    if (organ == LP_ORGAN_CENTER || organ == LP_ORGAN_FRUIT) return species->native_accent;
    return NULL;
}

LpRgb qlcg_plant_formula_color(const PdDef *def, const PlantFormula *f, int organ) {
    static const char *const keys[LP_ORGAN_COUNT][4] = {
        [LP_ORGAN_ROOT] = {"root", "barkDark", "bark", "soil"},
        [LP_ORGAN_STEM] = {"barkLight", "bark", "bambooCulm", "reedCulm"},
        [LP_ORGAN_CROWN] = {"canopy", "foliage", "foliageDark", "palmFrond"},
        [LP_ORGAN_LEAF] = {"foliage", "waterweed", "palmFrond", "bamboo"},
        [LP_ORGAN_PETAL] = {"bloom", "bloomGold", "pollen"},
        [LP_ORGAN_CENTER] = {"pollen", "spadix", "bloomGold"},
        [LP_ORGAN_FRUIT] = {"fruit", "grain", "reedPlume"},
    };
    static const char *const fallback[LP_ORGAN_COUNT] = {
        [LP_ORGAN_ROOT] = "#64513a", [LP_ORGAN_STEM] = "#8a7153", [LP_ORGAN_CROWN] = "#63834f",
        [LP_ORGAN_LEAF] = "#577e47", [LP_ORGAN_PETAL] = "#aa5774", [LP_ORGAN_CENTER] = "#c99a46",
        [LP_ORGAN_FRUIT] = "#a55c40",
    };
    if (!def || organ <= LP_ORGAN_NONE || organ >= LP_ORGAN_COUNT) return qlcg_lp_rgb(127, 127, 127);
    const char *value = f && (f->seasonal_palette == QLCG_PALETTE_FUNGAL || f->native_dimensions)
                      ? native_organ_color(def, organ) : NULL;
    if (!value && def->state == PD_STATE_WITHERED)
        value = pd_str(&def->palette, (organ == LP_ORGAN_ROOT || organ == LP_ORGAN_STEM)
                       ? "witheredStem" : "withered", NULL);
    if (!value && organ == LP_ORGAN_PETAL && def->has_bloom_color) value = def->bloom_color;
    for (int i = 0; !value && i < 4 && keys[organ][i]; i++)
        value = pd_str(&def->palette, keys[organ][i], NULL);
    LpRgb color = qlcg_lp_hex(value ? value : fallback[organ], 128, 128, 128);
    return f ? formula_tone(f, organ, color) : color;
}

int qlcg_plant_formula_socket(const PlantFormula *f, int socket_kind) {
    return f && (unsigned)socket_kind < LP_SOCKET_KIND_COUNT && !!(f->sockets & (1u << socket_kind));
}

static void tint_bytes(const PlantFormula *f, int organ, unsigned char color[3]) {
    LpRgb original = qlcg_lp_rgb(color[0], color[1], color[2]);
    LpRgb mixed = formula_tone(f, organ, original);
    color[0] = (unsigned char)qlcg_lp_clamp_byte(mixed.r);
    color[1] = (unsigned char)qlcg_lp_clamp_byte(mixed.g);
    color[2] = (unsigned char)qlcg_lp_clamp_byte(mixed.b);
}

void qlcg_plant_formula_tint(const PlantFormula *f, LpBuilder *builder) {
    if (!f || !builder || f->season == PD_SEASON_NONE) return;
    for (int i = 0; i < builder->count; i++) {
        LpFace *face = &builder->faces[i];
        if (face->mat != LP_MAT_SNOW) tint_bytes(f, face->plant_organ, face->col);
    }
}

static void fixed_measurement(const PlantFormula *f, LpGeometry *g) {
    if (g->vertex_count <= 0) return;
    const double y = f->height_factor, x = f->spread_factor;
    const double cos_yaw = cos(f->branch_phase), sin_yaw = sin(f->branch_phase);
    for (int i = 0; i < g->vertex_count; i++) {
        float *pos = g->positions + (size_t)i * 3;
        double px = pos[0], pz = pos[2];
        pos[0] = (float)((px * cos_yaw - pz * sin_yaw) * x);
        pos[1] = (float)(pos[1] * y);
        pos[2] = (float)((px * sin_yaw + pz * cos_yaw) * x);
        if (g->normals) {
            float *n = g->normals + (size_t)i * 3;
            double nx = (n[0] * cos_yaw - n[2] * sin_yaw) / x;
            double ny = n[1] / y, nz = (n[0] * sin_yaw + n[2] * cos_yaw) / x;
            double length = js_hypot3(nx, ny, nz);
            if (length > 0) {
                n[0] = (float)(nx / length);
                n[1] = (float)(ny / length);
                n[2] = (float)(nz / length);
            }
        }
    }
    for (int i = 0; i < g->socket_count; i++) {
        double *pos = g->sockets[i].translation;
        double px = pos[0], pz = pos[2];
        pos[0] = (px * cos_yaw - pz * sin_yaw) * x;
        pos[1] *= y;
        pos[2] = (px * sin_yaw + pz * cos_yaw) * x;
    }
    g->height *= y;
    g->min_y *= y;
    g->radius *= x;
}

void qlcg_plant_formula_finish(const PlantFormula *f, LpGeometry *g) {
    if (!f || !g) return;
    if (f->native_dimensions && (f->height_factor != 1 || f->spread_factor != 1 ||
                                 f->branch_phase != 0)) fixed_measurement(f, g);
    int n = 0;
    for (int i = 0; i < g->socket_count; i++) {
        if (qlcg_plant_formula_socket(f, g->sockets[i].kind)) g->sockets[n++] = g->sockets[i];
    }
    g->socket_count = n;
}
