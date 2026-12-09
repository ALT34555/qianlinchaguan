#include "app/app_state.h"
#include "hud_layout.h"
#include "ui/ui_scroll.h"
#include "ui/ui_inventory_art.h"
#include "ui/ui_sprite.h"
#include "app/app_doll_control.h"

static const char *const category_keys[INV_CATEGORY_COUNT] = {
    "inv.category.packs", "inv.category.clothing", "inv.category.accessories", "inv.category.tools", "inv.category.materials"
};

static bool inventory_available(void) {
    return g_app.world && app_doll_controlled(NULL) && !g_app.esc_paused && !g_app.chat_open &&
           !g_app.settings_in_drawer && !g_app.touch_layout_edit;
}

static bool pointer_in(UiContext *ui, UiRect r) {
    return ui_pointer_in_rect(ui, r.x, r.y, r.w, r.h);
}

static bool point_in(float x, float y, UiRect r) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

UiRect game_inventory_quick_bounds(UiContext *ui) {
    const InventoryUi *state = &g_app.inventory_ui;
    UiRect r = game_left_hud_bounds(ui, state->quick && state->catalog ? 2 : 1);
    r.h = fmaxf(0, ui->win_h - ui->safe_edges[3] - r.y);
    return r;
}

bool game_inventory_modal(void) {
    return g_app.inventory_ui.open && !g_app.inventory_ui.quick;
}

bool game_inventory_over_ui(UiContext *ui) {
    const InventoryUi *state = &g_app.inventory_ui;
    if (!state->open) return false;
    if (!state->quick) return true;
    if (g_app.esc_paused || g_app.settings_in_drawer) return false;
    if (g_app.view_mode==VIEW_MODE_2D && ui->select_id==9101) return false;
    UiRect r = game_inventory_quick_bounds(ui);
    r.w *= ui_ease_out(state->slide);
    return pointer_in(ui, r);
}

static void inventory_toggle(bool quick) {
    if (!g_app.inventory_ui.open && !inventory_available()) return;
    bool open = !g_app.inventory_ui.open;
    bool return_to_menu = !open && g_app.inventory_ui.from_menu;
    bool modal = open ? !quick : !g_app.inventory_ui.quick;
    if (!open && g_app.inventory_ui.pointer_owned) {
        g_app.ui.mouse_down = false;
        ui_pointer_consume(&g_app.ui);
    }
    g_app.inventory_ui = (InventoryUi){.open = open, .quick = open && quick, .pack_page = open && quick};
    if (open && modal) {
        g_app.atlas.dragging = false;
        g_app.river_craft.drawing = false;
    }
    if (return_to_menu && inventory_available()) g_app.esc_paused = true;
    if (modal) app_key_track_clear();
}

void game_inventory_toggle(void) {
    inventory_toggle(false);
}

void game_inventory_quick_toggle(void) {
    inventory_toggle(true);
}

void game_inventory_rotate(void) {
    InventoryUi *state=&g_app.inventory_ui;
    if (!state->open || !g_app.world) return;
    if (state->catalog_item) {
        state->turn=!state->turn;
        return;
    }
    if (!state->selected || state->discard_confirm) return;
    Inventory *inv=&g_app.world->inventory;
    InventoryPosition source=state->source;
    if (!inventory_at(inv,&source)) return;
    state->turn=!state->turn;
    if (state->turn && !state->dragging && source.slot<0 && inventory_move_turned(inv,source,source,true))
        state->turn=false;
    state->error=0;
}

bool game_inventory_pointer_down(UiContext *ui) {
    InventoryUi *state = &g_app.inventory_ui;
    if (!game_inventory_over_ui(ui)) return false;
    if (state->quick) ui->select_id = 0;
    state->pointer_owned = true;
    UiRect menu = {state->menu_x, state->menu_y, state->menu_w, state->menu_h};
    if (!state->press_pending &&
        !(state->menu_open && point_in((float)ui->mouse_x, (float)ui->mouse_y, menu))) {
        state->press_pending = true;
        state->start_x = ui->mouse_x;
        state->start_y = ui->mouse_y;
    }
    return true;
}

void game_inventory_pointer_cancel(void) {
    g_app.inventory_ui.pointer_owned = false;
    g_app.inventory_ui.press_pending = false;
    g_app.inventory_ui.dragging = false;
    g_app.inventory_ui.catalog_item = INV_ITEM_NONE;
    g_app.inventory_ui.regrab = false;
    g_app.inventory_ui.turn = false;
}

static bool press_moved(const UiContext *ui, const InventoryUi *state) {
    return abs(ui->mouse_x - state->start_x) + abs(ui->mouse_y - state->start_y)
           > 5 * ui->met.size;
}
static bool source_is(const InventoryUi *state, InventoryPosition anchor) {
    return state->selected && state->source.slot==anchor.slot &&
           (anchor.slot>=0 || (state->source.x==anchor.x && state->source.y==anchor.y));
}

#define KIT_TEXT   ui->pal.text_main
#define KIT_MUTED  ui->pal.text_sub
#define KIT_ACCENT tk_of(ui,QL_PRIMARY_TEXT)
#define KIT_LINE   tk_of(ui,QL_LINE)

static void caption(UiContext *ui, UiRect r, float px, bool bold, const char *s, uint32_t color) {
    if(r.w>1 && px>=6) ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,bold,r.x,r.y,r.w,0,s,color);
}

static float fit_label_px(UiContext *ui,const char *text,float px,bool bold,float width) {
    float measured=ui_text_width_px(ui,UI_FACE_BODY,px,bold,text);
    if(measured>width && measured>0) px*=width/measured;
    return fmaxf(6,px);
}

void game_inventory_section(UiContext *ui, float x, float y, float width, float u, const char *name) {
    float available=width-14*u;
    float px=fit_label_px(ui,name,16*u,false,available);
    ui_draw_rect(ui,x,y+3*u,3*u,15*u,tk_of(ui,QL_ACCENT_UI));
    caption(ui,(UiRect){x+11*u,y+(16*u-px)*.55f,available,20*u},px,false,name,KIT_TEXT);
}
static void section(UiContext *ui, float x,float y,float width,float u,const char *name) {
    game_inventory_section(ui,x,y,width,u,name);
}

bool game_inventory_action_btn(UiContext *ui, float x, float y, float w, float h,
                               const char *name, float px, bool active, bool danger) {
    bool hover=ui_hit(ui,x,y,w,h);
    uint32_t edge=danger ? tk_of(ui,QL_HIGHLIGHT_UI) : tk_of(ui,QL_PRIMARY_TEXT);
    uint32_t fill=active?tk_of(ui,QL_PRIMARY_UI):tk_of(ui,QL_SURFACE);
    if(hover) fill=danger?tk_of(ui,QL_HIGHLIGHT_SOFT):tk_of(ui,QL_SURFACE_HI);
    ui_draw_rect(ui,x,y,w,h,fill);
    ui_draw_border(ui,x,y,w,h,1,active||hover?edge:KIT_LINE);
    float width=w-6;
    px=fit_label_px(ui,name,px,active,width);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,active,x+3,y+(h-px*1.35f)*.5f,
                          width,1,name,active && !hover ? tk_of(ui,QL_ON_PRIMARY) : KIT_TEXT);
    return hover && ui->mouse_clicked;
}
static bool action(UiContext *ui,UiRect r,const char *name,float px,bool active,bool danger) {
    return game_inventory_action_btn(ui,r.x,r.y,r.w,r.h,name,px,active,danger);
}

static bool rotate_button(UiContext *ui,UiRect r,float u,bool rotated) {
    bool hover=ui_hit(ui,r.x,r.y,r.w,r.h);
    uint32_t ink=rotated || hover ? KIT_ACCENT : KIT_TEXT;
    ui_draw_rect(ui,r.x,r.y,r.w,r.h,tk_of(ui,hover ? QL_SURFACE_HI : QL_SURFACE));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,rotated || hover ? KIT_ACCENT : KIT_LINE);
    float cx=r.x+r.w*.5f,cy=r.y+r.h*.5f;
    static const float path[][2]={{5,5},{1,7},{-3,6},{-6,3},{-7,-1},{-5,-5},{-1,-7},{3,-6},{6,-3},{7,0}};
    for (unsigned i=1;i<sizeof(path)/sizeof(*path);++i)
        ui_draw_line(ui,cx+u*path[i-1][0],cy+u*path[i-1][1],cx+u*path[i][0],cy+u*path[i][1],2*u,ink);
    ui_draw_line(ui,cx+7*u,cy,cx+2*u,cy-2*u,2*u,ink);
    ui_draw_line(ui,cx+7*u,cy,cx+9*u,cy-5*u,2*u,ink);
    return hover && ui->mouse_clicked;
}

