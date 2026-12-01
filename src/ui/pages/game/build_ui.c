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

BuildHud build_hud_layout(UiContext *ui) {
    BuildHud hud={0};
    float x=ui->safe_edges[0],y=ui->safe_edges[1];
    float w=ui->win_w-x-ui->safe_edges[2],h=ui->win_h-y-ui->safe_edges[3];
    if (w<=0 || h<=0) return hud;
    float u=fminf(ui->met.size*build_scale(ui),fminf(w/490,h/305));
    float bottom=y+h;
    hud.safe=(UiRect){x,y,w,h};
    hud.unit=u;
    hud.top=(UiRect){x,y,w,44*u};
    hud.tabs=30*u;
    hud.split_dock=w<750*u;
    if (!build.compact) {
        float height=fminf(236*u,h*(hud.split_dock?.38f:.34f));
        hud.dock=(UiRect){x,bottom-height,w,height};
        bottom=hud.dock.y;
    }
    float rail_top=y+56*u,rail_w=56*u;
    float rail_h=fminf(291*u,bottom-rail_top-34*u);
    hud.left=(UiRect){x+10*u,rail_top,rail_w,rail_h};
    hud.right=(UiRect){x+w-10*u-rail_w,rail_top,rail_w,rail_h};
    float label_width=(float)ui_text_width_px(ui,UI_FACE_BODY,build_font(ui,13,24*u),true,
        tr(build.compact?"build.expandCatalog":"build.collapseCatalog"));
    float toggle_w=fminf(fmaxf(92*u,label_width+34*u),w*.30f);
    float toggle_y=bottom-(build.compact?42:28)*u;
    hud.toggle=(UiRect){x+10*u,toggle_y,toggle_w,28*u};
    float status_w=fmaxf(0,w-2*(toggle_w+20*u));
    hud.status=(UiRect){x+(w-status_w)*.5f,toggle_y-(build.compact?0:10*u),status_w,28*u};
    return hud;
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

static void top_bar(UiContext *ui,const BuildHud *hud) {
    UiRect r=hud->top;
    float u=hud->unit,gap=4*u,pad=8*u;
    build_panel(ui,r,QL_SURFACE_GLASS);
    int tab_count=build.mode==BUILD_MACRO?1:3;
    float action=fminf(r.w*.147f,82*u),tabs=fminf(r.w-3*action-2*pad-4*gap,108*u*tab_count);
    float middle=qlcg_clampf((r.w-tabs)*.5f,pad+action+gap,r.w-2*action-2*gap-tabs-pad);
    UiRect b={r.x+pad,r.y+gap,action,r.h-2*gap};
    if (build_button(ui,b,tr("doll.back"),BI_BACK,false)) build_back();
    static const char *const mode[]={"build.mode.macro","build.mode.terrain","build.mode.house","build.mode.buy"};
    static const BuildIcon icons[]={BI_BLOCK,BI_TERRAIN,BI_HOUSE,BI_CHAIR};
    static const int lot_modes[]={BUILD_HOUSE,BUILD_BUY,BUILD_TERRAIN};
    for (int i=0;i<tab_count;i++) {
        int target=tab_count==1?BUILD_MACRO:lot_modes[i];
        b=(UiRect){r.x+middle+i*tabs/tab_count,r.y+gap,tabs/tab_count,r.h-2*gap};
        bool on=build.mode==target;
        if (build_button(ui,b,tr(mode[target]),icons[target],on) && !on) build_mode(target);
        if (on) ui_draw_rect(ui,b.x,b.y+b.h-3*u,b.w,3*u,tk_of(ui,QL_ACCENT_UI));
    }
    b=(UiRect){r.x+r.w-pad-2*action-gap,r.y+gap,action,r.h-2*gap};
    if (build_button(ui,b,tr(build.mode==BUILD_MACRO?"build.confirm":"game.pause.save"),BI_CHECK,true))
        build_dialog_open(BUILD_DIALOG_CONFIRM);
    b.x+=action+gap;
    if (build_button(ui,b,tr("inv.cancel"),BI_CLOSE,false)) build_dialog_open(BUILD_DIALOG_CANCEL);
}

static bool rail_button(UiContext *ui,UiRect r,BuildIcon icon,const char *name,const char *key,bool on) {
    bool hover=build_hit(ui,r);
    uint32_t ink=tk_of(ui,on?QL_ON_PRIMARY:QL_INK);
    if (on || hover) ui_draw_rect(ui,r.x,r.y,r.w,r.h,tk_of(ui,on?QL_PRIMARY_UI:QL_PRIMARY_SOFT));
    ui_draw_rect(ui,r.x,r.y+r.h-1,r.w,1,tk_of(ui,QL_LINE_SOFT));
    float size=r.h*.38f;
    build_icon(ui,icon,r.x+(r.w-size)*.5f,r.y+r.h*.12f,size,ink);
    build_text(ui,(UiRect){r.x+1,r.y+r.h*.51f,r.w-2,r.h*.44f},11,on,true,name,ink);
    if (key && r.h>=26) build_text(ui,(UiRect){r.x+r.w-r.h*.26f,r.y+1,r.h*.23f,r.h*.27f},9,true,true,key,
        tk_of(ui,on?QL_ON_PRIMARY:QL_INK_2));
    if (!hover || !ui->mouse_clicked) return false;
    ui_pointer_consume(ui);
    return true;
}

void build_set_action(int action) {
    build_stroke_end();
    build.action=action;build.road_points=0;
    build.surface=(BuildSurface){0};
    build.moving=-1;build.moving_plant=false;build.has_start=false;build.area_drag=false;
    build.message[0]=0;
}

static void rails(UiContext *ui,const BuildHud *hud) {
    bool terrain=build.mode==BUILD_TERRAIN;
    static const char *const views[]={"build.view.oblique","build.view.top","build.view.scene"};
    const BuildIcon view_icons[]={BI_VIEW,BI_TOP,BI_EYE};
    const char *const left[]={terrain?"build.transplant":"build.hand","build.rotate","build.copy",
        terrain?"build.uproot":"build.remove","build.undo","build.redo"};
    const BuildIcon left_icons[]={terrain?BI_TRANSPLANT:BI_HAND,BI_ROTATE,BI_COPY,terrain?BI_UPROOT:BI_REMOVE,BI_UNDO,BI_REDO};
    const char *const keys[]={"V","R","K","X",NULL,NULL};
    const char *const right[]={views[build.view],"build.grid","build.dayNight","build.season","build.zoomIn","build.zoomOut"};
    const BuildIcon seasons[]={BI_SEASON,BI_SUMMER,BI_AUTUMN,BI_WINTER};
    const BuildIcon right_icons[]={view_icons[build.view],BI_GRID,build.day?BI_MOON:BI_SUN,
        seasons[build.season<0?0:build.season],BI_ZOOM_IN,BI_ZOOM_OUT};
    float line=3*hud->unit,row=(hud->left.h-line)/6;
    build_panel(ui,hud->left,QL_SURFACE_GLASS);
    build_panel(ui,hud->right,QL_SURFACE_GLASS);
    for (int i=0;i<6;i++) {
        float offset=i*row+(i>=4?line:0);
        int action=i==0?B_MOVE:i==2?B_COPY:i==3?B_REMOVE:-1;
        UiRect b={hud->left.x,hud->left.y+offset,hud->left.w,row};
        if (rail_button(ui,b,left_icons[i],tr(left[i]),keys[i],build.action==action)) {
            if (action>=0) {if (build.mode) build_set_action(build.action==action?B_PLACE:action);}
            else if (i==1) build_rotate();
            else build_history(i==5);
        }
        b=(UiRect){hud->right.x,hud->right.y+offset,hud->right.w,row};
        if (rail_button(ui,b,right_icons[i],tr(right[i]),NULL,(i==1 && build.grid) || (i==2 && build.day))) {
            if (i==0) build.view=(build.view+1)%3;
            else if (i==1) build.grid=!build.grid;
            else if (i==2) build.day=!build.day;
            else if (i==3) build.season=build.season==3?-1:build.season+1;
            else game_build_gesture(i==4?.8f:1.25f,0);
        }
    }
    ui_draw_rect(ui,hud->left.x,hud->left.y+4*row,hud->left.w,line,tk_of(ui,QL_LINE));
    ui_draw_rect(ui,hud->right.x,hud->right.y+4*row,hud->right.w,line,tk_of(ui,QL_LINE));
}

void build_hud_draw(UiContext *ui,const BuildHud *hud) {
    if (hud->unit<=0) return;
    top_bar(ui,hud);
    rails(ui,hud);
    build_draw_status(ui,hud->status,hud->unit);
    bool compact=build.compact;
    if (build_button(ui,hud->toggle,tr(compact?"build.expandCatalog":"build.collapseCatalog"),compact?BI_UP:BI_DOWN,false)) {
        build.compact=!compact;
        build.styles=false;
    }
    ui_draw_rect(ui,hud->toggle.x,hud->toggle.y,3*hud->unit,hud->toggle.h,
        tk_of(ui,compact?QL_PRIMARY_UI:QL_ACCENT_UI));
    if (hud->dock.h>0) build_catalog_draw(ui,hud);
}
