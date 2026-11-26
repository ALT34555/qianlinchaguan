#include "cave_works_internal.h"
#include "world_caves_internal.h"
#include "cave_sites_internal.h"
#include "world_surface_dirty.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool qlcg_cave_reserve(void **data,int *cap,int need,size_t stride) {
    if (need<=*cap) return true;
    int n=*cap?2*(*cap):8;
    if(n<need) n=need;
    void *p=realloc(*data,(size_t)n*stride);
    if(!p) return false;
    *data=p;*cap=n;return true;
}
void qlcg_cave_work_dispose(CaveWorks *e) {
    if(e){free(e->routes);free(e->refs);free(e->tiles);free(e->torches);free(e);}
}
void qlcg_cave_works_free(MacroWorld *w) {
    qlcg_cave_work_dispose(w->cave_works);w->cave_works=NULL;
}
double qlcg_cave_wrap_x(const MacroWorld *w,double x) {
    if(qlcg_world_flat(w)) return x;
    double p=w->circumference;
    return x-floor((x+p*.5)/p)*p;
}
void qlcg_cave_work_dirty(MacroWorld *w,float x0,float z0,float x1,float z1) {
    uint32_t before=w->surface_revision++;
    qlcg_world_surface_dirty(w,w->delta_version,before,x0-3,z0-3,x1+3,z1+3,true);
}
unsigned qlcg_cave_route_count(const MacroWorld *w) {return w && w->cave_works?(unsigned)w->cave_works->route_count:0;}

