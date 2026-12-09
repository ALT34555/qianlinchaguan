#include "app/app_state.h"
#include <stddef.h>
#include "hud_layout.h"
#include "history_view.h"
#include "app/app_doll_control.h"
#include "ui/ui_sprite.h"
#include "ui/ui_scroll.h"
#include "systems/dolls/doll_family.h"
#include "systems/operations/ops_caravan.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/world_infinite.h"
#include "terrain3d/terrain_dolls.h"
#include <stdlib.h>

static const float inspect_reach=QLCG_DOLL_INTERACT_REACH;

static bool can_inspect(void) {
    return g_app.screen==SCREEN_IN_GAME&&g_app.view_mode==VIEW_MODE_3D&&g_app.world&&g_app.region&&
        !g_app.esc_paused&&!g_app.settings_in_drawer&&!g_app.chat_open&&
        !game_inventory_modal()&&!g_app.touch_layout_edit&&!g_app.terrain.seat.pose&&!settings_confirm_active();
}

static const QlcgDollLifeResident *find_resident(const TerrainDollRef *ref,const TerritoryFaction **out_faction,
                                                const QlcgDollLifeCamp **out_camp,MacroWorld **owner) {
    int f=-1;
    QlcgDollLifeResident *r=app_doll_lookup(*ref,owner,&f);
    if (r && f>=0) {
        *out_faction=&(*owner)->factions[f];*out_camp=qlcg_doll_life_camp_at(*owner,f);
    }
    return r;
}

static bool selected(void) {
    return g_app.doll_panel.resident.id&&g_app.doll_panel.world==g_app.world&&g_app.doll_panel.region==g_app.region;
}

enum { DOLL_GIFTS_SCROLL=0xD01102, DOLL_INFO_SCROLL=0xD01103, DOLL_NAME_INPUT=0xD01104,
       DOLL_CLAN_INPUT=0xD01106, DOLL_FAMILY_SCROLL=0xD01107 };
typedef enum { DOLL_MENU, DOLL_GIFTS, DOLL_SWITCH_CONFIRM, DOLL_STATUS, DOLL_FAMILY } DollPanelPage;
static DollPanelPage page;
static float anchor_x,anchor_y;
static bool editing_name;
static char name_draft[QLCG_DOLL_NAME_BYTES];
static char clan_draft[QLCG_DOLL_NAME_BYTES];
static struct {
    QlcgDollFamilyRef origin,focus;
    QlcgDollFamilyTree tree;
    uint64_t revision;
} family_view;

static void close_family(void) {
    free(family_view.tree.rows);
    family_view.tree=(QlcgDollFamilyTree){0};
    family_view.focus=(QlcgDollFamilyRef){0};
}

static void clear_name_focus(void) {
    if (g_app.ui.input_id==DOLL_NAME_INPUT || g_app.ui.input_id==DOLL_CLAN_INPUT) app_text_focus_clear();
}

static void load_name_drafts(const QlcgDollLifeResident *r) {
    editing_name=false;
    snprintf(name_draft,sizeof(name_draft),"%s",r->name);
    snprintf(clan_draft,sizeof(clan_draft),"%s",r->clan.name);
}

bool game_doll_panel_open(void) {
    return g_app.screen==SCREEN_IN_GAME && g_app.view_mode==VIEW_MODE_3D && selected();
}

bool game_doll_panel_close(void) {
    bool open=selected();
    close_family();
    clear_name_focus();
    g_app.doll_panel.resident=(TerrainDollRef){0};
    g_app.doll_panel.world=NULL;
    g_app.doll_panel.region=NULL;
    page=DOLL_MENU;
    return open;
}

bool game_doll_panel_back(void) {
    if (!game_doll_panel_open()) return false;
    if (page==DOLL_FAMILY) {close_family();page=DOLL_STATUS;return true;}
    if (page==DOLL_MENU || (page==DOLL_STATUS && app_doll_interact(g_app.doll_panel.resident)==app_doll_controlled_resident())) return game_doll_panel_close();
    clear_name_focus();
    page=DOLL_MENU;
    return true;
}

bool game_doll_panel_self(void) {
    TerrainDollRef ref;
    const QlcgDollLifeResident *r=app_doll_controlled_resident();
    if (!r || !app_doll_controlled(&ref) || !g_app.region) return false;
    g_app.esc_paused=false;g_app.view_mode=VIEW_MODE_3D;
    g_app.doll_panel.world=g_app.world;g_app.doll_panel.region=g_app.region;g_app.doll_panel.resident=ref;
    page=DOLL_STATUS;
    load_name_drafts(r);
    ui_scroll_reset(&g_app.ui,DOLL_INFO_SCROLL);
    app_key_track_clear();app_set_mouse_lock(false);
    return true;
}

static UiRect inspect_button(const UiContext *ui) {
    float size=ui->met.size,w=fminf(150*size,ui->win_w*.70f);
    return (UiRect){(ui->win_w-w)*.5f,ui->win_h*.58f,w,40*size};
}

