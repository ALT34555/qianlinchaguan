#include "build_internal.h"
#include "terrain3d/terrain_settlement.h"
#include "systems/world/world_infinite.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static float ground(float wx,float wz) {
    return qlcg_region_height_at(build.region,wx-build.region->center_x,wz-build.region->center_z);
}
static bool water_tool(void) {
    return !build.mode && (build.action==B_EXPAND || build.action==B_RELEASE);
}
static float water_height(float x,float z) {
    return qlcg_region_water_at(build.region,x-build.region->center_x,z-build.region->center_z);
}
static float pick_height(float x,float z) {
    float land=ground(x,z);
    return water_tool()?fmaxf(land,water_height(x,z)):land;
}
void game_build_gesture(float zoom,float angle) {
    if(!game_build_editing() || build.dialog) return;
    QlcgParcel r=build_active_bounds();
    float span=fmaxf(1,fmaxf(r.width,r.depth)/32.f);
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
            QlcgParcel r=build_active_bounds();
            build.fx=qlcg_clampf(build.fx,(float)r.x-4,(float)r.x+r.width+4);
            build.fz=qlcg_clampf(build.fz,(float)r.z-4,(float)r.z+r.depth+4);
        }
    }
}
bool build_project(UiContext *ui,float x,float y,float z,float *sx,float *sy) {
    float a[]={x-build.eye[0],y-build.eye[1],z-build.eye[2]};
    float d=qlcg_dot3(a,build.forward);
    if(!isfinite(d) || d<.15f) return false;
    float f=build.focal/(build.view==1?build.distance:d);
    *sx=ui->win_w*.5f+f*qlcg_dot3(a,build.right);
    *sy=ui->win_h*.5f-f*qlcg_dot3(a,build.up);
    return true;
}
static void pointer_ray(UiContext *ui,float origin[3],float dir[3]) {
    float u=(ui->mouse_x-ui->win_w*.5f)/build.focal,v=(ui->win_h*.5f-ui->mouse_y)/build.focal;
    for(int i=0;i<3;i++) {
        float offset=u*build.right[i]+v*build.up[i];
        origin[i]=build.eye[i]+(build.view==1?offset*build.distance:0);
        dir[i]=build.forward[i]+(build.view==1?0:offset);
    }
}
static void pick_mounted_fixture(UiContext *ui,float *wx,float *wz) {
    if((build.mode!=BUILD_HOUSE && build.mode!=BUILD_BUY) || build.moving>=0 ||
       (build.action!=B_MOVE && build.action!=B_COPY && build.action!=B_REMOVE)) return;
    float origin[3],dir[3];
    pointer_ray(ui,origin,dir);
    int cx=(int)floorf(*wx/32),cz=(int)floorf(*wz/32);
    float nearest=fmaxf(320,build.distance*2);
    for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++) {
        int x=cx+dx,z=cz+dz;
        if(!build_contains(x,z)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,x,z);
        const RegionData *chunk=build_chunk(x,z);
        if(!lot || !chunk) continue;
        for(int i=0;i<lot->count;i++) {
            const QlcgSettlementPart *part=lot->parts+i;
            if(!(part->flags&QLCG_PART_SURFACE) || !build_part_belongs(lot,x,z,i)) continue;
            const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
            if(!item || (item->category!=QLCG_ITEM_WINDOW && !qlcg_lot_decoration_surface(item))) continue;
            float hit=build_part_ray(chunk,lot,i,origin,dir,nearest,NULL);
            if(hit>=nearest || (part->parent>=0 && build_part_ray(chunk,lot,part->parent,origin,dir,hit,NULL)<hit-.001f)) continue;
            nearest=hit;
            *wx=origin[0]+dir[0]*hit;*wz=origin[2]+dir[2]*hit;
            build.mount_pick.hit=true;build.mount_pick.selection=true;
            build.mount_pick.cx=x;build.mount_pick.cz=z;build.mount_pick.host=i;
        }
    }
}
static void pick_fixture_wall(UiContext *ui,float *wx,float *wz) {
    if((build.mode!=BUILD_HOUSE && build.mode!=BUILD_BUY) ||
       (build.action!=B_PLACE && !(build.action==B_MOVE && build.moving>=0))) return;
    const QlcgBuildingItem *fixture=qlcg_building_item_from_handle(build.model);
    const QlcgBuildingItemKind decor=qlcg_lot_decoration_surface(fixture);
    if(!fixture || (!decor && (fixture->category!=QLCG_ITEM_DOOR && fixture->category!=QLCG_ITEM_WINDOW))) return;
    const bool hanging=decor==QLCG_ITEM_PENDANT;
    const bool horizontal=hanging || decor==QLCG_ITEM_TABLE_DECOR || decor==QLCG_ITEM_FLOOR_DECOR;
    build.mount_pick.active=decor!=QLCG_ITEM_NONE;
    float origin[3],dir[3];
    pointer_ray(ui,origin,dir);
    int cx=(int)floorf(*wx/32),cz=(int)floorf(*wz/32);
    float nearest=INFINITY;
    for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++) {
        int x=cx+dx,z=cz+dz;
        if(!build_contains(x,z)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,x,z);
        RegionData *chunk=qlcg_region_chunk_at(build.region,(x-build.region->center_cx)*32.f,
                                               (z-build.region->center_cz)*32.f,NULL,NULL);
        if(!lot || !chunk) continue;
        for(int i=0;i<lot->count;i++) {
            if(!build_part_belongs(lot,x,z,i) || (x==build.move_cx && z==build.move_cz && qlcg_lot_branch_contains(lot,build.moving,i))) continue;
            const QlcgSettlementPart *wall=lot->parts+i;
            const QlcgBuildingItem *item=qlcg_building_item_from_handle(wall->model);
            if(!item) continue;
            if(hanging) {
                if(item->category!=QLCG_ITEM_ROOF && item->category!=QLCG_ITEM_FRAME) continue;
            } else if(item->category!=(horizontal?
                (decor==QLCG_ITEM_TABLE_DECOR?QLCG_ITEM_TABLE:QLCG_ITEM_ROOF):QLCG_ITEM_WALL)) continue;
            const double *lo=item->model.bounds_min,*hi=item->model.bounds_max;
            int axis=hi[2]-lo[2]>hi[0]-lo[0]?2:0,normal=2-axis;
            float xx=chunk->center_x+wall->x,zz=chunk->center_z+wall->z;
            float base,sx,sz;
            const QlcgSettlementPart *root=wall;
            while(root->parent>=0) root=lot->parts+root->parent;
            if(!qlcg_settlement_part_base(chunk,root,&base,&sx,&sz)) continue;
            base+=(wall->x-root->x)*sx+(wall->z-root->z)*sz;
            float c=cosf(wall->yaw),s=sinf(wall->yaw),ox=origin[0]-xx,oz=origin[2]-zz;
            float a[]={c*ox+s*oz,origin[1]-base-wall->y-sx*ox-sz*oz,c*oz-s*ox};
            float v[]={c*dir[0]+s*dir[2],dir[1]-sx*dir[0]-sz*dir[2],c*dir[2]-s*dir[0]};
            if(horizontal) {axis=0;normal=1;}
            if(fabsf(v[normal])<.0001f || (horizontal && v[normal]>=0)) continue;
            for(int slot=0;slot<(hanging?16:1);slot++) {
                float floor[3],ceiling[3];
                float edge;
                if(horizontal) {
                    bool exists=hanging?qlcg_lot_hanging_surface(item,slot,floor,ceiling):
                        qlcg_lot_horizontal_surface(item,floor,ceiling);
                    if(!exists) break;
                    edge=floor[1]*wall->scale;
                } else edge=(float)(v[normal]<0?hi[normal]:lo[normal])*wall->scale;
                float t=(edge-a[normal])/v[normal];
                if(t<=0 || t>=nearest) continue;
                if(decor==QLCG_ITEM_WALL_DECOR && !qlcg_lot_wall_aperture_at(lot,i,
                    origin[0]-chunk->center_x+t*dir[0],wall->y+a[1]+t*v[1],origin[2]-chunk->center_z+t*dir[2])) {
                    t=build_part_ray(chunk,lot,i,origin,dir,nearest,NULL);
                    if(t>=nearest) continue;
                }
                const float hit_axis=a[axis]+t*v[axis],hit_y=a[1]+t*v[1],hit_z=a[2]+t*v[2];
                if(horizontal) {
                    if(hit_axis<floor[0]*wall->scale || hit_axis>ceiling[0]*wall->scale ||
                       hit_z<floor[2]*wall->scale || hit_z>ceiling[2]*wall->scale) continue;
                } else if(hit_axis<lo[axis]*wall->scale || hit_axis>hi[axis]*wall->scale ||
                          hit_y<lo[1]*wall->scale || hit_y>hi[1]*wall->scale) continue;
                nearest=t;
                *wx=origin[0]+dir[0]*t;
                *wz=origin[2]+dir[2]*t;
                if(decor) {
                    build.mount_pick.hit=true;build.mount_pick.cx=x;build.mount_pick.cz=z;
                    build.mount_pick.host=i;build.mount_pick.slot=slot;build.mount_pick.height=wall->y+hit_y;
                }
            }
        }
    }
}
static bool pick_surface(UiContext *ui,float *wx,float *wz) {
    float origin[3],dir[3];
    pointer_ray(ui,origin,dir);
    float previous=0;
    for(float t=.2f;t<fmaxf(320,build.distance*2);) {
        float x=origin[0]+dir[0]*t,z=origin[2]+dir[2]*t;
        float diff=origin[1]+dir[1]*t-pick_height(x,z);
        if(isfinite(diff) && diff<=0) {
            float hi=t,lo=previous;
            for(int j=0;j<12;j++) {
                float m=(lo+hi)*.5f;
                float h=pick_height(origin[0]+dir[0]*m,origin[2]+dir[2]*m);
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
    float o[3],dir[3];
    pointer_ray(ui,o,dir);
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
        bool visible=build_project(ui,wx,pick_height(wx,wz)+.06f,wz,&bx,&by);
        if(prev && visible && (!dashed || i%2)) ui_draw_line(ui,ax,ay,bx,by,weight,color);
        prev=visible;ax=bx;ay=by;
    }
}
static void draw_parcel(UiContext *ui,QlcgParcel r,uint32_t color,float weight,bool dash) {
    float x=(float)r.x,z=(float)r.z,ex=x+r.width,ez=z+r.depth;
    ground_line(ui,x,z,ex,z,color,weight,dash);ground_line(ui,x,ez,ex,ez,color,weight,dash);
    ground_line(ui,x,z,x,ez,color,weight,dash);ground_line(ui,ex,z,ex,ez,color,weight,dash);
}
static void outline(UiContext *ui,int cx,int cz,uint32_t color,float weight,bool dash) {
    draw_parcel(ui,(QlcgParcel){cx*32,cz*32,32,32},color,weight,dash);
}

static void water_outline(UiContext *ui,MacroWorld *owner,const QlcgWaterTarget *target,
                          float x,float z,int cx,int cz,uint32_t color) {
    QlcgWaterSectionPoint points[QLCG_WATER_RIVER_POINTS];
    QlcgWaterTarget found;
    if (!qlcg_water_river_piece(owner,&target->key,0,&found,points)) {
        outline(ui,cx,cz,color,2,false);
        return;
    }
    double local_x,local_z;
    qlcg_infinite_resolve(build.world,x,z,&local_x,&local_z);
    float ox=x-(float)local_x,oz=z-(float)local_z;
    for (int i=1;i<QLCG_WATER_RIVER_POINTS;i++) {
        const QlcgWaterSectionPoint *a=points+i-1,*b=points+i;
        ground_line(ui,(float)a->left_x+ox,(float)a->left_z+oz,(float)b->left_x+ox,(float)b->left_z+oz,color,2,false);
        ground_line(ui,(float)a->right_x+ox,(float)a->right_z+oz,(float)b->right_x+ox,(float)b->right_z+oz,color,2,false);
    }
}
static void draw_grid(UiContext *ui) {
    uint32_t gold=ui_rgba(247,191,87,245);
    int cx=(int)floorf(build.fx/32),cz=(int)floorf(build.fz/32);
    int radius=qlcg_clampi((int)ceilf(build.distance/32)+2,4,26);
    for(int z=cz-radius;z<=cz+radius;z++) for(int x=cx-radius;x<=cx+radius;x++) {
        const RegionData *chunk=qlcg_region_chunk_at(build.region,(x-build.region->center_cx)*32.f,(z-build.region->center_cz)*32.f,NULL,NULL);
        if(!chunk) continue;
        float sx[4],sy[4];bool visible=true;
        for(int i=0;i<4;i++) {
            float px=32.f*(x+(i==1 || i==2)),pz=32.f*(z+(i>=2));
            float h=qlcg_region_height_at(chunk,i==1 || i==2?15.99f:-15.99f,i>=2?15.99f:-15.99f);
            visible&=build_project(ui,px,h+.12f,pz,sx+i,sy+i);
        }
        if(!visible) continue;
        if(fmaxf(fmaxf(sx[0],sx[1]),fmaxf(sx[2],sx[3]))<0 || fminf(fminf(sx[0],sx[1]),fminf(sx[2],sx[3]))>ui->win_w ||
           fmaxf(fmaxf(sy[0],sy[1]),fmaxf(sy[2],sy[3]))<0 || fminf(fminf(sy[0],sy[1]),fminf(sy[2],sy[3]))>ui->win_h) continue;
        QlcgCivTerritory t;
        if(qlcg_civ_territory_at(build.world,x,z,&t) && t.faction==build.faction) {
            int purpose=qlcg_land_purpose(t.owner,t.cx,t.cz,t.faction->id);
            uint32_t ink=build_flag_target(x,z)?gold:build_purpose_color(purpose,210);
            ui_draw_poly(ui,sx,sy,4,build_purpose_color(purpose,build.action==B_ZONE?104:54));
            for(int i=0;i<4;i++) ui_draw_line(ui,sx[i],sy[i],sx[(i+1)%4],sy[(i+1)%4],build_flag_target(x,z)?2.4f:1.2f,ink);
            const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
            for(unsigned i=0;lot && i<lot->parcel_count;i++) {
                QlcgParcel p=qlcg_parcel_world(lot->parcels[i],x,z);
                /* 仅绘制本区块内周界线段 */
                int west=x*32,north=z*32,east=west+32,south=north+32;
                float l=fmaxf(west,p.x),n=fmaxf(north,p.z),r=fminf(east,p.x+p.width),b=fminf(south,p.z+p.depth);
                uint32_t edge=ui_rgba(241,232,202,200);
                if(l==p.x) ground_line(ui,l,n,l,b,edge,1.5f,false);
                if(r==p.x+p.width) ground_line(ui,r,n,r,b,edge,1.5f,false);
                if(n==p.z) ground_line(ui,l,n,r,n,edge,1.5f,false);
                if(b==p.z+p.depth) ground_line(ui,l,b,r,b,edge,1.5f,false);
            }
        } else if(build.action==B_EXPAND && build_candidate(x,z)) outline(ui,x,z,ui_rgba(208,226,206,140),1,true);
    }
    if(build_parcel_selected()) draw_parcel(ui,build.parcel,ui_rgba(255,250,218,245),2,false);
    else outline(ui,build.cx,build.cz,ui_rgba(255,250,218,245),2,false);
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
    if(!qlcg_lot_style_available(pack,build.faction?build.faction->level:0)) return NULL;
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
    if(p.parent>=0 && qlcg_lot_mounted_item(&p)) {
        const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
        const RegionData *chunk=build_chunk(cx,cz);
        if(lot && chunk && p.parent<lot->count) {
            const QlcgSettlementPart *host=&lot->parts[p.parent];
            while(host->parent>=0) host=lot->parts+host->parent;
            float height,dx,dz;
            if(qlcg_settlement_part_base(chunk,host,&height,&dx,&dz))
                base=height+(p.x-host->x)*dx+(p.z-host->z)*dz+p.y;
        }
    }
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
    QlcgParcel r=build_active_bounds();
    double west=r.x,north=r.z,east=west+r.width,south=north+r.depth;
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
    const BuildSurface *edit=&build.surface;
    TerrainSettlementPreview preview={build.cx,build.cz,edit->part,edit->preview_revision,&edit->draft};
    qlcg_terrain_settlement_prepare_editor(tr,r,build.world,
        edit->changed && build_surface_selected()?&preview:NULL);
    float pitch=build.view==1?-1.5707f:build.view==2?-.04f:build.pitch;
    float c=cosf(build.yaw),s=sinf(build.yaw),cp=cosf(pitch),sp=sinf(pitch);
    memcpy(build.forward,(float[]){s*cp,sp,-c*cp},sizeof(build.forward));
    memcpy(build.right,(float[]){c,0,s},sizeof(build.right));
    memcpy(build.up,(float[]){-s*sp,cp,c*sp},sizeof(build.up));
    float base=ground(build.fx,build.fz);
    if (!build.mode) base=fmaxf(base,water_height(build.fx,build.fz));
    if (!isfinite(base) || base<-1e8f) base=saved[1];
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
    QlcgParcel bounds=build_active_bounds();
    tr->lot_grid_x=bounds.x;tr->lot_grid_z=bounds.z;
    tr->lot_grid_width=bounds.width;tr->lot_grid_depth=bounds.depth;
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
static void pick_appearance(UiContext *ui,bool land,float wx,float wz) {
    float origin[3],dir[3];
    pointer_ray(ui,origin,dir);
    float limit=fmaxf(320,build.distance*2);
    if(land) {
        float to_ground[]={wx-origin[0],ground(wx,wz)-origin[1],wz-origin[2]};
        limit=qlcg_dot3(to_ground,build.forward)+.02f;
    }
    build_surface_pick(origin,dir,limit);
}

typedef struct {UiContext *ui;const MacroWorld *home;double x,z;} RoadOverlay;
static void road_line(RoadPoint a,RoadPoint b,int tier,void *context) {
    RoadOverlay *c=context;
    float x=(float)(build.fx+qlcg_road_dx(c->home,c->x,a.x)),z=(float)(build.fz+a.z-c->z);
    float ex=x+(float)qlcg_road_dx(c->home,a.x,b.x),ez=z+(float)(b.z-a.z);
    if(fmaxf(x,ex)<build.fx-build.distance*2 || fminf(x,ex)>build.fx+build.distance*2 ||
       fmaxf(z,ez)<build.fz-build.distance*2 || fminf(z,ez)>build.fz+build.distance*2) return;
    ground_line(c->ui,x,z,ex,ez,tier<0?ui_rgba(226,105,86,235):tier==2?ui_rgba(246,203,94,255):ui_rgba(124,229,180,250),
        tier==1?4:2,tier<0);
    if(tier==2 || tier==-2) {
        float sx,sy;
        if(build_project(c->ui,x,ground(x,z)+.1f,z,&sx,&sy)) ui_draw_circle(c->ui,sx,sy,3,ui_rgba(248,209,100,255));
    }
}
void build_scene(UiContext *ui,bool canvas) {
    build.wall_segments=0;
    build.mount_pick.active=false;build.mount_pick.hit=false;build.mount_pick.selection=false;
    float wx=0,wz=0;
    bool picked=render_world(ui,canvas,&wx,&wz);
    if((build.grid || build.action==B_ZONE) && !build.mode && build.view!=2) draw_grid(ui);
    if(!build.mode && build.action==B_RESIZE && build_parcel_selected()) {
        QlcgParcel r=build.parcel;r.width=build.width;r.depth=build.depth;
        draw_parcel(ui,r,build_parcel_check(r,&build.parcel)?ui_rgba(117,229,168,245):ui_rgba(228,132,106,235),2,false);
    }
    if(build.mode && build.grid && build.parcel.width) draw_parcel(ui,build.parcel,ui_rgba(240,213,156,235),2,false);
    if(!build.mode && (build.road_head || build.action==B_ROAD)) {
        RoadOverlay overlay={.ui=ui};
        overlay.home=qlcg_infinite_resolve(build.world,build.fx,build.fz,&overlay.x,&overlay.z);
        if(overlay.home==build_material_owner() && overlay.home) {
            build_road_lines(road_line,&overlay);
            if(build.road_points && picked) {
                double lx,lz;
                if(qlcg_infinite_resolve(build.world,wx,wz,&lx,&lz)==overlay.home) {
                    RoadPoint a=build.path[build.road_points-1],b=qlcg_road_canonical(overlay.home,(RoadPoint){round(lx),round(lz)});
                    static struct {const MacroWorld *w;RoadPoint a,b;uint32_t claims,surface,delta;int tier;bool ok;} cached;
                    int tier=build.road_style/4;
                    if(cached.w!=overlay.home || cached.a.x!=a.x || cached.a.z!=a.z || cached.b.x!=b.x || cached.b.z!=b.z ||
                       cached.claims!=overlay.home->territory_revision || cached.surface!=overlay.home->surface_revision ||
                       cached.delta!=overlay.home->delta_version || cached.tier!=tier) {
                        cached.w=overlay.home;cached.a=a;cached.b=b;cached.tier=tier;
                        cached.claims=overlay.home->territory_revision;cached.surface=overlay.home->surface_revision;cached.delta=overlay.home->delta_version;
                        cached.ok=qlcg_road_plan_line(overlay.home,build.faction,a,b,tier);
                    }
                    road_line(a,b,cached.ok?2:-2,&overlay);
                }
            }
        }
    }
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
    if(build_surface_tool() || (build_can_edit_surface() && build.action==B_SELECT)) {
        if(ui->mouse_clicked || ui->mouse_dblclicked) {
            pick_appearance(ui,picked,wx,wz);
            if(build_surface_tool()) ui_pointer_consume(ui);
        }
        if(build_surface_tool()) return;
    }
    if(!picked) return;
    pick_mounted_fixture(ui,&wx,&wz);
    pick_fixture_wall(ui,&wx,&wz);
    int cx=(int)floorf(wx/32),cz=(int)floorf(wz/32);
    float x=wx-(cx+.5f)*32,z=wz-(cz+.5f)*32;
    if(build.mode==BUILD_TERRAIN && (ui->mouse_clicked || ui->mouse_dblclicked)) {
        float origin[3],direction[3];
        pointer_ray(ui,origin,direction);
        if(build_edit_planting(cx,cz,x,z,origin,direction)) {ui_pointer_consume(ui);return;}
    }
    const PropInstance *hover=NULL;
    if(build.mode && !build.moving_plant && build.moving<0 &&
       (build.action==B_MOVE || build.action==B_REMOVE || build.action==B_COPY) &&
       !build.mount_pick.selection &&
       (build.mode==BUILD_TERRAIN || qlcg_lot_pick(qlcg_lot_at(build.world,cx,cz),x,z,0)<0)) {
        hover=ray_plant(ui,wx,wz,&cx,&cz);
        if(hover) {x=hover->x;z=hover->z;}
    }
    if(!hover) build_target_cell(&cx,&cz,&x,&z);
    if(!build.mode) {
        QlcgCivTerritory t;
        bool own=qlcg_civ_territory_at(build.world,cx,cz,&t) && t.faction==build.faction;
        uint32_t ink=own || (build.action==B_EXPAND && build_candidate(cx,cz))?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220);
        QlcgWaterTarget target;
        MacroWorld *water=water_tool() && water_height(wx,wz)>ground(wx,wz)+.02f?
            build_water_at(wx,wz,&target):NULL;
        if (water) {
            int id=build.faction->id;
            bool valid=water==build_material_owner() && (build.action==B_EXPAND?
                qlcg_water_can_claim(water,&target,id):qlcg_water_owner(water,&target)==id);
            ink=valid?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220);
            water_outline(ui,water,&target,wx,wz,cx,cz,ink);
        } else if(build.action==B_FLAG) {
            bool same=cx==build.flag_cx && cz==build.flag_cz;
            bool valid=qlcg_flag_site_can_move(build.world,build.flag_cx,build.flag_cz,cx,cz,same?x:0,same?z:0);
            outline(ui,cx,cz,valid?ui_rgba(117,229,168,245):ui_rgba(228,132,106,220),2,false);
        } else if(build.action==B_PLACE && build.lot_type!=LOT_LAND) {
            QlcgParcel hit=build_parcel_at(cx,cz,x,z);
            QlcgParcel r=build_footprint(wx,wz);
            bool same=hit.width && hit.x==r.x && hit.z==r.z && hit.width==r.width && hit.depth==r.depth;
            bool valid=build_parcel_check(r,same?&hit:NULL);
            ink=valid?ui_rgba(117,229,168,245):ui_rgba(228,132,106,235);
            draw_parcel(ui,r,ink,2,false);
            if(r.type==LOT_PRESET) {
                const QlcgLot *preset=preset_preview(build.pack,build.seed,(int)(build.angle/90)%4);
                QlcgParcel local=qlcg_parcel_local(r,cx,cz);
                for(int i=0;preset && i<preset->count;i++) {
                    QlcgSettlementPart part=preset->parts[i];part.x+=local.x+16;part.z+=local.z+16;
                    ghost(ui,cx,cz,part,valid);
                }
            }
        } else if(build.action!=B_ROAD && build.action!=B_RESIZE) outline(ui,cx,cz,ink,2,false);
    }
    else if(build_parcel_hit(cx,cz,x,z)) {
        if(hover || build.moving_plant || (build.mode==BUILD_TERRAIN && build.prop && build.action==B_PLACE)) {
            float px=(cx+.5f)*32+x,pz=(cz+.5f)*32+z;
            float radius=hover?fmaxf(.5f,hover->scale_x*.4f):build.moving_plant?fmaxf(.5f,build.plant.scale_x*.4f):.65f;
            uint32_t ink=build.action==B_REMOVE?ui_rgba(235,110,80,245):ui_rgba(125,235,165,245);
            for(int k=0;k<24;k++) ground_line(ui,px+radius*cosf(k*.2617994f),pz+radius*sinf(k*.2617994f),
                px+radius*cosf((k+1)*.2617994f),pz+radius*sinf((k+1)*.2617994f),ink,2,false);
        } else if((build.action==B_PLACE && build.mode!=BUILD_TERRAIN) || (build.action==B_MOVE && build.moving>=0)) {
            QlcgSettlementPart p={0};bool valid=build_preview(cx,cz,x,z,&p);
            if (!valid && build.action==B_PLACE && ui->mouse_clicked && !build_line_tool(cx,cz,x,z)) {
                pick_appearance(ui,true,wx,wz);
                if (build_surface_tool()) {ui_pointer_consume(ui);return;}
            }
            ghost(ui,cx,cz,p,valid);
        } else if(build.action==B_COPY || build.action==B_REMOVE || build.action==B_MOVE) {
            const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
            int index=build_pick_lot_part(lot,cx,cz,x,z);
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
    if(brush && build_parcel_hit(cx,cz,x,z) && (ui->mouse_pressed || build.painting)) {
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
    if(build.mode && build_parcel_hit(cx,cz,x,z) && (build_line_tool(cx,cz,x,z) || (build.action==B_REMOVE && build.mode!=BUILD_TERRAIN))) {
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
