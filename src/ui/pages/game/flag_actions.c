#include "build_internal.h"
#include "app/app_doll_control.h"
#include "history_view.h"
#include "army_ui.h"
#include "systems/civilization/world_governance.h"
#include "systems/dolls/doll_affordance.h"
#include "systems/operations/ops_caravan.h"
#include "systems/civilization/faction_naming.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint8_t tent_styles[UINT8_MAX+1];
static int tent_count;

enum { ACTION_BUILD,ACTION_EDIT,ACTION_DISPATCH,ACTION_STORES,ACTION_HOUSING,ACTION_HISTORY,ACTION_GOVERNANCE,ACTION_PACK,ACTION_ARMY,ACTION_COUNT };
enum { HOUSING_ROWS=7 };
static const char *const action_labels[]={
    "flag.buildSite","build.editTerritory","caravan.dispatch","civ.stores","flag.housing","history.faction","flag.governance","gov.withdraw","army.dispatch"
};
static QlcgHistoryList history;
static bool history_deaths;

/* 打开选单时按模型包编号排序。 */
static void list_tents(void) {
    tent_count=0;
    for(int i=0;i<qlcg_lot_style_count() && i<=UINT8_MAX;i++) {
        if(!qlcg_lot_tent_for(i,false)) continue;
        int at=tent_count++;
        while(at && strcmp(qlcg_lot_style_id(i),qlcg_lot_style_id(tent_styles[at-1]))<0) {
            tent_styles[at]=tent_styles[at-1];at--;
        }
        tent_styles[at]=(uint8_t)i;
    }
}

static int available_actions(MacroWorld *home,int actions[ACTION_COUNT]) {
    int count=0;
    if (build.site_kind==BUILD_CARAVAN_SITE) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,build.faction->id);
        if (camp && !camp->caravan.center_paid && qlcg_caravan_can_build_center(home,camp)) actions[count++]=ACTION_BUILD;
        actions[count++]=ACTION_PACK;
        return count;
    }
    if (build.site_kind==BUILD_MAIN_FLAG) {
        const QlcgLotEntry *site=qlcg_main_flag_at(build.world,build.flag_cx,build.flag_cz,NULL);
        if (site && site->lot.flag_phase==QLCG_FLAG_BARE) actions[count++]=ACTION_BUILD;
        actions[count++]=ACTION_STORES;
        return count;
    }
    if (app_doll_controlled(NULL) && (build.faction->is_player || qlcg_civ_player_is_leader(home,build.faction))) {
        actions[count++]=ACTION_EDIT;
        if (build.faction->is_player) actions[count++]=ACTION_DISPATCH;
        actions[count++]=ACTION_STORES;
    }
    if (qlcg_governance_player(home,build.faction)) actions[count++]=ACTION_ARMY;
    if (qlcg_doll_can_assign_home(home,build.faction)) actions[count++]=ACTION_HOUSING;
    actions[count++]=ACTION_HISTORY;
    actions[count++]=ACTION_GOVERNANCE;
    return count;
}