static UiRect panel_rect(UiContext *ui) {
    float z=ui->met.size, left=ui->safe_edges[0], right=ui->win_w-ui->safe_edges[2];
    float top=ui->safe_edges[1], bottom=ui->win_h-ui->safe_edges[3];
    float w=fminf(418*z,(right-left)*.94f);
    float h=fminf((page==DOLL_SWITCH_CONFIRM?172:page==DOLL_FAMILY?500:380)*z,(bottom-top)*.94f);
    return (UiRect){(left+right-w)*.5f,(top+bottom-h)*.5f,w,h};
}

static bool aim_has_resident(void) {
    const AimProbeResult *aim=&g_app.terrain.aim;
    return (!g_app.terrain.external_camera || g_app.terrain.camera_reticle_visible) &&
           aim->kind==AIM_HIT_DOLL && aim->dist_m<=inspect_reach && aim->doll.id;
}

bool game_doll_panel_over_ui(UiContext *ui) {
    if (!can_inspect()) return false;
    if (selected()) return true;
    if (!g_app.settings.touch_controls || !aim_has_resident()) return false;
    UiRect r=inspect_button(ui);
    return ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);
}

bool game_doll_panel_interact(void) {
    if (!can_inspect() || selected() ||
        (g_app.terrain.external_camera && !g_app.terrain.camera_reticle_visible)) return false;
    TerrainToolHit hit;
    if (!qlcg_terrain_tool_target(&g_app.terrain,g_app.region,g_app.world,inspect_reach,&hit) || hit.kind!=AIM_HIT_DOLL)
        return false;
    if (!app_doll_interact(hit.doll)) return false;
    if (g_app.inventory_ui.quick) game_inventory_quick_toggle();
    g_app.doll_panel.world=g_app.world;
    g_app.doll_panel.region=g_app.region;
    g_app.doll_panel.resident=hit.doll;
    qlcg_doll_record_contact(g_app.world,hit.doll,g_app.clock.unix_ms,DOLL_CONTACT_DIALOGUE);
    page=DOLL_MENU;
    anchor_x=g_app.terrain.external_camera?g_app.terrain.camera_reticle[0]:.5f;
    anchor_y=g_app.terrain.external_camera?g_app.terrain.camera_reticle[1]:.5f;
    app_key_track_clear();
    app_set_mouse_lock(false);
    return true;
}

void game_doll_panel_input(UiContext *ui) {
    if (!can_inspect() || selected() || !g_app.settings.touch_controls || !aim_has_resident()) return;
    UiRect r=inspect_button(ui);
    bool blocked=ui->input_blocked;
    if (game_doll_panel_over_ui(ui) && !game_inventory_over_ui(ui) && !g_app.inventory_ui.pointer_owned &&
        !game_chat_over_ui(ui) && !game_debug_over_ui(ui) && !ui->toast_blocked)
        ui->input_blocked=false;
    bool clicked=ui_button(ui,r.x,r.y,r.w,r.h,tr("doll.inspect"),false,true);
    const SpriteDef *sprite=ui_sprite_by_name("btn-interact");
    float icon=r.h*.73f;
    if (sprite) ui_sprite_icon4(ui,sprite,r.x+r.h*.14f,r.y+(r.h-icon)*.5f,icon,
                                tk_of(ui,QL_SURFACE),tk_of(ui,QL_PRIMARY_UI),tk_of(ui,QL_ACCENT_UI));
    ui->input_blocked=blocked;
    if (clicked) { game_doll_panel_interact(); ui_pointer_consume(ui); }
}

static int need_percent(int value) { return (100*value+QLCG_LIFE_NEED_MAX/2)/QLCG_LIFE_NEED_MAX; }

static const char *task_name(int task) {
    static const char *const keys[]={"doll.task.routine","doll.task.rest","doll.task.meal","doll.task.tea",
        "doll.task.harvest","doll.task.shift","doll.task.recover","doll.task.minister"};
    return task>=0&&task<DOLL_LIFE_TASK_COUNT?tr(keys[task]):tr("doll.target.none");
}

static const char *reason_name(int reason) {
    static const char *const keys[]={"doll.reason.schedule","doll.reason.tired","doll.reason.hungry",
        "doll.reason.lonely","doll.reason.crop","doll.reason.cover","doll.reason.lowCondition","doll.reason.lowWill"};
    return reason>=0&&reason<DOLL_LIFE_REASON_COUNT?tr(keys[reason]):tr("doll.target.none");
}

static const char *target_name(int target) {
    static const char *const keys[]={"doll.target.none","doll.target.home","doll.target.hearth","doll.target.chair",
        "doll.target.field","doll.target.watch","doll.target.table","doll.target.granary","doll.target.altar","doll.target.resident"};
    return target>=0&&target<DOLL_LIFE_TARGET_COUNT?tr(keys[target]):tr("doll.target.none");
}

