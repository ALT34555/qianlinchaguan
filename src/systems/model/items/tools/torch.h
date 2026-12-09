#ifndef QLCG_TORCH_MODEL_H
#define QLCG_TORCH_MODEL_H

#include "systems/model/buildings/building_material.h"
#include "systems/model/lp/lp_builder.h"

void qlcg_item_torch_build(LpGeometry *geometry, QlcgBuildingMaterialSpan **spans, unsigned *span_count);

#endif