void game_inventory_fabric(UiContext *ui,float x,float y,float rw,float rh,float u) {
    const SpriteDef *sp = ui_sprite_by_name("inventory-fabric");
    if (!sp) return;
    ui_use_sprite_tex(ui,sp->tex);
    float u0 = (float)(sp->layer_x[3] + sp->cx0) / sp->tex_w;
    float v0 = (float)(sp->layer_y[3] + sp->cy0) / sp->tex_h;
    float du = (float)(sp->cx1 - sp->cx0) / sp->tex_w;
    float dv = (float)(sp->cy1 - sp->cy0) / sp->tex_h;
    float tile=135*u;
    for(float py=y; py<y+rh; py+=tile) for(float px=x; px<x+rw; px+=tile) {
        float w=fminf(tile,x+rw-px), h=fminf(tile,y+rh-py);
        ui_draw_sprite_rect(ui,px,py,w,h,u0,v0,u0+du*w/tile,v0+dv*h/tile,ui_rgba(255,255,255,190));
    }
}
static void fabric(UiContext *ui,UiRect r,float u) { game_inventory_fabric(ui,r.x,r.y,r.w,r.h,u); }

void game_inventory_art_rot(UiContext *ui,InventoryItem item,float rx,float ry,float rw,float rh,bool ghost,bool rotated) {
    const InventoryItemInfo *info=inventory_item_info(item);
    if (!info || rw<3 || rh<3) return;
    InventoryItem base=info->model.base;
    const InventoryItemInfo *art=inventory_item_info(base);
    if (!art) return;
    float w=rotated ? rh : rw, h=rotated ? rw : rh;
    bool wide=!ghost && art->width>1 && w>1.55f*h;
    GLuint texture=ui_inventory_art_texture(ui,item,ghost ? UI_INV_ART_GHOST :
                                           wide ? UI_INV_ART_LANDSCAPE : UI_INV_ART_NORMAL);
    if (wide && !texture) {
        wide=false;
        texture=ui_inventory_art_texture(ui,item,UI_INV_ART_NORMAL);
    } else if (ghost && !texture) {
        texture=ui_inventory_art_texture(ui,item,UI_INV_ART_NORMAL);
    }

    float size=fminf(rw,rh),cx=rx+rw*.5f,cy=ry+rh*.5f;
    if (!texture) {
        const char *name=tr(info->name_key);
        float px=fit_label_px(ui,name,size*.42f,false,size);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,cx-size*.5f,cy-px*.675f,
                              size,1,name,ghost ? KIT_MUTED : KIT_TEXT);
        return;
    }

    float iw=wide ? fminf(w,h*art->width) : size;
    float ih=wide ? iw/art->width : size;
    bool baked=(base>=INV_ITEM_MACHETE && base<=INV_ITEM_PRODUCE) || base==INV_ITEM_TORCH;
    uint32_t tint=ghost && !baked ? with_alpha(tk_of(ui,QL_ACCENT_TEXT),.46f) : 0xFFFFFFFFu;
    ui_use_sprite_tex(ui,texture);
    if (rotated)
        ui_draw_sprite_rect_rot(ui,cx,cy,iw,ih,QLCG_PI*.5f,0,0,1,1,tint);
    else
        ui_draw_sprite_rect(ui,cx-iw*.5f,cy-ih*.5f,iw,ih,0,0,1,1,tint);
}
static void inventory_art(UiContext *ui,InventoryItem item,UiRect r,bool ghost,bool rotated) {
    game_inventory_art_rot(ui,item,r.x,r.y,r.w,r.h,ghost,rotated);
}

void game_inventory_art(UiContext *ui,InventoryItem item,UiRect r,bool ghost) {
    inventory_art(ui,item,r,ghost,false);
}

typedef struct {
    InventoryPosition hit,origin;
    bool valid, pack_drop, has_selected_rect, grid_preview;
    UiRect selected_rect;
} InventoryTargets;

static void register_target(UiContext *ui,const InventoryUi *state,InventoryTargets *targets,
                            UiRect r,InventoryPosition position) {
    if(pointer_in(ui,r)) {
        targets->hit=position;
        targets->valid=true;
    }
    if(point_in((float)state->start_x,(float)state->start_y,r)) targets->origin=position;
}
static const char *const slot_sprite[INV_SLOT_COUNT] = {
    [INV_SLOT_PACK] = "slot-pack",
    [INV_SLOT_HEAD] = "slot-head",
    [INV_SLOT_BODY] = "slot-body",
    [INV_SLOT_HANDS] = "slot-hands",
    [INV_SLOT_LEGS] = "slot-legs",
    [INV_SLOT_FEET] = "slot-feet",
    [INV_SLOT_ACCESSORY_1] = "slot-accessory",
    [INV_SLOT_ACCESSORY_2] = "slot-accessory",
    [INV_SLOT_ACCESSORY_3] = "slot-accessory"
};

static void hook_mark(UiContext *ui, float cx, float cy, float s, bool locked) {
    uint32_t ink = locked ? ui->pal.text_muted : tk_of(ui,QL_ACCENT_TEXT);
    if (locked) {
        ui_draw_border(ui, cx-5*s, cy-1*s, 10*s, 8*s, s, ink);
        ui_draw_line(ui, cx-3*s, cy-s, cx-3*s, cy-4*s, s, ink);
        ui_draw_line(ui, cx-3*s, cy-4*s, cx+3*s, cy-4*s, s, ink);
        ui_draw_line(ui, cx+3*s, cy-4*s, cx+3*s, cy-s, s, ink);
    } else {
        ui_draw_line(ui, cx-5*s, cy, cx+5*s, cy, s, ink);
        ui_draw_line(ui, cx, cy-5*s, cx, cy+5*s, s, ink);
    }
}

float game_inventory_durability_bar_raw(UiContext *ui, const InventoryItemInfo *info, unsigned wear,
                                        float rx, float ry, float rw, float rh, float u) {
    unsigned limit=inventory_wear_limit(info);
    float inset=fmaxf(1,2*u),height=fmaxf(1,3*u),width=rw-2*inset;
    if (!limit || width<2 || rh<height+2*inset) return 0;
    float fraction=wear<limit ? (float)(limit-wear)/(float)limit : 0;
    float x=rx+inset,y=ry+rh-height-inset;
    ui_draw_rect(ui,x,y,width,height,tk_of(ui,fraction>0 ? QL_LINE : QL_HIGHLIGHT_SOFT));
    if (fraction>0)
        ui_draw_rect(ui,x,y,width*fraction,height,tk_of(ui,fraction>.25f ? QL_TEA_TEXT : QL_HIGHLIGHT_UI));
    return height+inset;
}

static float durability_bar(UiContext *ui, const Inventory *inv, InventoryPosition anchor,
                            const InventoryItemInfo *info, UiRect r, float u) {
    unsigned limit=inventory_wear_limit(info);
    if (!limit) return 0;
    return game_inventory_durability_bar_raw(ui,info,inventory_anchor_wear(inv,anchor),r.x,r.y,r.w,r.h,u);
}

