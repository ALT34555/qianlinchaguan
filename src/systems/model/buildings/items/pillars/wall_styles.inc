static const struct {
    const char *wall_id;
    int pillar;
} wall_pillars[] = {
    {"item_walls_bracedwall_1", HAND_PILLAR_DARK_TIMBER},
    {"item_walls_copingwall_1", HAND_PILLAR_BLUE_BRICK},
    {"item_walls_courtyardwall_1", HAND_PILLAR_DARK_TIMBER},
    {"item_walls_framedwall_1", HAND_PILLAR_DARK_TIMBER},
    {"item_walls_plinthwall_1", HAND_PILLAR_BLUE_BRICK},
    {"item_walls_simplewall_1", HAND_PILLAR_DARK_TIMBER},
    {"item_walls_wainscotwall_1", HAND_PILLAR_BLUE_BRICK},
#include "systems/model/buildings/items/pillars/farmstead_wall_styles.inc"
};

int qlcg_building_item_wall_pillar(int wall_handle) {
    const QlcgBuildingItem *wall=qlcg_building_item_from_handle(wall_handle);
    if(!wall || wall->category!=QLCG_ITEM_WALL) return -1;
    for(int i=0;i<COUNT(wall_pillars);i++)
        if(!strcmp(wall->model.id,wall_pillars[i].wall_id)) return wall_pillars[i].pillar;
    return -1;
}
