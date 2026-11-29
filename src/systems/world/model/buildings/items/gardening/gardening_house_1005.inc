/* 自动生成的公共建筑物品 */
static const float item_gardening_house_1005_collision_scalars[]={
    0.25,0,-0.25,0.5,0.75,
};
static const uint8_t item_gardening_house_1005_collision_boxes[][7]={
    {0,0,0,0,1,0,0},{0,2,0,0,1,0,0},{2,1,0,3,1,0,0},{0,0,0,0,1,4,0},{0,2,0,0,1,4,0},
    {2,1,0,3,1,4,0},
};
static const uint8_t item_gardening_house_1005_collision_indices[]={
    0,1,2,3,4,5,
};
static const QlcgBuildingColliderPool item_gardening_house_1005_collision={item_gardening_house_1005_collision_scalars,item_gardening_house_1005_collision_boxes,item_gardening_house_1005_collision_indices,0};
static const QlcgBuildingDraw item_extension_1224_d[]={{0,192,0}};
static const QlcgBuildingSocket item_sites_665[]={{"socket_plant_hua_88009c51a65800c5",{0,0.22,0},{0,0,0,1},NULL,0.25},{"socket_plant_yao_af6974e6764bf298",{0,0.22,0},{0,0,0,1},NULL,0.35}};
static const QlcgBuildingDraw item_extension_1288_d[]={{0,360,0}};
static const QlcgBuildingSocket item_sites_666[]={{"socket_plant_hua_00c365312377772c",{0,0.6,0},{0,0,0,1},NULL,0.34}};
#define ITEM_ROW_item_gardening_claypot_27 {QLCG_BUILDING_ITEM_GENERATED_BASE+665,QLCG_ITEM_GARDEN,{"item_gardening_claypot_27","陶盆",&item_meshes[665],{0.38,0.25,0.38},{-0.19,0,-0.19},{0.19,0.25,0.19},item_sites_665,2,item_extension_1224_d,1,"house_1005","house_1005_room_1_herbalist_ClayPot",QLCG_BUILDING_ITEM,&item_gardening_house_1005_collision,3,0,qlcg_building_material_pool+78463,1,1},5646970,34,192,0,0,0}
#define ITEM_ROW_item_gardening_claypot_28 {QLCG_BUILDING_ITEM_GENERATED_BASE+666,QLCG_ITEM_GARDEN,{"item_gardening_claypot_28","陶盆",&item_meshes[666],{0.72,0.65,0.76},{-0.361401,0,-0.38},{0.361401,0.65,0.38},item_sites_666,1,item_extension_1288_d,1,"house_1005","house_1005_yard_1_flower_wild_ClayPot",QLCG_BUILDING_ITEM,&item_gardening_house_1005_collision,3,0,qlcg_building_material_pool+2713,1,4},5647762,84,360,0,0,0}