static void slot_card(UiContext *ui, const InventoryUi *state, const Inventory *inv,
                      InventorySlot slot, UiRect r, float u, InventoryTargets *targets) {
    bool hook = slot >= INV_SLOT_TOOL_1;
    bool enabled = inventory_slot_enabled(inv,slot);
    bool hover = enabled && pointer_in(ui,r);
    bool selected = state->selected && state->source.slot == (int)slot;
    InventoryItem item = inventory_equipped(inv,slot);
    const InventoryItemInfo *info = inventory_item_info(item);
    uint32_t edge = selected || hover ? KIT_ACCENT :
        tk_of(ui,info ? QL_ACCENT_UI : enabled ? QL_LINE : QL_LINE_SOFT);
    ui_draw_rect_grad(ui,r.x,r.y,r.w,r.h,tk_of(ui,info ? QL_SURFACE_HI : QL_SURFACE),
                      tk_of(ui,QL_SURFACE_LO));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,selected ? 2*u : 1,edge);
    InventoryPosition anchor={.slot=slot};
    float bar=durability_bar(ui,inv,anchor,info,r,u);
    float footer=info && r.h-bar>=41*u ? 18*u : 0;
    float inset=fminf(7*u,fminf(r.w,r.h)*.09f);
    UiRect picture={r.x+inset,r.y+inset,r.w-2*inset,r.h-bar-footer-2*inset};
    if (info) {
        game_inventory_art(ui,item,picture,false);
    } else if (slot_sprite[slot]) {
        const SpriteDef *sp=ui_sprite_by_name(slot_sprite[slot]);
        if (sp && picture.w>=3 && picture.h>=3) {
            float icon=fminf(picture.w,picture.h);
            float ix=picture.x+(picture.w-icon)*.5f, iy=picture.y+(picture.h-icon)*.5f;
            float save_a=ui->global_alpha;
            ui->global_alpha=save_a*.46f;
            ui_sprite_icon4(ui,sp,ix,iy,icon,tk_of(ui,QL_SURFACE),
                            tk_of(ui,QL_ACCENT_TEXT),tk_of(ui,QL_PRIMARY_UI));
            ui->global_alpha=save_a;
        }
    } else if (hook) {
        hook_mark(ui,r.x+r.w*.5f,r.y+r.h*.5f,u,!enabled);
    } else {
        float cx = r.x+r.w*.5f, cy = r.y+r.h*.5f, s = fminf(r.w,r.h)*.12f;
        ui_draw_line(ui,cx-s,cy-s,cx+s,cy+s,u,tk_of(ui,QL_LINE));
        ui_draw_line(ui,cx-s,cy+s,cx+s,cy-s,u,tk_of(ui,QL_LINE));
    }
    if (footer) {
        ui_draw_rect_grad(ui,r.x+1,r.y+r.h-bar-footer-1,r.w-2,footer,with_alpha(tk_of(ui,QL_BG_DEEP),.70f),tk_of(ui,QL_BG_DEEP));
        caption(ui,(UiRect){r.x+4*u,r.y+r.h-bar-footer-2*u,r.w-8*u,footer},11*u,false,tr(info->name_key),KIT_TEXT);
    }
    if (hook && enabled && !info)
        ui_draw_rect(ui,r.x+1,r.y+1,10*u,2*u,tk_of(ui,QL_ACCENT_UI));
    if (info && info->food && inventory_anchor_auto_eat(inv,anchor))
        ui_draw_rect(ui,r.x+2*u,r.y+2*u,5*u,5*u,KIT_ACCENT);
    if (selected) { targets->selected_rect=r; targets->has_selected_rect=true; }
    if (enabled || info) register_target(ui,state,targets,r,anchor);
}

static void equipment_draw(UiContext *ui, const InventoryUi *state,const Inventory *inv,
                           UiRect a,float u,InventoryTargets *targets) {
    const InventorySlot armor[] = {INV_SLOT_HEAD,INV_SLOT_BODY,INV_SLOT_LEGS};
    const char *names[] = {tr("inv.heading.head"),tr("inv.heading.body"),tr("inv.heading.legs")};
    const InventorySlot rail[3][3] = {
        {INV_SLOT_ACCESSORY_1,INV_SLOT_ACCESSORY_2,INV_SLOT_ACCESSORY_3},
        {INV_SLOT_BODY_HOOK_1,INV_SLOT_BODY_HOOK_2,INV_SLOT_BODY_HOOK_3},
        {INV_SLOT_TOOL_1,INV_SLOT_LEG_HOOK_2,INV_SLOT_LEG_HOOK_3}
    };
    float gap = 5*u, gutter = 13*u, title = 23*u;
    float hand_w = a.w*.224f, hand_x = a.x+a.w-hand_w;
    float left_w = a.w-hand_w-gutter;
    float armor_w = (left_w-gutter)*.345f, rail_x = a.x+armor_w+gutter;
    float rail_w = left_w-armor_w-gutter, rail_card = (rail_w-2*gap)/3;
    float row = (a.h-2*gap)/3;
    ui_draw_rect(ui,hand_x-gutter*.53f,a.y,1,a.h,tk_of(ui,QL_LINE_SOFT));
    for (int i=0; i<3; ++i) {
        float y = a.y+i*(row+gap);
        section(ui,a.x,y,armor_w,u,names[i]);
        slot_card(ui,state,inv,armor[i],(UiRect){a.x,y+title,armor_w,row-title},u,targets);
        const char *group = i ? (i==1 ? tr("inv.heading.body_hooks") : tr("inv.heading.leg_hooks")) : tr("inv.heading.accessories");
        int active = 0;
        for (int j=0; j<3; ++j) active += inventory_slot_enabled(inv,rail[i][j]);
        char count[16];
        snprintf(count,sizeof(count),"%d / 3",active);
        section(ui,rail_x,y,rail_w-(i ? 32*u : 0),u,group);
        if (i) ui_draw_text_px_right(ui,UI_FACE_MONO,10*u,false,rail_x+rail_w,y+5*u,count,KIT_MUTED);
        float rail_h = fminf(row-title, rail_card*1.2f);
        for (int j=0; j<3; ++j) {
            UiRect box = {rail_x+j*(rail_card+gap),y+title,rail_card,rail_h};
            slot_card(ui,state,inv,rail[i][j],box,u,targets);
        }
    }
    float main_h=(a.h-2*title-gutter)*.59f, off_y=a.y+title+main_h+gutter;
    section(ui,hand_x,a.y,hand_w,u,tr("inv.heading.main_hand"));
    slot_card(ui,state,inv,INV_SLOT_MAIN_HAND,(UiRect){hand_x,a.y+title,hand_w,main_h},u,targets);
    section(ui,hand_x,off_y,hand_w,u,tr("inv.heading.off_hand"));
    slot_card(ui,state,inv,INV_SLOT_OFF_HAND,
              (UiRect){hand_x,off_y+title,hand_w,a.y+a.h-off_y-title},u,targets);
}

static int grid_usage(const Inventory *inv,int grid,int cols,int rows) {
    int used=0;
    for (int y=0; y<rows; ++y) for (int x=0; x<cols; ++x) {
        const InventoryItemInfo *info=inventory_item_info(inventory_grid_item(inv,grid,x,y));
        if (info) used+=info->width*info->height;
    }
    return used;
}

static void set_compartment(InventoryUi *state, bool pack) {
    if (state->show_pack!=pack) {
        state->show_pack=pack;
        state->grid_page=0;
        state->magnified=false;
        state->error=0;
    }
}

static void pack_summary(UiContext *ui, InventoryUi *state, const Inventory *inv,
                         UiRect a,float u,bool narrow,InventoryTargets *targets) {
    float gap=8*u, title=24*u;
    float tile_w = (a.w-3*gap)*.163f;
    const InventorySlot slots[] = {INV_SLOT_HANDS,INV_SLOT_FEET,INV_SLOT_PACK};
    const char *names[] = {tr("inv.heading.hands"),tr("inv.heading.feet"),tr("inv.category.packs")};
    for (int i=0; i<3; ++i) {
        float x=a.x+i*(tile_w+gap);
        section(ui,x,a.y,tile_w,u,names[i]);
        slot_card(ui,state,inv,slots[i],(UiRect){x,a.y+title,tile_w,a.h-title},u,targets);
    }
    float x=a.x+3*(tile_w+gap);
    UiRect r={x,a.y+title,a.x+a.w-x,a.h-title};
    section(ui,x,a.y,r.w,u,tr("inv.heading.pack"));
    InventoryItem item=inventory_equipped(inv,INV_SLOT_PACK);
    const InventoryItemInfo *info=inventory_item_info(item);
    int cols,rows;
    inventory_grid_dimensions(inv,INV_GRID_PACK,&cols,&rows);
    uint32_t edge=tk_of(ui,QL_LINE);
    ui_draw_rect_grad(ui,r.x,r.y,r.w,r.h,tk_of(ui,QL_SURFACE),tk_of(ui,QL_SURFACE_LO));
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,edge);
    float cell=fmaxf(16*u,r.h/3);
    for (float cx=r.x+cell; cx<r.x+r.w-1; cx+=cell)
        ui_draw_rect(ui,cx,r.y+1,1,r.h-2,tk_of(ui,QL_LINE_FAINT));
    for (float cy=r.y+cell; cy<r.y+r.h-1; cy+=cell)
        ui_draw_rect(ui,r.x+1,cy,r.w-2,1,tk_of(ui,QL_LINE_FAINT));
    char status[72];
    if (info) {
        int used=grid_usage(inv,INV_GRID_PACK,cols,rows);
        snprintf(status,sizeof(status),"%d × %d   ·   %d / %d",cols,rows,used,cols*rows);
    } else {
        snprintf(status,sizeof(status),"%s",tr("inv.pack.unlock"));
    }
    bool hovering=info && ui_hit(ui,r.x,r.y,r.w,r.h);
    bool moving=state->selected || (state->press_pending && press_moved(ui,state));
    InventoryPosition source=state->selected ? state->source : targets->origin;
    targets->pack_drop=hovering && moving;
    bool deposit=targets->pack_drop && state->selected && inventory_grid_destination_turned(inv,INV_GRID_PACK,source,state->turn,&targets->hit);
    if (deposit) targets->valid=true;
    float cy=r.y+r.h*.5f, label_w=r.w-8*u;
    const char *prompt=deposit ? tr("inv.pack.deposit") : info ? tr("inv.pack.open") : tr("inv.pack.empty");
    float px=fit_label_px(ui,prompt,15*u,false,label_w);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,px,false,r.x+4*u,cy-17*u,label_w,1,prompt,info ? KIT_ACCENT : KIT_MUTED);
    ui_draw_text_ellipsis(ui,info ? UI_FACE_MONO : UI_FACE_BODY,10*u,false,r.x+4*u,cy+6*u,label_w,1,status,KIT_MUTED);
    if (hovering) {
        ui_draw_border(ui,r.x,r.y,r.w,r.h,1,KIT_ACCENT);
        if (ui->mouse_clicked && !moving) {
            set_compartment(state,true);
            if (narrow) state->pack_page=true;
        }
    }
}

