/* 自动生成的公共建筑物品 */
static const float item_doors_house_1002_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,1.5,2.25,1,1.75,-0.75,
    0.75,
};
static const uint8_t item_doors_house_1002_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,3,8,0},{5,2,0,6,3,8,0},
    {2,2,9,6,10,8,0},{1,2,0,6,3,8,0},{5,4,0,0,2,3,0},{5,4,0,0,3,8,0},{11,4,0,0,10,8,0},
    {12,4,0,0,10,8,0},{1,4,0,0,3,8,0},{4,4,0,0,3,8,0},{0,4,0,0,10,8,0},{11,0,0,0,10,3,0},
    {12,0,0,0,10,3,0},{0,0,0,0,10,3,0},
};
static const uint8_t item_doors_house_1002_collision_indices[]={
    0,1,2,3,0,1,2,4,5,6,1,7,8,9,10,11,12,13,14,15,16,
};
static const QlcgBuildingColliderPool item_doors_house_1002_collision={item_doors_house_1002_collision_scalars,item_doors_house_1002_collision_boxes,item_doors_house_1002_collision_indices,0};
static const QlcgBuildingSocket item_extension_790_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_790_d[]={{0,552,0}};
static const QlcgBuildingDraw item_extension_791_d[]={{0,1152,0}};
static const QlcgBuildingSocket item_extension_792_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_d275f37fcefdb8ae",{-0.7,1.91,0.2425},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_7faf62cc0e2ee1fb",{0.5,1.91,0.2425},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_792_d[]={{0,624,0}};
static const QlcgBuildingDraw item_extension_793_d[]={{0,768,0}};
#define ITEM_ROW_item_doors_door_25 {QLCG_BUILDING_ITEM_GENERATED_BASE+47,QLCG_ITEM_DOOR,{"item_doors_door_25","木板门",&item_meshes[47],{2.2,2.2,0.24},{-1.1,0,-0.12},{1.1,2.2,0.12},item_extension_790_s,1,item_extension_790_d,1,"house_1002","house_1002_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_1002_collision,4,0,qlcg_building_material_pool+253086,2,1},446200,292,552,2.2,2.2,0}
#define ITEM_ROW_item_doors_carved_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+48,QLCG_ITEM_DOOR,{"item_doors_carved_door_1","雕花木门",&item_meshes[48],{2.2,2.2,0.24},{-1.1,0,-0.12},{1.1,2.2,0.12},item_extension_790_s,1,item_extension_791_d,1,"house_1002","house_1002_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_1002_collision,6,0,qlcg_building_material_pool+252516,8,5},450808,720,1152,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_26 {QLCG_BUILDING_ITEM_GENERATED_BASE+49,QLCG_ITEM_DOOR,{"item_doors_door_26","植物装饰的门",&item_meshes[49],{2.2,2.2,0.49},{-1.1,0,-0.2475},{1.1,2.2,0.2475},item_extension_792_s,3,item_extension_792_d,1,"house_1002","house_1002_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_1002_collision,11,0,qlcg_building_material_pool+253224,3,11},461752,340,624,2.2,2.2,0}
#define ITEM_ROW_item_doors_curtain_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+50,QLCG_ITEM_DOOR,{"item_doors_curtain_2","有门帘的门",&item_meshes[50],{2.2,2.2,0.34},{-1.1,0,-0.169658},{1.1,2.2,0.169658},item_extension_790_s,1,item_extension_793_d,1,"house_1002","house_1002_door_1_curtained",QLCG_BUILDING_ITEM,&item_doors_house_1002_collision,4,0,qlcg_building_material_pool+253086,4,1},467080,414,768,2.2,2.2,0}
