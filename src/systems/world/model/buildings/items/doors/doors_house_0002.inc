/* 自动生成的公共建筑物品 */
static const float item_doors_house_0002_collision_scalars[]={
    -1,0.25,0.5,0,2.5,-0.75,-0.25,-1.25,2.25,0.75,1,1.75,
    1.25,3,2,
};
static const uint8_t item_doors_house_0002_collision_boxes[][7]={
    {0,1,2,1,3,4,0},{5,6,1,1,3,4,0},{7,6,1,1,3,4,0},{7,1,1,1,8,4,0},{5,6,9,1,8,4,0},
    {3,1,10,1,11,4,0},{12,1,1,1,3,4,0},{12,6,1,1,3,4,0},{9,3,1,2,3,4,0},{12,1,1,1,8,4,0},
    {12,6,1,1,8,4,0},{9,6,1,1,11,4,0},{1,6,1,1,11,4,0},{6,1,1,1,1,8,0},{3,6,2,1,1,8,0},
    {1,1,1,1,2,11,0},{7,1,1,1,3,4,0},{7,6,1,1,8,4,0},{3,6,10,1,11,13,0},{9,6,1,1,3,4,0},
    {5,1,1,1,11,4,0},{3,1,2,1,11,13,0},{9,1,1,1,11,4,0},{5,1,1,1,1,8,0},{1,1,9,1,2,14,0},
    {0,6,2,1,3,4,0},{7,3,1,2,8,4,0},{3,6,10,1,11,4,0},{12,3,1,2,3,4,0},{12,3,1,2,8,4,0},
    {5,1,1,1,2,9,0},{6,1,9,1,11,4,0},{3,1,2,1,10,11,0},{9,1,1,1,8,4,0},
};
static const uint8_t item_doors_house_0002_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,1,2,3,17,18,6,7,
    19,9,10,20,21,22,14,23,24,25,16,26,27,28,19,29,14,30,31,32,33,
};
static const QlcgBuildingColliderPool item_doors_house_0002_collision={item_doors_house_0002_collision_scalars,item_doors_house_0002_collision_boxes,item_doors_house_0002_collision_indices,0};
static const QlcgBuildingSocket item_extension_371_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_371_d[]={{0,600,0}};
static const QlcgBuildingDraw item_extension_372_d[]={{0,1044,0}};
static const QlcgBuildingSocket item_extension_373_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_7b55a81d2c2e0c80",{-0.78,2.26,0.250831},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_018025b80302f075",{0.6,2.26,0.250831},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_373_d[]={{0,1068,0}};
#define ITEM_ROW_item_doors_door_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+12,QLCG_ITEM_DOOR,{"item_doors_door_7","木板门",&item_meshes[12],{2.4,2.5,0.34},{-1.2,0,-0.172443},{1.2,2.503923,0.172443},item_extension_371_s,1,item_extension_371_d,1,"house_0002","house_0002_door_1_woodplank",QLCG_BUILDING_ITEM,&item_doors_house_0002_collision,16,0,qlcg_building_material_pool+253245,3,1},185800,326,600,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+13,QLCG_ITEM_DOOR,{"item_doors_door_8","骨头装饰的木板门",&item_meshes[13],{2.4,3.1,0.48},{-1.2,0,-0.239849},{1.2,3.100376,0.239849},item_extension_371_s,1,item_extension_372_d,1,"house_0002","house_0002_door_1_boneplank",QLCG_BUILDING_ITEM,&item_doors_house_0002_collision,17,0,qlcg_building_material_pool+253248,3,17},190912,502,1044,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_9 {QLCG_BUILDING_ITEM_GENERATED_BASE+14,QLCG_ITEM_DOOR,{"item_doors_door_9","叶片装饰的木板门",&item_meshes[14],{2.4,2.55,0.58},{-1.2,0,-0.288994},{1.2,2.549273,0.288994},item_extension_373_s,3,item_extension_373_d,1,"house_0002","house_0002_door_1_leafplank",QLCG_BUILDING_ITEM,&item_doors_house_0002_collision,12,0,qlcg_building_material_pool+252911,6,34},199024,680,1068,2.2,2.2,0}
