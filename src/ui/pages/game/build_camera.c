#include "build_internal.h"
#include "terrain3d/terrain_settlement.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static float ground(float wx,float wz) {
    return qlcg_region_height_at(build.region,wx-build.region->center_x,wz-build.region->center_z);
}
void game_build_gesture(float zoom,float angle) {
    if(!game_build_editing() || build.dialog) return;
    const QlcgLot *lot=build_lot();
    int span=build.mode && lot?1+(int)fmaxf(lot->extra_x,lot->extra_z):1;
    build.distance=qlcg_clampf(build.distance*zoom,build.mode?6:48,build.mode?45.f*span:720.f);
    build.yaw+=angle;
}
void build_camera(UiContext *ui,bool canvas) {
    double now=qlcg_time_ms();
    float dt=(float)fmin(.08,fmax(0,(now-build.last_time)*.001));
    build.last_time=now;
    float c=cosf(build.yaw),s=sinf(build.yaw),v=dt*build.distance*.8f;
    float side=v*(qlcg_platform_key_down('D')-qlcg_platform_key_down('A'));
    float ahead=v*(qlcg_platform_key_down('W')-qlcg_platform_key_down('S'));
    build.yaw+=dt*1.45f*(qlcg_platform_key_down('E')-qlcg_platform_key_down('Q'));
    if(canvas) {
        float dx=(float)(ui->mouse_x-build.last_x),dy=(float)(ui->mouse_y-build.last_y);
        if(ui->right_down) {
            build.yaw+=dx*.007f;build.pitch=qlcg_clampf(build.pitch-dy*.006f,-1.5359f,-.2618f);build.view=0;
        }
        if(qlcg_platform_key_down(4) || (ui->pointer_touch && ui->mouse_down && !ui->mouse_pressed && !build.area_drag && !build.painting)) {
            float scale=build.distance/(float)ui->win_h;
            side-=dx*scale;ahead+=dy*scale;
        }
        if(ui->wheel_delta) game_build_gesture(powf(.83f,ui->wheel_delta/120.f),0);
    }
    build.last_x=ui->mouse_x;build.last_y=ui->mouse_y;
    build.fx+=c*side+s*ahead;build.fz+=s*side-c*ahead;
    if(build.mode) {
        const QlcgLot *lot=build_lot();
        if(lot) {
            float x=(build.cx-lot->offset_x)*32.f,z=(build.cz-lot->offset_z)*32.f;
            build.fx=qlcg_clampf(build.fx,x-4,x+(lot->extra_x+1)*32+4);
            build.fz=qlcg_clampf(build.fz,z-4,z+(lot->extra_z+1)*32+4);
        }
    }
}
static bool project(UiContext *ui,float x,float y,float z,float *sx,float *sy) {
    float a[]={x-build.eye[0],y-build.eye[1],z-build.eye[2]};
    float d=qlcg_dot3(a,build.forward);
    if(!isfinite(d) || d<.15f) return false;
    float f=build.focal/(build.view==1?build.distance:d);
    *sx=ui->win_w*.5f+f*qlcg_dot3(a,build.right);
    *sy=ui->win_h*.5f-f*qlcg_dot3(a,build.up);
    return true;
}
static bool pick_surface(UiContext *ui,float *wx,float *wz) {
    float u=(ui->mouse_x-ui->win_w*.5f)/build.focal,v=(ui->win_h*.5f-ui->mouse_y)/build.focal;
    float origin[3],dir[3];
    for(int i=0;i<3;i++) {
        float offset=u*build.right[i]+v*build.up[i];
        origin[i]=build.eye[i]+(build.view==1?offset*build.distance:0);
        dir[i]=build.forward[i]+(build.view==1?0:offset);
    }
    float previous=0;
    for(float t=.2f;t<fmaxf(320,build.distance*2);) {
        float x=origin[0]+dir[0]*t,z=origin[2]+dir[2]*t;
        float diff=origin[1]+dir[1]*t-ground(x,z);
        if(isfinite(diff) && diff<=0) {
            float hi=t,lo=previous;
            for(int j=0;j<12;j++) {
                float m=(lo+hi)*.5f;
                float h=ground(origin[0]+dir[0]*m,origin[2]+dir[2]*m);
                if(origin[1]+dir[1]*m>h) lo=m;else hi=m;
            }
            *wx=origin[0]+dir[0]*hi;*wz=origin[2]+dir[2]*hi;return true;
        }
        previous=t;t+=isfinite(diff)?qlcg_clampf(diff*.42f,.30f,5):3;
    }
    return false;
}
/* 沿光标射线选取地面前方的树冠。 */
static const PropInstance *ray_plant(UiContext *ui,float wx,float wz,int *cx,int *cz) {
    float y=ground(wx,wz);
    if(!isfinite(y)) return NULL;
    float u=(ui->mouse_x-ui->win_w*.5f)/build.focal,v=(ui->win_h*.5f-ui->mouse_y)/build.focal;
    float o[3],dir[3];
    for(int i=0;i<3;i++) {
        float offset=u*build.right[i]+v*build.up[i];
        o[i]=build.eye[i]+(build.view==1?offset*build.distance:0);
        dir[i]=build.forward[i]+(build.view==1?0:offset);
    }
    float best=(wx-o[0])*build.forward[0]+(y-o[1])*build.forward[1]+(wz-o[2])*build.forward[2]+.2f;
    const PropInstance *picked=NULL;
    const QlcgLot *lot=build_lot();
    if(!lot) return NULL;
    int west=build.cx-lot->offset_x,north=build.cz-lot->offset_z;
    RegionStream *stream=build.region->stream;
    for(int i=0;i<stream->count;i++) {
        const RegionData *c=stream->slots[stream->active[i]].data;
        if(!c || !c->tree_count || c->center_cx<west || c->center_cx>west+lot->extra_x ||
           c->center_cz<north || c->center_cz>north+lot->extra_z) continue;
        for(int j=0;j<c->tree_count;j++) {
            const PropInstance *p=c->trees+j;
            float rx=fmaxf(.3f,p->scale_x*.38f),ry=fmaxf(.3f,p->scale_y*.5f);
            float sx=(o[0]-c->center_x-p->x)/rx,sz=(o[2]-c->center_z-p->z)/rx;
            float sy=(o[1]-p->y-ry)/ry,dx=dir[0]/rx,dz=dir[2]/rx,dy=dir[1]/ry;
            float a=dx*dx+dy*dy+dz*dz,b=sx*dx+sy*dy+sz*dz,disc=b*b-a*(sx*sx+sy*sy+sz*sz-1);
            if(disc<0) continue;
            float t=(-b-sqrtf(disc))/a;
            if(t<0 || t>=best) continue;
            if(!build_contains(c->center_cx,c->center_cz)) break;
            picked=p;best=t;*cx=c->center_cx;*cz=c->center_cz;
        }
    }
    return picked;
}
static void ground_line(UiContext *ui,float x,float z,float ex,float ez,uint32_t color,float weight,bool dashed) {
    int n=(int)ceilf(hypotf(ex-x,ez-z)/2);
    float ax=0,ay=0;
    bool prev=false;
    for(int i=0;i<=n;i++) {
        float t=n?(float)i/n:0,wx=x+(ex-x)*t,wz=z+(ez-z)*t,bx=0,by=0;
        bool visible=project(ui,wx,ground(wx,wz)+.06f,wz,&bx,&by);
        if(prev && visible && (!dashed || i%2)) ui_draw_line(ui,ax,ay,bx,by,weight,color);
        prev=visible;ax=bx;ay=by;
    }
}
static void rectangle(UiContext *ui,int cx,int cz,int width,int depth,uint32_t color,float weight,bool dash) {
    float x=cx*32.f,z=cz*32.f;
    float ex=x+width*32,ez=z+depth*32;
    ground_line(ui,x,z,ex,z,color,weight,dash);ground_line(ui,x,ez,ex,ez,color,weight,dash);
    ground_line(ui,x,z,x,ez,color,weight,dash);ground_line(ui,ex,z,ex,ez,color,weight,dash);
}
static void outline(UiContext *ui,int cx,int cz,uint32_t color,float weight,bool dash) {
    rectangle(ui,cx,cz,1,1,color,weight,dash);
}
static void draw_grid(UiContext *ui) {
    uint32_t gold=ui_rgba(247,191,87,245),teal=ui_rgba(93,208,175,220);
    if(!build.mode) {
        int cx=(int)floorf(build.fx/32),cz=(int)floorf(build.fz/32);
        for(int z=cz-4;z<=cz+4;z++) for(int x=cx-4;x<=cx+4;x++) {
            QlcgCivTerritory t;
            if(qlcg_civ_territory_at(build.world,x,z,&t) && t.faction==build.faction)
                outline(ui,x,z,build_flag_target(x,z)?gold:teal,build_flag_target(x,z)?3:1.6f,false);
            else if(build_candidate(x,z)) outline(ui,x,z,ui_rgba(208,226,206,140),1,true);
        }
        const QlcgLot *lot=build_lot();
        rectangle(ui,build.cx-(lot?lot->offset_x:0),build.cz-(lot?lot->offset_z:0),
                  lot?1+lot->extra_x:1,lot?1+lot->extra_z:1,ui_rgba(255,250,218,245),2,false);
    }
}

