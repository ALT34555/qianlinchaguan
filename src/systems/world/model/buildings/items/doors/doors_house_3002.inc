/* 自动生成的公共建筑物品 */
static const float item_doors_house_3002_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,1.85,2.25,-1.25,
    1.25,-0.5,1.5,2.1,
};
static const uint8_t item_doors_house_3002_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},{0,0,1,0,8,3,0},
    {0,4,1,0,8,3,0},{5,2,0,6,8,3,0},{5,4,0,0,2,3,0},{2,4,7,0,8,3,0},{5,0,0,0,8,3,0},
    {1,0,0,0,8,3,0},{0,0,0,0,8,3,0},{0,0,0,0,8,9,0},{2,0,7,0,8,10,0},{11,0,0,0,3,10,0},
    {12,0,0,0,3,10,0},{0,5,1,0,2,3,0},{5,13,0,6,2,3,0},{2,4,6,0,8,10,0},{0,5,1,0,8,3,0},
    {5,13,0,6,8,3,0},{1,4,0,0,8,3,0},{0,0,0,0,3,10,0},{4,0,0,0,3,10,0},{0,1,0,0,14,3,0},
    {0,0,0,0,12,3,0},{4,0,0,0,12,3,0},{4,1,0,0,14,3,0},{0,1,0,0,3,15,0},{4,1,0,0,3,15,0},
};
static const uint8_t item_doors_house_3002_collision_indices[]={
    0,1,2,3,0,1,2,4,5,6,1,7,8,9,10,11,9,10,12,0,1,2,8,13,
    14,15,1,16,17,18,19,20,21,22,23,24,25,26,27,28,29,
};
static const QlcgBuildingColliderPool item_doors_house_3002_collision={item_doors_house_3002_collision_scalars,item_doors_house_3002_collision_boxes,item_doors_house_3002_collision_indices,0};
static const QlcgBuildingSocket item_extension_3914_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3914_d[]={{0,1128,0}};
static const QlcgBuildingDraw item_extension_3915_d[]={{0,1008,0}};
static const QlcgBuildingDraw item_extension_3916_d[]={{0,1440,0}};
static const QlcgBuildingSocket item_extension_3917_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0},{"socket_plant_teng_9c418c6b1a6db560",{-0.7,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"},{"socket_plant_teng_88fe325dd55a027f",{0.5,1.91,0.2215},{0,0,0,1},NULL,0.55,.plant_state="hanging"}};
static const QlcgBuildingDraw item_extension_3917_d[]={{0,696,0}};
static const QlcgBuildingDraw item_extension_3918_d[]={{0,2088,0}};
static const QlcgBuildingSocket item_extension_3919_s[]={{"socket_light_house_2",{0,1.81,0.22},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3919_d[]={{0,1596,0}};
#define ITEM_ROW_item_doors_door_76 {QLCG_BUILDING_ITEM_GENERATED_BASE+173,QLCG_ITEM_DOOR,{"item_doors_door_76","木板门",&item_meshes[173],{1.88,2,0.17},{-0.94,0,-0.0865},{0.94,2,0.0865},item_extension_3914_s,1,item_extension_3914_d,1,"house_3002","house_3002_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,4,0,qlcg_building_material_pool+46,8,1},1897360,604,1128,2.2,2.2,0}
#define ITEM_ROW_item_doors_carved_door_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+174,QLCG_ITEM_DOOR,{"item_doors_carved_door_6","雕花隔扇门",&item_meshes[174],{1.88,2,0.17},{-0.94,0,-0.085},{0.94,2,0.085},item_extension_3914_s,1,item_extension_3915_d,1,"house_3002","house_3002_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,6,0,qlcg_building_material_pool+252250,5,5},1906864,640,1008,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_5 {QLCG_BUILDING_ITEM_GENERATED_BASE+175,QLCG_ITEM_DOOR,{"item_doors_lattice_door_5","花窗隔扇门",&item_meshes[175],{1.88,2,0.18},{-0.94,0,-0.0885},{0.94,2,0.0885},item_extension_3914_s,1,item_extension_3916_d,1,"house_3002","house_3002_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,6,0,qlcg_building_material_pool+249503,13,5},1916560,928,1440,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_77 {QLCG_BUILDING_ITEM_GENERATED_BASE+176,QLCG_ITEM_DOOR,{"item_doors_door_77","藤花装饰门",&item_meshes[176],{1.88,2,0.45},{-0.94,0,-0.2265},{0.94,2,0.2265},item_extension_3917_s,3,item_extension_3917_d,1,"house_3002","house_3002_door_1_plants",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,9,0,qlcg_building_material_pool+251261,8,11},1930576,404,696,2.2,2.2,0}
#define ITEM_ROW_item_doors_curtain_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+177,QLCG_ITEM_DOOR,{"item_doors_curtain_4","有门帘的门",&item_meshes[177],{2.1,2.13,0.27},{-1.05,0,-0.1365},{1.05,2.125,0.1365},item_extension_3914_s,1,item_extension_3918_d,1,"house_3002","house_3002_door_1_curtained",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,7,0,qlcg_building_material_pool+220897,48,20},1936816,1290,2088,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_78 {QLCG_BUILDING_ITEM_GENERATED_BASE+178,QLCG_ITEM_DOOR,{"item_doors_door_78","带红灯笼大门",&item_meshes[178],{1.88,2.21,1},{-0.94,0,-0.5},{0.94,2.21,0.5},item_extension_3919_s,2,item_extension_3919_d,1,"house_3002","house_3002_door_1_lantern",QLCG_BUILDING_ITEM,&item_doors_house_3002_collision,15,0,qlcg_building_material_pool+249554,13,27},1956472,906,1596,2.2,2.2,0}
