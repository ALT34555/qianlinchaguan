#include "systems/world/settlement/world_lot.h"
#include "editor_buildings.h"
#include "systems/model/buildings/items/roofs/roof_mesh.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

const QlcgBuildingModel *qlcg_lot_model(int id) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    if(item) return &item->model;
    return id>=LOT_EXCHANGE_UNIT_BASE?qlcg_extra_model(id):qlcg_building_model_info(id);
}
static int pack_level(const char *id) {
    const char *number=id?strrchr(id,'_'):NULL;
    return number && number[1]>='0' && number[1]<='9'?number[1]-'0':0;
}
int qlcg_lot_style_level(int style) {
    return pack_level(qlcg_lot_style_id(style));
}
int qlcg_lot_part_price(int id,float scale) {
    const QlcgBuildingModel *m=qlcg_lot_model(id);
    if (!m || !(scale>0 && scale<=4)) return 0;
    if (m->material_price) return m->material_price*(int)ceilf(scale*scale);
    int level=pack_level(m->pack);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    if (m->kind==QLCG_BUILDING_DOOR || (item && item->category==QLCG_ITEM_DOOR))
        return (3+level)*(int)ceilf(scale);
    int plots=(int)ceil(m->plot_size[0]*m->plot_size[2]*scale*scale/64.);
    int base=m->kind==QLCG_BUILDING_ROOM?12+4*level:6+2*level;
    return (plots>0?plots:1)*base;
}
void qlcg_lot_start_part(QlcgSettlementPart *p) {
    p->work_left=p->work_total=(uint16_t)qlcg_lot_part_price(p->model,p->scale);
}
void qlcg_lot_start_project(QlcgLot *lot) {
    for (int i=0;i<lot->count;i++) qlcg_lot_start_part(lot->parts+i);
}
bool qlcg_lot_scene_part(const QlcgSettlementPart *parts,int index,QlcgSettlementPart *out) {
    *out=parts[index];
    if (out->parent>=0) {
        if(out->work_left) return false;
        for(int parent=out->parent;parent>=0;parent=parts[parent].parent)
            if(parts[parent].work_left) return false;
    }
    if (!out->work_left) return true;
    const QlcgBuildingModel *final=qlcg_lot_model(out->model);
    out->model=qlcg_construction_model(out->model);
    out->appearance=(QlcgBuildingAppearance){0};
    out->planting_count=0;
    const QlcgBuildingModel *site=qlcg_lot_model(out->model);
    if (!site || !final) return false;
    float width=(float)fmax(final->plot_size[0],final->plot_size[2]);
    if (width<=0) width=(float)fmax(final->bounds_max[0]-final->bounds_min[0],final->bounds_max[2]-final->bounds_min[2]);
    out->scale*=width/(float)site->plot_size[0];
    return true;
}
int qlcg_lot_price(const QlcgLot *lot) {
    int price=0;
    for (int i=0;i<lot->count;i++) price+=qlcg_lot_part_price(lot->parts[i].model,lot->parts[i].scale);
    return price;
}
int qlcg_lot_energy_level(int sockets) {
    static const int maximum[]={5,10,15,20,25,30,40,50,60};
    int level=0;
    while (level<9 && sockets>maximum[level]) level++;
    return level;
}
static int part_energy_sockets(const QlcgSettlementPart *part) {
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    int total=0;
    for(int i=0;model && i<model->socket_count;i++) {
        const char *name=model->sockets[i].name;
        if((!strncmp(name,"socket_light",12) && (!name[12] || name[12]=='_')) ||
           (!strncmp(name,"socket_fire",11) && (!name[11] || name[11]=='_'))) total++;
    }
    return total;
}
static int energy_sockets(const QlcgLot *lot) {
    int total=0;
    for(int i=0;i<lot->count;i++) total+=part_energy_sockets(lot->parts+i);
    return total;
}
int qlcg_lot_parcel_energy(const MacroWorld *owner,int cx,int cz,QlcgParcel rect,int *sockets) {
    if(sockets) *sockets=0;
    if(!owner || !rect.width || !rect.depth) return 0;
    if(rect.type==LOT_PRESET) return 1+qlcg_lot_style_level(rect.pack);
    if(rect.type!=LOT_CUSTOM) return 0;
    int west=(int)floor((rect.x+16)/32.),north=(int)floor((rect.z+16)/32.);
    int east=(int)floor((rect.x+rect.width+15)/32.),south=(int)floor((rect.z+rect.depth+15)/32.);
    int total=0;
    for(int dz=north;dz<=south;dz++) for(int dx=west;dx<=east;dx++) {
        const QlcgLot *lot=qlcg_lot_local(owner,cx+dx,cz+dz);
        if(!lot || lot->type!=LOT_CUSTOM) continue;
        QlcgParcel local=rect;
        local.x-=dx*32;local.z-=dz*32;
        for(int i=0;i<lot->count;i++) {
            int root=i;
            while(lot->parts[root].parent>=0) root=lot->parts[root].parent;
            if(qlcg_parcel_contains(local,lot->parts[root].x,lot->parts[root].z))
                total+=part_energy_sockets(lot->parts+i);
        }
    }
    if(sockets) *sockets=total;
    return 1+qlcg_lot_energy_level(total);
}
int qlcg_lot_daily_energy(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot) {
    if(!lot || !lot->parcel_count) return qlcg_lot_energy(owner,cx,cz,lot,NULL);
    int total=0;
    const QlcgParcel cell={-16,-16,32,32};
    for(unsigned i=0;i<lot->parcel_count;i++) {
        QlcgParcel rect=lot->parcels[i];
        if(qlcg_parcel_contains(cell,rect.x+rect.width*.5,rect.z+rect.depth*.5))
            total+=qlcg_lot_parcel_energy(owner,cx,cz,rect,NULL);
    }
    return total;
}
int qlcg_lot_energy(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot,int *sockets) {
    if (sockets) *sockets=0;
    if (!lot) return 0;
    if (lot->type==LOT_FLAG) return lot->flag_phase==QLCG_FLAG_READY?1+qlcg_clampi(lot->flag_level,0,3):0;
    if (lot->type==LOT_PRESET) return 1+qlcg_lot_style_level(lot->pack);
    if (lot->type!=LOT_CUSTOM) return 0;
    int total=0;
    for (int z=0;z<=lot->extra_z;z++) for (int x=0;x<=lot->extra_x;x++) {
        const QlcgLot *member=qlcg_lot_local(owner,cx-lot->offset_x+x,cz-lot->offset_z+z);
        if (member && member->type==LOT_CUSTOM && member->offset_x==x && member->offset_z==z &&
            member->extra_x==lot->extra_x && member->extra_z==lot->extra_z) total+=energy_sockets(member);
    }
    if (sockets) *sockets=total;
    return 1+qlcg_lot_energy_level(total);
}
static float socket_yaw(const QlcgBuildingSocket *socket) {
    const float *q=socket->quaternion;
    return (float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[2]*q[2]));
}

