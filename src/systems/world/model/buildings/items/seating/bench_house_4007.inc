/* 自动生成的公共建筑物品 */
static const float item_bench_house_4007_collision_scalars[]={
    0.25,0.75,0,0.5,-0.25,-0.75,1,
};
static const uint8_t item_bench_house_4007_collision_boxes[][7]={
    {0,0,1,0,2,3,0},{0,4,1,0,2,3,0},{5,2,0,3,2,3,0},{2,2,6,3,2,3,0},{2,0,3,0,2,3,0},
    {2,4,3,0,2,3,0},
};
static const uint8_t item_bench_house_4007_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_bench_house_4007_collision={item_bench_house_4007_collision_scalars,item_bench_house_4007_collision_boxes,item_bench_house_4007_collision_indices,0};
static const QlcgBuildingSocket item_extension_8636_s[]={{"socket_seat_chair_02",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingDraw item_extension_8636_d[]={{0,108,0}};
static const QlcgBuildingSocket item_extension_8910_s[]={{"socket_seat_chair_15",{0,0.47,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_8933_s[]={{"socket_seat_chair_54",{0,0.43,0},{0,0,0,1},NULL,0,0}};
static const QlcgBuildingSocket item_extension_8823_s[]={{"socket_seat_chair_04",{0,0.47,0},{0,0,0,1},NULL,0,0}};
#define ITEM_ROW_item_seating_bench_47 {QLCG_BUILDING_ITEM_GENERATED_BASE+269,QLCG_ITEM_SEAT,{"item_seating_bench_47","长凳",&item_meshes[269],{1.41,0.47,0.42},{-0.705,0,-0.21},{0.705,0.47,0.21},item_extension_8636_s,1,item_extension_8636_d,1,"house_4007","house_4007_yard_1_chime_walk_courtyard_bench_and_dais",QLCG_BUILDING_ITEM,&item_bench_house_4007_collision,3,0,qlcg_building_material_pool+1875,2,1},3295456,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_51 {QLCG_BUILDING_ITEM_GENERATED_BASE+278,QLCG_ITEM_SEAT,{"item_seating_bench_51","长凳",&item_meshes[278],{1.73,0.47,0.42},{-0.865,0,-0.21},{0.865,0.47,0.21},item_extension_8910_s,1,item_extension_8636_d,1,"house_4007","house_4007_yard_2_lantern_concert_side_rehearsal_bench",QLCG_BUILDING_ITEM,&item_bench_house_4007_collision,3,0,qlcg_building_material_pool+1875,2,1},3341104,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_bench_80 {QLCG_BUILDING_ITEM_GENERATED_BASE+422,QLCG_ITEM_SEAT,{"item_seating_bench_80","长凳",&item_meshes[422],{1.34,0.43,0.37},{-0.67,0,-0.183},{0.67,0.43,0.183},item_extension_8933_s,1,item_extension_8636_d,1,"house_4007","house_4007_room_4_observation_tower",QLCG_BUILDING_ITEM,&item_bench_house_4007_collision,1,0,qlcg_building_material_pool+1294,2,4},4658788,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
#define ITEM_ROW_item_seating_seat_54 {QLCG_BUILDING_ITEM_GENERATED_BASE+999,QLCG_ITEM_SEAT,{"item_seating_seat_54","坐具",&item_meshes[996],{0.89,0.47,0.42},{-0.445,0,-0.21},{0.445,0.47,0.21},item_extension_8823_s,1,item_extension_8636_d,1,"house_4007","house_4007_room_2_light_projection_projection_seat",QLCG_BUILDING_ITEM,&item_bench_house_4007_collision,2,0,qlcg_building_material_pool+1875,2,5},6839578,72,108,0,0,0,.subtype=QLCG_ITEM_BENCH}
