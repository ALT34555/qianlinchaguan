#include "app_state.h"
#include "app_doll_control.h"
#include "platform/keys.h"
#include "systems/civilization/world_civ_economy.h"
#include <ctype.h>

static void reset_path(RoadCraft *c) {c->count=0;c->owner=NULL;c->paying=false;c->has_hover=false;}
void app_road_command(const char *arg) {
    MacroWorld *w=g_app.world;RoadCraft *c=&g_app.road_craft;
    if(!w || g_app.screen!=SCREEN_IN_GAME || w->opt.play_mode!=PLAY_MODE_LEISURE) return;
    while(*arg==' ') arg++;
    if(!*arg) {*c=(RoadCraft){0};return;}
    if(strncmp(arg,"craft",5) || (arg[5] && arg[5]!=' ')) return;
    arg+=5;unsigned tier=c->tier,style=c->style;
    while(*arg==' ') arg++;
    if(*arg) {
        if(*arg<'0' || *arg>'3') return;
        tier=(unsigned)(*arg++-'0');
        if(*arg && *arg!=' ') return;
        while(*arg==' ') arg++;
        if(*arg) {
            if(*arg<'0' || *arg>'3') return;
            style=(unsigned)(*arg++-'0');
            while(*arg==' ') arg++;
            if(*arg) return;
        }
    }
    if(!c->active) reset_path(c);
    c->active=true;c->tier=tier;c->style=style;
    g_app.river_craft=(RiverCraft){0};g_app.atlas.eng_tool=g_app.terrain.eng_tool=ENG_TOOL_NONE;
    g_app.atlas.dragging=false;g_app.atlas.river_Release_pending=false;
    g_app.view_mode=VIEW_MODE_2D;g_app.atlas.planet_view=PLANET_VIEW_PROJECTION;g_app.esc_paused=false;
}
static bool editing(void) {
    return g_app.road_craft.active && g_app.screen==SCREEN_IN_GAME && g_app.world &&
        g_app.world->opt.play_mode==PLAY_MODE_LEISURE && g_app.view_mode==VIEW_MODE_2D;
}
static void commit(RoadCraft *c) {
    if(c->owner && c->count>=2 && qlcg_road_edit(c->owner,c->points,c->count,(int)c->tier,(int)c->style)) reset_path(c);
}
bool app_road_key(unsigned key,bool repeat) {
    RoadCraft *c=&g_app.road_craft;
    if(!editing() || g_app.chat_open || g_app.esc_paused || g_app.settings_in_drawer ||
       g_app.inventory_ui.open || app_text_input_active()) return false;
    if(key>='1' && key<='4') {
        if(app_key_down(QL_KEY_SHIFT)) c->style=key-'1';else c->tier=key-'1';
    } else if(key==QL_KEY_RETURN) {if(!repeat) commit(c);}
    else if(key==QL_KEY_BACK) {if(!repeat && c->count) c->count--;}
    else if(key==QL_KEY_DELETE) {
        if(!repeat && c->has_hover && c->owner) {
            int edge=qlcg_road_nearest(c->owner,c->hover,5,NULL);
            if(edge>=0) qlcg_road_remove(c->owner,edge);
        }
    } else return false;
    return true;
}
static const TerritoryFaction *leader(MacroWorld *w) {
    TerrainDollRef host;int id=-1;MacroWorld *home=NULL;
    if(!app_doll_controlled(&host) || !app_doll_lookup(host,&home,&id) || home!=w || (unsigned)id>=(unsigned)w->faction_count) return NULL;
    return qlcg_civ_player_is_leader(w,w->factions+id)?w->factions+id:NULL;
}
bool app_road_pointer(MacroWorld *owner,double x,double z,bool click,bool finish,bool undo) {
    RoadCraft *c=&g_app.road_craft;
    if(!owner || g_app.chat_open || g_app.esc_paused || g_app.river_craft.active) return false;
    RoadPoint p=qlcg_road_canonical(owner,(RoadPoint){x,z});
    if(editing()) {
        if(c->owner && owner!=c->owner && c->count) return true;
        c->owner=owner;c->hover=p;c->has_hover=true;
        if(undo) {if(c->count) c->count--;return true;}
        if(click && c->count<ROAD_CONTROLS) {
            RoadPoint last=c->count?c->points[c->count-1]:p;
            if(!c->count || hypot(qlcg_road_dx(owner,last.x,p.x),last.z-p.z)>.5) c->points[c->count++]=p;
        }
        if(finish) commit(c);
        return true;
    }
    if(!click || (!app_key_down(QL_KEY_SHIFT) && !app_key_down(QL_KEY_CONTROL))) return false;
    const TerritoryFaction *f=leader(owner);
    if(!f) return false;
    if(app_key_down(QL_KEY_CONTROL)) {
        if(c->paying && c->owner==owner) {
            RoadPoint line[]={c->points[0],p};
            if(qlcg_road_build(owner,line,2,f,1)) reset_path(c);
        } else {c->owner=owner;c->points[0]=p;c->count=1;c->paying=true;}
    } else {
        reset_path(c);
        int id=qlcg_road_nearest(owner,p,5,NULL);
        if(id>=0) qlcg_road_upgrade(owner,id,f,owner->roads->edges[id].tier+1,owner->roads->edges[id].style);
    }
    return true;
}
void app_road_preview(UiContext *ui,float x,float y,float width,float height) {
    RoadCraft *c=&g_app.road_craft;
    if((!editing() && !c->paying) || !c->count || !c->owner) return;
    double span=g_app.world->circumference+(double)g_app.world->circumference/g_app.world->columns;
    double ox=(c->owner->opt.plane_x-g_app.world->opt.plane_x)*span,oz=(c->owner->opt.plane_z-g_app.world->opt.plane_z)*span;
    float px=0,py=0;bool last=false;
    uint32_t color=ui_rgba(231,177,96,240);
    ui_clip_push(ui,x,y,width,height);
    for(int i=0;i<c->count+(c->has_hover?1:0);i++) {
        RoadPoint p=i<c->count?c->points[i]:c->hover;float sx,sy;
        bool visible=qlcg_atlas_world_to_screen_vis(&g_app.atlas,g_app.world,p.x+ox,p.z+oz,x,y,width,height,&sx,&sy);
        if(visible && last && fabsf(px-sx)<width) ui_draw_line(ui,px,py,sx,sy,2*ui->met.scale,color);
        if(visible && i<c->count) ui_draw_circle(ui,sx,sy,3*ui->met.scale,color);
        last=visible;px=sx;py=sy;
    }
    ui_clip_pop(ui);
}