static void align_socket(const QlcgSettlementPart *host,const QlcgBuildingSocket *socket,QlcgSettlementPart *part) {
    float c=cosf(host->yaw),s=sinf(host->yaw);
    const float *p=socket->position;
    part->x=host->x+(float)(c*p[0]-s*p[2])*host->scale;
    part->z=host->z+(float)(s*p[0]+c*p[2])*host->scale;
    part->y=host->y+(float)p[1]*host->scale;
    part->scale=host->scale;
    part->yaw=host->yaw-socket_yaw(socket);
}

static bool chair_socket(const QlcgSettlementPart *table,QlcgSettlementPart *chair,
                         const QlcgBuildingModel *model) {
    const QlcgBuildingItem *support=qlcg_building_item_from_handle(table->model);
    if(!support || support->category!=QLCG_ITEM_TABLE || table->parent>=0 || !(table->scale>0)) return false;
    int slot=0;
    float best=INFINITY;
    QlcgSettlementPart result=*chair;
    static const char prefix[]="socket_chair_";
    for(int i=0;i<support->model.socket_count && slot<16;i++) {
        const QlcgBuildingSocket *socket=support->model.sockets+i;
        if(strncmp(socket->name,prefix,sizeof(prefix)-1) || !socket->name[sizeof(prefix)-1]) continue;
        int index=slot++;
        if(chair->slot>=0 && chair->slot!=index) continue;
        QlcgSettlementPart candidate=*chair;
        align_socket(table,socket,&candidate);
        float distance=hypotf(candidate.x-chair->x,candidate.z-chair->z);
        if(distance>=best) continue;
        best=distance;
        candidate.slot=index;
        result=candidate;
    }
    if(!isfinite(best)) return false;
    for(int i=0;i<model->socket_count;i++) {
        const QlcgBuildingSocket *socket=model->sockets+i;
        if(strncmp(socket->name,"socket_seat_chair",17) || (socket->name[17] && socket->name[17]!='_')) continue;
        result.yaw+=socket_yaw(socket);
        break;
    }
    result.yaw=remainderf(result.yaw,6.28318530718f);
    result.y-=(float)model->bounds_min[1]*result.scale;
    result.flags=0;
    *chair=result;
    return true;
}

bool qlcg_lot_is_room_frame(int handle) {
    const QlcgBuildingItem *frame=qlcg_building_item_from_handle(handle);
    return frame && frame->category==QLCG_ITEM_FRAME && frame->subtype!=QLCG_ITEM_ROOF_FRAME;
}

bool qlcg_lot_frame_dimensions(int handle,float scale,unsigned cm[3]) {
    if(!qlcg_lot_is_room_frame(handle) || !(scale>0)) return false;
    const QlcgBuildingItem *frame=qlcg_building_item_from_handle(handle);
    for(int axis=0;axis<3;axis++) {
        double span=frame->model.bounds_max[axis]-frame->model.bounds_min[axis];
        if(!(span>0 && span*scale<=655.35)) return false;
        cm[axis]=(unsigned)lround(span*scale*100);
    }
    return true;
}

/* 边自 +Z 顺时针算整段距离 */
float qlcg_lot_frame_edge_distance(const QlcgSettlementPart *frame,int side,float x,float z) {
    if(!qlcg_lot_is_room_frame(frame->model) ||
       !(frame->scale>0) || (unsigned)side>=4) return INFINITY;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(frame->model);
    const float *low=item->model.bounds_min,*high=item->model.bounds_max;
    float c=cosf(frame->yaw),s=sinf(frame->yaw);
    float dx=(x-frame->x)/frame->scale,dz=(z-frame->z)/frame->scale;
    float lx=c*dx+s*dz,lz=c*dz-s*dx;
    float ex=side==1?(float)high[0]:side==3?(float)low[0]:qlcg_clampf(lx,(float)low[0],(float)high[0]);
    float ez=side==0?(float)high[2]:side==2?(float)low[2]:qlcg_clampf(lz,(float)low[2],(float)high[2]);
    return hypotf(lx-ex,lz-ez)*frame->scale;
}

static void corner_point(const QlcgBuildingModel *model,int corner,float *x,float *z) {
    *x=(float)(corner<2?model->bounds_max[0]:model->bounds_min[0]);
    *z=(float)(corner==0 || corner==3?model->bounds_max[2]:model->bounds_min[2]);
}

bool qlcg_lot_frame_corner_post(const QlcgSettlementPart *frame,int corner,BuildingCollider *post) {
    if(!qlcg_lot_is_room_frame(frame->model) ||
       !(frame->scale>0) || (unsigned)corner>=4 || !post) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(frame->model);
    const QlcgBuildingModel *model=&item->model;
    const double height=model->bounds_max[1]-model->bounds_min[1];
    float x,z,best=INFINITY;
    corner_point(model,corner,&x,&z);
    for(int i=0;i<model->collider_count;i++) {
        BuildingCollider box;
        if(!qlcg_building_stored_collider(model,i,&box) || box.bottom>model->bounds_min[1]+.01 ||
           box.top-box.bottom<height*.5) continue;
        float dx=fabsf(box.x-x),dz=fabsf(box.z-z);
        if(dx>box.half_x+.01f || dz>box.half_z+.01f) continue;
        float distance=dx*dx+dz*dz;
        if(distance<best) {best=distance;*post=box;}
    }
    return isfinite(best);
}

static bool frame_corner_anchor(const QlcgSettlementPart *frame,int corner,float *x,float *z) {
    BuildingCollider post;
    if(qlcg_lot_frame_corner_post(frame,corner,&post)) {
        *x=post.x;*z=post.z;
        return true;
    }
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(frame->model);
    if(!item || item->category!=QLCG_ITEM_FRAME || item->subtype==QLCG_ITEM_ROOF_FRAME ||
       !(frame->scale>0) || (unsigned)corner>=4) return false;
    corner_point(&item->model,corner,x,z);
    return true;
}

static void frame_point(const QlcgSettlementPart *frame,float x,float z,float *wx,float *wz) {
    float c=cosf(frame->yaw),s=sinf(frame->yaw);
    *wx=frame->x+(c*x-s*z)*frame->scale;
    *wz=frame->z+(s*x+c*z)*frame->scale;
}

int qlcg_lot_frame_feet(const QlcgSettlementPart *frame,QlcgFrameFoot out[QLCG_FRAME_MAX_FEET]) {
    const QlcgBuildingModel *model=qlcg_lot_model(frame->model);
    if(!model) return 0;
    int count=0;
    for(int i=0;i<model->collider_count;i++) {
        BuildingCollider box;
        if(!qlcg_building_stored_collider(model,i,&box) || box.bottom>model->bounds_min[1]+.01f) continue;
        if(count==QLCG_FRAME_MAX_FEET) return 0;
        frame_point(frame,box.x,box.z,&out[count].x,&out[count].z);
        count++;
    }
    if(count) return count;
    for(int i=0;i<4;i++) {
        float x,z;
        corner_point(model,i,&x,&z);
        frame_point(frame,x,z,&out[i].x,&out[i].z);
    }
    return 4;
}

static void foundation_local(const QlcgSettlementPart *host,float x,float z,float *u,float *v) {
    float c=cosf(host->yaw),s=sinf(host->yaw);
    float dx=x-host->x,dz=z-host->z;
    *u=c*dx+s*dz;*v=c*dz-s*dx;
}

