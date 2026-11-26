#ifndef QLCG_FLAG_PLOT_H
#define QLCG_FLAG_PLOT_H

#include "camp_layout.h"

enum { QLCG_FLAG_PLOT_BASE=12000 };

bool qlcg_flag_plot_part(int level,uint32_t seed,bool construction,int turn,QlcgSettlementPart *out);
int qlcg_flag_plot_level(int model);
bool qlcg_flag_plot_room_hit(const QlcgSettlementPart *part,float x,float z);

#endif
