#ifndef QLCG_APP_ROAD_CRAFT_H
#define QLCG_APP_ROAD_CRAFT_H
#include "systems/world/road/world_road.h"
typedef struct {
    bool active,paying;
    unsigned tier,style;
    int count;
    MacroWorld *owner;
    RoadPoint points[ROAD_CONTROLS];
    RoadPoint hover;
    bool has_hover;
} RoadCraft;
void app_road_command(const char *arg);
bool app_road_key(unsigned key,bool repeat);
bool app_road_pointer(MacroWorld *owner,double x,double z,bool click,bool finish,bool undo);
void app_road_preview(UiContext *ui,float x,float y,float width,float height);
#endif