static bool foundation_covers(const QlcgSettlementPart *host,QlcgFoundationSpec spec,float x,float z,float pad) {
    float u,v;
    foundation_local(host,x,z,&u,&v);
    return fabsf(u)<=spec.width*.005f+pad && fabsf(v)<=spec.depth*.005f+pad;
}

bool qlcg_lot_frame_supports_feet(const QlcgSettlementPart *host,const QlcgFrameFoot *feet,int count) {
    const QlcgBuildingModel *m=qlcg_lot_model(host->model);
    if(!m || !qlcg_lot_is_room_frame(host->model)) return false;
    float c=cosf(host->yaw),s=sinf(host->yaw);
    for(int i=0;i<count;i++) {
        float dx=feet[i].x-host->x,dz=feet[i].z-host->z;
        float x=dx*c+dz*s,z=dz*c-dx*s;
        if(x>=m->bounds_min[0]*host->scale-.008f && x<=m->bounds_max[0]*host->scale+.008f &&
           z>=m->bounds_min[2]*host->scale-.008f && z<=m->bounds_max[2]*host->scale+.008f) return true;
    }
    return false;
}

bool qlcg_lot_foundation_contains(const QlcgSettlementPart *host,float x,float z) {
    QlcgFoundationSpec spec;
    return qlcg_building_foundation_info(host->model,&spec) && foundation_covers(host,spec,x,z,.001f);
}

bool qlcg_lot_foundation_covers_foot(const QlcgSettlementPart *host,float x,float z) {
    QlcgFoundationSpec spec;
    return qlcg_building_foundation_info(host->model,&spec) && foundation_covers(host,spec,x,z,.008f);
}

bool qlcg_lot_room_floor_item(int model) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(model);
    if(!item) return false;
    QlcgBuildingItemKind decor=qlcg_lot_decoration_surface(item);
    if(decor) return decor==QLCG_ITEM_FLOOR_DECOR;
    switch(item->category) {
    case QLCG_ITEM_SEAT: case QLCG_ITEM_TABLE: case QLCG_ITEM_RESTING: case QLCG_ITEM_LIGHT:
    case QLCG_ITEM_FIRE: case QLCG_ITEM_WORKBENCH: case QLCG_ITEM_GARDEN: case QLCG_ITEM_LIVESTOCK:
    case QLCG_ITEM_FLOOR_TILE: case QLCG_ITEM_STAIRS: case QLCG_ITEM_PLATFORM: return true;
    default: return false;
    }
}

static bool room_floor_socket(const QlcgSettlementPart *host,QlcgSettlementPart *part,const QlcgBuildingItem *item) {
    QlcgFrameFoot center={part->x,part->z};
    if(!qlcg_lot_frame_supports_feet(host,&center,1)) return false;
    const QlcgBuildingModel *frame=qlcg_lot_model(host->model);
    if(item->category==QLCG_ITEM_FLOOR_TILE) {
        float u,v;
        foundation_local(host,part->x,part->z,&u,&v);
        float left=frame->bounds_min[0]*host->scale,back=frame->bounds_min[2]*host->scale;
        float width=(frame->bounds_max[0]-frame->bounds_min[0])*host->scale;
        float depth=(frame->bounds_max[2]-frame->bounds_min[2])*host->scale;
        u=left+floorf(qlcg_clampf(u-left,0,width-.001f))+.5f;
        v=back+floorf(qlcg_clampf(v-back,0,depth-.001f))+.5f;
        frame_point(host,u/host->scale,v/host->scale,&part->x,&part->z);
        part->yaw=host->yaw+roundf((part->yaw-host->yaw)/1.57079633f)*1.57079633f;
    }
    part->yaw=remainderf(part->yaw,6.28318531f);
    float contact=item->category==QLCG_ITEM_FLOOR_TILE?item->model.bounds_max[1]:item->model.bounds_min[1];
    part->y=host->y+frame->bounds_min[1]*host->scale-contact*part->scale;
    return true;
}

bool qlcg_lot_ground_position(const RegionData *region,int cx,int cz,QlcgSettlementPart *part,QlcgFoundationLeveling *level) {
    if(level) level->matched=false;
    if(!region) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    QlcgFoundationSpec spec;
    bool foundation=qlcg_building_foundation_info(part->model,&spec);
    if(!foundation && (!item || item->category!=QLCG_ITEM_FLOOR_TILE)) return false;
    if(!foundation) {
        part->x=floorf(part->x)+.5f;part->z=floorf(part->z)+.5f;
        part->yaw=roundf(part->yaw/1.57079632679f)*1.57079632679f;
    }
    part->parent=-1;part->slot=-1;part->scale=1;part->y=0;
    QlcgGroundProfile ground;
    float x=part->x+(cx-region->center_cx)*CHUNK_SIZE,z=part->z+(cz-region->center_cz)*CHUNK_SIZE;
    if(!qlcg_region_ground_profile(region,x,z,foundation?spec.width*.005f:.5f,
            foundation?spec.depth*.005f:.5f,part->yaw,&ground)) return false;
    part->base_y=ground.high+(foundation?spec.lift*.01f:0);
    part->slope_x=part->slope_z=0;part->flags=QLCG_PART_ANCHOR;
    if(!foundation) return ground.high-ground.low<=.10005f;
    if(level && ground.slope_squared<=3.00001f) {
        float top=qlcg_lot_foundation_plane(level->world,cx,cz,part,level->ignore,ground.high);
        if(isfinite(top)) {
            level->matched=true;
            part->base_y=top;
            spec.lift=(uint16_t)lroundf((top-ground.high)*100);
        }
    }
    double drop=ceil((part->base_y-ground.low+.005)*4)*25;
    spec.drop=(uint16_t)fmin(12000,fmax(25,drop));
    int fitted=qlcg_building_foundation_fitted(part->model,spec);
    if(fitted<0) return false;
    part->model=fitted;
    return ground.slope_squared<=3.00001f;
}

static bool foundation_socket(const QlcgSettlementPart *host,QlcgSettlementPart *part,QlcgFoundationSpec spec) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    if(!item || (item->category!=QLCG_ITEM_FLOOR_TILE && !qlcg_lot_is_room_frame(part->model))) return false;
    float hx=spec.width*.005f,hz=spec.depth*.005f,u,v;
    if(item->category==QLCG_ITEM_FLOOR_TILE) {
        foundation_local(host,part->x,part->z,&u,&v);
        if(fabsf(u)>hx+.006f || fabsf(v)>hz+.006f) return false;
        u=floorf(qlcg_clampf(u+hx,0,2*hx-.001f))+.5f-hx;
        v=floorf(qlcg_clampf(v+hz,0,2*hz-.001f))+.5f-hz;
        float step=1.57079632679f;
        part->yaw=host->yaw+roundf((part->yaw-host->yaw)/step)*step;
        part->scale=1;
        frame_point(host,u,v,&part->x,&part->z);
    } else {
        QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
        int count=qlcg_lot_frame_feet(part,feet);
        if(!count) return false;
        for(int i=0;i<count;i++)
            if(!foundation_covers(host,spec,feet[i].x,feet[i].z,.008f)) return false;
    }
    part->yaw=remainderf(part->yaw,6.28318530718f);
    part->y=host->y;
    if(item->category==QLCG_ITEM_FRAME) part->y-=item->model.bounds_min[1]*part->scale;
    part->slot=0;part->flags=QLCG_PART_SURFACE;
    return true;
}

