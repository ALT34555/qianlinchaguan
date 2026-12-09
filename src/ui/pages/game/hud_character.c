#include "hud_layout.h"
#include "view_atlas_layers.h"
#include "app/app_doll_control.h"
#include "terrain3d/terrain_dolls.h"

enum { STATUS_BAR_COUNT = 7 };

static uint32_t condition_color(int grade) {
    static const unsigned colors[]={0xcc4354,0xde6950,0xe68b47,0xe2b455,0x75ad77,0x53b092,0x32b5a1};
    return ui_rgb_hex(colors[grade],255);
}

static float condition_fraction(int grade) {return (grade+1)/7.f;}

static int ailment_count(const QlcgDollLifeResident *r) {
    int n=0;
    if (r && r->combat.struck) for (int i=0;i<DOLL_AILMENT_SLOTS;i++) n+=qlcg_doll_ailment(&r->combat,i)!=NULL;
    return n;
}

static float status_line(UiContext *ui, bool compact) {
    return compact ? fmaxf(13*ui->met.size,11*ui->met.scale) : fmaxf(18*ui->met.size,15*ui->met.scale);
}

UiRect game_left_hud_bounds(UiContext *ui, int columns) {
    float z = ui->met.size;
    float right = ui->win_w - ui->safe_edges[2];
    UiRect r = {ui->safe_x_px, ui->safe_y_px + game_top_bar_height(ui), 0, 0};
    if (g_app.esc_paused || g_app.settings_in_drawer) {
        right -= game_esc_drawer_width(ui);
    } else if (g_app.view_mode == VIEW_MODE_2D) {
        r.y += game_atlas_tools_height(ui);
        if (g_app.atlas.layer_panel_open) right = game_atlas_panel_bounds(ui).x;
    } else {
        UiRect menu = game_menu_bounds(ui);
        if (r.y < menu.y + menu.h) right = menu.x;
    }
    float width = 330*z*columns;
    if (g_app.view_mode == VIEW_MODE_3D && g_app.settings.touch_controls &&
        !g_app.esc_paused && !g_app.settings_in_drawer) {
        float safe_width = ui->win_w - r.x - ui->safe_edges[2];
        width = fminf(width, safe_width * .75f);
    }
    r.w = fminf(width, fmaxf(0, right - r.x));
    return r;
}

UiRect game_character_status_bounds(UiContext *ui) {
    UiRect r = game_left_hud_bounds(ui, 1);
    float z = ui->met.size;
    bool compact = g_app.settings.character_status == CHAR_STATUS_COMPACT;
    if (!g_app.world || g_app.settings.character_status == CHAR_STATUS_HIDDEN ||
        g_app.settings_in_drawer || game_inventory_modal() || g_app.touch_layout_edit ||
        (compact && g_app.esc_paused) || !app_doll_controlled(NULL)) return r;

    float h = 12*z + status_line(ui, compact)*(STATUS_BAR_COUNT-(g_app.world->opt.play_mode==PLAY_MODE_SURVIVAL)
                                                +ailment_count(app_doll_controlled_resident()));
    if (r.w > 24*z && r.y + h <= ui->win_h - ui->safe_edges[3]) r.h = h;
    return r;
}

float game_character_chat_top(UiContext *ui) {
    UiRect r=game_character_status_bounds(ui);
    return r.y+r.h;
}

