#include "hud_civilization.h"
#include "hud_layout.h"
#include "view_atlas_layers.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_polity.h"
#include "systems/dolls/doll_life.h"
#include "core/math_util.h"
#include "ui/ui_layout.h"
#include "ui/ui_scroll.h"
#include <stdio.h>

static bool visible(void) {
    if(!g_app.world||!g_app.world->opt.artificial_enabled) return false;
    for(int i=0;i<LAYER_ID_COUNT;i++) {
        const AtlasLayerSetting *layer=&g_app.atlas.display.layers[i];
        if(layer->id==LAYER_CIVILIZATION) return layer->on&&layer->opacity>0;
    }
    return false;
}

static bool summary_target(const MacroWorld **owner,const TerritoryFaction **f) {
    const AtlasRenderer *ar=&g_app.atlas;
    if (ar->hover_world && ar->hover_info.territory &&
        qlcg_civ_economy_has_household(ar->hover_world,ar->hover_info.territory)) {
        *owner=ar->hover_world;
        *f=ar->hover_info.territory;
        return true;
    }
    QlcgCivTerritory t;
    if ((ar->hover_world && !ar->hover_is_water && qlcg_civ_jurisdiction_at(ar->hover_world,ar->hover_cx,ar->hover_cz,&t) &&
         qlcg_civ_economy_has_household(t.owner,t.faction)) ||
        (qlcg_civ_jurisdiction_at(g_app.world,g_app.player_cx,g_app.player_cz,&t) &&
         qlcg_civ_economy_has_household(t.owner,t.faction))) {
        *owner=t.owner;*f=t.faction;
        return true;
    }
    for (int i=0;i<g_app.world->faction_count;i++) {
        const TerritoryFaction *player=g_app.world->factions+i;
        if (player->is_player && qlcg_faction_has_territory(player) && qlcg_civ_economy_has_household(g_app.world,player)) {
            *owner=g_app.world;*f=player;
            return true;
        }
    }
    return false;
}

enum { CIV_SUMMARY_ROWS=11,CIV_CULTURE_ROWS=4 };

static struct {
    const MacroWorld *owner;
    const TerritoryFaction *faction;
    const struct CivEconomy *economy;
    double refresh_at;
    int day,locale;
    uint32_t revisions[9];
    char uid[17];
    char text[CIV_SUMMARY_ROWS+CIV_CULTURE_ROWS-1][QLCG_DOLL_FULL_NAME_BYTES+48];
} summary;

enum { CULTURE_SCROLL=0xc17100,CULTURE_NAME,CULTURE_WILL,CULTURE_RITUAL,CULTURE_FESTIVAL,CULTURE_MONTH,CULTURE_DAY };

static struct {
    const MacroWorld *root;
    int32_t plane_x,plane_z;
    int faction;
    char uid[17];
    QlcgCulture draft;
    float willingness,month,day;
} culture_edit;

static void close_editor(UiContext *ui) {
    culture_edit.root=NULL;
    if (ui->input_id>=CULTURE_NAME && ui->input_id<=CULTURE_DAY) app_text_focus_clear();
}

static void open_editor(UiContext *ui,const MacroWorld *owner,const TerritoryFaction *f) {
    culture_edit.root=g_app.world;
    culture_edit.plane_x=owner->opt.plane_x;culture_edit.plane_z=owner->opt.plane_z;
    culture_edit.faction=f->id;
    memcpy(culture_edit.uid,f->uid,sizeof(culture_edit.uid));
    culture_edit.draft=qlcg_culture_draft(owner,f);
    culture_edit.willingness=culture_edit.draft.expansion_willingness;
    culture_edit.month=culture_edit.draft.observances.month;
    culture_edit.day=culture_edit.draft.observances.day;
    ui_scroll_reset(ui,CULTURE_SCROLL);
}

