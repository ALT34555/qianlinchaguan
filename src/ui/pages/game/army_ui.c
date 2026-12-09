#include "army_ui.h"
#include "app/app_doll_control.h"
#include "platform/platform.h"
#include "systems/operations/ops_army.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/civilization/faction_naming.h"
#include <math.h>
#include <stdio.h>

static const char *const tents[]={"tent_1001","tent_1002","tent_1003","tent_1004","tent_1005"};
enum { ARMY_TENTS=sizeof(tents)/sizeof(*tents) };

static struct {
    bool open,selected,charter,center;
    int x,z,tent;
    QlcgDollRef actor;
} dispatch;

void game_army_ui_reset(void) {
    dispatch.open=dispatch.selected=false;
}

static MacroWorld *resolve_origin(const TerritoryFaction **faction) {
    if (!dispatch.open || !g_app.world || g_app.screen!=SCREEN_IN_GAME || g_app.view_mode!=VIEW_MODE_2D) return NULL;
    MacroWorld *home=qlcg_infinite_find(g_app.world,dispatch.actor.plane_x,dispatch.actor.plane_z);
    *faction=qlcg_polity_find_faction(home,dispatch.actor.camp_uid);
    return *faction && qlcg_governance_player(home,*faction)?home:NULL;
}

void game_army_pick_begin(MacroWorld *home,const TerritoryFaction *f) {
    QlcgDollRef actor;
    if (!qlcg_governance_player(home,f) || !app_doll_controlled(&actor)) return;
    game_build_close();
    dispatch.open=true;dispatch.selected=dispatch.charter=dispatch.center=false;
    dispatch.tent=0;dispatch.actor=actor;
    g_app.atlas.has_selection=false;
    g_app.atlas.layer_panel_open=false;
    g_app.atlas.roster_open=false;
    if (g_app.view_mode!=VIEW_MODE_2D) app_toggle_world_view();
}

bool game_army_picking(void) {
    const TerritoryFaction *f=NULL;
    if (!resolve_origin(&f)) dispatch.open=false;
    return dispatch.open;
}

void game_army_pick_point(MacroWorld *home,int x,int z) {
    const TerritoryFaction *f=NULL;
    MacroWorld *origin=resolve_origin(&f);
    dispatch.selected=false;
    if (!origin || home!=origin) return;
    QlcgCommunityCenter site;
    bool center=qlcg_community_center_get(home,x,z,&site);
    if (qlcg_army_target(home,f->id,x,z,center)) {
        dispatch.x=x;dispatch.z=z;dispatch.center=center;dispatch.selected=true;
    }
}

static bool selected_target(const MacroWorld *home,const TerritoryFaction *f) {
    return dispatch.selected && qlcg_army_target(home,f->id,dispatch.x,dispatch.z,dispatch.center);
}

static void submit(void) {
    const TerritoryFaction *f=NULL;
    MacroWorld *home=resolve_origin(&f);
    if (!home || !selected_target(home,f)) return;
    int style=qlcg_lot_style_find(tents[dispatch.tent]);
    if (qlcg_army_dispatch(home,dispatch.actor,dispatch.x,dispatch.z,dispatch.center,style,0,dispatch.charter)==ARMY_SENT) {
        game_army_ui_reset();app_toggle_world_view();
    }
}

static MacroWorld *victory(QlcgDollRef *actor,const QlcgArmy **army) {
    if (!g_app.world || g_app.view_mode!=VIEW_MODE_3D || !app_doll_controlled(actor)) return NULL;
    MacroWorld *home=qlcg_infinite_find(g_app.world,actor->plane_x,actor->plane_z);
    *army=qlcg_army_for_leader(home,*actor);
    if (!*army || (*army)->phase!=ARMY_VICTORIOUS) return NULL;
    QlcgDollLifeResident *r=qlcg_doll_resolve(home,*actor,NULL,NULL);
    if (!r || !r->placed || r->cave_feet || r->plane_x!=home->opt.plane_x || r->plane_z!=home->opt.plane_z ||
        (int)floorf(r->wx/CHUNK_SIZE)!=(*army)->cx || (int)floorf(r->wz/CHUNK_SIZE)!=(*army)->cz) return NULL;
    return home;
}

bool game_army_key(unsigned key,bool repeat) {
    if (g_app.screen!=SCREEN_IN_GAME || g_app.esc_paused || g_app.chat_open ||
        g_app.settings_in_drawer || g_app.inventory_ui.open || repeat) return false;
    if (game_army_picking()) {
        if (key==QL_KEY_ESCAPE) {
            game_army_ui_reset();app_toggle_world_view();return true;
        }
        if (key==QL_KEY_RETURN) {submit();return true;}
        if (key==QL_KEY_LEFT || key==QL_KEY_RIGHT) {
            dispatch.tent=(dispatch.tent+(key==QL_KEY_LEFT?ARMY_TENTS-1:1))%ARMY_TENTS;
            return true;
        }
        if (key==QL_KEY_SPACE) {dispatch.charter=!dispatch.charter;return true;}
    } else if (key==QL_KEY_RETURN) {
        QlcgDollRef actor;
        const QlcgArmy *army=NULL;
        MacroWorld *home=victory(&actor,&army);
        if (home) {
            bool charter=qlcg_platform_key_down(QL_KEY_SHIFT);
            if (!charter || qlcg_army_can_found(home,army)) qlcg_army_action(home,actor,charter);
            return true;
        }
    }
    return false;
}