static void grid_stack_contents(UiContext *ui, const Inventory *inv, InventoryPosition anchor,
                                InventoryItem item, const InventoryItemInfo *info, UiRect r,
                                float cell, float u, bool rotated) {
    const char *name=tr(info->name_key);
    bool named=cell>=48*u && r.w>=ui_text_width_px(ui,UI_FACE_BODY,10*u,false,name)+4*u;
    float tag=named ? 14*u : 0;
    unsigned wear=inv ? inventory_anchor_wear(inv,anchor) : 0;
    float bar=game_inventory_durability_bar_raw(ui,info,wear,r.x,r.y,r.w,r.h,u);
    inventory_art(ui,item,(UiRect){r.x+1,r.y+1,r.w-2,r.h-2-tag-bar},false,rotated);
    if (inv && info->food && inventory_anchor_auto_eat(inv,anchor))
        ui_draw_rect(ui,r.x+2*u,r.y+2*u,fmaxf(3,5*u),fmaxf(3,5*u),KIT_ACCENT);
    unsigned quantity=inv ? inventory_quantity(inv,anchor) : 1;
    if (quantity>1 && cell>=12*u) {
        char count[8];
        snprintf(count,sizeof(count),"%u",quantity);
        float px=fminf(11*u,cell*.51f);
        float label=ui_text_width_px(ui,UI_FACE_MONO,px,true,count)+3*u;
        ui_draw_rect(ui,r.x+r.w-label,r.y,label,px*1.35f,tk_of(ui,QL_SURFACE_LO));
        ui_draw_text_px_right(ui,UI_FACE_MONO,px,true,r.x+r.w-u,r.y,count,KIT_TEXT);
    }
    if (named) ui_draw_text_px_right(ui,UI_FACE_BODY,10*u,false,r.x+r.w-4*u,r.y+r.h-tag-bar,name,KIT_TEXT);
}

