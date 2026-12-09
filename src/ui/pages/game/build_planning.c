#include "build_workspace.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_town.h"
#include <math.h>
#include <stdlib.h>

static bool is_claim_tool(void) {return build.action==B_EXPAND || build.action==B_RELEASE;}
static bool is_cell_tool(void) {return !build.mode && (build.action==B_ZONE || is_claim_tool());}

static void edit_cell(int cx,int cz) {
    if(build.action==B_ZONE) {build_change_purpose(cx,cz,build.purpose);return;}
    if(build.action==B_EXPAND) {
        if(build_candidate(cx,cz)) build_change_claim(cx,cz,true);
        return;
    }
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t) || t.faction!=build.faction ||
       t.type==QLCG_CENTER_CHUNK || build_flag_target(cx,cz)) return;
    const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
    if((!lot || (!lot->extra_x && !lot->extra_z)) && build_change_claim(cx,cz,false) &&
       !build_parcel_selected()) build.parcel=(QlcgParcel){0};
}

static void claim_box(int x0,int z0,int x1,int z1) {
    size_t width=(size_t)(x1-x0)+1,height=(size_t)(z1-z0)+1;
    if(height>SIZE_MAX/sizeof(size_t)/width) return;
    size_t count=width*height;
    unsigned char *seen=calloc(count,1);
    size_t *queue=malloc(count*sizeof(*queue));
    if(!seen || !queue) {free(seen);free(queue);return;}
    size_t used=0;
    for(int z=z0;z<=z1;z++) for(int x=x0;x<=x1;x++) if(build_candidate(x,z)) {
        size_t index=(size_t)(z-z0)*width+x-x0;
        seen[index]=1;queue[used++]=index;
    }
    for(size_t i=0;i<used;i++) {
        size_t index=queue[i];
        int x=x0+(int)(index%width),z=z0+(int)(index/width);
        if(!build_change_claim(x,z,true)) continue;
        for(int k=0;k<4;k++) {
            int xx=x+qlcg_claim_directions[k][0],zz=z+qlcg_claim_directions[k][1];
            if(xx<x0 || xx>x1 || zz<z0 || zz>z1) continue;
            size_t next=(size_t)(zz-z0)*width+xx-x0;
            if(!seen[next] && build_candidate(xx,zz)) {seen[next]=1;queue[used++]=next;}
        }
    }
    free(seen);free(queue);
}
void build_plan_cells(int x0,int z0,int x1,int z1,bool line) {
    if(!is_cell_tool()) return;
    bool drag=build.plan_drag;
    if(!drag) {build_stroke_end();build.plan_drag=true;build.painting=true;}
    if(line) {
        int dx=abs(x1-x0),dz=-abs(z1-z0),err=dx+dz,sx=x0<x1?1:-1,sz=z0<z1?1:-1;
        for(;;) {
            edit_cell(x0,z0);
            if(x0==x1 && z0==z1) break;
            int twice=2*err;
            if(twice>=dz) {err+=dz;x0+=sx;}
            if(twice<=dx) {err+=dx;z0+=sz;}
        }
    } else {
        if(x1<x0) {int x=x0;x0=x1;x1=x;}
        if(z1<z0) {int z=z0;z0=z1;z1=z;}
        if(build.action==B_EXPAND && (x0!=x1 || z0!=z1)) claim_box(x0,z0,x1,z1);
        else for(int z=z0;z<=z1;z++) for(int x=x0;x<=x1;x++) edit_cell(x,z);
    }
    if(!drag) build_plan_cancel();
    else build_plan_flush();
}
void build_plan_cancel(void) {
    build.plan_pan=false;
    if(!build.plan_drag) return;
    build.plan_drag=false;
    build_stroke_end();
}
bool build_plan_box(int *x0,int *z0,int *x1,int *z1) {
    if(!build.plan_drag || build.plan_tool!=PLAN_BOX) return false;
    *x0=build.plan_x<build.plan_last_x?build.plan_x:build.plan_last_x;
    *z0=build.plan_z<build.plan_last_z?build.plan_z:build.plan_last_z;
    *x1=build.plan_x>build.plan_last_x?build.plan_x:build.plan_last_x;
    *z1=build.plan_z>build.plan_last_z?build.plan_z:build.plan_last_z;
    return true;
}
bool build_plan_input(UiContext *ui,bool hit,int cx,int cz) {
    if(!is_cell_tool() || build.plan_tool==PLAN_POINT) {
        build_plan_cancel();return false;
    }
    if(ui->mouse_pressed && hit && !ui->right_down && !build.plan_drag) {
        build_stroke_end();build.plan_drag=true;build.painting=true;
        build.plan_x=build.plan_last_x=cx;build.plan_z=build.plan_last_z=cz;
        if(build.plan_tool==PLAN_BRUSH) build_plan_cells(cx,cz,cx,cz,true);
    }
    if(build.plan_drag && hit && (cx!=build.plan_last_x || cz!=build.plan_last_z)) {
        if(build.plan_tool==PLAN_BRUSH) build_plan_cells(build.plan_last_x,build.plan_last_z,cx,cz,true);
        build.plan_last_x=cx;build.plan_last_z=cz;
    }
    if(!ui->mouse_down && build.plan_drag) {
        if(build.plan_tool==PLAN_BOX)
            build_plan_cells(build.plan_x,build.plan_z,build.plan_last_x,build.plan_last_z,false);
        build_plan_cancel();
    }
    if((ui->mouse_clicked || ui->mouse_dblclicked) && hit) ui_pointer_consume(ui);
    return true;
}

