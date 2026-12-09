#include "world_lot_internal.h"
#include "world_lot.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/model/buildings/flag_plot.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool qlcg_lot_preset(QlcgLot *lot,int pack,uint32_t seed,int turn) {
    if(pack>=qlcg_camp_pack_count()) return qlcg_extra_preset(lot,pack,seed,turn);
    QlcgCampLayout layout;
    if(!qlcg_camp_generate(pack,seed,&layout)) return false;
    float angle=turn*1.57079632679f,c=cosf(angle),s=sinf(angle);
    for(int i=0;i<layout.count;i++) {
        QlcgSettlementPart *p=layout.parts+i;
        float x=p->x,z=p->z;
        p->x=c*x-s*z;p->z=s*x+c*z;p->yaw+=angle;
    }
    QlcgLot src={.type=LOT_PRESET,.pack=pack,.turn=turn,.seed=seed,.count=layout.count,.parts=layout.parts};
    return qlcg_lot_copy(lot,&src);
}
typedef struct { float x,z,rx,rz,c,s; } Footprint;
static Footprint footprint(const QlcgSettlementPart *p) {
    const QlcgBuildingModel *m=qlcg_lot_model(p->model);
    const float *lo=m->bounds_min,*hi=m->bounds_max;
    float x=(float)(hi[0]+lo[0])*.5f*p->scale,z=(float)(hi[2]+lo[2])*.5f*p->scale;
    float c=cosf(p->yaw),s=sinf(p->yaw);
    if((m->kind==QLCG_BUILDING_ROOM || (m->kind==QLCG_BUILDING_YARD && (qlcg_lot_manor_id(p->model) ||
        (hi[0]-lo[0]>=7.6 && hi[2]-lo[2]>=7.6)))) && m->plot_size[0]>0 && m->plot_size[2]>0)
        return (Footprint){p->x,p->z,(float)m->plot_size[0]*.5f*p->scale,(float)m->plot_size[2]*.5f*p->scale,c,s};
    return (Footprint){p->x+c*x-s*z,p->z+s*x+c*z,(float)(hi[0]-lo[0])*.5f*p->scale,
        (float)(hi[2]-lo[2])*.5f*p->scale,c,s};
}
static float extent(Footprint a,float x,float z) {
    return a.rx*fabsf(a.c*x+a.s*z)+a.rz*fabsf(-a.s*x+a.c*z);
}
static bool overlap(Footprint a,Footprint b) {
    float axes[4][2]={{a.c,a.s},{-a.s,a.c},{b.c,b.s},{-b.s,b.c}};
    for(int i=0;i<4;i++) {
        float x=axes[i][0],z=axes[i][1];
        if(fabsf((a.x-b.x)*x+(a.z-b.z)*z)>=extent(a,x,z)+extent(b,x,z)-.01f) return false;
    }
    return true;
}
static float footprint_corner_gap(Footprint a,Footprint b) {
    float dx=a.x-b.x,dz=a.z-b.z;
    float x=dx*b.c+dz*b.s,z=dz*b.c-dx*b.s;
    float c=a.c*b.c+a.s*b.s,s=a.s*b.c-a.c*b.s;
    float nearest=INFINITY;
    for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2) {
        float gap_x=fmaxf(0,fabsf(x+i*a.rx*c-j*a.rz*s)-b.rx);
        float gap_z=fmaxf(0,fabsf(z+i*a.rx*s+j*a.rz*c)-b.rz);
        nearest=fminf(nearest,gap_x*gap_x+gap_z*gap_z);
    }
    return nearest;
}

static const float foundation_reach=48.f+QLCG_FOUNDATION_MAX_SIDE_CM*.0070710678f;

float qlcg_lot_foundation_plane(const MacroWorld *world,int cx,int cz,const QlcgSettlementPart *part,
                                const QlcgSettlementPart *ignore,float ground_high) {
    if(!world) return NAN;
    const float gap_limit=1.f;
    /* 计入跨区存放的地基中心 */
    const float reach=foundation_reach+gap_limit;
    Footprint a=footprint(part);
    float rx=extent(a,1,0),rz=extent(a,0,1);
    int west=(int)ceilf((a.x-rx-reach)/CHUNK_SIZE),east=(int)floorf((a.x+rx+reach)/CHUNK_SIZE);
    int north=(int)ceilf((a.z-rz-reach)/CHUNK_SIZE),south=(int)floorf((a.z+rz+reach)/CHUNK_SIZE);
    float nearest=INFINITY,top=NAN;
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        const QlcgLot *lot=qlcg_lot_at(world,cx+x,cz+z);
        if(!lot || lot->type!=LOT_CUSTOM) continue;
        for(int i=0;i<lot->count;i++) {
            const QlcgSettlementPart *ref=lot->parts+i;
            float lift=ref->base_y-ground_high;
            if(ref==ignore || ref->flags!=QLCG_PART_ANCHOR || !(lift>=0 && lift<=QLCG_FOUNDATION_MAX_LIFT_CM*.01f) ||
               !qlcg_building_foundation_info(ref->model,NULL)) continue;
            Footprint b=footprint(ref);
            b.x+=x*CHUNK_SIZE;b.z+=z*CHUNK_SIZE;
            if(fabsf(a.x-b.x)>rx+extent(b,1,0)+gap_limit || fabsf(a.z-b.z)>rz+extent(b,0,1)+gap_limit ||
               overlap(a,b)) continue;
            float gap=fminf(footprint_corner_gap(a,b),footprint_corner_gap(b,a));
            if(gap<=gap_limit*gap_limit && gap<nearest) {
                nearest=gap;top=ref->base_y;
            }
        }
    }
    return top;
}

