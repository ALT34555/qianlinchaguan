#include "hud_civilization.h"
#include "hud_layout.h"
#include "history_view.h"
#include "view_atlas_layers.h"
#include "app/app_doll_control.h"
#include "systems/operations/ops_caravan.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_claims.h"
#include "ui/ui_scroll.h"
#include <stdlib.h>

enum { ROSTER_SCROLL=0xD01105 };
static MacroWorld *selection(void) {
    AtlasRenderer *ar=&g_app.atlas;
    if (g_app.screen!=SCREEN_IN_GAME || g_app.view_mode!=VIEW_MODE_2D ||
        !g_app.world || g_app.world->opt.play_mode!=PLAY_MODE_LEISURE || !ar->has_selection ||
        g_app.esc_paused || g_app.settings_in_drawer || game_inventory_modal() || g_app.chat_open) return NULL;
    return qlcg_infinite_find(g_app.world,ar->sel_plane_x,ar->sel_plane_z);
}
static bool in_chunk(const MacroWorld *place,const QlcgDollLifeResident *r) {
    const ChunkInspectInfo *cell=&g_app.atlas.sel_info;
    if (!r || (int)floorf(r->wz/CHUNK_SIZE)!=cell->cz) return false;
    int cx=(int)floorf(r->wx/CHUNK_SIZE),selected=cell->cx;
    return cx==selected || (!qlcg_world_flat(place) &&
        qlcg_claims_canonical(place,&cx,cell->cz) && qlcg_claims_canonical(place,&selected,cell->cz) && cx==selected);
}
typedef struct {
    QlcgDollRef ref;
    const QlcgDollLifeResident *resident;
} RosterEntry;

static struct {
    UiContext *ui;
    uint32_t frame;
    const MacroWorld *place;
    int x,z;
    QlcgCivTerritory territory;
    RosterEntry *placed;
    size_t count,capacity;
    QlcgHistoryList history;
    bool history_open;
} roster;

static void roster_prepare(UiContext *ui,const MacroWorld *place) {
    const ChunkInspectInfo *cell=&g_app.atlas.sel_info;
    if (roster.ui==ui && roster.frame==ui->frame_idx && roster.place==place &&
        roster.x==cell->cx && roster.z==cell->cz) return;
    if (roster.place!=place || roster.x!=cell->cx || roster.z!=cell->cz) {
        roster.history_open=false;
        game_history_list_release(&roster.history);
    }
    roster.ui=ui;roster.frame=ui->frame_idx;roster.place=place;
    roster.x=cell->cx;roster.z=cell->cz;roster.count=0;
    qlcg_civ_territory_at(place,cell->cx,cell->cz,&roster.territory);
    for (size_t i=0;i<place->placed_used;i++) {
        QlcgDollRef ref=place->placed_refs[i];
        const QlcgDollLifeResident *r=qlcg_doll_resolve(place,ref,NULL,NULL);
        if (!in_chunk(place,r)) continue;
        const TerritoryFaction *f=roster.territory.faction;
        if (f && ref.plane_x==roster.territory.owner->opt.plane_x && ref.plane_z==roster.territory.owner->opt.plane_z &&
            !strcmp(f->uid,ref.camp_uid)) continue;
        if (roster.count==roster.capacity) {
            size_t capacity=roster.capacity?roster.capacity*2:8;
            RosterEntry *rows=realloc(roster.placed,capacity*sizeof(*rows));
            if (!rows) break;
            roster.placed=rows;roster.capacity=capacity;
        }
        roster.placed[roster.count++]=(RosterEntry){ref,r};
    }
}

static bool roster_summary(const TerritoryFaction *f,int slot,QlcgDollLifeResident *resident) {
    if (!f || slot<0 || slot>=qlcg_civ_npc_count(roster.territory.owner,f) || slot>=QLCG_LIFE_RESIDENTS) return false;
    uint8_t remaining[DOLL_SETTLEMENT_JOBS];
    memcpy(remaining,f->occupations,sizeof(remaining));
    int job=0;
    for (int i=0;i<=slot;i++) {
        job=qlcg_doll_next_job(remaining,i);
        if (job<0) return false;
        remaining[job]--;
    }
    *resident=(QlcgDollLifeResident){.id=qlcg_doll_resident_id(f,slot),.slot=(uint8_t)slot,.role=(uint8_t)qlcg_doll_job_role(job)};
    if (resident->id==f->leader_id) snprintf(resident->name,sizeof(resident->name),"%s",f->leader_name);
    return true;
}