static void grid_draw(UiContext *ui, InventoryUi *state, const Inventory *inv, UiRect a,
                      float u, InventoryTargets *targets) {
    bool packed = inventory_equipped(inv,INV_SLOT_PACK)!=INV_ITEM_NONE;
    if (!packed) set_compartment(state,false);
    int grid = state->show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
    int cols, rows;
    inventory_grid_dimensions(inv,grid,&cols,&rows);
    char dims[32];
    snprintf(dims,sizeof(dims),"%d × %d",cols,rows);
    section(ui,a.x,a.y,a.w-65*u,u,state->show_pack ? tr("inv.pack.extra") : tr("inv.pack.base"));
    ui_draw_text_px_right(ui,UI_FACE_MONO,15*u,true,a.x+a.w,a.y+1*u,dims,KIT_ACCENT);

    float tab_y=a.y+26*u, tab_h=25*u, gap=4*u;
    float tw=(a.w-gap)*.5f;
    UiRect pocket_tab={a.x,tab_y,tw,tab_h}, pack_tab={a.x+tw+gap,tab_y,tw,tab_h};
    bool pocket_press=action(ui,pocket_tab,tr("inv.pack.base"),12*u,!state->show_pack,false);
    bool pack_press=false;
    if (packed) pack_press=action(ui,pack_tab,tr("inv.heading.pack"),12*u,state->show_pack,false);
    else {
        ui_draw_rect(ui,pack_tab.x,tab_y,tw,tab_h,tk_of(ui,QL_SURFACE_LO));
        ui_draw_border(ui,pack_tab.x,tab_y,tw,tab_h,1,tk_of(ui,QL_LINE_SOFT));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,11*u,false,pack_tab.x+3*u,tab_y+4*u,tw-6*u,1,
                              tr("inv.pack.disabled"),KIT_MUTED);
    }
    bool carry=state->dragging && press_moved(ui,state);
    if (pocket_press || (carry && pointer_in(ui,pocket_tab))) set_compartment(state,false);
    if (pack_press || (packed && carry && pointer_in(ui,pack_tab))) set_compartment(state,true);
    grid=state->show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
    inventory_grid_dimensions(inv,grid,&cols,&rows);
    if (!cols || !rows) return;
    float top=tab_y+tab_h+7*u, bottom=a.y+a.h-29*u;
    float inset=6*u;
    UiRect well={a.x,top,a.w,bottom-top};
    ui_draw_rect_grad(ui,well.x,well.y,well.w,well.h,tk_of(ui,QL_BG_DEEP),tk_of(ui,QL_SURFACE_LO));
    ui_draw_border(ui,well.x,well.y,well.w,well.h,1,KIT_LINE);
    int visible_w=cols, visible_h=rows;
    if (state->magnified && state->show_pack) {
        visible_w=(int)fminf(cols,fmaxf(4,floorf((a.w-inset*2)/(40*u))));
        visible_h=(int)fminf(rows,fmaxf(4,floorf((well.h-inset*2)/(40*u))));
    }
    int pages_x=(cols+visible_w-1)/visible_w, pages_y=(rows+visible_h-1)/visible_h;
    int pages=pages_x*pages_y;
    if (state->grid_page>=pages) state->grid_page=0;
    int first_x=state->grid_page%pages_x*visible_w, first_y=state->grid_page/pages_x*visible_h;
    float cell=fminf((well.w-2*inset)/visible_w,(well.h-2*inset)/visible_h);
    if (cell<2) return;
    UiRect cells={well.x+(well.w-visible_w*cell)*.5f,well.y+(well.h-visible_h*cell)*.5f,
                  (float)fminf(visible_w,cols-first_x)*cell,(float)fminf(visible_h,rows-first_y)*cell};
    float seam=state->quick ? 0 : cell>22*u ? 2*u : 1;
    ui_clip_push(ui,cells.x,cells.y,cells.w,cells.h);
    for (int y=first_y; y<first_y+visible_h && y<rows; ++y) {
        float py=cells.y+(y-first_y)*cell;
        for (int x=first_x; x<first_x+visible_w && x<cols; ++x) {
            float px=cells.x+(x-first_x)*cell;
            ui_draw_rect_grad(ui,px,py,cell-seam,cell-seam,
                              tk_of(ui,(x+y)%2 ? QL_SURFACE : QL_SURFACE_HI),tk_of(ui,QL_SURFACE));
            ui_draw_border(ui,px,py,cell-seam,cell-seam,1,tk_of(ui,QL_LINE_SOFT));
        }
    }
    for (int y=0; y<first_y+visible_h && y<rows; ++y) {
        float py=cells.y+(y-first_y)*cell;
        for (int x=0; x<first_x+visible_w && x<cols; ++x) {
            InventoryItem item=inventory_grid_item(inv,grid,x,y);
            const InventoryItemInfo *info=inventory_item_info(item);
            if (!info) continue;
            InventoryPosition anchor={x,y,grid};
            bool rotated=inventory_anchor_rotated(inv,anchor);
            InventorySize size=inventory_footprint(info,rotated);
            if (x+size.width<=first_x || y+size.height<=first_y) continue;
            UiRect r={cells.x+(x-first_x)*cell,py,cell*size.width-seam,cell*size.height-seam};
            bool selected=source_is(state,anchor);
            if (selected && x>=first_x && y>=first_y) {
                targets->selected_rect=r;
                targets->has_selected_rect=true;
            }
            ui_draw_rect_grad(ui,r.x,r.y,r.w,r.h,tk_of(ui,QL_SURFACE_HI),tk_of(ui,QL_SURFACE_LO));
            ui_draw_border(ui,r.x,r.y,r.w,r.h,selected ? 2*u : 1,selected ? KIT_ACCENT : tk_of(ui,QL_ACCENT_UI));
            grid_stack_contents(ui,inv,anchor,item,info,r,cell,u,rotated);
        }
    }
    if (point_in((float)state->start_x,(float)state->start_y,cells))
        targets->origin=(InventoryPosition){first_x+(int)((state->start_x-cells.x)/cell),
                                            first_y+(int)((state->start_y-cells.y)/cell),grid};
    if (ui_hit(ui,cells.x,cells.y,cells.w,cells.h)) {
        int x=first_x+(int)((ui->mouse_x-cells.x)/cell), y=first_y+(int)((ui->mouse_y-cells.y)/cell);
        if (x<cols && y<rows) {
            targets->hit=(InventoryPosition){x,y,grid};
            targets->valid=true;
            InventoryPosition anchor=targets->hit;
            const InventoryItemInfo *at=inventory_item_info(inventory_at(inv,&anchor));
            InventorySize size=at ? inventory_footprint(at,inventory_anchor_rotated(inv,anchor)) : (InventorySize){1,1};
            bool catalog=state->catalog_item!=INV_ITEM_NONE;
            bool placing=catalog || (state->selected && !state->discard_confirm && (state->turn || press_moved(ui,state)));
            InventoryPosition source=state->source;
            InventoryItem moving=catalog ? state->catalog_item : placing ? inventory_at(inv,&source) : INV_ITEM_NONE;
            const InventoryItemInfo *held=inventory_item_info(moving);
            bool own=!catalog && source_is(state,anchor);
            bool merges=held && !own && held==at && held->stack_limit>1 &&
                        (catalog || !inventory_anchor_wear(inv,source)) && !inventory_anchor_wear(inv,anchor);
            bool rotated=(catalog ? false : inventory_anchor_rotated(inv,source))!=state->turn;
            bool preview=held && (!catalog || !at || merges);
            if (preview && !merges) {
                if (own) anchor=targets->hit;
                size=inventory_footprint(held,rotated);
            }
            UiRect placement={cells.x+(anchor.x-first_x)*cell,cells.y+(anchor.y-first_y)*cell,
                              size.width*cell-seam,size.height*cell-seam};
            if (preview && carry && anchor.x+size.width<=cols && anchor.y+size.height<=rows &&
                (!merges || inventory_quantity(inv,anchor)<held->stack_limit)) {
                if (!merges) {
                    ui_draw_rect_grad(ui,placement.x,placement.y,placement.w,placement.h,
                                      tk_of(ui,QL_SURFACE_HI),tk_of(ui,QL_SURFACE_LO));
                    grid_stack_contents(ui,catalog ? NULL : inv,source,moving,held,placement,cell,u,rotated);
                }
                targets->grid_preview=true;
            }
            if (!state->selected || placing)
                ui_draw_border(ui,placement.x,placement.y,placement.w,placement.h,1.5f*u,KIT_ACCENT);
        }
    }
    ui_clip_pop(ui);
    int used=grid_usage(inv,grid,cols,rows);
    char usage[40];
    snprintf(usage,sizeof(usage),"%d / %d",used,cols*rows);
    float fy=bottom+4*u;
    ui_draw_text_px(ui,UI_FACE_MONO,12*u,true,a.x,fy+1*u,usage,KIT_TEXT);
    if (state->show_pack) {
        UiRect toggle={a.x+a.w-58*u,fy,58*u,19*u};
        if (action(ui,toggle,state->magnified ? tr("inv.grid.overview") : tr("inv.grid.zoom"),10*u,false,false)) {
            state->magnified=!state->magnified;
            state->grid_page=0;
        }
        if (pages>1) {
            char index[24];
            snprintf(index,sizeof(index),"%d/%d",state->grid_page+1,pages);
            float px=toggle.x-88*u;
            if (action(ui,(UiRect){px,fy,21*u,19*u},"‹",11*u,false,false))
                state->grid_page=(state->grid_page+pages-1)%pages;
            ui_draw_text_px_center(ui,UI_FACE_MONO,10*u,false,px+42*u,fy+2*u,index,KIT_TEXT);
            if (action(ui,(UiRect){px+63*u,fy,21*u,19*u},"›",11*u,false,false))
                state->grid_page=(state->grid_page+1)%pages;
        }
    } else {
        ui_draw_text_px_right(ui,UI_FACE_BODY,11*u,false,a.x+a.w,fy,tr("inv.grid.used"),KIT_MUTED);
    }
    ui_draw_rect(ui,a.x,a.y+a.h-2*u,a.w,2*u,tk_of(ui,QL_LINE));
    if (used) ui_draw_rect(ui,a.x,a.y+a.h-2*u,a.w*(float)used/(cols*rows),2*u,tk_of(ui,QL_PRIMARY_UI));
}

/* 选中食物弹出菜单 */
static bool food_menu_draw(UiContext *ui,InventoryUi *state,Inventory *inv,UiRect bounds,
                           const InventoryTargets *targets,float u) {
    if (!state->selected || state->dragging || state->discard_confirm ||
        !targets->has_selected_rect) {
        state->menu_open=false;
        return false;
    }
    InventoryPosition src=state->source;
    const InventoryItemInfo *info=inventory_item_info(inventory_at(inv,&src));
    if (!info || !info->food) {
        state->menu_open=false;
        return false;
    }
    float pad_m=6*u, gap_m=5*u, btn_h=fmaxf(24*u,18*ui->met.scale);
    float mw=fminf(124*u,bounds.w), mh=pad_m*2+btn_h*2+gap_m;
    if (mw<30*u || bounds.h<mh) { state->menu_open=false; return false; }
    UiRect sel=targets->selected_rect;
    float mx=sel.x+sel.w+6*u;
    if (mx+mw>bounds.x+bounds.w) mx=sel.x-mw-6*u;
    mx=qlcg_clampf(mx,bounds.x,bounds.x+bounds.w-mw);
    float my=qlcg_clampf(sel.y,bounds.y,bounds.y+bounds.h-mh);
    UiRect menu={mx,my,mw,mh};
    state->menu_open=true;
    state->menu_x=mx; state->menu_y=my; state->menu_w=mw; state->menu_h=mh;
    ui_draw_rect(ui,mx+2*u,my+2*u,mw,mh,ui_rgba(0,0,0,70));
    ui_draw_rect_grad(ui,mx,my,mw,mh,tk_of(ui,QL_SURFACE_HI),tk_of(ui,QL_SURFACE));
    ui_draw_border(ui,mx,my,mw,mh,1,KIT_ACCENT);
    UiRect eat_r={mx+pad_m,my+pad_m,mw-pad_m*2,btn_h};
    if (action(ui,eat_r,tr("inv.eat"),12*u,false,false)) {
        bool ate=app_doll_eat(state->source);
        if (ate && !inventory_at(inv,&state->source)) {
            state->selected=false;
            state->menu_open=false;
        }
        ui->mouse_clicked=ui->right_clicked=false;
        state->press_pending=state->dragging=false;
        return true;
    }
    UiRect auto_r={mx+pad_m,eat_r.y+btn_h+gap_m,mw-pad_m*2,btn_h};
    bool checked=inventory_anchor_auto_eat(inv,src);
    bool hover=pointer_in(ui,auto_r);
    ui_draw_rect(ui,auto_r.x,auto_r.y,auto_r.w,auto_r.h,
                 tk_of(ui,hover?QL_SURFACE_HI:QL_SURFACE_LO));
    ui_draw_border(ui,auto_r.x,auto_r.y,auto_r.w,auto_r.h,1,hover||checked?KIT_ACCENT:KIT_LINE);
    float box_s=fminf(12*u,btn_h*.56f);
    float bx=auto_r.x+6*u, by=auto_r.y+(btn_h-box_s)*.5f;
    ui_draw_rect(ui,bx,by,box_s,box_s,tk_of(ui,checked?QL_PRIMARY_UI:QL_BG_DEEP));
    ui_draw_border(ui,bx,by,box_s,box_s,1,checked?KIT_ACCENT:KIT_LINE);
    if (checked) {
        uint32_t tick_ink=tk_of(ui,QL_ON_PRIMARY);
        ui_draw_line(ui,bx+box_s*.22f,by+box_s*.52f,bx+box_s*.45f,by+box_s*.75f,1.6f*u,tick_ink);
        ui_draw_line(ui,bx+box_s*.45f,by+box_s*.75f,bx+box_s*.80f,by+box_s*.28f,1.6f*u,tick_ink);
    }
    float tx=bx+box_s+5*u, tw=auto_r.x+auto_r.w-tx-4*u;
    float px=fit_label_px(ui,tr("inv.autoEat"),11.5f*u,checked,tw);
    caption(ui,(UiRect){tx,auto_r.y+(btn_h-px*1.3f)*.5f,tw,btn_h},px,checked,tr("inv.autoEat"),KIT_TEXT);
    if (hover && ui->mouse_clicked) {
        inventory_set_auto_eat(inv,src,!checked);
        ui->mouse_clicked=ui->right_clicked=false;
        state->press_pending=state->dragging=false;
        return true;
    }
    if (pointer_in(ui,menu) && (ui->mouse_clicked || ui->right_clicked)) {
        ui->mouse_clicked=ui->right_clicked=false;
        state->press_pending=state->dragging=false;
        return true;
    }
    return false;
}

