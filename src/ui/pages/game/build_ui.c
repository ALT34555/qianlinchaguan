#include "build_internal.h"
#include "ui/ui_sprite.h"
#include <math.h>

static float build_scale(const UiContext *ui) {
    float viewport=qlcg_clampf(fminf(ui->win_w/1280.f,ui->win_h/720.f),.9f,2.f);
    float touch=ui->pointer_touch?.72f*ui->device_density:0;
    return .5f*fmaxf(viewport,touch);
}

float build_font(UiContext *ui,float size,float height) {
    return fminf(size*ui->met.scale*build_scale(ui),height*.72f);
}

void build_icon(UiContext *ui,BuildIcon icon,float x,float y,float size,uint32_t ink) {
    static const char *const sprites[]={
        [BI_BACK]="build-back", [BI_BLOCK]="build-mode-macro", [BI_TERRAIN]="build-mode-terrain",
        [BI_HOUSE]="build-mode-house", [BI_CHAIR]="build-mode-buy", [BI_CHECK]="build-confirm",
        [BI_CLOSE]="build-cancel", [BI_HAND]="build-hand", [BI_ROTATE]="build-rotate", [BI_COPY]="build-pipette",
        [BI_REMOVE]="build-remove", [BI_UNDO]="build-undo", [BI_REDO]="build-redo", [BI_VIEW]="build-view-oblique",
        [BI_TOP]="build-view-top", [BI_EYE]="build-view-real", [BI_GRID]="build-grid", [BI_SUN]="build-day",
        [BI_MOON]="build-night", [BI_SEASON]="build-season-spring", [BI_SUMMER]="build-season-summer",
        [BI_AUTUMN]="build-season-autumn", [BI_WINTER]="build-season-winter", [BI_ZOOM_IN]="build-zoom-in",
        [BI_ZOOM_OUT]="build-zoom-out", [BI_UP]="build-dock-show", [BI_DOWN]="build-dock-hide",
        [BI_LEFT]="build-chev-left", [BI_RIGHT]="build-chev-right", [BI_PLANT]="build-cat-plant", [BI_STONE]="build-cat-rock",
        [BI_TRANSPLANT]="build-transplant", [BI_UPROOT]="build-uproot", [BI_LOT]="build-cat-lot", [BI_ROOM]="build-cat-house",
        [BI_DOOR]="build-cat-door", [BI_YARD]="build-cat-yard", [BI_SEAT]="build-cat-chair", [BI_LAMP]="build-cat-lamp",
        [BI_WALL]="build-cat-wall", [BI_BRUSH]="build-cat-brush", [BI_ACTION]="build-cat-action"
    };
    ui_sprite_icon(ui,ui_sprite_by_name(sprites[icon]),x,y,size,ink);
}

void build_text(UiContext *ui,UiRect box,float size,bool bold,bool centered,const char *label,uint32_t ink) {
    if (!label || box.w<=0 || box.h<=0) return;
    float px=build_font(ui,size,box.h);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,bold,box.x,box.y+(box.h-ui_line_height(UI_FACE_BODY,px))*.5f,
        box.w,centered?1:0,qlcg_i18n_content_text(label),ink);
}

void build_panel(UiContext *ui,UiRect box,QlToken fill) {
    if (fill==QL_SURFACE_GLASS) ui_draw_rect_glass(ui,box.x,box.y,box.w,box.h,tk_of(ui,fill));
    else ui_draw_rect(ui,box.x,box.y,box.w,box.h,tk_of(ui,fill));
    ui_draw_border(ui,box.x,box.y,box.w,box.h,1,tk_of(ui,QL_LINE));
}

bool build_button(UiContext *ui,UiRect box,const char *label,BuildIcon icon,bool on) {
    bool hover=build_hit(ui,box);
    uint32_t ink=tk_of(ui,on?QL_ON_PRIMARY:QL_INK);
    QlToken fill=on?QL_PRIMARY_UI:QL_SURFACE_HI;
    ui_draw_rect(ui,box.x,box.y,box.w,box.h,tk_of(ui,fill));
    if (hover) ui_draw_rect(ui,box.x,box.y,box.w,box.h,tk_of(ui,on?QL_ACCENT_SOFT:QL_PRIMARY_SOFT));
    ui_draw_border(ui,box.x,box.y,box.w,box.h,1,tk_of(ui,on?QL_PRIMARY_UI:hover?QL_LINE_PRIMARY:QL_LINE));
    float pad=box.h*.16f;
    UiRect text={box.x+pad,box.y+box.h*.08f,box.w-2*pad,box.h*.84f};
    if (icon!=BI_NONE) {
        float size=fminf(box.h*.46f,box.w*.62f),gap=4*size/14;
        float px=build_font(ui,13,text.h);
        float label_w=label?(float)ui_text_width_px(ui,UI_FACE_BODY,px,on,qlcg_i18n_content_text(label)):0;
        float room=text.w-size-gap;
        bool with_label=label && room>=fminf(label_w,px*2);
        float span=with_label?size+gap+fminf(room,label_w):size;
        float x=box.x+(box.w-span)*.5f;
        build_icon(ui,icon,x,box.y+(box.h-size)*.5f,size,ink);
        if (with_label) build_text(ui,(UiRect){x+size+gap,text.y,span-size-gap,text.h},13,on,true,label,ink);
    } else build_text(ui,text,13,on,true,label,ink);
    if (!hover || !ui->mouse_clicked) return false;
    ui_pointer_consume(ui);
    return true;
}

bool build_slider(UiContext *ui,UiRect box,int id,float *value,float min,float max) {
    float pad=fminf(6*ui->met.size*build_scale(ui),box.h*.32f);
    float start=box.x+pad,width=fmaxf(1,box.w-2*pad);
    bool hover=build_hit(ui,box);
    if (hover && ui->mouse_pressed) build.ui_slider=id;
    bool changed=false;
    if (!ui_pointer_blocked(ui) && ((hover && ui->mouse_clicked) || (ui->mouse_down && build.ui_slider==id))) {
        float t=qlcg_clampf((ui->mouse_x-start)/width,0,1);
        float next=min+t*(max-min);
        changed=next!=*value;
        *value=next;
    }
    float t=qlcg_clampf((*value-min)/(max-min),0,1);
    float mid=box.y+box.h*.5f,track=fmaxf(2,box.h*.18f);
    build_panel(ui,(UiRect){start,mid-track*.5f,width,track},QL_SURFACE_LO);
    ui_draw_rect(ui,start,mid-track*.5f,t*width,track,tk_of(ui,QL_LINE_PRIMARY));
    ui_draw_rect(ui,start+t*width-pad*.64f,mid-box.h*.30f,pad*1.28f,box.h*.60f,tk_of(ui,QL_PRIMARY_UI));
    return changed;
}

void build_set_action(int action) {
    build_plan_cancel();build_stroke_end();
    build_road_cancel_pointer();
    build.action=action;build.road_points=build.road_redo_points=0;build.road_tool=ROAD_DRAW;
    build.surface=(BuildSurface){0};
    build.moving=-1;build.moving_plant=false;build.has_start=false;build.area_drag=false;
    build.message[0]=0;
}
