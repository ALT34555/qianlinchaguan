/* 自动生成的公共建筑物品 */
static const float item_doors_house_2005_collision_scalars[]={
    0.25,1.25,0,2,-0.25,-1.25,0.5,1.5,2.1,1,1.75,
};
static const uint8_t item_doors_house_2005_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,3,8,0},{2,4,7,0,3,8,0},
    {5,0,0,0,3,8,0},{2,0,9,0,10,3,0},{1,0,0,0,3,8,0},
};
static const uint8_t item_doors_house_2005_collision_indices[]={
    0,1,2,3,0,1,2,4,5,6,7,
};
static const QlcgBuildingColliderPool item_doors_house_2005_collision={item_doors_house_2005_collision_scalars,item_doors_house_2005_collision_boxes,item_doors_house_2005_collision_indices,0};
static const QlcgBuildingSocket item_extension_2843_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_2843_d[]={{0,1884,0}};
static const QlcgBuildingDraw item_extension_2844_d[]={{0,2316,0}};
#define ITEM_ROW_item_doors_carved_door_4 {QLCG_BUILDING_ITEM_GENERATED_BASE+153,QLCG_ITEM_DOOR,{"item_doors_carved_door_4","漆木铜饰门",&item_meshes[153],{2.06,2.12,0.23},{-1.03,0,-0.114206},{1.03,2.12,0.114206},item_extension_2843_s,1,item_extension_2843_d,1,"house_2005","house_2005_door_1_carved",QLCG_BUILDING_ITEM,&item_doors_house_2005_collision,4,0,qlcg_building_material_pool+251014,13,1},1543216,864,1884,2.2,2.2,0}
#define ITEM_ROW_item_doors_door_66 {QLCG_BUILDING_ITEM_GENERATED_BASE+154,QLCG_ITEM_DOOR,{"item_doors_door_66","熟铁固木门",&item_meshes[154],{2.06,2.12,0.23},{-1.03,0,-0.114206},{1.03,2.12,0.114206},item_extension_2843_s,1,item_extension_2844_d,1,"house_2005","house_2005_door_1_iron",QLCG_BUILDING_ITEM,&item_doors_house_2005_collision,4,0,qlcg_building_material_pool+252696,7,1},1557352,840,2316,2.2,2.2,0}
#define ITEM_ROW_item_doors_lattice_door_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+155,QLCG_ITEM_DOOR,{"item_doors_lattice_door_3","木棂嵌窗门",&item_meshes[155],{2.06,2.12,0.23},{-1.03,0,-0.114206},{1.03,2.12,0.114206},item_extension_2843_s,1,item_extension_2843_d,1,"house_2005","house_2005_door_1_lattice",QLCG_BUILDING_ITEM,&item_doors_house_2005_collision,7,0,qlcg_building_material_pool+252689,7,5},1572064,864,1884,2.2,2.2,0}