typedef struct { float height;const QlcgSettlementPart *deck;int parent; } FootSupport;

static void foundation_check_feet(const QlcgSettlementPart *deck,int parent,float dx,float dz,
                                  const QlcgFrameFoot *feet,FootSupport *support,int count) {
    if(deck->flags!=QLCG_PART_ANCHOR || !qlcg_building_foundation_info(deck->model,NULL)) return;
    const float top=deck->base_y+deck->y;
    for(int i=0;i<count;i++) {
        float current=support[i].height;
        if(isfinite(current) && (support[i].deck?top<current:top<current-QLCG_FRAME_SUPPORT_TOLERANCE)) continue;
        if(support[i].deck && top==current && support[i].parent>=0) continue;
        if(qlcg_lot_foundation_covers_foot(deck,feet[i].x-dx,feet[i].z-dz))
            support[i]=(FootSupport){top,deck,parent};
    }
}

QlcgFrameSupport qlcg_lot_frame_support(const MacroWorld *world,const RegionData *region,int cx,int cz,
                                       const QlcgSettlementPart *frame,const QlcgFoundationChange *change) {
    QlcgFrameSupport result={NAN,NAN,-1,false};
    if(!world || !region) return result;
    QlcgFrameFoot feet[QLCG_FRAME_MAX_FEET];
    FootSupport support[QLCG_FRAME_MAX_FEET];
    int count=qlcg_lot_frame_feet(frame,feet);
    if(!count) return result;
    float left=INFINITY,right=-INFINITY,front=INFINITY,back=-INFINITY;
    float rx=(cx-region->center_cx)*CHUNK_SIZE,rz=(cz-region->center_cz)*CHUNK_SIZE;
    for(int i=0;i<count;i++) {
        float x=feet[i].x,z=feet[i].z;
        left=fminf(left,x);right=fmaxf(right,x);
        front=fminf(front,z);back=fmaxf(back,z);
        support[i]=(FootSupport){qlcg_region_height_at(region,rx+x,rz+z),NULL,-1};
    }
    float reach=foundation_reach+.008f;
    int west=(int)ceilf((left-reach)/CHUNK_SIZE),east=(int)floorf((right+reach)/CHUNK_SIZE);
    int north=(int)ceilf((front-reach)/CHUNK_SIZE),south=(int)floorf((back+reach)/CHUNK_SIZE);
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        const QlcgLot *lot=qlcg_lot_at(world,cx+x,cz+z);
        if(!lot || lot->type!=LOT_CUSTOM) continue;
        for(int i=0;i<lot->count;i++) {
            const QlcgSettlementPart *deck=lot->parts+i;
            if(change && (deck==change->before || (change->skip && change->skip(lot,cx+x,cz+z,i,change->context)))) continue;
            foundation_check_feet(deck,x || z?-1:i,x*CHUNK_SIZE,z*CHUNK_SIZE,feet,support,count);
        }
    }
    if(change && change->after)
        foundation_check_feet(change->after,-1,(change->cx-cx)*CHUNK_SIZE,(change->cz-cz)*CHUNK_SIZE,feet,support,count);
    float low=INFINITY,high=-INFINITY;
    bool complete=true;
    result.parent=support[0].parent;
    for(int i=0;i<count;i++) {
        result.on_deck|=support[i].deck!=NULL;
        if(support[i].deck!=support[0].deck) result.parent=-1;
        if(!isfinite(support[i].height)) complete=false;
        low=fminf(low,support[i].height);high=fmaxf(high,support[i].height);
    }
    if(complete) {result.low=low;result.high=high;}
    return result;
}

static Footprint placement_footprint(const QlcgLot *lot,const QlcgSettlementPart *p) {
    /* 挂门附属件以门位计占地 */
    if(p->parent>=0 && p->parent<lot->count && qlcg_lot_manor_id(lot->parts[p->parent].model))
        return (Footprint){p->x,p->z,0,0,1,0};
    return footprint(p);
}

unsigned qlcg_lot_frame_corners(const QlcgLot *lot,int frame,bool scene,QlcgSettlementPart out[4]) {
    if(!lot || lot->type!=LOT_CUSTOM || (unsigned)frame>=(unsigned)lot->count || !out) return 0;
    const QlcgSettlementPart *host=lot->parts+frame;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(host->model);
    if(!item || !qlcg_lot_is_room_frame(host->model) || (scene && host->work_left)) return 0;
    const QlcgSettlementPart *walls[4]={0};
    unsigned occupied=0,duplicate=0;
    for(int i=frame+1;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        if(p->parent!=frame || (unsigned)p->slot>=4 || (p->flags&QLCG_PART_SURFACE) || (scene && p->work_left)) continue;
        const QlcgBuildingItem *mount=qlcg_building_item_from_handle(p->model);
        if(!mount) continue;
        if(mount->category==QLCG_ITEM_PILLAR) occupied|=1u<<p->slot;
        if(mount->category==QLCG_ITEM_WALL) {
            if(walls[p->slot]) duplicate|=1u<<p->slot;
            walls[p->slot]=p;
        }
    }
    unsigned mask=0;
    for(int k=0;k<4;k++) {
        int next=(k+1)&3;
        if(!(occupied&(1u<<k)) && !(duplicate&((1u<<k)|(1u<<next))) &&
           qlcg_lot_wall_corner(host,walls[k],walls[next],k,out+k)) mask|=1u<<k;
    }
    return mask;
}

