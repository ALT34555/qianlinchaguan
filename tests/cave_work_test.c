#include "platform/platform.h"
#include "platform/paths.h"
#include "systems/world/cave_works_internal.h"
#include "systems/world/surface_stream.h"
#include "systems/world/save_portable.h"
#include "systems/world/world_surface_dirty.h"
#include "systems/world/world_lot.h"
#ifdef _WIN32
#include "platform/win32/native.h"
#include "app/app_state.h"
#include "app/app_doll_control.h"
#include "ui/pages/game/terrain_tunnel.h"
#endif
#include "systems/dolls/doll_life.h"
#include "systems/world/world_road.h"
#include "systems/world/cave_sites.h"
#include "terrain3d/terrain_tools.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);exit(1);} } while(0)
static GameSettings settings;
static const CavePoint survey[3]={{-2600321.25f,1014.288757f,-1063711.125f},
    {-2600421,1011.934448f,-1063762},{-2600392.75f,1014.506958f,-1063706.75f}};
static const float basement_x=8400,basement_z=-72560;
static const char file_id[]="save_穿山工坊_20261123";
static const uint32_t gallery_id=0x1ca26da2u;

static RegionData *sample(MacroWorld *w,float x,float z) {
    RegionData *r=qlcg_chunk_sample(w,(int)floorf(x/32),(int)floorf(z/32),0,&settings);
    CHECK(r);return r;
}
static void refresh(RegionData *r,MacroWorld *w) {
    qlcg_chunk_caves_free(r->caves);r->caves=NULL;r->caves=qlcg_chunk_caves_build(w,r,NULL);
}
static long section_bytes(MacroWorld *w) {
    FILE *f=fopen("engineering.section","w+b");CHECK(f && qlcg_cave_works_write(f,w));
    long bytes=ftell(f);CHECK(!fclose(f));return bytes;
}
static void stored_as_base(MacroWorld *w) {
    RegionData *r=sample(w,survey[1].x,survey[1].z);
    int i=0;while(r->caves && i<r->caves->count && r->caves->caves[i].id!=gallery_id)i++;
    CHECK(r->caves && i<r->caves->count && r->caves->caves[i].portal_count==0);
    qlcg_region_free(r);
    CHECK(section_bytes(w)==0);
}
static void passages(MacroWorld *w,const CaveRoute *r,bool built) {
    int solids=0,crossings=0;RegionData *reg=NULL;
    for(int i=1;i<r->count;i++) {
        CavePoint a=r->points[i-1],b=r->points[i];
        int steps=(int)ceilf(hypotf(b.x-a.x,b.z-a.z)*2);
        for(int j=0;j<=steps;j++) {
            float t=(float)j/steps,x=a.x+t*(b.x-a.x),z=a.z+t*(b.z-a.z),floor=a.y+t*(b.y-a.y);
            int cx=(int)floorf(x/32),cz=(int)floorf(z/32);
            if(!reg||reg->center_cx!=cx||reg->center_cz!=cz) {
                if(reg)qlcg_region_free(reg);
                reg=sample(w,x,z);crossings++;
            }
            float lx=x-reg->center_x,lz=z-reg->center_z;
            if(qlcg_cave_air_at(reg,lx,floor+1.5f,lz)<=0)solids++;
            if(built) {
                CHECK(!qlcg_cave_blocked(reg,lx,floor+.31f,lz,1.62f,.28f));
                if((!j && i==1)||(j==steps && i+1==r->count))CHECK(reg->caves && reg->caves->has_cutout);
            }
        }
    }
    qlcg_region_free(reg);CHECK(crossings>=3 && (built?solids==0:solids>10));
    RegionData *c=sample(w,survey[1].x,survey[1].z);
    CHECK(qlcg_cave_air_at(c,survey[1].x-c->center_x,survey[1].y+2,survey[1].z-c->center_z)>0);
    qlcg_region_free(c);
    printf("route %s, %d chunk visits, %d solid samples\n",built?"open":"original",crossings,solids);
}
static long transactions(MacroWorld *w,const CaveRoute *route) {
    CavePoint a=route->points[0],b=route->points[1];
    CavePoint p={roundf((a.x+b.x)*.5f),roundf((a.y+b.y)*.5f+1.6f),roundf((a.z+b.z)*.5f)};
    RegionData *reg=sample(w,p.x,p.z);
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));CHECK(entry);entry->lot.type=LOT_LAND;
    CHECK(qlcg_lot_swap_entry(w,reg->center_cx,reg->center_cz,&entry) && !entry);
    CHECK(qlcg_cave_route_commit(w,route)==CAVE_WORK_LAND && !qlcg_cave_hand_edit(w,reg,p,false,NULL));
    CHECK(qlcg_lot_swap_entry(w,reg->center_cx,reg->center_cz,&entry) && entry && section_bytes(w)==0);
    free(entry);
    CHECK(qlcg_cave_hand_edit(w,reg,p,false,NULL));
    long before=section_bytes(w);uint32_t previous=w->surface_revision;
    CHECK(qlcg_cave_route_commit(w,route)==CAVE_WORK_OK);
    long mixed=section_bytes(w);
    CHECK(mixed>0 && qlcg_cave_route_count(w)==1);
    refresh(reg,w);
    CHECK(!qlcg_cave_hand_edit(w,reg,p,false,NULL) && section_bytes(w)==mixed);
    QlcgSurfaceBounds changes[QLCG_SURFACE_DIRTY_CAP];
    CHECK(qlcg_world_surface_changes(w,w->delta_version,previous,changes)==2);
    int hits=0;
    for(int i=0;i<2;i++){
        hits+=qlcg_surface_bounds_overlap(w,changes+i,p.x-3,p.z-3,p.x+3,p.z+3);
        CHECK(!qlcg_surface_bounds_overlap(w,changes+i,a.x-10,b.z-2,a.x-6,b.z+2));
    }
    CHECK(hits && qlcg_cave_route_undo(w,1) && section_bytes(w)==before);
    refresh(reg,w);
    CHECK(qlcg_cave_hand_edit(w,reg,p,true,NULL) && section_bytes(w)==0);
    qlcg_region_free(reg);
    return mixed;
}
static void damaged(MacroWorld *w,long bytes) {
    FILE *f=fopen("engineering.section","r+b");CHECK(f && bytes>40);
    CHECK(!qlcg_cave_works_read(f,bytes-1,w) && qlcg_cave_route_count(w)==1);
    CHECK(!fseek(f,bytes-1,SEEK_SET));int byte=fgetc(f);CHECK(byte!=EOF);
    CHECK(!fseek(f,bytes-1,SEEK_SET) && fputc(byte^32,f)!=EOF);
    rewind(f);CHECK(!qlcg_cave_works_read(f,bytes,w) && qlcg_cave_route_count(w)==1);
    fclose(f);CHECK(section_bytes(w)==bytes);
}
static void place(MacroWorld *w,RegionData *r,float x,float h,float z,bool fill) {
    qlcg_cave_hand_edit(w,r,(CavePoint){r->center_x+x,h,r->center_z+z},fill,NULL);
}
static void basement(MacroWorld *w,RegionData *r,float floor) {
    for(int x=-11;x<=1;x++)for(int z=-1;z<=1;z++) {
        float y=floor+1+fmaxf(0,(-x-3)*.76f);
        for(int up=0;up<2;up++)place(w,r,(float)x,y+up,(float)z,false);
    }
    for(int x=-2;x<=4;x++)for(int z=-3;z<=3;z++)for(int up=1;up<=3;up++)
        place(w,r,(float)x,floor+up,(float)z,false);
    for(int x=-7;x<=-5;x++)for(int z=-3;z<=3;z++)for(int up=0;up<=7;up++)
        place(w,r,(float)x,floor+up,(float)z,true);
    refresh(r,w);
}
static void check_door(RegionData *r,float floor) {
    CHECK(qlcg_cave_air_at(r,1,floor+2,0)>.5f);
    CHECK(qlcg_cave_air_at(r,-6,floor+3,0)<0 && qlcg_cave_air_at(r,7,floor+2,0)<0);
    float d=0;
    CHECK(qlcg_cave_raycast(r,1,floor+2,0,-1,0,0,12,&d,NULL,NULL,NULL) && d>2 && d<9);
}
static void back_entrance(MacroWorld *w,RegionData *r,float floor) {
    for(int x=12;x>=3;x--)for(int z=-1;z<=1;z++) {
        float y=floor+1+fmaxf(0,(x-5)*.85f);
        for(int up=0;up<=2;up++)place(w,r,(float)x,y+up,(float)z,false);
    }
    refresh(r,w);
    for(int i=0;i<=22;i++){
        float x=1+i*.5f,y=floor+2.1f+fmaxf(0,(x-5)*.85f);
        CHECK(qlcg_cave_air_at(r,x,y,0)>0);
    }
    CHECK(qlcg_cave_air_at(r,-6,floor+3,0)<0);
}
static void tool_entry(MacroWorld *w,RegionData *reg) {
    TerrainRenderer *t=calloc(1,sizeof(*t));CHECK(t);
    t->x=6;t->z=5;t->pitch=-1.56f;t->y=qlcg_region_height_at(reg,t->x,t->z)+1.63f;
    TerrainToolHit hit;CHECK(qlcg_terrain_tool_target(t,reg,w,3.4f,&hit) && hit.kind==AIM_HIT_GROUND && hit.ray[1]<-.9f);
    w->inventory=(Inventory){0};w->inventory.equipped[INV_SLOT_MAIN_HAND]=INV_ITEM_PICKAXE;
    bool worked=false;
    qlcg_terrain_tool_use(t,reg,w,&settings,false,(TerrainToolInput){true,true,.1f},&worked);
    CHECK(!worked && t->tool_work[0].duration>0);
    qlcg_terrain_tool_use(t,reg,w,&settings,false,(TerrainToolInput){false,true,5},&worked);
    CHECK(worked);InventoryChoice counts[INV_ITEM_COUNT];inventory_choices(&w->inventory,counts);
    CHECK(counts[INV_ITEM_STONE].count==1);
    refresh(reg,w);CHECK(qlcg_cave_air_at(reg,t->x,hit.wy-.65f,t->z)>.05f);
    w->inventory.equipped[INV_SLOT_OFF_HAND]=INV_ITEM_SOIL;
    t->x=8.5f;t->yaw=-1.5708f;t->pitch=-1.15f;t->y=qlcg_region_height_at(reg,t->x,t->z)+1.35f;
    t->probe_cache.valid=false;
    qlcg_terrain_tool_use(t,reg,w,&settings,true,(TerrainToolInput){true,true,.1f},&worked);
    CHECK(worked && !inventory_equipped(&w->inventory,INV_SLOT_OFF_HAND));
    w->inventory=(Inventory){0};free(t);
}
static void save_demo(MacroWorld *w,const CaveRoute *r) {
    CalendarClock clock;qlcg_calendar_init(&clock,CALENDAR_REAL,2026,11,23,1);
    QlcgDollLifeResident *host=qlcg_doll_new_body(w,-1,"石工",clock.unix_ms);CHECK(host);
    host->height=1.7f;host->inventory.equipped[INV_SLOT_MAIN_HAND]=INV_ITEM_PICKAXE;
    host->inventory.equipped[INV_SLOT_OFF_HAND]=INV_ITEM_SOIL;
    host->inventory.equipped[INV_SLOT_HEAD]=INV_ITEM_HEADLAMP;
    CHECK(inventory_add_count(&host->inventory,INV_ITEM_SOIL,12)==12 && inventory_validate(&host->inventory));
    w->saved_host=qlcg_doll_ref(w,-1,host->id);
    CavePoint a=r->points[0],b=r->points[1];
    float yaw=atan2f(b.x-a.x,a.z-b.z);
    float reach=hypotf(b.x-a.x,b.z-a.z);
    float x=a.x-3*(b.x-a.x)/reach,z=a.z-3*(b.z-a.z)/reach;
    RegionData *p=sample(w,x,z);
    float h=qlcg_region_height_at(p,x-p->center_x,z-p->center_z);
    qlcg_region_free(p);
    CavePoint stops[]={{x,h+1.65f,z},{b.x,b.y+1.85f,b.z},{basement_x+11,0,basement_z}};
    p=sample(w,stops[2].x,stops[2].z);
    stops[2].y=qlcg_region_height_at(p,stops[2].x-p->center_x,stops[2].z-p->center_z)+1.65f;
    qlcg_region_free(p);
    float pitch=atan2f(a.y+1.65f-stops[0].y,3);
    float exit_yaw=atan2f(r->points[2].x-b.x,b.z-r->points[2].z);
    double day=floor(clock.unix_ms/86400000.0)*86400000.0;
    const char *names[]={"山坡工程入口","弯道与天然洞厅","封门地下室·东侧"};
    for(int i=2;i>=0;i--) {
        CavePoint s=stops[i];
        clock.unix_ms=day+43200000.0-s.x/(double)w->circumference*86400000.0;
        host->placed=true;host->wx=s.x;host->wz=s.z;host->eye_y=s.y;host->yaw=i==2?-1.5708f:i==1?exit_yaw:yaw;
        char msg[160];int used;int slot=SAVE_SLOT_MANUAL_1+i;
        bool ok=qlcg_saves_write_slot_named(w,&clock,NULL,s.x,s.y,s.z,host->yaw,i==2?-.8f:i==0?pitch:0,false,false,
                    file_id,"穿山工坊",slot,names[i],NULL,0,&used,msg,sizeof(msg));
        if(!ok)fprintf(stderr,"save %d %s\n",slot,msg);
        CHECK(ok && used==slot);
    }
}
static MacroWorld *reload(int slot_num) {
    SaveFileInfo list[12];int count=qlcg_saves_scan(list,12),i=0;
    while(i<count && strcmp(list[i].id,file_id))i++;CHECK(i<count);
    SaveSlotInfo slot;long offset,size;CHECK(qlcg_saves_load_slot(list+i,slot_num,&slot,&offset,&size));
    MacroWorld *w=qlcg_world_generate(&slot.opt);CHECK(w && qlcg_saves_restore_deltas(w,&slot,offset,size));
    QlcgDollLifeResident *host=qlcg_doll_resolve(w,w->saved_host,NULL,NULL);
    CHECK(host && inventory_equipped(&host->inventory,INV_SLOT_MAIN_HAND)==INV_ITEM_PICKAXE);return w;
}
#ifdef _WIN32
static void game_controls(void) {
    g_app.win_w=640;g_app.win_h=360;g_app.settings=settings;
    g_app.settings.render_distance=4;g_app.settings.vegetation_distance=4;
    CHECK(init_win32_gl(GetModuleHandleW(NULL),640,360));
    ShowWindow(g_app.hwnd,SW_HIDE);
    CHECK(qlcg_terrain_init(&g_app.terrain) && qlcg_atlas_init(&g_app.atlas));
    SaveFileInfo list[12];int n=qlcg_saves_scan(list,12),j=0;
    while(j<n && strcmp(list[j].id,file_id))j++;CHECK(j<n);
    for(int i=0;i<3;i++){
        CHECK(app_load_from_save_file(list+j,SAVE_SLOT_MANUAL_1+i) && app_doll_controlled(NULL));
        CHECK(inventory_equipped(&g_app.world->inventory,INV_SLOT_MAIN_HAND)==INV_ITEM_PICKAXE);
        if(i==1)CHECK(qlcg_cave_air_at(g_app.region,g_app.terrain.x,g_app.terrain.y,g_app.terrain.z)>0);
    }
    CHECK(app_load_from_save_file(list+j,SAVE_SLOT_MANUAL_1));
    CHECK(qlcg_cave_route_undo(g_app.world,1));
    app_airdrop_to_chunk((int)floorf(survey[1].x/32),(int)floorf(survey[1].z/32),true);
    g_app.screen=SCREEN_IN_GAME;g_app.esc_paused=false;
    app_input_key_down('9',false);
    TerrainRenderer *t=&g_app.terrain;CHECK(t->eng_tool==ENG_TOOL_TUNNEL);
    for(int i=0;i<3;i++){
        t->x=survey[i].x-g_app.region->center_x;t->z=survey[i].z-g_app.region->center_z;
        qlcg_region_stream_require(g_app.region,t->x,t->z);
        t->y=qlcg_region_height_at(g_app.region,t->x,t->z)+4;
        t->pitch=-1.5707963f;
        qlcg_terrain_update_aim_probe(t,g_app.region,g_app.world,&g_app.settings,false);
        CHECK(t->has_hover);
        app_input_key_down('9',false);CHECK(t->tunnel_count==i+1);
        if(i==1){app_input_key_down(QL_KEY_BACK,false);CHECK(t->tunnel_count==1);app_input_key_down('9',false);}
    }
    CHECK(t->tunnel_check==CAVE_WORK_OK);CaveRoute preview=t->tunnel_preview;
    app_input_key_down(QL_KEY_RETURN,false);
    CHECK(qlcg_cave_route_count(g_app.world)==1 && !memcmp(&preview,g_app.world->cave_works->routes,sizeof(preview)));
    CHECK(qlcg_eng_undo(g_app.region,g_app.world,0,&g_app.settings) && !qlcg_cave_route_count(g_app.world));
    app_input_key_down('1',false);CHECK(t->eng_tool==ENG_TOOL_NONE);
    app_release_world();qlcg_terrain_shutdown(t);puts("PASS playable slots and in-game planner");
}
#endif
int main(int argc,char **argv) {
    setvbuf(stdout,NULL,_IONBF,0);
    CHECK((argc==4 || (argc==5 && (!strcmp(argv[4],"verify") || !strcmp(argv[4],"--ui")))) &&
          qlcg_paths_configure(argv[1],argv[2],argv[3]));
    CHECK(qlcg_platform_mkdir("userdata") && qlcg_platform_mkdir("userdata/saves") && qlcg_platform_mkdir("cache"));
    settings=qlcg_default_settings();
    if(argc==5 && !strcmp(argv[4],"--ui")) {
#ifdef _WIN32
        WorldCreatorOptions o=qlcg_default_creator_options(PLAY_MODE_LEISURE,&settings);
        o.columns=128;o.seed=20261004;snprintf(o.world_name,sizeof(o.world_name),"穿山工坊");
        MacroWorld *w=qlcg_world_generate(&o);CHECK(w);
        CaveRoute route;CHECK(qlcg_cave_route_plan(w,survey,3,&route)==CAVE_WORK_OK);
        CHECK(qlcg_cave_route_commit(w,&route)==CAVE_WORK_OK);
        save_demo(w,&route);qlcg_world_free(w);
        game_controls();return 0;
#else
        return 2;
#endif
    }
    if(argc==5){
        MacroWorld *loaded=reload(SAVE_SLOT_MANUAL_1);
        CHECK(qlcg_cave_route_count(loaded)==1);
        passages(loaded,&loaded->cave_works->routes[0],true);
        RegionData *room=sample(loaded,basement_x,basement_z);
        check_door(room,floorf(qlcg_region_height_at(room,0,0))-6);
        printf("PASS transferred playable save, CAV1=%ld bytes\n",section_bytes(loaded));
        qlcg_region_free(room);qlcg_world_free(loaded);return 0;
    }
    WorldCreatorOptions o=qlcg_default_creator_options(PLAY_MODE_LEISURE,&settings);
    o.columns=128;o.seed=20261004;snprintf(o.world_name,sizeof(o.world_name),"穿山工坊");
    MacroWorld *w=qlcg_world_generate(&o);CHECK(w);stored_as_base(w);
    CaveRoute route;CHECK(qlcg_cave_route_plan(w,survey,3,&route)==CAVE_WORK_OK);
    passages(w,&route,false);
    long route_bytes=transactions(w,&route);
    CaveRoute steep=route;steep.points[1].y+=80;CHECK(qlcg_cave_route_commit(w,&steep)!=CAVE_WORK_OK && section_bytes(w)==0);
    CHECK(qlcg_cave_route_commit(w,&route)==CAVE_WORK_OK && section_bytes(w)==route_bytes);
    int road=w->roads?w->roads->edges_used-1:-1;CHECK(road>=0);
    RoadEdge tunnel=w->roads->edges[road];CHECK(tunnel.tunnel==0x80000000u && !tunnel.retired);
    RoadPoint first=w->roads->nodes[tunnel.a].p,last=w->roads->nodes[tunnel.b].p;
    QlcgTunnelShortcut shortcut={.id=tunnel.tunnel,.cx=(int)floor(last.x/32),.cz=(int)floor(last.z/32),.portal=0,.kind=CAVE_KIND_CIV_TUNNEL,.length=tunnel.length,.road=true};
    /* This survey crosses an open cavern with a six-metre drop. */
    QlcgCaveVisit walk;CHECK(!qlcg_cave_tunnel_path(w,(int)floor(first.x/32),(int)floor(first.z/32),&shortcut,&walk));
    passages(w,&route,true);
    CHECK(qlcg_cave_route_undo(w,1) && section_bytes(w)==0 && w->roads->edges[road].retired);
    passages(w,&route,false);
    CHECK(qlcg_cave_route_commit(w,&route)==CAVE_WORK_OK);
    RegionData *r=sample(w,basement_x,basement_z);
    CHECK(r->center_x==basement_x && r->center_z==basement_z);
    float floor=floorf(qlcg_region_height_at(r,0,0))-6;
    CavePoint point={basement_x,floor+2,basement_z};long once=0;
    for(int i=0;i<80;i++){
        CHECK(qlcg_cave_hand_edit(w,r,point,false,NULL));
        if(!i)once=section_bytes(w);
        CHECK(section_bytes(w)==once && !qlcg_cave_hand_edit(w,r,point,false,NULL));
        CHECK(qlcg_cave_hand_edit(w,r,point,true,NULL) && section_bytes(w)==route_bytes);
    }
    tool_entry(w,r);basement(w,r,floor);check_door(r,floor);
    long bytes=section_bytes(w);damaged(w,bytes);qlcg_region_free(r);
    save_demo(w,&route);qlcg_world_free(w);
    w=reload(SAVE_SLOT_MANUAL_3);CHECK(section_bytes(w)==bytes);passages(w,&route,true);
    r=sample(w,basement_x,basement_z);check_door(r,floor);back_entrance(w,r,floor);
    CHECK(qlcg_cave_route_count(w)==1);
    printf("CAV1 natural=0 route=%ld after_one_dig=%ld after_80_restores=%ld sealed_basement_and_route=%ld bytes\n",route_bytes,once,route_bytes,bytes);
    puts("PASS gallery, basement, normal tools, inventory, slots, reload and alternate entrance");
    qlcg_region_free(r);qlcg_world_free(w);
    return 0;
}
