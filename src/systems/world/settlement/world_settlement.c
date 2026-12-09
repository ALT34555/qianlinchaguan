#include "systems/model/buildings/editor_buildings.h"
#include "world_lot.h"
#include "world_settlement.h"
#include "systems/world/world_coords.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_civ_economy.h"
#include "world_claims.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/model/buildings/building_model.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int qlcg_settlement_claim_type(const MacroWorld *w,int cx,int cz) {
    if(w&&w->chunk_claims) {
        QlcgCivTerritory territory;
        return qlcg_civ_territory_at(w,cx,cz,&territory)?territory.type:0;
    }
    if(!w) return 0;
    double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE,lx=x,lz=z;
    const MacroWorld *owner=qlcg_world_flat(w)?qlcg_infinite_resolve(w,x,z,&lx,&lz):w;
    if(!owner||!owner->claim_type) return 0;
    int cell=qlcg_world_cell_at_wxz(owner,(float)lx,(float)lz);
    return cell>=0&&cell<owner->cell_count?owner->claim_type[cell]:0;
}

const TerritoryFaction *qlcg_settlement_chunk(const MacroWorld *w,int cx,int cz) {
    if(!w||!w->opt.artificial_enabled) return NULL;
    if(w->chunk_claims) {
        QlcgCivTerritory territory;
        return qlcg_civ_territory_at(w,cx,cz,&territory)&&territory.type==QLCG_CENTER_CHUNK?territory.faction:NULL;
    }
    double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE,lx=x,lz=z;
    const MacroWorld *owner=qlcg_world_flat(w)?qlcg_infinite_resolve(w,x,z,&lx,&lz):w;
    if(!owner||!owner->opt.artificial_enabled) return NULL;
    int fx=(int)floor(lx/CHUNK_SIZE),fz=(int)floor(lz/CHUNK_SIZE);
    int period=(int)lround(owner->circumference/CHUNK_SIZE);
    if(owner->claim_faction&&owner->columns>0&&owner->rows>0) {
        int cell=qlcg_world_cell_at_wxz(owner,(float)lx,(float)lz);
        int id=cell>=0&&cell<owner->cell_count?owner->claim_faction[cell]:-1;
        if(id>=0&&id<owner->faction_count) {
            const TerritoryFaction *f=owner->factions+id;int dx=fx-f->cx;
            if(qlcg_faction_has_territory(f)&&fz==f->cz&&(dx==0||(!qlcg_world_flat(owner)&&period>0&&dx%period==0))) return f;
        }
    }
    for(int i=0;i<owner->faction_count;i++) {
        const TerritoryFaction *f=owner->factions+i;
        int dx=fx-f->cx;
        if(qlcg_faction_has_territory(f)&&fz==f->cz&&(dx==0||(!qlcg_world_flat(owner)&&period>0&&dx%period==0))) return f;
    }
    return NULL;
}

static uint32_t settlement_seed(const TerritoryFaction *f) {
    uint32_t h=qlcg_fnv1a_str_n(QLCG_FNV1A_OFFSET,f->uid,16);
    h=qlcg_fnv1a_u32(h,(uint32_t)f->cx);
    return qlcg_fnv1a_u32(h,(uint32_t)f->cz);
}

float qlcg_settlement_yaw(const TerritoryFaction *f) {
    return (float)(settlement_seed(f)&3u)*1.57079632679f;
}

typedef struct {
    uint32_t seed;
    QlcgCampLayout layout;
} SettlementMemo;

int qlcg_settlement_layout(const TerritoryFaction *f,QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS]) {
    if(!f||!parts)return 0;
    static _Thread_local SettlementMemo cache[32];
    uint32_t seed=settlement_seed(f);
    SettlementMemo *entry=&cache[(seed>>8)%32];
    if(!entry->layout.count||entry->seed!=seed){
        int pack=(int)((seed>>16)%(uint32_t)qlcg_camp_pack_count());
        qlcg_camp_generate(pack,seed,&entry->layout);
        float yaw=(float)(seed&3u)*1.57079632679f,c=cosf(yaw),s=sinf(yaw);
        for(int i=0;i<entry->layout.count;i++){
            QlcgSettlementPart *p=entry->layout.parts+i;
            float x=p->x,z=p->z;
            p->x=x*c-z*s;p->z=x*s+z*c;p->yaw+=yaw;
        }
        entry->seed=seed;
    }
    memcpy(parts,entry->layout.parts,sizeof(entry->layout.parts));
    return entry->layout.count;
}

bool qlcg_settlement_clearing(float yaw,float x,float z,float padding) {
    if((fabsf(x)<8.2f+padding&&fabsf(z)<8.2f+padding)||fabsf(x)<1.5f+padding||fabsf(z)<1.5f+padding)return true;
    float east=x*cosf(yaw)+z*sinf(yaw);
    return east>=8-padding&&east<=QLCG_SETTLEMENT_PLAZA_X+3.5f+padding&&fabsf(z*cosf(yaw)-x*sinf(yaw))<=7+padding;
}