static bool frame_collision(const QlcgSettlementPart *frame,const QlcgBuildingModel *model,
                            Footprint other,float low,float high) {
    float c=cosf(frame->yaw),s=sinf(frame->yaw);
    for(int i=0;i<model->collider_count;i++) {
        BuildingCollider collider;
        if(!qlcg_building_collider_at(model,i,&collider))continue;
        const BuildingCollider *box=&collider;
        if(high<=frame->y+box->bottom*frame->scale+.01f ||
           low>=frame->y+box->top*frame->scale-.01f) continue;
        float x=box->x*frame->scale,z=box->z*frame->scale;
        Footprint support={frame->x+c*x-s*z,frame->z+s*x+c*z,
            box->half_x*frame->scale,box->half_z*frame->scale,c,s};
        if(overlap(support,other)) return true;
    }
    return model->collider_count==0;
}

static bool parts_overlap(const QlcgSettlementPart *a,Footprint fa,const QlcgSettlementPart *b,Footprint fb) {
    const QlcgBuildingItem *ia=qlcg_building_item_from_handle(a->model),*ib=qlcg_building_item_from_handle(b->model);
    if(ia && ib) {
        int left=ia->category,right=ib->category;
        if(right==QLCG_ITEM_FLOOR_TILE) {left=ib->category;right=ia->category;}
        if(left==QLCG_ITEM_FLOOR_TILE &&
           (right==QLCG_ITEM_FRAME || right==QLCG_ITEM_WALL || right==QLCG_ITEM_PILLAR ||
            right==QLCG_ITEM_DOOR || right==QLCG_ITEM_WINDOW)) return false;
    }
    bool same_wall=a->parent>=0 && a->parent==b->parent && (a->flags&b->flags&QLCG_PART_SURFACE) && ia && ib;
    if(same_wall && ((ia->category==QLCG_ITEM_WINDOW && ib->category==QLCG_ITEM_DOOR) ||
                     (ib->category==QLCG_ITEM_WINDOW && ia->category==QLCG_ITEM_DOOR))) {
        /* 门洞占满墙体双向厚度 */
        float along=(fb.x-fa.x)*fa.c+(fb.z-fa.z)*fa.s;
        fb.x=fa.x+along*fa.c;fb.z=fa.z+along*fa.s;
    }
    if(!overlap(fa,fb)) return false;
    if(!ia && !ib) return true;
    const QlcgBuildingModel *ma=qlcg_lot_model(a->model),*mb=qlcg_lot_model(b->model);
    float a0=a->y+(float)ma->bounds_min[1]*a->scale,a1=a->y+(float)ma->bounds_max[1]*a->scale;
    float b0=b->y+(float)mb->bounds_min[1]*b->scale,b1=b->y+(float)mb->bounds_max[1]*b->scale;
    if(a1<=b0+.01f || b1<=a0+.01f) return false;
    if(same_wall) {
        /* 帘幕与窗共用墙面空间 */
        if((ia->category==QLCG_ITEM_WINDOW && ib->subtype==QLCG_ITEM_WALL_DECOR) ||
           (ib->category==QLCG_ITEM_WINDOW && ia->subtype==QLCG_ITEM_WALL_DECOR)) return false;
    }
    if(ia && ia->category==QLCG_ITEM_FRAME && !frame_collision(a,ma,fb,b0,b1)) return false;
    return !ib || ib->category!=QLCG_ITEM_FRAME || frame_collision(b,mb,fa,a0,a1);
}

/* 坐标已扣除地表高程与坡度 */
bool qlcg_lot_wall_aperture_at(const QlcgLot *lot,int wall,float x,float y,float z) {
    if(!lot || lot->type!=LOT_CUSTOM || (unsigned)wall>=(unsigned)lot->count) return false;
    const QlcgBuildingItem *host=qlcg_building_item_from_handle(lot->parts[wall].model);
    if(!host || (host->category!=QLCG_ITEM_WALL && host->category!=QLCG_ITEM_FRAME)) return false;
    bool frame=host->category==QLCG_ITEM_FRAME;
    for(int i=wall+1;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        if(!(p->flags&QLCG_PART_SURFACE) || p->work_left || p->parent<0) continue;
        const QlcgSettlementPart *board=lot->parts+p->parent;
        if(frame?(board->parent!=wall || board->work_left):p->parent!=wall) continue;
        QlcgWindowOpening opening;
        if(!qlcg_building_window_opening(p->model,&opening)) continue;
        float c=cosf(p->yaw),s=sinf(p->yaw);
        if(frame) {
            const QlcgBuildingModel *model=qlcg_lot_model(p->model);
            float depth=((z-p->z)*c-(x-p->x)*s)/p->scale;
            if(fabsf(depth)>.35f+fmax(fabs(model->bounds_min[2]),fabs(model->bounds_max[2]))) continue;
        }
        float u=((x-p->x)*c+(z-p->z)*s)/p->scale;
        float v=(y-p->y)/p->scale;
        float a=fabsf((u-opening.x)/opening.half_width),b=fabsf((v-opening.y)/opening.half_height);
        if(opening.diamond?a+b<1.f:a<1.f && b<1.f) return true;
    }
    return false;
}

