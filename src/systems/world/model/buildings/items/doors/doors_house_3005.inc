/* 自动生成的公共建筑物品 */
static const float item_doors_house_3005_collision_scalars[]={
    0.25,-0.25,1.25,0,2,-1.25,-0.5,1,2.1,0.75,0.5,1.75,
    1.5,-0.75,
};
static const uint8_t item_doors_house_3005_collision_boxes[][7]={
    {0,1,2,0,3,4,0},{5,1,0,0,3,4,0},{6,1,7,0,4,8,0},{9,3,0,10,11,4,0},{2,1,0,0,4,8,0},
    {9,0,0,0,12,11,0},{5,1,0,0,4,8,0},{13,3,0,10,11,4,0},{7,1,10,0,4,8,0},{3,1,10,0,4,8,0},
    {13,0,0,0,12,11,0},{3,1,7,0,11,4,0},{9,0,0,0,11,4,0},{3,0,10,0,9,7,0},{13,0,0,0,11,4,0},
};
static const uint8_t item_doors_house_3005_collision_indices[]={
    0,1,2,3,4,5,0,1,6,7,8,9,10,0,1,6,11,4,12,5,0,1,6,11,
    4,13,14,10,0,1,2,3,4,13,5,
};
static const QlcgBuildingColliderPool item_doors_house_3005_collision={item_doors_house_3005_collision_scalars,item_doors_house_3005_collision_boxes,item_doors_house_3005_collision_indices,0};
static const QlcgBuildingSocket item_extension_4715_s[]={{"socket_light_house_2",{0.72,1.71,0.2592},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4715_d[]={{0,2244,0}};
static const QlcgBuildingSocket item_extension_4716_s[]={{"socket_light_house_2",{-0.72,1.71,0.2592},{0,0,0,1},NULL,0},{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_4716_d[]={{0,2676,0}};
static const QlcgBuildingDraw item_extension_4775_d[]={{0,1560,0}};
static const QlcgBuildingDraw item_extension_4776_d[]={{0,1344,0}};
#define ITEM_ROW_item_doors_carved_door_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+203,QLCG_ITEM_DOOR,{"item_doors_carved_door_7","漆木铜饰门",&item_meshes[203],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_4715_s,2,item_extension_4715_d,1,"house_3005","house_3005_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_3005_collision,6,0,qlcg_building_material_pool+249537,17,1},2341600,1104,2244,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_89 {QLCG_BUILDING_ITEM_GENERATED_BASE+204,QLCG_ITEM_DOOR,{"item_doors_door_89","熟铁固木门",&item_meshes[204],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_4716_s,2,item_extension_4716_d,1,"house_3005","house_3005_door_1_iron",QLCG_BUILDING_ITEM,&item_doors_house_3005_collision,7,0,qlcg_building_material_pool+251697,11,7},2359336,1080,2676,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_6 {QLCG_BUILDING_ITEM_GENERATED_BASE+205,QLCG_ITEM_DOOR,{"item_doors_lattice_door_6","木棂嵌窗门",&item_meshes[205],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_4715_s,2,item_extension_4715_d,1,"house_3005","house_3005_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_3005_collision,7,0,qlcg_building_material_pool+251686,11,14},2377648,1104,2244,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_90 {QLCG_BUILDING_ITEM_GENERATED_BASE+210,QLCG_ITEM_DOOR,{"item_doors_door_90","靛木横棂灯门",&item_meshes[210],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_4716_s,2,item_extension_4775_d,1,"house_3005","house_3005_door_1_slatted",QLCG_BUILDING_ITEM,&item_doors_house_3005_collision,8,0,qlcg_building_material_pool+251001,13,21},2422384,964,1560,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_91 {QLCG_BUILDING_ITEM_GENERATED_BASE+211,QLCG_ITEM_DOOR,{"item_doors_door_91","漆木铜框灯门",&item_meshes[211],{2.06,2.12,0.52},{-1.03,0,-0.2592},{1.03,2.12,0.2592},item_extension_4715_s,2,item_extension_4776_d,1,"house_3005","house_3005_door_1_panelled",QLCG_BUILDING_ITEM,&item_doors_house_3005_collision,7,0,qlcg_building_material_pool+252277,9,29},2437072,820,1344,2.2,2.2,0}
