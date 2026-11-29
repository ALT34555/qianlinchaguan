#ifndef QLCG_PANEL_BUILD_H
#define QLCG_PANEL_BUILD_H
#include "ui/ui_core.h"
bool game_build_open(void);
bool game_build_editing(void);
bool game_build_swap_saved(void);
bool game_build_interact(void);
bool game_build_remote(int cx,int cz);
bool game_build_remote_at(double x,double z);
void game_build_close(void);
void game_build_key(unsigned key,bool repeat);
void game_build_draw(UiContext *ui);
void game_build_prompt(UiContext *ui);
bool game_build_prompt_over(UiContext *ui);
void game_build_gesture(float zoom,float angle);
bool game_build_stores_open(void);
bool game_build_pointer_down(UiContext *ui);
void game_build_pointer_cancel(void);
bool game_build_warehouse_dragging(void);
bool game_civ_deficit_open(void);
bool game_civ_deficit_key(unsigned key,bool repeat);
void game_civ_deficit_draw(UiContext *ui);
#endif