static UiRect roster_rect(UiContext *ui) {
    MacroWorld *place=selection();
    if (!place) return (UiRect){0};
    roster_prepare(ui,place);
    if (!roster.territory.faction && !roster.count) return (UiRect){0};
    float z=ui->met.size;
    float right=ui->win_w-ui->safe_edges[2]-8*z;
    if (g_app.atlas.layer_panel_open) right=game_atlas_panel_bounds(ui).x-6*z;
    float w=fminf(310*z,right-ui->safe_x_px-5*z);
    float bottom=ui->win_h-ui->safe_edges[3]-game_atlas_detail_height(ui)-6*z;
    float available_h=bottom-ui->safe_y_px-game_top_bar_height(ui)-game_atlas_tools_height(ui)-4*z;
    float h=fminf(available_h,(g_app.atlas.roster_open?240:40)*z);
    return w>=90*z && h>=32*z?(UiRect){right-w,bottom-h,w,h}:(UiRect){0};
}
bool game_atlas_roster_hit(UiContext *ui) {
    UiRect r=roster_rect(ui);
    return r.w>0 && ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);
}
static void resident_row(UiContext *ui,UiRect r,float y,float row,QlcgDollRef ref,const QlcgDollLifeResident *body) {
    if (y+row<r.y || y>=r.y+r.h) return;
    MacroWorld *home=NULL;
    int faction=-1;
    qlcg_doll_resolve(roster.place,ref,&home,&faction);
    const TerritoryFaction *owner=home && faction>=0?home->factions+faction:NULL;
    const QlcgDollType *type=qlcg_doll_resident_type(home,owner,body);
    const char *key=qlcg_doll_job_key(body->role);
    const char *role=type && type->profession_group?qlcg_i18n_content_text(qlcg_doll_profession_name(type)):
        key?tr(key):qlcg_i18n_content_text(qlcg_doll_role_name(body->role));
    char name[QLCG_DOLL_FULL_NAME_BYTES],text[QLCG_DOLL_FULL_NAME_BYTES+96];
    qlcg_doll_display_name(body,name,sizeof(name));
    if (name[0]) snprintf(text,sizeof(text),"%s · %s",name,role);
    else snprintf(text,sizeof(text),"%s · %u",role,(unsigned)body->slot+1);
    if (body->travelled && body->placed) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,faction);
        if (camp && (camp->caravan.members&(1u<<body->slot))) {
            const QlcgCaravan *g=&camp->caravan;
            static const char *const phases[]={"caravan.outbound","caravan.camped","caravan.join","caravan.home"};
            const char *profession=type && type->profession_group?role:tr(qlcg_caravan_role_key(qlcg_caravan_role(camp,body)));
            snprintf(text,sizeof(text),"%s%s%s · %s (%d, %d)",name,name[0]?" · ":"",
                profession,tr(phases[g->phase]),g->cx,g->cz);
            size_t used=strlen(text);
            snprintf(text+used,sizeof(text)-used," · ");
            used=strlen(text);snprintf(text+used,sizeof(text)-used,tr("caravan.cargo"),g->food);
        }
    }
    if (ui_button(ui,r.x,y,r.w,row-2*ui->met.size,text,false,false)) {
        g_app.atlas.roster_choice=ref;ui_pointer_consume(ui);
    }
}
bool game_atlas_doll_roster(UiContext *ui) {
    UiRect r=roster_rect(ui);
    if (!r.w) return false;
    AtlasRenderer *ar=&g_app.atlas;
    float z=ui->met.size,row=fminf(36*z,r.h),pad=2*z;
    ui_draw_rect(ui,r.x,r.y,r.w,r.h,ui->pal.bg_card);
    if (ui_button(ui,r.x+pad,r.y+pad,r.w-2*pad,row-pad,tr("doll.roster"),ar->roster_open,false)) {
        ar->roster_open=!ar->roster_open;ar->roster_choice=(QlcgDollRef){0};
        roster.history_open=false;
        ui_scroll_reset(ui,ROSTER_SCROLL);ui_pointer_consume(ui);return false;
    }
    if (!ar->roster_open) return false;
    r.y+=row;r.h-=row;r.x+=pad;r.w-=2*pad;
    const MacroWorld *owner=roster.territory.owner;
    const TerritoryFaction *f=roster.territory.faction;
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(owner,f);
    if (ar->roster_choice.id) {
        QlcgDollLifeResident preview;
        const QlcgDollLifeResident *body=app_doll_lookup(ar->roster_choice,NULL,NULL);
        if (!body && f && !camp && !strcmp(f->uid,ar->roster_choice.camp_uid) &&
            ar->roster_choice.plane_x==owner->opt.plane_x && ar->roster_choice.plane_z==owner->opt.plane_z) {
            for (int i=0;roster_summary(f,i,&preview);i++) if (preview.id==ar->roster_choice.id) {body=&preview;break;}
        }
        if (!body) {ar->roster_choice=(QlcgDollRef){0};return false;}
        char name[QLCG_DOLL_FULL_NAME_BYTES];
        qlcg_doll_display_name(body,name,sizeof(name));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,13*ui->met.scale,true,r.x,r.y,r.w,0,
            name[0]?name:qlcg_i18n_content_text(qlcg_doll_role_name(body->role)),ui->pal.text_main);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,13*ui->met.scale,false,r.x,r.y+row,r.w,0,tr("doll.switchPrompt"),ui->pal.text_sub);
        if (ui_button(ui,r.x,r.y+r.h-row,r.w*.48f,row,tr("doll.no"),false,false)) {
            ar->roster_choice=(QlcgDollRef){0};ui_pointer_consume(ui);
        } else if (ui_button(ui,r.x+r.w*.51f,r.y+r.h-row,r.w*.49f,row,tr("settings.confirm.yes"),true,false)) {
            QlcgDollRef ref=ar->roster_choice;ar->roster_choice=(QlcgDollRef){0};ui_pointer_consume(ui);
            if (app_doll_remote(ref)) {ar->roster_open=false;return true;}
            app_push_toast_k(UI_TOAST_WARNING,NULL,tr("doll.unavailable"));
        }
        return false;
    }
    if (f) {
        game_history_list_update(&roster.history,owner,qlcg_polity_faction_ref(owner,f),true);
        if (roster.history.count) {
            if (ui_button(ui,r.x,r.y,r.w,row-pad,tr("history.deceased"),roster.history_open,false)) {
                roster.history_open=!roster.history_open;
                roster.history.offset=0;
                ui_scroll_reset(ui,ROSTER_SCROLL);ui_pointer_consume(ui);
            }
            r.y+=row;r.h-=row;
            if (roster.history_open) {
                game_history_page(ui,r,&roster.history);
                return false;
            }
            if (r.h<=0) return false;
        }
    }
    float y=r.y-ui_scroll_begin(ui,ROSTER_SCROLL,r.x,r.y,r.w,r.h);
    int rows=0;
    for (int i=0;f && i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollLifeResident summary;
        if (camp ? !(camp->active_slots&(1u<<i)) : !roster_summary(f,i,&summary)) continue;
        const QlcgDollLifeResident *body=camp?camp->residents+i:&summary;
        QlcgDollRef ref={.id=body->id,.plane_x=owner->opt.plane_x,.plane_z=owner->opt.plane_z,
            .faction_hint=(uint16_t)(f->id+1)};
        memcpy(ref.camp_uid,f->uid,sizeof(ref.camp_uid));
        resident_row(ui,r,y+rows++*row,row,ref,body);
    }
    for (size_t i=0;i<roster.count;i++)
        resident_row(ui,r,y+rows++*row,row,roster.placed[i].ref,roster.placed[i].resident);
    ui_scroll_end(ui,ROSTER_SCROLL,rows*row);
    return false;
}
