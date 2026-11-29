/* 自动生成的公共建筑物品 */
static const float item_frame_house_3001_collision_scalars[]={
    2.25,2.75,0.25,0,0.125,2.5,1.75,1.25,0.75,-0.25,-0.75,-1.25,
    -1.75,-2.25,-2.75,-2,0.5,1.5,2,
};
static const uint8_t item_frame_house_3001_collision_boxes[][7]={
    {0,1,2,2,3,4,0},{0,0,2,2,3,5,0},{0,6,2,2,3,2,0},{0,7,2,2,3,4,0},{0,8,2,2,3,4,0},
    {0,2,2,2,3,4,0},{0,9,2,2,3,4,0},{0,10,2,2,3,4,0},{0,11,2,2,3,4,0},{0,12,2,2,3,2,0},
    {0,13,2,2,3,5,0},{0,14,2,2,3,4,0},{9,14,0,2,3,4,0},{15,13,16,2,3,5,0},{15,12,16,2,3,2,0},
    {9,3,0,17,3,4,0},{15,6,16,2,3,2,0},{15,0,16,2,3,5,0},{9,1,0,2,3,4,0},{3,15,17,16,3,4,0},
    {6,13,2,2,3,5,0},{6,12,2,2,3,2,0},{3,18,17,16,3,4,0},{6,6,2,2,3,2,0},{6,0,2,2,3,5,0},
    {15,3,16,5,5,1,0},{18,3,16,5,5,1,0},
};
static const uint8_t item_frame_house_3001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,
};
static const QlcgBuildingColliderPool item_frame_house_3001_collision={item_frame_house_3001_collision_scalars,item_frame_house_3001_collision_boxes,item_frame_house_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_3744_s[]={{"socket_hang_00_min",{-2.07,2.495,-2.425},{0,0,0,1},NULL,0},{"socket_hang_00_max",{-1.91,2.495,2.425},{0,0,0,1},NULL,0},{"socket_hang_01_min",{1.91,2.495,-2.425},{0,0,0,1},NULL,0},{"socket_hang_01_max",{2.07,2.495,2.425},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_3744_d[]={{0,396,0}};
#define ITEM_ROW_item_frame_roof_frame_8 {QLCG_BUILDING_ITEM_GENERATED_BASE+906,QLCG_ITEM_FRAME,{"item_frame_roof_frame_8","染坊棚架",&item_meshes[905],{4.94,2.69,5.48},{-2.47,0,-2.74},{2.47,2.685,2.74},item_extension_3744_s,4,item_extension_3744_d,1,"house_3001","house_3001_yard_2_dyeworks_dye_shed_canopy",QLCG_BUILDING_ITEM,&item_frame_house_3001_collision,27,0,qlcg_building_material_pool+105098,8,1},6562690,264,396,0,0,0}