enum { GHOST_MESHES=32 };
typedef struct {
    const LpGeometry *geometry;
    GLuint vao,vertices,indices;
    unsigned used;
} GhostMesh;

static struct {
    GLuint program;
    GhostMesh meshes[GHOST_MESHES];
    unsigned serial;
    bool preset_ready;
    int pack,turn;
    uint32_t seed;
    QlcgLot preset;
} preview;

static void ghost_mesh_free(GhostMesh *mesh) {
    qlcg_gl_delete_vertex_arrays(1,&mesh->vao);
    GLuint buffers[2]={mesh->vertices,mesh->indices};
    qlcg_gl_delete_buffers(2,buffers);
    *mesh=(GhostMesh){0};
}

void build_preview_release(void) {
    for (int i=0;i<GHOST_MESHES;i++) ghost_mesh_free(preview.meshes+i);
    qlcg_gl_delete_program(preview.program);
    free(preview.preset.parts);
    memset(&preview,0,sizeof(preview));
}

static GhostMesh *ghost_mesh(const LpGeometry *geometry) {
    GhostMesh *slot=preview.meshes;
    for (int i=0;i<GHOST_MESHES;i++) {
        GhostMesh *p=preview.meshes+i;
        if (p->geometry==geometry) {
            p->used=++preview.serial;
            return p;
        }
        if (p->used<slot->used) slot=p;
    }
    if (slot->vao) ghost_mesh_free(slot);
    glGenVertexArrays(1,&slot->vao);
    glGenBuffers(1,&slot->vertices);
    glGenBuffers(1,&slot->indices);
    glBindVertexArray(slot->vao);
    glBindBuffer(GL_ARRAY_BUFFER,slot->vertices);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)geometry->vertex_count*3*sizeof(float),geometry->positions,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,NULL);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,slot->indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,(GLsizeiptr)geometry->index_count*sizeof(uint32_t),geometry->indices,GL_STATIC_DRAW);
    slot->geometry=geometry;slot->used=++preview.serial;
    return slot;
}