static void open_action(int action) {
    MacroWorld *home=build_flag_home();
    if(!home) {
        game_build_close();app_push_toast_k(UI_TOAST_WARNING,NULL,tr("caravan.dispatch.unavailable"));return;
    }
    if (build.site_kind==BUILD_CARAVAN_SITE) {
        QlcgDollRef actor;
        const QlcgLotEntry *site=qlcg_caravan_flag_at(build.world,build.flag_cx,build.flag_cz,NULL);
        if (!site || !app_doll_controlled(&actor)) return;
        if (qlcg_caravan_camp_action(home,site->faction,site->cx,site->cz,actor,action==ACTION_BUILD)) {
            qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
            game_build_close();
        } else if (action==ACTION_BUILD) {
            int cost=qlcg_community_center_build_cost(),stock=qlcg_civ_materials(home,build.faction);
            if (stock<cost) snprintf(build.message,sizeof(build.message),tr("build.materials.short"),cost,stock);
        }
        return;
    }
    if (action==ACTION_ARMY) {
        game_army_pick_begin(home,build.faction);
    } else if (action==ACTION_HISTORY) {
        build.flag_page=FLAG_HISTORY;
        history_deaths=false;
    } else if (action==ACTION_GOVERNANCE) {
        build.flag_page=FLAG_GOVERNANCE;
        flag_governance_open(home);
    } else if (action==ACTION_HOUSING) {
        if (qlcg_doll_can_assign_home(home,build.faction)) {
            build.flag_page=FLAG_HOUSING;
            build.housing_resident=0;
            build.housing_row=build.housing_doll_row=0;
        }
    } else if(action==ACTION_BUILD) {
        if(qlcg_main_flag_build_center(build.world,build.flag_cx,build.flag_cz)) {
            qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
            game_build_close();
        } else {
            int cost=qlcg_community_center_build_cost(),stock=qlcg_civ_materials(home,build.faction);
            if(stock<cost) snprintf(build.message,sizeof(build.message),tr("build.materials.short"),cost,stock);
            else snprintf(build.message,sizeof(build.message),"%s",tr("camp.buildUnavailable"));
        }
    } else if(action==ACTION_EDIT) {
        build_enter_planning();
    } else if (action==ACTION_STORES) {
        qlcg_civ_touch_faction(home,build.faction);
        build.flag_page=FLAG_STORES;build.donation_choice=0;build.message[0]=0;
        flag_warehouse_open();
    } else {
        build.dispatch_food=0;
        list_tents();
        build.flag_page=FLAG_DISPATCH;build.flag_choice=1;build.message[0]=0;
    }
}

typedef struct {
    QlcgDollLifeCamp *camp;
    QlcgCampNavCache *nav;
    const QlcgDollLifeResident *resident;
    int named[QLCG_LIFE_RESIDENTS],count;
} HousingMenu;

static HousingMenu housing_menu(MacroWorld *home) {
    HousingMenu menu={0};
    if (!qlcg_doll_can_assign_home(home,build.faction)) return menu;
    QlcgDollLifeCamp *camp=qlcg_doll_roster(home,build.faction->id,home->life_minute*60000.);
    if (!camp) return menu;
    menu.camp=camp;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!(camp->active_slots&(1u<<i)) || !qlcg_doll_named(r)) continue;
        menu.named[menu.count++]=i;
        if (r->id==build.housing_resident) menu.resident=r;
    }
    if (menu.resident) {
        menu.nav=qlcg_camp_nav_sync(home,build.faction,camp);
        menu.count=menu.nav?menu.nav->home_count:0;
    } else build.housing_resident=0;
    return menu;
}

static void housing_select(MacroWorld *home,const HousingMenu *menu,int row) {
    if (row<0 || row>=menu->count) return;
    if (!menu->resident) {
        const QlcgDollLifeResident *r=menu->camp->residents+menu->named[row];
        build.housing_resident=r->id;
        build.housing_doll_row=row;
        build.housing_row=0;
        if (r->home_bound) {
            QlcgCampNavCache *nav=qlcg_camp_nav_sync(home,build.faction,menu->camp);
            int slot=qlcg_camp_home_at(nav,(QlcgCampHome){r->home_cx,r->home_cz,r->home_part});
            for (int i=0;i<slot;i++) build.housing_row+=nav->slots[i].kind==AFF_RABBIT_HOLE;
        }
        return;
    }
    for (int i=0;i<menu->nav->slot_count;i++) {
        if (menu->nav->slots[i].kind!=AFF_RABBIT_HOLE || row--!=0) continue;
        QlcgCampHome address=qlcg_camp_home_address(menu->nav,i);
        qlcg_doll_assign_home(home,build.faction,build.housing_resident,address.cx,address.cz,address.part);
        return;
    }
}

