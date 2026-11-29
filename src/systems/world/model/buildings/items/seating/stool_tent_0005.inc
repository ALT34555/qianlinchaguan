/* 自动生成的公共建筑物品 */
static const float item_stool_tent_0005_collision_scalars[]={
    0.25,0,0.5,-0.25,
};
static const uint8_t item_stool_tent_0005_collision_boxes[][7]={
    {0,0,0,0,1,2,0},{0,3,0,0,1,2,0},{3,1,0,2,1,2,0},{1,1,2,2,1,0,0},
};
static const uint8_t item_stool_tent_0005_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_stool_tent_0005_collision={item_stool_tent_0005_collision_scalars,item_stool_tent_0005_collision_boxes,item_stool_tent_0005_collision_indices,0};
static const QlcgBuildingSocket item_extension_14065_s[]={{"socket_seat_chair_01",{0,0.409496,0},{0,0,0,1},NULL,0,0.002996}};
static const QlcgBuildingDraw item_extension_14065_d[]={{0,468,2}};
static const QlcgBuildingSocket item_extension_14071_s[]={{"socket_seat_chair_01",{0,0.293978,0},{0,0,0,1},NULL,0,-0.031022}};
static const QlcgBuildingDraw item_extension_14071_d[]={{0,516,2}};
static const QlcgBuildingSocket item_extension_14077_s[]={{"socket_seat_chair_01",{0,0.303655,0},{0,0,0,1},NULL,0,-0.031345}};
#define ITEM_ROW_item_seating_stool_2 {QLCG_BUILDING_ITEM_GENERATED_BASE+498,QLCG_ITEM_SEAT,{"item_seating_stool_2","矮凳",&item_meshes[498],{0.67,0.41,0.36},{-0.335,0,-0.17993},{0.335,0.409496,0.17993},item_extension_14065_s,1,item_extension_14065_d,1,"tent_0005","tent_0005_room_1_wayfarer_Low_visitor_stool",QLCG_BUILDING_ITEM,&item_stool_tent_0005_collision,3,0,qlcg_building_material_pool+207084,5,1},4990978,180,468,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_bench_85 {QLCG_BUILDING_ITEM_GENERATED_BASE+499,QLCG_ITEM_SEAT,{"item_seating_bench_85","长凳",&item_meshes[499],{0.71,0.29,0.35},{-0.355,0,-0.175},{0.355,0.293978,0.175},item_extension_14071_s,1,item_extension_14071_d,1,"tent_0005","tent_0005_yard_1_tea_service_socket_seat_chair_01",QLCG_BUILDING_ITEM,&item_stool_tent_0005_collision,1,0,qlcg_building_material_pool+180567,2,4},4994074,240,516,0,0,0,.subtype=QLCG_ITEM_STOOL}
#define ITEM_ROW_item_seating_bench_86 {QLCG_BUILDING_ITEM_GENERATED_BASE+500,QLCG_ITEM_SEAT,{"item_seating_bench_86","长凳",&item_meshes[500],{0.65,0.3,0.39},{-0.325,0,-0.195},{0.325,0.303655,0.195},item_extension_14077_s,1,item_extension_14071_d,1,"tent_0005","tent_0005_yard_1_straw_sandals_socket_seat_chair_01",QLCG_BUILDING_ITEM,&item_stool_tent_0005_collision,1,0,qlcg_building_material_pool+180567,2,4},4997986,240,516,0,0,0,.subtype=QLCG_ITEM_STOOL}
