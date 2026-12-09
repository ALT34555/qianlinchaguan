#include "build_workspace.h"
#include "core/mesh_ray.h"
#include "systems/world/surface/surface_stream.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int level,frame; bool roof,wall,in_room; } LayerPart;
typedef struct {
    int cx,cz,count;
    const QlcgLot *lot;
    LayerPart *parts;
    uint8_t *hidden;
    uint32_t mask_revision;
    bool room_visible;
} LayerCell;
typedef struct { LayerCell *cell; int index; float bottom,top; } LayerFrame;

static struct {
    const MacroWorld *world;
    QlcgParcel bounds;
    uint32_t territory,surface;
    uint64_t stream;
    bool missing_ground,isolated;
    BuildShellMode shell;
    int west,north,width,depth,frame_count,highest,mode,floor;
    LayerCell *cells;
    LayerFrame *frames;
} layers;
static uint32_t next_mask_revision;
static struct {
    int model,view,orbit_view;
    float x,y,z,bottom;
    float fx,fz,distance,orbit,yaw,pitch,ortho_pitch,eye_fov;
} room_focus;

static LayerCell *layer_cell(int cx,int cz) {
    int x=cx-layers.west,z=cz-layers.north;
    if(!layers.cells || (unsigned)x>=(unsigned)layers.width || (unsigned)z>=(unsigned)layers.depth) return NULL;
    return layers.cells+z*layers.width+x;
}

bool build_room_cell(int cx,int cz) {
    const LayerCell *cell=layer_cell(cx,cz);
    return cell && cell->room_visible;
}

static void release_layers(void) {
    if(layers.cells) for(int i=0;i<layers.width*layers.depth;i++) {
        free(layers.cells[i].parts);
        free(layers.cells[i].hidden);
    }
    free(layers.cells);
    free(layers.frames);
    memset(&layers,0,sizeof(layers));
}

void build_layers_reset(void) {
    workspace.room_mode=BUILD_ROOM_OFF;
    release_layers();
    build.hidden_parts=NULL;
    workspace.floor_mode=BUILD_FLOOR_ALL;
    workspace.floor=1;
}

int build_layers_highest(void) { return layers.highest; }

const uint8_t *build_layers_hidden(int cx,int cz,int count,uint32_t *revision) {
    const LayerCell *cell=layer_cell(cx,cz);
    if(!cell || !cell->mask_revision || cell->count!=count) return NULL;
    if(revision) *revision=cell->mask_revision;
    return cell->hidden;
}

static int by_top(const void *left,const void *right) {
    float a=((const LayerFrame *)left)->top,b=((const LayerFrame *)right)->top;
    if(!isfinite(a) || !isfinite(b)) return isfinite(b)-isfinite(a);
    return (a>b)-(a<b);
}

static float frame_base(const RegionData *chunk,const QlcgLot *lot,const QlcgSettlementPart *p) {
    const QlcgSettlementPart *root=p;
    while(root->parent>=0) root=lot->parts+root->parent;
    float y,dx,dz;
    if((!chunk && !(root->flags&QLCG_PART_ANCHOR)) || !qlcg_settlement_part_base(chunk,root,&y,&dx,&dz)) {
        layers.missing_ground=true;
        return NAN;
    }
    return y+(p->x-root->x)*dx+(p->z-root->z)*dz+p->y;
}