static int ref_cmp(const void *aa,const void *bb) {
    const CaveRouteRef *a=aa,*b=bb;
    if(a->x!=b->x) return a->x<b->x?-1:1;
    if(a->z!=b->z) return a->z<b->z?-1:1;
    return (a->id>b->id)-(a->id<b->id);
}
static int sector(float x) {return (int)floorf(x/128);}
void qlcg_cave_index_routes(CaveWorks *e) {
    if(e->ref_count>1)qsort(e->refs,e->ref_count,sizeof(*e->refs),ref_cmp);
}
bool qlcg_cave_append_route(CaveWorks *e,const CaveRoute *route) {
    if(e->route_count>=CAVE_ROUTE_LIMIT || !qlcg_cave_route_valid(route)) return false;
    int first=e->ref_count;
    for(int i=1;i<route->count;i++) {
        CavePoint a=route->points[i-1],b=route->points[i];
        int x0=sector(fminf(a.x,b.x)-26),x1=sector(fmaxf(a.x,b.x)+26);
        int z0=sector(fminf(a.z,b.z)-26),z1=sector(fmaxf(a.z,b.z)+26);
        for(int x=x0;x<=x1;x++) for(int z=z0;z<=z1;z++) {
            bool found=false;
            for(int j=first;j<e->ref_count;j++) if(e->refs[j].x==x && e->refs[j].z==z) {found=true;break;}
            if(found) continue;
            if(!qlcg_cave_reserve((void**)&e->refs,&e->ref_cap,e->ref_count+1,sizeof(*e->refs))) goto failed;
            e->refs[e->ref_count++]=(CaveRouteRef){x,z,e->route_count};
        }
    }
    if(!qlcg_cave_reserve((void**)&e->routes,&e->route_cap,e->route_count+1,sizeof(*e->routes))) goto failed;
    e->routes[e->route_count++]=*route;
    return true;
failed:
    e->ref_count=first;return false;
}
int qlcg_cave_key_cmp(CaveTileKey a,CaveTileKey b) {
    if(a.x!=b.x) return a.x<b.x?-1:1;
    if(a.z!=b.z) return a.z<b.z?-1:1;
    return (a.y>b.y)-(a.y<b.y);
}
int qlcg_cave_tile_index(const CaveWorks *e,CaveTileKey k) {
    int a=0,b=e->tile_count;
    while(a<b){int m=a+(b-a)/2;if(qlcg_cave_key_cmp(e->tiles[m].key,k)<0)a=m+1;else b=m;}
    return a;
}
int qlcg_cave_tile_value(const uint8_t *cells,int n){return (cells[n/4]>>(2*(n%4)))&3;}
void qlcg_cave_tile_set(CaveTile *t,int n,int v) {
    int old=qlcg_cave_tile_value(t->cells,n),shift=2*(n%4);
    t->cells[n/4]=(uint8_t)((t->cells[n/4]&~(3<<shift))|(v<<shift));
    t->used+=(v!=0)-(old!=0);
}
static bool route_shape(const CaveRoute *r,int id,float x,float z,QlcgCave *c) {
    float length[CAVE_ROUTE_POINTS]={0};
    for(int i=1;i<r->count;i++){
        CavePoint a=r->points[i-1],b=r->points[i];
        length[i]=length[i-1]+hypotf(b.x-a.x,b.z-a.z);
    }
    *c=(QlcgCave){.id=0x80000000u+(unsigned)id,.kind=CAVE_KIND_CIV_TUNNEL,.portal_count=2,.seg_count=r->count-1};
    for(int i=0;i<r->count-1;i++) {
        CavePoint a=r->points[i],b=r->points[i+1];
        c->segs[i]=(QlcgCaveSegment){.ax=a.x-x,.ay=a.y,.az=a.z-z,.bx=b.x-x,.by=b.y,.bz=b.z-z,
            .rx=r->width_q*.125f,.ry=r->height_q*.125f,.floor_flat=1,
            .sky_a=length[i],
            .sky_b=length[r->count-1]-length[i+1],
            .portal_mask=(uint8_t)((i==0?1:0)|(i+2==r->count?2:0))};
    }
    for(int p=0;p<2;p++){
        CavePoint v=r->points[p?(int)r->count-1:0];
        c->portal_x[p]=v.x-x;c->portal_y[p]=v.y+1;c->portal_z[p]=v.z-z;c->portal_r[p]=r->width_q*.125f+2;
    }
    qlcg_cave_bounds(c);
    return c->min_x<=21 && c->max_x>=-21 && c->min_z<=21 && c->max_z>=-21;
}
void qlcg_cave_visit_works(const MacroWorld *w,double x0,double z0,double x1,double z1,
                           QlcgCaveVisitor visit,void *context) {
    const CaveWorks *e=w->cave_works;
    if(!e || !e->route_count)return;
    double mid=(x0+x1)*.5,shift=qlcg_world_flat(w)?0:mid-qlcg_cave_wrap_x(w,mid);
    double half=w->circumference*.5;
    unsigned char seen[(CAVE_ROUTE_LIMIT+7)/8]={0};
    for(int pass=-1;pass<=1;pass++) {
        if(pass && (qlcg_world_flat(w) || (pass<0?x0-shift>-half+CAVE_ROUTE_SPAN:x1-shift<half-CAVE_ROUTE_SPAN)))continue;
        double offset=shift+pass*(double)w->circumference;
        int left=sector((float)(x0-offset)),right=sector((float)(x1-offset));
        int top=sector((float)z0),bottom=sector((float)z1),lo=0,hi=e->ref_count;
        CaveRouteRef key={left,top,-1};
        while(lo<hi){int m=lo+(hi-lo)/2;if(ref_cmp(e->refs+m,&key)<0)lo=m+1;else hi=m;}
        for(int i=lo;i<e->ref_count && e->refs[i].x<=right;i++) {
            CaveRouteRef ref=e->refs[i];int k=ref.id;
            if(ref.z<top || ref.z>bottom || (seen[k/8]&(1u<<(k%8))))continue;
            QlcgCave c;
            route_shape(e->routes+k,k,0,0,&c);
            if(offset)qlcg_cave_translate(&c,offset,0);
            if(c.max_x<x0 || c.min_x>x1 || c.max_z<z0 || c.min_z>z1)continue;
            seen[k/8]|=(uint8_t)(1u<<(k%8));
            visit(&c,context);
        }
    }
}
static int collect(const CaveWorks *e,float x,float z,QlcgCave *out) {
    int count=0,lo=0,hi=e->ref_count;
    CaveRouteRef key={sector(x),sector(z),-1};
    while(lo<hi){int mid=lo+(hi-lo)/2;if(ref_cmp(e->refs+mid,&key)<0)lo=mid+1;else hi=mid;}
    for(int i=lo;i<e->ref_count && e->refs[i].x==key.x && e->refs[i].z==key.z;i++) {
        QlcgCave local;int id=e->refs[i].id;
        if(route_shape(e->routes+id,id,x,z,&local)){if(out)out[count]=local;count++;}
    }
    if(!e->tile_count) return count;
    for(int bx=(int)floorf((x-20)/8);bx<=(int)floorf((x+20)/8);bx++) {
        int z0=(int)floorf((z-20)/8),z1=(int)floorf((z+20)/8);
        int i=qlcg_cave_tile_index(e,(CaveTileKey){bx,z0,INT32_MIN});
        for(;i<e->tile_count && e->tiles[i].key.x==bx && e->tiles[i].key.z<=z1;i++) {
            const CaveTile *t=e->tiles+i;
            if(out){
                QlcgCave *c=out+count;memset(c,0,sizeof(*c));c->kind=CAVE_KIND_HAND_EDIT;
                c->hand.x=bx*8-x;c->hand.y=t->key.y*8;c->hand.z=t->key.z*8-z;
                c->min_x=c->hand.x-1;c->max_x=c->hand.x+8;c->min_y=c->hand.y-1;c->max_y=c->hand.y+8;
                c->min_z=c->hand.z-1;c->max_z=c->hand.z+8;
                memcpy(c->hand.cells,t->cells,sizeof(t->cells));c->hand.filter=t->filter;
            }
            count++;
        }
    }
    return count;
}
QlcgChunkCaves *qlcg_cave_work_chunk(const MacroWorld *w,double x,double z,const QlcgCave *natural,int n) {
    const CaveWorks *e=w->cave_works;
    float offsets[2]={(float)x,0};
    int passes=1,count=n;
    if(e && !qlcg_world_flat(w) && fabs(x)>w->circumference*.5-CAVE_ROUTE_SPAN-32)
        offsets[passes++]=(float)(x+(x<0?w->circumference:-w->circumference));
    if(e) for(int j=0;j<passes;j++)count+=collect(e,offsets[j],(float)z,NULL);
    if(!count) return NULL;
    QlcgChunkCaves *cc=calloc(1,sizeof(*cc)+(size_t)count*sizeof(*natural));if(!cc)return NULL;
    if(n)memcpy(cc->caves,natural,(size_t)n*sizeof(*natural));
    if(e) for(int j=0;j<passes;j++)n+=collect(e,offsets[j],(float)z,cc->caves+n);
    cc->count=n;cc->min_y=INFINITY;cc->max_y=-INFINITY;cc->buried_only=true;
    for(int i=0;i<n;i++){
        const QlcgCave *c=cc->caves+i;
        if(c->river_flow>0)cc->has_river=true;
        cc->min_y=fminf(cc->min_y,c->min_y);cc->max_y=fmaxf(cc->max_y,c->max_y);
        if((c->kind!=CAVE_KIND_UNDERGROUND_TUNNEL && c->kind!=CAVE_KIND_POND) || c->portal_count)cc->buried_only=false;
    }
    RegionData view={.caves=cc};
    for(int i=0;i<n;i++){
        QlcgCave *c=cc->caves+i;
        if(c->kind!=CAVE_KIND_HAND_EDIT || !c->hand.filter)continue;
        for(int k=0;k<512;k++){
            int v=qlcg_cave_tile_value(c->hand.cells,k);
            if(!v)continue;
            float x=c->hand.x+k%8,z=c->hand.z+(k/8)%8,y=c->hand.y+k/64;
              if((qlcg_cave_base_at(&view,x,y,z)>0)==(v==1))
                c->hand.cells[k/4]&=(uint8_t)~(3u<<(2*(k%4)));
        }
    }
    return cc;
}
