#include "terrain_waterfall_mesh.h"
#include "systems/world/hydrology_sources.h"
#include "systems/world/world_infinite.h"
#include "systems/world/cave_water.h"
#include "core/math_util.h"
#include <math.h>

typedef struct {
    const MacroWorld *world;
    const SourceRiverNetwork *network;
    const SourceRiverEdge *edge;
    double cx,cz,east_scale;
} StreamReach;

static double east_delta(const MacroWorld *w,double delta) {
    return qlcg_world_flat(w)?delta:remainder(delta,w->circumference);
}

static void normal_at(const StreamReach *r,int i,float *x,float *z) {
    const RiverVectorPoint *p=r->edge->points+i;
    const RiverVectorPoint *a=i?p-1:p,*b=i+1<r->edge->count?p+1:p;
    double scale=qlcg_world_flat(r->world)?1:1/fmax(.04,cos(p->wz*3.141592653589793/qlcg_world_depth(r->world)));
    double ax=east_delta(r->world,p->wx-a->wx)/scale,az=p->wz-a->wz;
    double bx=east_delta(r->world,b->wx-p->wx)/scale,bz=b->wz-p->wz;
    double al=fmax(.001,hypot(ax,az)),bl=fmax(.001,hypot(bx,bz));
    double dx=ax/al+bx/bl,dz=az/al+bz/bl,len=fmax(.001,hypot(dx,dz));
    *x=(float)(dz/len*scale);*z=(float)(-dx/len);
}

static float curtain_join(const RegionData *c,float x,float z,float y) {
    float weight=1;
    for(int i=0;c->caves && i<c->caves->count;i++){
        const QlcgCave *v=c->caves->caves+i;
        if(v->kind!=CAVE_KIND_CURTAIN || y<v->water_level-1 || y>v->lip_level+1.5f)continue;
        float dx=v->portal_x[0]-v->segs[0].bx,dz=v->portal_z[0]-v->segs[0].bz;
        float length=fmaxf(.01f,hypotf(dx,dz));dx/=length;dz/=length;
        float sx=x-v->segs[0].bx,sz=z-v->segs[0].bz;
        float along=sx*dx+sz*dz,across=fabsf(sx*dz-sz*dx);
        float outside=fmaxf(across-v->curtain_width,fmaxf(-along,along-length));
        weight=fminf(weight,qlcg_smoothf(0,1.6f,outside));
    }
    return weight;
}

