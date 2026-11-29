/* 自动生成的公共建筑物品 */
static const float item_stool_tent_0006_collision_scalars[]={
    0,0.25,0.5,-0.25,
};
static const uint8_t item_stool_tent_0006_collision_boxes[][7]={
    {0,1,2,1,0,1,0},{0,3,2,1,0,1,0},{1,3,1,1,0,1,0},{3,3,1,1,0,1,0},
};
static const uint8_t item_stool_tent_0006_collision_indices[]={
    0,1,0,2,3,
};
static const QlcgBuildingColliderPool item_stool_tent_0006_collision={item_stool_tent_0006_collision_scalars,item_stool_tent_0006_collision_boxes,item_stool_tent_0006_collision_indices,0};
static const QlcgBuildingSocket item_extension_14102_s[]={{"socket_seat_chair_01",{0,0.289611,0},{0,0,0,1},NULL,0,-0.025389}};
static const QlcgBuildingDraw item_extension_14102_d[]={{0,60,2}};
static const QlcgBuildingSocket item_extension_14103_s[]={{"socket_seat_chair_02",{0,0.289611,0},{0,0,0,1},NULL,0,-0.025389}};
#define ITEM_ROW_item_seating_seat_55 {QLCG_BUILDING_ITEM_GENERATED_BASE+1125,QLCG_ITEM_SEAT,{"item_seating_seat_55","席坐卵石",&item_meshes[1122],{0.77,0.29,0.64},{-0.383007,0,-0.318373},{0.383007,0.289221,0.318373},item_extension_14102_s,1,item_extension_14102_d,1,"tent_0006","tent_0006_yard_1_stone_go",QLCG_BUILDING_ITEM,&item_stool_tent_0006_collision,2,0,qlcg_building_material_pool+27240,1,1},7676464,60,60,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_seat_56 {QLCG_BUILDING_ITEM_GENERATED_BASE+1126,QLCG_ITEM_SEAT,{"item_seating_seat_56","席坐卵石",&item_meshes[1123],{0.77,0.29,0.64},{-0.383007,0,-0.318373},{0.383007,0.289221,0.318373},item_extension_14103_s,1,item_extension_14102_d,1,"tent_0006","tent_0006_yard_1_stone_go",QLCG_BUILDING_ITEM,&item_stool_tent_0006_collision,3,0,qlcg_building_material_pool+27240,1,3},7677304,60,60,0,0,0,.subtype=QLCG_ITEM_STOOL}