bool qlcg_settlement_cleared(const TerritoryFaction *f,float x,float z,float padding) {
    return f && qlcg_settlement_clearing(qlcg_settlement_yaw(f),x,z,padding);
}

bool qlcg_settlement_base(const RegionData *chunk,float x,float z,float *height,float *dx,float *dz) {
    const float step=QLCG_SETTLEMENT_SLOPE_STEP;
    *height=qlcg_region_height_at(chunk,x,z);
    *dx=(qlcg_region_height_at(chunk,x+step,z)-qlcg_region_height_at(chunk,x-step,z))/(2*step);
    *dz=(qlcg_region_height_at(chunk,x,z+step)-qlcg_region_height_at(chunk,x,z-step))/(2*step);
    return isfinite(*height)&&isfinite(*dx)&&isfinite(*dz);
}

bool qlcg_settlement_part_base(const RegionData *chunk,const QlcgSettlementPart *p,
                               float *height,float *dx,float *dz) {
    if (p->flags&QLCG_PART_ANCHOR) {
        *height=p->base_y;*dx=p->slope_x;*dz=p->slope_z;
        return true;
    }
    float x,z;
    if (qlcg_compound_manor_offset(p,&x,&z)) {
        if (!qlcg_settlement_base(chunk,p->x-x,p->z-z,height,dx,dz)) return false;
        *height+=x*(*dx)+z*(*dz);
        return true;
    }
    if (!qlcg_settlement_base(chunk,p->x,p->z,height,dx,dz)) return false;
    if (p->flags&QLCG_PART_FLAT) *dx=*dz=0;
    return true;
}

static float anchor_surface(const RegionData *chunk,const QlcgSettlementPart *p,float x,float z) {
    float c=cosf(p->yaw),s=sinf(p->yaw);
    return qlcg_region_height_at(chunk,p->x+(c*x-s*z)*p->scale,p->z+(s*x+c*z)*p->scale);
}

QlcgGroundPose qlcg_settlement_ground_pose(const RegionData *chunk,const QlcgSettlementPart *part,
    const QlcgBuildingModel *model,unsigned index) {
    if(!chunk || !model->grounding || !index || index>model->grounding->anchor_count) return (QlcgGroundPose){0};
    const QlcgBuildingGround *anchor=model->grounding->anchors+index-1;
    if(anchor->mode==QLCG_GROUND_DRAPE) return (QlcgGroundPose){.mode=anchor->mode};
    if(anchor->mode==QLCG_GROUND_HEM)
        return (QlcgGroundPose){anchor->bottom,1.f/(anchor->top-anchor->bottom),anchor->mode};
    float surface=anchor_surface(chunk,part,anchor->x,anchor->z);
    if(!isfinite(surface)) return (QlcgGroundPose){0};
    /* 上坡柱脚留隙且屋架保持整体 */
    for(size_t i=0;i<model->grounding->anchor_count;i++) {
        const QlcgBuildingGround *foot=model->grounding->anchors+i;
        if(foot->mode!=QLCG_GROUND_FOOT || foot->x!=anchor->x || foot->z!=anchor->z) continue;
        const float land=anchor_surface(chunk,part,foot->foot_x,foot->foot_z);
        if(isfinite(land))
            surface=fmaxf(surface,land+(foot->bottom-foot->top)*part->scale+.025f);
    }
    if(anchor->mode==QLCG_GROUND_RIGID)
        return (QlcgGroundPose){surface+part->y,part->scale,anchor->mode};
    const float contact=anchor_surface(chunk,part,anchor->foot_x,anchor->foot_z);
    if(!isfinite(contact) || anchor->top<=anchor->bottom) return (QlcgGroundPose){0};
    const float top=surface+part->y+anchor->top*part->scale;
    const float bottom=contact+part->y+anchor->bottom*part->scale;
    const float step=(top-bottom)/(anchor->top-anchor->bottom);
    return (QlcgGroundPose){bottom-step*anchor->bottom,step,anchor->mode};
}

float qlcg_settlement_ground_y(const RegionData *chunk,const QlcgSettlementPart *part,
    QlcgGroundPose pose,float x,float y,float z,float fallback) {
    if(pose.mode==QLCG_GROUND_HEM) {
        const float weight=qlcg_clampf(1.f-(y-pose.intercept)*pose.step,0.f,1.f);
        if(!weight) return fallback;
        const float ground=qlcg_region_height_at(chunk,part->x+x,part->z+z);
        const float hem=ground+part->y+y*part->scale-.02f;
        return isfinite(ground)?fallback+(hem-fallback)*weight:fallback;
    }
    if(pose.mode==QLCG_GROUND_DRAPE) {
        const float at=qlcg_region_height_at(chunk,part->x+x,part->z+z);
        return isfinite(at)?at+part->y+y*part->scale:fallback;
    }
    return pose.mode?pose.intercept+pose.step*y:fallback;
}