static bool roof_ornament_socket(const QlcgSettlementPart *host,QlcgSettlementPart *p,int role) {
    QlcgRoofSpec s;
    const QlcgBuildingItem *frame=qlcg_building_item_from_handle(host->model);
    if(!frame || frame->subtype!=QLCG_ITEM_ROOF_FRAME || !qlcg_building_roof_info(host->model,&s)) return false;
    if(role==ROOF_DECOR_DECK && s.shape!=ROOF_FLAT) return false;
    double w=(s.width+2*s.eave)*.005,d=(s.depth+2*s.eave)*.005,c=cos(host->yaw),sn=sin(host->yaw);
    double ox=p->x-host->x,oz=p->z-host->z,x=(c*ox+sn*oz)/host->scale,z=(c*oz-sn*ox)/host->scale;
    if(fabs(x)>w+.42 || fabs(z)>d+.42) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(p->model);
    if(!item || p->scale<=0) return false;
    const QlcgBuildingModel *m=&item->model;
    x=fmax(-w,fmin(w,x));z=fmax(-d,fmin(d,z));
    if(role==ROOF_DECOR_EAVE) {
        bool four_edges=s.shape==ROOF_FLAT || s.shape==ROOF_PYRAMID;
        int side=p->slot>=8 && p->slot<=11?p->slot-8:
            four_edges && w-fabs(x)<d-fabs(z)?(x>=0?1:3):(z>=0?0:2);
        p->slot=8+side;
        if(side&1) x=side==1?w:-w;else z=side==0?d:-d;
        p->yaw=host->yaw+(float)(side*1.5707963267948966);
    } else if(role==ROOF_DECOR_RIDGE && s.shape!=ROOF_FLAT) {
        z=s.shape==ROOF_SHED?-d:0;
        if(s.shape==ROOF_PYRAMID) x=0;
        p->slot=7;p->yaw=host->yaw;
    } else {
        double turn=p->yaw-host->yaw,ca=fabs(cos(turn)),sa=fabs(sin(turn));
        double hx=(ca*(m->bounds_max[0]-m->bounds_min[0])+sa*(m->bounds_max[2]-m->bounds_min[2]))*.5*p->scale;
        double hz=(sa*(m->bounds_max[0]-m->bounds_min[0])+ca*(m->bounds_max[2]-m->bounds_min[2]))*.5*p->scale;
        if(hx>w+.001 || hz>d+.001) return false;
        x=fmax(-w+hx,fmin(w-hx,x));z=fmax(-d+hz,fmin(d-hz,z));p->slot=6;
    }
    double t=INFINITY;
    for(int side=0;side<ROOF_END;side++) {
        QlcgRoofFace plane;
        if(qlcg_roof_face(&s,side,&plane)) qlcg_roof_hit(&plane,(double[]){x,100,z},(double[]){0,-1,0},&t,NULL,NULL);
    }
    if(!isfinite(t)) return false;
    frame_point(host,(float)x,(float)z,&p->x,&p->z);
    p->y=host->y+(float)(100-t+.045)*host->scale+
        (item->roof_clearance_mm*.001f-m->bounds_min[1])*p->scale;
    p->flags=QLCG_PART_SURFACE;
    return true;
}

bool qlcg_lot_roof_socket(const QlcgSettlementPart *host,QlcgSettlementPart *part,int face,int column,int row) {
    const QlcgBuildingItem *child=qlcg_building_item_from_handle(part->model);
    if(!child || !(host->scale>0)) return false;
    int ornament=qlcg_roof_ornament_role(part->model);
    if(ornament) return roof_ornament_socket(host,part,ornament);
    QlcgRoofSpec s;
    double anchor[3]={0};
    if(child->subtype==QLCG_ITEM_ROOF_FRAME) {
        unsigned cm[3];
        float scale=roundf(host->scale*1000)/1000;
        if(face!=0 || !qlcg_lot_frame_dimensions(host->model,scale,cm) ||
           !qlcg_building_roof_info(part->model,&s)) return false;
        if(!(s.manual&ROOF_MANUAL_WIDTH)) s.width=(uint16_t)cm[0];
        if(!(s.manual&ROOF_MANUAL_DEPTH)) s.depth=(uint16_t)cm[2];
        const QlcgBuildingModel *room=qlcg_lot_model(host->model);
        anchor[0]=(room->bounds_min[0]+room->bounds_max[0])*.5;
        anchor[1]=room->bounds_max[1];
        anchor[2]=(room->bounds_min[2]+room->bounds_max[2])*.5;
    } else {
        const QlcgBuildingItem *frame=qlcg_building_item_from_handle(host->model);
        if(!frame || frame->subtype!=QLCG_ITEM_ROOF_FRAME || !qlcg_building_roof_info(host->model,&s) ||
           (unsigned)face>=ROOF_FACE_COUNT || (unsigned)column>=64 || (unsigned)row>=64) return false;
        bool tile=child->category==QLCG_ITEM_ROOF;
        if(tile?face>=ROOF_END:child->category!=QLCG_ITEM_WALL || face<ROOF_END) return false;
        s.face=(uint8_t)face;s.column=(uint8_t)column;s.row=(uint8_t)row;s.manual=0;
        s.finish=(uint8_t)qlcg_building_item_roof_finish(part->model);
        QlcgBuildingModel bounds=*qlcg_lot_model(qlcg_building_item_card_handle(part->model));
        if(!qlcg_roof_bounds(&s,tile?QLCG_ITEM_ROOF_TILE:QLCG_ITEM_GABLE_WALL,&bounds,anchor)) return false;
    }
    int model=qlcg_building_roof_fitted(part->model,s);
    if(model<0) return false;
    part->model=model;part->slot=face;part->flags=0;
    frame_point(host,(float)anchor[0],(float)anchor[2],&part->x,&part->z);
    part->y=host->y+(float)anchor[1]*host->scale;part->yaw=host->yaw;part->scale=1;
    return true;
}

float qlcg_lot_frame_corner_distance(const QlcgSettlementPart *frame,int corner,float x,float z) {
    float local_x,local_z,px,pz;
    if(!frame_corner_anchor(frame,corner,&local_x,&local_z)) return INFINITY;
    frame_point(frame,local_x,local_z,&px,&pz);
    return hypotf(x-px,z-pz);
}

static float frame_corner_yaw(const QlcgSettlementPart *frame,int corner) {
    return remainderf(frame->yaw-corner*1.57079632679f,6.28318530718f);
}