static void rank_frames(void) {
    if(layers.frame_count>1) qsort(layers.frames,layers.frame_count,sizeof(*layers.frames),by_top);
    for(int i=0;i<layers.frame_count;i++) {
        LayerFrame *frame=layers.frames+i;
        if(!isfinite(frame->bottom)) continue;
        int first=0,end=i;
        while(first<end) {
            int mid=first+(end-first)/2;
            if(layers.frames[mid].top<frame->bottom-QLCG_FRAME_SUPPORT_TOLERANCE) first=mid+1;
            else end=mid;
        }
        const LayerCell *cell=frame->cell;
        int *level=&cell->parts[frame->index].level;
        const QlcgSettlementPart *part=cell->lot->parts+frame->index;
        QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
        int count=qlcg_lot_frame_feet(part,feet);
        for(int j=first;j<i;j++) {
            const LayerFrame *support=layers.frames+j;
            if(support->top>frame->bottom+QLCG_FRAME_SUPPORT_TOLERANCE) break;
            int candidate=support->cell->parts[support->index].level+1;
            if(candidate<=*level) continue;
            QlcgSettlementPart host=support->cell->lot->parts[support->index];
            host.x+=(support->cell->cx-cell->cx)*CHUNK_SIZE;
            host.z+=(support->cell->cz-cell->cz)*CHUNK_SIZE;
            if(qlcg_lot_frame_supports_feet(&host,feet,count)) *level=candidate;
        }
    }
}

static bool collect_layers(QlcgParcel bounds) {
    layers.west=(int)floor(bounds.x/(double)CHUNK_SIZE);
    layers.north=(int)floor(bounds.z/(double)CHUNK_SIZE);
    layers.width=(int)floor((bounds.x+bounds.width-1)/(double)CHUNK_SIZE)-layers.west+1;
    layers.depth=(int)floor((bounds.z+bounds.depth-1)/(double)CHUNK_SIZE)-layers.north+1;
    int cells=layers.width*layers.depth,total=0;
    layers.cells=calloc(cells,sizeof(*layers.cells));
    if(!layers.cells) return false;
    for(int i=0;i<cells;i++) {
        LayerCell *c=layers.cells+i;
        c->cx=layers.west+i%layers.width;c->cz=layers.north+i/layers.width;
        c->lot=qlcg_lot_scene_at(build.world,c->cx,c->cz);
        if(!c->lot || !c->lot->count) continue;
        c->count=c->lot->count;
        c->parts=calloc(c->count,sizeof(*c->parts));
        c->hidden=calloc(c->count,1);
        if(!c->parts || !c->hidden) return false;
        for(int j=0;j<c->count;j++) {
            const QlcgSettlementPart *p=c->lot->parts+j;
            if(p->parent<0?!build_part_belongs(c->lot,c->cx,c->cz,j):!c->parts[p->parent].level) continue;
            bool frame=qlcg_lot_is_room_frame(p->model);
            int level=p->parent<0?1:c->parts[p->parent].level;
            if(frame && p->parent>=0 && qlcg_lot_is_room_frame(c->lot->parts[p->parent].model)) level++;
            LayerPart parent=p->parent>=0?c->parts[p->parent]:(LayerPart){0};
            const QlcgBuildingItem *item=qlcg_building_item_from_handle(p->model);
            c->parts[j]=(LayerPart){.level=level,.frame=frame?j+1:parent.frame,
                .roof=!frame && (parent.roof || build_is_roof_model(p->model)),
                .wall=!frame && (parent.wall || (item && (item->category==QLCG_ITEM_WALL ||
                    item->category==QLCG_ITEM_DOOR || item->category==QLCG_ITEM_WINDOW)))};
            if(frame) total++;
        }
    }
    layers.frames=total?malloc(total*sizeof(*layers.frames)):NULL;
    if(total && !layers.frames) return false;
    for(int i=0;i<cells;i++) {
        LayerCell *c=layers.cells+i;
        if(!c->count) continue;
        const RegionData *chunk=qlcg_region_chunk_at(build.region,(c->cx-build.region->center_cx)*CHUNK_SIZE,
                                                     (c->cz-build.region->center_cz)*CHUNK_SIZE,NULL,NULL);
        for(int j=0;j<c->count;j++) {
            const QlcgSettlementPart *p=c->lot->parts+j;
            if(!c->parts[j].level || !qlcg_lot_is_room_frame(p->model)) continue;
            const QlcgBuildingModel *m=qlcg_lot_model(p->model);
            float base=frame_base(chunk,c->lot,p);
            layers.frames[layers.frame_count++]=(LayerFrame){c,j,base+m->bounds_min[1]*p->scale,base+m->bounds_max[1]*p->scale};
        }
    }
    rank_frames();
    for(int i=0;i<cells;i++) {
        LayerCell *c=layers.cells+i;
        for(int j=0;j<c->count;j++) {
            const QlcgSettlementPart *p=c->lot->parts+j;
            if(p->parent>=0 && !qlcg_lot_is_room_frame(p->model)) c->parts[j].level=c->parts[p->parent].level;
            if(c->parts[j].level>layers.highest) layers.highest=c->parts[j].level;
        }
    }
    return true;
}

