/* 自动生成的公共建筑物品 */
static const float item_wall_decor_house_2003_collision_scalars[]={
    0.75,0.25,0,-0.25,0.5,
};
static const uint8_t item_wall_decor_house_2003_collision_boxes[][7]={
    {0,1,1,1,2,1,0},{0,3,1,1,2,1,0},{3,2,0,4,2,1,0},{1,1,1,1,2,0,0},{1,3,1,1,2,0,0},
    {3,2,1,4,2,0,0},
};
static const uint8_t item_wall_decor_house_2003_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_wall_decor_house_2003_collision={item_wall_decor_house_2003_collision_scalars,item_wall_decor_house_2003_collision_boxes,item_wall_decor_house_2003_collision_indices,0};
static const QlcgBuildingDraw item_extension_2217_d[]={{0,216,0}};
static const QlcgBuildingDraw item_extension_2267_d[]={{0,72,0}};
#define ITEM_ROW_item_decorating_oasis_border_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1321,QLCG_ITEM_DECORATING,{"item_decorating_oasis_border_1","绿洲横列嵌饰",&item_meshes[1318],{1.57,0.17,0.07},{-0.785,0,-0.033},{0.785,0.1675,0.033},NULL,0,item_extension_2217_d,1,"house_2003","house_2003_room_1_living",QLCG_BUILDING_ITEM,&item_wall_decor_house_2003_collision,3,0,qlcg_building_material_pool+135622,5,1},9490126,144,216,0,0,0,.subtype=QLCG_ITEM_WALL_DECOR}
#define ITEM_ROW_item_decorating_oasis_inlay_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1322,QLCG_ITEM_DECORATING,{"item_decorating_oasis_inlay_1","绿洲彩嵌壁饰",&item_meshes[1319],{0.41,0.69,0.07},{-0.205,0,-0.037},{0.205,0.69,0.037},NULL,0,item_extension_2267_d,1,"house_2003","house_2003_room_1_terrace",QLCG_BUILDING_ITEM,&item_wall_decor_house_2003_collision,3,0,qlcg_building_material_pool+19,1,4},9492286,48,72,0,0,0,.subtype=QLCG_ITEM_WALL_DECOR}