static bool frame_pillar(const QlcgSettlementPart *frame,QlcgSettlementPart *pillar) {
    int corner=pillar->slot;
    if(corner<0) {
        float best=INFINITY;
        for(int i=0;i<4;i++) {
            float distance=qlcg_lot_frame_corner_distance(frame,i,pillar->x,pillar->z);
            if(distance<best) {best=distance;corner=i;}
        }
    }
    unsigned cm[3];
    float x,z;
    if(!frame_corner_anchor(frame,corner,&x,&z) ||
       !qlcg_lot_frame_dimensions(frame->model,frame->scale,cm)) return false;
    int handle=qlcg_building_item_fitted(pillar->model,0,cm[1],0);
    const QlcgBuildingModel *model=qlcg_lot_model(handle);
    if(!model) return false;
    const QlcgBuildingModel *host=qlcg_lot_model(frame->model);
    pillar->model=handle;pillar->slot=corner;pillar->flags=0;pillar->scale=1;
    frame_point(frame,x,z,&pillar->x,&pillar->z);
    pillar->y=frame->y+(float)host->bounds_min[1]*frame->scale-(float)model->bounds_min[1];
    pillar->yaw=frame_corner_yaw(frame,corner);
    return true;
}

bool qlcg_lot_wall_corner(const QlcgSettlementPart *frame,const QlcgSettlementPart *side,
                          const QlcgSettlementPart *next,int corner,QlcgSettlementPart *out) {
    if(!frame || !side || !next || !out || (unsigned)corner>=4 || side->slot!=corner ||
       next->slot!=((corner+1)&3) || side->parent<0 || next->parent!=side->parent ||
       !qlcg_lot_is_room_frame(frame->model) || ((side->flags|next->flags)&QLCG_PART_SURFACE)) return false;
    const QlcgBuildingItem *a=qlcg_building_item_from_handle(side->model);
    const QlcgBuildingItem *b=qlcg_building_item_from_handle(next->model);
    if(!a || !b || a->category!=QLCG_ITEM_WALL || b->category!=QLCG_ITEM_WALL) return false;
    int base_a=side->model,base_b=next->model;
    qlcg_building_item_fit_info(a->handle,&base_a,NULL,NULL,NULL);
    qlcg_building_item_fit_info(b->handle,&base_b,NULL,NULL,NULL);
    unsigned cm[3];
    if(base_a!=base_b || !qlcg_lot_frame_dimensions(frame->model,frame->scale,cm)) return false;
    int handle=qlcg_building_item_wall_corner(a->handle,cm[1]);
    const QlcgBuildingModel *model=qlcg_lot_model(handle);
    if(!model) return false;
    const QlcgBuildingModel *host=qlcg_lot_model(frame->model);
    QlcgSettlementPart result={.model=handle,.slot=corner,.parent=side->parent,
        .y=frame->y+(float)host->bounds_min[1]*frame->scale-(float)model->bounds_min[1],
        .yaw=frame_corner_yaw(frame,corner),.scale=1,
        .planned=frame->planned || side->planned || next->planned,.appearance=side->appearance};
    float x,z;
    corner_point(host,corner,&x,&z);
    frame_point(frame,x,z,&result.x,&result.z);
    uint32_t new_slots=next->appearance.mask&~result.appearance.mask;
    for(int i=0;i<QLCG_BMAT_COUNT;i++) if(new_slots&(1u<<i)) {
        result.appearance.slots[i]=next->appearance.slots[i];
        result.appearance.texture_depths[i]=next->appearance.texture_depths[i];
    }
    result.appearance.mask|=new_slots;
    *out=result;
    return true;
}

static bool frame_wall(const QlcgSettlementPart *host,QlcgSettlementPart *wall) {
    unsigned cm[3];
    if(!qlcg_lot_frame_dimensions(host->model,host->scale,cm)) return false;
    int side=wall->slot;
    if(side<0) {
        float best=INFINITY;
        for(int k=0;k<4;k++) {
            float distance=qlcg_lot_frame_edge_distance(host,k,wall->x,wall->z);
            if(distance<best) {best=distance;side=k;}
        }
    }
    if((unsigned)side>=4) return false;
    int handle=qlcg_building_item_fitted(wall->model,cm[(side&1)?2:0],cm[1],0);
    if(handle<0) return false;
    const QlcgBuildingModel *board=qlcg_lot_model(handle),*frame=qlcg_lot_model(host->model);
    const float *low=frame->bounds_min,*high=frame->bounds_max;
    float x=(float)(low[0]+high[0])*.5f*host->scale,z=(float)(low[2]+high[2])*.5f*host->scale;
    const float edge=(float)board->bounds_max[2];
    switch(side) {
    case 0: z=(float)high[2]*host->scale-edge;break;
    case 1: x=(float)high[0]*host->scale-edge;break;
    case 2: z=(float)low[2]*host->scale+edge;break;
    case 3: x=(float)low[0]*host->scale+edge;break;
    }
    float c=cosf(host->yaw),s=sinf(host->yaw);
    wall->model=handle;wall->slot=side;wall->flags=0;wall->scale=1;
    wall->x=host->x+c*x-s*z;wall->z=host->z+s*x+c*z;
    wall->y=host->y+(float)low[1]*host->scale-(float)board->bounds_min[1];
    wall->yaw=remainderf(host->yaw-side*1.57079632679f,6.28318530718f);
    return true;
}

static bool item_socket(const QlcgSettlementPart *host,QlcgSettlementPart *part,
                        const QlcgBuildingItem *item,const char *name) {
    const QlcgBuildingItem *support=qlcg_building_item_from_handle(host->model);
    if(!support) return false;
    int model=part->model;
    if(item->category==QLCG_ITEM_ROOF) {
        unsigned w,h,d;
        if(qlcg_lot_is_room_frame(host->model) &&
           qlcg_building_item_fit_info(host->model,NULL,&w,&h,&d)) {
            int fitted=qlcg_building_item_fitted(part->model,w,0,d);
            if(fitted<0) return false;
            model=fitted;
            item=qlcg_building_item_from_handle(fitted);
        }
        if(support->category!=QLCG_ITEM_FRAME || fabsf(support->mount_width-item->mount_width)>.005f ||
           fabsf(support->mount_depth-item->mount_depth)>.005f) return false;
    } else if(support->category!=QLCG_ITEM_WALL) return false;
    int ordinal=0;
    float best=INFINITY;
    QlcgSettlementPart closest=*part;
    for(int i=0;i<support->model.socket_count;i++) {
        const QlcgBuildingSocket *socket=&support->model.sockets[i];
        if(strcmp(socket->name,name)) continue;
        int slot=ordinal++;
        if(slot>15 || (part->slot>=0 && part->slot!=slot)) continue;
        if(item->category!=QLCG_ITEM_ROOF) {
            float width=support->mount_width,height=support->mount_height;
            bool opening=false;
            for(int j=0;j<support->opening_count;j++) if(support->openings[j].socket_index==i) {
                width=support->openings[j].width;height=support->openings[j].height;
                opening=true;
                break;
            }
            if(support->opening_count && !opening) continue;
            if(fabsf(width-item->mount_width)>.005f || fabsf(height-item->mount_height)>.005f) continue;
        }
        QlcgSettlementPart candidate=*part;
        candidate.model=model;
        align_socket(host,socket,&candidate);
        float distance=hypotf(candidate.x-part->x,candidate.z-part->z);
        if(distance>=best) continue;
        best=distance;
        candidate.slot=slot;
        closest=candidate;
    }
    if(!isfinite(best)) return false;
    *part=closest;
    return true;
}

