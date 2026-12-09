/* 水岸成品模型表 */
static LpGeometry waterfront_meshes[196];
#include "house/house_6002/model_data.inc"
#include "house/house_7002/model_data.inc"
#include "house/house_8002/model_data.inc"
#include "house/house_9002/model_data.inc"
static const ExtraModel waterfront_models[]={
#include "house/house_6002/models.inc"
#include "house/house_7002/models.inc"
#include "house/house_8002/models.inc"
#include "house/house_9002/models.inc"
};
static const ExtraPack waterfront_packs[]={
{"house_6002","河埠砖宅",0,49,.manor=15},
{"house_7002","水岸别墅",49,49,.manor=16},
{"house_8002","光伏水庭",98,49,.manor=17},
{"house_9002","悬挑河埠公馆",147,49,.manor=18}
};
