/* 自动生成的公共建筑物品 */
static const float item_table_decor_house_1007_collision_scalars[]={
    -0.25,0.25,0,0.5,0.125,
};
static const uint8_t item_table_decor_house_1007_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{1,1,1,1,2,1,0},{1,0,1,1,2,1,0},{0,0,1,1,2,3,0},{2,1,3,1,2,4,0},
    {1,0,1,1,2,4,0},{0,0,1,1,2,4,0},
};
static const uint8_t item_table_decor_house_1007_collision_indices[]={
    0,1,2,3,4,5,6,
};
static const QlcgBuildingColliderPool item_table_decor_house_1007_collision={item_table_decor_house_1007_collision_scalars,item_table_decor_house_1007_collision_boxes,item_table_decor_house_1007_collision_indices,0};
static const QlcgBuildingDraw item_extension_1602_d[]={{0,324,0}};
static const QlcgBuildingDraw item_extension_1861_d[]={{0,534,0}};
static const QlcgBuildingDraw item_extension_1862_d[]={{0,168,0}};
#define ITEM_ROW_item_decorating_score_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+838,QLCG_ITEM_DECORATING,{"item_decorating_score_2","曲谱",&item_meshes[837],{0.64,0.03,0.39},{-0.32,0,-0.195},{0.32,0.0295,0.195},NULL,0,item_extension_1602_d,1,"house_1007","house_1007_room_1_string_study",QLCG_BUILDING_ITEM,NULL,0,0,qlcg_building_material_pool+154403,9},6316882,216,324,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
#define ITEM_ROW_item_decorating_teapot_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+843,QLCG_ITEM_DECORATING,{"item_decorating_teapot_7","茶壶",&item_meshes[842],{0.61,0.42,0.46},{-0.307262,0,-0.23},{0.307262,0.423467,0.23},NULL,0,item_extension_1861_d,1,"house_1007","house_1007_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_table_decor_house_1007_collision,4,0,qlcg_building_material_pool+240317,2,1},6325882,112,534,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
#define ITEM_ROW_item_decorating_teacup_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+844,QLCG_ITEM_DECORATING,{"item_decorating_teacup_11","茶杯",&item_meshes[843],{0.22,0.09,0.22},{-0.112117,0,-0.109306},{0.112117,0.09,0.109306},NULL,0,item_extension_1862_d,1,"house_1007","house_1007_yard_1_tea_court",QLCG_BUILDING_ITEM,&item_table_decor_house_1007_collision,3,0,qlcg_building_material_pool+40968,1,5},6328294,30,168,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