bool qlcg_lot_fits_rect(const QlcgLot *lot,const QlcgSettlementPart *p,QlcgParcel r) {
    Footprint a=placement_footprint(lot,p);
    float rx=extent(a,1,0),rz=extent(a,0,1);
    /* 柱套按框锚点归属地块 */
    if(qlcg_lot_internal_mounted_pillar(p)) {a.x=p->x;a.z=p->z;rx=rz=0;}
    return a.x-rx>=r.x-.01f && a.x+rx<=r.x+r.width+.01f &&
           a.z-rz>=r.z-.01f && a.z+rz<=r.z+r.depth+.01f;
}
QlcgParcel qlcg_lot_footprint(const QlcgLot *lot) {
    if(lot->type!=LOT_PRESET && lot->type!=LOT_FLAG)
        return (QlcgParcel){-16-32*lot->offset_x,-16-32*lot->offset_z,32*(lot->extra_x+1),32*(lot->extra_z+1),lot->type};
    QlcgParcel r={-16,-16,32,32,lot->type,lot->seed,(uint8_t)lot->pack,(uint8_t)lot->turn};
    if(!lot->count) return r;
    for(int axis=0;axis<2;axis++) {
        int *size=axis?&r.depth:&r.width,*origin=axis?&r.z:&r.x;
        for(int span=16;span<32;span+=8) {
            *size=span;*origin=-span/2;
            bool fits=true;
            for(int i=0;i<lot->count && fits;i++) fits=qlcg_lot_fits_rect(lot,lot->parts+i,r);
            if(fits) break;
            *size=32;*origin=-16;
        }
    }
    return r;
}
bool qlcg_lot_fits(const QlcgLot *lot,const QlcgSettlementPart *p) {
    if(lot->parcel_count) {
        const QlcgSettlementPart *root=p;
        while(root->parent>=0 && root->parent<lot->count) root=lot->parts+root->parent;
        const QlcgParcel *r=qlcg_parcel_at(lot,root->x,root->z);
        return r && qlcg_lot_fits_rect(lot,p,*r);
    }
    return qlcg_lot_fits_rect(lot,p,(QlcgParcel){-16-32*lot->offset_x,-16-32*lot->offset_z,
        32*(lot->extra_x+1),32*(lot->extra_z+1),lot->type});
}
bool qlcg_lot_branch_contains(const QlcgLot *lot,int root,int index) {
    if(!lot || root<0 || index>=lot->count) return false;
    while(index>root) index=lot->parts[index].parent;
    return index==root;
}
bool qlcg_lot_overlaps(const QlcgLot *lot,const QlcgSettlementPart *p,int ignore) {
    if(!lot) return false;
    Footprint a=footprint(p);
    for(int i=0;i<lot->count;i++)
        if(!qlcg_lot_branch_contains(lot,ignore,i) &&
           parts_overlap(p,a,lot->parts+i,footprint(lot->parts+i))) return true;
    return false;
}
static bool roof_wall_joint(const QlcgLot *lot,const QlcgSettlementPart *cover,const QlcgSettlementPart *wall) {
    if((unsigned)cover->parent>=(unsigned)lot->count || wall->parent<0 ||
       lot->parts[cover->parent].parent!=wall->parent) return false;
    const QlcgBuildingItem *a=qlcg_building_item_from_handle(cover->model),*b=qlcg_building_item_from_handle(wall->model);
    return a && (a->subtype==QLCG_ITEM_ROOF_TILE || a->subtype==QLCG_ITEM_GABLE_WALL) &&
        b && (b->category==QLCG_ITEM_WALL || b->category==QLCG_ITEM_PILLAR);
}
bool qlcg_lot_placeable(const QlcgLot *lot,const QlcgSettlementPart *p,int ignore) {
    if(!lot || !p || !qlcg_lot_model(p->model) || qlcg_lot_internal_derived_wall_corner(p->model)) return false;
    if(!qlcg_lot_internal_valid_ground_part(p,qlcg_building_item_from_handle(p->model))) return false;
    if(p->planting_count && (lot->type!=LOT_CUSTOM || !qlcg_lot_internal_valid_plantings(p))) return false;
    Footprint a=placement_footprint(lot,p);
    if(!qlcg_lot_fits(lot,p) || (qlcg_lot_internal_mounted_pillar(p) && qlcg_lot_internal_pillar_slot_taken(lot,p,ignore))) return false;
    for(int i=0;i<lot->count;i++) {
        if(i==p->parent || (p->parent>=0 && qlcg_lot_branch_contains(lot,i,p->parent)) ||
           qlcg_lot_branch_contains(lot,ignore,i) ||
            (p->parent>=0 && lot->parts[i].parent==p->parent &&
             !((p->flags|lot->parts[i].flags)&QLCG_PART_SURFACE) && !qlcg_lot_is_chair(p->model))) continue;
        if(p->parent>=0 && p->parent==lot->parts[i].parent && qlcg_building_roof_info(lot->parts[p->parent].model,NULL) &&
           (((p->flags&QLCG_PART_SURFACE) && qlcg_building_roof_info(lot->parts[i].model,NULL)) ||
            ((lot->parts[i].flags&QLCG_PART_SURFACE) && qlcg_building_roof_info(p->model,NULL)))) continue;
        if(parts_overlap(p,a,lot->parts+i,placement_footprint(lot,lot->parts+i)) &&
           !roof_wall_joint(lot,p,lot->parts+i) && !roof_wall_joint(lot,lot->parts+i,p)) return false;
    }
    return true;
}
int qlcg_lot_pick(const QlcgLot *lot,float x,float z,float pad) {
    return qlcg_lot_pick_visible(lot,x,z,pad,NULL);
}
int qlcg_lot_pick_visible(const QlcgLot *lot,float x,float z,float pad,const uint8_t *hidden) {
    int picked=-1,elevated=-1;
    if(lot) for(int i=lot->count-1;i>=0;i--) {
        if(hidden && hidden[i]) continue;
        const QlcgSettlementPart *part=&lot->parts[i];
        if(picked>=0 && !qlcg_lot_internal_mounted_pillar(part)) continue;
        const QlcgBuildingModel *model=qlcg_lot_model(part->model);
        if(!model) continue;
        Footprint a=footprint(part);
        float dx=x-a.x,dz=z-a.z;
        if(fabsf(dx*a.c+dz*a.s)>a.rx+pad || fabsf(-dx*a.s+dz*a.c)>a.rz+pad) continue;
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
        if(part->parent>=0 && item && item->category==QLCG_ITEM_PILLAR) return i;
        if(!item || (item->category!=QLCG_ITEM_ROOF && item->category!=QLCG_ITEM_FRAME)) {picked=i;continue;}
        if(item->category==QLCG_ITEM_FRAME &&
           frame_collision(part,model,(Footprint){x,z,pad,pad,1,0},-INFINITY,INFINITY)) {picked=i;continue;}
        if(elevated<0) elevated=i;
    }
    return picked>=0?picked:elevated;
}
bool qlcg_lot_door(const QlcgLot *lot,QlcgSettlementPart *door) {
    return qlcg_lot_door_visible(lot,door,NULL);
}
bool qlcg_lot_door_visible(const QlcgLot *lot,QlcgSettlementPart *door,const uint8_t *hidden) {
    float best=4;QlcgSettlementPart result=*door;
    for(int i=0;i<lot->count;i++) {
        if(hidden && hidden[i]) continue;
        QlcgSettlementPart p=*door;
        if(qlcg_lot_manor_id(lot->parts[i].model)) p.slot=-1;
        if(!qlcg_lot_socket(lot->parts+i,&p)) continue;
        float distance=hypotf(p.x-door->x,p.z-door->z);
        if(distance<best) {best=distance;p.parent=i;result=p;}
    }
    *door=result;return best<4;
}

