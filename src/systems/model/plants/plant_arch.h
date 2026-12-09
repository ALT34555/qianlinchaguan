#ifndef QLCG_PLANT_ARCH_H
#define QLCG_PLANT_ARCH_H

#include "systems/model/lp/lp_builder.h"
#include "plant_def.h"

struct PlantSpeciesFormulaData;
const struct PlantSpeciesFormulaData *qlcg_plant_species_formula(const char *id);

int qlcg_plant_species_build(const PdDef *def, int season, int form, LpBuilder *b);

#endif
