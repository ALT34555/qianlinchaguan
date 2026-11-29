/* 自动生成的公共建筑物品 */
static const float item_doors_house_1001_collision_scalars[]={
    -0.75,0.25,0,2.25,-0.25,-1.25,0.5,1,1.75,2,1.25,0.75,
    1.5,
};
static const uint8_t item_doors_house_1001_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{5,2,1,6,2,3,0},{2,1,7,1,8,3,0},{2,4,7,1,8,3,0},
    {5,2,1,6,9,3,0},{10,1,1,1,2,3,0},{10,4,1,1,2,3,0},{11,2,1,6,2,3,0},{10,1,1,1,9,3,0},
    {10,4,1,1,9,3,0},{2,1,6,1,1,8,0},{2,4,6,1,1,8,0},{2,2,12,6,9,3,0},{2,2,6,6,2,9,0},
};
static const uint8_t item_doors_house_1001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,0,1,2,13,6,7,8,14,
};
static const QlcgBuildingColliderPool item_doors_house_1001_collision={item_doors_house_1001_collision_scalars,item_doors_house_1001_collision_boxes,item_doors_house_1001_collision_indices,0};
static const QlcgBuildingSocket item_extension_652_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_652_d[]={{0,1188,0}};
static const QlcgBuildingDraw item_extension_653_d[]={{0,576,0}};
static const QlcgBuildingDraw item_extension_654_d[]={{0,756,0}};
static const QlcgBuildingDraw item_extension_655_d[]={{0,960,0}};
#define ITEM_ROW_item_doors_wicker_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+41,QLCG_ITEM_DOOR,{"item_doors_wicker_door_1","柴门",&item_meshes[41],{2.23,2.24,0.22},{-1.114127,0,-0.108541},{1.114127,2.235595,0.108541},item_extension_652_s,1,item_extension_652_d,1,"house_1001","house_1001_door_1_wicker",QLCG_BUILDING_ITEM,&item_doors_house_1001_collision,13,0,qlcg_building_material_pool+252500,8,1},406468,578,1188,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_23 {QLCG_BUILDING_ITEM_GENERATED_BASE+42,QLCG_ITEM_DOOR,{"item_doors_door_23","木门",&item_meshes[42],{2.2,2.2,0.22},{-1.1,0,-0.11},{1.1,2.2,0.11},item_extension_652_s,1,item_extension_653_d,1,"house_1001","house_1001_door_1_wooden",QLCG_BUILDING_ITEM,&item_doors_house_1001_collision,8,0,qlcg_building_material_pool+252619,7,14},415780,340,576,2.2,2.2,0}
#define ITEM_ROW_item_doors_bolted_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+43,QLCG_ITEM_DOOR,{"item_doors_bolted_door_1","带门闩的木门",&item_meshes[43],{2.2,2.2,0.23},{-1.1,0,-0.115},{1.1,2.2,0.115},item_extension_652_s,1,item_extension_654_d,1,"house_1001","house_1001_door_1_bolted",QLCG_BUILDING_ITEM,&item_doors_house_1001_collision,8,0,qlcg_building_material_pool+251273,7,14},421012,460,756,2.2,2.2,0}
#define ITEM_ROW_item_doors_curtain_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+44,QLCG_ITEM_DOOR,{"item_doors_curtain_1","带门闩和门帘的木门",&item_meshes[44],{2.2,2.2,0.24},{-1.1,0,-0.1225},{1.1,2.2,0.1225},item_extension_652_s,1,item_extension_655_d,1,"house_1001","house_1001_door_1_curtained",QLCG_BUILDING_ITEM,&item_doors_house_1001_collision,8,0,qlcg_building_material_pool+251273,12,14},428044,578,960,2.2,2.2,0}
