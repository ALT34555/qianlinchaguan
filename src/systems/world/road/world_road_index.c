#include "world_road_internal.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/surface/world_surface_dirty.h"
#include "core/math_util.h"
#include <float.h>

/* 线段仅存一份并按区块索引 */
enum { ROAD_CACHE_SETS=2048,ROAD_CACHE_WAYS=4 };
typedef struct { RoadSegment s; double x0,z0,x1,z1; } SegmentBox;
typedef struct { double x0,z0,x1,z1; int left,right,first,count; } Branch;
typedef struct { int x,z,count,cap,*refs;uint64_t used; } ChunkRoads;
struct RoadIndex {
    SegmentBox *boxes;
    Branch *tree;
    int count,branches;
    uint64_t clock;
    ChunkRoads *cache[ROAD_CACHE_SETS];
};
void qlcg_road_index_free(RoadNetwork *n) {
    struct RoadIndex *idx=n->index;
    if(!idx) return;
    for(int i=0;i<ROAD_CACHE_SETS;i++) if(idx->cache[i]) {
        for(int j=0;j<ROAD_CACHE_WAYS;j++) free(idx->cache[i][j].refs);
        free(idx->cache[i]);
    }
    free(idx->boxes);free(idx->tree);free(idx);n->index=NULL;
}
static int branch(struct RoadIndex *idx,int first,int count) {
    int id=idx->branches++;
    Branch *b=idx->tree+id;
    *b=(Branch){DBL_MAX,DBL_MAX,-DBL_MAX,-DBL_MAX,-1,-1,first,count};
    for(int i=first;i<first+count;i++) {
        SegmentBox *s=idx->boxes+i;
        b->x0=fmin(b->x0,s->x0);b->x1=fmax(b->x1,s->x1);
        b->z0=fmin(b->z0,s->z0);b->z1=fmax(b->z1,s->z1);
    }
    if(count<=8) return id;
    bool horizontal=b->x1-b->x0>b->z1-b->z0;
    double middle=horizontal?b->x0+b->x1:b->z0+b->z1;
    int split=first;
    for(int i=first;i<first+count;i++) {
        SegmentBox *s=idx->boxes+i;
        if((horizontal?s->x0+s->x1:s->z0+s->z1)<middle) {
            SegmentBox temp=*s;*s=idx->boxes[split];idx->boxes[split++]=temp;
        }
    }
    if(split-first<count/8 || first+count-split<count/8) split=first+count/2;
    b->left=branch(idx,first,split-first);b->right=branch(idx,split,first+count-split);
    return id;
}
static struct RoadIndex *build_index(const MacroWorld *w) {
    RoadNetwork *n=w->roads;
    if(!n || !n->edges_used) return NULL;
    if(n->index) return n->index;
    int count=0;
    for(int i=0;i<n->edges_used;i++) if(!n->edges[i].retired && !n->edges[i].tunnel) count+=1+n->edges[i].count;
    struct RoadIndex *idx=calloc(1,sizeof(*idx));
    if(!idx) return NULL;
    if(count) {
        idx->boxes=malloc((size_t)count*sizeof(*idx->boxes));
        idx->tree=malloc((size_t)count*2*sizeof(*idx->tree));
        if(!idx->boxes || !idx->tree) {free(idx->boxes);free(idx->tree);free(idx);return NULL;}
    }
    for(int i=0;i<n->edges_used;i++) {
        const RoadEdge *e=n->edges+i;
        if(e->retired || e->tunnel) continue;
        RoadPoint a=n->nodes[e->a].p;
        float offset=0;
        for(int j=1;j<=e->count+1;j++) {
            RoadPoint p=qlcg_road_point(n,e,j),b={a.x+qlcg_road_dx(w,a.x,p.x),p.z};
            double pad=qlcg_road_width(e->tier)*.5+4;
            float len=(float)hypot(b.x-a.x,b.z-a.z);
            idx->boxes[idx->count++]=(SegmentBox){{a,b,offset,len,i,j-1},
                fmin(a.x,b.x)-pad,fmin(a.z,b.z)-pad,fmax(a.x,b.x)+pad,fmax(a.z,b.z)+pad};
            offset+=len;a=p;
        }
    }
    if(count) branch(idx,0,count);
    n->index=idx;return idx;
}
static bool segment_overlaps(const MacroWorld *w,const SegmentBox *s,double x0,double z0,double x1,double z1) {
    QlcgSurfaceBounds bounds={.x0=s->x0,.x1=s->x1,.z0=s->z0,.z1=s->z1,.line_x=s->s.a.x,.line_z=s->s.a.z,
        .dx=s->s.b.x-s->s.a.x,.dz=s->s.b.z-s->s.a.z,.pad=fmin(s->s.a.x,s->s.b.x)-s->x0};
    return qlcg_surface_bounds_overlap(w,&bounds,x0,z0,x1,z1);
}
static void visit_bounds(const MacroWorld *w,const struct RoadIndex *idx,int id,double x0,double z0,double x1,double z1,RoadVisitor visit,void *data) {
    const Branch *b=idx->tree+id;
    if(x0>b->x1 || x1<b->x0 || z0>b->z1 || z1<b->z0) return;
    if(b->left>=0) {
        visit_bounds(w,idx,b->left,x0,z0,x1,z1,visit,data);visit_bounds(w,idx,b->right,x0,z0,x1,z1,visit,data);
    } else for(int i=b->first;i<b->first+b->count;i++) {
        const SegmentBox *s=idx->boxes+i;
        if(segment_overlaps(w,s,x0,z0,x1,z1)) visit(&s->s,data);
    }
}
void qlcg_road_visit_rect(const MacroWorld *w,double x0,double z0,double x1,double z1,RoadVisitor visit,void *context) {
    struct RoadIndex *idx=build_index(w);
    if(!idx || !idx->count) return;
    if(!qlcg_world_flat(w) && x1-x0<w->circumference) {
        double shift=round((x0+x1)*.5/w->circumference)*w->circumference;
        x0-=shift;x1-=shift;
        visit_bounds(w,idx,0,x0-w->circumference,z0,x1-w->circumference,z1,visit,context);
        visit_bounds(w,idx,0,x0+w->circumference,z0,x1+w->circumference,z1,visit,context);
    } else if(!qlcg_world_flat(w)) {x0=idx->tree[0].x0;x1=idx->tree[0].x1;}
    visit_bounds(w,idx,0,x0,z0,x1,z1,visit,context);
}
static bool collect(const MacroWorld *w,struct RoadIndex *idx,ChunkRoads *c,int id,double x,double z) {
    Branch *b=idx->tree+id;
    if(x+CHUNK_SIZE<b->x0 || z+CHUNK_SIZE<b->z0 || x>b->x1 || z>b->z1) return true;
    if(b->left>=0) return collect(w,idx,c,b->left,x,z) && collect(w,idx,c,b->right,x,z);
    for(int i=b->first;i<b->first+b->count;i++) {
        SegmentBox *s=idx->boxes+i;
        if(!segment_overlaps(w,s,x,z,x+CHUNK_SIZE,z+CHUNK_SIZE)) continue;
        if(c->count==c->cap) {
            int cap=c->cap?c->cap*2:4;
            int *v=realloc(c->refs,(size_t)cap*sizeof(*v));
            if(!v) return false;
            c->refs=v;c->cap=cap;
        }
        c->refs[c->count++]=i;
    }
    return true;
}
static ChunkRoads *chunk(const MacroWorld *w,int cx,int cz) {
    if(!w || !w->roads || !qlcg_claims_canonical(w,&cx,cz)) return NULL;
    struct RoadIndex *idx=build_index(w);
    if(!idx || !idx->count) return NULL;
    unsigned key=qlcg_hash_u32((uint32_t)cx^qlcg_hash_u32((uint32_t)cz))%ROAD_CACHE_SETS;
    ChunkRoads *set=idx->cache[key];
    if(!set) {
        set=idx->cache[key]=calloc(ROAD_CACHE_WAYS,sizeof(*set));
        if(!set) return NULL;
    }
    ChunkRoads *c=set;
    for(int i=0;i<ROAD_CACHE_WAYS;i++) {
        ChunkRoads *slot=set+i;
        if(slot->used && slot->x==cx && slot->z==cz) {
            slot->used=++idx->clock;
            return slot;
        }
        if(slot->used<c->used) c=slot;
    }
    c->x=cx;c->z=cz;c->count=0;c->used=0;
    double x=(double)cx*CHUNK_SIZE,z=(double)cz*CHUNK_SIZE;
    if(!collect(w,idx,c,0,x,z)) return NULL;
    if(!qlcg_world_flat(w)) {
        if(!collect(w,idx,c,0,x+w->circumference,z) || !collect(w,idx,c,0,x-w->circumference,z)) return NULL;
    }
    c->used=++idx->clock;return c;
}
bool qlcg_road_chunk_used(const MacroWorld *w,int cx,int cz) {
    ChunkRoads *c=chunk(w,cx,cz);return c && c->count;
}
void qlcg_road_visit_chunk(const MacroWorld *w,int cx,int cz,RoadVisitor visit,void *context) {
    ChunkRoads *c=chunk(w,cx,cz);
    if(c) for(int i=0;i<c->count;i++) visit(&w->roads->index->boxes[c->refs[i]].s,context);
}
static double project(const MacroWorld *w,const RoadSegment *s,RoadPoint p,double *along,double *cross) {
    double dx=(s->b.x-s->a.x)/s->length,dz=(s->b.z-s->a.z)/s->length;
    double x=qlcg_road_dx(w,s->a.x,p.x),z=p.z-s->a.z;
    *along=x*dx+z*dz;*cross=z*dx-x*dz;
    return hypot(*cross,fmax(0,fmax(-*along,*along-s->length)));
}
RoadSurface qlcg_road_surface(const MacroWorld *w,int cx,int cz,double x,double z) {
    RoadSurface best={.edge=-1,.clearance=-16,.cap=-16};
    ChunkRoads *c=chunk(w,cx,cz);
    if(!c) return best;
    for(int i=0;i<c->count;i++) {
        const RoadSegment *s=&w->roads->index->boxes[c->refs[i]].s;
        const RoadEdge *e=w->roads->edges+s->edge;
        double along,cross,d=project(w,s,(RoadPoint){x,z},&along,&cross);
        float width=qlcg_road_width(e->tier),clear=width*.5f-(float)d;
        if(clear<-4) continue;
        if(best.edge>=0) {
            int old=w->roads->edges[best.edge].tier;
            if((clear>0 && best.clearance>0 && old!=e->tier)?old>e->tier:best.clearance>=clear) continue;
        }
        best=(RoadSurface){.u=(float)(.5+cross/width),.v=(float)((s->offset+along)/width),
            .cap=(float)(fmin(along,s->length-along)+width*.5),.clearance=clear,.edge=s->edge};
    }
    return best;
}
float qlcg_road_speed_at(const MacroWorld *w,double x,double z) {
    if(!w || !w->roads) return 1;
    RoadSurface s=qlcg_road_surface(w,(int)floor(x/CHUNK_SIZE),(int)floor(z/CHUNK_SIZE),x,z);
    return s.edge>=0 && s.clearance>=0?qlcg_road_speed(w->roads->edges[s.edge].tier):1;
}
int qlcg_road_nearest_tier(const MacroWorld *w,RoadPoint p,float range,int min_tier,RoadLeg *hit) {
    if(!w || !w->roads) return -1;
    int best=-1;
    int cx=(int)floor(p.x/CHUNK_SIZE),cz=(int)floor(p.z/CHUNK_SIZE);
    int radius=(int)ceil(range/CHUNK_SIZE);
    for(int z=cz-radius;z<=cz+radius;z++) for(int x=cx-radius;x<=cx+radius;x++) {
        ChunkRoads *c=chunk(w,x,z);
        if(!c) continue;
        for(int i=0;i<c->count;i++) {
            const RoadSegment *s=&w->roads->index->boxes[c->refs[i]].s;
            if(w->roads->edges[s->edge].tier<min_tier) continue;
            double along,cross,dist=project(w,s,p,&along,&cross);
            if(dist>range || (dist==range && best>=0 && s->edge>=best)) continue;
            range=(float)dist;best=s->edge;
            float at=s->offset+(float)fmin(s->length,fmax(0,along));
            if(hit) *hit=(RoadLeg){best,at,at};
        }
    }
    return best;
}
int qlcg_road_nearest(const MacroWorld *w,RoadPoint p,float range,RoadLeg *hit) {
    return qlcg_road_nearest_tier(w,p,range,0,hit);
}
