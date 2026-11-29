/* 自动生成的公共建筑物品 */
static const float item_doors_house_4002_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,1.5,2.25,-1.25,
    1.25,-0.5,2.1,
};
static const uint8_t item_doors_house_4002_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},{0,0,1,0,8,3,0},
    {0,4,1,0,8,3,0},{5,2,0,6,8,3,0},{2,4,7,0,8,3,0},{5,0,0,0,8,3,0},{1,0,0,0,8,3,0},
    {0,0,0,0,8,3,0},{1,0,0,0,2,3,0},{0,0,0,0,2,8,0},{4,0,0,0,2,9,0},{2,0,7,0,8,10,0},
    {11,0,0,0,3,10,0},{12,0,0,0,3,10,0},{12,0,0,0,2,0,0},{11,0,0,0,2,0,0},{0,5,1,0,2,3,0},
    {5,13,0,6,2,3,0},{2,4,6,0,8,10,0},{0,5,1,0,8,3,0},{5,13,0,6,8,3,0},{1,4,0,0,8,3,0},
    {0,0,0,0,3,10,0},{4,0,0,0,3,10,0},{0,1,0,0,9,3,0},{0,0,0,0,12,3,0},{4,0,0,0,12,3,0},
    {4,1,0,0,9,3,0},{0,1,0,0,3,14,0},{4,1,0,0,3,14,0},
};
static const uint8_t item_doors_house_4002_collision_indices[]={
    0,1,2,3,0,1,2,4,5,6,1,2,7,8,9,10,11,12,13,0,1,2,7,14,
    15,16,17,18,1,19,20,21,22,23,24,25,26,27,28,29,30,31,32,
};
static const QlcgBuildingColliderPool item_doors_house_4002_collision={item_doors_house_4002_collision_scalars,item_doors_house_4002_collision_boxes,item_doors_house_4002_collision_indices,0};
static const QlcgBuildingSocket item_extension_6170_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6170_d[]={{0,1380,0}};
static const QlcgBuildingDraw item_extension_6171_d[]={{0,1008,0},{1008,216,2},{1224,36,0}};
static const QlcgBuildingDraw item_extension_6172_d[]={{0,1440,0},{1440,216,2},{1656,36,0}};
static const QlcgBuildingSocket item_extension_6173_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_9c418c6b1a6db560",{-0.7,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_88fe325dd55a027f",{0.5,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_6173_d[]={{0,948,0}};
static const QlcgBuildingDraw item_extension_6174_d[]={{0,2340,0}};
static const QlcgBuildingSocket item_extension_6175_s[]={{"socket_light_house_2",{0,1.81,0.22},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_6175_d[]={{0,1596,0},{1596,216,2},{1812,36,0}};
#define ITEM_ROW_item_doors_door_99 {QLCG_BUILDING_ITEM_GENERATED_BASE+227,QLCG_ITEM_DOOR,{"item_doors_door_99","木板门",&item_meshes[227],{1.88,2,0.17},{-0.94,0,-0.0865},{0.94,2,0.0865},item_extension_6170_s,1,item_extension_6170_d,1,"house_4002","house_4002_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,4,0,qlcg_building_material_pool+251620,10,1},2604244,772,1380,2.2,2.2,0}
#define ITEM_ROW_item_doors_carved_door_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+228,QLCG_ITEM_DOOR,{"item_doors_carved_door_8","雕花隔扇门",&item_meshes[228],{1.88,2,0.17},{-0.94,0,-0.085},{0.94,2,0.085},item_extension_6170_s,1,item_extension_6171_d,3,"house_4002","house_4002_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,6,0,qlcg_building_material_pool+252250,7,5},2616268,808,1260,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+229,QLCG_ITEM_DOOR,{"item_doors_lattice_door_7","花窗隔扇门",&item_meshes[229],{1.88,2,0.18},{-0.94,0,-0.0885},{0.94,2,0.0885},item_extension_6170_s,1,item_extension_6172_d,3,"house_4002","house_4002_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,6,0,qlcg_building_material_pool+249503,15,5},2628484,1096,1692,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_100 {QLCG_BUILDING_ITEM_GENERATED_BASE+230,QLCG_ITEM_DOOR,{"item_doors_door_100","藤花装饰门",&item_meshes[230],{1.88,2,0.45},{-0.94,0,-0.2265},{0.94,2,0.2265},item_extension_6173_s,3,item_extension_6173_d,1,"house_4002","house_4002_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,9,0,qlcg_building_material_pool+251261,10,11},2645020,572,948,2.2,2.2,0}
#define ITEM_ROW_item_doors_curtain_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+231,QLCG_ITEM_DOOR,{"item_doors_curtain_5","有门帘的门",&item_meshes[231],{2.1,2.13,0.27},{-1.05,0,-0.1365},{1.05,2.125,0.1365},item_extension_6170_s,1,item_extension_6174_d,1,"house_4002","house_4002_door_1_curtained",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,9,0,qlcg_building_material_pool+220897,50,20},2653780,1458,2340,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_101 {QLCG_BUILDING_ITEM_GENERATED_BASE+232,QLCG_ITEM_DOOR,{"item_doors_door_101","带红灯笼大门",&item_meshes[232],{1.88,2.21,1},{-0.94,0,-0.5},{0.94,2.21,0.5},item_extension_6175_s,2,item_extension_6175_d,3,"house_4002","house_4002_door_1_lantern",QLCG_BUILDING_ITEM,&item_doors_house_4002_collision,15,0,qlcg_building_material_pool+249554,15,29},2675956,1074,1848,2.2,2.2,0}