static bool same_mount_slot(const QlcgSettlementPart *a,const QlcgSettlementPart *b) {
    if(a->slot!=b->slot || ((a->flags|b->flags)&QLCG_PART_SURFACE)) return false;
    const QlcgBuildingItem *ia=qlcg_building_item_from_handle(a->model),*ib=qlcg_building_item_from_handle(b->model);
    if(ia && ib) {
        if(ia->subtype==QLCG_ITEM_ROOF_TILE && ib->subtype==QLCG_ITEM_ROOF_TILE) {
            QlcgRoofSpec x,y;
            return qlcg_building_roof_info(a->model,&x) && qlcg_building_roof_info(b->model,&y) &&
                x.column==y.column && x.row==y.row;
        }
        if((ia->subtype==QLCG_ITEM_ROOF_FRAME && ib->category==QLCG_ITEM_ROOF) ||
           (ib->subtype==QLCG_ITEM_ROOF_FRAME && ia->category==QLCG_ITEM_ROOF)) return true;
    }
    return !ia || !ib || ia->category==ib->category;
}

int qlcg_lot_roof_cover_at(const QlcgLot *lot,int host,int face,int column,int row) {
    if(!lot || (unsigned)host>=(unsigned)lot->count) return -1;
    for(int i=host+1;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        QlcgRoofSpec s;
        if(p->parent==host && p->slot==face && qlcg_building_roof_info(p->model,&s) &&
           s.face==face && s.column==column && s.row==row) return i;
    }
    return -1;
}

int qlcg_lot_floor_tile_at(const QlcgLot *lot,const QlcgSettlementPart *tile) {
    if(!lot || !tile) return -1;
    for(int i=0;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        if(p->parent!=tile->parent || fabsf(p->x-tile->x)>.008f || fabsf(p->z-tile->z)>.008f) continue;
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(p->model);
        if(item && item->category==QLCG_ITEM_FLOOR_TILE) return i;
    }
    return -1;
}

bool qlcg_lot_attach_roof_at(const QlcgLot *lot,int host,QlcgSettlementPart *part,int face,int column,int row,int ignore) {
    if(!lot || lot->type!=LOT_CUSTOM || (unsigned)host>=(unsigned)lot->count ||
       qlcg_lot_branch_contains(lot,ignore,host)) return false;
    QlcgSettlementPart candidate=*part;
    candidate.parent=host;
    if(qlcg_roof_ornament_role(candidate.model)) candidate.slot=-1;
    if(!qlcg_lot_roof_socket(lot->parts+host,&candidate,face,column,row)) return false;
    for(int i=host+1;i<lot->count;i++)
        if(i!=ignore && lot->parts[i].parent==host && same_mount_slot(lot->parts+i,&candidate)) return false;
    if(!qlcg_lot_placeable(lot,&candidate,ignore)) return false;
    *part=candidate;
    return true;
}