static const char *routine_name(int state) {
    static const char *const keys[]={"doll.state.walk","doll.state.work","doll.state.fire","doll.state.sleep",
        "doll.state.watch","doll.state.approach","doll.state.return","doll.state.protect","doll.state.patrol",
        "doll.state.idle","doll.state.run","doll.state.signal","doll.state.survey","doll.state.guard","doll.state.craft"};
    return state>=0&&state<(int)(sizeof(keys)/sizeof(keys[0]))?tr(keys[state]):task_name(DOLL_LIFE_ROUTINE);
}

static struct {
    Inventory source,recipient;
    InventoryChoice choices[INV_ITEM_COUNT];
    unsigned available[INV_ITEM_COUNT];
    bool valid;
} gift_cache;

static bool same_gift_layout(const Inventory *a,const Inventory *b) {
    if (memcmp(a,b,offsetof(Inventory,wear))) return false;
    for (int i=0;i<INV_CELL_COUNT;i++)
        if ((!a->wear[i])!=(!b->wear[i])) return false;
    return true;
}

static void refresh_gifts(const Inventory *inv,const Inventory *recipient) {
    if (gift_cache.valid && same_gift_layout(inv,&gift_cache.source) &&
        same_gift_layout(recipient,&gift_cache.recipient)) return;
    gift_cache.source=*inv;gift_cache.recipient=*recipient;gift_cache.valid=true;
    memset(gift_cache.available,0,sizeof(gift_cache.available));
    inventory_choices(inv,gift_cache.choices);
    for (int id=1;id<inventory_item_end();id++) if (gift_cache.choices[id].count) {
        Inventory pocket=*recipient;
        InventoryChoice choice=gift_cache.choices[id];
        if (inventory_anchor_wear(inv,choice.first)) {
            Inventory source=*inv;
            if (!inventory_transfer_one(&source,choice.first,&pocket)) continue;
            gift_cache.available[id]=1;
            --choice.count;
        }
        gift_cache.available[id]+=inventory_add_count(&pocket,(InventoryItem)id,(unsigned)choice.count);
    }
}

static void gift_list(UiContext *ui,UiRect r,TerrainDollRef ref,const Inventory *recipient) {
    refresh_gifts(&g_app.world->inventory,recipient);
    float z=ui->met.size, row=fmaxf(40*z,18*ui->met.scale), gap=4*z;
    float offset=ui_scroll_begin(ui,DOLL_GIFTS_SCROLL,r.x,r.y,r.w,r.h),y=r.y-offset;
    int lines=0;
    for (int id=1;id<inventory_item_end();id++) {
        unsigned available=gift_cache.available[id];
        if (!available) continue;
        if (y+row>r.y && y<r.y+r.h) {
            const char *name=tr(inventory_item_info((InventoryItem)id)->name_key);
            char label[160];
            snprintf(label,sizeof(label),"%s  ×%u",name,available);
            bool picked=ui_button(ui,r.x,y,r.w,row,label,false,false);
            float sz=row-6*z;
            game_inventory_art(ui,(InventoryItem)id,(UiRect){r.x+4*z,y+3*z,sz,sz},false);
            if (picked) {
                bool ok=app_doll_give(ref,gift_cache.choices[id].first);
                if (ok) snprintf(label,sizeof(label),tr("doll.given"),name);
                app_push_toast_k(ok?UI_TOAST_SUCCESS:UI_TOAST_WARNING,NULL,ok?label:tr("doll.giveFailed"));
                ui_pointer_consume(ui);
            }
        }
        ++lines;
        y+=row+gap;
    }
    if (!lines) ui_draw_text_ellipsis(ui,UI_FACE_BODY,12*ui->met.scale,false,r.x,r.y,r.w,1,tr("doll.noItems"),ui->pal.text_sub);
    ui_scroll_end(ui,DOLL_GIFTS_SCROLL,fmaxf(0,lines*(row+gap)-gap));
}

