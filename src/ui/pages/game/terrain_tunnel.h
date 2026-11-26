#ifndef QLCG_TERRAIN_TUNNEL_H
#define QLCG_TERRAIN_TUNNEL_H
#include "ui/ui_core.h"
void game_tunnel_begin(void);
bool game_tunnel_editing(void);
bool game_tunnel_key(unsigned key,bool repeat);
bool game_tunnel_over(UiContext *ui);
void game_tunnel_draw(UiContext *ui);
#endif