static void inventory_click(UiContext *ui, InventoryUi *state, Inventory *inv,
                            InventoryPosition hit, bool valid, InventoryPosition origin) {
    bool pressed = state->press_pending;
    state->press_pending = false;
    if (state->catalog_item) {
        if (!ui->mouse_down || ui->right_clicked) {
            if (!ui->right_clicked && !ui_pointer_blocked(ui) && press_moved(ui,state) && valid && hit.slot<0)
                state->error=inventory_add_at(inv,state->catalog_item,hit,state->turn) ? 3 : 1;
            state->catalog_item=INV_ITEM_NONE;
            state->dragging=state->turn=false;
            ui_pointer_consume(ui);
        }
        return;
    }
    if (ui_pointer_blocked(ui) || state->discard_confirm) return;
    if (state->quick && !state->pointer_owned && !game_inventory_over_ui(ui)) return;
    if (ui->right_clicked) {
        state->selected = state->dragging = false;
        state->error = 0;
        return;
    }
    if (pressed && inventory_at(inv, &origin) && (!state->selected || source_is(state,origin))) {
        state->regrab = state->selected;
        state->source = origin;
        if (!state->regrab) state->turn = false;
        state->selected = state->dragging = true;
        state->error = 0;
    }
    if (state->dragging && !ui->mouse_down) {
        state->dragging = false;
        if (!press_moved(ui, state) && !state->regrab) return;
        state->selected = !valid || !inventory_move_turned(inv, state->source, hit, state->turn);
        state->error = state->selected ? 1 : 0;
    } else if (ui->mouse_clicked && valid && state->selected && !state->dragging) {
        if (inventory_move_turned(inv, state->source, hit, state->turn)) state->selected = false;
        state->error = state->selected ? 1 : 0;
    } else if (ui->mouse_clicked && valid && !state->selected && inventory_at(inv, &hit)) {
        state->source = hit;
        state->turn = false;
        state->selected = true;
        state->error = 0;
    }
}
static const char *item_help(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    return info && info->help_key ? tr(info->help_key) : "";
}

enum { CATALOG_SCROLL=0x1ca7 };

static void catalog_draw(UiContext *ui, InventoryUi *state, UiRect area, float u) {
    const bool side = !state->quick && area.w >= 440*u && area.h >= 234*u;
    const float gap = 9*u, nav = 125*u, button_h = 34*u;
    UiRect cards = area;
    if (side) {
        cards.x += nav + gap;
        cards.w -= nav + gap;
        ui_draw_rect_grad(ui,area.x,area.y,nav,area.h,
                          tk_of(ui,QL_SURFACE),tk_of(ui,QL_SURFACE_LO));
        ui_draw_border(ui,area.x,area.y,nav,area.h,1,KIT_LINE);
        section(ui,area.x+9*u,area.y+11*u,nav-18*u,u,tr("inv.heading.categories"));
    } else {
        cards.y += button_h + gap;
        cards.h -= button_h + gap;
    }

    for (int i=0;i<INV_CATEGORY_COUNT;i++) {
        float w=(area.w-(INV_CATEGORY_COUNT-1)*gap)/INV_CATEGORY_COUNT;
        UiRect r=side ? (UiRect){area.x+8*u,area.y+39*u+i*(button_h+5*u),nav-16*u,button_h}
                      : (UiRect){area.x+i*(w+gap),area.y,w,button_h};
        float font=fminf(13*u,r.w/4);
        if (action(ui,r,tr(category_keys[i]),font,(int)state->category==i,false)) {
            ui_scroll_reset(ui,CATALOG_SCROLL);
            state->category=(InventoryCategory)i;
            state->error=0;
            ui_pointer_consume(ui);
        }
    }

    InventoryItem items[INV_ITEM_COUNT];
    int count=0;
    for (int id=INV_ITEM_NONE+1;id<inventory_item_end();id++) {
        const InventoryItemInfo *info=inventory_item_info((InventoryItem)id);
        if(info && info->category==state->category) items[count++]=(InventoryItem)id;
    }
    if (!count || cards.h<15*u || cards.w<24*u) return;
    if (state->category==INV_CATEGORY_PACKS) {
        float summary=28*u;
        caption(ui,(UiRect){cards.x,cards.y,cards.w,summary},12*u,false,
                tr("inv.catalog.capacity"),KIT_MUTED);
        cards.y+=summary;
        cards.h-=summary;
    }

    int columns=count<2 ? count : 2;
    int rows=(count+columns-1)/columns;
    float w=(cards.w-(columns-1)*gap)/columns;
    float h=fminf(218*u,(cards.h-(rows-1)*gap)/rows);
    bool scroll=h<70*u && count>columns;
    if (scroll) h=70*u;
    if (h<10*u || w<12*u) return;
    float inset=7*u, name=fminf(14*u,(h-2*inset)*.31f);
    float line_h=16*u;
    int line_budget=(int)fmaxf(1,floorf((h*.47f-3*u)/line_h));
    int help_lines[INV_ITEM_COUNT]={0}, max_lines=0;
    if (h>=78*u) {
        for (int i=0; i<count; ++i) {
            help_lines[i]=ui_measure_text_wrapped(ui,UI_FACE_BODY,11*u,false,w-2*inset,item_help(items[i]));
            int shown=help_lines[i]>line_budget ? 1 : help_lines[i];
            if (shown>max_lines) max_lines=shown;
        }
    }
    float details=max_lines ? max_lines*line_h+3*u : 0;
    float art_h=fmaxf(0,h-name*1.55f-details-2*inset);
    bool touch_scroll=scroll && ui->pointer_touch && ui->wheel_delta && pointer_in(ui,cards);
    if (touch_scroll && state->catalog_item) {
        state->catalog_item=INV_ITEM_NONE;
        state->dragging=state->turn=false;
    }
    float start_x=(float)state->start_x, start_y=(float)state->start_y;
    bool grip=state->press_pending && !touch_scroll && !ui_pointer_blocked(ui) &&
              point_in(start_x,start_y,cards);
    float offset=scroll ? ui_scroll_begin(ui,CATALOG_SCROLL,cards.x,cards.y,cards.w,cards.h) : 0;
    for (int i=0;i<count;i++) {
        InventoryItem item=items[i];
        const InventoryItemInfo *info=inventory_item_info(item);
        UiRect r={cards.x+(i%columns)*(w+gap),cards.y+(i/columns)*(h+gap)-offset,w,h};
        if (r.y+r.h<=cards.y || r.y>=cards.y+cards.h) continue;
        bool hover=pointer_in(ui,cards) && ui_hit(ui,r.x,r.y,r.w,r.h);
        ui_draw_rect_grad(ui,r.x,r.y,r.w,r.h,
                          tk_of(ui,hover ? QL_SURFACE_HI : QL_SURFACE),tk_of(ui,QL_SURFACE_LO));
        ui_draw_border(ui,r.x,r.y,r.w,r.h,1,hover?KIT_ACCENT:KIT_LINE);
        if (hover) ui_draw_rect(ui,r.x+1,r.y+1,r.w-2,2*u,KIT_ACCENT);

        game_inventory_art(ui,item,(UiRect){r.x+inset,r.y+inset,r.w-2*inset,art_h},false);
        float text_y=r.y+inset+art_h;
        float label_w=r.w-2*inset;
        char size[20];
        snprintf(size,sizeof(size),"%u × %u",(unsigned)info->width,(unsigned)info->height);
        float tag=ui_text_width_px(ui,UI_FACE_MONO,9*u,false,size);
        if (label_w>=tag+5*u+ui_text_width_px(ui,UI_FACE_BODY,name,true,tr(info->name_key))) {
            ui_draw_text_px_right(ui,UI_FACE_MONO,9*u,false,r.x+r.w-inset,text_y+2*u,size,KIT_ACCENT);
            label_w-=tag+5*u;
        } else if (art_h>=30*u) {
            ui_draw_text_px_right(ui,UI_FACE_MONO,9*u,false,r.x+r.w-inset,r.y+2*u,size,KIT_ACCENT);
        }
        caption(ui,(UiRect){r.x+inset,text_y,label_w,20*u},name,true,tr(info->name_key),KIT_TEXT);
        float bottom=text_y+name*1.55f;
        if (help_lines[i]>line_budget) {
            caption(ui,(UiRect){r.x+inset,bottom,r.w-2*inset,details},11*u,false,item_help(item),KIT_MUTED);
        } else if (help_lines[i]>0) {
            ui_draw_text_wrapped(ui,UI_FACE_BODY,11*u,false,r.x+inset,bottom,r.w-2*inset,line_h,
                                 item_help(item),KIT_MUTED);
        }
        if (grip && point_in(start_x,start_y,r)) {
            state->catalog_item=item;
            state->dragging=true;
            state->selected=state->turn=state->discard_confirm=state->press_pending=false;
            state->error=0;
            ui_pointer_consume(ui);
        }
    }
    if (scroll) ui_scroll_end(ui,CATALOG_SCROLL,rows*(h+gap)-gap);
}