typedef struct {
    UiContext *ui;
    UiRect area;
    const MacroWorld *home;
    double local_x,local_z;
    float x,z,scale;
} PlanMap;
static double map_world_x(const PlanMap *map,double local) {
    return build.flag_cx+.5+qlcg_road_dx(map->home,map->local_x,local*32)/32;
}
static double map_world_z(const PlanMap *map,double local) {return build.flag_cz+.5+local-map->local_z/32;}
static float map_x(const PlanMap *map,double x) {return map->area.x+map->area.w*.5f+(float)(x-map->x)*map->scale;}
static float map_z(const PlanMap *map,double z) {return map->area.y+map->area.h*.5f+(float)(z-map->z)*map->scale;}
static void map_box(const PlanMap *map,double x,double z,float size,uint32_t ink) {
    float left=map_x(map,x),top=map_z(map,z);
    if(left+size<=map->area.x || left>=map->area.x+map->area.w ||
       top+size<=map->area.y || top>=map->area.y+map->area.h) return;
    ui_draw_rect(map->ui,left,top,size,size,ink);
}

static void map_bounds(const PlanMap *map,float bounds[4]) {
    const MacroWorld *home=map->home;
    float left=(float)build.flag_cx,right=left+1,top=(float)build.flag_cz,bottom=top+1;
    int id=build.faction->id,side=home->opt.chunks_per_cell;
    for(int i=0;home->districts && home->jurisdiction && i<home->cell_count;i++) {
        bool own=home->jurisdiction[i]==id;
        for(int f=qlcg_district_shared_first(home,i);!own && f>=0;f=qlcg_district_shared_next(home,f)) own=f==id;
        if(!own || home->water[i]==1 || home->water[i]==2) continue;
        double x=(i%home->columns-home->columns*.5)*side,z=(i/home->columns-home->rows*.5)*side;
        float xx=(float)map_world_x(map,x+side*.5)-side*.5f,zz=(float)map_world_z(map,z);
        left=fminf(left,xx);right=fmaxf(right,xx+side);top=fminf(top,zz);bottom=fmaxf(bottom,zz+side);
    }
    size_t count;
    const QlcgChunkClaim *claims=qlcg_claims_list(home,&count);
    for(size_t i=0;i<count;i++) if(claims[i].faction==id) {
        float x=(float)map_world_x(map,claims[i].cx+.5)-.5f;
        float z=(float)map_world_z(map,claims[i].cz);
        left=fminf(left,x);right=fmaxf(right,x+1);top=fminf(top,z);bottom=fmaxf(bottom,z+1);
    }
    bounds[0]=left;bounds[1]=top;bounds[2]=right;bounds[3]=bottom;
}