static void interaction_menu(UiContext *ui,const char *identity,TerrainDollRef ref,bool leisure,MacroWorld *home,const TerritoryFaction *f,const QlcgDollLifeResident *resident) {
    static const struct { const char *label; DollPanelPage page; } actions[]={
        {"doll.give",DOLL_GIFTS},{"doll.possess",DOLL_SWITCH_CONFIRM},{"doll.viewStatus",DOLL_STATUS},
        {"doll.reproduce",DOLL_MENU}
    };
    static const int jobs[]={DOLL_ROLE_FORAGER,DOLL_ROLE_GATHER,DOLL_ROLE_CARPENTER,DOLL_ROLE_MASON};
    static const char *const job_labels[]={"doll.job.forage","doll.job.farm","doll.job.carpenter","doll.job.mason"};
    int rows[4+sizeof(jobs)/sizeof(*jobs)],count=0;
    if (app_doll_controlled(NULL)) rows[count++]=0;
    if (leisure) rows[count++]=1;
    rows[count++]=2;
    if (app_doll_can_reproduce(ref)) rows[count++]=3;
    if (f && f->is_player && resident && !resident->placed && !resident->controlled && qlcg_doll_adult(resident)) {
        for (int j=0;j<(int)(sizeof(jobs)/sizeof(*jobs));j++) if (jobs[j]!=resident->role &&
            (jobs[j]!=DOLL_ROLE_GATHER || qlcg_doll_job_key(resident->role))) rows[count++]=4+j;
    }
    float z=ui->met.size,margin=8*z;
    float left=ui->safe_edges[0]+margin,right=ui->win_w-ui->safe_edges[2]-margin;
    float top=ui->safe_edges[1]+margin,bottom=ui->win_h-ui->safe_edges[3]-margin;
    float w=fminf(246*z,right-left),available=bottom-top;
    if (w<=0 || available<=0) return;
    float pad=fminf(10*z,fminf(w,available)*.08f),gap=pad*.5f;
    float px=14*ui->met.scale;
    float row=fminf(ui_ctl_height(38*z,px),(available-2*pad-count*gap)/(count+1));
    px=fminf(px,row*.48f);
    float h=2*pad+(count+1)*row+count*gap;
    float target_x=anchor_x*ui->win_w;
    float x=target_x+2*margin;
    if (x+w>right) x=target_x-w-2*margin;
    x=qlcg_clampf(x,left,right-w);
    float y=qlcg_clampf(anchor_y*ui->win_h-h*.5f,top,bottom-h);

    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,55));
    ui_panel(ui,x,y,w,h,8*z,with_alpha(ui->pal.bg_card,.99f),ui->pal.border_soft,ui_rgba(0,0,0,60));
    ui_draw_rect(ui,x,y,3*z,h,tk_of(ui,QL_PRIMARY_UI));
    x+=pad; y+=pad; w-=2*pad;
    const char *close=tr("doll.close");
    float close_w=fminf(w*.38f,ui_text_width_px(ui,UI_FACE_BODY,px,false,close)+18*z);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,true,x,y+(row-px*1.4f)*.5f,w-close_w-gap,0,identity,ui->pal.text_main);
    ui_clip_push(ui,x+w-close_w,y,close_w,row);
    bool closed=ui_btn(ui,x+w-close_w,y,close_w,row,close,BTN_QUIET,false,px,false);
    ui_clip_pop(ui);
    if (closed) {
        game_doll_panel_close();ui_pointer_consume(ui);return;
    }
    for (int i=0;i<count;i++) {
        y+=row+gap;
        int action=rows[i];
        const char *label=action>=4?job_labels[action-4]:actions[action].label;
        if (ui_btn(ui,x,y,w,row,tr(label),BTN_GHOST,true,px,false)) {
            if (action>=4) {
                int role=jobs[action-4];
                qlcg_doll_assign_job(home,f->id,resident->id,role);
                ui_pointer_consume(ui);return;
            }
            if (action==3) {
                TerrainDollRef mother;
                if (app_doll_reproduce(ref,&mother)) {
                    g_app.doll_panel.resident=mother;
                    page=DOLL_STATUS;
                    ui_scroll_reset(ui,DOLL_INFO_SCROLL);
                } else app_push_toast_k(UI_TOAST_WARNING,NULL,tr("doll.unavailable"));
                ui_pointer_consume(ui);
                return;
            }
            page=actions[action].page;
            if (page==DOLL_GIFTS) ui_scroll_reset(ui,DOLL_GIFTS_SCROLL);
            if (page==DOLL_STATUS) ui_scroll_reset(ui,DOLL_INFO_SCROLL);
            ui_pointer_consume(ui);
        }
    }
}

static float name_row(UiContext *ui,TerrainDollRef ref,const MacroWorld *owner,const TerritoryFaction *faction,
                      const char *identity,
                      float x,float y,float text_w,float btn,float gap,float close_w,float px) {
    float edit_w=text_w-close_w-gap;
    if (!editing_name) {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,x,y+(btn-px*1.4f)*.5f,edit_w,0,identity,tk_of(ui,QL_PRIMARY_TEXT));
        if (ui_button(ui,x+edit_w+gap,y,close_w,btn,tr("doll.name"),false,false)) {
            editing_name=true;
            ui_pointer_consume(ui);
        }
        return btn;
    }
    float field_w=(edit_w-gap)*.5f,label_h=px*1.45f;
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px*.85f,false,x,y,field_w,0,tr("doll.clanName"),ui->pal.text_sub);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px*.85f,false,x+field_w+gap,y,field_w,0,tr("doll.personalName"),ui->pal.text_sub);
    y+=label_h;
    ui_text_input(ui,DOLL_CLAN_INPUT,x,y,field_w,btn,clan_draft,sizeof(clan_draft),40,NULL);
    ui_text_input(ui,DOLL_NAME_INPUT,x+field_w+gap,y,field_w,btn,name_draft,sizeof(name_draft),40,NULL);
    if (ui_button(ui,x+edit_w+gap,y,close_w,btn,tr("game.pause.save"),false,false)) {
        bool ok=app_doll_set_identity(ref,clan_draft,name_draft);
        if (ok) { editing_name=false; clear_name_focus(); }
        app_push_toast_k(ok?UI_TOAST_SUCCESS:UI_TOAST_WARNING,NULL,tr(ok?"doll.named":"doll.unavailable"));
        ui_pointer_consume(ui);
        return btn+label_h;
    }
    static uint32_t name_draw;
    uint32_t draw=ref.id+name_draw+(uint32_t)owner->life_minute;
    const char *clan=qlcg_culture_pick_name(owner,faction,draw,true);
    const char *name=qlcg_culture_pick_name(owner,faction,draw,false);
    if (!clan && !name) return btn+label_h;
    float below=y+btn+gap;
    if (clan && ui_button(ui,x,below,field_w,btn,tr("doll.rollClan"),false,false)) {
        clear_name_focus();
        snprintf(clan_draft,sizeof(clan_draft),"%s",clan);
        name_draw++;
        ui_pointer_consume(ui);
    } else if (name && ui_button(ui,x+field_w+gap,below,field_w,btn,tr("doll.rollName"),false,false)) {
        clear_name_focus();
        snprintf(name_draft,sizeof(name_draft),"%s",name);
        name_draw++;
        ui_pointer_consume(ui);
    }
    return 2*btn+gap+label_h;
}

