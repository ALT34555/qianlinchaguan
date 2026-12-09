#include "terrain_waterfall_mesh.h"
#include "terrain_ice_cells.h"
#include "systems/world/caves/cave_water.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float coordinate(WaterfallVertex v,int axis) {
    return axis==0?v.x:axis==1?v.z:v.x+v.z;
}

static WaterfallVertex mix_vertex(WaterfallVertex a,WaterfallVertex b,float t) {
    return (WaterfallVertex){qlcg_lerpf(a.x,b.x,t),qlcg_lerpf(a.y,b.y,t),qlcg_lerpf(a.z,b.z,t),
        qlcg_lerpf(a.across,b.across,t),qlcg_lerpf(a.travel,b.travel,t),qlcg_lerpf(a.side,b.side,t),
        qlcg_lerpf(a.strength,b.strength,t),qlcg_lerpf(a.air,b.air,t),qlcg_lerpf(a.impact,b.impact,t),
        a.pool,qlcg_lerpf(a.darkness,b.darkness,t)};
}

static WaterfallVertex crossing(WaterfallVertex a,WaterfallVertex b,int axis,float bound) {
    if(coordinate(a,axis)>coordinate(b,axis)){WaterfallVertex swap=a;a=b;b=swap;}
    float av=coordinate(a,axis),bv=coordinate(b,axis);
    WaterfallVertex v=mix_vertex(a,b,(bound-av)/(bv-av));
    if(axis==0)v.x=bound;
    if(axis==1)v.z=bound;
    return v;
}

static int clip(const WaterfallVertex *in,int n,WaterfallVertex *out,int axis,float bound,float sign) {
    int count=0;
    for(int i=0;i<n;i++){
        WaterfallVertex a=in[i],b=in[(i+1)%n];
        float da=(coordinate(a,axis)-bound)*sign,db=(coordinate(b,axis)-bound)*sign;
        if(da>=0)out[count++]=a;
        if((da<0 && db>0)||(da>0 && db<0))out[count++]=crossing(a,b,axis,bound);
    }
    return count;
}

static bool reserve(WaterfallMesh *mesh,int extra) {
    if(mesh->failed)return false;
    if(mesh->count+extra<=mesh->capacity)return true;
    int capacity=mesh->capacity?mesh->capacity*2:192;
    WaterfallVertex *v=realloc(mesh->vertices,(size_t)capacity*sizeof(*v));
    if(!v){mesh->failed=true;return false;}
    mesh->vertices=v;mesh->capacity=capacity;
    return true;
}

static void meet_channel(WaterfallVertex *v,const RegionData *c) {
    float water=qlcg_region_water_at(c,v->x,v->z);
    float bed=qlcg_region_height_at(c,v->x,v->z);
    if(isfinite(bed)){
        float rise=bed-v->y;
        v->strength*=1-qlcg_smoothf(.12f,.47f,rise);
        if(rise<.47f)v->y=fmaxf(v->y,bed+.025f);
    }
    if(water>v->y && water<v->y+2.5f)v->y=water;
    v->y+=.085f;
}

static const float waterfall_min_strength=.005f;

static void append_polygon(WaterfallMesh *mesh,const RegionData *c,WaterfallVertex *p,int n,bool channel,bool cave) {
    if(n<3)return;
    const float half=CHUNK_SIZE*.5f;
    float max_strength=0;
    for(int i=0;i<n;i++){
        if(channel)meet_channel(p+i,c);
        if(!cave && c->ice_coverage){
            int ix=qlcg_clampi((int)floorf((p[i].x+half)/c->step),0,CHUNK_CELLS-1);
            int iz=qlcg_clampi((int)floorf((p[i].z+half)/c->step),0,CHUNK_CELLS-1);
            if(qlcg_cell_draws_ice(c,ix,iz))p[i].strength=0;
        }
        max_strength=fmaxf(max_strength,p[i].strength);
    }
    if(max_strength<=waterfall_min_strength || !reserve(mesh,(n-2)*3))return;
    for(int i=2;i<n;i++){
        mesh->vertices[mesh->count++]=p[0];
        mesh->vertices[mesh->count++]=p[i-1];
        mesh->vertices[mesh->count++]=p[i];
    }
}