void game_army_atlas(UiContext *ui,UiRect viewport,UiRect footer) {
    const TerritoryFaction *f=NULL;
    MacroWorld *home=resolve_origin(&f);
    if (!home) return;
    float scale=ui->met.size;
    bool selected=selected_target(home,f);
    if (selected) {
        float sx,sy;
        double x=(dispatch.x+.5)*CHUNK_SIZE,z=(dispatch.z+.5)*CHUNK_SIZE;
        if (qlcg_world_flat(home)) {
            double span=(double)home->circumference+home->circumference/(double)home->columns;
            x+=((double)home->opt.plane_x-g_app.world->opt.plane_x)*span;
            z+=((double)home->opt.plane_z-g_app.world->opt.plane_z)*span;
        }
        if (qlcg_atlas_world_to_screen_vis(&g_app.atlas,g_app.world,x,z,viewport.x,viewport.y,viewport.w,viewport.h,&sx,&sy)) {
            ui_draw_rect(ui,sx-5*scale,sy-5*scale,10*scale,10*scale,ui->pal.border_gold);
            ui_draw_border(ui,sx-8*scale,sy-8*scale,16*scale,16*scale,2,ui->pal.bg_card);
        }
    }

    ui_draw_rect(ui,footer.x,footer.y,footer.w,footer.h,ui->pal.bg_card);
    float row=footer.h*.43f,x=footer.x+5*scale,y=footer.y+3*scale,w=footer.w-10*scale,gap=4*scale;
    char target[256]={0};
    if (selected) {
        QlcgCivTerritory site;
        if (dispatch.center && qlcg_civ_territory_at(home,dispatch.x,dispatch.z,&site))
            snprintf(target,sizeof(target),"%s · %s",tr("army.center"),qlcg_faction_display_name(site.faction));
        else snprintf(target,sizeof(target),"%d, %d",dispatch.x,dispatch.z);
    }
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.48f,true,x,y,w,0,target[0]?target:tr("army.dispatch"),ui->pal.text_main);
    y+=row;
    float step=fminf(row,w*.1f),action_w=(w-5*gap-2*step)*.22f;
    float style_w=w-5*gap-2*step-3*action_w;
    if (ui_button(ui,x,y,step,row,"‹",false,false)) {
        dispatch.tent=(dispatch.tent+ARMY_TENTS-1)%ARMY_TENTS;ui_pointer_consume(ui);
    }
    x+=step+gap;
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,row*.44f,false,x,y+row*.22f,style_w,1,tr(tents[dispatch.tent]),ui->pal.text_main);
    x+=style_w+gap;
    if (ui_button(ui,x,y,step,row,"›",false,false)) {
        dispatch.tent=(dispatch.tent+1)%ARMY_TENTS;ui_pointer_consume(ui);
    }
    x+=step+gap;
    if (ui_button(ui,x,y,action_w,row,tr("inv.item.scepter.name"),dispatch.charter,false)) {
        dispatch.charter=!dispatch.charter;ui_pointer_consume(ui);
    }
    x+=action_w+gap;
    if (ui_button(ui,x,y,action_w,row,tr("inv.cancel"),false,false)) {
        ui_pointer_consume(ui);game_army_ui_reset();app_toggle_world_view();return;
    }
    x+=action_w+gap;
    if (selected && ui_button(ui,x,y,action_w,row,tr("army.dispatch"),true,false)) {
        ui_pointer_consume(ui);submit();
    }
}

void game_army_orders(UiContext *ui) {
    if (g_app.esc_paused || g_app.settings_in_drawer || g_app.chat_open ||
        g_app.inventory_ui.open || g_app.screen!=SCREEN_IN_GAME) return;
    QlcgDollRef actor;
    const QlcgArmy *army=NULL;
    MacroWorld *home=victory(&actor,&army);
    if (!home) return;
    float scale=ui->met.size,width=95*scale,height=34*scale;
    float x=ui->win_w-ui->safe_edges[2]-2*width-12*scale,y=ui->safe_edges[1]+67*scale;
    if (ui_button(ui,x,y,width,height,tr("army.occupy"),false,false)) {
        ui_pointer_consume(ui);qlcg_army_action(home,actor,false);return;
    }
    if (qlcg_army_can_found(home,army) && ui_button(ui,x+width+6*scale,y,width,height,tr("army.independent"),true,false)) {
        ui_pointer_consume(ui);qlcg_army_action(home,actor,true);
    }
}
