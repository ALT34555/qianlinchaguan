#ifndef QLCG_PLANT_LOD_H
#define QLCG_PLANT_LOD_H

#include "systems/model/lp/lp_builder.h"

/* 预算内整器官裁剪并保挂点 */
void qlcg_plant_fit_budget(LpBuilder *builder, int budget);

#endif