float *qlcg_settlement_grounded_positions(const RegionData *chunk,const QlcgSettlementPart *part,
    const QlcgBuildingModel *model,float base,float dx,float dz) {
    if(!chunk || !model->grounding || !(part->scale>0)) return NULL;
    const LpGeometry *geometry=model->geometry;
    float *positions=malloc((size_t)geometry->vertex_count*3*sizeof(*positions));
    if(!positions) return NULL;
    const float c=cosf(part->yaw),s=sinf(part->yaw),scale=part->scale;
    int draw=0,end=0;
    QlcgGroundPose pose={0};
    for(int i=0;i<geometry->index_count;i++) {
        while(i>=end && draw<model->draw_count) {
            const QlcgBuildingDraw *range=model->draws+draw++;
            end=range->start+range->count;
            pose=qlcg_settlement_ground_pose(chunk,part,model,range->ground);
        }
        const unsigned vertex=3*geometry->indices[i];
        const float *point=geometry->positions+vertex;
        const float x=(c*point[0]-s*point[2])*scale,z=(s*point[0]+c*point[2])*scale;
        const float y=qlcg_settlement_ground_y(chunk,part,pose,x,point[1],z,
            base+scale*point[1]+dx*x+dz*z);
        positions[vertex]=point[0];positions[vertex+1]=(y-base)/scale;positions[vertex+2]=point[2];
    }
    return positions;
}

bool qlcg_settlement_auto_tea(const MacroWorld *world,const RegionData *chunk,
                              const TerritoryFaction *f,QlcgSettlementChair *out) {
    if (out) *out=(QlcgSettlementChair){0};
    if (!f) return false;
    double x,z;
    const MacroWorld *owner=qlcg_infinite_resolve(world,chunk->center_x,chunk->center_z,&x,&z);
    QlcgSettlementPart chair;
    if (!owner || qlcg_lot_local(owner,f->cx,f->cz) || qlcg_lot_facility(owner,f,true,&chair)) return false;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    return hooks && hooks->camp_chair && hooks->camp_chair(owner,f,out);
}

#include "systems/model/buildings/yard_colliders.inc"

static const BuildingCollider primitive_hut[]={
    {0,-.18f,3.48f,3.55f,-.30f,1.08f,true},
    {0,-.1f,2.62f,2.65f,1.08f,2.58f,true},
    {0,0,1.37f,1.37f,2.58f,4.05f,true}
};
static const BuildingCollider barbarian_hut[]={
    {0,-.18f,3.62f,3.69f,-.30f,1.16f,true},
    {0,-.1f,2.74f,2.77f,1.16f,2.65f,true},
    {0,0,1.43f,1.43f,2.65f,4.13f,true}
};
static const BuildingCollider log_hut[]={
    {0,0,2.75f,2.35f,-.25f,2.34f,false},
    {0,0,3.0f,1.83f,2.34f,2.92f,false},
    {0,0,3.05f,.89f,2.92f,3.65f,false},
    {0,0,3.05f,.23f,3.65f,3.89f,false}
};
static const BuildingCollider fishnet_tent[]={
    {0,-.13f,3.02f,3.03f,-.04f,1.28f,true},
    {0,-.08f,1.81f,1.76f,1.28f,2.44f,true},
    {0,0,.98f,.98f,2.44f,3.72f,true}
};
static const BuildingCollider driftwood_tent[]={
    {0,-.13f,2.84f,2.91f,-.04f,1.3f,true},
    {0,-.05f,1.68f,1.69f,1.3f,2.48f,true},
    {0,0,.9f,.9f,2.48f,3.7f,true}
};
static const BuildingCollider driedfish_tent[]={
    {0,-.15f,2.19f,2.22f,-.06f,1.2f,false},
    {0,-.15f,1.37f,2.22f,1.2f,2.44f,false},
    {0,-.15f,.61f,2.31f,2.44f,3.67f,false}
};
#define STILT(x,z) {x,z,.16f,.16f,-.30f,.55f,false}
static const BuildingCollider stilt_hut[]={
    {0,-.71f,2.37f,1.47f,.54f,2.78f,false},
    {0,0,2.55f,2.34f,.46f,.54f,false},
    {0,0,1.61f,2.8f,2.78f,3.36f,false},
    {0,0,.68f,2.8f,3.36f,4.10f,false},
    {0,2.57f,.88f,.47f,.08f,.27f,false},
    {0,2.35f,.88f,.25f,.25f,.45f,false},
    STILT(-2.3f,-2.09f), STILT(0,-2.09f), STILT(2.3f,-2.09f),
    STILT(-2.3f, .01f), STILT(0, .01f), STILT(2.3f, .01f),
    STILT(-2.3f, 2.11f), STILT(0, 2.11f), STILT(2.3f, 2.11f)
};
#undef STILT

