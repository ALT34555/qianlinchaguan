#include "build_internal.h"
#include "systems/world/model/plant_material.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int cx,cz,part,socket,order;
    float distance;
    bool hit;
} PlantingPick;

/* 射线和俯视地面共用根部与架顶两个取点。 */
static float planting_distance(float x,float z,float y,int cx,int cz,float px,float pz,
                               const float *eye,const float *direction) {
    if(!eye) return hypotf(px-x,pz-z);
    if(fabsf(direction[1])<.0001f) return INFINITY;
    float t=(y-eye[1])/direction[1];
    if(t<0) return INFINITY;
    float dx=(float)(((double)eye[0]-(cx+.5)*32)+direction[0]*t)-x;
    float dz=(float)(((double)eye[2]-(cz+.5)*32)+direction[2]*t)-z;
    return hypotf(dx,dz);
}

static void pick_planting(PlantingPick *best,int cx,int cz,const RegionData *chunk,const QlcgLot *lot,int index,
                          float px,float pz,int species,const float *eye,const float *direction) {
    const QlcgSettlementPart *part=&lot->parts[index];
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    if(!item || !(part->scale>0)) return;
    const QlcgBuildingModel *m=&item->model;
    float c=cosf(part->yaw),s=sinf(part->yaw),base=0,dx=0,dz=0;
    if(eye && m->socket_count) {
        const QlcgSettlementPart *root=part;
        while(root->parent>=0) root=lot->parts+root->parent;
        if(!chunk || !qlcg_settlement_part_base(chunk,root,&base,&dx,&dz)) return;
        base+=part->y+(part->x-root->x)*dx+(part->z-root->z)*dz;
    }
    for(int i=0;i<m->socket_count;i++) {
        const QlcgBuildingSocket *site=m->sockets+i;
        if(strncmp(site->name,"socket_plant_",13) || site->plant_model) continue;
        const double *p=site->position,*q=site->quaternion;
        float x=part->x+(float)(c*p[0]-s*p[2])*part->scale;
        float z=part->z+(float)(s*p[0]+c*p[2])*part->scale;
        float y=base+(float)p[1]*part->scale+(x-part->x)*dx+(z-part->z)*dz;
        float angle=part->yaw-(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
        const float *root=site->plant_root;
        float rx=x+(cosf(angle)*root[0]-sinf(angle)*root[2])*part->scale;
        float rz=z+(sinf(angle)*root[0]+cosf(angle)*root[2])*part->scale;
        float head=planting_distance(x,z,y,cx,cz,px,pz,eye,direction);
        float root_y=y+root[1]*part->scale+(rx-x)*dx+(rz-z)*dz;
        float foot=planting_distance(rx,rz,root_y,cx,cz,px,pz,eye,direction);
        float distance=fminf(head,foot);
        if(distance>qlcg_clampf(.43f*part->scale,.20f,.75f)) continue;
        int planted=qlcg_lot_planting_species(part,i);
        if(species<0 && planted<0) continue;
        best->hit=true;
        if(species>=0 && !qlcg_lot_planting_accepts(part,i,species)) continue;
        // 再选同一株时，可切换同一挂位的不同支撑高度或根向。
        int order=i;
        if(species>=0) for(unsigned k=0;k<part->planting_count;k++) {
            int selected=part->planting[k].socket;
            if(part->planting[k].species==species+1 &&
               qlcg_lot_planting_same_place(site,&m->sockets[selected])) {
                order=(i-selected-1+m->socket_count)%m->socket_count;
                break;
            }
        }
        distance+=.001f*foot;
        if(distance<best->distance-.0001f || (fabsf(distance-best->distance)<=.0001f && order<best->order)) {
            *best=(PlantingPick){cx,cz,index,i,order,distance,true};
        }
    }
}

bool build_edit_planting(int cx,int cz,float x,float z,const float *eye,const float *direction) {
    if(build.mode!=BUILD_TERRAIN || build.moving_plant) return false;
    bool place=build.action==B_PLACE && build.prop>=CHD_PROP_PLANT_BASE && build.prop<CHD_PROP_ROCK_BASE;
    if(!place && build.action!=B_REMOVE && build.action!=B_COPY) return false;
    int species=place?build.prop-CHD_PROP_PLANT_BASE:-1;
    PlantingPick target={.part=-1,.distance=INFINITY};
    for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++) {
        if(!build_contains(cx+dx,cz+dz)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,cx+dx,cz+dz);
        if(!lot || lot->type!=LOT_CUSTOM) continue;
        const RegionData *chunk=eye?qlcg_region_chunk_at(build.region,(cx+dx-build.region->center_cx)*32.f,
                                                       (cz+dz-build.region->center_cz)*32.f,NULL,NULL):NULL;
        for(int i=0;i<lot->count;i++) if(build_part_belongs(lot,cx+dx,cz+dz,i))
            pick_planting(&target,cx+dx,cz+dz,chunk,lot,i,x-dx*32,z-dz*32,species,eye,direction);
    }
    if(target.part<0) return target.hit;
    const QlcgLot *lot=qlcg_lot_at(build.world,target.cx,target.cz);
    if(build.action==B_COPY) {
        build.prop=CHD_PROP_PLANT_BASE+qlcg_lot_planting_species(lot->parts+target.part,target.socket);
        build.action=B_PLACE;build.filter=1;
        return true;
    }
    QlcgLot next;
    if(qlcg_lot_copy(&next,lot)) {
        if(qlcg_lot_planting_set(next.parts+target.part,target.socket,species))
            build_plan_lot(target.cx,target.cz,&next);
        free(next.parts);
    }
    return true;
}