static const QlcgLot *preset_preview(int pack,uint32_t seed,int turn) {
    if (!preview.preset_ready || preview.pack!=pack || preview.seed!=seed || preview.turn!=turn) {
        free(preview.preset.parts);
        preview.preset=(QlcgLot){0};
        preview.preset_ready=qlcg_lot_preset(&preview.preset,pack,seed,turn);
        preview.pack=pack;preview.seed=seed;preview.turn=turn;
    }
    return preview.preset_ready?&preview.preset:NULL;
}

static void ghost(UiContext *ui,int cx,int cz,QlcgSettlementPart p,bool valid) {
    if (!qlcg_extra_load(p.model)) return;
    const QlcgBuildingModel *m=qlcg_lot_model(p.model);
    if (!m || !m->geometry || !m->geometry->index_count) return;
    float wx=(cx+.5f)*CHUNK_SIZE+p.x,wz=(cz+.5f)*CHUNK_SIZE+p.z;
    float base=ground(wx,wz)+p.y;
    if (!isfinite(base)) return;
    if (!preview.program) {
        static const char *vs=
            "layout(location=0) in vec3 aPosition;\n"
            "uniform vec3 uOffset,uForward,uRight,uUp;\n"
            "uniform vec2 uPixels,uYaw;\n"
            "uniform float uScale,uOrtho;\n"
            "void main(){\n"
            " vec3 v=vec3(uYaw.x*aPosition.x-uYaw.y*aPosition.z,aPosition.y,uYaw.y*aPosition.x+uYaw.x*aPosition.z);\n"
            " vec3 p=uOffset+v*uScale;\n"
            " float d=dot(p,uForward), w=uOrtho>0.0?uOrtho:d;\n"
            " gl_Position=vec4(dot(p,uRight)*uPixels.x,dot(p,uUp)*uPixels.y,d<0.15?-2.0*w:w-0.3,w);\n"
            "}\n";
        static const char *fs=
            "uniform vec4 uColor;out vec4 outColor;void main(){outColor=uColor;}\n";
        preview.program=qlcg_gl_compile_program(vs,fs);
        if (!preview.program) return;
    }
    ui_flush(ui);
    GLuint program=preview.program;
    const GhostMesh *mesh=ghost_mesh(m->geometry);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);
    glUseProgram(program);
    glUniform3f(qlcg_gl_uniform(program,"uOffset"),wx-build.eye[0],base-build.eye[1],wz-build.eye[2]);
    glUniform3fv(qlcg_gl_uniform(program,"uForward"),1,build.forward);
    glUniform3fv(qlcg_gl_uniform(program,"uRight"),1,build.right);
    glUniform3fv(qlcg_gl_uniform(program,"uUp"),1,build.up);
    glUniform2f(qlcg_gl_uniform(program,"uPixels"),2*build.focal/ui->win_w,2*build.focal/ui->win_h);
    glUniform2f(qlcg_gl_uniform(program,"uYaw"),cosf(p.yaw),sinf(p.yaw));
    glUniform1f(qlcg_gl_uniform(program,"uScale"),p.scale);
    glUniform1f(qlcg_gl_uniform(program,"uOrtho"),build.view==1?build.distance:0);
    glUniform4f(qlcg_gl_uniform(program,"uColor"),valid?98.f/255:230.f/255,valid?223.f/255:90.f/255,
        valid?172.f/255:66.f/255,valid?115.f/255:136.f/255);
    glBindVertexArray(mesh->vao);
    glDrawElements(GL_TRIANGLES,m->geometry->index_count,GL_UNSIGNED_INT,0);
    glDisable(GL_CULL_FACE);
}
static TerrainEditArea build_brush_area(const QlcgLot *lot,float wx,float wz) {
    TerrainEditArea area={0};
    if (!lot || build.mode!=BUILD_TERRAIN || build.action!=B_PLACE || build.prop ||
        !build_contains((int)floorf(wx/CHUNK_SIZE),(int)floorf(wz/CHUNK_SIZE))) return area;
    double west=(build.cx-lot->offset_x)*(double)CHUNK_SIZE,north=(build.cz-lot->offset_z)*(double)CHUNK_SIZE;
    double east=west+(lot->extra_x+1)*CHUNK_SIZE,south=north+(lot->extra_z+1)*CHUNK_SIZE;
    if (build.brush_tool==LOT_FLAT)
        return (TerrainEditArea){.shape=TERRAIN_EDIT_BOX,.x0=west,.z0=north,.x1=east,.z1=south};
    area.clipped=true;
    memcpy(area.limits,(double[]){west,north,east,south},sizeof(area.limits));
    area.x1=wx;
    area.z1=wz;
    if (build.brush_tool==LOT_RECT) {
        if (!build.has_start) return area;
        area.shape=TERRAIN_EDIT_BOX;
        area.x0=(build.start_cx+.5)*CHUNK_SIZE+build.start_x;
        area.z0=(build.start_cz+.5)*CHUNK_SIZE+build.start_z;
    } else if (build.square) {
        area.shape=TERRAIN_EDIT_BOX;
        area.x0=wx-build.brush;
        area.z0=wz-build.brush;
        area.x1=wx+build.brush;
        area.z1=wz+build.brush;
    } else {
        area.shape=TERRAIN_EDIT_ROUND;
        area.x0=wx;
        area.z0=wz;
        area.radius=build.brush;
    }
    return area;
}