static void map_fit(const PlanMap *map) {
    float b[4];
    map_bounds(map,b);
    build.plan_map_x=(b[0]+b[2])*.5f;build.plan_map_z=(b[1]+b[3])*.5f;
    build.plan_scale=fminf(48,fminf(map->area.w/(b[2]-b[0]+4),map->area.h/(b[3]-b[1]+4)));
    build.plan_min_scale=build.plan_scale*.5f;
    build.plan_fit=false;
}

static void map_segment(PlanMap *map,double x,double z,double x2,double z2,float width,uint32_t color) {
    float left=map_x(map,x),right=map_x(map,x2),top=map_z(map,z),bottom=map_z(map,z2);
    if(fmaxf(left,right)<map->area.x || fminf(left,right)>map->area.x+map->area.w ||
       fmaxf(top,bottom)<map->area.y || fminf(top,bottom)>map->area.y+map->area.h) return;
    ui_draw_line(map->ui,left,top,right,bottom,width,color);
}
static void map_road_line(RoadPoint a,RoadPoint b,int tier,void *context) {
    PlanMap *map=context;
    double x=map_world_x(map,a.x/32),z=map_world_z(map,a.z/32);
    double x2=x+qlcg_road_dx(map->home,a.x,b.x)/32,z2=map_world_z(map,b.z/32);
    uint32_t color=tier<0?ui_rgba(225,96,81,255):tier==2?ui_rgba(249,210,108,255):ui_rgba(126,230,182,255);
    map_segment(map,x,z,x2,z2,tier==1?3:2,color);
}

static void map_roads(PlanMap *map) {
    const RoadNetwork *roads=build_road_network(map->home);
    for(int i=0;roads && i<roads->edges_used;i++) {
        const RoadEdge *edge=roads->edges+i;
        if(edge->retired || edge->faction!=build.faction->id) continue;
        for(int j=0;j<=edge->count;j++) {
            RoadPoint a=qlcg_road_point(roads,edge,j),b=qlcg_road_point(roads,edge,j+1);
            double x=map_world_x(map,a.x/32);
            map_segment(map,x,map_world_z(map,a.z/32),x+qlcg_road_dx(map->home,a.x,b.x)/32,
                map_world_z(map,b.z/32),edge->tier?2:1,ui_rgba(205,190,155,215));
        }
    }
    build_road_lines(map_road_line,map);
}

