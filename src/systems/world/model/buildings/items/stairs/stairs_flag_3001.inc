/* 自动生成的公共建筑物品 */
static const float item_stairs_flag_3001_collision_scalars[]={
    1.25,-0.25,0.25,0,1.75,0.5,-0.5,0.75,1,1.5,-0.75,2.25,
    1.85,-1.25,2.75,-1.75,2.5,2,
};
static const uint8_t item_stairs_flag_3001_collision_boxes[][7]={
    {0,1,2,2,3,2,0},{1,1,0,2,3,2,0},{2,4,2,2,3,2,0},{2,0,2,2,3,5,0},{6,0,5,2,3,5,0},
    {6,4,5,2,3,2,0},{2,7,2,2,5,8,0},{6,7,5,2,5,8,0},{2,2,2,2,7,9,0},{10,2,2,2,8,9,0},
    {1,2,2,2,7,9,0},{2,1,2,2,0,4,0},{6,1,5,2,0,4,0},{2,10,2,2,9,11,0},{10,10,2,2,9,4,0},
    {1,10,7,2,4,11,0},{1,1,7,2,4,12,0},{1,10,2,2,9,11,0},{2,13,2,2,11,14,0},{6,13,5,2,11,14,0},
    {2,15,2,2,16,14,0},{6,15,5,2,16,14,0},{3,15,5,2,16,14,0},{3,13,5,2,17,16,0},{7,4,2,2,3,2,0},
    {7,0,2,2,3,5,0},{3,0,5,2,3,5,0},{3,4,5,2,3,2,0},{7,7,2,2,5,8,0},{3,7,5,2,5,8,0},
    {7,2,2,2,8,9,0},{3,2,5,2,7,9,0},{7,1,2,2,0,4,0},{3,1,5,2,0,4,0},{7,10,2,2,9,4,0},
    {3,10,5,2,9,11,0},{2,10,7,2,4,11,0},{2,1,7,2,4,12,0},{7,13,2,2,11,14,0},{3,13,5,2,11,14,0},
    {7,15,2,2,16,14,0},{0,2,2,2,3,2,0},{1,2,0,2,3,2,0},
};
static const uint8_t item_stairs_flag_3001_collision_indices[]={
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
    24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,22,22,23,41,42,0,1,
};
static const QlcgBuildingColliderPool item_stairs_flag_3001_collision={item_stairs_flag_3001_collision_scalars,item_stairs_flag_3001_collision_boxes,item_stairs_flag_3001_collision_indices,0};
static const QlcgBuildingDraw item_extension_271_d[]={{0,72,0}};
static const QlcgBuildingDraw item_extension_272_d[]={{0,636,0}};
static const QlcgBuildingDraw item_extension_353_d[]={{0,108,0}};
#define ITEM_ROW_item_stairs_stone_steps_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+1266,QLCG_ITEM_STAIRS,{"item_stairs_stone_steps_2","入口石阶",&item_meshes[1263],{2.6,0.15,0.38},{-1.3,0,-0.1925},{1.3,0.15,0.1925},NULL,0,item_extension_271_d,1,"flag_3001","flag_3001_room_2_archives_entrance_steps",QLCG_BUILDING_ITEM,&item_stairs_flag_3001_collision,2,0,qlcg_building_material_pool+1,1,1},9321910,48,72,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_staircase_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+1267,QLCG_ITEM_STAIRS,{"item_stairs_staircase_1","木楼梯",&item_meshes[1264],{1,2.69,3.25},{-0.5,0,-1.627385},{0.5,2.689419,1.627385},NULL,0,item_extension_272_d,1,"flag_3001","flag_3001_room_2_archives_internal_stair",QLCG_BUILDING_ITEM,&item_stairs_flag_3001_collision,22,0,qlcg_building_material_pool+135391,1,3},9322630,396,636,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_staircase_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+1268,QLCG_ITEM_STAIRS,{"item_stairs_staircase_2","木楼梯",&item_meshes[1265],{1,2.69,3.25},{-0.5,0,-1.627385},{0.5,2.689419,1.627385},NULL,0,item_extension_272_d,1,"flag_3001","flag_3001_room_2_watch_internal_stair",QLCG_BUILDING_ITEM,&item_stairs_flag_3001_collision,20,0,qlcg_building_material_pool+135391,1,25},9328654,396,636,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
#define ITEM_ROW_item_stairs_stone_steps_3 {QLCG_BUILDING_ITEM_GENERATED_BASE+1269,QLCG_ITEM_STAIRS,{"item_stairs_stone_steps_3","青砖台阶",&item_meshes[1266],{2.55,0.27,0.85},{-1.275,0,-0.425},{1.275,0.271,0.425},NULL,0,item_extension_353_d,1,"flag_3001","flag_3001_yard_2_assembly_broad_dais_step",QLCG_BUILDING_ITEM,&item_stairs_flag_3001_collision,4,0,qlcg_building_material_pool+162,1,45},9334678,72,108,0,0,0,.subtype=QLCG_ITEM_STAIRCASE}