static void focus_family(UiContext *ui,QlcgDollFamilyRef ref) {
    family_view.focus=ref;
    family_view.revision=UINT64_MAX;
    ui_scroll_reset(ui,DOLL_FAMILY_SCROLL);
}

static float branch_x(UiRect r,float indent,unsigned depth) {
    return r.x+fminf(r.w*.55f,depth*indent);
}

static void draw_family(UiContext *ui,UiRect body,const QlcgDollLifeResident *resident) {
    const MacroWorld *world=g_app.world;
    const QlcgDollFamilyNode *focus=qlcg_doll_family_node(world,family_view.focus);
    float z=ui->met.size,px=13*ui->met.scale,row=ui_ctl_height(31*z,px),gap=4*z;
    char name[QLCG_DOLL_NAME_BYTES];
    if (!focus) {
        if (resident) {
            ui_draw_rect(ui,body.x,body.y,body.w,row,tk_of(ui,QL_SURFACE_HI));
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,true,body.x+10*z,body.y+(row-px*1.4f)*.5f,
                body.w-20*z,0,resident->name,ui->pal.text_main);
        }
        return;
    }
    uint64_t current=qlcg_doll_family_revision();
    if (family_view.revision!=current && qlcg_doll_family_tree(world,family_view.focus,&family_view.tree))
        family_view.revision=current;
    QlcgDollFamilyRef next={0};
    float y=body.y-ui_scroll_begin(ui,DOLL_FAMILY_SCROLL,body.x,body.y,body.w,body.h),top=y;
    if (!qlcg_doll_family_same(family_view.origin,family_view.focus)) {
        if (ui_btn(ui,body.x,y,body.w,row,tr("doll.family.return"),BTN_QUIET,true,px,false))
            next=family_view.origin;
        y+=row+gap;
    }
    const QlcgHistoryEntry *death=qlcg_chronicle_find_death(world,family_view.focus);
    if (death) {
        game_reputation_line(ui,body.x+10*z,y,body.w-20*z,px,death->deceased.levels);
        y+=row;
    }
    if (focus->parents[0].id) {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,body.x,y,body.w,0,tr("doll.family.parents"),ui->pal.text_sub);
        y+=px*1.6f;
        float available=focus->parents[1].id?(body.w-gap)*.5f:body.w;
        for (int i=0;i<2;i++) {
            const QlcgDollFamilyNode *parent=qlcg_doll_family_node(world,focus->parents[i]);
            if (!parent) continue;
            qlcg_doll_family_name(parent,name,sizeof(name));
            if (ui_btn(ui,body.x+(available+gap)*i,y,available,row,name,BTN_GHOST,true,px,false))
                next=focus->parents[i];
        }
        y+=row+gap*2;
    }
    const QlcgDollFamilyTree *tree=&family_view.tree;
    float line=row+gap,indent=15*z;
    size_t first=(size_t)fmaxf(0,floorf((body.y-y)/line));
    for (size_t i=first;i<tree->count;i++) {
        const QlcgDollFamilyRow *item=tree->rows+i;
        const QlcgDollFamilyNode *node=qlcg_doll_family_node(world,item->ref);
        float item_y=y+i*line,x=branch_x(body,indent,item->depth);
        if (item_y>=body.y+body.h) break;
        if (!node) continue;
        qlcg_doll_family_name(node,name,sizeof(name));
        if (item->parent!=SIZE_MAX) {
            float joint=fminf(x-3*z,branch_x(body,indent,item->depth-1)+5*z);
            float mid=item_y+row*.5f;
            float parent_y=y+item->parent*line+row;
            ui_draw_line(ui,joint,fmaxf(parent_y,body.y),joint,mid,z,ui->pal.border_soft);
            ui_draw_line(ui,joint,mid,x,mid,z,ui->pal.border_soft);
            if (ui_btn(ui,x,item_y,body.x+body.w-x,row,name,BTN_GHOST,true,px,false)) next=item->ref;
        } else {
            ui_draw_rect(ui,x,item_y,body.w,row,tk_of(ui,QL_SURFACE_HI));
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,true,x+10*z,item_y+(row-px*1.4f)*.5f,
                body.w-20*z,0,name,ui->pal.text_main);
        }
    }
    ui_scroll_end(ui,DOLL_FAMILY_SCROLL,y-top+tree->count*line);
    if (next.id) {focus_family(ui,next);ui_pointer_consume(ui);}
}

