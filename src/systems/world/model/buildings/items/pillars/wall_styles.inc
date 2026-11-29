static const struct {
    const char *wall_id;
    int pillar;
} wall_pillars[] = {
    {"item_walls_wall_22",           HAND_PILLAR_DARK_TIMBER},
    {"item_walls_wall_30",           HAND_PILLAR_TIMBER},
    {"item_walls_wall_78",           HAND_PILLAR_TIMBER},
    {"item_walls_wall_124",          HAND_PILLAR_TIMBER},
    {"item_walls_courtyard_wall_47", HAND_PILLAR_RAMMED_EARTH},
    {"item_walls_wall_38",           HAND_PILLAR_BLUE_BRICK},
    {"item_walls_wall_39",           HAND_PILLAR_BLUE_BRICK},
    {"item_walls_wall_81",           HAND_PILLAR_BLUE_BRICK},
    {"item_walls_wall_82",           HAND_PILLAR_CLAY_BRICK},
    {"item_walls_wall_86",           HAND_PILLAR_CUT_STONE},
    {"item_walls_stone_wall_1",      HAND_PILLAR_CUT_STONE},
    {"item_walls_courtyard_wall_56", HAND_PILLAR_TILED_PLASTER},
    {"item_walls_courtyard_wall_71", HAND_PILLAR_TILED_PLASTER},
    {"item_walls_plaster_wall_1",    HAND_PILLAR_TILED_PLASTER},
    {"item_walls_wall_97",           HAND_PILLAR_BAMBOO},
    {"item_walls_wall_268",          HAND_PILLAR_BAMBOO},
    {"item_walls_wall_108",          HAND_PILLAR_INDIGO_TIMBER},
    {"item_walls_wall_226",          HAND_PILLAR_INDIGO_TIMBER},
    {"item_walls_wall_235",          HAND_PILLAR_INDIGO_TIMBER},
};

int qlcg_building_item_wall_pillar(int wall_handle) {
    const QlcgBuildingItem *wall=qlcg_building_item_from_handle(wall_handle);
    if(!wall || wall->category!=QLCG_ITEM_WALL) return -1;
    for(int i=0;i<COUNT(wall_pillars);i++)
        if(!strcmp(wall->model.id,wall_pillars[i].wall_id)) return wall_pillars[i].pillar;
    return -1;
}