static void add_face(WaterfallMesh *mesh,const RegionData *c,WaterfallVertex *p,int n,bool channel,bool cave) {
    float strength=0;
    for(int i=0;i<n;i++)strength=fmaxf(strength,p[i].strength);
    if(strength<=waterfall_min_strength)return;
    const float half=CHUNK_SIZE*.5f;
    WaterfallVertex q[16];
    for(int axis=0;axis<2 && n;axis++){
        n=clip(p,n,q,axis,-half,1);
        n=clip(q,n,p,axis,half,-1);
    }
    if(n<3)return;
    if(!channel){append_polygon(mesh,c,p,n,false,cave);return;}
    float minx=half,minz=half,maxx=-half,maxz=-half;
    for(int i=0;i<n;i++){
        minx=fminf(minx,p[i].x);maxx=fmaxf(maxx,p[i].x);
        minz=fminf(minz,p[i].z);maxz=fmaxf(maxz,p[i].z);
    }
    int x0=qlcg_clampi((int)floorf((minx+half)/c->step),0,CHUNK_CELLS-1);
    int z0=qlcg_clampi((int)floorf((minz+half)/c->step),0,CHUNK_CELLS-1);
    for(int z=z0;z<CHUNK_CELLS && z*c->step-half<=maxz;z++){
        float top=z*c->step-half;
        WaterfallVertex row[16],cell[16],poly[16];
        int nr=clip(p,n,q,1,top,1);
        nr=clip(q,nr,row,1,top+c->step,-1);
        for(int x=x0;nr>=3 && x<CHUNK_CELLS && x*c->step-half<=maxx;x++){
            float left=x*c->step-half,diagonal=left+top+c->step;
            int nc=clip(row,nr,q,0,left,1);
            nc=clip(q,nc,cell,0,left+c->step,-1);
            for(int side=-1;side<=1 && nc>=3;side+=2){
                int np=clip(cell,nc,poly,2,diagonal,(float)side);
                append_polygon(mesh,c,poly,np,true,false);
            }
        }
    }
}

void qlcg_waterfall_strip(WaterfallMesh *mesh,const RegionData *c,const WaterfallRow a,
                          const WaterfallRow b,bool channel) {
    for(int i=0;i<WATERFALL_LANES;i++) {
        WaterfallVertex p[16]={a[i],a[i+1],b[i+1],b[i]};
        add_face(mesh,c,p,4,channel,false);
    }
}

void qlcg_waterfall_cave_strip(WaterfallMesh *mesh,const RegionData *c,const WaterfallRow a,
                              const WaterfallRow b,const float *air_a,const float *air_b) {
    for(int i=0;i<WATERFALL_LANES;i++) {
        const WaterfallVertex p[]={a[i],a[i+1],b[i+1],b[i]};
        const float d[]={air_a[i],air_a[i+1],air_b[i+1],air_b[i]};
        WaterfallVertex trimmed[16];int n=0;
        for(int j=0;j<4;j++) {
            int k=(j+1)%4;
            if(d[j]>=0)trimmed[n++]=p[j];
            if((d[j]<0)!=(d[k]<0)) {
                WaterfallVertex edge=mix_vertex(p[j],p[k],d[j]/(d[j]-d[k]));
                edge.strength=0;
                trimmed[n++]=edge;
            }
        }
        if(n>=3)add_face(mesh,c,trimmed,n,false,true);
    }
}

static bool open_impact(const RegionData *c,float x,float z) {
    const float half=CHUNK_SIZE*.5f;
    if(x < -half || x >= half || z < -half || z >= half)return false;
    int ix=qlcg_clampi((int)((x+half)/c->step),0,CHUNK_CELLS-1);
    int iz=qlcg_clampi((int)((z+half)/c->step),0,CHUNK_CELLS-1);
    return !qlcg_cell_draws_ice(c,ix,iz);
}

