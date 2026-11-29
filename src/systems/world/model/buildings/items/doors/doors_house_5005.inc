/* 自动生成的公共建筑物品 */
static const float item_doors_house_5005_collision_scalars[]={
    0.25,-0.25,1.25,0,2,-1.25,-0.5,1,2.1,0.75,0.5,1.75,
    1.5,-0.75,
};
static const uint8_t item_doors_house_5005_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,1,0,0,3,4,0},{6,1,7,0,4,8,0},{9,3,0,10,11,4,0},{2,1,0,0,4,8,0},
    {9,0,0,0,3,11,0},{3,0,10,0,3,12,0},{13,0,0,0,3,12,0},{5,1,0,0,4,8,0},{13,3,0,10,11,4,0},
    {7,1,10,0,4,8,0},{3,1,10,0,4,8,0},{13,0,0,0,3,11,0},{0,0,9,0,3,12,0},{3,1,7,0,11,4,0},
    {9,0,0,0,11,4,0},{13,0,0,0,11,4,0},
};
static const uint8_t item_doors_house_5005_collision_indices[]={
    0,1,2,3,4,5,6,7,0,1,8,9,10,11,12,13,0,1,8,14,4,15,5,6,
    7,0,1,8,14,4,13,16,12,0,1,2,3,4,6,5,7,
};
static const QlcgBuildingColliderPool item_doors_house_5005_collision={item_doors_house_5005_collision_scalars,item_doors_house_5005_collision_boxes,item_doors_house_5005_collision_indices,0};
static const QlcgBuildingSocket item_extension_11591_s[]={{"socket_light_house_2",{0.72,1.71,0.2592},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_11591_d[]={{0,2460,0},{2460,252,2}};
static const QlcgBuildingSocket item_extension_11592_s[]={{"socket_light_house_2",{-0.72,1.71,0.2592},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_11592_d[]={{0,2892,0},{2892,252,2}};
static const QlcgBuildingDraw item_extension_11669_d[]={{0,1776,0},{1776,252,2}};
static const QlcgBuildingDraw item_extension_11670_d[]={{0,1560,0},{1560,252,2}};
#define ITEM_ROW_item_doors_carved_door_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+307,QLCG_ITEM_DOOR,{"item_doors_carved_door_11","漆木铜饰门",&item_meshes[307],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_11591_s,2,item_extension_11591_d,2,"house_5005","house_5005_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_5005_collision,8,0,qlcg_building_material_pool+248467,19,1},4140208,1416,2712,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_138 {QLCG_BUILDING_ITEM_GENERATED_BASE+308,QLCG_ITEM_DOOR,{"item_doors_door_138","熟铁固木门",&item_meshes[308],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_11592_s,2,item_extension_11592_d,2,"house_5005","house_5005_door_1_iron",QLCG_BUILDING_ITEM,&item_doors_house_5005_collision,8,0,qlcg_building_material_pool+250624,13,9},4162624,1392,3144,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_10 {QLCG_BUILDING_ITEM_GENERATED_BASE+309,QLCG_ITEM_DOOR,{"item_doors_lattice_door_10","木棂嵌窗门",&item_meshes[309],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_11591_s,2,item_extension_11591_d,2,"house_5005","house_5005_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_5005_collision,9,0,qlcg_building_material_pool+250610,13,17},4185616,1416,2712,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_139 {QLCG_BUILDING_ITEM_GENERATED_BASE+310,QLCG_ITEM_DOOR,{"item_doors_door_139","靛木横棂灯门",&item_meshes[310],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_11592_s,2,item_extension_11669_d,2,"house_5005","house_5005_door_1_slatted",QLCG_BUILDING_ITEM,&item_doors_house_5005_collision,8,0,qlcg_building_material_pool+250191,15,26},4208032,1276,2028,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_140 {QLCG_BUILDING_ITEM_GENERATED_BASE+311,QLCG_ITEM_DOOR,{"item_doors_door_140","漆木铜框灯门",&item_meshes[311],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_11591_s,2,item_extension_11670_d,2,"house_5005","house_5005_door_1_panelled",QLCG_BUILDING_ITEM,&item_doors_house_5005_collision,8,0,qlcg_building_material_pool+251708,11,34},4227400,1132,1812,2.2,2.2,0}
