/* 自动生成的公共建筑物品 */
static const float item_table_decor_house_1004_collision_scalars[]={
    0.25,0,0.125,-0.25,0.5,
};
static const uint8_t item_table_decor_house_1004_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,0,0,0,1,2,0},{3,3,0,0,1,2,0},{3,1,0,4,1,2,0},
};
static const uint8_t item_table_decor_house_1004_collision_indices[]={
    0,1,2,3,0,1,4,
};
static const QlcgBuildingColliderPool item_table_decor_house_1004_collision={item_table_decor_house_1004_collision_scalars,item_table_decor_house_1004_collision_boxes,item_table_decor_house_1004_collision_indices,0};
static const QlcgBuildingDraw item_extension_1078_d[]={{0,36,2},{36,108,0}};
static const QlcgBuildingDraw item_extension_1079_d[]={{0,72,2}};
static const QlcgBuildingDraw item_extension_1080_d[]={{0,144,0}};
#define ITEM_ROW_item_decorating_chart_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+791,QLCG_ITEM_DECORATING,{"item_decorating_chart_1","航图",&item_meshes[791],{0.94,0.02,0.65},{-0.47,0,-0.325},{0.47,0.0195,0.325},NULL,0,item_extension_1078_d,2,"house_1004","house_1004_room_1_chartroom",QLCG_BUILDING_ITEM,NULL,0,0,qlcg_building_material_pool+253288,2},6235102,96,144,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
#define ITEM_ROW_item_decorating_scroll_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+792,QLCG_ITEM_DECORATING,{"item_decorating_scroll_1","卷图",&item_meshes[792],{0.08,0.09,0.65},{-0.040703,0,-0.325},{0.040703,0.094,0.325},NULL,0,item_extension_1079_d,1,"house_1004","house_1004_room_1_chartroom",QLCG_BUILDING_ITEM,&item_table_decor_house_1004_collision,4,0,qlcg_building_material_pool+8889,1,1},6236542,26,72,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
#define ITEM_ROW_item_decorating_tray_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+793,QLCG_ITEM_DECORATING,{"item_decorating_tray_1","铜盘",&item_meshes[793],{0.19,0.1,0.22},{-0.095263,0,-0.11},{0.095263,0.105,0.11},NULL,0,item_extension_1080_d,1,"house_1004","house_1004_room_1_chartroom_BronzeMetal",QLCG_BUILDING_ITEM,&item_table_decor_house_1004_collision,3,0,qlcg_building_material_pool+26374,1,5},6236998,26,144,0,0,0,.subtype=QLCG_ITEM_TABLE_DECOR}