static const BuildingCollider *direct_building_colliders(const QlcgBuildingModel *model,
                                                  BuildingCollider *door,int *count) {
    *count=0;
    if(model->collider_data) {*count=model->collider_count;return model->collider_data;}
    if(model->kind==QLCG_BUILDING_ITEM) {
        static const BuildingCollider gate[]={{-.87f,0,.12f,.14f,0,1.8f},{.87f,0,.12f,.14f,0,1.8f},{0,0,1,.19f,1.64f,1.80f}};
        static const BuildingCollider wide_gate[]={{-1.87f,0,.12f,.14f,0,2.15f},{1.87f,0,.12f,.14f,0,2.15f},{0,0,2,.19f,1.99f,2.15f}};
        static const BuildingCollider shelter[]={{-1.2f,-.67f,.065f,.065f,0,2},{1.2f,-.67f,.065f,.065f,0,2},
            {-1.2f,1.47f,.065f,.065f,0,2},{1.2f,1.47f,.065f,.065f,0,2},{0,.40f,1.4f,1.3f,1.98f,2.5f},
            {0,0,.23f,.22f,0,.44f},{0,.9f,.27f,.19f,0,.47f}};
        static const BuildingCollider tea[]={{0,0,.23f,.22f,0,.455f},{0,-.18f,.21f,.025f,.455f,.82f},
            {0,QLCG_LIFE_TEA_TABLE_M,.27f,.19f,0,.465f}};
        static const BuildingCollider stone_tea[]={{0,0,.28f,.28f,0,.45f,true},{0,.83f,.54f,.54f,0,.62f,true}};
        if(!strcmp(model->id,"gate")) {*count=3;return gate;}
        if(!strcmp(model->id,"wide_gate")) {*count=3;return wide_gate;}
        if(!strcmp(model->id,"tea_shelter")) {*count=7;return shelter;}
        if(!strcmp(model->id,"wood_chair")) {*count=2;return tea;}
        if(!strcmp(model->id,"tea")) {*count=3;return tea;}
        if(!strcmp(model->id,"stump")) {*count=1;return stone_tea;}
        if(!strcmp(model->id,"stone_tea")) {*count=2;return stone_tea;}
        static const BuildingCollider steps[]={{0,.667f,1,.334f,0,.2f},{0,0,1,.334f,0,.4f},{0,-.667f,1,.334f,0,.6f}};
        if(!strcmp(model->id,"steps")) {*count=3;return steps;}
        const float *a=model->bounds_min,*b=model->bounds_max;
        *door=(BuildingCollider){(float)(a[0]+b[0])*.5f,(float)(a[2]+b[2])*.5f,
            (float)(b[0]-a[0])*.5f,(float)(b[2]-a[2])*.5f,(float)a[1],(float)b[1]};
        *count=1;return door;
    }
    if(model->kind==QLCG_BUILDING_YARD) {
        for(size_t i=0;i<sizeof(yard_colliders)/sizeof(yard_colliders[0]);i++) {
            if(strcmp(model->id,yard_colliders[i].id))continue;
            *count=yard_colliders[i].count;
            return yard_colliders[i].boxes;
        }
        return NULL;
    }
    if(model->kind==QLCG_BUILDING_DOOR) {
        const float *lo=model->bounds_min,*hi=model->bounds_max;
        *door=(BuildingCollider){.x=(float)(lo[0]+hi[0])*.5f,.z=0,
            .half_x=(float)(hi[0]-lo[0])*.5f,.half_z=.14f,
            .bottom=(float)lo[1],.top=(float)hi[1]};
        *count=1;
        return door;
    }
    if(model->kind!=QLCG_BUILDING_ROOM)return NULL;
#define USE_COLLIDERS(boxes) { *count=(int)(sizeof(boxes)/sizeof((boxes)[0])); return boxes; }
    if(!strcmp(model->pack,"house_0001")) USE_COLLIDERS(primitive_hut)
    if(!strcmp(model->pack,"house_0002")) USE_COLLIDERS(barbarian_hut)
    if(!strcmp(model->pack,"house_0003")) USE_COLLIDERS(log_hut)
    if(strcmp(model->pack,"house_0004"))return NULL;
    if(strstr(model->unit_id,"tent_fishnet")) USE_COLLIDERS(fishnet_tent)
    if(strstr(model->unit_id,"tent_driftwood")) USE_COLLIDERS(driftwood_tent)
    if(strstr(model->unit_id,"tent_driedfish")) USE_COLLIDERS(driedfish_tent)
    USE_COLLIDERS(stilt_hut)
#undef USE_COLLIDERS
}

