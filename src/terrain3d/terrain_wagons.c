#include "terrain_roads.h"
#include "terrain_types.h"
#include "systems/dolls/doll_caravan.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct {float x,y,z;} Point;
typedef struct {Point p,n;float color[3];} WagonVertex;
typedef struct {WagonVertex v[4096];int count;} WagonMesh;
static void triangle(WagonMesh *m,Point a,Point b,Point c,unsigned rgb) {
    Point u={b.x-a.x,b.y-a.y,b.z-a.z},v={c.x-a.x,c.y-a.y,c.z-a.z};
    Point n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    float length=hypotf(hypotf(n.x,n.z),n.y);
    if(length<1.e-7f || m->count+3>4096) return;
    n.x/=length;n.y/=length;n.z/=length;
    WagonVertex p={.n=n,.color={((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f}};
    p.p=a;m->v[m->count++]=p;p.p=b;m->v[m->count++]=p;p.p=c;m->v[m->count++]=p;
}
static void quad(WagonMesh *m,Point a,Point b,Point c,Point d,unsigned rgb) {
    triangle(m,a,b,c,rgb);triangle(m,a,c,d,rgb);
}
static void timber(WagonMesh *m,float x,float y,float z,float width,float height,float depth,float tilt,unsigned rgb) {
    Point p[8];float c=cosf(tilt),s=sinf(tilt);
    for(int i=0;i<8;i++) {
        float dx=(i&1?.5f:-.5f)*width,dy=(i&2?.5f:-.5f)*height;
        p[i]=(Point){x+c*dx-s*dy,y+s*dx+c*dy,z+(i&4?.5f:-.5f)*depth};
    }
    static const uint8_t sides[][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3}};
    for(int i=0;i<6;i++) quad(m,p[sides[i][0]],p[sides[i][1]],p[sides[i][2]],p[sides[i][3]],rgb);
}
static void wheel(WagonMesh *m,float x,float z) {
    const float r=.39f;
    for(int i=0;i<12;i++) {
        Point ring[8];
        for(int k=0;k<8;k++) {
            float angle=(i+(k&1))*.523598776f,rad=(k&2)?r-.07f:r;
            ring[k]=(Point){x+cosf(angle)*rad,r+sinf(angle)*rad,z+(k&4?.055f:-.055f)};
        }
        quad(m,ring[0],ring[1],ring[5],ring[4],0x4c443d);
        quad(m,ring[4],ring[5],ring[7],ring[6],0x856744);
        quad(m,ring[0],ring[2],ring[3],ring[1],0x856744);
    }
    for(int i=0;i<4;i++) timber(m,x,r,z,.69f,.037f,.055f,i*.78539816f,0x906e49);
    timber(m,x,r,z,.15f,.15f,.18f,0,0x534b42);
}
static Point coat_point(Point center,Point radius,float tilt,int latitude,int longitude) {
    float a=(latitude-2)*.78539816f,b=longitude*.78539816f;
    float x=radius.x*cosf(a)*cosf(b),y=radius.y*sinf(a);
    return (Point){center.x+x*cosf(tilt)-y*sinf(tilt),center.y+x*sinf(tilt)+y*cosf(tilt),center.z+radius.z*cosf(a)*sinf(b)};
}
static void coat(WagonMesh *m,Point center,Point radius,float tilt,unsigned rgb) {
    for(int j=0;j<4;j++) for(int k=0;k<8;k++) {
        Point a=coat_point(center,radius,tilt,j,k),b=coat_point(center,radius,tilt,j+1,k);
        Point c=coat_point(center,radius,tilt,j+1,k+1),d=coat_point(center,radius,tilt,j,k+1);
        quad(m,a,b,c,d,rgb);
    }
}
static void model(WagonMesh *m) {
    timber(m,-.7f,.68f,0,2.05f,.14f,1.15f,0,0x98754e);
    for(int side=-1;side<=1;side+=2) {
        wheel(m,-1.38f,side*.67f);wheel(m,-.03f,side*.67f);
        for(int row=0;row<2;row++) timber(m,-.7f,.80f+.17f*row,side*.56f,2.03f,.14f,.05f,0,0xa98253);
        timber(m,.94f,.73f,side*.40f,2.f,.07f,.06f,.035f,0x745337);
    }
    timber(m,-1.69f,.90f,0,.08f,.36f,1.1f,0,0x956e49);
    timber(m,-.70f,.97f,.10f,.78f,.46f,.71f,0,0x86643d);
    coat(m,(Point){-1.18f,1.01f,-.10f},(Point){.26f,.25f,.32f},.10f,0xa69a75);
    coat(m,(Point){1.65f,1.02f,0},(Point){.72f,.37f,.29f},.02f,0x85583e);
    coat(m,(Point){2.16f,1.44f,0},(Point){.50f,.21f,.20f},1.00f,0x825439);
    coat(m,(Point){2.49f,1.74f,0},(Point){.33f,.17f,.16f},-.48f,0x906146);
    timber(m,1.0f,.91f,.015f,.13f,.65f,.12f,-.18f,0x3b302b);
    for(int side=-1;side<=1;side+=2) {
        timber(m,2.39f,1.98f,side*.095f,.075f,.17f,.065f,-.16f,0x705037);
        for(int leg=0;leg<2;leg++) {
            float x=1.65f+(leg?.47f:-.48f),offset=side*(leg?-.08f:.08f);
            timber(m,x+offset,.49f,side*.19f,.13f,.83f,.115f,offset*1.8f,0x765139);
            timber(m,x+offset*1.8f,.095f,side*.19f,.17f,.16f,.13f,0,0x403932);
        }
        timber(m,1.89f,1.01f,side*.283f,.09f,.48f,.035f,-.20f,0x493b2f);
    }
}
static bool upload(TerrainRenderer *tr) {
    if(tr->wagon_vao) return true;
    WagonMesh *m=calloc(1,sizeof(*m));if(!m) return false;
    model(m);tr->wagon_vertices=m->count;
    glGenVertexArrays(1,&tr->wagon_vao);glBindVertexArray(tr->wagon_vao);
    glGenBuffers(1,&tr->wagon_mesh);glBindBuffer(GL_ARRAY_BUFFER,tr->wagon_mesh);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(m->count*sizeof(*m->v)),m->v,GL_STATIC_DRAW);free(m);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(WagonVertex),0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(WagonVertex),(void*)offsetof(WagonVertex,n));
    glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(WagonVertex),(void*)offsetof(WagonVertex,color));
    glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);glEnableVertexAttribArray(5);
    glGenBuffers(1,&tr->wagon_poses);glBindBuffer(GL_ARRAY_BUFFER,tr->wagon_poses);
    glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(PropInstGPU),0);
    glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,sizeof(PropInstGPU),(void*)offsetof(PropInstGPU,sx));
    glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(PropInstGPU),(void*)offsetof(PropInstGPU,rot));
    for(int i=2;i<=4;i++) {glEnableVertexAttribArray(i);glVertexAttribDivisor(i,1);}
    return true;
}
void qlcg_terrain_wagons_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainFrustum *frustum) {
    if(!w->roads || !w->placed_used) return;
    PropInstGPU *poses=NULL;size_t used=0,cap=0;
    for(size_t i=0;i<w->placed_used;i++) {
        QlcgDollRef ref=w->placed_refs[i];int id=(int)ref.faction_hint-1;
        if(!ref.camp_uid[0] || ref.plane_x!=w->opt.plane_x || ref.plane_z!=w->opt.plane_z) continue;
        if((unsigned)id>=(unsigned)w->faction_count || strcmp(w->factions[id].uid,ref.camp_uid)) {
            if(!qlcg_doll_resolve(w,ref,NULL,&id) || id<0) continue;
        }
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,id);
        if(!camp) continue;
        const QlcgCaravan *g=&camp->caravan;
        if(!g->wagon || g->leader_id!=ref.id || g->cursor>=g->length || g->cave_mode || g->directions[g->cursor]!=CARAVAN_ROAD) continue;
        int edge=g->roads[g->cursor].edge;
        if((unsigned)edge>=(unsigned)w->roads->edges_used) continue;
        const RoadEdge *e=w->roads->edges+edge;
        if(e->retired || (e->tier!=1 && e->tier!=2)) continue;
        const QlcgDollLifeResident *lead=qlcg_doll_resolve(w,ref,NULL,NULL);
        if(!lead || lead->cave_feet) continue;
        float sn=sinf(lead->yaw),cs=cosf(lead->yaw);
        float x=(float)qlcg_road_dx(w,reg->center_x,lead->wx)-2.6f*sn+.9f*cs;
        float z=(float)(lead->wz-reg->center_z)-2.6f*cs-.9f*sn;
        float y=qlcg_region_height_at(reg,x,z);
        if(!isfinite(y)) continue;
        float px=(float)(reg->center_x-tr->anchor_x+x),pz=(float)(reg->center_z-tr->anchor_z+z);
        if(!qlcg_frustum_sphere(frustum,px,y+1,pz,3.2f)) continue;
        if(used==cap) {
            size_t next=cap?2*cap:4;
            PropInstGPU *v=realloc(poses,next*sizeof(*v));if(!v) break;
            poses=v;cap=next;
        }
        poses[used++]=(PropInstGPU){px,y+(e->tier==2?.11f:0),pz,1,1,1,1.57079633f-lead->yaw};
    }
    if(used && upload(tr)) {
        glBindVertexArray(tr->wagon_vao);glBindBuffer(GL_ARRAY_BUFFER,tr->wagon_poses);
        glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(used*sizeof(*poses)),poses,GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES,0,tr->wagon_vertices,(GLsizei)used);
    }
    free(poses);
}
void qlcg_terrain_wagons_free(TerrainRenderer *tr) {
    if(tr->wagon_vao) qlcg_gl_delete_vertex_arrays(1,&tr->wagon_vao);
    if(tr->wagon_poses) qlcg_gl_delete_buffers(1,&tr->wagon_poses);
    if(tr->wagon_mesh) qlcg_gl_delete_buffers(1,&tr->wagon_mesh);
    tr->wagon_poses=tr->wagon_mesh=tr->wagon_vao=0;tr->wagon_vertices=0;
}
