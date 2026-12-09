#ifndef QLCG_HISTORY_VIEW_H
#define QLCG_HISTORY_VIEW_H

#include "app/app_state.h"
#include "systems/civilization/world_chronicle.h"

typedef struct {
    const MacroWorld *world;
    QlcgDollRef faction;
    uint64_t revision;
    size_t *indices;
    size_t count, capacity, offset, page_rows;
    bool deaths;
} QlcgHistoryList;

void game_history_list_update(QlcgHistoryList *list,const MacroWorld *w,QlcgDollRef faction,bool deaths);
void game_history_list_release(QlcgHistoryList *list);
void game_history_page(UiContext *ui,UiRect r,QlcgHistoryList *list);
void game_history_scroll(QlcgHistoryList *list,int direction,size_t rows);
void game_reputation_line(UiContext *ui,float x,float y,float width,float font,QlcgDollLevels levels);

#endif
