/* 庄园单元拼装表 */
static LpGeometry sylvan_manor_meshes[1002];
#include "sylvan_manor_collision_data.inc"
#include "house/house_6006/manor/model_data.inc"
#include "house/house_7006/manor/model_data.inc"
#include "house/house_8006/manor/model_data.inc"
#include "house/house_9006/manor/model_data.inc"
static const ExtraModel sylvan_manor_models[]={
#include "house/house_6006/manor/models.inc"
#include "house/house_7006/manor/models.inc"
#include "house/house_8006/manor/models.inc"
#include "house/house_9006/manor/models.inc"
};
static const ManorSet sylvan_manor_sets[]={{sylvan_manor_plans_0,16,"house_6006"},{sylvan_manor_plans_1,16,"house_7006"},{sylvan_manor_plans_2,16,"house_8006"},{sylvan_manor_plans_3,16,"house_9006"}};