static void status_details(UiContext *ui,UiRect r,const TerrainDollRef *ref,const TerritoryFaction *faction,
                           const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *resident) {
    float x=r.x,text_w=r.w,line=fmaxf(18*ui->met.size,16*ui->met.scale),font=fminf(13*ui->met.scale,line*.69f);
    float y=r.y-ui_scroll_begin(ui,DOLL_INFO_SCROLL,r.x,r.y,r.w,r.h),info_start=y;
    uint32_t ink=ui->pal.text_main,muted=ui->pal.text_sub;
    char text[384];
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,faction?qlcg_faction_display_name(faction):tr("doll.independent"),muted);y+=line;
    QlcgDollRef viewer={0};
    app_doll_controlled(&viewer);
    if (qlcg_doll_reputation_visible(viewer,*ref,resident,g_app.world->opt.play_mode==PLAY_MODE_LEISURE)) {
        game_reputation_line(ui,x,y,text_w,font,qlcg_doll_levels(resident));
        y+=line;
    }
    if (resident->gestation_minutes) {
        int days=(resident->gestation_minutes+1439)/1440;
        snprintf(text,sizeof(text),tr("doll.pregnancy"),days);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x,y,text_w,0,text,ink);y+=line;
    } else if (resident->miscarried) {
        snprintf(text,sizeof(text),tr("doll.miscarriage"),resident->miscarriage_loss);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x,y,text_w,0,text,ink);y+=line;
    }
    int watch_state;float watch_position[3];
    bool watching=qlcg_terrain_dolls_watch_response(&g_app.terrain,ref,&watch_state,watch_position);
    const char *work=watching?routine_name(watch_state):resident->task==DOLL_LIFE_ROUTINE?
        routine_name(resident->routine_state):task_name(resident->task);
    if (!watching && resident->task==DOLL_LIFE_ROUTINE && resident->routine_state==DOLL_STATE_CRAFT &&
        (resident->role==DOLL_ROLE_MASON || resident->role==DOLL_ROLE_CARPENTER) &&
        camp && !(qlcg_doll_away(camp)&(1u<<resident->slot))) work=tr("doll.state.build");
    if(resident->routine_state==DOLL_STATE_SLEEP && qlcg_caravan_role_key(qlcg_caravan_role(camp,resident)))
        work=tr("doll.state.campSleep");
    if (resident->combat.unconscious) work=tr("doll.wound.unconscious");
    snprintf(text,sizeof(text),tr("doll.doing"),work);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x,y,text_w,0,text,ink);y+=line;
    snprintf(text,sizeof(text),tr("doll.reason"),reason_name(resident->reason));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    const char *target=target_name(resident->target);
    if(camp&&resident->task==DOLL_LIFE_TEA&&resident->target==DOLL_LIFE_CHAIR&&!resident->moving&&camp->chair_owner==resident->id&&
       hypotf(resident->x-camp->chair_x,resident->z-camp->chair_z)<.08f)
        snprintf(text,sizeof(text),tr("doll.seated"),target);
    else snprintf(text,sizeof(text),tr(resident->moving?"doll.going":"doll.target"),target);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    y+=line*game_doll_status_rows(ui,(UiRect){r.x,y,r.w,r.h},resident,false,line);
    if (g_app.world->opt.play_mode==PLAY_MODE_LEISURE) {
        uint8_t values[DOLL_TEMPORAL_COUNT];
        if (qlcg_doll_temporal_unpack(qlcg_doll_resident_personality(resident).temporal,values)) {
            snprintf(text,sizeof(text),"TEMPORAL  T%d E%d M%d P%d",values[0],values[1],values[2],values[3]);
            size_t used=strlen(text);
            snprintf(text+used,sizeof(text)-used,"  O%d R%d A%d L%d",values[4],values[5],values[6],values[7]);
            if (ui_text_width_px(ui,UI_FACE_BODY,font,false,text)>text_w) {
                text[used]=0;
                ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,ink);y+=line;
                snprintf(text,sizeof(text),"O%d R%d A%d L%d",values[4],values[5],values[6],values[7]);
            }
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,ink);y+=line;
        }
    }
    snprintf(text,sizeof(text),tr("doll.age"),resident->age_days/QLCG_DOLL_YEAR_DAYS,floor(resident->age_days));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,ink);y+=line;
    if (resident->clan.serial) {
        char uid[34];
        snprintf(uid,sizeof(uid),"%08X%08X-%016llX",(unsigned)resident->clan.plane_x,
            (unsigned)resident->clan.plane_z,(unsigned long long)resident->clan.serial);
        snprintf(text,sizeof(text),tr("doll.clan"),resident->clan.name[0]?resident->clan.name:tr("doll.unnamed"));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,ink);y+=line;
        snprintf(text,sizeof(text),tr("doll.clanUid"),uid);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    } else {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,tr("doll.noClan"),muted);y+=line;
    }
    snprintf(text,sizeof(text),tr("doll.canGestate"),tr(resident->can_gestate?"doll.yes":"doll.no"));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    snprintf(text,sizeof(text),tr("doll.canImpregnate"),tr(resident->can_impregnate?"doll.yes":"doll.no"));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    const QlcgDollLifeResident *partner=NULL;
    if (camp && resident->partner_id) for (int i=0;i<QLCG_LIFE_RESIDENTS;i++)
        if ((camp->active_slots&(1u<<i)) && camp->residents[i].id==resident->partner_id) {partner=camp->residents+i;break;}
    if (partner) {
        char name[QLCG_DOLL_FULL_NAME_BYTES];
        qlcg_doll_display_name(partner,name,sizeof(name));
        snprintf(text,sizeof(text),tr("doll.partnerName"),
            name[0]?name:qlcg_i18n_content_text(qlcg_doll_role_name(partner->role)),need_percent(resident->closeness));
    } else snprintf(text,sizeof(text),"%s",tr("doll.noPartner"));
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    if (!faction && !resident->placed) {ui_scroll_end(ui,DOLL_INFO_SCROLL,y-info_start);return;}
    double px=resident->placed?resident->wx:(double)faction->wx+resident->x;
    double pz=resident->placed?resident->wz:(double)faction->wz+resident->z;
    if(qlcg_world_flat(g_app.world)) {
        double stride=g_app.world->circumference+(double)g_app.world->circumference/g_app.world->columns;
        px+=((double)(resident->placed?resident->plane_x:ref->plane_x)-g_app.world->opt.plane_x)*stride;
        pz+=((double)(resident->placed?resident->plane_z:ref->plane_z)-g_app.world->opt.plane_z)*stride;
    } else {
        double player_x=(double)g_app.region->center_x+g_app.terrain.x;
        px=player_x+remainder(px-player_x,g_app.world->circumference);
    }
    float py;
    if(watching) {
        px=(double)g_app.region->center_x+watch_position[0];py=watch_position[1];
        pz=(double)g_app.region->center_z+watch_position[2];
    } else py=qlcg_region_height_at(g_app.region,(float)(px-g_app.region->center_x),(float)(pz-g_app.region->center_z));
    if(isfinite(py)) snprintf(text,sizeof(text),tr("doll.position"),px,(double)py,pz);
    else snprintf(text,sizeof(text),tr("doll.positionGround"),px,pz);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);y+=line;
    if(resident->resume_task!=resident->task) {
        snprintf(text,sizeof(text),tr("doll.resume"),task_name(resident->resume_task));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,false,x,y,text_w,0,text,muted);
    }
    y+=line;
    ui_scroll_end(ui,DOLL_INFO_SCROLL,y-info_start);
}