static bool render_world(UiContext *ui,bool canvas,float *wx,float *wz) {
    RegionData *r=build.region;TerrainRenderer *tr=&g_app.terrain;
    float saved[]={tr->x,tr->y,tr->z,tr->yaw,tr->pitch,tr->cam_shake};
    int season=tr->plant_season;bool force=build.world->plant_season_forced;
    GameSettings settings=g_app.settings;settings.camera_view=CAMERA_FIRST_PERSON;settings.fov=52;
    settings.decorative_clouds=false;settings.weather_atmosphere=false;settings.particles=false;settings.natural_physics=false;
    float rain=tr->rain_override,wind=tr->wind_strength;
    double weather_time=tr->weather_unix_ms;
    bool paused=tr->dolls_paused;
    tr->rain_override=tr->wind_strength=0;tr->build_camera=true;
    tr->x=build.fx-r->center_x;tr->z=build.fz-r->center_z;tr->yaw=build.yaw;tr->cam_shake=0;
    if(build.season>=0) {build.world->plant_season_forced=true;tr->plant_season=build.season;}
    int overview=(int)ceilf(build.distance/32)+2;
    settings.render_distance=qlcg_clampi(overview,settings.render_distance,MAX_RENDER_DISTANCE);
    qlcg_terrain_prepare_frame(tr,r,&settings);
    qlcg_terrain_settlement_prepare_editor(tr,r,build.world);
    float pitch=build.view==1?-1.5707f:build.view==2?-.04f:build.pitch;
    float c=cosf(build.yaw),s=sinf(build.yaw),cp=cosf(pitch),sp=sinf(pitch);
    memcpy(build.forward,(float[]){s*cp,sp,-c*cp},sizeof(build.forward));
    memcpy(build.right,(float[]){c,0,s},sizeof(build.right));
    memcpy(build.up,(float[]){-s*sp,cp,c*sp},sizeof(build.up));
    float base=ground(build.fx,build.fz);if(!isfinite(base)) base=saved[1];
    float distance=build.view==2?0:build.distance;
    if(!build.mode && build.view==0 && build.entered_ms>0 && !ui->reduce_motion) {
        float t=qlcg_clampf((float)((qlcg_time_ms()-build.entered_ms)/450.0),0,1);
        distance=qlcg_lerpf(9,distance,t*t*(3-2*t));
    }
    build.eye[0]=build.fx-distance*build.forward[0];build.eye[2]=build.fz-distance*build.forward[2];
    build.eye[1]=base-distance*sp+(build.view==2?1.65f:0);
    build.focal=ui->win_h*.5f/tanf(26*.01745329252f);
    tr->x=build.eye[0]-r->center_x;tr->y=build.eye[1];tr->z=build.eye[2]-r->center_z;tr->pitch=pitch;
    const QlcgLot *lot=build_lot();
    tr->lot_grid_cx=build.cx-(lot?lot->offset_x:0);tr->lot_grid_cz=build.cz-(lot?lot->offset_z:0);
    tr->lot_grid_width=lot?1+lot->extra_x:1;tr->lot_grid_depth=lot?1+lot->extra_z:1;
    tr->lot_grid_detail=build.mode && build.grid && build.view!=2?(build.mode==BUILD_BUY || build.distance<22?2:1):0;
    tr->build_ortho=build.view==1?distance:0;tr->dolls_paused=true;
    bool picked=canvas && !build.dialog && build.view!=2 && pick_surface(ui,wx,wz);
    TerrainEditArea edit_area=picked?build_brush_area(lot,*wx,*wz):(TerrainEditArea){0};
    tr->build_edit_area=&edit_area;
    CalendarClock clock=g_app.clock;
    if(build.day) clock.unix_ms+=43200000;
    ui_flush(ui);
    qlcg_terrain_render(tr,r,build.world,&clock,g_app.snap.utc_offset_min,&settings,ui->win_w,ui->win_h);
    tr->build_edit_area=NULL;
    tr->build_camera=false;tr->build_ortho=0;tr->rain_override=rain;tr->wind_strength=wind;tr->dolls_paused=paused;
    tr->weather_unix_ms=weather_time;
    tr->x=saved[0];tr->y=saved[1];tr->z=saved[2];tr->yaw=saved[3];tr->pitch=saved[4];tr->cam_shake=saved[5];
    tr->plant_season=season;build.world->plant_season_forced=force;
    return picked;
}
void build_scene(UiContext *ui,bool canvas) {
    build.wall_segments=0;
    float wx,wz;
    bool picked=render_world(ui,canvas,&wx,&wz);
    if(build.grid && !build.mode && build.view!=2) draw_grid(ui);
    if(build.dialog) return;
    bool brush=build.mode==BUILD_TERRAIN && build.action==B_PLACE && !build.prop &&
        build.brush_tool!=LOT_FLAT && build.brush_tool!=LOT_RECT;
    if(build.painting && (!canvas || !brush || !ui->mouse_down || build.view==2)) {
        build_stroke_end();
        if(!ui->mouse_down) return;
    }
    if(!canvas || build.view==2) {
        if(!ui->mouse_down) {if(build.area_drag) build.has_start=false;build.area_drag=false;}
        return;
    }
    if(!picked) return;
    int cx=(int)floorf(wx/32),cz=(int)floorf(wz/32);
    float x=wx-(cx+.5f)*32,z=wz-(cz+.5f)*32;
    const PropInstance *hover=NULL;
    if(build.mode && !build.moving_plant && build.moving<0 &&
       (build.action==B_MOVE || build.action==B_REMOVE || build.action==B_COPY) &&
       (build.mode==BUILD_TERRAIN || qlcg_lot_pick(qlcg_lot_at(build.world,cx,cz),x,z,0)<0)) {
        hover=ray_plant(ui,wx,wz,&cx,&cz);
        if(hover) {x=hover->x;z=hover->z;}
    }
    if(!hover) build_target_cell(&cx,&cz,&x,&z);
    if(!build.mode) {
        QlcgCivTerritory t;
        bool own=qlcg_civ_territory_at(build.world,cx,cz,&t) && t.faction==build.faction;
        uint32_t ink=own || (build.action==B_EXPAND && build_candidate(cx,cz))?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220);
        if(build.action==B_FLAG) {
            bool same=cx==build.flag_cx && cz==build.flag_cz;
            bool valid=qlcg_flag_site_can_move(build.world,build.flag_cx,build.flag_cz,cx,cz,same?x:0,same?z:0);
            outline(ui,cx,cz,valid?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220),2,false);
        } else if(build.action==B_PLACE && build.lot_type==LOT_CUSTOM) {
            const QlcgLot *old=qlcg_lot_at(build.world,cx,cz);
            ink=build_area_available(cx,cz,build.width,build.depth)?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220);
            rectangle(ui,cx-(old?old->offset_x:0),cz-(old?old->offset_z:0),build.width,build.depth,ink,2,false);
        } else outline(ui,cx,cz,ink,2,false);
        if(build.action==B_PLACE && own) {
            float sx[4],sy[4];bool visible=true;
            for(int i=0;i<4;i++) {
                float px=(cx+(i==1 || i==2))*32.f,pz=(cz+(i>=2))*32.f;
                visible&=project(ui,px,ground(px,pz)+.15f,pz,sx+i,sy+i);
            }
            if(visible) ui_draw_poly(ui,sx,sy,4,ui_rgba(118,210,160,50));
            if(build.lot_type==LOT_PRESET) {
                const QlcgLot *preset=preset_preview(build.pack,build.seed,(int)(build.angle/90)%4);
                if (preset) for (int i=0;i<preset->count;i++) ghost(ui,cx,cz,preset->parts[i],true);
            }
        }
    }
    else if(build_contains(cx,cz)) {
        if(hover || build.moving_plant || (build.mode==BUILD_TERRAIN && build.prop && build.action==B_PLACE)) {
            float px=(cx+.5f)*32+x,pz=(cz+.5f)*32+z;
            float radius=hover?fmaxf(.5f,hover->scale_x*.4f):build.moving_plant?fmaxf(.5f,build.plant.scale_x*.4f):.65f;
            uint32_t ink=build.action==B_REMOVE?ui_rgba(235,110,80,245):ui_rgba(125,235,165,245);
            for(int k=0;k<24;k++) ground_line(ui,px+radius*cosf(k*.2617994f),pz+radius*sinf(k*.2617994f),
                px+radius*cosf((k+1)*.2617994f),pz+radius*sinf((k+1)*.2617994f),ink,2,false);
        } else if((build.action==B_PLACE && build.mode!=BUILD_TERRAIN) || (build.action==B_MOVE && build.moving>=0)) {
            QlcgSettlementPart p={0};bool valid=build_preview(cx,cz,x,z,&p);ghost(ui,cx,cz,p,valid);
        } else if(build.action==B_COPY || build.action==B_REMOVE || build.action==B_MOVE) {
            const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);int index=qlcg_lot_pick(lot,x,z,0);
            if(index>=0) ghost(ui,cx,cz,lot->parts[index],build.action!=B_REMOVE);
        }
        bool terrain_rect=build.mode==BUILD_TERRAIN && !build.prop && build.action==B_PLACE && build.brush_tool==LOT_RECT;
        if(!terrain_rect && (build.has_start || (build.area_drag && build.action==B_REMOVE))) {
            float ax=(build.start_cx+.5f)*32+build.start_x,az=(build.start_cz+.5f)*32+build.start_z;
            uint32_t ink=ui_rgba(246,207,111,230);
            if(build.mode==BUILD_TERRAIN || build.action==B_REMOVE) {
                ground_line(ui,ax,az,wx,az,ink,2,false);ground_line(ui,wx,az,wx,wz,ink,2,false);
                ground_line(ui,wx,wz,ax,wz,ink,2,false);ground_line(ui,ax,wz,ax,az,ink,2,false);
            } else {
                float step_x,step_z;
                build.wall_segments=build_wall_steps(cx,cz,x,z,&step_x,&step_z);
                ground_line(ui,ax,az,ax+step_x*build.wall_segments,az+step_z*build.wall_segments,ink,2,false);
            }
        }
    }
    if(brush && build_contains(cx,cz) && (ui->mouse_pressed || build.painting)) {
        if(!build.painting) {
            build.painting=true;build.paint_x=wx;build.paint_z=wz;
            build_landscape(cx,cz,x,z);
        } else {
            float dx=wx-build.paint_x,dz=wz-build.paint_z,length=hypotf(dx,dz);
            float spacing=fmaxf(1.f,build.brush*.5f);
            if(length>=spacing) {
                int steps=qlcg_clampi((int)(length/spacing),1,32);
                for(int i=1;i<=steps;i++) {
                    float px=build.paint_x+dx*i/steps,pz=build.paint_z+dz*i/steps;
                    int xx=(int)floorf(px/32),zz=(int)floorf(pz/32);
                    if(build_contains(xx,zz)) build_landscape(xx,zz,px-(xx+.5f)*32,pz-(zz+.5f)*32);
                }
                build.paint_x=wx;build.paint_z=wz;
            }
        }
        return;
    }
    if(build.mode && build_contains(cx,cz) && (build_line_tool() || (build.action==B_REMOVE && build.mode!=BUILD_TERRAIN))) {
        if(ui->mouse_pressed && !build.area_drag) {
            build.press_x=ui->mouse_x;build.press_y=ui->mouse_y;
            if(build.action==B_REMOVE) {
                build.start_cx=cx;build.start_cz=cz;build.start_x=x;build.start_z=z;build.area_drag=true;
            } else if(!build.has_start) {
                build_click(cx,cz,x,z,false);build.area_drag=true;
            } else if(!ui->pointer_touch) {
                build_click(cx,cz,x,z,false);ui_pointer_consume(ui);return;
            }
        }
        if(build.area_drag) {
            if(!ui->mouse_down) {
                bool moved=hypotf((float)(ui->mouse_x-build.press_x),(float)(ui->mouse_y-build.press_y))>5*ui->met.size;
                if(moved && build.action==B_REMOVE) build_remove_area(cx,cz,x,z);
                else if(moved || build.action==B_REMOVE) build_click(cx,cz,x,z,false);
                build.area_drag=false;
            }
            return;
        }
    } else if(build.area_drag && !ui->mouse_down) {build.area_drag=false;build.has_start=false;return;}
    if(ui->mouse_clicked || ui->mouse_dblclicked) {
        build_click(cx,cz,x,z,ui->mouse_dblclicked || ui->touch_double_tap);
        ui_pointer_consume(ui);
    }
}