static bool attach_roof(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,int kind,const uint8_t *hidden) {
    QlcgSettlementPart result=*part;
    double best=INFINITY;
    for(int i=0;i<lot->count;i++) {
        if(hidden && hidden[i]) continue;
        const QlcgSettlementPart *host=lot->parts+i;
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(host->model);
        if(!item || item->category!=QLCG_ITEM_FRAME || qlcg_lot_branch_contains(lot,ignore,i)) continue;
        double dx=part->x-host->x,dz=part->z-host->z,c=cos(host->yaw),s=sin(host->yaw);
        double local[]={(dx*c+dz*s)/host->scale,100,(dz*c-dx*s)/host->scale};
        int face=0,column=0,row=0;
        double distance;
        if(kind==QLCG_ITEM_ROOF_FRAME) {
            if(!qlcg_lot_is_room_frame(host->model) ||
               local[0]<item->model.bounds_min[0]-.5 || local[0]>item->model.bounds_max[0]+.5 ||
               local[2]<item->model.bounds_min[2]-.5 || local[2]>item->model.bounds_max[2]+.5) continue;
            distance=hypot(dx,dz);
        } else {
            QlcgRoofSpec roof;
            if(item->subtype!=QLCG_ITEM_ROOF_FRAME || !qlcg_building_roof_info(host->model,&roof)) continue;
            if(kind==QLCG_ITEM_GABLE_WALL) {
                face=local[0]>=0?ROOF_END:ROOF_END+1;
                distance=fabs(fabs(local[0])-roof.width*.005);
                if(distance>.85 || fabs(local[2])>roof.depth*.005) continue;
            } else {
                double t=INFINITY;
                for(int k=0;k<ROOF_END;k++) {
                    QlcgRoofFace f;
                    if(qlcg_roof_face(&roof,k,&f) && qlcg_roof_hit(&f,local,(double[]){0,-1,0},&t,&column,&row)) face=k;
                }
                if(!isfinite(t)) continue;
                distance=t-host->y;
            }
        }
        QlcgSettlementPart candidate=*part;
        if(distance<best && qlcg_lot_attach_roof_at(lot,i,&candidate,face,column,row,ignore)) {
            best=distance;result=candidate;
        }
    }
    if(!isfinite(best)) return false;
    *part=result;return true;
}

static bool attach_decoration(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,int host,const uint8_t *hidden) {
    if(!lot || lot->type!=LOT_CUSTOM || !part) return false;
    const QlcgBuildingItemKind surface=qlcg_lot_decoration_surface(qlcg_building_item_from_handle(part->model));
    if(!surface || host>=lot->count) return false;
    const bool wall=surface==QLCG_ITEM_WALL_DECOR;
    const int start=host>=0?host:0,end=host>=0?host+1:lot->count;
    float best=INFINITY;
    QlcgSettlementPart result=*part;
    for(int i=start;i<end;i++) {
        if((hidden && hidden[i]) || qlcg_lot_branch_contains(lot,ignore,i)) continue;
        QlcgSettlementPart candidate=*part;
        candidate.parent=i;
        candidate.slot=surface==QLCG_ITEM_PENDANT && host>=0?part->slot:-1;
        candidate.flags=QLCG_PART_SURFACE;
        if(!qlcg_lot_socket(&lot->parts[i],&candidate)) continue;
        const float distance=hypotf(candidate.x-part->x,candidate.z-part->z);
        if((wall && distance>.85f) || distance>=best || !qlcg_lot_placeable(lot,&candidate,ignore)) continue;
        best=distance;result=candidate;
    }
    if(!isfinite(best)) return false;
    *part=result;
    return true;
}

bool qlcg_lot_attach_decoration(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,int host) {
    return attach_decoration(lot,part,ignore,host,NULL);
}

static bool attach_frame_part(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,bool pillar,const uint8_t *hidden) {
    float best=.85f;
    QlcgSettlementPart result=*part;
    for(int i=0;i<lot->count;i++) {
        if(hidden && hidden[i]) continue;
        const QlcgBuildingItem *host=qlcg_building_item_from_handle(lot->parts[i].model);
        if(!host || host->category!=QLCG_ITEM_FRAME || qlcg_lot_branch_contains(lot,ignore,i)) continue;
        for(int slot=0;slot<4;slot++) {
            float d=pillar?qlcg_lot_frame_corner_distance(lot->parts+i,slot,part->x,part->z):
                qlcg_lot_frame_edge_distance(lot->parts+i,slot,part->x,part->z);
            if(d>=best) continue;
            QlcgSettlementPart candidate=*part;
            candidate.parent=i;candidate.slot=slot;
            bool occupied=false;
            for(int j=i+1;j<lot->count;j++) if(j!=ignore && lot->parts[j].parent==i &&
                same_mount_slot(&candidate,lot->parts+j)) {occupied=true;break;}
            if(occupied || !qlcg_lot_socket(lot->parts+i,&candidate) || !qlcg_lot_placeable(lot,&candidate,ignore)) continue;
            best=d;result=candidate;
        }
    }
    if(best>=.85f) return false;
    *part=result;
    return true;
}