static void housing_key(unsigned key) {
    if (key==QL_KEY_ESCAPE) {
        if (build.housing_resident) {
            build.housing_resident=0;
            build.housing_row=build.housing_doll_row;
        } else build.flag_page=FLAG_ACTIONS;
        return;
    }
    MacroWorld *home=build_flag_home();
    HousingMenu menu=housing_menu(home);
    if (!menu.camp) {game_build_close();return;}
    if (!menu.count) return;
    int step=key==QL_KEY_UP?-1:key==QL_KEY_DOWN?1:key==QL_KEY_LEFT?-HOUSING_ROWS:key==QL_KEY_RIGHT?HOUSING_ROWS:0;
    build.housing_row=qlcg_clampi(build.housing_row+step,0,menu.count-1);
    if (key==QL_KEY_RETURN) housing_select(home,&menu,build.housing_row);
}

static void housing_draw(UiContext *ui,MacroWorld *home) {
    HousingMenu menu=housing_menu(home);
    if (!menu.camp) {game_build_close();return;}
    const QlcgDollLifeResident *resident=menu.resident;
    float left=ui->safe_edges[0],top=ui->safe_edges[1];
    float width=ui->win_w-left-ui->safe_edges[2],height=ui->win_h-top-ui->safe_edges[3];
    float row=fminf(39*ui->met.size,height/(HOUSING_ROWS+3.f)),pad=row*.37f,gap=row*.12f;
    float w=fminf(490*ui->met.size,width*.94f),h=(HOUSING_ROWS+2)*row+2*pad;
    float x=left+(width-w)*.5f,y=top+(height-h)*.5f;
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,95));
    ui_draw_rect(ui,x,y,w,h,ui->pal.bg_card);ui_draw_border(ui,x,y,w,h,1,ui->pal.border_gold);
    x+=pad;y+=pad;w-=2*pad;
    char name[QLCG_DOLL_FULL_NAME_BYTES],label[256];
    if (resident) qlcg_doll_display_name(resident,name,sizeof(name));
    const char *subject=resident?name:qlcg_faction_display_name(build.faction);
    snprintf(label,sizeof(label),"%s · %s",tr("flag.housing"),subject);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.47f,true,x,y+row*.1f,w,0,label,ui->pal.text_main);
    y+=row;
    build.housing_row=qlcg_clampi(build.housing_row,0,menu.count?menu.count-1:0);
    int first=build.housing_row/HOUSING_ROWS*HOUSING_ROWS;
    int limit=resident?(menu.nav?menu.nav->slot_count:0):menu.count;
    int index=0;
    for (int i=0;i<limit && index<first+HOUSING_ROWS;i++) {
        const QlcgAffordance *door=resident?menu.nav->slots+i:NULL;
        if (door && door->kind!=AFF_RABBIT_HOLE) continue;
        int at=index++;
        if (at<first) continue;
        bool assigned=false;
        if (door) {
            QlcgCampHome address=qlcg_camp_home_address(menu.nav,i);
            const QlcgLot *lot=qlcg_lot_local(home,door->cx,door->cz);
            const char *kind=lot && lot->type==LOT_CUSTOM?tr("build.primaryEntrance"):
                door->cx==build.faction->cx && door->cz==build.faction->cz?
                qlcg_site_display_name(home,door->cx,door->cz):tr("doll.target.home");
            snprintf(label,sizeof(label),"%s  (%.1f, %.1f)",kind,
                (double)build.faction->wx+door->entry_x,(double)build.faction->wz+door->entry_z);
            assigned=resident->home_bound && resident->home_cx==address.cx &&
                resident->home_cz==address.cz && resident->home_part==address.part;
        } else {
            qlcg_doll_display_name(menu.camp->residents+menu.named[i],label,sizeof(label));
        }
        if (ui_button(ui,x,y+(at-first)*row,w,row-gap,label,assigned,at==build.housing_row)) {
            build.housing_row=at;
            ui_pointer_consume(ui);
            housing_select(home,&menu,at);
            return;
        }
    }
    y+=HOUSING_ROWS*row;
    if (ui_button(ui,x,y,w*.44f,row-gap,tr("doll.back"),false,false)) {
        ui_pointer_consume(ui);housing_key(QL_KEY_ESCAPE);return;
    }
    if (first && ui_button(ui,x+w-2*row-gap,y,row,row-gap,"‹",false,false)) {
        ui_pointer_consume(ui);build.housing_row=first-HOUSING_ROWS;
    }
    if (first+HOUSING_ROWS<menu.count && ui_button(ui,x+w-row,y,row,row-gap,"›",false,false)) {
        ui_pointer_consume(ui);build.housing_row=first+HOUSING_ROWS;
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

void flag_history_close(void) {
    game_history_list_release(&history);
}

static void flag_history_draw(UiContext *ui,MacroWorld *home) {
    float scale=ui->met.size;
    float left=ui->safe_edges[0],top=ui->safe_edges[1];
    float width=ui->win_w-left-ui->safe_edges[2],height=ui->win_h-top-ui->safe_edges[3];
    float w=fminf(530*scale,width*.94f),h=fminf(410*scale,height*.94f);
    float x=left+(width-w)*.5f,y=top+(height-h)*.5f;
    float pad=fminf(12*scale,w*.05f),row=fminf(37*scale,h*.18f),font=fminf(14*ui->met.scale,row*.49f);
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,95));
    ui_draw_rect(ui,x,y,w,h,ui->pal.bg_card);
    ui_draw_border(ui,x,y,w,h,1,ui->pal.border_gold);
    x+=pad;y+=pad;w-=pad*2;
    float close_w=fminf(76*scale,w*.27f);
    char title[256];
    snprintf(title,sizeof(title),"%s · %s",tr("history.faction"),qlcg_faction_display_name(build.faction));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x,y+row*.22f,w-close_w-pad,0,title,ui->pal.text_main);
    if (ui_button(ui,x+w-close_w,y,close_w,row,tr("doll.back"),false,false)) {
        ui_pointer_consume(ui);
        flag_actions_key(QL_KEY_ESCAPE);
        return;
    }
    y+=row+pad;
    float half=(w-pad)*.5f;
    if (ui_button(ui,x,y,half,row,tr("history.diplomacy"),history_deaths==false,false)) {
        history_deaths=false;ui_pointer_consume(ui);
    }
    if (ui_button(ui,x+half+pad,y,half,row,tr("history.deceased"),history_deaths,false)) {
        history_deaths=true;ui_pointer_consume(ui);
    }
    y+=row+pad;
    game_history_list_update(&history,home,qlcg_polity_faction_ref(home,build.faction),history_deaths);
    game_history_page(ui,(UiRect){x,y,w,top+(height+h)*.5f-pad-y},&history);
}

