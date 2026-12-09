/* 庄园单元拼装表 */
static LpGeometry aether_manor_meshes[998];
#include "aether_manor_collision_data.inc"
#include "house/house_6007/manor/model_data.inc"
#include "house/house_7007/manor/model_data.inc"
#include "house/house_8007/manor/model_data.inc"
#include "house/house_9007/manor/model_data.inc"
static const ExtraModel aether_manor_models[]={
#include "house/house_6007/manor/models.inc"
#include "house/house_7007/manor/models.inc"
#include "house/house_8007/manor/models.inc"
#include "house/house_9007/manor/models.inc"
};
static const ManorSet aether_manor_sets[]={{aether_manor_plans_0,16,"house_6007"},{aether_manor_plans_1,16,"house_7007"},{aether_manor_plans_2,16,"house_8007"},{aether_manor_plans_3,16,"house_9007"}};