static void map_tiles(const PlanMap *map,bool radar) {
    float scale=map->scale;
    int step=scale>=4?1:(int)ceilf(4/scale);
    bool zones=build.action==B_ZONE || (radar && workspace.show_zone_overlay);
    int x0=step*(int)floor((map->x-map->area.w/scale*.5)/step);
    int z0=step*(int)floor((map->z-map->area.h/scale*.5)/step);
    int x1=(int)ceil(map->x+map->area.w/scale*.5),z1=(int)ceil(map->z+map->area.h/scale*.5);
    float size=step*scale-(scale>=4?.7f:0);
    uint32_t red=ui_rgba(166,65,62,255),foreign=ui_rgba(61,65,69,255),empty=ui_rgba(42,46,48,255);
    uint32_t map_land=ui_rgba(74,103,87,255);
    for(int z=z0;z<z1;z+=step) for(int x=x0;x<x1;x+=step) {
        QlcgCivTerritory t;
        bool owned=qlcg_civ_territory_at(build.world,x+step/2,z+step/2,&t);
        uint32_t color=owned?foreign:empty;
        if(owned && t.faction==build.faction) {
            color=t.type==QLCG_CENTER_CHUNK?ui_rgba(199,153,80,255):map_land;
            if(zones) color=build.action==B_ZONE && build_zone_locked(&t)?red:
                build_purpose_color(qlcg_land_purpose(t.owner,t.cx,t.cz,t.faction->id),255);
        }
        map_box(map,x,z,size,color);
    }
    if(step==1) return;
    /* 缩远时仍标出稀疏的宣称、用途与已放置用地。 */
    size_t n;
    const QlcgChunkClaim *claims=qlcg_claims_list(map->home,&n);
    float marker=fmaxf(1.5f,scale);
    for(size_t i=0;i<n;i++) if(claims[i].faction==build.faction->id) {
        map_box(map,map_world_x(map,claims[i].cx+.5)-.5,map_world_z(map,claims[i].cz),marker,
            claims[i].type==QLCG_CENTER_CHUNK?ui_rgba(199,153,80,255):
            zones?build_purpose_color(LAND_UNASSIGNED,255):map_land);
    }
    if(!zones) return;
    for(int i=0;i<map->home->zone_count;i++) {
        const QlcgZone *zone=map->home->zones+i;
        if(zone->faction==build.faction->id)
            map_box(map,map_world_x(map,zone->cx+.5)-.5,map_world_z(map,zone->cz),marker,build_purpose_color(zone->purpose,255));
    }
    for(const QlcgLotEntry *e=map->home->lots;!radar && e;e=e->next) if(e->faction==build.faction->id &&
       (e->lot.parcel_count || e->lot.type!=LOT_LAND))
        map_box(map,map_world_x(map,e->cx+.5)-.5,map_world_z(map,e->cz),marker,red);
}

static struct {
    const MacroWorld *home;
    uint32_t revision;
    int cx,cz;
    float x,z,span;
} radar_view;

void build_radar_reset(void) {
    radar_view.home=NULL;
}

static void map_camera_marker(const PlanMap *map,float u) {
    float x=map_x(map,build.fx/32.),z=map_z(map,build.fz/32.);
    uint32_t ink=ui_rgba(255,224,96,235);
    ui_draw_border(map->ui,x-5*u,z-5*u,10*u,10*u,1.4f,ink);
    ui_draw_line(map->ui,x-8*u,z,x+8*u,z,1,ink);
    ui_draw_line(map->ui,x,z-8*u,x,z+8*u,1,ink);
}