QlcgBuildingItemKind qlcg_lot_decoration_surface(const QlcgBuildingItem *item) {
    if(!item) return QLCG_ITEM_NONE;
    switch(item->subtype) {
    case QLCG_ITEM_WALL_DECOR:
    case QLCG_ITEM_WALL_LAMP: return QLCG_ITEM_WALL_DECOR;
    case QLCG_ITEM_TABLE_DECOR:
    case QLCG_ITEM_TABLE_LAMP: return QLCG_ITEM_TABLE_DECOR;
    case QLCG_ITEM_FLOOR_DECOR:
    case QLCG_ITEM_FLOOR_LAMP: return QLCG_ITEM_FLOOR_DECOR;
    case QLCG_ITEM_PENDANT: return QLCG_ITEM_PENDANT;
    default: return QLCG_ITEM_NONE;
    }
}

static bool socket_surface(const QlcgBuildingItem *host,const char *min_name,const char *max_name,
                           float low[3],float high[3]) {
    const QlcgBuildingSocket *minimum=NULL,*maximum=NULL;
    for(int i=0;i<host->model.socket_count;i++) {
        const QlcgBuildingSocket *socket=&host->model.sockets[i];
        if(!strcmp(socket->name,min_name)) minimum=socket;
        if(!strcmp(socket->name,max_name)) maximum=socket;
    }
    if(!minimum || !maximum || maximum->position[0]<=minimum->position[0] ||
       maximum->position[2]<=minimum->position[2]) return false;
    for(int i=0;i<3;i++) {low[i]=(float)minimum->position[i];high[i]=(float)maximum->position[i];}
    return true;
}

bool qlcg_lot_horizontal_surface(const QlcgBuildingItem *host,float low[3],float high[3]) {
    QlcgRoofSpec roof;
    if(host && host->subtype==QLCG_ITEM_ROOF_FRAME && qlcg_building_roof_info(host->handle,&roof) && roof.shape==ROOF_FLAT) {
        high[0]=(roof.width+2*roof.eave)*.005f;high[2]=(roof.depth+2*roof.eave)*.005f;
        low[0]=-high[0];low[2]=-high[2];low[1]=high[1]=roof.height*.01f+.045f;
        return true;
    }
    return host && (host->category==QLCG_ITEM_TABLE || host->category==QLCG_ITEM_ROOF) &&
        socket_surface(host,"socket_surface_min","socket_surface_max",low,high);
}

bool qlcg_lot_hanging_surface(const QlcgBuildingItem *host,int slot,float low[3],float high[3]) {
    if(!host || (host->category!=QLCG_ITEM_ROOF && host->category!=QLCG_ITEM_FRAME) || slot<0 || slot>15) return false;
    BuildingCollider beam;
    if(qlcg_building_item_frame_beam(host->handle,slot,&beam)) {
        low[0]=beam.x-beam.half_x;low[1]=beam.bottom;low[2]=beam.z-beam.half_z;
        high[0]=beam.x+beam.half_x;high[1]=beam.bottom;high[2]=beam.z+beam.half_z;
        return true;
    }
    char min_name[24],max_name[24];
    snprintf(min_name,sizeof(min_name),"socket_hang_%02d_min",slot);
    snprintf(max_name,sizeof(max_name),"socket_hang_%02d_max",slot);
    return socket_surface(host,min_name,max_name,low,high);
}

static bool hanging_decoration(const QlcgSettlementPart *host,QlcgSettlementPart *fixture,
                               const QlcgBuildingItem *item) {
    if(!(host->scale>0) || !(fixture->scale>0) || fixture->slot>15) return false;
    const QlcgBuildingItem *support=qlcg_building_item_from_handle(host->model);
    const float c=cosf(host->yaw),s=sinf(host->yaw);
    const float dx=(fixture->x-host->x)/host->scale,dz=(fixture->z-host->z)/host->scale;
    const float x=c*dx+s*dz,z=c*dz-s*dx;
    const int start=fixture->slot>=0?fixture->slot:0,end=fixture->slot>=0?fixture->slot+1:16;
    for(int slot=start;slot<end;slot++) {
        float low[3],high[3];
        if(!qlcg_lot_hanging_surface(support,slot,low,high)) break;
        if(x<low[0]-.008f || x>high[0]+.008f || z<low[2]-.008f || z>high[2]+.008f) continue;
        const float px=qlcg_clampf(x,low[0],high[0]),pz=qlcg_clampf(z,low[2],high[2]);
        const float y=host->y+low[1]*host->scale-(float)item->model.bounds_max[1]*fixture->scale;
        if(y+(float)item->model.bounds_min[1]*fixture->scale<0) continue;
        fixture->x=host->x+(c*px-s*pz)*host->scale;
        fixture->z=host->z+(s*px+c*pz)*host->scale;
        fixture->y=y;fixture->slot=slot;fixture->flags=QLCG_PART_SURFACE;
        return true;
    }
    return false;
}

static bool horizontal_decoration(const QlcgSettlementPart *host,QlcgSettlementPart *fixture,
                                  const QlcgBuildingItem *item,QlcgBuildingItemKind surface) {
    if(!(host->scale>0) || !(fixture->scale>0) || fixture->slot>0) return false;
    const QlcgBuildingItem *support=qlcg_building_item_from_handle(host->model);
    if(!support || (surface==QLCG_ITEM_TABLE_DECOR)!=(support->category==QLCG_ITEM_TABLE)) return false;
    float low[3],high[3];
    if(!qlcg_lot_horizontal_surface(support,low,high)) return false;
    const float c=cosf(host->yaw),s=sinf(host->yaw);
    const float dx=(fixture->x-host->x)/host->scale,dz=(fixture->z-host->z)/host->scale;
    float x=c*dx+s*dz,z=c*dz-s*dx;
    const float *a=item->model.bounds_min,*b=item->model.bounds_max;
    const float r=fixture->scale/host->scale,turn=fixture->yaw-host->yaw;
    const float ca=cosf(turn),sa=sinf(turn);
    const float cx=(float)(a[0]+b[0])*.5f*r,cz=(float)(a[2]+b[2])*.5f*r;
    const float hx=(float)(b[0]-a[0])*.5f*r,hz=(float)(b[2]-a[2])*.5f*r;
    const float center_x=ca*cx-sa*cz,center_z=sa*cx+ca*cz;
    const float half_x=fabsf(ca)*hx+fabsf(sa)*hz,half_z=fabsf(sa)*hx+fabsf(ca)*hz;
    if(2*half_x>high[0]-low[0]+.001f || 2*half_z>high[2]-low[2]+.001f ||
       x<low[0]-.002f || x>high[0]+.002f || z<low[2]-.002f || z>high[2]+.002f) return false;
    x=qlcg_clampf(x,low[0]+half_x-center_x,high[0]-half_x-center_x);
    z=qlcg_clampf(z,low[2]+half_z-center_z,high[2]-half_z-center_z);
    fixture->x=host->x+(c*x-s*z)*host->scale;
    fixture->z=host->z+(s*x+c*z)*host->scale;
    fixture->y=host->y+low[1]*host->scale-(float)a[1]*fixture->scale;
    fixture->slot=0;
    fixture->flags=QLCG_PART_SURFACE;
    return true;
}

