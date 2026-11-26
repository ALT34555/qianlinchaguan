#include "terrain_tunnel.h"
#include "hud_layout.h"
#include "app/app_state.h"
#include <math.h>

static bool available(void) {
    return g_app.screen==SCREEN_IN_GAME && g_app.view_mode==VIEW_MODE_TERRAIN &&
           g_app.region && g_app.world && g_app.world->opt.play_mode==PLAY_MODE_LEISURE;
}
bool game_tunnel_editing(void) {
    return available() && g_app.terrain.eng_tool==ENG_TOOL_TUNNEL && !g_app.esc_paused &&
           !g_app.chat_open && !g_app.settings_in_drawer && !game_inventory_modal() &&
           !g_app.touch_layout_edit && !game_doll_panel_open() && !game_build_open();
}
static const char *result_key(CaveWorkResult result) {
    static const char *keys[]={"tunnel.ready","tunnel.points","tunnel.length","tunnel.grade",
                               "tunnel.cover","tunnel.water","tunnel.land","engineering.capacity"};
    return keys[result];
}
void game_tunnel_begin(void) {
    if (!available()) return;
    TerrainRenderer *t=&g_app.terrain;
    if (t->eng_tool!=ENG_TOOL_TUNNEL) {
        t->tunnel_count=0;
        t->tunnel_preview=(CaveRoute){0};
        t->tunnel_check=CAVE_WORK_POINTS;
    }
    t->eng_tool=ENG_TOOL_TUNNEL;
    g_app.atlas.eng_tool=ENG_TOOL_NONE;
    g_app.esc_paused=false;
}
static void update_preview(TerrainRenderer *t) {
    t->tunnel_preview=(CaveRoute){0};
    t->tunnel_check=qlcg_cave_route_plan(g_app.world,t->tunnel_points,t->tunnel_count,&t->tunnel_preview);
}
static void take_point(TerrainRenderer *t) {
    if (!t->has_hover || t->tunnel_count>=CAVE_ROUTE_POINTS) return;
    t->tunnel_points[t->tunnel_count++]=(CavePoint){g_app.region->center_x+t->hover_lx,t->hover_ly,
                                                    g_app.region->center_z+t->hover_lz};
    update_preview(t);
}
static void commit(TerrainRenderer *t) {
    if(t->tunnel_check!=CAVE_WORK_OK) return;
    CaveWorkResult result=qlcg_cave_route_commit(g_app.world,&t->tunnel_preview);
    if(result!=CAVE_WORK_OK) {
        t->tunnel_check=result;
        app_push_toast_k(UI_TOAST_WARNING,NULL,tr(result_key(result)));
        return;
    }
    RegionData *reg=g_app.region;
    qlcg_eng_push_undo(reg,g_app.world);
    reg->undo_stack[(reg->undo_top-1)%MAX_UNDO_STEPS].cave_route_end=qlcg_cave_route_count(g_app.world);
    qlcg_region_stream_sync_changed(reg,reg->climate_season,&g_app.settings);
    t->probe_cache.valid=false;
    t->tunnel_count=0;
    update_preview(t);
    app_push_toast_k(UI_TOAST_SUCCESS,NULL,tr("tunnel.done"));
}
static void remove_point(TerrainRenderer *t) {
    if(t->tunnel_count) {t->tunnel_count--;update_preview(t);}
}
static void finish(TerrainRenderer *t) {
    t->tunnel_count=0;
    t->eng_tool=ENG_TOOL_NONE;
}
bool game_tunnel_key(unsigned key,bool repeat) {
    if(!game_tunnel_editing())return false;
    TerrainRenderer *t=&g_app.terrain;
    if(key!='9' && key!=QL_KEY_RETURN && key!=QL_KEY_BACK && key!='1') return false;
    if(!repeat) {
        if(key=='9') take_point(t);
        else if(key==QL_KEY_BACK) remove_point(t);
        else if(key==QL_KEY_RETURN) commit(t);
        else finish(t);
    }
    return true;
}
static UiRect bounds(UiContext *ui) {
    float unit=ui->met.size;
    float w=fminf(466*unit,ui->win_w-ui->safe_edges[0]-ui->safe_edges[2]-12*unit);
    return (UiRect){(ui->win_w-w)*.5f,ui->safe_edges[1]+game_top_bar_height(ui)+6*unit,w,77*unit};
}
bool game_tunnel_over(UiContext *ui) {
    if(!game_tunnel_editing())return false;
    UiRect r=bounds(ui);return ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);
}
static void clip_point(const TerrainRenderer *t,CavePoint p,float out[4]) {
    double dx=(double)p.x-t->anchor_x;
    if(!qlcg_world_flat(g_app.world))dx=remainder(dx,g_app.world->circumference);
    float x=(float)dx,z=(float)((double)p.z-t->anchor_z);
    const float *m=t->tunnel_mvp;
    for(int i=0;i<4;i++)out[i]=m[i]*x+m[i+4]*p.y+m[i+8]*z+m[i+12];
}
static void preview_line(UiContext *ui,CavePoint a,CavePoint b,float width,uint32_t color) {
    float p[4],q[4],lo=0,hi=1;
    clip_point(&g_app.terrain,a,p);clip_point(&g_app.terrain,b,q);
    for(int axis=0;axis<3;axis++)for(int sign=-1;sign<=1;sign+=2) {
        float f=p[3]+sign*p[axis],g=q[3]+sign*q[axis];
        if(f<0 && g<0)return;
        if(f<0)lo=fmaxf(lo,f/(f-g));else if(g<0)hi=fminf(hi,f/(f-g));
    }
    if(lo>=hi)return;
    float screen[4];
    for(int end=0;end<2;end++) {
        float f=end?hi:lo,w=p[3]+f*(q[3]-p[3]);if(w<.01f)return;
        screen[end*2]=(.5f+.5f*(p[0]+f*(q[0]-p[0]))/w)*ui->win_w;
        screen[end*2+1]=(.5f-.5f*(p[1]+f*(q[1]-p[1]))/w)*ui->win_h;
    }
    ui_draw_line(ui,screen[0],screen[1],screen[2],screen[3],width,color);
}
static void draw_points(UiContext *ui,const TerrainRenderer *t) {
    for(int i=0;i<t->tunnel_count;i++) {
        CavePoint p=t->tunnel_points[i],q=p;p.y-=.5f;q.y+=2.5f;
        preview_line(ui,p,q,ui->met.size,ui_rgba(255,255,255,255));
    }
}
void game_tunnel_draw(UiContext *ui) {
    if(!game_tunnel_editing())return;
    TerrainRenderer *t=&g_app.terrain;
    draw_points(ui,t);
    UiRect r=bounds(ui);float u=ui->met.size;
    ui_draw_rect(ui,r.x,r.y,r.w,r.h,with_alpha(ui->pal.bg_card,.95f));
    char status[256];
    const char *hint=t->tunnel_count?tr(t->tunnel_count==1?"tunnel.next":result_key(t->tunnel_check)):tr("tunnel.first");
    snprintf(status,sizeof(status),"%d/%d  %s",t->tunnel_count,CAVE_ROUTE_POINTS,hint);
    ui_draw_text_px_center(ui,UI_FACE_BODY,12*ui->met.scale,true,r.x+r.w*.5f,r.y+4*u,status,ui->pal.text_main);
    const char *labels[]={"tunnel.add","tunnel.back","tunnel.commit","tunnel.undo","tunnel.end"};
    bool enabled[]={t->has_hover && t->tunnel_count<CAVE_ROUTE_POINTS,t->tunnel_count>0,
        t->tunnel_check==CAVE_WORK_OK,g_app.region->undo_top>0 &&
        g_app.region->undo_stack[(g_app.region->undo_top-1)%MAX_UNDO_STEPS].cave_route_end!=0,true};
    float step=(r.w-6*u)/5;
    for(int i=0;i<5;i++) {
        float x=r.x+4*u+i*step,y=r.y+27*u;
        if(!enabled[i]){
            ui_draw_text_px_center(ui,UI_FACE_BODY,12*ui->met.scale,false,x+(step-3*u)*.5f,y+10*u,tr(labels[i]),ui->pal.text_muted);
            continue;
        }
        if(!ui_button(ui,x,y,step-3*u,44*u,tr(labels[i]),i==2,false))continue;
        if(i==0)take_point(t);
        else if(i==1)remove_point(t);
        else if(i==2)commit(t);
        else if(i==3)qlcg_eng_undo(g_app.region,g_app.world,g_app.region->climate_season,&g_app.settings);
        else finish(t);
        ui_pointer_consume(ui);break;
    }
}