void build_radar_draw(UiContext *ui,UiRect box,float u) {
    PlanMap map={.ui=ui,.area=box};
    map.home=qlcg_infinite_resolve(build.world,(build.flag_cx+.5)*32,(build.flag_cz+.5)*32,&map.local_x,&map.local_z);
    if(!map.home || box.w<=0 || box.h<=0) return;
    if(radar_view.home!=map.home || radar_view.revision!=map.home->territory_revision ||
       radar_view.cx!=build.flag_cx || radar_view.cz!=build.flag_cz) {
        float b[4];
        map_bounds(&map,b);
        radar_view.home=map.home;radar_view.revision=map.home->territory_revision;
        radar_view.cx=build.flag_cx;radar_view.cz=build.flag_cz;
        radar_view.x=(b[0]+b[2])*.5f;radar_view.z=(b[1]+b[3])*.5f;
        radar_view.span=fmaxf(6,fmaxf(b[2]-b[0],b[3]-b[1])+2);
    }
    map.x=radar_view.x;map.z=radar_view.z;map.scale=box.w/radar_view.span;
    ui_clip_push(ui,box.x,box.y,box.w,box.h);
    map_tiles(&map,true);
    map_roads(&map);
    for(const QlcgLotEntry *e=map.home->lots;e;e=e->next) {
        if(e->faction!=build.faction->id || (!e->lot.parcel_count && e->lot.type==LOT_LAND)) continue;
        map_box(&map,map_world_x(&map,e->cx+.5)-.5,map_world_z(&map,e->cz),fminf(4*u,map.scale),
                ui_rgba(246,232,186,240));
    }
    ui_draw_circle(ui,map_x(&map,build.flag_cx+.5),map_z(&map,build.flag_cz+.5),3*u,ui_rgba(250,200,72,255));
    map_camera_marker(&map,u);
    ui_clip_pop(ui);
    ui_draw_border(ui,box.x,box.y,box.w,box.h,1,tk_of(ui,QL_LINE));

    if (build_hit(ui,box) && (ui->mouse_pressed || ui->mouse_clicked)) workspace.radar_dragging=true;
    if(workspace.radar_dragging && (ui->mouse_down || ui->mouse_clicked) && !ui_pointer_blocked(ui)) {
        float dx=qlcg_clampf((ui->mouse_x-box.x)/box.w,0,1)-.5f;
        float dz=qlcg_clampf((ui->mouse_y-box.y)/box.h,0,1)-.5f;
        build.fx=(map.x+dx*radar_view.span)*32;
        build.fz=(map.z+dz*radar_view.span)*32;
        qlcg_region_stream_require(build.region,build.fx-build.region->center_x,build.fz-build.region->center_z);
        ui_pointer_consume(ui);
    }
    if(!ui->mouse_down) workspace.radar_dragging=false;
}

static void map_scale_and_north(const PlanMap *map,float u) {
    UiContext *ui=map->ui;
    uint32_t ink=ui_rgba(245,240,224,240);
    float x=map->area.x+map->area.w-28*u,y=map->area.y+10*u;
    ui_draw_rect(ui,x-10*u,y,20*u,36*u,ui_rgba(18,20,24,215));
    build_workspace_text(ui,(UiRect){x-9*u,y,18*u,16*u},11,true,1,"N",ink);
    build_workspace_text(ui,(UiRect){x-9*u,y+16*u,18*u,16*u},11,true,1,"↑",ink);
    float desired=fmaxf(1,64*u/map->scale*32);
    float step=powf(10,floorf(log10f(desired)));
    int metres=(int)(desired>=5*step?5*step:desired>=2*step?2*step:step);
    float pixels=metres*map->scale/32;
    char label[24];
    snprintf(label,sizeof(label),"%d m",metres);
    x=map->area.x+12*u;y=map->area.y+map->area.h-13*u;
    ui_draw_rect(ui,x-5*u,y-20*u,fmaxf(pixels,62*u)+10*u,29*u,ui_rgba(18,20,24,215));
    build_workspace_text(ui,(UiRect){x,y-19*u,fmaxf(pixels,62*u),16*u},10.5f,true,0,label,ink);
    ui_draw_line(ui,x,y,x+pixels,y,2,ink);
    ui_draw_line(ui,x,y-4*u,x,y+2*u,1,ink);
    ui_draw_line(ui,x+pixels,y-4*u,x+pixels,y+2*u,1,ink);
}