static void weight_kg(char text[32],uint64_t grams) {
    snprintf(text,32,"%.3f",(double)grams/1000);
    size_t n=strlen(text);
    while (n && text[n-1]=='0') text[--n]=0;
    if (n && text[n-1]=='.') text[n-1]=0;
}

typedef struct {
    UiRect body;
    float footer_y;
    bool close, toggle;
} InventoryPane;

static InventoryPane inventory_pane(UiContext *ui, UiRect r, float u, bool narrow, bool quick,
                                    const char *title, const char *load, uint32_t weight_ink,
                                    const char *switch_label, bool active) {
    float pad=(narrow ? 12 : 20)*u, head=58*u, foot=44*u;
    ui_draw_rect_grad(ui,r.x,r.y,r.w,r.h,with_alpha(tk_of(ui,QL_BG),quick ? 1 : .93f),
                      with_alpha(tk_of(ui,QL_BG_DEEP),quick ? 1 : .95f));
    fabric(ui,r,u);
    ui_draw_border(ui,r.x,r.y,r.w,r.h,1,KIT_LINE);
    float button_h=30*u, close_w=(narrow ? 46 : 60)*u, switch_w=(narrow ? 75 : 98)*u;
    UiRect close={r.x+r.w-pad-close_w,r.y+12*u,close_w,button_h};
    UiRect toggle={close.x-switch_w-6*u,close.y,switch_w,button_h};
    float tx=r.x+pad, title_w=(switch_label ? toggle.x : close.x)-tx-8*u;
    float font=fit_label_px(ui,title,(narrow ? 21 : 23)*u,true,title_w);
    caption(ui,(UiRect){tx,r.y+6*u,title_w,button_h},font,true,title,KIT_TEXT);
    ui_draw_text_ellipsis(ui,UI_FACE_MONO,10*u,true,tx,r.y+39*u,title_w,0,load,weight_ink);
    float footer_y=r.y+r.h-foot;
    ui_draw_rect(ui,tx,r.y+head-5*u,r.w-2*pad,1,KIT_LINE);
    ui_draw_rect(ui,tx,footer_y,r.w-2*pad,1,KIT_LINE);
    return (InventoryPane){
        .body={tx,r.y+head+6*u,r.w-2*pad,r.h-head-foot-12*u},
        .footer_y=footer_y,
        .close=action(ui,close,tr("inv.close"),13*u,false,false),
        .toggle=switch_label && action(ui,toggle,switch_label,13*u,active,false)
    };
}

static void set_catalog(UiContext *ui, InventoryUi *state, bool open) {
    state->catalog=open;
    state->press_pending=false;
    state->error=0;
    if (!state->quick || state->catalog_item) {
        state->catalog_item=INV_ITEM_NONE;
        state->selected=state->dragging=state->turn=state->discard_confirm=state->menu_open=false;
    }
    ui_pointer_consume(ui);
}

