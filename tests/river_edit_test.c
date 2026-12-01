#include "systems/world/hydrology/hydrology_river.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/surface_internal.h"
#include "platform/win32/native.h"
/* 河线编辑、画线与存档回归 */
#include "app/app_state.h"
#include "systems/world/hydrology/hydrology_archive.h"
#include "systems/world/hydrology/hydrology_edit.h"
#include "systems/world/world_water_claims.h"
#include "systems/world/world_claims.h"
#include "systems/world/surface_detail.h"
#include "core/screenshot.h"
#include <assert.h>

static void constraints(void) {
    RiverVectorPoint p[5]={{0}};
    for(int k=0;k<5;k++) { p[k].x=k*20; p[k].z=0; p[k].width=3; p[k].level=100-k; }
    assert(qlcg_river_edit_validate(p,5)==RIVER_EDIT_OK);
    p[2].level=110; assert(qlcg_river_edit_validate(p,5)==RIVER_EDIT_UPHILL); p[2].level=98;
    p[2].x=10; assert(qlcg_river_edit_validate(p,5)==RIVER_EDIT_LOOP);
    p[2].x=40; p[2].z=20; p[3].x=10; p[3].z=-10;
    assert(qlcg_river_edit_validate(p,5)==RIVER_EDIT_LOOP);
    p[1].x=NAN; assert(qlcg_river_edit_validate(p,5)==RIVER_EDIT_INVALID);
    puts("PASS downhill, uphill, backtracking, self-crossing and nonfinite constraints");
}
static int source_fixture(MacroWorld *w,RiverEdit *edit) {
    int candidates=0;
    for(int i=0;i<w->cell_count&&candidates<180;i++) {
        if(!qlcg_source_candidate(w,i)) continue; candidates++;
        const SourceRiverNetwork *n=qlcg_source_network(w,i,1); assert(n);
        for(int j=n->edge_count-1;j>=0;j--) {
            const SourceRiverEdge *e=n->edges+j; int attached=0;
            for(int k=0;k<n->edge_count;k++) if(n->edges[k].target_kind==1&&n->edges[k].target==e->source) attached=1;
            if(attached) continue;
            edit->cell=i; edit->kind=RIVER_RECORD_SOURCE; edit->source=e->source; edit->count=e->count;
            for(int k=0;k<e->count;k++) {
                const RiverVectorPoint *p=e->points+k;
                edit->nodes[k]=(RiverPathPoint){p->wx,p->wz,p->arc,p->level,p->depth,p->width};
            }
            printf("source fixture cell=%d source=%d nodes=%d candidates=%d\n",i,e->source,e->count,candidates);
            return 1;
        }
    }
    return 0;
}
static void archive_roundtrip(MacroWorld *w,int main_cell,const RiverEdit *source,const char *dir) {
    RiverPathPoint before[161],after[161]; int count=qlcg_river_path(w,main_cell,before,161); assert(count>=2);
    const SourceRiverNetwork *network=qlcg_source_network(w,source->cell,1); assert(network);
    RiverBuffer baseline={0}; assert(qlcg_river_archive_get(w,RIVER_RECORD_SOURCE,source->cell,&baseline));
    unsigned char *copy=malloc(baseline.size); assert(copy); memcpy(copy,baseline.data,baseline.size); size_t size=baseline.size;
    char path[600]; snprintf(path,sizeof(path),"%s/river-archive.bin",dir);
    FILE *f=fopen(path,"wb"); assert(f&&qlcg_river_archive_write(f,w)); long bytes=ftell(f); fclose(f);
    MacroWorld staging={0}; staging.opt=w->opt; staging.columns=w->columns;
    f=fopen(path,"rb"); assert(f&&qlcg_river_archive_read(f,&staging,bytes)); fclose(f);
    MacroWorld *loaded=qlcg_world_generate_with_rivers(&w->opt,staging.river_archive); assert(loaded);
    TerrainDetailStats start=qlcg_terrain_detail_stats(loaded);
    assert(qlcg_river_path(loaded,main_cell,after,161)==count);
    assert(memcmp(before,after,(size_t)count*sizeof(*before))==0);
    const SourceRiverNetwork *restored=qlcg_source_network(loaded,source->cell,1); assert(restored);
    TerrainDetailStats end=qlcg_terrain_detail_stats(loaded);
    assert(start.node_misses==end.node_misses&&start.feature_builds==end.feature_builds);
    RiverBuffer record={0}; assert(qlcg_river_archive_get(loaded,RIVER_RECORD_SOURCE,source->cell,&record));
    assert(record.size==size&&!memcmp(record.data,copy,size));
    loaded->surface_revision++;
    assert(qlcg_river_path(loaded,main_cell,after,161)==count);
    assert(!memcmp(before,after,(size_t)count*sizeof(*before)));
    double station=0;
    assert(qlcg_river_join_station(loaded,main_cell,after[count/2].wx,after[count/2].wz,&station));
    assert(isfinite(station));
    assert(qlcg_source_network(loaded,source->cell,0));
    printf("PASS archive roundtrip, cache eviction, no terrain rebuild; archive=%ld bytes source=%zu bytes\n",bytes,size);
    f=fopen(path,"r+b"); assert(f); fseek(f,bytes-1,SEEK_SET); int ch=fgetc(f); fseek(f,bytes-1,SEEK_SET); fputc(ch^1,f); fclose(f);
    f=fopen(path,"rb"); assert(f&&!qlcg_river_archive_read(f,NULL,bytes)); fclose(f);
    f=fopen(path,"rb"); assert(f&&!qlcg_river_archive_read(f,NULL,bytes-1)); fclose(f);
    remove(path);
    puts("PASS checksum and truncated archive rejection");
    free(copy); qlcg_world_free(loaded);
}
static void slot_roundtrip(MacroWorld *w,int cell,const char *dir) {
    char previous[600]; GetCurrentDirectoryA(sizeof(previous),previous); assert(SetCurrentDirectoryA(dir));
    CalendarClock clock; qlcg_calendar_init(&clock,CALENDAR_REAL,2000,1,1,1);
    AtlasDisplayState display; qlcg_init_atlas_display(&display);
    char id[64],message[256]; int used=-1;
    assert(qlcg_saves_write_slot(w,&clock,&display,0,0,0,0,0,false,false,NULL,"river-editor-test",SAVE_SLOT_QUICK,id,sizeof(id),&used,message,sizeof(message)));
    SaveFileInfo *files=NULL; int chosen=-1;
    for(int capacity=8;chosen<0;capacity*=2) {
        SaveFileInfo *grown=realloc(files,(size_t)capacity*sizeof(*files)); assert(grown); files=grown;
        int n=qlcg_saves_scan(files,capacity); assert(n>0);
        for(int i=0;i<n;i++) if(!strcmp(files[i].id,id)) chosen=i;
        assert(chosen>=0 || (n==capacity && capacity<65536));
    }
    SaveSlotInfo slot; long offset,size; assert(qlcg_saves_load_slot(files+chosen,SAVE_SLOT_QUICK,&slot,&offset,&size));
    MacroWorld staging={0}; staging.opt=slot.opt; staging.columns=w->columns;
    assert(qlcg_saves_read_rivers(&staging,&slot,offset,size));
    RiverBuffer a={0},b={0}; assert(qlcg_river_archive_get(w,RIVER_RECORD_SOURCE,cell,&a));
    assert(qlcg_river_archive_get(&staging,RIVER_RECORD_SOURCE,cell,&b)); assert(a.size==b.size&&!memcmp(a.data,b.data,a.size));
    MacroWorld *restored=qlcg_world_generate_with_rivers(&staging.opt,staging.river_archive); assert(restored);
    struct RiverArchive *preloaded=restored->river_archive;
    assert(qlcg_saves_restore_deltas(restored,&slot,offset,size));
    assert(restored->river_archive==preloaded&&!restored->river_archive_preloaded);
    qlcg_world_free(restored);
    assert(qlcg_saves_restore_deltas(w,&slot,offset,size));
    remove(files[chosen].file_path);
    free(files); assert(SetCurrentDirectoryA(previous)); puts("PASS five-slot file persists rivers before weather");
}
/* 任意画线、修复与跨格路线校验 */
static void node(RiverEdit *e,const SurfaceFrame *f,double x,double z) {
    SurfacePoint p=qlcg_frame_coordinates(f,x,z);
    e->nodes[e->count++]=(RiverPathPoint){p.x,p.z,0,0,1,4};
}
static const SourceRiverEdge *last_craft(const SourceRiverNetwork *n) {
    if(n) for(int k=n->edge_count-1;k>=0;k--) if(n->edges[k].craft_id&&n->edges[k].craft_order==0) return n->edges+k;
    return NULL;
}
static void validate_shape(const MacroWorld *w,const RiverEdit *e) {
    RiverVectorPoint *p=calloc(e->count,sizeof(*p)); assert(p);
    SurfaceFrame f=qlcg_surface_frame(w,e->cell);
    for(int k=0;k<e->count;k++) {
        SurfacePoint q=qlcg_frame_local(&f,e->nodes[k].wx,e->nodes[k].wz);
        p[k]=(RiverVectorPoint){0}; p[k].x=q.x;p[k].z=q.z;p[k].width=4;p[k].level=e->nodes[k].level;
    }
    int status=e->count==1?0:qlcg_river_edit_validate(p,e->count);
    assert(!status); free(p);
}
static void draft_repairs(MacroWorld *w,int cell) {
    SurfaceFrame f=qlcg_surface_frame(w,cell); RiverEdit *e=calloc(1,sizeof(*e)); assert(e);
    for(int shape=0;shape<4;shape++) {
        *e=(RiverEdit){.kind=RIVER_RECORD_SOURCE,.cell=cell,.source=-1};
        node(e,&f,-400,-400); node(e,&f,400,400); node(e,&f,400,-400); node(e,&f,-400,400);
        if(shape==1) node(e,&f,-400,-400);
        if(shape==2) { e->count=3; e->nodes[2]=e->nodes[0]; }
        if(shape==3) { e->nodes[1]=e->nodes[0]; }
        assert(!qlcg_river_craft_prepare(w,e)); validate_shape(w,e);
    }
    uint32_t seed=74;
    for(int shape=0;shape<64;shape++) {
        *e=(RiverEdit){.kind=RIVER_RECORD_SOURCE,.cell=cell,.source=-1};
        for(int k=0;k<24;k++) {seed=seed*1664525u+1013904223u;double x=(int)(seed%2000)-1000;seed=seed*1664525u+1013904223u;node(e,&f,x,(int)(seed%2000)-1000);}
        assert(!qlcg_river_craft_prepare(w,e));validate_shape(w,e);
    }
    puts("PASS 64 deterministic scribbles repaired");free(e);
}
static void unchanged_main(MacroWorld *w) {
    RiverEdit *e=calloc(1,sizeof(*e)); assert(e);int checked=0,edited=0;
    for(int k=0;k<w->river_count&&checked<64;k++) {
        int cell=qlcg_world_cell_at_wxz(w,w->rivers[k].ax,w->rivers[k].az);
        if(!qlcg_river_edit_read_main(w,cell,e)) continue;
        assert(!qlcg_river_edit_main(w,e)); checked++;
        if(e->count>2) {
            RiverPathPoint before[161],after[161],restored[161]; int path_count=qlcg_river_path(w,cell,before,161);
            int middle=e->count/2;
            RiverPathPoint original=e->nodes[middle];
            e->nodes[e->count/2].wx+=.5; assert(!qlcg_river_craft_prepare(w,e));
            int status=qlcg_river_edit_main(w,e);
            if(!status) {
                edited++; assert(qlcg_river_path(w,cell,after,161)==path_count);
                for(int j=0;j<path_count;j++) if(j<middle-3||j>middle+3) {
                    assert(fabs(before[j].wx-after[j].wx)<.001&&fabs(before[j].wz-after[j].wz)<.001);
                    assert(isfinite(after[j].level)&&fabs(before[j].depth-after[j].depth)<.002);
                }
                assert(qlcg_river_edit_read_main(w,cell,e));
                e->nodes[middle].wx=original.wx;e->nodes[middle].wz=original.wz;
                assert(!qlcg_river_craft_prepare(w,e));assert(!qlcg_river_edit_main(w,e));
                assert(qlcg_river_path(w,cell,restored,161)==path_count);
                for(int j=0;j<path_count;j++) if(j<middle-3||j>middle+3) {
                    assert(fabs(after[j].wx-restored[j].wx)<.001&&fabs(after[j].wz-restored[j].wz)<.001);
                    assert(fabs(after[j].level-restored[j].level)<.002&&fabs(after[j].depth-restored[j].depth)<.002);
                }
                float natural=qlcg_sample_natural_height(w,(float)original.wx,(float)original.wz);
                RiverSurfaceSample sample={0};sample.height=natural;sample.level=-1e9f;
                qlcg_river_surface(w,(float)original.wx,(float)original.wz,natural,&sample);
                assert(sample.height<=natural+.002&&sample.height>=natural-32.002);
                if(sample.kind)assert(sample.level<=natural+.152);
            }
        }
    }
    printf("PASS original main=%d lateral edits=%d\n",checked,edited); assert(checked==64&&edited>=60); free(e);
}
static void craft_persist(MacroWorld *w,uint64_t id,int owner,const char *dir) {
    char path[600];snprintf(path,sizeof(path),"%s/crafted.bin",dir); FILE *file=fopen(path,"wb");
    assert(file&&qlcg_river_archive_write(file,w));long bytes=ftell(file);fclose(file);
    MacroWorld stage={0};stage.opt=w->opt;stage.columns=w->columns;
    file=fopen(path,"rb");assert(file&&qlcg_river_archive_read(file,&stage,bytes));fclose(file);remove(path);
    MacroWorld *loaded=qlcg_world_generate_with_rivers(&w->opt,stage.river_archive);assert(loaded);
    const SourceRiverEdge *head=last_craft(qlcg_source_network(loaded,owner,0));assert(head&&head->craft_id==id);
    RiverEdit *e=calloc(1,sizeof(*e));assert(e);
    assert(qlcg_river_craft_read(loaded,qlcg_source_network(loaded,owner,0),head->source,e));validate_shape(loaded,e);
    printf("PASS crafted save reload owner=%d pieces=%d nodes=%d bytes=%ld\n",owner,head->craft_count,e->count,bytes);
    free(e);qlcg_world_free(loaded);
}
static void drawn_route(MacroWorld *w,int cell,int crossing,const char *dir) {
    SurfaceFrame f=qlcg_surface_frame(w,cell); RiverEdit *e=calloc(1,sizeof(*e));assert(e);
    *e=(RiverEdit){.kind=RIVER_RECORD_SOURCE,.cell=cell,.source=-1};
    double span=w->circumference/w->columns;
    node(e,&f,-600,-500);node(e,&f,-100,-200);node(e,&f,crossing?span*.8:400,300);
    assert(!qlcg_river_craft_prepare(w,e)); validate_shape(w,e);
    int owner=qlcg_world_cell_at_wxz(w,(float)e->nodes[0].wx,(float)e->nodes[0].wz);
    int status=qlcg_river_craft_source(w,e,0);assert(!status);
    const SourceRiverNetwork *n=qlcg_source_network(w,owner,0);const SourceRiverEdge *head=last_craft(n);assert(head);
    uint64_t id=head->craft_id;int parts=head->craft_count;int *cells=malloc((size_t)parts*sizeof(int));assert(cells);
    memcpy(cells,head->craft_cells,(size_t)parts*sizeof(int));
    if(crossing) assert(parts>1);
    for(int j=0;j<parts;j++) {
        const SourceRiverNetwork *part=qlcg_source_network(w,cells[j],0);assert(part);
        assert(qlcg_source_candidate(w,cells[j]));
        for(int k=0;k<part->edge_count;k++) {
            const SourceRiverEdge *edge=part->edges+k;if(edge->craft_id!=id||edge->craft_order!=j)continue;
            assert(edge->count>=2);for(int v=1;v<edge->count;v++) assert(edge->points[v].level<=edge->points[v-1].level+.001);
            const RiverVectorPoint *p=edge->points+edge->count/2;
            float h=qlcg_sample_natural_height(w,(float)p->wx,(float)p->wz);
            RiverSurfaceSample water={0};water.height=h;water.level=-1e9f;
            qlcg_source_surface_mode(w,(float)p->wx,(float)p->wz,h,&water,0);
            assert(water.kind&&water.level>water.height+.02);
            if(edge->target_kind==SOURCE_TARGET_POOL) {
                RiverSource pool;qlcg_source_terminal_pool(part,edge,&pool);SurfacePoint q=qlcg_frame_coordinates(&part->frame,pool.x,pool.z);
                h=qlcg_sample_natural_height(w,(float)q.x,(float)q.z);water=(RiverSurfaceSample){0};water.height=h;water.level=-1e9f;
                qlcg_source_surface_mode(w,(float)q.x,(float)q.z,h,&water,0);assert(water.kind==WATER_KIND_LAKE);
            }
        }
    }
    assert(qlcg_river_craft_read(w,n,head->source,e));validate_shape(w,e);craft_persist(w,id,owner,dir);
    assert(!qlcg_river_craft_source(w,e,1));
    for(int j=0;j<parts;j++) {
        const SourceRiverNetwork *part=qlcg_source_network(w,cells[j],0);assert(part);
        for(int k=0;k<part->edge_count;k++)assert(part->edges[k].craft_id!=id);
    }
    printf("PASS drawn river crossing=%d pieces=%d OK\n",crossing,parts);
    free(cells);free(e);
}
static void run_craft_checks(MacroWorld *w,const char *dir) {
    unchanged_main(w);int cell=-1;
    for(int k=w->columns*8;k<w->cell_count-w->columns*8;k++) if(w->height[k]>200&&!w->water[k]&&w->river_width[k]==0&&w->river_width[k+1]==0) { cell=k;break; }
    assert(cell>=0);draft_repairs(w,cell);
    g_app.world=w;g_app.river_craft.active=true;g_app.river_craft.tool=11;
    SurfaceFrame frame=qlcg_surface_frame(w,cell);SurfacePoint a=qlcg_frame_coordinates(&frame,0,0),b=qlcg_frame_coordinates(&frame,20,20);
    app_river_craft_stroke(a.x,a.z,2,true,true);app_river_craft_stroke(b.x,b.z,2,false,false);
    assert(g_app.river_craft.draft.count==2&&!g_app.river_craft.drawing);
    g_app.river_craft=(RiverCraft){0};g_app.world=NULL;
    drawn_route(w,cell,0,dir);drawn_route(w,cell,1,dir);
    puts("PASS river craft repairs, stroke and crossing routes");
}
static void editor_commands(MacroWorld *w) {
    g_app.world=w; g_app.screen=SCREEN_IN_GAME; g_app.settings_back_to_game=true;
    w->opt.play_mode=PLAY_MODE_SURVIVAL; g_app.cheats_unlocked=false; g_app.settings_back_to_game=false;
    app_exec_chat_command("/world.river craft"); assert(!g_app.river_craft.active);
    g_app.cheats_unlocked=true; app_exec_chat_command("/world.river craft"); assert(g_app.river_craft.active);
    app_exec_chat_command("/world.river"); assert(!g_app.river_craft.active);
    w->opt.play_mode=PLAY_MODE_LEISURE; g_app.settings_back_to_game=false;
    app_exec_chat_command("/world.river craft"); assert(g_app.river_craft.active&&g_app.view_mode==VIEW_MODE_ATLAS);
    puts("PASS exact editor commands, cheat gate and exit");
}
static void editor_view(MacroWorld *w,const RiverEdit *source,const char *dir) {
    SetProcessDPIAware(); g_app.win_w=1280; g_app.win_h=720;
    assert(init_win32_gl(GetModuleHandleW(NULL),1280,720)); ShowWindow(g_app.hwnd,SW_HIDE); ui_init(&g_app.ui,1280,720);
    assert(qlcg_atlas_init(&g_app.atlas)); qlcg_init_atlas_display(&g_app.atlas.display);
    qlcg_atlas_upload_world(&g_app.atlas,w); g_app.atlas.planet_view=PLANET_VIEW_PROJECTION;
    g_app.atlas.cam_wx=source->nodes[0].wx; g_app.atlas.cam_wz=source->nodes[0].wz;
    g_app.atlas.zoom=2+logf(w->circumference/2200.0f)/logf(1.42f);
    g_app.river_craft.active=true; g_app.river_craft.draft=*source; g_app.river_craft.tool=5; g_app.river_craft.selected=0;
    for(int frame=0;frame<4;frame++) {
        glViewport(0,0,1280,720); glClearColor(.1f,.1f,.1f,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        ui_begin_frame(&g_app.ui,1280,720); game_view_atlas(&g_app.ui); ui_end_frame(&g_app.ui); glFinish();
    }
    wchar_t path[600]; swprintf(path,600,L"%hs/river-editor.png",dir);
    assert(qlcg_screenshot_png(path,1280,720)); assert(glGetError()==GL_NO_ERROR);
    ui_shutdown(&g_app.ui); qlcg_atlas_shutdown(&g_app.atlas); DestroyWindow(g_app.hwnd);
    puts("PASS river editor OpenGL view and screenshot");
}
static void river_claims(MacroWorld *w,int cell) {
    RiverMapPoint path[161];
    int count=qlcg_river_map_path(w,cell,path,161);
    assert(count>=2 && w->faction_count>0);
    QlcgWaterTarget target,next;
    QlcgWaterSectionPoint points[QLCG_WATER_RIVER_POINTS];
    double arc=(path[0].arc+path[count-1].arc)*.5;
    assert(qlcg_water_local_river(w,cell,QLCG_RIVER_STATION_MACRO,arc,&target,points));
    assert(qlcg_water_river_piece(w,&target.key,1,&next,NULL));
    assert(next.key.piece==target.key.piece+1 && !qlcg_water_same_key(&next.key,&target.key));
    double x0=target.x,x1=target.x,z0=target.z,z1=target.z;
    for (int i=0;i<QLCG_WATER_RIVER_POINTS;i++) {
        const QlcgWaterSectionPoint *p=points+i;
        x0=fmin(x0,fmin(p->left_x,p->right_x)); x1=fmax(x1,fmax(p->left_x,p->right_x));
        z0=fmin(z0,fmin(p->left_z,p->right_z)); z1=fmax(z1,fmax(p->left_z,p->right_z));
    }
    assert(x1-x0<4096 && z1-z0<4096);
    assert(qlcg_water_owner(w,&target)<0);
    for (int z=(int)floor(z0/CHUNK_SIZE);z<=(int)floor(z1/CHUNK_SIZE);z++)
        for (int x=(int)floor(x0/CHUNK_SIZE);x<=(int)floor(x1/CHUNK_SIZE);x++) {
            const QlcgChunkClaim *claim=qlcg_claims_at(w,x,z);
            assert(claim?claim->faction==0:qlcg_claims_add(w,x,z,0,QLCG_TERRITORY_CHUNK));
        }
    assert(qlcg_water_owner(w,&target)==0);
    int x=(int)floor(points[0].left_x/CHUNK_SIZE),z=(int)floor(points[0].left_z/CHUNK_SIZE);
    assert(qlcg_claims_release(w,x,z,0) && qlcg_water_owner(w,&target)<0);
    puts("PASS 32m river sections, both banks, and loss of river ownership after shore release");
}

int main(int argc,char **argv) {
    _set_error_mode(_OUT_TO_STDERR); setvbuf(stdout,NULL,_IONBF,0);
    const char *dir=argc>1?argv[1]:".";
    constraints(); g_app.settings=qlcg_default_settings();
    WorldCreatorOptions opt=qlcg_default_creator_options(PLAY_MODE_LEISURE,&g_app.settings);
    opt.macro_size_idx=0; opt.macro_scale_idx=2;
    MacroWorld *w=qlcg_world_generate(&opt); assert(w); puts("world generated");
    run_craft_checks(w,dir);
    RiverEdit *main=calloc(1,sizeof(*main)),*source=calloc(1,sizeof(*source)); assert(main&&source);
    int main_cell=-1;
    for(int i=0;i<w->river_count&&i<300;i++) {
        int cell=qlcg_world_cell_at_wxz(w,w->rivers[i].ax,w->rivers[i].az);
        if(!qlcg_river_edit_read_main(w,cell,main)) continue;
        if(main->count<3) continue;
        main->nodes[main->count/2].wx+=.5;
        if(qlcg_river_edit_main(w,main)==RIVER_EDIT_OK) { main_cell=cell; break; }
    }
    assert(main_cell>=0); printf("PASS editable main river cell=%d\n",main_cell);
    double level=main->nodes[1].level; main->nodes[1].level=main->nodes[0].level+10;
    assert(qlcg_river_edit_main(w,main)==RIVER_EDIT_UPHILL); main->nodes[1].level=level;
    assert(source_fixture(w,source)); archive_roundtrip(w,main_cell,source,dir);
    int count=qlcg_source_network(w,source->cell,1)->source_count;
    assert(qlcg_river_edit_source(w,source,1)==RIVER_EDIT_OK);
    assert(qlcg_source_network(w,source->cell,0)->source_count==count-1);
    int route_count=source->count; source->count=1; source->source=-1;
    assert(qlcg_river_edit_source(w,source,0)==RIVER_EDIT_OK);
    assert(qlcg_source_network(w,source->cell,0)->source_count==count);
    source->source=count-1; source->count=route_count;
    int route_status=qlcg_river_edit_source(w,source,0); printf("recreate route status=%d\n",route_status); assert(route_status==RIVER_EDIT_OK);
    RiverBuffer stable={0}; assert(qlcg_river_archive_get(w,RIVER_RECORD_SOURCE,source->cell,&stable));
    unsigned char *stable_copy=malloc(stable.size); assert(stable_copy); memcpy(stable_copy,stable.data,stable.size);
    source->nodes[1].level=source->nodes[0].level+10;
    assert(qlcg_river_edit_source(w,source,0)==RIVER_EDIT_UPHILL);
    assert(qlcg_source_network(w,source->cell,0)->source_count==count);
    RiverBuffer unchanged={0}; assert(qlcg_river_archive_get(w,RIVER_RECORD_SOURCE,source->cell,&unchanged));
    assert(stable.size==unchanged.size&&!memcmp(stable_copy,unchanged.data,stable.size)); free(stable_copy);
    SourceRiverNetwork *graph=(SourceRiverNetwork *)qlcg_source_network(w,source->cell,0);
    if(graph->edge_count>0) {
        int previous_kind=graph->edges[0].target_kind,previous_target=graph->edges[0].target;
        graph->edges[0].target_kind=1; graph->edges[0].target=source->source;
        assert(qlcg_river_edit_source(w,source,1)==RIVER_EDIT_ATTACHED);
        graph->edges[0].target_kind=previous_kind; graph->edges[0].target=previous_target;
    }
    puts("PASS source deletion, creation, route editing and rejected edit preserves world");
    slot_roundtrip(w,source->cell,dir); editor_commands(w);
    if(argc>2&&!strcmp(argv[2],"--ui")) editor_view(w,source,dir);
    river_claims(w,main_cell);
    free(main); free(source); g_app.world=NULL; qlcg_world_free(w);
    puts("ALL RIVER EDIT TESTS PASSED"); return 0;
}
