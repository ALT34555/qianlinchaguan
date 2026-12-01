/* 植物几何入口实现 */
#include "plant_forms.h"
#include "plant_arch_internal.h"
#include "shore_models.h"
#include "plants/shui/shore_plants.h"
#include "plants/plant_lod.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const release_species_ids[] = {
#include "plant_release_ids.inc"
};

static int compare_release_id(const void *id, const void *element) {
    return strcmp(id, *(const char *const *)element);
}

int qlcg_plant_has_release(const char *id) {
    return id && bsearch(id, release_species_ids,
                         sizeof(release_species_ids) / sizeof(*release_species_ids),
                         sizeof(*release_species_ids), compare_release_id) != NULL;
}

static const uint32_t default_variant_seeds[PLANT_VARIANT_COUNT] = {13, 10, 1};
static const struct { const char *id; uint32_t seeds[PLANT_VARIANT_COUNT]; } seed_overrides[] = {
#define QLCG_VARIANT_SEEDS(category, name, base, first, second) {#category "." #name, {base, first, second}},
#include "plants/plant_variant_seeds.inc"
#undef QLCG_VARIANT_SEEDS
    {NULL, {0}}
};

uint32_t qlcg_plant_variant_seed(const char *id, unsigned variant) {
    if (variant >= PLANT_VARIANT_COUNT) variant = 0;
    if (!id) return default_variant_seeds[variant];
    for (unsigned i = 0; seed_overrides[i].id; ++i)
        if (!strcmp(id, seed_overrides[i].id)) return seed_overrides[i].seeds[variant];
    return default_variant_seeds[variant];
}

static unsigned shape_for_seed(const char *id, uint32_t seed) {
    for (unsigned slot = 0; slot < PLANT_VARIANT_COUNT; ++slot)
        if (seed == qlcg_plant_variant_seed(id, slot)) return slot;
    LpRng shape;
    qlcg_lp_rng_seed(&shape, seed ^ qlcg_lp_hash_string(id) ^ 0x34b79d19u);
    return (unsigned)(qlcg_lp_rng_next(&shape) * PLANT_VARIANT_COUNT);
}

static int plant_budget(int category, int simple, int shoreline) {
    if (simple) return shoreline >= 0 ? 59 : 80;
    if (category == PLANT_CAT_SHU || category == PLANT_CAT_HUA) return 800;
    if (category == PLANT_CAT_GUAN || category == PLANT_CAT_TENG || category == PLANT_CAT_CAO) return 500;
    return 200;
}

static void sample_palette(PlantFormulaSample *sample, const PlantFormula *f, const PdDef *def,
                           const LpBuilder *b) {
    sample->formula = *f;
    double area[LP_ORGAN_COUNT] = {0};
    for (int i = 0; i < b->count; ++i) {
        const LpFace *face = &b->faces[i];
        int organ = face->plant_organ;
        if (organ <= LP_ORGAN_NONE || organ >= LP_ORGAN_COUNT || face->mat == LP_MAT_SNOW) continue;
        sample->triangles[organ] += face->n - 2;
        const double *p = face->pos;
        for (int k = 2; k < face->n; ++k) {
            const double *q = p + 3*(k-1), *r = p + 3*k;
            double x = (q[1]-p[1])*(r[2]-p[2]) - (q[2]-p[2])*(r[1]-p[1]);
            double y = (q[2]-p[2])*(r[0]-p[0]) - (q[0]-p[0])*(r[2]-p[2]);
            double z = (q[0]-p[0])*(r[1]-p[1]) - (q[1]-p[1])*(r[0]-p[0]);
            double weight = sqrt(x*x + y*y + z*z);
            area[organ] += weight;
            sample->visible[organ].r += face->col[0]*weight;
            sample->visible[organ].g += face->col[1]*weight;
            sample->visible[organ].b += face->col[2]*weight;
        }
    }
    for (int i = LP_ORGAN_ROOT; i < LP_ORGAN_COUNT; ++i) {
        sample->palette[i] = qlcg_plant_formula_color(def, f, i);
        if (area[i] > 0) {
            sample->visible[i].r /= area[i];
            sample->visible[i].g /= area[i];
            sample->visible[i].b /= area[i];
        } else sample->visible[i] = sample->palette[i];
    }
}

