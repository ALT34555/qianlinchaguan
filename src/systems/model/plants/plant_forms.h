/* 植物几何：对齐 PlantForms.ts */
#ifndef QLCG_PLANT_FORMS_H
#define QLCG_PLANT_FORMS_H

#include "core/config.h"
#include "systems/model/lp/lp_builder.h"
#include "systems/model/plants/plant_formula.h"

enum {
    PLANT_MODEL_VARIANT_1 = VEG_FORM_RICH + 1,
    PLANT_MODEL_VARIANT_2,
    PLANT_HANGING_FORM = PLANT_MODEL_VARIANT_2 + 1,
    PLANT_VARIANT_COUNT = 3
};

static inline int qlcg_plant_model_form(int setting, unsigned variant) {
    if (setting == VEG_FORM_SIMPLE) return VEG_FORM_SIMPLE;
    if (setting == VEG_FORM_RICH && variant > 0 && variant < PLANT_VARIANT_COUNT)
        return VEG_FORM_RICH + (int)variant;
    return VEG_FORM_NORMAL;
}

static inline int qlcg_plant_placed_form(int form, int hanging) {
    return form + (hanging ? PLANT_HANGING_FORM : 0);
}

static inline int qlcg_plant_uses_sprite(int category) {
    return category != PLANT_CAT_SHUI && category != PLANT_CAT_CAO;
}

static inline int qlcg_plant_model_variant(int form) {
    return form >= PLANT_MODEL_VARIANT_1 && form <= PLANT_MODEL_VARIANT_2
        ? form - VEG_FORM_RICH : 0;
}

static inline int qlcg_plant_category_has_variants(int category) {
    return category == PLANT_CAT_CAO || category == PLANT_CAT_SHU ||
           category == PLANT_CAT_GUAN || category == PLANT_CAT_SHUI ||
           category == PLANT_CAT_HUA || category == PLANT_CAT_NONG ||
           category == PLANT_CAT_YAO || category == PLANT_CAT_TENG || category == PLANT_CAT_JUN;
}

/* 返回1成功；out 由调用方释放 */
int qlcg_plant_has_release(const char *id);
int qlcg_plant_build_source(const char *id, int season, int form, LpGeometry *out);
uint32_t qlcg_plant_variant_seed(const char *id, unsigned variant);
typedef struct {
    PlantFormula formula;
    unsigned shape_variant;
    LpRgb palette[LP_ORGAN_COUNT];
    LpRgb visible[LP_ORGAN_COUNT];
    int triangles[LP_ORGAN_COUNT];
} PlantFormulaSample;

int qlcg_plant_build_formula(const char *id, int stage, int season, uint32_t seed, int form,
                             LpGeometry *out, PlantFormulaSample *sample);
int qlcg_plant_build(const char *id, int season, int form, LpGeometry *out);
int qlcg_plant_build_growth(const char *id, int stage, int form, LpGeometry *out);
int qlcg_plant_build_farm(const char *id, int stage, int season, int form, LpGeometry *out);

#endif