bool qlcg_lot_attach(const QlcgLot *lot,QlcgSettlementPart *part,int ignore) {
    return qlcg_lot_attach_visible(lot,part,ignore,NULL);
}
bool qlcg_lot_attach_visible(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,const uint8_t *hidden) {
    if(!lot || lot->type!=LOT_CUSTOM || !part) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    if(item && qlcg_building_roof_info(part->model,NULL)) return attach_roof(lot,part,ignore,item->subtype,hidden);
    if(item && qlcg_roof_ornament_role(part->model) && attach_roof(lot,part,ignore,QLCG_ITEM_ROOF_DECOR,hidden)) return true;
    if(item && item->category==QLCG_ITEM_WALL) return attach_frame_part(lot,part,ignore,false,hidden);
    if(item && item->category==QLCG_ITEM_PILLAR) return attach_frame_part(lot,part,ignore,true,hidden);
    if(qlcg_lot_decoration_surface(item)) return attach_decoration(lot,part,ignore,-1,hidden);
    const bool chair=item && item->subtype==QLCG_ITEM_CHAIR;
    const bool authored=chair || (item && item->category!=QLCG_ITEM_WINDOW && qlcg_building_item_socket(item));
    const bool surface=item && (item->category==QLCG_ITEM_DOOR || item->category==QLCG_ITEM_WINDOW);
    if(!authored && !surface) return false;
    const float reach=chair?.65f:4.f;
    float best=reach;
    QlcgSettlementPart result=*part;
    for(int i=0;i<lot->count;i++) {
        if(i==ignore || (hidden && hidden[i])) continue;
        QlcgSettlementPart candidate=*part;
        candidate.slot=-1;candidate.flags&=~QLCG_PART_SURFACE;
        if(authored && qlcg_lot_socket(&lot->parts[i],&candidate)) {
            float distance=hypotf(candidate.x-part->x,candidate.z-part->z);
            if(distance<best) {
                bool occupied=false;
                for(int j=0;j<lot->count;j++) if(j!=ignore && lot->parts[j].parent==i && same_mount_slot(&lot->parts[j],&candidate)) {
                    occupied=true;
                    break;
                }
                candidate.parent=i;
                if(!occupied && (!chair || qlcg_lot_placeable(lot,&candidate,ignore))) {
                    best=distance;
                    result=candidate;
                }
            }
            if(distance<.4f) continue;
        }
        if(!surface) continue;
        candidate=*part;candidate.slot=-1;
        if(!qlcg_lot_wall_surface(&lot->parts[i],&candidate)) continue;
        float distance=hypotf(candidate.x-part->x,candidate.z-part->z);
        if(distance>=best || distance>(authored?1.75f:.85f)) continue;
        candidate.parent=i;
        if(!qlcg_lot_placeable(lot,&candidate,ignore)) continue;
        best=distance;
        result=candidate;
    }
    *part=result;
    return best<reach;
}

bool qlcg_lot_branch_part(const QlcgLot *lot,int root,const QlcgSettlementPart *target,int index,
                          QlcgSettlementPart *out) {
    if(!lot || !target || !out || root<0 || index<root || index>=lot->count) return false;
    if(index==root) {*out=*target;return true;}
    *out=lot->parts[index];
    if(out->parent<root) return false;
    QlcgSettlementPart parent;
    return qlcg_lot_branch_part(lot,root,target,out->parent,&parent) &&
        qlcg_lot_follow(&lot->parts[out->parent],&parent,out);
}

static bool reparent_branch(QlcgLot *lot,int root,QlcgSettlementPart target) {
    QlcgSettlementPart *parts=malloc((size_t)lot->count*sizeof(*parts));
    int *indices=malloc((size_t)lot->count*sizeof(*indices));
    if(!parts || !indices) {free(parts);free(indices);return false;}
    int n=0;
    for(int i=0;i<lot->count;i++) if(!qlcg_lot_branch_contains(lot,root,i)) {
        indices[i]=n;parts[n++]=lot->parts[i];
    }
    for(int i=root;i<lot->count;i++) if(qlcg_lot_branch_contains(lot,root,i)) {
        indices[i]=n;
        if(!qlcg_lot_branch_part(lot,root,&target,i,&parts[n++])) {free(parts);free(indices);return false;}
    }
    for(int i=0;i<lot->count;i++) if(parts[i].parent>=0) parts[i].parent=indices[parts[i].parent];
    memcpy(lot->parts,parts,(size_t)lot->count*sizeof(*parts));
    free(parts);free(indices);
    return true;
}

static bool trimmed_roof_tile(const QlcgSettlementPart *host,const QlcgSettlementPart *child) {
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(child->model);
    QlcgRoofSpec roof,tile;
    if(!item || item->subtype!=QLCG_ITEM_ROOF_TILE || !qlcg_building_roof_info(host->model,&roof) ||
       !qlcg_building_roof_info(child->model,&tile)) return false;
    QlcgRoofFace face;
    QlcgRoofPoint polygon[ROOF_CLIP_MAX];
    return qlcg_roof_face(&roof,tile.face,&face) && !qlcg_roof_cell(&face,tile.column,tile.row,polygon);
}

bool qlcg_lot_resize_frame(QlcgLot *lot,QlcgSettlementPart frame,int root,int *selection) {
    if(!lot || (unsigned)root>=(unsigned)lot->count || lot->type!=LOT_CUSTOM ||
       frame.parent< -1 || frame.parent>=root || (selection && (unsigned)*selection>=(unsigned)lot->count)) return false;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(frame.model);
    if(!item || item->category!=QLCG_ITEM_FRAME) return false;
    if(frame.parent>=0 && !qlcg_lot_socket(lot->parts+frame.parent,&frame)) return false;
    QlcgLot trial=*lot;
    size_t bytes=(size_t)lot->count*sizeof(*lot->parts);
    trial.parts=malloc(bytes);
    int *map=malloc((size_t)lot->count*sizeof(*map));
    if(!trial.parts || !map) {free(trial.parts);free(map);return false;}
    trial.count=0;
    bool ok=true;
    for(int i=0;ok && i<lot->count;i++) {
        QlcgSettlementPart p=i==root?frame:lot->parts[i];
        int parent=p.parent;
        map[i]=-1;
        if(parent>=0) {
            p.parent=map[parent];
            if(p.parent<0) continue;
            if(i>root && qlcg_lot_branch_contains(lot,root,i) &&
               !qlcg_lot_follow(lot->parts+parent,trial.parts+p.parent,&p)) {
                if(trimmed_roof_tile(trial.parts+p.parent,&p)) continue;
                ok=false;break;
            }
        }
        map[i]=trial.count;trial.parts[trial.count++]=p;
    }
    for(int i=root;ok && i<trial.count;i++)
        if(qlcg_lot_branch_contains(&trial,root,i)) ok=qlcg_lot_placeable(&trial,trial.parts+i,i);
    if(ok) {
        memcpy(lot->parts,trial.parts,(size_t)trial.count*sizeof(*lot->parts));
        lot->count=trial.count;
        if(selection) *selection=map[*selection]<0?root:map[*selection];
    }
    free(trial.parts);free(map);
    return ok;
}

