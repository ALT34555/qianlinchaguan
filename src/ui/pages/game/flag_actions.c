#include "build_internal.h"
#include "systems/dolls/doll_caravan.h"
#include "systems/world/faction_naming.h"
#include "ui/ui_scroll.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint8_t tent_styles[UINT8_MAX+1];
static int tent_count;

/* 打开选单时按模型包编号排序。 */
static void list_tents(void) {
    tent_count=0;
    for(int i=0;i<qlcg_lot_style_count() && i<=UINT8_MAX;i++) {
        if(qlcg_lot_tent_half(i)<=0) continue;
        int at=tent_count++;
        while(at && strcmp(qlcg_lot_style_id(i),qlcg_lot_style_id(tent_styles[at-1]))<0) {
            tent_styles[at]=tent_styles[at-1];at--;
        }
        tent_styles[at]=(uint8_t)i;
    }
}

static bool bare_flag(void) {
    QlcgFlagSite site;
    return qlcg_flag_site_get(build.world,build.flag_cx,build.flag_cz,&site) && site.phase==QLCG_FLAG_BARE;
}

static void open_action(int choice) {
    MacroWorld *home=build_flag_home();
    if(!home) {
        game_build_close();app_push_toast_k(UI_TOAST_WARNING,NULL,tr("caravan.dispatch.unavailable"));return;
    }
    bool bare=bare_flag();
    if(choice==0 && bare) {
        if(qlcg_flag_site_build(build.world,build.flag_cx,build.flag_cz)) {
            qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
            game_build_close();
        } else {
            int cost=qlcg_flag_site_build_cost(),stock=qlcg_civ_materials(home,build.faction);
            if(stock<cost) snprintf(build.message,sizeof(build.message),tr("build.materials.short"),cost,stock);
            else snprintf(build.message,sizeof(build.message),"%s",tr("caravan.dispatch.unavailable"));
        }
    } else if(choice==0 || (bare && choice==1)) {
        build.flag_page=FLAG_EDIT;build.entered_ms=qlcg_time_ms();qlcg_lot_models_init();
    } else if (choice==2) {
        qlcg_civ_touch_faction(home,build.faction);
        build.flag_page=FLAG_STORES;build.donation_choice=0;build.message[0]=0;
        flag_warehouse_open();
    } else {
        build.dispatch_food=0;
        list_tents();
        build.flag_page=FLAG_DISPATCH;build.flag_choice=1;build.message[0]=0;
    }
}

static void dispatch(int style) {
    MacroWorld *home=build_flag_home();
    QlcgCaravanDispatch result=home?qlcg_caravan_dispatch_with_food(home,build.faction->id,style,build.dispatch_food):CARAVAN_UNAVAILABLE;
    if(result==CARAVAN_SENT) {
        char notice[240];
        snprintf(notice,sizeof(notice),tr("caravan.dispatch.provisioned"),tr(qlcg_lot_style_id(style)),build.dispatch_food);
        game_build_close();app_push_toast_k(UI_TOAST_SUCCESS,NULL,notice);
    } else {
        const char *key=result==CARAVAN_AWAY?"caravan.dispatch.away":result==CARAVAN_TOO_FEW?"caravan.dispatch.adults":
                        result==CARAVAN_NO_ROUTE?"caravan.dispatch.route":result==CARAVAN_NO_FOOD?"caravan.dispatch.foodShort":"caravan.dispatch.unavailable";
        snprintf(build.message,sizeof(build.message),"%s",tr(key));
    }
}

void flag_actions_key(unsigned key) {
    if (build.flag_page==FLAG_STORES) {flag_warehouse_key(key);return;}
    if(key==QL_KEY_ESCAPE) {
        if(build.flag_page==FLAG_ACTIONS) game_build_close();
        else {build.flag_page=FLAG_ACTIONS;build.message[0]=0;}
        return;
    }
    if(build.flag_page==FLAG_ACTIONS) {
        if(key==QL_KEY_RETURN) open_action(build.flag_choice);
        else if (key==QL_KEY_UP || key==QL_KEY_DOWN) {
            build.flag_choice=(build.flag_choice+(key==QL_KEY_UP?2:1))%3;
        }
        return;
    }
    MacroWorld *home=build_flag_home();
    if(!tent_count) return;
    if (key==QL_KEY_OEM_PLUS || key==QL_KEY_OEM_MINUS) {
        QlcgCivEconomySnapshot stores;
        if (qlcg_civ_economy_snapshot(home,build.faction,&stores))
            build.dispatch_food=qlcg_clampi(build.dispatch_food+(key==QL_KEY_OEM_PLUS?1:-1),0,stores.food);
        return;
    }
    if(key==QL_KEY_RETURN) {dispatch(tent_styles[build.tent_choice]);return;}
    int step=key==QL_KEY_RIGHT?1:key==QL_KEY_LEFT?-1:key==QL_KEY_DOWN?2:key==QL_KEY_UP?-2:0;
    if(step) {build.tent_choice=(build.tent_choice+tent_count+step)%tent_count;build.message[0]=0;}
}

