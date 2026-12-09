/* 物种构型与配方共享有序注册表 */
#include "plant_arch.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/shu/shu_model.h"
#include "plant_forms.h"

#include <string.h>

#define DECLARE_FORMULA(category, name) \
    extern const PlantSpeciesFormulaData qlcg_species_formula_##category##_##name;
#define PLANT_SPECIES(category, name) \
    void qlcg_plant_##category##_##name(LpBuilder *, const PdDef *, int, int); \
    DECLARE_FORMULA(category, name)
#define SHORE_SPECIES(category, name) DECLARE_FORMULA(category, name)
#include "plant_species.inc"
#undef SHORE_SPECIES
#undef PLANT_SPECIES
#undef DECLARE_FORMULA

typedef struct {
    const char *id;
    void (*build)(LpBuilder *, const PdDef *, int, int);
    const PlantSpeciesFormulaData *formula;
} PlantModel;

#define PLANT_SPECIES(category, name) \
    { #category "." #name, qlcg_plant_##category##_##name, &qlcg_species_formula_##category##_##name },
#define SHORE_SPECIES(category, name) \
    { #category "." #name, NULL, &qlcg_species_formula_##category##_##name },
static const PlantModel models[] = {
#include "plant_species.inc"
};
#undef SHORE_SPECIES
#undef PLANT_SPECIES

#define MODEL_COUNT (sizeof models / sizeof *models)

static const PlantModel *find_model(const char *id) {
    if (!id) return NULL;
    size_t length = strcspn(id, "@");
    size_t lo = 0, hi = MODEL_COUNT;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const char *key = models[mid].id;
        int order = strncmp(id, key, length);
        if (!order && key[length] == '\0') return &models[mid];
        if (order <= 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

const PlantSpeciesFormulaData *qlcg_plant_species_formula(const char *id) {
    const PlantModel *model = find_model(id);
    return model ? model->formula : NULL;
}

int qlcg_plant_species_build(const PdDef *def, int season, int form, LpBuilder *b) {
    const PlantModel *model = find_model(def->id);
    if (!model || !model->build) return 0;
    model->build(b, def, season, form);
    if (form == VEG_FORM_SIMPLE && def->category == PLANT_CAT_SHU &&
        (def->state == PD_STATE_FLOWERING || def->state == PD_STATE_FRUITING))
        qlcg_pa_shu_reproductive_simple(b, def);
    return 1;
}