int game_doll_status_rows(UiContext *ui,UiRect r,const QlcgDollLifeResident *host,bool compact,float line) {
    double values[]={host->durability/fmax(1,host->max_days),0,host->will*.001,0,
                     host->satiety*.001,host->energy*.001,host->social*.001};
    const char *keys[]={"doll.health","doll.condition","doll.will","doll.temperature","doll.satiety","doll.energy","doll.social"};
    float px=fminf(12.5f*ui->met.scale,line*.72f);
    int first=g_app.world->opt.play_mode==PLAY_MODE_SURVIVAL?1:0;
    int grade=qlcg_doll_condition_grade(host);
    for (int i=first;i<STATUS_BAR_COUNT;i++) {
        float y=r.y+(i-first)*line,ty=y+(line-ui_line_height(UI_FACE_BODY,px))*.5f;
        const char *label=tr(keys[i]);
        char buf[96];
        bool word=i==1 || i==3;
        const char *value=buf;
        if (i==1) value=tr(qlcg_doll_grade_name(grade));
        else if (i==3) value=tr(qlcg_doll_temperature(host->temperature));
        else if (!i) snprintf(buf,sizeof(buf),tr("doll.days"),ceil(host->durability),host->max_days);
        else snprintf(buf,sizeof(buf),"%d%%",(int)round(values[i]*100));
        if (!compact || word) {
            float split=compact?.56f:.47f;
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,r.x,ty,r.w*(compact?split:.3f),0,label,ui->pal.text_main);
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,r.x+r.w*split,ty,r.w*(1-split),2,value,ui->pal.text_main);
        }
        if (i==1) {
            float x=r.x+r.w*.31f,width=r.w*.26f,h=fminf(6*ui->met.size,line*.36f);
            float by=y+(line-h)*.5f;
            ui_draw_rect(ui,x,by,width,h,tk_of(ui,QL_LINE));
            ui_draw_rect(ui,x,by,width*condition_fraction(grade),h,condition_color(grade));
        } else if (!word) {
            float x=compact?r.x:r.x+r.w*.32f;
            float width=compact?r.w:r.w*(!i?.15f:.34f);
            float h=fminf(5*ui->met.size,line*.35f),by=y+(line-h)*.5f;
            ui_draw_rect(ui,x,by,width,h,tk_of(ui,QL_LINE));
            ui_draw_rect(ui,x,by,width*(float)values[i],h,i==0?ui_rgba(214,83,110,255):
                         tk_of(ui,i==4?QL_GOLD:i==5?QL_CELADON:QL_PRIMARY_UI));
        }
    }
    int rows=STATUS_BAR_COUNT-first;
    for (int i=0;host->combat.struck && i<DOLL_AILMENT_SLOTS;i++) {
        const char *key=qlcg_doll_ailment(&host->combat,i);
        if (!key) continue;
        float y=r.y+rows++*line;
        ui_draw_rect(ui,r.x,y+line*.26f,3*ui->met.size,line*.48f,condition_color(grade));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,r.x+9*ui->met.size,y+(line-ui_line_height(UI_FACE_BODY,px))*.5f,
                              r.w-9*ui->met.size,0,tr(key),ui->pal.text_main);
    }
    return rows;
}

void game_doll_combat_overlay(UiContext *ui) {
    TerrainDollMarker markers[QLCG_DOLL_MARKERS_MAX];
    int count=qlcg_terrain_doll_markers(&g_app.terrain,g_app.region,g_app.world,markers);
    float z=qlcg_clampf(ui->met.size,.8f,1.6f),w=59*z,h=4*z,pad=2*z;
    for (int i=0;i<count;i++) {
        const TerrainDollMarker *m=markers+i;
        float x=m->x*ui->win_w,y=m->y*ui->win_h;
        if (!m->damage || m->broken) {
            float left=x-w*.5f,top=y-2*h-3*pad;
            ui_draw_rect(ui,left-pad,top-pad,w+2*pad,2*h+3*pad,ui_rgba(28,26,27,222));
            ui_draw_rect(ui,left,top,w,h,ui_rgba(91,77,73,255));
            ui_draw_rect(ui,left,top+h+pad,w,h,ui_rgba(91,77,73,255));
            if (!m->broken) {
                ui_draw_rect(ui,left,top,w*condition_fraction(m->grade),h,condition_color(m->grade));
                ui_draw_rect(ui,left,top+h+pad,w*m->hit_fraction,h,ui_rgba(246,196,106,255));
            }
        }
        if (m->damage && g_app.settings.damage_numbers) {
            char text[20];snprintf(text,sizeof(text),"-%d",m->damage);
            float t=m->progress,px=17*z;
            float rise=ui->reduce_motion?0:(1-(1-t)*(1-t))*25*z;
            x+=m->lane*14*z;y-=2*h+4*pad+px*1.4f+rise;
            int alpha=(int)(255*qlcg_clampf((1-t)*3,0,1));
            ui_draw_text_px_center(ui,UI_FACE_BODY,px,true,x+z,y+z,text,ui_rgba(48,29,22,alpha));
            ui_draw_text_px_center(ui,UI_FACE_BODY,px,true,x,y,text,ui_rgba(255,224,165,alpha));
        }
    }
}
void game_character_status_draw(UiContext *ui) {
    UiRect r=game_character_status_bounds(ui);
    const QlcgDollLifeResident *host=app_doll_controlled_resident();
    if (!r.h || !host) return;
    bool compact=g_app.settings.character_status==CHAR_STATUS_COMPACT;
    ui_draw_rect(ui,r.x,r.y,r.w,r.h,with_alpha(ui->pal.bg_card,compact?.85f:.94f));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,tk_of(ui,QL_LINE));
    r.x+=10*ui->met.size;r.w-=20*ui->met.size;r.y+=6*ui->met.size;
    game_doll_status_rows(ui,r,host,compact,status_line(ui,compact));
}