void flag_actions_draw(UiContext *ui) {
    if (build.flag_page==FLAG_STORES) {flag_warehouse_draw(ui);return;}
    bool picking=build.flag_page==FLAG_DISPATCH;
    MacroWorld *home=build_flag_home();
    QlcgCivEconomySnapshot stores;
    if (!qlcg_civ_economy_snapshot(home,build.faction,&stores)) {game_build_close();return;}
    int count=picking?tent_count:0;
    bool bare=!picking && bare_flag();
    int rows=picking?(count+1)/2+6:bare?6:5;
    float left=ui->safe_edges[0],top=ui->safe_edges[1];
    float avail_w=ui->win_w-left-ui->safe_edges[2],avail_h=ui->win_h-top-ui->safe_edges[3];
    float s=ui->met.size,row=fminf(43*s,avail_h/(rows+1.15f)),gap=row*.12f,pad=row*.37f;
    float w=fminf((picking?476:332)*s,avail_w*.94f),h=rows*row+2*pad;
    float x=left+(avail_w-w)*.5f,y=top+(avail_h-h)*.5f;
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,95));
    ui_draw_rect(ui,x,y,w,h,ui->pal.bg_card);ui_draw_border(ui,x,y,w,h,1,ui->pal.border_gold);
    x+=pad;y+=pad;w-=2*pad;
    char label[256];
    snprintf(label,sizeof(label),"%s · %s",tr(picking?"caravan.dispatch":"flag.actions"),qlcg_faction_display_name(build.faction));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.49f,true,x,y+row*.1f,w,0,label,ui->pal.text_main);
    y+=row;
    if(!picking) {
        if(ui_button(ui,x,y,w,row-gap,tr(bare?"flag.buildSite":"build.editTerritory"),false,build.flag_choice==0)) {
            ui_pointer_consume(ui);open_action(0);return;
        }
        y+=row;
        if(ui_button(ui,x,y,w,row-gap,tr(bare?"build.editTerritory":"caravan.dispatch"),false,build.flag_choice==1)) {
            ui_pointer_consume(ui);open_action(1);return;
        }
        y+=row;
        if(ui_button(ui,x,y,w,row-gap,tr("civ.stores"),false,build.flag_choice==2)) {
            ui_pointer_consume(ui);open_action(2);return;
        }
        if(bare) {
            y+=row;
            snprintf(label,sizeof(label),"%s %d / %d",tr("civ.materials"),stores.materials,qlcg_flag_site_build_cost());
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.38f,false,x,y+row*.15f,w,1,build.message[0]?build.message:label,ui->pal.text_main);
        }
        if(ui_button(ui,x,y+row,w,row-gap,tr("inv.cancel"),false,false)) {ui_pointer_consume(ui);game_build_close();}
        return;
    }
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.38f,false,x,y+row*.15f,w,0,tr("caravan.dispatch.tent"),ui->pal.text_main);
    y+=row;
    float col=(w-gap)*.5f;
    for(int i=0;i<count;i++) {
        if(ui_button(ui,x+(i%2)*(col+gap),y+(i/2)*row,col,row-gap,tr(qlcg_lot_style_id(tent_styles[i])),false,i==build.tent_choice)) {
            build.tent_choice=i;build.message[0]=0;ui_pointer_consume(ui);
        }
    }
    y+=(count+1)/2*row;
    if (build.dispatch_food>stores.food) build.dispatch_food=stores.food;
    snprintf(label,sizeof(label),tr("caravan.dispatch.food"),build.dispatch_food,stores.food);
    float step=row*.95f;
    if (ui_button(ui,x,y,step,row-gap,"−",false,false)) {
        if (build.dispatch_food>0) build.dispatch_food--;ui_pointer_consume(ui);
    }
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.4f,false,x+step,y+row*.12f,w-2*step,1,label,ui->pal.text_main);
    if (ui_button(ui,x+w-step,y,step,row-gap,"+",false,false)) {
        if (build.dispatch_food<stores.food) build.dispatch_food++;ui_pointer_consume(ui);
    }
    y+=row;
    float amount=(float)build.dispatch_food;
    if (stores.food && ui_slider_at(ui,x+step*.5f,y+row*.4f,w-step,&amount,0,(float)stores.food))
        build.dispatch_food=(int)lroundf(amount);
    y+=row;
    if(count) {
        int style=tent_styles[build.tent_choice];
        float width=2*qlcg_lot_tent_half(style);
        snprintf(label,sizeof(label),"%s · %.0f × %.0f m",qlcg_lot_style_id(style),width,width);
    } else label[0]=0;
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.36f,false,x,y+row*.15f,w,0,build.message[0]?build.message:label,ui->pal.text_main);
    y+=row;
    if(ui_button(ui,x,y,col,row-gap,tr("doll.back"),false,false)) {
        ui_pointer_consume(ui);flag_actions_key(QL_KEY_ESCAPE);return;
    }
    if(count && ui_button(ui,x+col+gap,y,col,row-gap,tr("caravan.dispatch.confirm"),true,false)) {
        ui_pointer_consume(ui);dispatch(tent_styles[build.tent_choice]);
    }
}
