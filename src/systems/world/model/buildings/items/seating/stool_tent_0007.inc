/* 自动生成的公共建筑物品 */
static const float item_stool_tent_0007_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_tent_0007_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{3,0,0,0,1,2,0},{3,3,0,0,1,2,0},{0,3,0,0,0,2,0},
};
static const uint8_t item_stool_tent_0007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_stool_tent_0007_collision={item_stool_tent_0007_collision_scalars,item_stool_tent_0007_collision_boxes,item_stool_tent_0007_collision_indices,0};
static const QlcgBuildingSocket item_extension_14121_s[]={{"socket_seat_chair_01",{-0.022233,0.436956,0.009664},{0,0,0,1},NULL,0,-0.003044}};
static const QlcgBuildingDraw item_extension_14121_d[]={{0,432,2}};
#define ITEM_ROW_item_seating_stool_7 {QLCG_BUILDING_ITEM_GENERATED_BASE+582,QLCG_ITEM_SEAT,{"item_seating_stool_7","圆凳",&item_meshes[582],{0.58,0.44,0.58},{-0.288529,0,-0.289664},{0.288529,0.436956,0.289664},item_extension_14121_s,1,item_extension_14121_d,1,"tent_0007","tent_0007_yard_1_wind_chimes",QLCG_BUILDING_ITEM,&item_stool_tent_0007_collision,4,0,qlcg_building_material_pool+203769,2,1},5485558,122,432,0,0,0,.subtype=QLCG_ITEM_STOOL}
