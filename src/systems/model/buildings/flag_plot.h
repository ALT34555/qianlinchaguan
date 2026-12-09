#ifndef QLCG_FLAG_PLOT_H
#define QLCG_FLAG_PLOT_H

#include "camp_layout.h"

enum { QLCG_FLAG_PLOT_BASE=12000 };

bool qlcg_flag_plot_part(int level,uint32_t seed,bool construction,int turn,QlcgSettlementPart *out);
int qlcg_flag_plot_level(int model);
bool qlcg_flag_plot_room_hit(const QlcgSettlementPart *part,float x,float z);
float qlcg_flag_plot_cloth_distance(int model,const float origin[3],const float ray[3]);

#endif
