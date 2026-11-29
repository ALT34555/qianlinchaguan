/* 自动生成的公共建筑物品 */
static const float item_doors_house_1007_collision_scalars[]={
    0.75,0.25,0,2,-0.25,0.5,1,1.75,
};
static const uint8_t item_doors_house_1007_collision_boxes[][7]={
    {0,1,1,1,2,3,0},{0,4,1,1,2,3,0},{4,2,0,5,2,3,0},{2,2,6,5,7,3,0},
};
static const uint8_t item_doors_house_1007_collision_indices[]={
    0,1,2,3,
};
static const QlcgBuildingColliderPool item_doors_house_1007_collision={item_doors_house_1007_collision_scalars,item_doors_house_1007_collision_boxes,item_doors_house_1007_collision_indices,0};
static const QlcgBuildingSocket item_extension_1866_s[]={{"socket_rabbit_hole",{0,0,0},{0,0,0,1},NULL,0}};
static const QlcgBuildingDraw item_extension_1866_d[]={{0,648,0}};
static const QlcgBuildingDraw item_extension_1867_d[]={{0,612,0}};
static const QlcgBuildingDraw item_extension_1868_d[]={{0,1056,0}};
static const QlcgBuildingDraw item_extension_1869_d[]={{0,636,0}};
#define ITEM_ROW_item_doors_door_43 {QLCG_BUILDING_ITEM_GENERATED_BASE+90,QLCG_ITEM_DOOR,{"item_doors_door_43","酒绒木门",&item_meshes[90],{1.54,2.06,0.21},{-0.77025,0,-0.103},{0.77025,2.06,0.103},item_extension_1866_s,1,item_extension_1866_d,1,"house_1007","house_1007_door_1_velvet_plank",QLCG_BUILDING_ITEM,&item_doors_house_1007_collision,4,0,qlcg_building_material_pool+253062,4,1},732940,342,648,1.54,2.06,0}
#define ITEM_ROW_item_doors_door_44 {QLCG_BUILDING_ITEM_GENERATED_BASE+91,QLCG_ITEM_DOOR,{"item_doors_door_44","棱晶嵌门",&item_meshes[91],{1.54,2.06,0.21},{-0.77025,0,-0.103},{0.77025,2.06,0.103},item_extension_1866_s,1,item_extension_1867_d,1,"house_1007","house_1007_door_1_facet_inlay",QLCG_BUILDING_ITEM,&item_doors_house_1007_collision,4,0,qlcg_building_material_pool+252348,4,1},738340,342,612,1.54,2.06,0}
#define ITEM_ROW_item_doors_door_45 {QLCG_BUILDING_ITEM_GENERATED_BASE+92,QLCG_ITEM_DOOR,{"item_doors_door_45","弦纹漆门",&item_meshes[92],{1.54,2.06,0.21},{-0.77025,0,-0.103},{0.77025,2.06,0.103},item_extension_1866_s,1,item_extension_1868_d,1,"house_1007","house_1007_door_1_string_inlay",QLCG_BUILDING_ITEM,&item_doors_house_1007_collision,4,0,qlcg_building_material_pool+252563,3,1},743668,460,1056,1.54,2.06,0}
#define ITEM_ROW_item_doors_door_46 {QLCG_BUILDING_ITEM_GENERATED_BASE+93,QLCG_ITEM_DOOR,{"item_doors_door_46","斜铜夜门",&item_meshes[93],{1.54,2.06,0.21},{-0.77025,0,-0.103},{0.77025,2.06,0.103},item_extension_1866_s,1,item_extension_1869_d,1,"house_1007","house_1007_door_1_diagonal_brass",QLCG_BUILDING_ITEM,&item_doors_house_1007_collision,4,0,qlcg_building_material_pool+252124,5,1},751300,316,636,1.54,2.06,0}
