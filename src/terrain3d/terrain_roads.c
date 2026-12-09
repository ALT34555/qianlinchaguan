#include "terrain_roads.h"
#include "terrain_types.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

typedef struct {PropInstGPU p;float grade[2];} RoadInstance;
typedef struct {
    const MacroWorld *w;
    const RegionData *reg;
    TerrainRenderer *tr;
    RoadInstance *items;
    int used,cap;
} RoadBatch;
static void box(RoadBatch *s,float x,float y,float z,float length,float height,float width,
                float yaw,float along,float across,int color) {
    if(!isfinite(y)) return;
    if(s->used==s->cap) {
        int cap=s->cap?s->cap*2:32;
        RoadInstance *v=realloc(s->items,(size_t)cap*sizeof(*v));
        if(!v) return;
        s->items=v;s->cap=cap;
    }
    s->items[s->used++]=(RoadInstance){.p={(float)(s->reg->center_x-s->tr->anchor_x+x),y,
        (float)(s->reg->center_z-s->tr->anchor_z+z),length,height,width,yaw,
        ((color>>16)&255)/255.f,((color>>8)&255)/255.f,(color&255)/255.f},.grade={along,across}};
}
static float ground(const RoadBatch *s,double x,double z) {
    return qlcg_region_height_at(s->reg,(float)fmin(15.99,fmax(-15.99,x)),(float)fmin(15.99,fmax(-15.99,z)));
}
static bool clip(double p,double d,double *lo,double *hi) {
    if(fabs(d)<1e-8) return p>=-16 && p<16;
    double a=(-16-p)/d,b=(16-p)/d;
    *lo=fmax(*lo,fmin(a,b));*hi=fmin(*hi,fmax(a,b));return *lo<*hi;
}
static void landing(RoadBatch *s,const RoadNode *port,float x,float z) {
    if(port->kind!=ROAD_PORT || x< -16 || x>=16 || z< -16 || z>=16) return;
    for(int i=0;i<8;i++) {
        float yaw=i*.78539816f,dx=cosf(yaw),dz=sinf(yaw);
        float water=qlcg_region_water_at(s->reg,x+5*dx,z+5*dz),h=ground(s,x,z);
        if(!isfinite(water) || water< -10000 || !isfinite(h)) continue;
        float level=fmaxf(water+.55f,h+.1f);
        box(s,x+2.6f*dx,level,z+2.6f*dz,5.6f,.16f,2.2f,yaw,0,0,0x82684a);
        for(int j=0;j<2;j++) for(int k=-1;k<=1;k+=2) {
            float px=x+(1+3*j)*dx-k*.85f*dz,pz=z+(1+3*j)*dz+k*.85f*dx,bed=ground(s,px,pz)-.6f;
            box(s,px,(level+bed)*.5f,pz,.29f,fmaxf(.4f,level-bed),.29f,yaw,0,0,0x726e64);
        }
        break;
    }
}
static bool first_port_edge(const RoadNetwork *n,int at,int edge) {
    if(n->nodes[at].kind!=ROAD_PORT) return false;
    for(int id=n->nodes[at].first;id>=0;) {
        const RoadEdge *e=n->edges+id;
        if(!e->retired && !e->tunnel) return id==edge;
        id=e->next[e->b==at];
    }
    return false;
}
static void segment(const RoadSegment *r,void *context) {
    RoadBatch *s=context;RoadNetwork *n=s->w->roads;const RoadEdge *e=n->edges+r->edge;
    double ax=qlcg_road_dx(s->w,s->reg->center_x,r->a.x),az=r->a.z-s->reg->center_z;
    double dx=(r->b.x-r->a.x)/r->length,dz=(r->b.z-r->a.z)/r->length;
    if(r->piece==0 && first_port_edge(n,e->a,r->edge)) landing(s,n->nodes+e->a,(float)ax,(float)az);
    if(r->piece==e->count && first_port_edge(n,e->b,r->edge))
        landing(s,n->nodes+e->b,(float)(ax+dx*r->length),(float)(az+dz*r->length));
    if(e->tier<2) return;
    double lo=0,hi=r->length;
    if(!clip(ax,dx,&lo,&hi) || !clip(az,dz,&lo,&hi)) return;
    float yaw=(float)atan2(dz,dx);
    for(double a=lo;a<hi-.001;) {
        double b=fmin(hi,(floor((r->offset+a)/4)+1)*4-r->offset);
        if(b<=a+.00001) b=fmin(hi,a+4);
        double mid=(a+b)*.5;
        float x=(float)(ax+dx*mid),z=(float)(az+dz*mid),length=(float)(b-a);
        float h0=ground(s,ax+dx*a,az+dz*a),h1=ground(s,ax+dx*b,az+dz*b),h=(h0+h1)*.5f;
        float grade=(h1-h0)/length,across=(ground(s,x-dz,z+dx)-ground(s,x+dz,z-dx))*.5f;
        float water=qlcg_region_water_at(s->reg,x,z);
        bool pier=isfinite(water) && water>h;
        if(pier) {
            float deck=water+.48f;
            box(s,x,(deck+h)*.5f,z,.65f,deck-h+.2f,1.5f,yaw,0,0,0x777772);
            h=deck;grade=across=0;
        }
        if(e->tier==2) {
            float layer=(float)(r->edge&3)*.003f;
            box(s,x,h+.035f+layer,z,length+.01f,.12f,6.5f,yaw,grade,across,e->style==1?0x989995:0x42474a);
            if(((int)floor((r->offset+mid)/4)&1)==0)
                box(s,x,h+.102f+layer,z,length,.015f,.11f,yaw,grade,across,0xd0c6a0);
        } else {
            for(int k=-1;k<=1;k+=2)
                box(s,x-k*.73f*(float)dz,h+.19f+k*.73f*across,z+k*.73f*(float)dx,
                    length+.012f,.14f,.10f,yaw,grade,across,0x777e82);
            double t=ceil((r->offset+a)/.8)*.8-r->offset;
            for(;t<b-1e-7;t+=.8)
                box(s,(float)(ax+dx*t),h+.07f+(float)(t-mid)*grade,(float)(az+dz*t),.23f,.13f,2.5f,yaw,grade,across,0x654c39);
            if(pier) box(s,x,h-.025f,z,length,.18f,3.1f,yaw,0,0,0x827d73);
        }
        double mark=ceil((r->offset+a)/100.)*100-r->offset;
        if(mark<b && r->offset+mark>=100) {
            float side=qlcg_road_width(e->tier)*.5f+.5f;
            float px=(float)(ax+dx*mark-dz*side),pz=(float)(az+dz*mark+dx*side);
            box(s,px,ground(s,px,pz)+.38f,pz,.30f,.76f,.24f,yaw,0,0,0xc2b9a1);
        }
        a=b;
    }
}
static void cube(TerrainRenderer *tr) {
    if(tr->road_box_vbo) return;
    PropMeshVert v[36];int used=0;
    static const int order[]={0,1,2,0,2,3};
    for(int axis=0;axis<3;axis++) for(int side=-1;side<=1;side+=2) for(int i=0;i<6;i++) {
        int k=order[side>0?i:5-i];float p[3];
        p[axis]=side*.5f;
        p[(axis+1)%3]=(k==1 || k==2)?.5f:-.5f;p[(axis+2)%3]=k>=2?.5f:-.5f;
        v[used++]=(PropMeshVert){p[0],p[1],p[2]};
    }
    glGenBuffers(1,&tr->road_box_vbo);glBindBuffer(GL_ARRAY_BUFFER,tr->road_box_vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STATIC_DRAW);
}
void qlcg_terrain_road_upload(TerrainRenderer *tr,TerrainChunkGPU *gpu,const RegionData *reg,const MacroWorld *w) {
    RoadBatch s={.reg=reg,.tr=tr,.w=w};
    if(gpu->road_surface) qlcg_road_visit_chunk(w,reg->center_cx,reg->center_cz,segment,&s);
    gpu->road_count=s.used;
    if(!s.used) {free(s.items);return;}
    cube(tr);
    if(!gpu->road_vao) {
        glGenVertexArrays(1,&gpu->road_vao);glBindVertexArray(gpu->road_vao);
        glBindBuffer(GL_ARRAY_BUFFER,tr->road_box_vbo);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(PropMeshVert),0);
        glEnableVertexAttribArray(0);
        glGenBuffers(1,&gpu->road_instances);glBindBuffer(GL_ARRAY_BUFFER,gpu->road_instances);
        const int attr[]={2,3,4,5,9},width[]={3,3,1,3,2};
        const size_t offset[]={0,offsetof(PropInstGPU,sx),offsetof(PropInstGPU,rot),offsetof(PropInstGPU,r),offsetof(RoadInstance,grade)};
        for(int j=0;j<5;j++) {
            glVertexAttribPointer(attr[j],width[j],GL_FLOAT,GL_FALSE,sizeof(RoadInstance),(void*)offset[j]);
            glEnableVertexAttribArray(attr[j]);glVertexAttribDivisor(attr[j],1);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER,gpu->road_instances);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)s.used*sizeof(*s.items)),s.items,GL_STATIC_DRAW);
    free(s.items);
}
void qlcg_terrain_roads_draw(TerrainRenderer *tr,const RegionData *reg,const TerrainFrustum *frustum) {
    RegionStream *st=reg->stream;
    if(!st || !tr->road_box_vbo) return;
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f,-2.0f);
    for(int i=0;i<st->count;i++) {
        const TerrainChunkGPU *g=tr->chunks+st->active[i];
        if(!g->road_count || !qlcg_frustum_bounds(frustum,&g->bounds)) continue;
        glBindVertexArray(g->road_vao);glDrawArraysInstanced(GL_TRIANGLES,0,36,g->road_count);
    }
    glPolygonOffset(0.0f,0.0f);
    glDisable(GL_POLYGON_OFFSET_FILL);
}