static int build_source(const char *id, int season, int form, double stake, const uint32_t *seed,
                        LpGeometry *out, PlantFormulaSample *sample) {
    memset(out, 0, sizeof(*out));
    if (sample) memset(sample, 0, sizeof(*sample));
    if (!id) return 0;
    char base[128];
    size_t length = strcspn(id, "@");
    if (!length || length >= sizeof(base)) return 0;
    memcpy(base, id, length);
    base[length] = 0;
    const PdSpecies *species = qlcg_pd_species_by_id(base);
    int stage = id[length] ? qlcg_pd_state_of(id + length + 1) : PD_STATE_NORMAL;
    if (stage < PD_STATE_NORMAL) stage = PD_STATE_NORMAL;
    PdDef def;
    if (!species || !qlcg_pd_build_def(id, season, &def)) return 0;
    unsigned variant = qlcg_plant_model_variant(form);
    uint32_t selected_seed = seed ? *seed : qlcg_plant_variant_seed(base, variant);
    if (seed && !variant) variant = shape_for_seed(base, selected_seed);
    pd_set_num(&def.params, "shapeVariant", variant);
    PlantFormula formula;
    if (!qlcg_plant_formula_evaluate(species, &def, stage, season, &selected_seed, &formula) ||
        (seed && !formula.legal)) {
        qlcg_pd_free_def(&def);
        return 0;
    }
    qlcg_plant_formula_apply(&def, &formula);
    LpBuilder b;
    qlcg_lp_init(&b);
    int shoreline = qlcg_shore_plant_index(base);
    int simple = form == VEG_FORM_SIMPLE;
    int built;
    if (shoreline >= 0) {
        double habit = variant == 1 ? -1 : variant == 2 ? 1 : 0;
        double shape = habit * .78 + .22 * sin(formula.branch_phase);
        built = qlcg_shore_plant_assemble_formula(&b, shoreline, qlcg_shore_model_form(form), shape, &formula);
    } else {
        /* 花果阶段自管器官，季相仅调色 */
        int fixed_stage = def.state == PD_STATE_FLOWERING || def.state == PD_STATE_FRUITING;
        int growth_season = fixed_stage ? PD_SEASON_NONE : season;
        built = qlcg_plant_species_build(&def, growth_season, simple ? VEG_FORM_SIMPLE : VEG_FORM_NORMAL, &b);
    }
    if (built) {
        if (def.category == PLANT_CAT_SHU || def.category == PLANT_CAT_GUAN)
            b.cling_height = pd_num(&def.params, "height", 1.0);
        qlcg_plant_formula_tint(&formula, &b);
        qlcg_plant_fit_budget(&b, plant_budget(def.category, simple, shoreline));
        /* 农作物竹架附加于成株 */
        if (stake > 0)
            qlcg_lp_prism(&b, (double[3]){0,0,0}, .023, .023, 0, stake, 4,
                          qlcg_lp_wind_color(qlcg_lp_rgb(141,113,71), LP_WIND_SOLID), NULL);
        if (sample) {
            sample->shape_variant = variant;
            sample_palette(sample, &formula, &def, &b);
        }
        qlcg_lp_build(&b, out);
        if (def.state == PD_STATE_HANGING) out->height -= out->min_y;
        qlcg_plant_formula_finish(&formula, out);
        qlcg_lp_geometry_scale(out, def.scale);
    }
    qlcg_lp_free(&b);
    qlcg_pd_free_def(&def);
    return built && out->vertex_count > 0;
}

int qlcg_plant_build_source(const char *id, int season, int form, LpGeometry *out) {
    return build_source(id, season, form, 0, NULL, out, NULL);
}

int qlcg_plant_build_formula(const char *id, int stage, int season, uint32_t seed, int form,
                             LpGeometry *out, PlantFormulaSample *sample) {
    char key[172];
    if (!id || strchr(id, '@') || stage < PD_STATE_NORMAL || stage >= PD_STATE_COUNT ||
        season < PD_SEASON_NONE || season >= PD_SEASON_COUNT ||
        form < VEG_FORM_SIMPLE || form > PLANT_MODEL_VARIANT_2 ||
        snprintf(key, sizeof(key), "%s@%s", id, qlcg_pd_state_name(stage)) >= (int)sizeof(key)) {
        memset(out, 0, sizeof(*out));
        if (sample) memset(sample, 0, sizeof(*sample));
        return 0;
    }
    return build_source(key, season, form, 0, &seed, out, sample);
}

int qlcg_plant_build(const char *id, int season, int form, LpGeometry *out) {
    return qlcg_plant_build_source(id, season, form, out);
}

static int build_stage(const char *id, int stage, int season, int form, double stake, LpGeometry *out) {
    char key[200];
    if (!id || stage < PD_STATE_NORMAL || stage >= PD_STATE_HANGING) {
        memset(out, 0, sizeof(*out));
        return 0;
    }
    if (stage != PD_STATE_NORMAL) {
        if (snprintf(key, sizeof(key), "%s@%s", id, qlcg_pd_state_name(stage)) >= (int)sizeof(key)) {
            memset(out, 0, sizeof(*out));
            return 0;
        }
        id = key;
    }
    if (stake > 0) return build_source(id, season, form, stake, NULL, out, NULL);
    return qlcg_plant_build_source(id, season, form, out);
}

int qlcg_plant_build_growth(const char *id, int stage, int form, LpGeometry *out) {
    return build_stage(id, stage, PD_SEASON_NONE, form, 0, out);
}

int qlcg_plant_build_farm(const char *id, int stage, int season, int form, LpGeometry *out) {
    const PdSpecies *sp = qlcg_pd_species_by_id(id);
    double stake = sp ? pd_num(&sp->base.params, "stakeHeight", 0) : 0;
    return build_stage(id, stage, season, form, stake, out);
}
