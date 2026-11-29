/* 自动生成的公共建筑物品 */
static const float item_doors_house_5002_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,1.5,2.25,-1.25,
    1.25,-0.5,2.1,
};
static const uint8_t item_doors_house_5002_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},{0,0,1,0,8,3,0},
    {0,4,1,0,8,3,0},{5,2,0,6,8,3,0},{2,4,7,0,8,3,0},{5,0,0,0,8,3,0},{1,0,0,0,8,3,0},
    {0,0,0,0,8,3,0},{1,0,0,0,2,3,0},{0,0,0,0,2,8,0},{4,0,0,0,2,9,0},{2,0,7,0,8,10,0},
    {11,0,0,0,3,10,0},{12,0,0,0,3,10,0},{12,0,0,0,2,0,0},{11,0,0,0,2,0,0},{0,5,1,0,2,3,0},
    {5,13,0,6,2,3,0},{2,4,6,0,8,10,0},{0,5,1,0,8,3,0},{5,13,0,6,8,3,0},{1,4,0,0,8,3,0},
    {0,0,0,0,3,10,0},{4,0,0,0,3,10,0},{0,1,0,0,9,3,0},{0,0,0,0,12,3,0},{4,0,0,0,12,3,0},
    {4,1,0,0,9,3,0},{0,1,0,0,3,14,0},{4,1,0,0,3,14,0},
};
static const uint8_t item_doors_house_5002_collision_indices[]={
    0,1,2,3,0,1,2,4,5,6,1,2,7,8,9,10,11,12,13,0,1,2,7,14,
    15,16,17,18,1,19,20,21,22,23,24,25,26,27,28,29,30,31,32,
};
static const QlcgBuildingColliderPool item_doors_house_5002_collision={item_doors_house_5002_collision_scalars,item_doors_house_5002_collision_boxes,item_doors_house_5002_collision_indices,0};
static const QlcgBuildingSocket item_extension_9621_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_9621_d[]={{0,1380,0},{1380,216,2}};
static const QlcgBuildingDraw item_extension_9622_d[]={{0,1008,0},{1008,216,2},{1224,36,0},{1260,216,2}};
static const QlcgBuildingDraw item_extension_9623_d[]={{0,1440,0},{1440,216,2},{1656,36,0},{1692,216,2}};
static const QlcgBuildingSocket item_extension_9624_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_9c418c6b1a6db560",{-0.7,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_88fe325dd55a027f",{0.5,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_9624_d[]={{0,948,0},{948,216,2}};
static const QlcgBuildingDraw item_extension_9625_d[]={{0,2340,0},{2340,216,2}};
static const QlcgBuildingSocket item_extension_9626_s[]={{"socket_light_house_2",{0,1.81,0.22},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_9626_d[]={{0,1596,0},{1596,216,2},{1812,36,0},{1848,216,2}};
#define ITEM_ROW_item_doors_door_125 {QLCG_BUILDING_ITEM_GENERATED_BASE+288,QLCG_ITEM_DOOR,{"item_doors_door_125","木板门",&item_meshes[288],{1.88,2,0.17},{-0.94,0,-0.0865},{0.94,2,0.0865},item_extension_9621_s,1,item_extension_9621_d,2,"house_5002","house_5002_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,4,0,qlcg_building_material_pool+251620,11,1},3572368,916,1596,2.2,2.2,0}
#define ITEM_ROW_item_doors_carved_door_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+289,QLCG_ITEM_DOOR,{"item_doors_carved_door_10","雕花隔扇门",&item_meshes[289],{1.88,2,0.17},{-0.94,0,-0.085},{0.94,2,0.085},item_extension_9621_s,1,item_extension_9622_d,4,"house_5002","house_5002_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,6,0,qlcg_building_material_pool+252250,8,5},3586552,952,1476,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_9 {QLCG_BUILDING_ITEM_GENERATED_BASE+290,QLCG_ITEM_DOOR,{"item_doors_lattice_door_9","花窗隔扇门",&item_meshes[290],{1.88,2,0.18},{-0.94,0,-0.0885},{0.94,2,0.0885},item_extension_9621_s,1,item_extension_9623_d,4,"house_5002","house_5002_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,6,0,qlcg_building_material_pool+249503,16,5},3600928,1240,1908,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_126 {QLCG_BUILDING_ITEM_GENERATED_BASE+291,QLCG_ITEM_DOOR,{"item_doors_door_126","藤花装饰门",&item_meshes[291],{1.88,2,0.45},{-0.94,0,-0.2265},{0.94,2,0.2265},item_extension_9624_s,3,item_extension_9624_d,2,"house_5002","house_5002_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,9,0,qlcg_building_material_pool+251261,11,11},3619624,716,1164,2.2,2.2,0}
#define ITEM_ROW_item_doors_curtain_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+292,QLCG_ITEM_DOOR,{"item_doors_curtain_6","有门帘的门",&item_meshes[292],{2.1,2.13,0.27},{-1.05,0,-0.1365},{1.05,2.125,0.1365},item_extension_9621_s,1,item_extension_9625_d,2,"house_5002","house_5002_door_1_curtained",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,9,0,qlcg_building_material_pool+220897,51,20},3630544,1602,2556,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_127 {QLCG_BUILDING_ITEM_GENERATED_BASE+293,QLCG_ITEM_DOOR,{"item_doors_door_127","带红灯笼大门",&item_meshes[293],{1.88,2.21,1},{-0.94,0,-0.5},{0.94,2.21,0.5},item_extension_9626_s,2,item_extension_9626_d,4,"house_5002","house_5002_door_1_lantern",QLCG_BUILDING_ITEM,&item_doors_house_5002_collision,15,0,qlcg_building_material_pool+249554,16,29},3654880,1218,2064,2.2,2.2,0}