typedef struct {
    const BuildingCollider *direct;
    const QlcgBuildingModel *packed;
    int count;
} BuildingColliderView;

static BuildingColliderView building_colliders(const QlcgBuildingModel *model,BuildingCollider *fallback) {
    BuildingColliderView view={0};
    if(!model)return view;
    if(model->packed_collider_offset) {
        view.packed=model;
        view.count=model->collider_count;
        return view;
    }
    view.direct=direct_building_colliders(model,fallback,&view.count);
    return view;
}

static inline const BuildingCollider *building_collider_at(BuildingColliderView view,int i,BuildingCollider *box) {
    if(view.direct)return view.direct+i;
    qlcg_building_stored_collider(view.packed,i,box);
    return box;
}

bool qlcg_building_collider_at(const QlcgBuildingModel *model,int ordinal,BuildingCollider *out) {
    BuildingCollider fallback;
    BuildingColliderView view=building_colliders(model,&fallback);
    if(!out || ordinal<0)return false;
    if(ordinal>=view.count) {
        const unsigned at=(unsigned)(ordinal-view.count);
        if(!model || !model->grounding || at>=model->grounding->collider_count) return false;
        *out=model->grounding->colliders[at].box;
        return true;
    }
    const BuildingCollider *box=building_collider_at(view,ordinal,out);
    if(box!=out)*out=*box;
    return true;
}

bool qlcg_settlement_yard_footprint(const QlcgSettlementPart *part,float center[2],float half[2]) {
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if(!model||model->kind!=QLCG_BUILDING_YARD)return false;
    BuildingCollider temp;
    float min_x=INFINITY,min_z=INFINITY,max_x=-INFINITY,max_z=-INFINITY;
    for(int i=0;qlcg_building_collider_at(model,i,&temp);i++) {
        const BuildingCollider *box=&temp;
        if(box->top<=.01f || box->bottom>=1.7f)continue;
        min_x=fminf(min_x,box->x-box->half_x);max_x=fmaxf(max_x,box->x+box->half_x);
        min_z=fminf(min_z,box->z-box->half_z);max_z=fmaxf(max_z,box->z+box->half_z);
    }
    if(!isfinite(min_x))return false;
    float c=cosf(part->yaw),s=sinf(part->yaw);
    float x=(min_x+max_x)*.5f*part->scale,z=(min_z+max_z)*.5f*part->scale;
    float rx=(max_x-min_x)*.5f*part->scale,rz=(max_z-min_z)*.5f*part->scale;
    center[0]=part->x+c*x-s*z;center[1]=part->z+s*x+c*z;
    half[0]=fabsf(c)*rx+fabsf(s)*rz;half[1]=fabsf(s)*rx+fabsf(c)*rz;
    return true;
}

static bool collider_overlaps(const BuildingCollider *box,float x,float z,float margin) {
    float dx=fmaxf(0,fabsf(x-box->x)-margin),dz=fmaxf(0,fabsf(z-box->z)-margin);
    if(dx>=box->half_x || dz>=box->half_z)return false;
    if(!box->rounded)return true;
    dx/=box->half_x;
    dz/=box->half_z;
    return dx*dx+dz*dz<1;
}

typedef enum { BUILDING_OVERLAP, BUILDING_LANDING, BUILDING_CEILING } BuildingQuery;

typedef struct {
    const RegionData *chunk;
    BuildingColliderView boxes;
    float x,z,lo,hi,half,result;
    BuildingQuery query;
    float *hit;
} WorkbenchQuery;

static void query_workbench(float wx,float wz,int kind,int state,void *context) {
    (void)kind; (void)state;
    WorkbenchQuery *q=context;
    float lx=wx-q->chunk->center_x,lz=wz-q->chunk->center_z;
    float x=(q->x-lx)/QLCG_WORKBENCH_SCALE,z=(q->z-lz)/QLCG_WORKBENCH_SCALE;
    float half=q->half/QLCG_WORKBENCH_SCALE;
    if (fabsf(x)>2+half || fabsf(z)>2+half) return;
    float y=qlcg_region_height_at(q->chunk,lx,lz);
    const float epsilon=.0001f;
    BuildingCollider temp;
    for (int i=0;i<q->boxes.count;i++) {
        const BuildingCollider *box=building_collider_at(q->boxes,i,&temp);
        if (!collider_overlaps(box,x,z,half)) continue;
        float bottom=y+box->bottom*QLCG_WORKBENCH_SCALE,top=y+box->top*QLCG_WORKBENCH_SCALE;
        if (q->query==BUILDING_OVERLAP && q->lo<top-epsilon && q->hi>bottom+epsilon) {
            q->result=1;
            if (q->hit) {
                q->hit[0]=wx;
                q->hit[1]=y;
                q->hit[2]=wz;
            }
            return;
        }
        if (q->query==BUILDING_LANDING && top<=q->hi+epsilon && top>=q->lo) q->result=fmaxf(q->result,top);
        if (q->query==BUILDING_CEILING && bottom>=q->lo-epsilon && bottom<=q->hi) q->result=fminf(q->result,bottom);
    }
}