static bool draw_editor(UiContext *ui) {
    if (!culture_edit.root) return false;
    if (culture_edit.root!=g_app.world || g_app.esc_paused || g_app.settings_in_drawer) {
        close_editor(ui);
        return false;
    }
    MacroWorld *owner=qlcg_infinite_find(g_app.world,culture_edit.plane_x,culture_edit.plane_z);
    TerritoryFaction *f=owner && culture_edit.faction<owner->faction_count?owner->factions+culture_edit.faction:NULL;
    if (!f || !f->active || strcmp(f->uid,culture_edit.uid)) {
        close_editor(ui);
        return false;
    }
    float z=ui->met.size,pad=12*z,button=ui_ctl_height(32*z,13*ui->met.scale);
    float w=fminf(480*z,ui->win_w-ui->safe_edges[0]-ui->safe_edges[2]-2*pad);
    float h=fminf(436*z,ui->win_h-ui->safe_edges[1]-ui->safe_edges[3]-2*pad);
    if (w<=2*pad || h<=3*pad+2*button) {close_editor(ui);return false;}
    float x=(ui->win_w+ui->safe_edges[0]-ui->safe_edges[2]-w)*.5f;
    float y=(ui->win_h+ui->safe_edges[1]-ui->safe_edges[3]-h)*.5f;
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,76));
    ui_panel(ui,x,y,w,h,8*z,ui->pal.bg_card,ui->pal.border_soft,ui_rgba(0,0,0,60));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,14*ui->met.scale,true,x+pad,y+pad,w-2*pad,0,
        qlcg_faction_display_name(f),ui->pal.text_main);
    float top=y+pad+button,footer=y+h-pad-button,inner=w-2*pad;
    float offset=ui_scroll_begin(ui,CULTURE_SCROLL,x+pad,top,inner,footer-top-pad);
    UiLayout layout;
    ui_layout_begin(&layout,ui,x+pad,top-offset,inner-8*z);
    QlcgCulture *draft=&culture_edit.draft;
    ui_layout_text_input(&layout,CULTURE_NAME,tr("civ.cultureName"),draft->name,sizeof(draft->name),40,NULL);
    const char *codes[QLCG_MAX_LOCALES],*labels[QLCG_MAX_LOCALES];
    int count=qlcg_culture_languages(codes,labels),language=-1;
    for (int i=0;i<count;i++) if (!strcmp(codes[i],draft->language)) language=i;
    int picked=ui_layout_labeled_segments(&layout,tr("civ.mainLanguage"),labels,count,language);
    if (picked>=0) snprintf(draft->language,sizeof(draft->language),"%s",codes[picked]);
    ui_layout_number_input(&layout,CULTURE_WILL,tr("civ.expansionWillingness"),&culture_edit.willingness,0,100,1,0,"%");
    ui_layout_text_input(&layout,CULTURE_RITUAL,tr("civ.ritualName"),draft->observances.ritual,sizeof(draft->observances.ritual),40,NULL);
    ui_layout_text_input(&layout,CULTURE_FESTIVAL,tr("civ.festivalName"),draft->observances.festival,sizeof(draft->observances.festival),40,NULL);
    ui_layout_number_input(&layout,CULTURE_MONTH,tr("civ.festivalMonth"),&culture_edit.month,1,12,1,0,NULL);
    ui_layout_number_input(&layout,CULTURE_DAY,tr("civ.festivalDay"),&culture_edit.day,1,31,1,0,NULL);
    ui_scroll_end(ui,CULTURE_SCROLL,ui_layout_end(&layout));
    float half=(inner-pad)*.5f;
    bool cancel=ui_button(ui,x+pad,footer,half,button,tr("doll.back"),false,false);
    if (ui_button(ui,x+2*pad+half,footer,half,button,tr("game.pause.save"),true,false)) {
        draft->expansion_willingness=(uint8_t)lroundf(culture_edit.willingness);
        draft->observances.month=(uint8_t)lroundf(culture_edit.month);
        draft->observances.day=(uint8_t)lroundf(culture_edit.day);
        if (qlcg_culture_customize(owner,f,draft)) close_editor(ui);
        else app_push_toast_k(UI_TOAST_WARNING,NULL,tr("civ.cultureInvalid"));
        ui_pointer_consume(ui);
    } else if (cancel) {
        close_editor(ui);
        ui_pointer_consume(ui);
    }
    return true;
}

