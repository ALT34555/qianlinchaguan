/* 生成：社区中心建筑模型 */
#define FLAG_PLOT_VARIANTS 8
static LpGeometry flag_plot_meshes[56];
#include "flag/flag_0001/model_data.inc"
#include "flag/flag_1001/model_data.inc"
#include "flag/flag_1001/construction/model_data.inc"
#include "flag/flag_2001/model_data.inc"
#include "flag/flag_2001/construction/model_data.inc"
#include "flag/flag_3001/model_data.inc"
#include "flag/flag_3001/construction/model_data.inc"
static const ExtraModel flag_plot_models[]={
#include "flag/flag_0001/models.inc"
#include "flag/flag_1001/models.inc"
#include "flag/flag_1001/construction/models.inc"
#include "flag/flag_2001/models.inc"
#include "flag/flag_2001/construction/models.inc"
#include "flag/flag_3001/models.inc"
#include "flag/flag_3001/construction/models.inc"
};
static const FlagPlotInfo flag_plot_info[]={
#include "flag/flag_0001/rooms.inc"
#include "flag/flag_1001/rooms.inc"
#include "flag/flag_1001/construction/rooms.inc"
#include "flag/flag_2001/rooms.inc"
#include "flag/flag_2001/construction/rooms.inc"
#include "flag/flag_3001/rooms.inc"
#include "flag/flag_3001/construction/rooms.inc"
};
static const int flag_plot_level_offsets[][2]={{0,-1},{8,16},{24,32},{40,48}};
