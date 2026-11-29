/* 自动生成的公共建筑物品 */
static const float item_windows_house_2004_collision_scalars[]={
    0.5,0,1,-0.25,0.25,-0.75,0.75,0.85,
};
static const uint8_t item_windows_house_2004_collision_boxes[][7]={
    {0,1,0,0,1,2,0},{3,1,4,0,1,2,0},{5,1,4,0,1,2,0},{6,4,4,4,1,6,0},{3,4,6,4,1,6,0},
    {6,3,4,4,1,6,0},{5,3,4,4,1,6,0},{1,3,0,4,0,6,0},{1,3,0,4,6,7,0},
};
static const uint8_t item_windows_house_2004_collision_indices[]={
    0,1,2,3,4,5,6,7,3,4,5,6,8,
};
static const QlcgBuildingColliderPool item_windows_house_2004_collision={item_windows_house_2004_collision_scalars,item_windows_house_2004_collision_boxes,item_windows_house_2004_collision_indices,0};
static const QlcgBuildingDraw item_extension_2540_d[]={{0,576,0}};
static const QlcgBuildingDraw item_extension_2436_d[]={{0,276,0}};
static const QlcgBuildingDraw item_extension_2439_d[]={{0,324,0}};
#define ITEM_ROW_item_windows_window_46 {QLCG_BUILDING_ITEM_GENERATED_BASE+129,QLCG_ITEM_WINDOW,{"item_windows_window_46","窗",&item_meshes[129],{1.49,1.01,0.16},{-0.745,0,-0.08},{0.745,1.0115,0.08},NULL,0,item_extension_2540_d,1,"house_2004","house_2004_room_2_belvedere_upper_north_window",QLCG_BUILDING_ITEM,&item_windows_house_2004_collision,3,0,qlcg_building_material_pool+26409,5,1},1332532,384,576,1.49,1.01,0}
#define ITEM_ROW_item_windows_window_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+601,QLCG_ITEM_WINDOW,{"item_windows_window_28","窗",&item_meshes[601],{1.2,0.75,0.41},{-0.6,0,-0.207},{0.6,0.75,0.207},NULL,0,item_extension_2436_d,1,"house_2004","house_2004_room_1_living",QLCG_BUILDING_ITEM,&item_windows_house_2004_collision,5,0,qlcg_building_material_pool+26364,3,4},5553886,140,276,0,0,0}
#define ITEM_ROW_item_windows_window_38 {QLCG_BUILDING_ITEM_GENERATED_BASE+602,QLCG_ITEM_WINDOW,{"item_windows_window_38","窗",&item_meshes[602],{1.2,0.85,0.41},{-0.6,0,-0.207},{0.6,0.85,0.207},NULL,0,item_extension_2439_d,1,"house_2004","house_2004_room_1_living",QLCG_BUILDING_ITEM,&item_windows_house_2004_collision,5,0,qlcg_building_material_pool+26372,3,9},5556118,158,324,0,0,0}