static UiRect civilization_rect(UiContext *ui,int rows) {
    float z=ui->met.size,font=12.0f*ui->met.scale;
    float available=(float)ui->win_w-ui->safe_edges[0]-ui->safe_edges[2]-24*z;
    float layer=g_app.atlas.layer_panel_open?qlcg_minf(260*z,(float)ui->win_w*.42f):0;
    UiRect r={ui->safe_x_px+12*z,ui->safe_y_px+game_top_bar_height(ui)+game_atlas_tools_height(ui)+12*z,
        qlcg_minf(360*z,available-layer),font*1.62f*rows+22*z};
    if (!g_app.esc_paused && !g_app.settings_in_drawer) {
        UiRect chat = game_chat_bounds(ui, NULL);
        if (chat.h > 0 && chat.w + r.w + 12*z <= available-layer)
            r.x += chat.w;
        else
            r.y = fmaxf(r.y, chat.y + chat.h + 12*z);
    }
    return r;
}

bool game_civilization_over_ui(UiContext *ui) {
    if (culture_edit.root && culture_edit.root==g_app.world) return true;
    if(!visible()) return false;
    const MacroWorld *owner;
    const TerritoryFaction *f;
    if (!summary_target(&owner,&f)) return false;
    int rows=CIV_SUMMARY_ROWS+(qlcg_culture_for_faction(owner,f)?CIV_CULTURE_ROWS:0);
    UiRect r=civilization_rect(ui,rows);
    return r.w>=160*ui->met.size && ui_hit(ui,r.x,r.y,r.w,r.h);
}

static void population_text(char *out,size_t size,uint64_t n) {
    bool english=!strncmp(qlcg_i18n_get_locale(),"en",2);
    double scale=english?(n>=1000000000?1e9:n>=1000000?1e6:n>=10000?1e3:1):
        (n>=100000000?1e8:n>=10000?1e4:1);
    if (scale==1) {snprintf(out,size,"%llu",(unsigned long long)n);return;}
    bool ja=!strncmp(qlcg_i18n_get_locale(),"ja",2),tw=strstr(qlcg_i18n_get_locale(),"TW")!=NULL;
    const char *unit=english?(scale==1e9?"B":scale==1e6?"M":"K"):
        scale==1e8?(ja||tw?"億":"亿"):(tw?"萬":"万");
    snprintf(out,size,"%.2f",n/scale);
    char *tail=out+strlen(out);
    while (tail>out && tail[-1]=='0') --tail;
    if (tail>out && tail[-1]=='.') --tail;
    snprintf(tail,size-(size_t)(tail-out),"%s",unit);
}
static bool refresh_summary(const MacroWorld *owner,const TerritoryFaction *f,const QlcgCulture *culture) {
    uint32_t revisions[]={qlcg_civ_economy_revision(owner),owner->territory_revision,owner->claim_revision,
        owner->jurisdiction_revision,owner->construction_revision,qlcg_civ_farms_revision(owner),
        qlcg_world_terrain_revision(owner),owner->delta_version,owner->doll_importance_revision};
    double now=qlcg_now_ms();
    int locale=qlcg_i18n_get_index();
    if (summary.owner==owner && summary.faction==f && summary.economy==owner->civ_economy &&
        summary.day==owner->last_civ_day && summary.locale==locale && now<summary.refresh_at &&
        !strcmp(summary.uid,f->uid) && !memcmp(summary.revisions,revisions,sizeof(revisions))) return true;
    QlcgCivEconomySnapshot s;
    if (!qlcg_civ_economy_snapshot(owner,f,&s)) return false;
    summary.owner=owner;summary.faction=f;summary.economy=owner->civ_economy;
    summary.day=owner->last_civ_day;summary.locale=locale;summary.refresh_at=now+250;
    memcpy(summary.uid,f->uid,sizeof(summary.uid));
    memcpy(summary.revisions,revisions,sizeof(summary.revisions));
    char (*text)[QLCG_DOLL_FULL_NAME_BYTES+48]=summary.text;
    QlcgCivCost expand=qlcg_civ_expand_cost(),upgrade=qlcg_civ_upgrade_cost(s.level);
    snprintf(text[0],sizeof(text[0]),tr("civ.settlement"),qlcg_faction_display_name(f),s.level);
    char population[48];population_text(population,sizeof(population),s.total_population);
    snprintf(text[1],sizeof(text[1]),tr("civ.districtPopulation"),population,s.farm_count);
    snprintf(text[2],sizeof(text[2]),tr("civ.stock"),s.food,s.energy,s.materials);
    snprintf(text[3],sizeof(text[3]),tr("civ.districtLand"),(unsigned long long)s.land_chunks,s.expansion_used,s.expansion_limit,qlcg_civ_economy_block_name(s.expand_block));
    snprintf(text[4],sizeof(text[4]),tr("civ.expansionCost"),expand.food,expand.materials,s.food_reserve);
    snprintf(text[5],sizeof(text[5]),tr("civ.upgrade"),qlcg_civ_economy_block_name(s.upgrade_block));
    if(s.level>=QLCG_CIV_LEVEL_MAX) snprintf(text[6],sizeof(text[6]),"%s",tr("civ.maximumLevel"));
    else snprintf(text[6],sizeof(text[6]),tr("civ.upgradeCost"),upgrade.population,upgrade.food,upgrade.materials);
    char leader_name[QLCG_DOLL_FULL_NAME_BYTES];
    const QlcgDollLifeResident *leader=qlcg_doll_life_find(owner,f,f->leader_id);
    if (leader) qlcg_doll_display_name(leader,leader_name,sizeof(leader_name));
    const char *name=leader?leader_name:f->leader_name;
    snprintf(text[7],sizeof(text[7]),tr("civ.leader"),name[0]?name:tr("doll.unnamed"));
    snprintf(text[8],sizeof(text[8]),tr("civ.rations"),s.daily_food,s.foragers);
    snprintf(text[9],sizeof(text[9]),tr("civ.dailyEnergy"),s.adult_energy+s.building_energy,s.adult_energy,s.building_energy,s.carpenters);
    if (culture) {
        snprintf(text[10],sizeof(text[10]),tr("civ.culture"),culture->name,qlcg_culture_language_label(culture->language));
        snprintf(text[11],sizeof(text[11]),tr("civ.willingness"),(int)culture->expansion_willingness);
        snprintf(text[12],sizeof(text[12]),tr("civ.ritual"),culture->observances.ritual);
        snprintf(text[13],sizeof(text[13]),tr("civ.festival"),culture->observances.festival,
            (int)culture->observances.month,(int)culture->observances.day);
    }
    return true;
}