static int frame_model(int model) {
    int base;
    return qlcg_building_item_fit_info(model,&base,NULL,NULL,NULL)?base:model;
}

void build_room_moved(int cx,int cz,const QlcgSettlementPart *frame) {
    workspace.room.cx=cx;workspace.room.cz=cz;
    room_focus.model=frame_model(frame->model);
    room_focus.x=frame->x;room_focus.y=frame->y;room_focus.z=frame->z;
    layers.mode=-1;
}

static bool matches_room(const QlcgSettlementPart *p) {
    return frame_model(p->model)==room_focus.model && fabsf(p->x-room_focus.x)<=.02f &&
           fabsf(p->z-room_focus.z)<=.02f && fabsf(p->y-room_focus.y)<=.02f;
}

static const LayerFrame *focused_frame(void) {
    const LayerFrame *match=NULL;
    for(int i=0;i<layers.frame_count;i++) {
        const LayerFrame *f=layers.frames+i;
        if(f->cell->cx!=workspace.room.cx || f->cell->cz!=workspace.room.cz || !isfinite(f->bottom)) continue;
        const QlcgSettlementPart *p=f->cell->lot->parts+f->index;
        if(!matches_room(p)) continue;
        if(f->index==workspace.room.part) return f;
        match=f;
    }
    return match;
}

void build_room_exit(void) {
    if(workspace.room_mode==BUILD_ROOM_EDIT) {
        build.fx=room_focus.fx;build.fz=room_focus.fz;build.distance=room_focus.distance;
        build.yaw=room_focus.yaw;build.pitch=room_focus.pitch;build.view=room_focus.view;
        workspace.orbit_height=room_focus.orbit;workspace.ortho_pitch=room_focus.ortho_pitch;
        workspace.eye_fov=room_focus.eye_fov;workspace.orbit_view=room_focus.orbit_view;
        if(build.moving>=0 || build.area_drag || build.has_start) build_set_action(build.action);
    }
    workspace.room_mode=BUILD_ROOM_OFF;
    layers.mode=-1;
}

bool build_room_enter(BuildRoomRef ref) {
    if(build.mode!=BUILD_HOUSE && build.mode!=BUILD_BUY) return false;
    build_layers_prepare();
    LayerCell *cell=layer_cell(ref.cx,ref.cz);
    if(!cell || (unsigned)ref.part>=(unsigned)cell->count || cell->hidden[ref.part]) return false;
    ref.part=cell->parts[ref.part].frame-1;
    if(ref.part<0 || cell->hidden[ref.part]) return false;
    const QlcgSettlementPart *part=cell->lot->parts+ref.part;
    workspace.room=ref;
    build_room_moved(ref.cx,ref.cz,part);
    const LayerFrame *f=focused_frame();
    if(!f) return false;
    if(workspace.room_mode!=BUILD_ROOM_EDIT) {
        room_focus.fx=build.fx;room_focus.fz=build.fz;room_focus.distance=build.distance;
        room_focus.yaw=build.yaw;room_focus.pitch=build.pitch;room_focus.view=build.view;
        room_focus.orbit=workspace.orbit_height;room_focus.ortho_pitch=workspace.ortho_pitch;
        room_focus.eye_fov=workspace.eye_fov;room_focus.orbit_view=workspace.orbit_view;
    }
    if(!build_surface_selected() || build.cx!=ref.cx || build.cz!=ref.cz ||
       cell->parts[build.surface.part].frame!=ref.part+1) build_set_action(B_MOVE);
    if(build.view==2) build_nav_set_preset(0);
    build.fx=(ref.cx+.5f)*CHUNK_SIZE+part->x;
    build.fz=(ref.cz+.5f)*CHUNK_SIZE+part->z;
    room_focus.bottom=f->bottom;
    float ground=qlcg_region_height_at(build.region,build.fx-build.region->center_x,build.fz-build.region->center_z);
    workspace.orbit_height=isfinite(ground)?(f->bottom+f->top)*.5f-ground:0;
    const QlcgBuildingModel *m=qlcg_lot_model(part->model);
    float span=hypotf(m->bounds_max[0]-m->bounds_min[0],m->bounds_max[2]-m->bounds_min[2])*part->scale;
    build.distance=fmaxf(8,span*1.25f+(f->top-f->bottom)*.85f);
    workspace.room_mode=BUILD_ROOM_EDIT;
    return true;
}

