#ifndef QLCG_SHORE_PLANTS_H
#define QLCG_SHORE_PLANTS_H

#include "../../shore_models.h"
#include "../plant_formula.h"

int qlcg_shore_plant_assemble_formula(LpBuilder *b, int index, int form, double variation,
                                      const PlantFormula *formula);

#endif