bool game_civilization_draw(UiContext *ui) {
    if (draw_editor(ui)) return true;
    if(!visible()) return false;
    const TerritoryFaction *f;
    const MacroWorld *owner;
    if (!summary_target(&owner,&f)) return false;
    const QlcgCulture *culture=qlcg_culture_for_faction(owner,f);
    int rows=CIV_SUMMARY_ROWS+(culture?CIV_CULTURE_ROWS:0);
    UiRect r=civilization_rect(ui,rows);float z=ui->met.size,font=12.0f*ui->met.scale,line=font*1.62f;
    if(r.w<160*z || !refresh_summary(owner,f,culture)) return false;
    ui_draw_rect(ui,r.x,r.y,r.w,r.h,ui_rgba(36,28,19,225));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,ui_rgba(251,244,227,64));
    ui_draw_rect(ui,r.x,r.y,3*z,r.h,ui_rgb_hex(f->main_color,255));
    for(int i=0;i<rows-1;i++)
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,i==0,r.x+12*z,r.y+10*z+line*i,r.w-24*z,0,summary.text[i],
            i==0?ui_rgba(255,245,211,255):ui_rgba(234,226,211,255));
    if (!g_app.esc_paused && !g_app.settings_in_drawer &&
        ui_btn(ui,r.x+12*z,r.y+6*z+line*(rows-1),r.w-24*z,line,tr("civ.editCulture"),BTN_GHOST,true,font,false)) {
        open_editor(ui,owner,f);
        ui_pointer_consume(ui);
        return true;
    }
    return false;
}