void game_doll_panel_draw(UiContext *ui) {
    if (!selected()) {
        game_doll_panel_close();
        if (can_inspect() && !g_app.settings.touch_controls && aim_has_resident()) {
            const QlBind *bind=&g_app.settings.binds[ACT_INTERACT];
            char key[64], hint[128];
            qlcg_bind_key_label(bind->key,bind->mods,key,sizeof(key));
            snprintf(hint,sizeof(hint),"[%s] %s",key,tr("doll.inspect"));
            float z=ui->met.size,px=13*ui->met.scale;
            float w=ui_text_width_px(ui,UI_FACE_BODY,px,true,hint)+20*z,h=px*1.45f+6*z;
            float cx=g_app.terrain.external_camera?g_app.terrain.camera_reticle[0]*ui->win_w:ui->win_w*.5f;
            float cy=g_app.terrain.external_camera?g_app.terrain.camera_reticle[1]*ui->win_h:ui->win_h*.5f;
            float x=qlcg_clampf(cx-w*.5f,ui->safe_edges[0],ui->win_w-ui->safe_edges[2]-w);
            float y=qlcg_clampf(cy+12*z,ui->safe_edges[1],ui->win_h-ui->safe_edges[3]-h);
            ui_draw_rect(ui,x,y,w,h,with_alpha(ui->pal.bg_card,.96f));
            ui_draw_border(ui,x,y,w,h,1,ui->pal.border_soft);
            ui_draw_text_px_center(ui,UI_FACE_BODY,px,true,x+w*.5f,y+3*z,hint,ui->pal.text_main);
        }
        return;
    }
    if (!can_inspect()) { game_doll_panel_close(); return; }
    const TerritoryFaction *faction=NULL;
    const QlcgDollLifeCamp *camp=NULL;
    MacroWorld *owner=NULL;
    const TerrainDollRef *ref=&g_app.doll_panel.resident;
    const QlcgDollLifeResident *resident=find_resident(ref,&faction,&camp,&owner);
    if (!resident && !(page==DOLL_FAMILY && family_view.focus.id)) {game_doll_panel_close();return;}
    const QlcgDollType *type=qlcg_doll_resident_type(owner,faction,resident);
    int occupation=type?type->role:-1;
    const char *role_key=qlcg_doll_job_key(occupation);
    if (!role_key) role_key=qlcg_caravan_role_key(occupation);
    const char *role=type?qlcg_i18n_content_text(qlcg_doll_profession_name(type)):tr("doll.resident");
    if (role_key && type && !type->profession_group && !strcmp(type->name,qlcg_doll_role_name(occupation)))
        role=tr(role_key);
    char identity[QLCG_DOLL_FULL_NAME_BYTES+96],name[QLCG_DOLL_FULL_NAME_BYTES];
    snprintf(name,sizeof(name),"%s",resident?resident->name:"");
    if (name[0]) snprintf(identity,sizeof(identity),"%s · %s",name,role);
    else snprintf(identity,sizeof(identity),"%s · %s",role,tr("doll.unnamed"));
    bool leisure=g_app.world->opt.play_mode==PLAY_MODE_LEISURE;
    if (!leisure && page==DOLL_SWITCH_CONFIRM) {
        game_doll_panel_back();
        ui_pointer_consume(ui);
    }
    if (page==DOLL_MENU) {
        interaction_menu(ui,identity,*ref,leisure,owner,faction,resident);
        if (page==DOLL_STATUS || page==DOLL_GIFTS) {
            const QlcgDollLifeResident *current=app_doll_lookup(*ref,NULL,NULL);
            if (current) load_name_drafts(current);
        }
        return;
    }
    UiRect r=panel_rect(ui);
    float z=ui->met.size,gap=fminf(10*z,r.h*.035f),btn=fminf(38*z,r.h*.23f);
    float px=fminf(14*ui->met.scale,btn*.48f);
    float x=r.x+gap,y=r.y+gap,w=r.w-2*gap,close_w=fminf(76*z,w*.28f);
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,76));
    ui_panel(ui,r.x,r.y,r.w,r.h,8*z,with_alpha(ui->pal.bg_card,.99f),ui->pal.border_soft,ui_rgba(0,0,0,60));
    ui_draw_rect(ui,r.x,r.y,3*z,r.h,ui_rgb_hex(faction?faction->main_color:g_app.settings.profile.main_color,255));
    bool confirm=page==DOLL_SWITCH_CONFIRM;
    const char *title=tr(confirm?"doll.possess":page==DOLL_STATUS?"doll.viewStatus":
                         page==DOLL_FAMILY?"doll.family":"doll.give");
    bool has_family=page==DOLL_STATUS && qlcg_doll_family_visible(owner,resident);
    float title_w=w-(confirm?0:close_w+gap)-(has_family?close_w+gap:0);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px*1.18f,true,x,y,title_w,0,title,ui->pal.text_main);
    if (!confirm && ui_button(ui,x+w-close_w,y,close_w,btn,tr("doll.back"),false,false)) {
        game_doll_panel_back();ui_pointer_consume(ui);return;
    }
    if (has_family && ui_button(ui,x+w-2*close_w-gap,y,close_w,btn,tr("doll.family"),false,false)) {
        family_view.origin=qlcg_doll_family_ref(owner,resident);
        focus_family(ui,family_view.origin);
        clear_name_focus();page=DOLL_FAMILY;ui_pointer_consume(ui);return;
    }
    y+=btn+gap;
    if (page==DOLL_FAMILY) {
        draw_family(ui,(UiRect){x,y,w,r.y+r.h-gap-y},resident);
        return;
    }
    if (confirm) {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,x,y,w,0,identity,tk_of(ui,QL_PRIMARY_TEXT));
        y+=px*1.5f+gap;
        float footer=r.y+r.h-gap-btn,half=(w-gap)*.5f;
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,true,x,y,w,0,tr("doll.switchPrompt"),ui->pal.text_main);
        if (ui_button(ui,x,footer,half,btn,tr("doll.no"),false,false)) {
            game_doll_panel_back();
            ui_pointer_consume(ui);
        } else if (ui_button(ui,x+half+gap,footer,half,btn,tr("settings.confirm.yes"),true,false)) {
            if (app_doll_possess(*ref)) game_doll_panel_close();
            else {
                game_doll_panel_back();
                app_push_toast_k(UI_TOAST_WARNING,NULL,tr("doll.unavailable"));
            }
            ui_pointer_consume(ui);
        }
        return;
    }
    y+=name_row(ui,*ref,owner,faction,identity,x,y,w,btn,gap,close_w,px)+gap;
    if (page==DOLL_GIFTS) {
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,x,y,w,0,tr("doll.chooseGift"),ui->pal.text_sub);
        y+=px*1.5f+gap;
    }
    UiRect body={x,y,w,r.y+r.h-gap-y};
    if (body.h<=0) return;
    if (page==DOLL_GIFTS) gift_list(ui,body,*ref,&resident->inventory);
    else status_details(ui,body,ref,faction,camp,resident);
}
