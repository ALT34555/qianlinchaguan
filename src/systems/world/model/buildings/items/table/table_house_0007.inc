/* 自动生成的公共建筑物品 */
static const float item_table_house_0007_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,
};
static const uint8_t item_table_house_0007_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{2,4,3,0,2,3,0},{5,0,0,0,2,3,0},{1,4,0,0,0,3,0},{5,4,0,0,0,3,0},
    {2,0,3,0,2,3,0},{5,4,0,0,2,3,0},{1,0,0,0,0,3,0},{5,0,0,0,0,3,0},
};
static const uint8_t item_table_house_0007_collision_indices[]={
    0,1,2,3,4,5,1,6,7,3,8,
};
static const QlcgBuildingColliderPool item_table_house_0007_collision={item_table_house_0007_collision_scalars,item_table_house_0007_collision_boxes,item_table_house_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_463_s[]={{"socket_surface_min",{-0.578863,0.427356,-0.251849},{0,0,0,1},NULL,0},{"socket_surface_max",{0.578863,0.427356,0.251849},{0,0,0,1},NULL,0},{"socket_chair_01",{-1.008706,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{1.008706,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
static const QlcgBuildingDraw item_extension_463_d[]={{0,132,0}};
static const QlcgBuildingSocket item_extension_472_s[]={{"socket_surface_min",{-0.532686,0.427356,-0.253463},{0,0,0,1},NULL,0},{"socket_surface_max",{0.532686,0.427356,0.253463},{0,0,0,1},NULL,0},{"socket_chair_01",{-0.948743,0,0},{0,0.707107,0,0.707107},NULL,0},{"socket_chair_02",{0.948743,0,0},{0,-0.707107,0,0.707107},NULL,0},{"socket_chair_03",{0,0,-0.72},{0,0,0,1},NULL,0},{"socket_chair_04",{0,0,0.72},{0,1,0,0},NULL,0}};
#define ITEM_ROW_item_table_low_table_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+738,QLCG_ITEM_TABLE,{"item_table_low_table_2","手劈木几",&item_meshes[738],{1.3,0.43,0.56},{-0.648706,0,-0.282236},{0.648706,0.427356,0.282236},item_extension_463_s,6,item_extension_463_d,1,"house_0007","house_0007_room_1_manuscript",QLCG_BUILDING_ITEM,&item_table_house_0007_collision,5,0,qlcg_building_material_pool+99,1,1},6097606,60,132,0,0,0}
#define ITEM_ROW_item_table_low_table_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+740,QLCG_ITEM_TABLE,{"item_table_low_table_3","手劈木几",&item_meshes[740],{1.18,0.43,0.56},{-0.588743,0,-0.280137},{0.588743,0.427356,0.280137},item_extension_472_s,6,item_extension_463_d,1,"house_0007","house_0007_room_1_refraction",QLCG_BUILDING_ITEM,&item_table_house_0007_collision,6,0,qlcg_building_material_pool+99,1,6},6100030,60,132,0,0,0}
