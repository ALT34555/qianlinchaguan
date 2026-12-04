#include "history_view.h"
#include "systems/calendar/calendar.h"
#include <stdlib.h>
#include <string.h>

void game_history_list_update(QlcgHistoryList *list,const MacroWorld *w,QlcgDollRef faction,bool deaths) {
    bool same=list->world==w && list->deaths==deaths && list->faction.plane_x==faction.plane_x &&
        list->faction.plane_z==faction.plane_z && !strcmp(list->faction.camp_uid,faction.camp_uid);
    uint64_t revision=qlcg_chronicle_revision();
    if (same && list->revision==revision) return;
    if (!same) list->offset=0;
    list->world=w;
    list->faction=faction;
    list->deaths=deaths;
    list->count=0;
    size_t count;
    const QlcgHistoryEntry *entries=qlcg_chronicle_entries(w,&count);
    for (size_t i=count;i>0;i--) {
        const QlcgHistoryEntry *entry=entries+i-1;
        if (entry->death!=deaths || !qlcg_chronicle_for_faction(entry,faction)) continue;
        if (list->count==list->capacity) {
            size_t capacity=list->capacity?list->capacity*2:16;
            size_t *indices=realloc(list->indices,capacity*sizeof(*indices));
            if (!indices) {list->revision=0;return;}
            list->indices=indices;list->capacity=capacity;
        }
        list->indices[list->count++]=i-1;
    }
    list->revision=revision;
}

void game_history_list_release(QlcgHistoryList *list) {
    free(list->indices);
    *list=(QlcgHistoryList){0};
}

void game_reputation_line(UiContext *ui,float x,float y,float width,float font,QlcgDollLevels levels) {
    char text[160];
    snprintf(text,sizeof(text),"%s %u · %s %u · %s %u",tr("doll.influence"),(unsigned)levels.influence,
             tr("doll.fame"),(unsigned)levels.fame,tr("doll.infamy"),(unsigned)levels.infamy);
    float needed=ui_text_width_px(ui,UI_FACE_BODY,font,false,text);
    float scale=needed>width?fmaxf(.75f,width/needed):1.f;
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font*scale,false,x,y,width,0,text,ui->pal.text_main);
}

static void history_row(UiContext *ui,UiRect r,const QlcgHistoryEntry *entry) {
    static const char *const events[]={
        "history.declareWar","history.peace","history.alliance","history.endAlliance",
        "gov.friendly","gov.end_friend","gov.inherit_relation",
        "army.occupy","army.subjugate","army.independent","army.annex"
    };
    float font=fminf(13*ui->met.scale,r.h*.32f),pad=5*ui->met.size;
    float label_w=r.w-pad*2;
    int year,month,day;
    qlcg_jdn_to_gregorian(entry->day+2440588,&year,&month,&day);
    char date[32],title[QLCG_DOLL_NAME_BYTES+64];
    snprintf(date,sizeof(date),"%04d-%02d-%02d",year,month,day);
    bool founding=!entry->death && entry->diplomacy.event==POLITY_INDEPENDENCE && !entry->diplomacy.second.uid[0];
    const char *name=entry->death?entry->deceased.name:
        tr(founding?"history.territoryEstablished":events[entry->diplomacy.event]);
    snprintf(title,sizeof(title),"%s · %s",date,name);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,r.x+pad,r.y,label_w,0,title,ui->pal.text_main);
    float second=r.y+r.h*.45f;
    if (entry->death) {
        game_reputation_line(ui,r.x+pad,second,label_w,font,entry->deceased.levels);
    } else if (!entry->diplomacy.second.uid[0]) {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,r.x+pad,second,label_w,0,
                             entry->diplomacy.first.name,ui->pal.text_sub);
    } else {
        float half=label_w*.5f,gap=font*.9f;
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,r.x+pad,second,half-gap,0,
                             entry->diplomacy.first.name,ui->pal.text_sub);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,r.x+pad+half-gap,second,2*gap,1,"→",ui->pal.text_sub);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,r.x+pad+half+gap,second,half-gap,0,
                             entry->diplomacy.second.name,ui->pal.text_sub);
    }
    ui_draw_rect(ui,r.x,r.y+r.h-1,r.w,1,ui->pal.border_soft);
}

void game_history_scroll(QlcgHistoryList *list,int direction,size_t rows) {
    const size_t end=list->count>list->page_rows?list->count-list->page_rows:0;
    if (direction<0) list->offset=list->offset>rows?list->offset-rows:0;
    else list->offset=rows>end || list->offset>end-rows?end:list->offset+rows;
}

void game_history_page(UiContext *ui,UiRect r,QlcgHistoryList *list) {
    if (r.h<=0 || r.w<=0 || !list->count) return;
    float scale=ui->met.size;
    float row=fminf(48*scale,r.h),buttons=fminf(33*scale,r.h*.27f);
    bool paging=list->count>(size_t)(r.h/row);
    if (paging) row=fminf(row,r.h-buttons);
    list->page_rows=(size_t)fmaxf(1,floorf((r.h-(paging?buttons:0))/row));
    size_t end=list->count>list->page_rows?list->count-list->page_rows:0;
    if (list->offset>end) list->offset=end;
    if (ui->wheel_delta && ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h))
        game_history_scroll(list,ui->wheel_delta>0?-1:1,1);
    if (paging) {
        float width=fminf(64*scale,r.w*.25f),y=r.y+r.h-buttons;
        if (list->offset && ui_button(ui,r.x,y,width,buttons,"‹",false,false)) {
            game_history_scroll(list,-1,list->page_rows);ui_pointer_consume(ui);
        }
        if (list->offset<end && ui_button(ui,r.x+r.w-width,y,width,buttons,"›",false,false)) {
            game_history_scroll(list,1,list->page_rows);ui_pointer_consume(ui);
        }
    }
    size_t count;
    const QlcgHistoryEntry *entries=qlcg_chronicle_entries(list->world,&count);
    ui_clip_push(ui,r.x,r.y,r.w,r.h-(paging?buttons:0));
    for (size_t i=0;i<list->page_rows && list->offset+i<list->count;i++) {
        size_t index=list->indices[list->offset+i];
        if (index<count) history_row(ui,(UiRect){r.x,r.y+i*row,r.w,row},entries+index);
    }
    ui_clip_pop(ui);
}