void build_room_toggle(void) {
    if(workspace.room_mode!=BUILD_ROOM_OFF) {build_room_exit();return;}
    if(build.mode!=BUILD_HOUSE && build.mode!=BUILD_BUY) return;
    if(build.moving>=0 && build_room_enter((BuildRoomRef){build.move_cx,build.move_cz,build.moving})) return;
    if(build_surface_selected() && build_room_enter((BuildRoomRef){build.cx,build.cz,build.surface.part})) return;
    workspace.room_mode=BUILD_ROOM_PICK;
}

void build_workspace_history(bool redo) {
    if(workspace.room_mode!=BUILD_ROOM_EDIT) {build_road_history(redo);return;}
    BuildRoomRef ref=workspace.room;
    const QlcgLot *lot=qlcg_lot_at(build.world,ref.cx,ref.cz);
    int count=lot?lot->count:0;
    build_road_history(redo);
    lot=qlcg_lot_at(build.world,ref.cx,ref.cz);
    if(build.mode!=BUILD_MACRO && lot && count==lot->count && (unsigned)ref.part<(unsigned)count) {
        for(int i=0;i<count;i++) if(matches_room(lot->parts+i)) return;
        const QlcgSettlementPart *p=lot->parts+ref.part;
        if(qlcg_lot_is_room_frame(p->model) && frame_model(p->model)==room_focus.model)
            build_room_moved(ref.cx,ref.cz,p);
    }
}

bool build_room_pick(const float origin[3],const float dir[3],float limit,BuildRoomRef *ref) {
    bool found=false;
    for(int i=0;i<layers.frame_count;i++) {
        const LayerFrame *f=layers.frames+i;
        if(f->cell->hidden[f->index] || !isfinite(f->bottom)) continue;
        const QlcgSettlementPart *p=f->cell->lot->parts+f->index;
        const QlcgBuildingModel *m=qlcg_lot_model(p->model);
        float x=origin[0]-(f->cell->cx+.5f)*CHUNK_SIZE-p->x,z=origin[2]-(f->cell->cz+.5f)*CHUNK_SIZE-p->z;
        float c=cosf(p->yaw),s=sinf(p->yaw);
        float o[]={x*c+z*s,origin[1]-f->bottom,z*c-x*s};
        float d[]={dir[0]*c+dir[2]*s,dir[1],dir[2]*c-dir[0]*s};
        float lo[]={m->bounds_min[0]*p->scale,0,m->bounds_min[2]*p->scale};
        float hi[]={m->bounds_max[0]*p->scale,f->top-f->bottom,m->bounds_max[2]*p->scale};
        float t=qlcg_ray_box_distance(o,d,lo,hi);
        if(t<limit) {limit=t;*ref=(BuildRoomRef){f->cell->cx,f->cell->cz,f->index};found=true;}
    }
    return found;
}

float build_room_floor_y(void) {return room_focus.bottom;}

