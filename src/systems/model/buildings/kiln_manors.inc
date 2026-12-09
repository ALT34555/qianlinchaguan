/* 庄园单元拼装表 */
static LpGeometry kiln_manor_meshes[1011];
#include "house/house_6005/manor/model_data.inc"
#include "house/house_7005/manor/model_data.inc"
#include "house/house_8005/manor/model_data.inc"
#include "house/house_9005/manor/model_data.inc"
static const ExtraModel kiln_manor_models[]={
#include "house/house_6005/manor/models.inc"
#include "house/house_7005/manor/models.inc"
#include "house/house_8005/manor/models.inc"
#include "house/house_9005/manor/models.inc"
};
static const ManorSet kiln_manor_sets[]={{kiln_manor_plans_0,16,"house_6005"},{kiln_manor_plans_1,16,"house_7005"},{kiln_manor_plans_2,16,"house_8005"},{kiln_manor_plans_3,16,"house_9005"}};