bool qlcg_lot_wall_surface(const QlcgSettlementPart *wall,QlcgSettlementPart *fixture) {
    const QlcgBuildingItem *board=qlcg_building_item_from_handle(wall->model);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(fixture->model);
    const bool decor=qlcg_lot_decoration_surface(item)==QLCG_ITEM_WALL_DECOR;
    if(!board || board->category!=QLCG_ITEM_WALL || board->subtype==QLCG_ITEM_GABLE_WALL || !(wall->scale>0) ||
       !item || (item->category!=QLCG_ITEM_DOOR && item->category!=QLCG_ITEM_WINDOW && !decor) ||
       (decor && !(fixture->scale>0))) return false;
    const QlcgBuildingModel *host=&board->model,*model=&item->model;
    const float *low=host->bounds_min,*high=host->bounds_max;
    const int axis=high[2]-low[2]>high[0]-low[0]?2:0,normal=2-axis;
    const bool window=item->category==QLCG_ITEM_WINDOW;
    int fitted=-1;
    if(window) {
        unsigned depth=(unsigned)lround((high[normal]-low[normal])*100.);
        fitted=qlcg_building_item_fitted(fixture->model,0,0,depth);
        if(fitted<0) return false;
        model=qlcg_lot_model(fitted);
    }
    const float ratio=decor?fixture->scale/wall->scale:1;
    const float width=(float)(model->bounds_max[0]-model->bounds_min[0])*ratio;
    const float height=(float)(model->bounds_max[1]-model->bounds_min[1])*ratio;
    if(width>high[axis]-low[axis]+.001 || height>high[1]-low[1]+.001) return false;
    const float c=cosf(wall->yaw),s=sinf(wall->yaw);
    const float dx=(fixture->x-wall->x)/wall->scale,dz=(fixture->z-wall->z)/wall->scale;
    float local[3]={c*dx+s*dz,0,c*dz-s*dx};
    const bool back=fixture->slot>=0?fixture->slot==1:local[normal]<(low[normal]+high[normal])*.5;
    if(fixture->slot>1) return false;
    local[axis]=qlcg_clampf(local[axis],(float)low[axis]+width*.5f,(float)high[axis]-width*.5f);
    const float edge=(float)(back?low[normal]:high[normal]);
    local[normal]=window?(float)(low[normal]+high[normal])*.5f:
        edge+(back?-1.f:1.f)*(.014f-(float)model->bounds_min[2]*ratio);
    if(window) fixture->model=fitted;
    fixture->x=wall->x+(c*local[0]-s*local[2])*wall->scale;
    fixture->z=wall->z+(s*local[0]+c*local[2])*wall->scale;
    float bottom=item->category==QLCG_ITEM_DOOR?(float)low[1]:(float)(low[1]+high[1]-height)*.5f;
    if(decor && isfinite(fixture->y))
        bottom=qlcg_clampf((fixture->y-wall->y)/wall->scale+(float)model->bounds_min[1]*ratio,
                           (float)low[1],(float)high[1]-height);
    fixture->y=wall->y+(bottom-(float)model->bounds_min[1]*ratio)*wall->scale;
    fixture->yaw=remainderf(wall->yaw+(axis==2?-1.57079632679f:0)+(back?3.14159265359f:0),6.28318530718f);
    if(!decor) fixture->scale=wall->scale;
    fixture->slot=back?1:0;
    fixture->flags=QLCG_PART_SURFACE;
    return true;
}

static float remap_surface_axis(float point,float before_min,float before_max,float after_min,float after_max) {
    if(before_max-before_min<.0001f) return (after_min+after_max)*.5f;
    return after_min+(point-before_min)*(after_max-after_min)/(before_max-before_min);
}

static bool follow_resized_surface(const QlcgSettlementPart *previous,const QlcgSettlementPart *host,
                                   QlcgSettlementPart *fixture) {
    const QlcgBuildingItem *old=qlcg_building_item_from_handle(previous->model);
    const QlcgBuildingItem *now=qlcg_building_item_from_handle(host->model);
    if(!old || !now || old->category!=now->category) return false;
    float old_min[3],old_max[3],new_min[3],new_max[3];
    const QlcgBuildingItemKind surface=qlcg_lot_decoration_surface(qlcg_building_item_from_handle(fixture->model));
    if(now->category==QLCG_ITEM_WALL) {
        for(int j=0;j<3;j++) {
            old_min[j]=(float)old->model.bounds_min[j];old_max[j]=(float)old->model.bounds_max[j];
            new_min[j]=(float)now->model.bounds_min[j];new_max[j]=(float)now->model.bounds_max[j];
        }
    } else if(surface==QLCG_ITEM_PENDANT) {
        if(!qlcg_lot_hanging_surface(old,fixture->slot,old_min,old_max) ||
           !qlcg_lot_hanging_surface(now,fixture->slot,new_min,new_max)) return false;
    } else if(!qlcg_lot_horizontal_surface(old,old_min,old_max) ||
              !qlcg_lot_horizontal_surface(now,new_min,new_max)) return false;

    float c=cosf(previous->yaw),s=sinf(previous->yaw);
    float dx=(fixture->x-previous->x)/previous->scale,dz=(fixture->z-previous->z)/previous->scale;
    float x=remap_surface_axis(c*dx+s*dz,old_min[0],old_max[0],new_min[0],new_max[0]);
    float z=remap_surface_axis(c*dz-s*dx,old_min[2],old_max[2],new_min[2],new_max[2]);
    float y=remap_surface_axis((fixture->y-previous->y)/previous->scale,old_min[1],old_max[1],new_min[1],new_max[1]);
    c=cosf(host->yaw);s=sinf(host->yaw);
    fixture->x=host->x+(c*x-s*z)*host->scale;fixture->z=host->z+(s*x+c*z)*host->scale;
    fixture->y=host->y+y*host->scale;
    fixture->yaw=remainderf(fixture->yaw+host->yaw-previous->yaw,6.28318530718f);
    return true;
}