static bool seat_near(float x,float y,float z,const QlcgSeatMount *seat,bool picking,float scale) {
    float radius=picking?.5f*scale:.26f;
    float bottom=picking?fmaxf(seat->floor,seat->y-.45f*scale):seat->y-.06f;
    float top=seat->y+(picking && seat->kind==QLCG_SEAT_CHAIR?.65f*scale:.20f);
    return fabsf(x-seat->x)<radius && fabsf(z-seat->z)<radius && y>=bottom && y<=top;
}

QlcgSeatKind qlcg_settlement_seat_socket(const char *name) {
    if(!strncmp(name,"socket_seat_chair_",18)) return QLCG_SEAT_CHAIR;
    if(!strncmp(name,"socket_seat_ground_",19)) return QLCG_SEAT_GROUND;
    return QLCG_SEAT_NONE;
}

static bool query_part_seat(const RegionData *chunk,const QlcgBuildingModel *model,const QlcgSettlementPart *part,float lx,float lz,
                            float y,float base,float dx,float dz,bool picking,QlcgSeatMount *out) {
    float c=cosf(part->yaw),s=sinf(part->yaw);
    for (int i=0;i<model->socket_count;i++) {
        const QlcgBuildingSocket *socket=model->sockets+i;
        QlcgSeatKind kind=qlcg_settlement_seat_socket(socket->name);
        if (!kind) continue;
        const float *p=socket->position,*q=socket->quaternion;
        float x=(float)(p[0]*c-p[2]*s)*part->scale,z=(float)(p[0]*s+p[2]*c)*part->scale;
        const QlcgGroundPose pose=qlcg_settlement_ground_pose(chunk,part,model,socket->ground);
        const float socket_base=base+part->y+x*dx+z*dz;
        float floor=qlcg_settlement_ground_y(chunk,part,pose,x,socket->seat_floor,z,
            socket_base+socket->seat_floor*part->scale);
        float top=qlcg_settlement_ground_y(chunk,part,pose,x,p[1],z,socket_base+p[1]*part->scale);
        float angle=(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
        QlcgSeatMount candidate={kind,part->x+x,top,part->z+z,floor,part->yaw-angle+QLCG_PI,false};
        if (!seat_near(lx,y,lz,&candidate,picking,part->scale)) continue;
        *out=candidate;
        return true;
    }
    return false;
}

static void seat_occupancy(const MacroWorld *w,const RegionData *chunk,QlcgSeatMount *seat) {
    QlcgCivTerritory territory;
    if (!qlcg_civ_territory_at(w,chunk->center_cx,chunk->center_cz,&territory)) return;
    const TerritoryFaction *f=territory.faction;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    QlcgSettlementChair chair={0};
    if (!f || !hooks || !hooks->camp_chair || !hooks->camp_chair(territory.owner,f,&chair)) return;
    float rx=qlcg_world_dx_f(territory.owner,(territory.cx+.5f)*CHUNK_SIZE-f->wx+seat->x);
    float rz=(territory.cz+.5f)*CHUNK_SIZE-f->wz+seat->z;
    seat->occupied=(chair.has_owner && hypotf(rx-chair.x,rz-chair.z)<.26f) ||
        (hooks->camp_seat_occupied && hooks->camp_seat_occupied(territory.owner,f,rx,rz));
}

static bool query_camp_seat(const MacroWorld *w,const RegionData *chunk,const QlcgLot *lot,
                            float x,float y,float z,bool picking,QlcgSeatMount *seat) {
    QlcgSettlementChair chair={0};
    bool has_camp_chair=false;
    if (!lot && chunk->flag_count>0 && hypotf(x,z)>10)
        has_camp_chair=qlcg_settlement_auto_tea(w,chunk,qlcg_settlement_chunk(w,chunk->center_cx,chunk->center_cz),&chair);
    if (!has_camp_chair && !(lot && lot->has_chair)) return false;
    float sx=has_camp_chair?chair.x:lot->chair_x,sz=has_camp_chair?chair.z:lot->chair_z;
    float radius=picking?.5f:.26f;
    if (fabsf(x-sx)>radius || fabsf(z-sz)>radius) return false;
    float floor=qlcg_region_height_at(chunk,sx,sz),top=floor+QLCG_DOLL_CHAIR_HEIGHT;
    QlcgSeatMount candidate={QLCG_SEAT_CHAIR,sx,top,sz,floor,
        QLCG_PI-(has_camp_chair?chair.yaw:lot->chair_yaw),has_camp_chair&&chair.has_owner};
    if (!seat_near(x,y,z,&candidate,picking,1)) return false;
    *seat=candidate;
    return true;
}

static float query_lot(const MacroWorld *w,const RegionData *chunk,const QlcgLot *lot,float lx,float lz,
                       float lo,float hi,float half,BuildingQuery query,float result,float workbench[3],QlcgSeatMount *seat) {
    if (seat && query_camp_seat(w,chunk,lot,lx,(lo+hi)*.5f,lz,half>0,seat)) return 1;
    if(!lot && (chunk->flag_count<=0 || fabsf(lx)>10+half || fabsf(lz)>10+half)) return result;
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    const QlcgSettlementPart *parts=lot?lot->parts:generated;
    int count=lot?lot->count:qlcg_settlement_layout(qlcg_settlement_chunk(w,chunk->center_cx,chunk->center_cz),generated);
    const float epsilon=.0001f;
    for(int i=0;i<count;i++) {
        QlcgSettlementPart scene;
        if (!qlcg_lot_scene_part(parts,i,&scene)) continue;
        const QlcgSettlementPart *part=&scene;
        float hx=lx-part->x,hz=lz-part->z;
        float c=cosf(part->yaw),s=sinf(part->yaw);
        float local_x=(hx*c+hz*s)/part->scale,local_z=(-hx*s+hz*c)/part->scale;
        float margin=half/part->scale;
        const QlcgBuildingModel *model=qlcg_lot_model(part->model);
        float pick_margin=seat?fmaxf(margin,half>0?.5f:.26f/part->scale):margin;
        if(!model || local_x<model->bounds_min[0]-pick_margin || local_x>model->bounds_max[0]+pick_margin ||
           local_z<model->bounds_min[2]-pick_margin || local_z>model->bounds_max[2]+pick_margin) continue;

        BuildingCollider door,temp;
        BuildingColliderView boxes=building_colliders(model,&door);
        const int grounded=model->grounding?(int)model->grounding->collider_count:0;
        if(!boxes.count && !grounded && !(seat && model->socket_count))continue;
        const QlcgSettlementPart *parent=parts+i;
        while(parent->parent>=0) parent=&parts[parent->parent];
        float base,dx,dz;
        if(!qlcg_settlement_part_base(chunk,parent,&base,&dx,&dz)) continue;
        if (seat && query_part_seat(chunk,model,part,lx,lz,(lo+hi)*.5f,
                                   base+(part->x-parent->x)*dx+(part->z-parent->z)*dz,dx,dz,half>0,seat)) {
            seat_occupancy(w,chunk,seat);
            return 1;
        }
        float y=base+(lx-parent->x)*dx+(lz-parent->z)*dz+part->y;
        for(int j=0;j<boxes.count+grounded;j++) {
            const QlcgGroundCollider *anchored=j>=boxes.count?model->grounding->colliders+j-boxes.count:NULL;
            const BuildingCollider *box=anchored?&anchored->box:building_collider_at(boxes,j,&temp);
            if(!collider_overlaps(box,local_x,local_z,margin))continue;
            float bottom=y+box->bottom*part->scale,top=y+box->top*part->scale;
            if(anchored) {
                const QlcgGroundPose pose=qlcg_settlement_ground_pose(chunk,part,model,anchored->ground);
                bottom=qlcg_settlement_ground_y(chunk,part,pose,hx,box->bottom,hz,bottom);
                top=qlcg_settlement_ground_y(chunk,part,pose,hx,box->top,hz,top);
            }
            if(query==BUILDING_OVERLAP && lo<top-epsilon && hi>bottom+epsilon) {
                if(workbench && !parts[i].planned && !parts[i].work_left) {
                    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
                    if(item && item->category==QLCG_ITEM_WORKBENCH) {
                        workbench[0]=(float)(chunk->center_x+part->x);
                        workbench[1]=base+part->y+(part->x-parent->x)*dx+(part->z-parent->z)*dz;
                        workbench[2]=(float)(chunk->center_z+part->z);
                    }
                }
                return 1;
            }
            if(query==BUILDING_LANDING && top<=hi+epsilon && top>=lo)result=fmaxf(result,top);
            if(query==BUILDING_CEILING && bottom>=lo-epsilon && bottom<=hi)result=fminf(result,bottom);
        }
    }
    return result;
}
static float query_colliders(const RegionData *reg,float x,float z,float lo,float hi,
                             float half,BuildingQuery query,float workbench[3],QlcgSeatMount *seat) {
    float result=query==BUILDING_CEILING?INFINITY:query==BUILDING_LANDING?-INFINITY:0;
    if(!reg || !reg->stream)return result;
    float lx,lz;
    const RegionData *chunk=qlcg_region_chunk_at(reg,x,z,&lx,&lz);
    if(!chunk) return result;
    const MacroWorld *w=reg->stream->world;
    if(qlcg_chd_workbench_count(w,chunk->center_cx,chunk->center_cz)) {
        const QlcgBuildingModel *bench=qlcg_building_model_find_info(QLCG_WORKBENCH_MODEL);
        BuildingCollider fallback;
        BuildingColliderView boxes=building_colliders(bench,&fallback);
        WorkbenchQuery placed={chunk,boxes,lx,lz,lo,hi,half,result,query,workbench};
        qlcg_chd_visit_workbenches(w,chunk->center_cx,chunk->center_cz,query_workbench,&placed);
        result=placed.result;
        if (query==BUILDING_OVERLAP && result>0) return result;
    }
    const QlcgLot *lot=qlcg_lot_scene_at(w,chunk->center_cx,chunk->center_cz);
    result=query_lot(w,chunk,lot,lx,lz,lo,hi,half,query,result,workbench,seat);
    if (seat && seat->kind) {seat->x+=x-lx;seat->z+=z-lz;}
    if ((query==BUILDING_OVERLAP && result>0) ||
        (lot && !lot->parcel_count && !lot->extra_x && !lot->extra_z)) return result;
    if (!lot && !w->spanning_lots) {
        int edge=w->equator_chunks/2-1;
        int cx=chunk->center_cx,cz=chunk->center_cz;
        if (!w->planes || (cx>=-edge && cx<edge && cz>=-edge && cz<edge)) return result;
    }
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) {
        if (!i && !j) continue;
        if (lot && lot->parcel_count && !qlcg_lot_neighbor(w,lot,chunk->center_cx,chunk->center_cz,i,j)) continue;
        if (lot && !lot->parcel_count && (lot->offset_x+i<0 || lot->offset_x+i>lot->extra_x ||
                    lot->offset_z+j<0 || lot->offset_z+j>lot->extra_z)) continue;
        const RegionData *neighbor=qlcg_region_chunk_at(reg,x-lx+i*32,z-lz+j*32,NULL,NULL);
        if(!neighbor) continue;
        const QlcgLot *adj=qlcg_lot_at(w,neighbor->center_cx,neighbor->center_cz);
        if(adj && adj->count && (lot || ((adj->extra_x || adj->extra_z) &&
           adj->offset_x-i>=0 && adj->offset_x-i<=adj->extra_x && adj->offset_z-j>=0 && adj->offset_z-j<=adj->extra_z))) {
            result=query_lot(w,neighbor,adj,lx-i*CHUNK_SIZE,lz-j*CHUNK_SIZE,lo,hi,half,query,result,workbench,seat);
            if (seat && seat->kind) {seat->x+=x-lx+i*CHUNK_SIZE;seat->z+=z-lz+j*CHUNK_SIZE;}
        }
        if(query==BUILDING_OVERLAP && result>0) return result;
    }
    return result;
}

