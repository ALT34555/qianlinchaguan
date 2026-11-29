/* 自动生成的公共建筑物品 */
static const float item_doors_flag_3001_collision_scalars[]={
    0.25,0.75,0,2,-0.25,-0.75,0.5,1,1.75,
};
static const uint8_t item_doors_flag_3001_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,6,2,3,0},{2,2,7,6,8,3,0},
};
static const uint8_t item_doors_flag_3001_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_flag_3001_collision={item_doors_flag_3001_collision_scalars,item_doors_flag_3001_collision_boxes,item_doors_flag_3001_collision_indices,0};
static const QlcgBuildingSocket item_extension_201_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_201_d[]={{0,1128,0}};
static const QlcgBuildingDraw item_extension_251_d[]={{0,696,0}};
#define ITEM_ROW_item_doors_door_67 {QLCG_BUILDING_ITEM_GENERATED_BASE+583,QLCG_ITEM_DOOR,{"item_doors_door_67","门扇",&item_meshes[583],{1.99,2.05,0.17},{-0.9964,0,-0.0865},{0.9964,2.05,0.0865},item_extension_201_s,1,item_extension_201_d,1,"flag_3001","flag_3001_room_1_main_civic_solid_door",QLCG_BUILDING_ITEM,&item_doors_flag_3001_collision,4,0,qlcg_building_material_pool+46,8,1},5487886,604,1128,1.99,2.05,0}
#define ITEM_ROW_item_doors_door_68 {QLCG_BUILDING_ITEM_GENERATED_BASE+587,QLCG_ITEM_DOOR,{"item_doors_door_68","门扇",&item_meshes[587],{1.99,2.05,0.17},{-0.9964,0,-0.0865},{0.9964,2.05,0.0865},item_extension_201_s,1,item_extension_251_d,1,"flag_3001","flag_3001_room_2_archives_civic_solid_door",QLCG_BUILDING_ITEM,&item_doors_flag_3001_collision,4,0,qlcg_building_material_pool+114,8,1},5507590,404,696,1.99,2.05,0}