void build_plan_map_draw(UiContext *ui,const BuildHud *hud,bool canvas) {
    float u=hud->unit;
    PlanMap map={.ui=ui,.area=hud->map};
    if(map.area.w<=0 || map.area.h<=0) return;
    map.home=qlcg_infinite_resolve(build.world,(build.flag_cx+.5)*32,(build.flag_cz+.5)*32,&map.local_x,&map.local_z);
    if(!map.home) return;
    if(build.plan_fit || build.plan_scale<=0) map_fit(&map);
    map.x=build.plan_map_x;map.z=build.plan_map_z;map.scale=build.plan_scale;
    bool hit=canvas && build_over(ui,map.area);
    double x=map.x+(ui->mouse_x-map.area.x-map.area.w*.5f)/map.scale;
    double z=map.z+(ui->mouse_y-map.area.y-map.area.h*.5f)/map.scale;
    if(hit && ui->wheel_delta && !build.plan_drag) {
        float scale=qlcg_clampf(map.scale*powf(1.25f,ui->wheel_delta/120.f),build.plan_min_scale,96);
        map.x=(float)(x+(map.x-x)*map.scale/scale);
        map.z=(float)(z+(map.z-z)*map.scale/scale);
        map.scale=scale;
    }
    bool road_grab=!build.dialog && build.action==B_ROAD && build.road_tool==ROAD_GRAB;
    bool dragging_road=road_grab && build_road_pointer(ui,hit && !build.plan_pan && !ui->right_down,
        x*32,z*32,qlcg_clampf(160/map.scale,3,12));
    if(hit && !dragging_road && (ui->right_down || ((build.plan_pan_tool || road_grab) && ui->mouse_down)) &&
       !build.plan_drag) {
        if(build.plan_pan) {
            map.x-=(ui->mouse_x-build.plan_pan_x)/map.scale;
            map.z-=(ui->mouse_y-build.plan_pan_y)/map.scale;
        }
        build.plan_pan=true;build.plan_pan_x=ui->mouse_x;build.plan_pan_y=ui->mouse_y;
    } else build.plan_pan=false;
    build.plan_map_x=map.x;build.plan_map_z=map.z;build.plan_scale=map.scale;
    x=map.x+(ui->mouse_x-map.area.x-map.area.w*.5f)/map.scale;
    z=map.z+(ui->mouse_y-map.area.y-map.area.h*.5f)/map.scale;
    int cx=(int)floor(x),cz=(int)floor(z);
    if(!build.dialog && !road_grab && !build.plan_pan_tool && !build_plan_input(ui,hit && !build.plan_pan,cx,cz) &&
       hit && !build.plan_pan && (ui->mouse_clicked || ui->mouse_dblclicked)) {
        if(build.action==B_ROAD) build_road_point(x*32,z*32,ui->mouse_dblclicked || ui->touch_double_tap);
        else if(is_cell_tool()) build_plan_cells(cx,cz,cx,cz,false);
        else if(ui->mouse_dblclicked || ui->touch_double_tap) {
            build.fx=(cx+.5f)*32;build.fz=(cz+.5f)*32;
            build.cx=cx;build.cz=cz;build.plan_map=false;
            qlcg_region_stream_require(build.region,build.fx-build.region->center_x,build.fz-build.region->center_z);
        } else build_click(cx,cz,(float)((x-cx-.5)*32),(float)((z-cz-.5)*32),false);
        ui_pointer_consume(ui);
    }
    ui_draw_rect(ui,hud->safe.x,hud->safe.y,hud->safe.w,hud->safe.h,ui_rgba(30,33,35,255));
    ui_clip_push(ui,map.area.x,map.area.y,map.area.w,map.area.h);
    map_tiles(&map,false);
    map_roads(&map);
    if(build.action==B_ROAD) {
        RoadPoint a,b;bool valid;
        if(hit && !build.plan_pan && build_road_cursor(x*32,z*32,&a,&b,&valid))
            map_road_line(a,b,valid?2:-2,&map);
    }
    int x0=cx,z0=cz,x1=cx,z1=cz;
    if(build_plan_box(&x0,&z0,&x1,&z1) || (hit && !build.plan_pan_tool)) {
        float l=map_x(&map,x0),t=map_z(&map,z0),r=map_x(&map,x1+1),b=map_z(&map,z1+1);
        uint32_t ink=ui_rgba(250,224,160,255);
        ui_draw_line(ui,l,t,r,t,1,ink);ui_draw_line(ui,r,t,r,b,1,ink);
        ui_draw_line(ui,r,b,l,b,1,ink);ui_draw_line(ui,l,b,l,t,1,ink);
    }
    map_camera_marker(&map,u);
    map_scale_and_north(&map,u);
    ui_clip_pop(ui);
}
