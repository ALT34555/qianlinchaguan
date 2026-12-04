#ifndef QLCG_ARMY_UI_H
#define QLCG_ARMY_UI_H
#include "app/app_state.h"

void game_army_pick_begin(MacroWorld *home,const TerritoryFaction *f);
void game_army_ui_reset(void);
bool game_army_picking(void);
void game_army_pick_point(MacroWorld *home,int x,int z);
bool game_army_key(unsigned key,bool repeat);
void game_army_atlas(UiContext *ui,UiRect viewport,UiRect footer);
void game_army_orders(UiContext *ui);
#endif