void game_inventory_panel(UiContext *ui) {
    InventoryUi *state = &g_app.inventory_ui;
    if (!inventory_available()) {
        if (state->open) game_inventory_toggle();
        return;
    }
    if (!state->open) return;
    Inventory *inv=&g_app.world->inventory;
    if ((state->press_pending || state->dragging) && press_moved(ui,state))
        ui->mouse_clicked=false;
    bool leisure=g_app.world->opt.play_mode==PLAY_MODE_LEISURE;
    if (!leisure && state->catalog) set_catalog(ui,state,false);
    float sw=ui->win_w-ui->safe_edges[0]-ui->safe_edges[2];
    float sh=ui->win_h-ui->safe_edges[1]-ui->safe_edges[3];
    if (sw<100 || sh<100) return;
    bool quick=state->quick;
    bool side_catalog=quick && state->catalog;
    bool narrow=quick || sw<sh*.93f || sw<500;
    UiRect dock=quick ? game_inventory_quick_bounds(ui) : (UiRect){0,0,sw,sh};
    float span=side_catalog ? dock.w*.5f : dock.w;
    if (span<1 || dock.h<1) return;
    sh=dock.h;
    float u=narrow ? fminf(span/400,sh/605) : fminf(span/1010,sh/650);
    u=qlcg_clampf(u,.48f,1.7f);
    float w=fminf(span-(narrow ? 14 : 32)*u,(narrow ? 550 : 1230)*u);
    float h=fminf(sh-(narrow ? 14 : 24)*u,(narrow ? 890 : 780)*u);
    float x=ui->safe_edges[0]+(sw-w)*.5f, y=ui->safe_edges[1]+(sh-h)*.5f;
    if (quick) {
        w=span;
        h=dock.h;
        x=dock.x-dock.w*(1-ui_ease_out(state->slide));
        y=dock.y;
    } else {
        ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,tk_of(ui,QL_SHADOW_LG));
    }
    uint64_t carried=inventory_weight_g(inv);
    uint32_t capacity=inventory_capacity_g(inv);
    char current[32],limit[32],load[80];
    bool unlimited=inventory_scope_applies(g_app.world->inventory_rules.unlimited_weight,true,false);
    weight_kg(current,carried);
    if (unlimited) snprintf(limit,sizeof(limit),"∞");
    else weight_kg(limit,capacity);
    snprintf(load,sizeof(load),"%s / %s kg",current,limit);
    uint32_t weight_ink=!unlimited && carried>=capacity ? KIT_ACCENT : KIT_MUTED;
    bool catalog_page=!quick && state->catalog;
    const char *catalog_label=tr("inv.catalog.title");
    const char *switch_label=leisure ? (catalog_page ? tr("inv.catalog.back") : catalog_label) : NULL;
    InventoryPane pane=inventory_pane(ui,(UiRect){x,y,w,h},u,narrow,quick,
                                     catalog_page ? catalog_label : tr("inv.title"),load,weight_ink,
                                     switch_label,state->catalog);
    if (pane.close) {
        game_inventory_toggle();
        return;
    }
    if (pane.toggle) set_catalog(ui,state,!state->catalog);
    if (side_catalog && state->catalog) {
        InventoryPane companion=inventory_pane(ui,(UiRect){x+w,y,w,h},u,true,true,
                                              catalog_label,load,weight_ink,NULL,false);
        if (companion.close) set_catalog(ui,state,false);
        else catalog_draw(ui,state,companion.body,u);
    }

    UiRect body=pane.body;
    catalog_page=!quick && state->catalog;
    bool split=!quick && (!narrow || catalog_page);
    InventoryTargets targets={.hit={-1,-1,INV_GRID_POCKET},.origin={-1,-1,INV_GRID_POCKET}};
    if (!split) {
        float tw=(body.w-5*u)*.5f;
        UiRect tabs[2]={{body.x,body.y,tw,28*u},{body.x+tw+5*u,body.y,tw,28*u}};
        for (int i=0; i<2; ++i) {
            bool active=state->pack_page==(i==1);
            UiRect tab=tabs[i];
            bool drag=state->dragging && press_moved(ui,state) && ui_hit(ui,tab.x,tab.y,tab.w,tab.h);
            if (action(ui,tab,i ? tr("inv.tab.storage") : tr("inv.tab.equipment"),12*u,active,false) || drag)
                state->pack_page=i==1;
        }
        body.y+=36*u;
        body.h-=36*u;
    }
    float gutter=(narrow ? 10 : 22)*u;
    float left_w=split ? (body.w-gutter)*.595f : body.w;
    UiRect left={body.x,body.y,left_w,body.h};
    UiRect storage=split ? (UiRect){body.x+left_w+gutter,body.y,body.w-left_w-gutter,body.h} : body;
    float grid_u=split && narrow ? fminf(u,storage.w/215) : u;
    if (catalog_page) {
        catalog_draw(ui,state,left,narrow ? fminf(u,left.w/220) : u);
    } else if (split || !state->pack_page) {
        float lower_h=fminf(body.h*.245f,157*u);
        UiRect wear={left.x,left.y,left.w,left.h-lower_h-15*u};
        equipment_draw(ui,state,inv,wear,u,&targets);
        float low_y=left.y+left.h-lower_h;
        ui_draw_rect(ui,left.x,low_y-7*u,left.w,1,KIT_LINE);
        pack_summary(ui,state,inv,(UiRect){left.x,low_y,left.w,lower_h},u,narrow,&targets);
    }
    if (split) ui_draw_rect(ui,body.x+left_w+gutter*.5f,body.y,1,body.h,KIT_LINE);
    if (split || state->pack_page) grid_draw(ui,state,inv,storage,grid_u,&targets);
    float fy=pane.footer_y;
    float menu_y=pane.body.y-6*u;
    bool menu_handled=food_menu_draw(ui,state,inv,(UiRect){x+4*u,menu_y,w-8*u,fy-menu_y-4*u},&targets,u);
    if (targets.pack_drop && !state->selected)
        targets.valid=inventory_grid_destination(inv,INV_GRID_PACK,targets.origin,&targets.hit);
    if (!menu_handled) inventory_click(ui,state,inv,targets.hit,targets.valid,targets.origin);

    float pad=pane.body.x-x;
    UiRect discard={x+w-pad-77*u,fy+7*u,77*u,27*u};
    float label_end=x+w-pad;
    if (state->selected && !state->dragging) {
        bool confirm=state->discard_confirm;
        if (action(ui,discard,confirm ? tr("inv.discard.confirm") : tr("inv.discard"),12*u,false,confirm)) {
            if (confirm) {
                state->selected=!inventory_discard(inv,state->source);
                state->error=state->selected ? 1 : 0;
            }
            state->discard_confirm=!confirm;
        }
        label_end=discard.x-8*u;
        if (confirm) {
            UiRect cancel={discard.x-58*u,discard.y,52*u,discard.h};
            if (action(ui,cancel,tr("inv.cancel"),12*u,false,false)) state->discard_confirm=false;
            label_end=cancel.x-6*u;
        } else {
            InventoryPosition source=state->source;
            if (inventory_at(inv,&source)) {
                UiRect rotate={discard.x-50*u,discard.y-3*u,44*u,discard.h+6*u};
                if (rotate_button(ui,rotate,u,inventory_anchor_rotated(inv,source)!=state->turn))
                    game_inventory_rotate();
                label_end=rotate.x-6*u;
            }
        }
    }
    if (!state->selected && !state->dragging && (split || state->pack_page)) {
        ui_draw_rect(ui,discard.x,discard.y,discard.w,discard.h,tk_of(ui,QL_SURFACE_LO));
        ui_draw_border(ui,discard.x,discard.y,discard.w,discard.h,1,tk_of(ui,QL_LINE_SOFT));
        ui_draw_text_px_center(ui,UI_FACE_BODY,12*u,false,discard.x+discard.w*.5f,discard.y+4*u,
                               tr("inv.discard"),ui->pal.text_muted);
        UiRect sort={discard.x-82*u,discard.y,76*u,discard.h};
        if (action(ui,sort,tr("inv.sort"),12*u,false,false)) {
            int grid=state->show_pack ? INV_GRID_PACK : INV_GRID_POCKET;
            state->error=inventory_sort_grid(inv,grid) ? 4 : 5;
        }
        label_end=sort.x-8*u;
    }
    const char *msg=state->catalog ? "" : tr("inv.move.hint");
    InventoryPosition focus=state->selected ? state->source : targets.hit;
    InventoryItem item=(state->selected || targets.valid) && !state->catalog_item ? inventory_at(inv,&focus) : INV_ITEM_NONE;
    const InventoryItemInfo *info=inventory_item_info(item);
    bool rotated=info && (inventory_anchor_rotated(inv,focus)!=(state->selected && state->turn));
    char detail[240];
    if (state->error==1) {
        msg=tr("inv.move.invalid");
        if (state->selected && (state->source.slot==INV_SLOT_PACK || item==INV_ITEM_SMALL_PACK ||
            item==INV_ITEM_MEDIUM_PACK || item==INV_ITEM_LARGE_PACK))
            msg=tr("inv.move.pack");
        else if (state->selected && (state->source.slot==INV_SLOT_BODY || state->source.slot==INV_SLOT_LEGS ||
                 item==INV_ITEM_LIFE_VEST || item==INV_ITEM_TOOL_BELT || item==INV_ITEM_SPEED_PANTS))
            msg=tr("inv.move.hooks");
        if (state->selected && state->source.slot==INV_SLOT_BODY_HOOK_2 && !inventory_slot_enabled(inv,INV_SLOT_BODY_HOOK_2))
            msg=tr("inv.hook.takeOnly");
    } else if (state->error==3) msg=tr("inv.storage.added");
    else if (state->error==4) msg=state->show_pack ? tr("inv.sort.pack") : tr("inv.sort.pockets");
    else if (state->error==5) msg=tr("inv.sort.failed");
    else if (info && focus.slot==INV_SLOT_BODY_HOOK_2 && !inventory_slot_enabled(inv,INV_SLOT_BODY_HOOK_2))
        msg=tr("inv.hook.takeOnly");
    else if (info) {
        InventorySize size=inventory_footprint(info,rotated);
        char stack[24]="";
        if (info->stack_limit>1)
            snprintf(stack,sizeof(stack),"   ×%u/%u",inventory_quantity(inv,focus),(unsigned)info->stack_limit);
        snprintf(detail,sizeof(detail),"%s   %d×%d   %u g%s   %s",tr(info->name_key),size.width,
                 size.height,(unsigned)info->weight_g,stack,item_help(item));
        msg=detail;
    }
    caption(ui,(UiRect){x+pad,fy+11*u,label_end-x-pad,28*u},12*u,false,msg,
            state->error==1 || state->error==2 ? tk_of(ui,QL_PRIMARY_TEXT) : KIT_MUTED);
    if (state->catalog_item) {
        item=state->catalog_item;
        info=inventory_item_info(item);
        rotated=state->turn;
    }
    if (state->dragging && press_moved(ui,state) && info && !targets.grid_preview) {
        InventorySize size=inventory_footprint(info,rotated);
        float cell=fminf(38*u,98*u/(float)(size.width>size.height ? size.width : size.height));
        UiRect ghost={ui->mouse_x+9*u,ui->mouse_y+9*u,cell*size.width,cell*size.height};
        ui_draw_rect(ui,ghost.x,ghost.y,ghost.w,ghost.h,tk_of(ui,QL_SURFACE));
        ui_draw_border(ui,ghost.x,ghost.y,ghost.w,ghost.h,1,KIT_ACCENT);
        if (!state->catalog_item) ghost.h-=durability_bar(ui,inv,focus,info,ghost,u);
        inventory_art(ui,item,ghost,false,rotated);
    }
    if (!ui->mouse_down) state->pointer_owned=false;
}