bool build_room_floor_hit(const float origin[3],const float dir[3],float *wx,float *wz) {
    const LayerCell *c=layer_cell(workspace.room.cx,workspace.room.cz);
    if(!c || (unsigned)workspace.room.part>=(unsigned)c->count || fabsf(dir[1])<.0001f) return false;
    float t=(room_focus.bottom-origin[1])/dir[1];
    if(t<0) return false;
    float x=origin[0]+dir[0]*t,z=origin[2]+dir[2]*t;
    QlcgFrameFoot foot={x-(c->cx+.5f)*CHUNK_SIZE,z-(c->cz+.5f)*CHUNK_SIZE};
    if(!qlcg_lot_frame_supports_feet(c->lot->parts+workspace.room.part,&foot,1)) return false;
    *wx=x;*wz=z;
    return true;
}

static bool room_footprint(const LayerFrame *f,const LayerCell *c,const QlcgSettlementPart *p,float *distance) {
    const QlcgSettlementPart *host=f->cell->lot->parts+f->index;
    QlcgFrameFoot foot={p->x+(c->cx-f->cell->cx)*CHUNK_SIZE,p->z+(c->cz-f->cell->cz)*CHUNK_SIZE};
    float x=foot.x-host->x,z=foot.z-host->z;
    *distance=x*x+z*z;
    return qlcg_lot_frame_supports_feet(host,&foot,1);
}

static bool loose_room_item(const LayerFrame *f,const LayerCell *c,int j) {
    const QlcgSettlementPart *p=c->lot->parts+j;
    if(!qlcg_lot_room_floor_item(p->model) && !c->parts[j].wall && !qlcg_lot_is_pillar(p->model)) return false;
    float distance;
    if(!room_footprint(f,c,p,&distance)) return false;
    const QlcgBuildingModel *m=qlcg_lot_model(p->model);
    float base=frame_base(build_chunk(c->cx,c->cz),c->lot,p);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(p->model);
    float contact=base+p->scale*(item && item->category==QLCG_ITEM_FLOOR_TILE?m->bounds_max[1]:m->bounds_min[1]);
    if(!isfinite(contact) || contact<f->bottom-.18f || contact>=f->top-.18f) return false;
    for(int i=0;i<layers.frame_count;i++) {
        const LayerFrame *other=layers.frames+i;
        if(other==f || !isfinite(other->bottom) || contact<other->bottom-.18f || contact>=other->top-.18f) continue;
        float height_error=fabsf(contact-other->bottom)-fabsf(contact-f->bottom),other_distance;
        if(height_error>.001f || !room_footprint(other,c,p,&other_distance)) continue;
        if(height_error<-.001f || other_distance<distance ||
           (other_distance==distance && (other->cell<f->cell || (other->cell==f->cell && other->index<f->index)))) return false;
    }
    return true;
}

