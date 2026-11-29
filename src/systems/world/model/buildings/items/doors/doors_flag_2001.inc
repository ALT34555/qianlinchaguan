/* 自动生成的公共建筑物品 */
static const float item_doors_flag_2001_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,2.1,
};
static const uint8_t item_doors_flag_2001_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,3,8,0},
};
static const uint8_t item_doors_flag_2001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_flag_2001_collision={item_doors_flag_2001_collision_scalars,item_doors_flag_2001_collision_boxes,item_doors_flag_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_135_s[]={{"socket_rabbit_hole",{0,0,-0.034},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_135_d[]={{0,612,0}};
#define ITEM_ROW_item_doors_door_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1,QLCG_ITEM_DOOR,{"item_doors_door_1","门扇",&item_meshes[1],{1.7,2,0.23},{-0.8515,0,-0.114},{0.8515,2,0.114},item_extension_135_s,1,item_extension_135_d,1,"flag_2001","flag_2001_room_1_main_door_leaf",QLCG_BUILDING_ITEM,&item_doors_flag_2001_collision,4,0,qlcg_building_material_pool+252791,6,1},4828,408,612,1.7,2,0}