bool qlcg_lot_put(QlcgLot *lot,QlcgSettlementPart part,int index) {
    if(!lot || lot->flag_phase || lot->type==LOT_FLAG || qlcg_lot_reserved_editor_id(part.model) || !qlcg_lot_model(part.model)) return false;
    if(index< -1 || index>=lot->count || part.parent>=lot->count || part.parent< -1) return false;
    const QlcgBuildingItemKind surface=qlcg_lot_decoration_surface(qlcg_building_item_from_handle(part.model));
    if((surface==QLCG_ITEM_TABLE_DECOR || surface==QLCG_ITEM_WALL_DECOR || surface==QLCG_ITEM_PENDANT) &&
       !(part.flags&QLCG_PART_SURFACE)) return false;
    bool mounted_item=qlcg_lot_mounted_item(&part);
    if(mounted_item && (lot->type!=LOT_CUSTOM || part.parent<0 || qlcg_lot_branch_contains(lot,index,part.parent) ||
       !qlcg_lot_socket(&lot->parts[part.parent],&part))) return false;
    if(part.parent>=0) {
        if(!mounted_item && (qlcg_lot_model(part.model)->kind!=QLCG_BUILDING_DOOR ||
           qlcg_lot_model(lot->parts[part.parent].model)->kind!=QLCG_BUILDING_ROOM)) return false;
        for(int i=0;i<lot->count;i++) if(lot->parts[i].parent==part.parent && i!=index &&
            ((!mounted_item && !qlcg_lot_manor_id(lot->parts[part.parent].model)) || same_mount_slot(&lot->parts[i],&part))) {
            if(mounted_item || index>=0) return false;
            index=i;break;
        }
    }
    if(!qlcg_lot_placeable(lot,&part,index)) return false;
    if (index>=0 && lot->parts[index].primary_entrance && qlcg_lot_entrance_candidate(part.model))
        part.primary_entrance=true;
    if(index>=0 && part.model!=lot->parts[index].model && part.parent==lot->parts[index].parent) {
        const QlcgBuildingItem *frame=qlcg_building_item_from_handle(part.model);
        if(frame && frame->category==QLCG_ITEM_FRAME) return qlcg_lot_resize_frame(lot,part,index,NULL);
    }
    if(index>=0) for(int i=index+1;i<lot->count;i++) if(qlcg_lot_branch_contains(lot,index,i)) {
        QlcgSettlementPart child;
        if(!qlcg_lot_branch_part(lot,index,&part,i,&child) || !qlcg_lot_placeable(lot,&child,index)) return false;
    }
    if(index>=0 && part.parent>=index) return reparent_branch(lot,index,part);
    if(index<0) {
        if(lot->count==UINT16_MAX) return false;
        QlcgSettlementPart *parts=realloc(lot->parts,(lot->count+1)*sizeof(*parts));
        if(!parts) return false;
        lot->parts=parts;index=lot->count++;
    }
    for(int i=lot->count-1;i>index;i--) if(qlcg_lot_branch_contains(lot,index,i))
        qlcg_lot_branch_part(lot,index,&part,i,lot->parts+i);
    lot->parts[index]=part;
    return true;
}
bool qlcg_lot_copy_children(const QlcgLot *source,int root,QlcgLot *target,int new_root) {
    if(!source || !target || source==target || root<0 || root>=source->count ||
       new_root<0 || new_root>=target->count) return false;
    const int previous_count=target->count;
    int *indices=malloc((size_t)source->count*sizeof(*indices));
    if(!indices) return false;
    indices[root]=new_root;
    bool ok=true;
    const QlcgSettlementPart new_parent=target->parts[new_root];
    for(int i=root+1;ok && i<source->count;i++) if(qlcg_lot_branch_contains(source,root,i)) {
        QlcgSettlementPart child;
        ok=qlcg_lot_branch_part(source,root,&new_parent,i,&child);
        if(!ok) break;
        child.parent=indices[child.parent];
        indices[i]=target->count;
        ok=qlcg_lot_put(target,child,-1);
    }
    free(indices);
    if(!ok) target->count=previous_count;
    return ok;
}
void qlcg_lot_remove(QlcgLot *lot,int index) {
    if(!lot || lot->flag_phase || lot->type==LOT_FLAG || index<0 || index>=lot->count) return;
    for(int i=lot->count-1;i>index;i--) if(lot->parts[i].parent==index) qlcg_lot_remove(lot,i);
    memmove(lot->parts+index,lot->parts+index+1,(lot->count-index-1)*sizeof(*lot->parts));
    lot->count--;
    for(int i=index;i<lot->count;i++) if(lot->parts[i].parent>index) lot->parts[i].parent--;
}
