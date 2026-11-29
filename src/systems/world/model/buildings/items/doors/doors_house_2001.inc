/* 自动生成的公共建筑物品 */
static const float item_doors_house_2001_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1.75,1,2.25,1.85,1.5,
    1.25,2.1,
};
static const uint8_t item_doors_house_2001_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{0,0,1,0,7,3,0},{0,4,1,0,7,3,0},
    {5,2,0,6,7,3,0},{2,2,8,6,7,3,0},{5,4,0,0,2,3,0},{5,4,0,0,7,3,0},{2,4,6,0,7,9,0},
    {0,5,1,0,0,7,0},{5,5,0,0,0,7,0},{2,5,8,0,7,10,0},{1,4,0,0,7,3,0},{0,0,0,0,3,9,0},
    {4,0,0,0,3,9,0},{0,1,0,0,11,3,0},{0,0,0,0,12,3,0},{4,0,0,0,12,3,0},{4,1,0,0,11,3,0},
    {0,1,0,0,3,13,0},{4,1,0,0,3,13,0},
};
static const uint8_t item_doors_house_2001_collision_indices[]={
    0,1,2,3,4,5,0,1,2,6,1,7,8,9,10,11,12,13,14,15,16,17,18,19,
    20,21,
};
static const QlcgBuildingColliderPool item_doors_house_2001_collision={item_doors_house_2001_collision_scalars,item_doors_house_2001_collision_boxes,item_doors_house_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_2037_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2037_d[]={{0,1320,0}};
static const QlcgBuildingDraw item_extension_2038_d[]={{0,936,0}};
static const QlcgBuildingDraw item_extension_2039_d[]={{0,1464,0}};
static const QlcgBuildingDraw item_extension_2040_d[]={{0,1848,0}};
static const QlcgBuildingDraw item_extension_2041_d[]={{0,648,0}};
static const QlcgBuildingSocket item_extension_2042_s[]={{"socket_light_house_2",{0,1.81,0.22525},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2042_d[]={{0,888,0}};
#define ITEM_ROW_item_doors_carved_door_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+106,QLCG_ITEM_DOOR,{"item_doors_carved_door_2","雕花木门",&item_meshes[106],{1.88,2,0.16},{-0.94,0,-0.08},{0.94,2,0.08},item_extension_2037_s,1,item_extension_2037_d,1,"house_2001","house_2001_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,6,0,qlcg_building_material_pool+253102,4,1},958672,728,1320,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+107,QLCG_ITEM_DOOR,{"item_doors_lattice_door_1","花窗木门",&item_meshes[107],{1.88,2,0.18},{-0.94,0,-0.0885},{0.94,2,0.0885},item_extension_2037_s,1,item_extension_2038_d,1,"house_2001","house_2001_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,6,0,qlcg_building_material_pool+249503,8,1},970048,592,936,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_48 {QLCG_BUILDING_ITEM_GENERATED_BASE+108,QLCG_ITEM_DOOR,{"item_doors_door_48","红漆门",&item_meshes[108],{1.88,2,0.19},{-0.94,0,-0.09525},{0.94,2,0.09525},item_extension_2037_s,1,item_extension_2039_d,1,"house_2001","house_2001_door_1_red",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,4,0,qlcg_building_material_pool+253082,4,7},979024,592,1464,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_49 {QLCG_BUILDING_ITEM_GENERATED_BASE+109,QLCG_ITEM_DOOR,{"item_doors_door_49","铆钉加固木门",&item_meshes[109],{1.9,2,0.22},{-0.95,0,-0.10875},{0.95,2,0.10875},item_extension_2037_s,1,item_extension_2040_d,1,"house_2001","house_2001_door_1_riveted",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,4,0,qlcg_building_material_pool+253058,4,7},989056,752,1848,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_50 {QLCG_BUILDING_ITEM_GENERATED_BASE+110,QLCG_ITEM_DOOR,{"item_doors_door_50","带门把木门",&item_meshes[110],{1.88,2,0.23},{-0.94,0,-0.117},{0.94,2,0.117},item_extension_2037_s,1,item_extension_2041_d,1,"house_2001","house_2001_door_1_handle",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,4,0,qlcg_building_material_pool+2725,1,7},1001776,432,648,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_51 {QLCG_BUILDING_ITEM_GENERATED_BASE+111,QLCG_ITEM_DOOR,{"item_doors_door_51","带灯笼红漆门",&item_meshes[111],{1.88,2.21,1.01},{-0.94,0,-0.50525},{0.94,2.21,0.50525},item_extension_2042_s,2,item_extension_2042_d,1,"house_2001","house_2001_door_1_lantern",QLCG_BUILDING_ITEM,&item_doors_house_2001_collision,16,0,qlcg_building_material_pool+252605,7,11},1008256,406,888,2.2,2.2,0}