bool qlcg_settlement_blocked(const RegionData *reg,float x,float feet,float z,float height,float half) {
    return qlcg_settlement_blocked_at(reg,x,feet,z,height,half,NULL);
}

bool qlcg_settlement_blocked_at(const RegionData *reg,float x,float feet,float z,float height,float half,
                                float workbench[3]) {
    return query_colliders(reg,x,z,feet,feet+height,half,BUILDING_OVERLAP,workbench,NULL)>0;
}

bool qlcg_settlement_trace(const RegionData *reg,float x,float y,float z,float workbench[3],QlcgSeatMount *seat) {
    return query_colliders(reg,x,z,y-.03f,y+.03f,.03f,BUILDING_OVERLAP,workbench,seat)>0;
}

bool qlcg_settlement_seat_at(const RegionData *reg,float x,float y,float z,QlcgSeatMount *seat) {
    *seat=(QlcgSeatMount){0};
    query_colliders(reg,x,z,y-.001f,y+.001f,0,BUILDING_OVERLAP,NULL,seat);
    return seat->kind!=QLCG_SEAT_NONE;
}

float qlcg_settlement_landing(const RegionData *reg,float x,float z,float from,float to,float half) {
    return query_colliders(reg,x,z,to,from,half,BUILDING_LANDING,NULL,NULL);
}

float qlcg_settlement_ceiling(const RegionData *reg,float x,float z,float from,float to,float half) {
    return query_colliders(reg,x,z,from,to,half,BUILDING_CEILING,NULL,NULL);
}