void build_layers_prepare(void) {
    if(build.mode==BUILD_MACRO) {
        if(layers.world) build_layers_reset();
        return;
    }
    if(build.mode==BUILD_TERRAIN && workspace.room_mode!=BUILD_ROOM_OFF) build_room_exit();
    QlcgParcel bounds=build_active_bounds();
    bool changed=layers.world!=build.world || !qlcg_parcel_equal(layers.bounds,bounds);
    uint64_t stream=build.region->stream?build.region->stream->revision:0;
    if(changed || layers.territory!=build.world->territory_revision || layers.surface!=build.world->surface_revision ||
       (layers.missing_ground && layers.stream!=stream)) {
        if(changed && layers.world) build_layers_reset();
        else release_layers();
        if(!collect_layers(bounds)) {build_room_exit();release_layers();return;}
        layers.world=build.world;layers.bounds=bounds;layers.territory=build.world->territory_revision;
        layers.surface=build.world->surface_revision;layers.stream=stream;layers.mode=-1;
    }
    int highest=layers.highest>0?layers.highest:1;
    workspace.floor=qlcg_clampi(workspace.floor,0,highest);
    bool isolated=workspace.room_mode==BUILD_ROOM_EDIT;
    if(layers.mode==(int)workspace.floor_mode && layers.floor==workspace.floor &&
       layers.shell==workspace.shell_mode && layers.isolated==isolated) return;
    const LayerFrame *room=isolated?focused_frame():NULL;
    if(isolated && !room) {build_room_exit();isolated=false;}
    if(room) {workspace.room.part=room->index;room_focus.bottom=room->bottom;}
    bool assign_room=room && (layers.mode<0 || !layers.isolated);
    for(int i=0;i<layers.width*layers.depth;i++) {
        LayerCell *c=layers.cells+i;
        c->room_visible=false;
        bool any=false,different=false;
        for(int j=0;j<c->count;j++) {
            LayerPart *p=c->parts+j;
            int parent=c->lot->parts[j].parent;
            if(assign_room) {
                if(p->frame) p->in_room=c==room->cell && p->frame==room->index+1;
                else if(parent>=0 && !qlcg_building_foundation_info(c->lot->parts[parent].model,NULL))
                    p->in_room=c->parts[parent].in_room;
                else p->in_room=p->level && loose_room_item(room,c,j);
            }
            bool shell=(workspace.shell_mode!=BUILD_ROOFS_SHOW && p->roof) || (workspace.shell_mode==BUILD_ROOFS_WALLS_HIDE && p->wall);
            bool hide=isolated ? (!p->in_room || shell) : p->level && (shell ||
                (workspace.floor_mode==BUILD_FLOOR_ONLY && p->level!=workspace.floor) ||
                (workspace.floor_mode==BUILD_FLOOR_THROUGH && p->level>workspace.floor));
            c->room_visible|=isolated && !hide;
            different|=c->hidden[j]!=hide;
            c->hidden[j]=hide;any|=hide;
        }
        if(different) c->mask_revision=any?++next_mask_revision:0;
    }
    layers.mode=workspace.floor_mode;layers.floor=workspace.floor;layers.shell=workspace.shell_mode;layers.isolated=isolated;
}

void build_layers_pick_top(const float origin[3],const float dir[3],float nearest,float *wx,float *wz) {
    if(!qlcg_lot_is_room_frame(build.model) || dir[1]>=-.0001f) return;
    QlcgSettlementPart ghost={.model=build.model,.yaw=build.angle*.01745329252f,.scale=build.copy_scale>0?build.copy_scale:1};
    if(build.moving>=0) {
        const QlcgLot *source=qlcg_lot_at(build.world,build.move_cx,build.move_cz);
        if(!source || build.moving>=source->count) return;
        ghost.scale=source->parts[build.moving].scale;
    }
    float grid=qlcg_platform_key_down(QL_KEY_MENU)?.01f:.5f;
    int best=0;
    float depth_tolerance=QLCG_FRAME_SUPPORT_TOLERANCE/-dir[1];
    for(int i=layers.frame_count-1;i>=0;i--) {
        const LayerFrame *frame=layers.frames+i;
        const LayerCell *c=frame->cell;
        if(!isfinite(frame->top) || c->hidden[frame->index]) continue;
        float t=(frame->top-origin[1])/dir[1];
        if(t<=0) continue;
        if(t>nearest+(best?depth_tolerance:0)) break;
        int level=c->parts[frame->index].level;
        if(level<=best) continue;
        if(c->cx==build.move_cx && c->cz==build.move_cz && qlcg_lot_branch_contains(c->lot,build.moving,frame->index)) continue;
        float x=origin[0]+t*dir[0],z=origin[2]+t*dir[2];
        ghost.x=roundf((x-(c->cx+.5f)*CHUNK_SIZE)/grid)*grid;
        ghost.z=roundf((z-(c->cz+.5f)*CHUNK_SIZE)/grid)*grid;
        QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
        int count=qlcg_lot_frame_feet(&ghost,feet);
        if(!qlcg_lot_frame_supports_feet(c->lot->parts+frame->index,feet,count)) continue;
        if(!best) nearest=t;
        best=level;
        *wx=x;*wz=z;
        build.mount_pick.hit=build.mount_pick.frame_top=true;
        build.mount_pick.foundation=false;
        build.mount_pick.cx=c->cx;build.mount_pick.cz=c->cz;build.mount_pick.host=frame->index;
    }
}
