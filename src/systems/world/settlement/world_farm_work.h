#ifndef QLCG_WORLD_FARM_WORK_H
#define QLCG_WORLD_FARM_WORK_H

#include "systems/civilization/world_civ_economy.h"
#include "systems/model/buildings/building_model.h"
#include "systems/model/buildings/camp_layout.h"

typedef struct {
    float foot[3],target[3];
} QlcgFarmWorkPoint;

bool qlcg_farm_plot_work(const QlcgFarmPlot *plot,unsigned station,QlcgFarmWorkPoint *out);
bool qlcg_farm_planter_work(const QlcgBuildingModel *model,int socket_index,int season,QlcgFarmWorkPoint *out);
bool qlcg_farm_planter_part_work(const QlcgSettlementPart *part,const QlcgBuildingModel *model,int socket_index,
                                 int season,QlcgFarmWorkPoint *out);

#endif