bool qlcg_lot_follow(const QlcgSettlementPart *previous,const QlcgSettlementPart *host,QlcgSettlementPart *fixture) {
    QlcgFoundationSpec before,after;
    if(qlcg_building_foundation_info(previous->model,&before) && qlcg_building_foundation_info(host->model,&after)) {
        float x,z;
        foundation_local(previous,fixture->x,fixture->z,&x,&z);
        x+=((float)before.width-after.width)*.005f;
        z+=((float)before.depth-after.depth)*.005f;
        frame_point(host,x,z,&fixture->x,&fixture->z);
        fixture->yaw+=host->yaw-previous->yaw;
        return foundation_socket(host,fixture,after);
    }
    if((fixture->flags&QLCG_PART_SURFACE) && fixture->slot>=6 && qlcg_roof_ornament_role(fixture->model) &&
       qlcg_building_roof_info(previous->model,NULL)) {
        QlcgRoofSpec before,after;
        if(!qlcg_building_roof_info(previous->model,&before) || !qlcg_building_roof_info(host->model,&after)) return false;
        double dx=fixture->x-previous->x,dz=fixture->z-previous->z,c=cos(previous->yaw),s=sin(previous->yaw);
        float x=(float)((dx*c+dz*s)*(after.width+2.*after.eave)/((before.width+2.*before.eave)*previous->scale));
        float z=(float)((dz*c-dx*s)*(after.depth+2.*after.eave)/((before.depth+2.*before.eave)*previous->scale));
        frame_point(host,x,z,&fixture->x,&fixture->z);
        fixture->yaw=remainderf(fixture->yaw+host->yaw-previous->yaw,6.28318530718f);
        return roof_ornament_socket(host,fixture,qlcg_roof_ornament_role(fixture->model));
    }
    if(fixture->flags&QLCG_PART_SURFACE) {
        if(previous->model!=host->model && follow_resized_surface(previous,host,fixture))
            return qlcg_lot_socket(host,fixture);
        float ratio=host->scale/previous->scale;
        float c=cosf(host->yaw-previous->yaw)*ratio,s=sinf(host->yaw-previous->yaw)*ratio;
        float x=fixture->x-previous->x,z=fixture->z-previous->z;
        fixture->x=host->x+c*x-s*z;
        fixture->z=host->z+s*x+c*z;
        if(qlcg_lot_is_room_frame(fixture->model) ||
           (fixture->slot==QLCG_ROOM_FLOOR_SLOT && qlcg_lot_is_room_frame(host->model) && qlcg_lot_room_floor_item(fixture->model)))
            fixture->yaw=remainderf(fixture->yaw+host->yaw-previous->yaw,6.28318530718f);
        else if(qlcg_lot_decoration_surface(qlcg_building_item_from_handle(fixture->model))) {
            fixture->y=host->y+(fixture->y-previous->y)*ratio;
            fixture->scale*=ratio;
            fixture->yaw=remainderf(fixture->yaw+host->yaw-previous->yaw,6.28318530718f);
        }
    }
    return qlcg_lot_socket(host,fixture);
}

bool qlcg_lot_socket(const QlcgSettlementPart *room,QlcgSettlementPart *door) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(door->model);
    QlcgFoundationSpec foundation;
    if(qlcg_building_foundation_info(room->model,&foundation)) return foundation_socket(room,door,foundation);
    if((door->flags&QLCG_PART_SURFACE) && door->slot==QLCG_ROOM_FLOOR_SLOT &&
       qlcg_lot_is_room_frame(room->model) && qlcg_lot_room_floor_item(door->model))
        return room_floor_socket(room,door,item);
    if((door->flags&QLCG_PART_SURFACE) && door->slot==QLCG_FRAME_SUPPORT_SLOT && qlcg_lot_is_room_frame(door->model)) {
        QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
        int count=qlcg_lot_frame_feet(door,feet);
        if(!qlcg_lot_frame_supports_feet(room,feet,count)) return false;
        door->y=room->y+qlcg_lot_model(room->model)->bounds_max[1]*room->scale-item->model.bounds_min[1]*door->scale;
        door->yaw=remainderf(door->yaw,6.28318530718f);
        return true;
    }
    if((door->flags&QLCG_PART_SURFACE) && door->slot>=6 && qlcg_roof_ornament_role(door->model))
        return roof_ornament_socket(room,door,qlcg_roof_ornament_role(door->model));
    QlcgRoofSpec roof;
    if(qlcg_building_roof_info(door->model,&roof))
        return qlcg_lot_roof_socket(room,door,roof.face,roof.column,roof.row);
    if(item && item->category==QLCG_ITEM_WALL) return frame_wall(room,door);
    if(item && item->category==QLCG_ITEM_PILLAR) return frame_pillar(room,door);
    if(door->flags&QLCG_PART_SURFACE) {
        const QlcgBuildingItemKind surface=qlcg_lot_decoration_surface(item);
        if(surface==QLCG_ITEM_PENDANT) return hanging_decoration(room,door,item);
        if(surface==QLCG_ITEM_TABLE_DECOR || surface==QLCG_ITEM_FLOOR_DECOR)
            return horizontal_decoration(room,door,item,surface);
        return qlcg_lot_wall_surface(room,door);
    }
    if(item && item->subtype==QLCG_ITEM_CHAIR) return chair_socket(room,door,&item->model);
    const char *mount=qlcg_building_item_socket(item);
    if(mount) return item_socket(room,door,item,mount);
    const QlcgBuildingModel *m=qlcg_lot_model(room->model);
    if(!m || m->kind!=QLCG_BUILDING_ROOM) return false;
    int default_door=qlcg_lot_default_door(room->model);
    if(default_door>=0 && door->model!=default_door) {
        const QlcgBuildingModel *actual=qlcg_lot_model(door->model);
        if(actual && actual->kind==QLCG_BUILDING_DOOR) {
            const QlcgBuildingModel *wanted=qlcg_lot_model(default_door);
            if(strcmp(actual->pack,wanted->pack) || actual->plot_size[0]!=wanted->plot_size[0] ||
               actual->plot_size[1]!=wanted->plot_size[1]) return false;
        }
    }
    bool manor=qlcg_lot_manor_id(room->model);
    int ordinal=0;
    float best=INFINITY;
    QlcgSettlementPart closest=*door;
    for(int j=0;j<m->socket_count;j++) {
        const QlcgBuildingSocket *socket=m->sockets+j;
        if(strcmp(socket->name,"socket_door") && !(manor && !strncmp(socket->name,"socket_door_",12) &&
            socket->name[12] && strspn(socket->name+12,"0123456789")==strlen(socket->name+12))) continue;
        int slot=ordinal++;
        if(manor && door->slot>=0 && door->slot!=slot) continue;
        QlcgSettlementPart candidate=*door;
        align_socket(room,socket,&candidate);
        float distance=hypotf(candidate.x-door->x,candidate.z-door->z);
        if(distance>=best) continue;
        best=distance;
        if(manor) candidate.slot=slot;
        closest=candidate;
        if(!manor || door->slot>=0) break;
    }
    if(!isfinite(best)) return false;
    *door=closest;return true;
}
bool qlcg_lot_is_seat(int id) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    return item && item->category==QLCG_ITEM_SEAT;
}
bool qlcg_lot_is_chair(int id) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    return item && item->subtype==QLCG_ITEM_CHAIR;
}
bool qlcg_lot_mounted_item(const QlcgSettlementPart *part) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    QlcgWindowOpening opening;
    return (part->flags&QLCG_PART_SURFACE) || qlcg_building_window_opening(part->model,&opening) ||
        qlcg_building_roof_info(part->model,NULL) || (item && item->category==QLCG_ITEM_ROOF_DECOR) ||
        qlcg_building_item_socket(item) ||
        (part->parent>=0 && item && (item->category==QLCG_ITEM_WALL || item->category==QLCG_ITEM_PILLAR ||
                                   item->subtype==QLCG_ITEM_CHAIR));
}
bool qlcg_lot_is_wall(int id) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    return qlcg_building_item_handmade(item) && (item->category==QLCG_ITEM_WALL || item->category==QLCG_ITEM_FENCE);
}
bool qlcg_lot_is_pillar(int id) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    return item && item->category==QLCG_ITEM_PILLAR;
}
void qlcg_lot_models_init(void) {
    qlcg_building_items_init();
}
void qlcg_lot_models_free(void) {
    qlcg_extra_free();
    qlcg_building_items_free();
}