RegionData *build_chunk(int cx,int cz) {
    float x=(cx-build.region->center_cx)*32.f,z=(cz-build.region->center_cz)*32.f;
    RegionData *chunk=qlcg_region_chunk_at(build.region,x,z,NULL,NULL);
    const RegionChunkSlot *slot=&build.region->stream->slots[qlcg_stream_slot(cx,cz)];
    if(!chunk || slot->refresh_surface || slot->refresh_appearance) {
        qlcg_region_stream_require(build.region,x,z);
        chunk=qlcg_region_chunk_at(build.region,x,z,NULL,NULL);
    }
    return chunk;
}
const PropInstance *build_pick_plant(int cx,int cz,float x,float z) {
    RegionData *chunk=qlcg_region_chunk_at(build.region,(cx-build.region->center_cx)*32.f,(cz-build.region->center_cz)*32.f,NULL,NULL);
    if(!chunk) return NULL;
    const PropInstance *nearest=NULL;float best=INFINITY;
    for(int i=0;i<chunk->tree_count;i++) {
        const PropInstance *p=chunk->trees+i;
        float d=hypotf(x-p->x,z-p->z);
        if(p->species<qlcg_plant_species_count() && d<=qlcg_clampf(p->scale_x*.45f,.65f,2.5f) && d<best) {
            nearest=p;best=d;
        }
    }
    return nearest;
}
static bool occupied(const RegionData *chunk,float wx,float wz,int kind) {
    for(int i=0;i<chunk->tree_count;i++) {
        const PropInstance *p=chunk->trees+i;
        if(CHD_PROP_PLANT_BASE+p->species==kind && fabsf(wx-p->edit_x)<.011f && fabsf(wz-p->edit_z)<.011f) return true;
    }
    return false;
}
static bool place_plant(int cx,int cz,float x,float z,const PropInstance *source) {
    RegionData *c=build_chunk(cx,cz);
    if(!c) return false;
    float wx=c->center_x+x,wz=c->center_z+z;
    /* 远坐标舍入可能跨过区块边界。 */
    if((int)floor(wx/32.0)!=cx || (int)floor(wz/32.0)!=cz) return false;
    int kind=source?CHD_PROP_PLANT_BASE+source->species:build.prop;
    if(occupied(c,wx,wz,kind)) return false;
    if(kind>=CHD_PROP_ROCK_BASE) return qlcg_chd_plant(build.world,wx,wz,kind);
    ChdPlantShape shape={0};
    if(source) {
        shape=(ChdPlantShape){source->scale_x,source->scale_y,source->rot_y,source->shape_variant,source->model_state};
    } else {
        int form=qlcg_plant_model_form(g_app.settings.vegetation_form,0);
        const LpGeometry *g=qlcg_plant_geometry(kind-CHD_PROP_PLANT_BASE,form,g_app.terrain.plant_season);
        if(!g) return false;
        shape=(ChdPlantShape){(float)(2*g->radius),(float)g->height,build.angle*.01745329252f,0,PLANT_STATE_NORMAL};
    }
    return qlcg_chd_place_plant(build.world,wx,wz,kind,&shape);
}
bool build_plant_click(int cx,int cz,float x,float z) {
    const PropInstance *picked=build.moving_plant?&build.plant:build_pick_plant(cx,cz,x,z);
    if(!picked) return false;
    /* 刷新区块前先复制选中的植株。 */
    PropInstance selection=*picked;
    const PropInstance *p=&selection;
    int sx=(int)floor(p->edit_x/32.0),sz=(int)floor(p->edit_z/32.0);
    if(!build_parcel_hit(sx,sz,(float)(p->edit_x-(sx+.5)*32),(float)(p->edit_z-(sz+.5)*32))) return false;
    if(build.action==B_COPY) {
        build.mode=BUILD_TERRAIN;build.action=B_PLACE;build.filter=1;
        build.prop=CHD_PROP_PLANT_BASE+p->species;build.angle=p->rot_y*57.29578f;
        return true;
    }
    if(build.action==B_MOVE && !build.moving_plant) {
        build.plant=*p;build.moving_plant=true;build.move_cx=cx;build.move_cz=cz;
        snprintf(build.message,sizeof(build.message),"已选中%s，点地面移栽",p->label);
        return true;
    }
    RegionData *origin=build_chunk(build.moving_plant?build.move_cx:cx,build.moving_plant?build.move_cz:cz);
    if(!origin) return false;
    bool present=false;
    for(int i=0;i<origin->tree_count;i++) {
        const PropInstance *live=origin->trees+i;
        if(live->species==p->species && live->edit_x==p->edit_x && live->edit_z==p->edit_z) {present=true;break;}
    }
    if(!present) {build.moving_plant=false;return false;}
    BuildAction a={0};
    if(!build_capture(&a,sx,sz,false,true) || (build.moving_plant && !build_capture(&a,cx,cz,false,true))) {
        build_discard(&a,false);return false;
    }
    if(build.moving_plant && !place_plant(cx,cz,x,z,p)) {build_discard(&a,false);return false;}
    if(!qlcg_chd_set_prop(build.world,p->edit_x,p->edit_z,CHD_PROP_PLANT_BASE+p->species,CHD_PROP_REMOVED)) {
        build_discard(&a,build.moving_plant);return false;
    }
    build.moving_plant=false;build.message[0]=0;build_remember(a);return true;
}
bool build_landscape(int cx,int cz,float x,float z) {
    if(!build_parcel_hit(cx,cz,x,z)) return false;
    BuildAction a={0};
    if(build.prop) {
        if(!build_capture(&a,cx,cz,false,true) || !place_plant(cx,cz,x,z,NULL)) {build_discard(&a,false);return false;}
        build_remember(a);return true;
    }
    QlcgParcel r=build_active_bounds();
    int west=(int)floor(r.x/32.),north=(int)floor(r.z/32.);
    int east=(int)floor((r.x+r.width-1)/32.),south=(int)floor((r.z+r.depth-1)/32.);
    bool rect=build.brush_tool==LOT_RECT,flat=build.brush_tool==LOT_FLAT;
    int start_cx=rect?build.start_cx:cx,start_cz=rect?build.start_cz:cz;
    float ax=rect?build.start_x:x,az=rect?build.start_z:z;
    RegionData *first=build_chunk(start_cx,start_cz);
    if(!first) return false;
    float target=qlcg_region_height_at(first,ax,az);
    int x0=west,x1=east,z0=north,z1=south;
    if(!flat) {
        x0=qlcg_clampi(rect?(start_cx<cx?start_cx:cx):cx+(int)floorf((x+16-build.brush)/32),west,east);
        x1=qlcg_clampi(rect?(start_cx>cx?start_cx:cx):cx+(int)floorf((x+16+build.brush)/32),west,east);
        z0=qlcg_clampi(rect?(start_cz<cz?start_cz:cz):cz+(int)floorf((z+16-build.brush)/32),north,south);
        z1=qlcg_clampi(rect?(start_cz>cz?start_cz:cz):cz+(int)floorf((z+16+build.brush)/32),north,south);
    }
    for(int j=z0;j<=z1;j++) for(int i=x0;i<=x1;i++) {
        if(!build_contains(i,j) || !build_chunk(i,j) || !build_capture(&a,i,j,false,true)) {
            build_discard(&a,false);return false;
        }
    }
    bool changed=false;
    for(int i=0;i<a.count;i++) {
        BuildTile *t=a.tiles+i;
        ChdLotBrush brush={.tool=build.brush_tool,.material=build.material,.radius=build.brush,
            .x=ax+32*(start_cx-t->cx),.z=az+32*(start_cz-t->cz),.end_x=x+32*(cx-t->cx),.end_z=z+32*(cz-t->cz),
            .strength=build.strength,.square=build.square,.fixed_target=flat || rect,.target=target,
            .joined_edges=(t->cx>west)+2*(t->cx<east)+4*(t->cz>north)+8*(t->cz<south)};
        build_clip_brush(&brush,t->cx,t->cz);
        bool modified;
        if(!qlcg_chd_lot_apply(build.world,build_chunk(t->cx,t->cz),&brush,&modified)) {
            build_discard(&a,true);return false;
        }
        changed|=modified;
    }
    if(changed) build_remember(a);else build_discard(&a,false);
    return changed;
}
