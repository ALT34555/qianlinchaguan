#ifndef QLCG_PLANT_FORMULA_H
#define QLCG_PLANT_FORMULA_H

#include "systems/model/lp/lp_builder.h"
#include "systems/model/plants/plant_def.h"

#include <stdint.h>

typedef enum {
    PLANT_LAYOUT_UPRIGHT, PLANT_LAYOUT_RADIAL, PLANT_LAYOUT_WHORLED,
    PLANT_LAYOUT_ARCHING, PLANT_LAYOUT_FAN, PLANT_LAYOUT_TRAILING,
    PLANT_LAYOUT_LAYERED, PLANT_LAYOUT_CLUSTERED
} PlantFormulaLayout;

typedef struct {
    int requested_stage, stage, season;
    int declared, legal;
    uint32_t seed, sockets, host_sockets;
    int custom_seed, native_dimensions;
    PlantFormulaLayout layout;
    double height, spread;
    double height_factor, spread_factor, branch_reach, branch_phase, branch_factor;
    double stem_factor, leaf_factor, flower_factor, fruit_factor;
    int branches, leaf_sites;
    const char *spread_key, *branch_key, *leaf_key;
    unsigned profile, seasonal_palette;
} PlantFormula;

/* 评估株型配方，空指针沿用原种子 */
int qlcg_plant_formula_evaluate(const PdSpecies *species, const PdDef *def, int requested_state,
                                int season, const uint32_t *seed, PlantFormula *out);
void qlcg_plant_formula_apply(PdDef *def, const PlantFormula *f);
LpRgb qlcg_plant_formula_color(const PdDef *def, const PlantFormula *f, int organ);
int qlcg_plant_formula_socket(const PlantFormula *f, int socket_kind);
void qlcg_plant_formula_tint(const PlantFormula *f, LpBuilder *builder);
void qlcg_plant_formula_finish(const PlantFormula *f, LpGeometry *g);

#endif