void qlcg_waterfall_stream_impact(WaterfallMesh *mesh,const RegionData *c,TerrainWaterImpact impact) {
    if(!open_impact(c,impact.x,impact.z))return;
    WaterfallVertex contact={.x=impact.x,.y=impact.y,.z=impact.z,.strength=impact.strength};
    meet_channel(&contact,c);
    if(contact.strength<.04f)return;
    impact.y=contact.y;
    impact.strength=contact.strength;
    TerrainWaterImpact *target=mesh->stream_impacts;
    for(int i=0;i<TERRAIN_STREAM_IMPACTS;i++){
        TerrainWaterImpact *prior=mesh->stream_impacts+i;
        if(prior->strength>0 && hypotf(impact.x-prior->x,impact.z-prior->z)<5.f){
            target=prior;
            break;
        }
        if(prior->strength<target->strength)target=prior;
    }
    if(impact.strength>target->strength)*target=impact;
}

float qlcg_waterfall_curtain(WaterfallMesh *mesh,const RegionData *c,const QlcgCave *v,TerrainWaterImpact *impact) {
    *impact=(TerrainWaterImpact){0};
    float feed=qlcg_cave_curtain_feed(c,v);
    if(feed<.01f)return 0;
    const QlcgCaveSegment *lip=v->segs;
    float dx=v->portal_x[0]-lip->bx,dz=v->portal_z[0]-lip->bz,len=hypotf(dx,dz);
    float drop=v->lip_level-v->water_level;
    if(len<.1f || drop<.1f)return 0;
    dx/=len;dz/=len;
    float width=v->curtain_width*sqrtf(feed),seed=(v->id&255)*.17f;
    int steps=qlcg_clampi((int)ceilf(sqrtf(drop)*4),7,20);
    WaterfallRow rows[2];
    for(int k=0;k<=steps+1;k++){
        float u=k?(k-1)/(float)steps:0,depth=u*u;
        float cx,cz;qlcg_cave_curtain_edge(v,1-depth,&cx,&cz);
        if(!k){cx-=1.4f*dx;cz-=1.4f*dz;}
        float y=v->lip_level-drop*depth+.065f-.15f*depth;
        float travel=k?u*sqrtf(drop)*1.8f:-1.4f;
        WaterfallVertex *row=rows[k%2];
        for(int i=0;i<=WATERFALL_LANES;i++){
            float side=2.f*i/WATERFALL_LANES-1,across=side*width;
            float fold=.22f*sinf(seed+across*1.28f)+.14f*sinf(across*2.6f-seed*.6f);
            float spread=across*(1-.065f*u+.085f*depth*sinf(seed+across*.9f));
            row[i]=(WaterfallVertex){cx+dz*spread+dx*fold,y+fold*(.15f-.6f*depth),
                cz-dx*spread+dz*fold,across+seed,travel,side,k?sqrtf(feed):0,
                .22f+.65f*u,qlcg_smoothf(.65f,1,u),-1};
        }
        if(k)qlcg_waterfall_strip(mesh,c,rows[1-k%2],row,false);
    }
    float cx,cz;qlcg_cave_curtain_edge(v,0,&cx,&cz);
    float tail=fminf(len*.60f,1.3f+.47f*sqrtf(drop))*sqrtf(feed);
    for(int k=0;k<=6;k++){
        float u=k/6.f,along=qlcg_lerpf(-.65f,tail,u);
        WaterfallVertex *row=rows[k%2];
        for(int i=0;i<=WATERFALL_LANES;i++){
            float side=2.f*i/WATERFALL_LANES-1,across=side*width*(1+.24f*u);
            float x=cx+dx*along+dz*across,z=cz+dz*along-dx*across;
            float y=v->water_level+.055f;
            row[i]=(WaterfallVertex){x,y,z,across+seed,along,side,sqrtf(feed),u,1,1};
        }
        if(k)qlcg_waterfall_strip(mesh,c,rows[1-k%2],row,false);
    }
    if(open_impact(c,cx,cz))
        *impact=(TerrainWaterImpact){cx,v->water_level+.12f,cz,dx,dz,width,drop,sqrtf(feed)};
    return width;
}
