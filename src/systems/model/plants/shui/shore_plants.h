#ifndef QLCG_SHORE_PLANTS_H
#define QLCG_SHORE_PLANTS_H

#include "systems/model/plants/plant_formula.h"

enum { SHORE_PLANT_COUNT = 8 };

int qlcg_shore_plant_index(const char *id);
int qlcg_shore_plant_assemble_formula(LpBuilder *b, int index, int simple, double variation,
                                      const PlantFormula *formula);

#endif