static void reach_segment(WaterfallMesh *mesh,const RegionData *c,const StreamReach *r,int index) {
    const RiverVectorPoint *a=r->edge->points+index,*b=a+1;
    double span=b->arc-a->arc;
    if(span<.01 || a->level-b->level<.02)return;
    double ax=east_delta(r->world,a->wx-r->cx),az=a->wz-r->cz;
    double dx=east_delta(r->world,b->wx-a->wx),dz=b->wz-a->wz;
    double half=fmax(a->width,b->width);
    if(r->network->has_width_floors)half=qlcg_source_receiver_width(r->network,1,r->edge->source,b->arc,half);
    double margin=17+half*fmax(1,r->east_scale);
    if(fmin(ax,ax+dx)>margin || fmax(ax,ax+dx)<-margin ||
       fmin(az,az+dz)>margin || fmax(az,az+dz)<-margin)return;
    double len=fmax(.01,hypot(dx,dz)),mid=-(ax*dx+az*dz)/(len*len);
    int count=(int)ceil(span/1.15),lo=(int)fmax(0,floor((mid-margin*1.5/len)*count));
    int hi=(int)fmin(count,ceil((mid+margin*1.5/len)*count));
    if(hi<=lo)return;
    float nx0,nz0,nx1,nz1;normal_at(r,index,&nx0,&nz0);normal_at(r,index+1,&nx1,&nz1);
    const RiverSource *source=r->network->sources+r->edge->source;
    float phase=(source->seed&511)*.11f;
    WaterfallRow rows[2];bool previous=false;
    for(int k=lo;k<=hi;k++){
        double t=(double)k/count,arc=a->arc+t*span,grade;
        double level=qlcg_source_profile_value(&r->edge->profile,arc,&grade,NULL);
        double left=qlcg_source_profile_value(&r->edge->profile,arc-2.5,NULL,NULL);
        double right=qlcg_source_profile_value(&r->edge->profile,arc+2.5,NULL,NULL);
        float strength=qlcg_smoothf(.095f,.38f,(float)fmax(grade,(left-right)/5));
        RiverStation station={r->network->cell,r->edge->source+1,(float)arc};
        CaveReachWater flow=qlcg_cave_reach_water_in_chunk(c,station,(float)source->discharge);
        float stage=sqrtf(flow.stage),feed=sqrtf(flow.flow);
        double width=a->width+t*(b->width-a->width);
        width=qlcg_source_receiver_width(r->network,1,r->edge->source,arc,width)*stage;
        float x=(float)(ax+t*dx),z=(float)(az+t*dz);
        float y=(float)(level-(a->depth+t*(b->depth-a->depth))*(1-stage));
        float nx=qlcg_lerpf(nx0,nx1,(float)t),nz=qlcg_lerpf(nz0,nz1,(float)t);
        float impact=qlcg_smoothf(.14f,.8f,(float)((left-level)/2.5-grade));
        bool supplied=flow.flow>.009f && width>.05 && isfinite(level) &&
            qlcg_world_cell_at_wxz(r->world,(float)(r->cx+x),(float)(r->cz+z))==station.cell;
        WaterfallVertex *row=rows[k%2];
        for(int j=0;j<=WATERFALL_LANES;j++){
            float side=2.f*j/WATERFALL_LANES-1,across=side*(float)width;
            float px=x+nx*across,pz=z+nz*across;
            row[j]=(WaterfallVertex){px,y,pz,across+phase,(float)(arc*.71),side,
                strength*feed*curtain_join(c,px,pz,y),qlcg_clampf((float)grade,0,1),impact,0};
        }
        if(supplied && previous){
            qlcg_waterfall_strip(mesh,c,rows[1-k%2],row,true);
            float power=impact*feed*curtain_join(c,x,z,y)*qlcg_smoothf(.24f,.70f,(float)((left-level)/2.5));
            if(power>.08f){
                float across=hypotf(nx,nz);
                qlcg_waterfall_stream_impact(mesh,c,(TerrainWaterImpact){
                    x,y,z,(float)(dx/len),(float)(dz/len),(float)width*across,(float)(left-level),power
                });
            }
        }
        previous=supplied;
    }
}

void qlcg_waterfall_stream(WaterfallMesh *mesh,const RegionData *c) {
    if(!c->has_source_drop || !c->water_world || c->water_form==WATER_FORM_CUTOFF)return;
    const MacroWorld *owners[4];int cells[4],seen=0;
    for(int j=0;j<4;j++){
        double x=c->center_x+(j&1?16:-16),z=c->center_z+(j&2?16:-16),lx,lz;
        const MacroWorld *w=qlcg_infinite_resolve(c->water_world,x,z,&lx,&lz);
        if(!w)continue;
        int cell=qlcg_world_cell_at_wxz(w,(float)lx,(float)lz),i=0;
        while(i<seen && (owners[i]!=w || cells[i]!=cell))i++;
        if(i<seen)continue;
        owners[seen]=w;cells[seen++]=cell;
        const SourceRiverNetwork *n=qlcg_source_network(w,cell,1);
        if(!n)continue;
        double cx=lx+(c->center_x-x),cz=lz+(c->center_z-z);
        SurfacePoint center=qlcg_frame_local(&n->frame,cx,cz);
        double scale=qlcg_world_flat(w)?1:1/fmax(.04,cos(cz*3.141592653589793/qlcg_world_depth(w)));
        for(int k=0;k<n->edge_count;k++){
            const SourceRiverEdge *e=n->edges+k;
            StreamReach reach={w,n,e,cx,cz,scale};
            int bx,bz,id=qlcg_river_index_bin(&e->spatial,center.x,center.z,&bx,&bz);
            while(id>=0){
                const RiverBinEntry *entry=e->spatial.entries+id;
                if(entry->x==bx && entry->z==bz)reach_segment(mesh,c,&reach,entry->segment);
                id=entry->next;
            }
        }
    }
}