void flag_actions_key(unsigned key) {
    if (build.flag_page==FLAG_GOVERNANCE) {flag_governance_key(key);return;}
    if (build.flag_page==FLAG_STORES) {flag_warehouse_key(key);return;}
    if (build.flag_page==FLAG_HOUSING) {housing_key(key);return;}
    if(key==QL_KEY_ESCAPE) {
        if(build.flag_page==FLAG_ACTIONS) game_build_close();
        else {
            if (build.flag_page==FLAG_HISTORY) flag_history_close();
            build.flag_page=FLAG_ACTIONS;build.message[0]=0;
        }
        return;
    }
    if (build.flag_page==FLAG_HISTORY) {
        if (key==QL_KEY_LEFT) history_deaths=false;
        else if (key==QL_KEY_RIGHT) history_deaths=true;
        else if (key==QL_KEY_UP || key==QL_KEY_DOWN) game_history_scroll(&history,key==QL_KEY_UP?-1:1,1);
        else if (key==QL_KEY_PRIOR || key==QL_KEY_NEXT)
            game_history_scroll(&history,key==QL_KEY_PRIOR?-1:1,history.page_rows);
        return;
    }
    if(build.flag_page==FLAG_ACTIONS) {
        MacroWorld *home=build_flag_home();
        if (!home) {game_build_close();return;}
        int actions[ACTION_COUNT],count=available_actions(home,actions);
        if (!count) return;
        build.flag_choice=qlcg_clampi(build.flag_choice,0,count-1);
        if(key==QL_KEY_RETURN) open_action(actions[build.flag_choice]);
        else if (key==QL_KEY_UP || key==QL_KEY_DOWN) {
            build.flag_choice=(build.flag_choice+(key==QL_KEY_UP?count-1:1))%count;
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
    MacroWorld *home=build_flag_home();
    if (!home) {game_build_close();return;}
    if (build.flag_page==FLAG_HOUSING) {housing_draw(ui,home);return;}
    if (build.flag_page==FLAG_HISTORY) {flag_history_draw(ui,home);return;}
    if (build.flag_page==FLAG_GOVERNANCE) {flag_governance_draw(ui,home);return;}
    bool picking=build.flag_page==FLAG_DISPATCH;
    int actions[ACTION_COUNT],choices=picking?0:available_actions(home,actions);
    bool bare=choices>0 && actions[0]==ACTION_BUILD;
    QlcgCivEconomySnapshot stores={0};
    if ((picking || bare) && !qlcg_civ_economy_snapshot(home,build.faction,&stores)) {game_build_close();return;}
    int count=picking?tent_count:0;
    int rows=picking?(count+1)/2+6:choices+2+bare;
    float left=ui->safe_edges[0],top=ui->safe_edges[1];
    float avail_w=ui->win_w-left-ui->safe_edges[2],avail_h=ui->win_h-top-ui->safe_edges[3];
    float s=ui->met.size,row=fminf(43*s,avail_h/(rows+1.15f)),gap=row*.12f,pad=row*.37f;
    float w=fminf((picking?476:332)*s,avail_w*.94f),h=rows*row+2*pad;
    float x=left+(avail_w-w)*.5f,y=top+(avail_h-h)*.5f;
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,95));
    ui_draw_rect(ui,x,y,w,h,ui->pal.bg_card);ui_draw_border(ui,x,y,w,h,1,ui->pal.border_gold);
    x+=pad;y+=pad;w-=2*pad;
    char label[256];
    snprintf(label,sizeof(label),"%s · %s",picking?tr("caravan.dispatch"):
             qlcg_site_display_name(build.world,build.flag_cx,build.flag_cz),qlcg_faction_display_name(build.faction));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.49f,true,x,y+row*.1f,w,0,label,ui->pal.text_main);
    y+=row;
    if(!picking) {
        build.flag_choice=qlcg_clampi(build.flag_choice,0,choices?choices-1:0);
        for (int i=0;i<choices;i++,y+=row) {
            const char *label_key=actions[i]==ACTION_STORES && build.site_kind==BUILD_MAIN_FLAG?"camp.stores":action_labels[actions[i]];
            if (ui_button(ui,x,y,w,row-gap,tr(label_key),false,build.flag_choice==i)) {
                build.flag_choice=i;
                ui_pointer_consume(ui);open_action(actions[i]);return;
            }
        }
        if(bare) {
            snprintf(label,sizeof(label),"%s %d / %d",tr("civ.materials"),stores.materials,qlcg_community_center_build_cost());
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.38f,false,x,y+row*.15f,w,1,build.message[0]?build.message:label,ui->pal.text_main);
            y+=row;
        }
        if(ui_button(ui,x,y,w,row-gap,tr("inv.cancel"),false,false)) {ui_pointer_consume(ui);game_build_close();}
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
