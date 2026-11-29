/* 自动生成的公共建筑物品 */
static const float item_wall_lamp_flag_2001_collision_scalars[]={
    0.25,0,-0.25,0.5,
};
static const uint8_t item_wall_lamp_flag_2001_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},
};
static const uint8_t item_wall_lamp_flag_2001_collision_indices[]={
    0,1,2,
};
static const QlcgBuildingColliderPool item_wall_lamp_flag_2001_collision={item_wall_lamp_flag_2001_collision_scalars,item_wall_lamp_flag_2001_collision_boxes,item_wall_lamp_flag_2001_collision_indices,0};
static const QlcgBuildingSocket item_extension_158_s[]={{"socket_light_house_1",{0,0.095,0.14625},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_158_d[]={{0,72,0},{72,72,2}};
static const QlcgBuildingDraw item_extension_137_d[]={{0,72,0},{72,36,2}};
#define ITEM_ROW_item_lighting_lamp_bracket_1 {QLCG_BUILDING_ITEM_GENERATED_BASE+3,QLCG_ITEM_LIGHT,{"item_lighting_lamp_bracket_1","壁灯",&item_meshes[3],{0.15,0.24,0.3},{-0.075,0,-0.14875},{0.075,0.241,0.14875},item_extension_158_s,1,item_extension_158_d,2,"flag_2001","flag_2001_yard_1_workbench_wall_lamp_bracket",QLCG_BUILDING_ITEM,&item_wall_lamp_flag_2001_collision,3,0,qlcg_building_material_pool+164,2,1},14548,96,144,0,0,0,.subtype=QLCG_ITEM_WALL_LAMP}
#define ITEM_ROW_item_lighting_lamp_bracket_11 {QLCG_BUILDING_ITEM_GENERATED_BASE+364,QLCG_ITEM_LIGHT,{"item_lighting_lamp_bracket_11","壁灯",&item_meshes[364],{0.15,0.24,0.3},{-0.075,0,-0.14875},{0.075,0.2375,0.14875},item_extension_158_s,1,item_extension_137_d,2,"flag_2001","flag_2001_room_1_main",QLCG_BUILDING_ITEM,&item_wall_lamp_flag_2001_collision,3,0,qlcg_building_material_pool+2706,2,1},4513228,72,108,0,0,0,.subtype=QLCG_ITEM_WALL_LAMP}
