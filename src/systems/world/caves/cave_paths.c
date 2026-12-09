#include "cave_sites_internal.h"
#include "cave_works_internal.h"
#include "cave_ore.h"
#include "cave_water_internal.h"
#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/ecology/decoration_collision.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static CavePoint between(CavePoint a,CavePoint b,float t) {
    return (CavePoint){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
static float distance(CavePoint a,CavePoint b) {
    return hypotf(hypotf(b.x-a.x,b.z-a.z),b.y-a.y);
}
static CavePoint endpoint(const QlcgCaveSegment *s,int end) {
    return end?(CavePoint){s->bx,s->by,s->bz}:(CavePoint){s->ax,s->ay,s->az};
}
static CavePoint nearest(CavePoint a,CavePoint b,CavePoint p) {
    float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    float t=((p.x-a.x)*dx+(p.y-a.y)*dy+(p.z-a.z)*dz)/fmaxf(.001f,dx*dx+dy*dy+dz*dz);
    return between(a,b,qlcg_clampf(t,0,1));
}
static bool append(QlcgCaveVisit *path,CavePoint p) {
    float d=path->count?distance(path->points[path->count-1],p):0;
    if(path->count && d<.05f)return true;
    if(path->count>=sizeof(path->points)/sizeof(*path->points))return false;
    path->points[path->count++]=p;path->length+=d;
    return true;
}
static const RegionData *probe_chunk(CaveProbe *p,CavePoint at) {
    const MacroWorld *w=p->world;
    int cx=(int)floor(at.x/(double)CHUNK_SIZE),cz=(int)floor(at.z/(double)CHUNK_SIZE);
    if(!p->ready || p->chunk.center_cx!=cx || p->chunk.center_cz!=cz) {
        qlcg_cave_probe_close(p);
        p->chunk=(RegionData){.center_x=(cx+.5)*CHUNK_SIZE,.center_z=(cz+.5)*CHUNK_SIZE,
                              .center_cx=cx,.center_cz=cz,.water_world=w};
        p->chunk.caves=qlcg_chunk_caves_build(w,&p->chunk,NULL);p->ready=true;
    }
    return &p->chunk;
}
float qlcg_cave_probe_air(CaveProbe *probe,CavePoint p,float *water) {
    const RegionData *c=probe_chunk(probe,p);
    float lx=(float)(p.x-c->center_x),lz=(float)(p.z-c->center_z),ground,surface;
    qlcg_cave_sample_ground(probe->world,p.x,p.z,&ground,&surface);
    float cavity=qlcg_cave_cavity_at(c,lx,p.y,lz,NULL);
    if(water)*water=p.y<ground && cavity>0?qlcg_cave_water_plane_in_air(c,lx,p.y,lz):surface;
    return fmaxf(p.y-ground,cavity);
}
void qlcg_cave_probe_close(CaveProbe *p) {
    qlcg_chunk_caves_free(p->chunk.caves);
    free(p->chunk.rocks);
    p->chunk=(RegionData){0};
    p->ready=p->ore_ready=false;
}

static bool stand(CaveProbe *probe,CavePoint *p) {
    const RegionData *c=probe_chunk(probe,*p);
    float ground,surface;
    qlcg_cave_sample_ground(probe->world,p->x,p->z,&ground,&surface);
    if(!isfinite(ground))return false;
    float lx=(float)(p->x-c->center_x),lz=(float)(p->z-c->center_z);
    float floor=qlcg_cave_floor_below(c,lx,lz,ground,p->y+.35f,1.65f);
    if(floor==ground)floor=qlcg_cave_open_floor(c,lx,lz,ground);
    if(!isfinite(floor) || fabsf(floor-p->y)>2.0f)return false;
    float eye=floor+1.6f,waist=floor+.8f;
    if(fmaxf(eye-ground,qlcg_cave_cavity_at(c,lx,eye,lz,NULL))<=0 ||
       fmaxf(waist-ground,qlcg_cave_cavity_at(c,lx,waist,lz,NULL))<=0)return false;
    float water=waist<ground?qlcg_cave_water_plane_in_air(c,lx,waist,lz):surface;
    if(water>floor+.22f)return false;
    p->y=floor;return true;
}
static bool ground_foot(CaveProbe *probe,CavePoint p,float *feet) {
    float ground,water;
    qlcg_cave_sample_ground(probe->world,p.x,p.z,&ground,&water);
    if(!isfinite(ground) || water>ground-.01f)return false;
    const RegionData *c=probe_chunk(probe,p);
    *feet=qlcg_cave_open_floor(c,p.x-c->center_x,p.z-c->center_z,ground);
    if(*feet<ground-.15f && qlcg_cave_water_plane_in_air(c,p.x-c->center_x,*feet+.8f,p.z-c->center_z)>*feet+.22f)
        return false;
    return true;
}
static bool ground_walk(const MacroWorld *w,CavePoint a,CavePoint b,float *first,bool tunnel) {
    if(!w->height)return false;
    float span=hypotf(b.x-a.x,b.z-a.z);
    int steps=(int)ceilf(span/(tunnel?2.0f:4.0f));
    float rise=tunnel?fmaxf(1,1.9f*span/(steps?steps:1)):3.0f;
    float prev=0;
    for(int i=0;i<=steps;i++) {
        CavePoint p=between(a,b,steps?(float)i/steps:0);
        float h,water;qlcg_cave_sample_ground(w,p.x,p.z,&h,&water);
        if(!isfinite(h) || water>h-.01f || (i && fabsf(h-prev)>rise))return false;
        if(!i && first)*first=h;
        prev=h;
    }
    return fabsf(prev-b.y)<=8;
}
static bool pose_raw(const QlcgCaveVisit *v,float t,CavePoint *feet,int *leg) {
    if(!v || !v->count || v->count>sizeof(v->points)/sizeof(*v->points) || !isfinite(t))return false;
    float remain=qlcg_clampf(t,0,1)*v->length;
    for(int i=1;i<v->count;i++) {
        CavePoint a=v->points[i-1],b=v->points[i];
        float d=distance(a,b);
        if(remain<=d && d>.001f){*feet=between(a,b,remain/d);*leg=i;return true;}
        remain-=d;
    }
    *feet=v->points[v->count-1];*leg=v->count-1;return true;
}
static bool surface_leg(const QlcgCaveVisit *path,int leg) {
    return (path->surface_start && leg==1) || (path->surface_end && leg==path->count-1);
}
bool qlcg_cave_visit_pose(const MacroWorld *w,const QlcgCaveVisit *v,float t,CavePoint *feet) {
    int leg;
    if(!w || !feet || !pose_raw(v,t,feet,&leg))return false;
    CaveProbe probe={.world=w};
    bool ok=surface_leg(v,leg)?ground_foot(&probe,*feet,&feet->y):stand(&probe,feet);
    qlcg_cave_probe_close(&probe);
    if(ok && !qlcg_world_flat(w))feet->x=(float)qlcg_cave_wrap_x(w,feet->x);
    return ok;
}
static bool rock_near(CaveProbe *probe,CavePoint p) {
    probe_chunk(probe,p);
    RegionData *c=&probe->chunk;
    if(!probe->ore_ready) {
        qlcg_cave_ore_route_props(c,probe->world);
        if(c->rock_count)qlcg_region_build_colliders(c,0,0);
        probe->ore_ready=true;
    }
    float x=(float)(p.x-c->center_x),z=(float)(p.z-c->center_z);
    for(int i=0;i<c->rock_count;i++) {
        const DecorationShape *s=&c->rocks[i].collider;
        if(s->kind==HARD_ROCK && fabsf(p.y-s->bottom)<4 &&
           fabsf(x-s->x)<s->rx+.25f && fabsf(z-s->z)<s->rz+.25f)return true;
    }
    return false;
}

static bool detour_clearance(CaveProbe *probe,CavePoint p) {
    static const float offsets[][2]={{-.24f,0},{.24f,0},{0,-.24f},{0,.24f}};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(*offsets);i++) {
        CavePoint side={p.x+offsets[i][0],p.y+.8f,p.z+offsets[i][1]};
        if(!(qlcg_cave_probe_air(probe,side,NULL)>0))return false;
        side.y+=.8f;
        if(!(qlcg_cave_probe_air(probe,side,NULL)>0))return false;
    }
    return true;
}
static bool route_leg(CaveProbe *probe,CavePoint a,CavePoint b,bool surface,bool offset,bool fine,float *blocked) {
    float span=distance(a,b);
    float spacing=surface || fine?.85f:3.f;
    int steps=(int)ceilf(span/spacing);
    for(int k=0;k<=steps;k++) {
        CavePoint p=between(a,b,steps?(float)k/steps:0);
        if(surface?!ground_foot(probe,p,&p.y):!stand(probe,&p))return false;
    }
    if(surface)return true;
    steps=(int)ceilf(span/.25f);
    for(int k=0;k<=steps;k++) {
        float t=steps?(float)k/steps:0;
        CavePoint p=between(a,b,t);
        bool near=rock_near(probe,p);
        if(!offset && !near)continue;
        if(!stand(probe,&p) || (offset && !detour_clearance(probe,p)))return false;
        if(!near)continue;
        const RegionData *c=&probe->chunk;
        if(qlcg_region_blocked(c,(float)(p.x-c->center_x),p.y+.08f,
                                (float)(p.z-c->center_z),1.5f,.24f)) {
            if(blocked)*blocked=t;
            return false;
        }
    }
    return true;
}

static bool detour(CaveProbe *probe,CavePoint from,CavePoint end,float hit,bool fine,CavePoint next[2]) {
    float span=hypotf(end.x-from.x,end.z-from.z);
    if(span<.5f)return false;
    float dx=(end.x-from.x)/span,dz=(end.z-from.z)/span;
    static const float margins[]={.6f,1.f,1.6f,2.4f,3.4f};
    static const float offsets[]={.45f,.75f,1.15f,1.65f,2.25f,3.05f};
    for(unsigned i=0;i<sizeof(margins)/sizeof(*margins);i++) {
        float enter=fmaxf(0,hit-margins[i]/span),exit=fminf(1,hit+margins[i]/span);
        if(exit>=1 || exit*span<.35f)continue;
        CavePoint a=between(from,end,enter),b=between(from,end,exit);
        for(unsigned j=0;j<sizeof(offsets)/sizeof(*offsets);j++)for(int side=-1;side<=1;side+=2) {
            float offset=side*offsets[j];
            CavePoint p={a.x-dz*offset,a.y,a.z+dx*offset};
            CavePoint q={b.x-dz*offset,b.y,b.z+dx*offset};
            if(!stand(probe,&p) || !stand(probe,&q) ||
               !route_leg(probe,from,p,false,true,fine,NULL) || !route_leg(probe,p,q,false,true,fine,NULL))continue;
            float tail_hit=NAN;
            if(!route_leg(probe,q,end,false,true,fine,&tail_hit) &&
               (!isfinite(tail_hit) || distance(q,end)*tail_hit<.40f))continue;
            next[0]=p;next[1]=q;
            return true;
        }
    }
    return false;
}

static bool validate_route(const MacroWorld *w,const QlcgCaveVisit *path,QlcgCaveVisit *adjusted) {
    CaveProbe probe={.world=w};
    bool ok=true;
    bool fine=path->kind==CAVE_KIND_CIV_TUNNEL || path->kind==CAVE_KIND_HAND_EDIT;
    if(adjusted) {
        *adjusted=*path;
        adjusted->count=1;adjusted->length=0;
    }
    for(int i=1;i<path->count && ok;i++) {
        CavePoint a=path->points[i-1],b=path->points[i];
        bool surface=surface_leg(path,i),offset=false;
        while(ok) {
            float hit=NAN;
            if(route_leg(&probe,a,b,surface,offset,fine,&hit)) {
                ok=!adjusted || append(adjusted,b);
                break;
            }
            CavePoint next[2];
            ok=adjusted && isfinite(hit) && detour(&probe,a,b,hit,fine,next) &&
                append(adjusted,next[0]) && append(adjusted,next[1]);
            if(ok) {a=next[1];offset=true;}
        }
    }
    qlcg_cave_probe_close(&probe);
    return ok;
}

static bool refine_route(const MacroWorld *w,QlcgCaveVisit *path) {
    QlcgCaveVisit adjusted;
    if(!validate_route(w,path,&adjusted))return false;
    *path=adjusted;
    return true;
}
bool qlcg_cave_visit_valid(const MacroWorld *w,const QlcgCaveVisit *visit) {
    return w && visit && visit->count>=2 && visit->count<=sizeof(visit->points)/sizeof(visit->points[0]) &&
        validate_route(w,visit,NULL);
}

static CavePoint portal(const QlcgCave *c,int i) {
    return (CavePoint){c->portal_x[i],c->portal_y[i],c->portal_z[i]};
}
static int portal_segment(const QlcgCave *c,int p);
static bool foot_segment(const QlcgCaveSegment *s);
static bool cave_leg(QlcgCaveVisit *path,const QlcgCave *c,CavePoint from,CavePoint to);
static int walking_portal_segment(const QlcgCave *c,int p) {
    for(int i=0;i<c->seg_count;i++)
        if((c->segs[i].portal_mask&(1u<<p)) && foot_segment(c->segs+i))return i;
    return -1;
}
static bool tunnel_entrance(const MacroWorld *w,const QlcgCave *c,int p,CavePoint *entry) {
    int index=walking_portal_segment(c,p);
    if(index<0)return false;
    const QlcgCaveSegment *s=c->segs+index;
    CavePoint a=endpoint(s,0),b=endpoint(s,1),mouth=portal(c,p);
    if(distance(b,mouth)<distance(a,mouth)){CavePoint temp=a;a=b;b=temp;}
    float span=hypotf(b.x-a.x,b.z-a.z);
    if(span<1)return false;
    for(float d=-fminf(c->portal_r[p],8);d<=fminf(span*.7f,12);d+=.5f) {
        CavePoint q=between(a,b,d/span);
        float ground,water;
        qlcg_cave_sample_ground(w,q.x,q.z,&ground,&water);
        if(!isfinite(ground) || water>ground-.01f || ground<q.y-.25f)continue;
        if(ground>q.y+1.5f)return false;
        q.y=ground;
        *entry=q;return true;
    }
    return false;
}
static bool exposed_walk(const MacroWorld *w,CavePoint entry,CavePoint center,float span) {
    CaveProbe probe={.world=w};
    int steps=(int)ceilf(span/.75f);
    float previous=entry.y;
    bool clear=true;
    for(int i=1;clear && i<=steps;i++) {
        CavePoint p=between(entry,center,(float)i/steps);
        const RegionData *c=probe_chunk(&probe,p);
        float ground;
        qlcg_cave_sample_ground(w,p.x,p.z,&ground,NULL);
        float x=(float)((double)p.x-c->center_x),z=(float)((double)p.z-c->center_z);
        float floor=ground,ceiling=INFINITY;
        qlcg_cave_column_at_ground(c,x,z,ground,previous,1.7f,&floor,&ceiling);
        clear=isfinite(floor) && fabsf(floor-previous)<=1.24f && ceiling-floor>=1.7f;
        previous=floor;
    }
    qlcg_cave_probe_close(&probe);
    return clear && fabsf(center.y-previous)<.35f;
}
static bool approach(const MacroWorld *w,CavePoint *center,CavePoint entry,bool paired) {
    float span=hypotf(center->x-entry.x,center->z-entry.z);
    return span<=48 && ground_walk(w,*center,entry,&center->y,true) &&
        (!paired || exposed_walk(w,entry,*center,span));
}
static bool tunnel_path(const MacroWorld *w,const QlcgCave *c,int entry,const QlcgCave *other,int exit,
                        int cx,int cz,QlcgTunnelShortcut *edge,QlcgCaveVisit *route) {
    CavePoint src={(cx+.5f)*32,0,(cz+.5f)*32};
    if(hypotf(src.x-c->portal_x[entry],src.z-c->portal_z[entry])>64)return false;
    bool paired=other!=c;
    CavePoint a,b;
    if(!tunnel_entrance(w,c,entry,&a) || !tunnel_entrance(w,other,exit,&b))return false;
    if(!approach(w,&src,a,paired))return false;
    int bx=(int)floorf(b.x/32),bz=(int)floorf(b.z/32),tx=0,tz=0;
    float best=INFINITY;
    CavePoint dst;
    for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++) {
        int x=bx+dx,z=bz+dz;
        CavePoint center={(x+.5f)*32,0,(z+.5f)*32};
        float d=hypotf(center.x-b.x,center.z-b.z);
        if(d>=best || !qlcg_claims_canonical(w,&x,z) || (x==cx && z==cz) ||
           !approach(w,&center,b,paired))continue;
        best=d;dst=center;tx=x;tz=z;
    }
    if(!isfinite(best))return false;
    uint32_t id=paired?c->joint_id:c->id;
    uint8_t kind=paired?CAVE_KIND_UNDERGROUND_TUNNEL:c->kind;
    *route=(QlcgCaveVisit){.id=id,.kind=kind};
    append(route,src);append(route,a);
    route->surface_start=route->count==2;
    if(paired){
        CavePoint joint=endpoint(c->segs+c->seg_count-1,1);
        if(!cave_leg(route,c,a,joint) || !cave_leg(route,other,joint,b))return false;
    } else {
        int main_count=c->main_count?c->main_count:c->seg_count;
        for(int i=0;i<main_count-1;i++)append(route,endpoint(&c->segs[entry?main_count-1-i:i],!entry));
    }
    append(route,b);
    int before_exit=route->count;
    append(route,dst);
    route->surface_end=route->count>before_exit;
    *edge=(QlcgTunnelShortcut){.id=id,.kind=kind,.portal=(uint8_t)entry,.cx=tx,.cz=tz,.length=route->length};
    return true;
}
typedef struct {
    const MacroWorld *w;
    int cx,cz,count,cap;
    QlcgTunnelShortcut *out;
    const QlcgTunnelShortcut *wanted;
    QlcgCaveVisit route;
} Tunnels;
static void exit_route(Tunnels *s,const QlcgCave *c,int p,const QlcgCave *other,int exit) {
    if(s->count>=s->cap || (s->wanted && p!=s->wanted->portal))return;
    QlcgTunnelShortcut edge;QlcgCaveVisit route;
    if(!tunnel_path(s->w,c,p,other,exit,s->cx,s->cz,&edge,&route))return;
    if(s->wanted && (s->wanted->cx!=edge.cx || s->wanted->cz!=edge.cz))return;
    if(!refine_route(s->w,&route))return;
    edge.length=route.length;
    s->out[s->count++]=edge;
    if(s->wanted)s->route=route;
}
typedef struct {Tunnels *routes;const QlcgCave *from;} JoinedExit;
static void paired_exit(const QlcgCave *other,void *context) {
    JoinedExit *pair=context;const QlcgCave *c=pair->from;
    if(other->joint_id!=c->joint_id || other->id==c->id || !other->portal_count)return;
    for(int p=0;p<c->portal_count;p++)for(int q=0;q<other->portal_count;q++)
        exit_route(pair->routes,c,p,other,q);
}
static void tunnel(const QlcgCave *c,void *context) {
    Tunnels *s=context;
    if(c->joint_id && c->portal_count && s->count<s->cap &&
       (!s->wanted || (s->wanted->id==c->joint_id && s->wanted->kind==CAVE_KIND_UNDERGROUND_TUNNEL))) {
        CavePoint joint=endpoint(c->segs+c->seg_count-1,1);
        JoinedExit pair={s,c};
        qlcg_cave_visit(s->w,joint.x-1,joint.z-1,joint.x+1,joint.z+1,false,paired_exit,&pair);
    }
    if(c->portal_count!=2 || (c->kind!=CAVE_KIND_CIV_TUNNEL && c->kind!=CAVE_KIND_NATURAL_TUNNEL))return;
    if(s->wanted && (c->id!=s->wanted->id || c->kind!=s->wanted->kind))return;
    for(int p=0;p<2;p++)exit_route(s,c,p,c,!p);
}
static void near_tunnels(Tunnels *s) {
    float x=(s->cx+.5f)*32,z=(s->cz+.5f)*32;
    qlcg_cave_visit(s->w,x-48,z-48,x+48,z+48,true,tunnel,s);
}
int qlcg_cave_tunnel_shortcuts(const MacroWorld *w,int cx,int cz,QlcgTunnelShortcut *out,int cap) {
    if(!w || !out || cap<=0 || (!w->cave_geology && !qlcg_cave_route_count(w)))return 0;
    Tunnels s={.w=w,.cx=cx,.cz=cz,.cap=cap,.out=out};
    near_tunnels(&s);return s.count;
}
bool qlcg_cave_tunnel_path(const MacroWorld *w,int cx,int cz,const QlcgTunnelShortcut *edge,QlcgCaveVisit *path) {
    if(!w || !edge || !path)return false;
    if(edge->road) {
        unsigned id=edge->id^0x80000000u;
        if(edge->kind!=CAVE_KIND_CIV_TUNNEL || edge->portal>1 || id>=qlcg_cave_route_count(w)) return false;
        const CaveRoute *r=w->cave_works->routes+id;
        *path=(QlcgCaveVisit){.id=edge->id,.kind=edge->kind};
        for(int i=0;i<r->count;i++) if(!append(path,r->points[edge->portal?r->count-1-i:i])) return false;
        return refine_route(w,path);
    }
    QlcgTunnelShortcut matched;
    Tunnels s={.w=w,.cx=cx,.cz=cz,.cap=1,.out=&matched,.wanted=edge};
    near_tunnels(&s);
    if(!s.count)return false;
    *path=s.route;
    return true;
}
bool qlcg_cave_tunnel_pose(const MacroWorld *w,int cx,int cz,const QlcgTunnelShortcut *edge,float t,CavePoint *feet) {
    QlcgCaveVisit path;
    return qlcg_cave_tunnel_path(w,cx,cz,edge,&path) && qlcg_cave_visit_pose(w,&path,t,feet);
}

static QlcgCave hand_portal(const MacroWorld *w,const struct HandMouth *m,double near_x) {
    WaterPoint p=m->p;
    double x=qlcg_world_wrap_near_d(w,p.x,near_x);
    uint32_t id=qlcg_cave_hand_key(w,p.x,p.y,p.z).id;
    return (QlcgCave){.kind=CAVE_KIND_HAND_EDIT,.id=id,.portal_count=1,
        .portal_x={(float)x},.portal_z={(float)p.z},.portal_y={(float)p.y},.portal_r={1.5f}};
}
void qlcg_cave_hand_portals(const MacroWorld *w,double x0,double z0,double x1,double z1,
                            QlcgCaveVisitor visit,void *context) {
    const CaveWaterWorld *state=w->cave_water;
    if(!state || state->dirty)return;
    for(int i=0;i<state->graph.mouth_count;i++) {
        QlcgCave c=hand_portal(w,state->graph.mouths+i,(x0+x1)*.5);
        if(c.portal_x[0]>=x0 && c.portal_x[0]<=x1 && c.portal_z[0]>=z0 && c.portal_z[0]<=z1)visit(&c,context);
    }
}
static int component_at(const MacroWorld *w,CavePoint foot) {
    const CaveWaterWorld *s=w->cave_water;
    if(!s || s->dirty || !s->graph.count)return -1;
    WaterPoint p={qlcg_water_wrap_node(w,(int)lroundf(foot.x)),(int)lroundf(foot.y+1),(int)lroundf(foot.z)};
    int at=qlcg_water_cell(&s->graph,p);
    return at<0?-1:s->graph.basins[s->graph.cells[at].basin].component;
}
static CavePoint ore_foot(const QlcgCave *c,const QlcgCaveOreInfo *o) {
    const QlcgCaveSegment *s=c->segs+o->segment%QLCG_CAVE_MAX_SEGS;
    if(o->segment<QLCG_ORE_BODY_KEYS) {
        CavePoint body={o->model_x,o->model_y,o->model_z};
        CavePoint axis=nearest(endpoint(s,0),endpoint(s,1),body);
        float dx=axis.x-body.x,dz=axis.z-body.z,clearance=.5f*o->diameter+.55f;
        if(hypotf(dx,dz)<clearance) {dx=o->wx-body.x;dz=o->wz-body.z;}
        float d=hypotf(dx,dz);
        if(d<.05f) {dx=s->bx-s->ax;dz=s->bz-s->az;d=hypotf(dx,dz);}
        float scale=clearance/fmaxf(.05f,d);
        return (CavePoint){body.x+dx*scale,axis.y,body.z+dz*scale};
    }
    CavePoint center=nearest(endpoint(s,0),endpoint(s,1),(CavePoint){o->wx,o->wy,o->wz});
    CavePoint rock={o->wx,center.y,o->wz};
    float gap=distance(center,rock);
    return between(center,rock,qlcg_clampf(1-1.2f/fmaxf(.01f,gap),0,1));
}
typedef struct { QlcgCave c; CavePoint joint; int parent; } Link;
typedef struct { Link *v; int count,cap,at; bool failed; } Links;

static bool intersection(const QlcgCave *a,const QlcgCave *b,CavePoint *joint) {
    if(a->max_y<b->min_y || b->max_y<a->min_y)return false;
    for(int i=0;i<a->seg_count;i++)for(int j=0;j<b->seg_count;j++) {
        const QlcgCaveSegment *u=a->segs+i,*v=b->segs+j;
        CavePoint A=endpoint(u,0),B=endpoint(u,1),C=endpoint(v,0),D=endpoint(v,1);
        A.y+=u->fissure_axis?0:u->ry;B.y+=u->fissure_axis?0:u->ry;
        C.y+=v->fissure_axis?0:v->ry;D.y+=v->fissure_axis?0:v->ry;
        float span=distance(A,B),spacing=fmaxf(1,fminf(u->rx,v->rx));
        int steps=(int)ceilf(span/spacing);
        for(int k=0;k<=steps;k++) {
            CavePoint x=between(A,B,steps?(float)k/steps:0),y=nearest(C,D,x);
            if(distance(x,y)>u->rx+v->rx+1)continue;
            CavePoint p=between(x,y,u->rx/(u->rx+v->rx));
            if(qlcg_cave_shape_at(a,p.x,p.y,p.z)>.15f && qlcg_cave_shape_at(b,p.x,p.y,p.z)>.15f) {
                p.y-=fminf(u->ry,v->ry);*joint=p;return true;
            }
        }
    }
    return false;
}
static void adjoining(const QlcgCave *c,void *context) {
    Links *g=context;
    if(g->failed || !c->seg_count)return;
    for(int i=0;i<g->count;i++)if(g->v[i].c.id==c->id && g->v[i].c.kind==c->kind &&
       fabsf(g->v[i].c.segs[0].ax-c->segs[0].ax)<1 && fabsf(g->v[i].c.segs[0].az-c->segs[0].az)<1)return;
    CavePoint joint;
    if(!intersection(&g->v[g->at].c,c,&joint))return;
    if(!qlcg_cave_reserve((void**)&g->v,&g->cap,g->count+1,sizeof(*g->v))){g->failed=true;return;}
    g->v[g->count++]=(Link){.c=*c,.joint=joint,.parent=g->at};
}
static void neighbors(const MacroWorld *w,Links *g) {
    const QlcgCave *c=&g->v[g->at].c;
    qlcg_cave_visit(w,c->min_x,c->min_z,c->max_x,c->max_z,true,adjoining,g);
}
static int portal_segment(const QlcgCave *c,int p) {
    for(int i=0;i<c->seg_count;i++)if(c->segs[i].portal_mask&(1u<<p))return i;
    return -1;
}
static bool portal_open(const MacroWorld *w,const QlcgCave *c,int p,int component) {
    if(component<0)return true;
    int seg=portal_segment(c,p);
    if(seg<0)return false;
    const QlcgCaveSegment *s=c->segs+seg;
    CavePoint a=endpoint(s,0),b=endpoint(s,1),mouth=portal(c,p);
    if(distance(a,mouth)>distance(b,mouth)){CavePoint tmp=a;a=b;b=tmp;}
    int steps=(int)ceilf(distance(a,b));
    for(int i=0;i<=steps;i++) {
        int found=component_at(w,between(a,b,steps?(float)i/steps:0));
        if(found>=0)return found==component;
    }
    return false;
}
static int connections(const MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int cap,bool known) {
    if(!out || cap<=0 || !c->seg_count)return 0;
    QlcgCaveOreInfo ore;
    CavePoint start=between(endpoint(c->segs,0),endpoint(c->segs,1),.5f);
    if(qlcg_cave_mine_summary(w,c,&ore))start=ore_foot(c,&ore);
    int comp=component_at(w,start),count=0;
    Links g={0};
    if(!qlcg_cave_reserve((void**)&g.v,&g.cap,1,sizeof(*g.v)))return 0;
    g.v[g.count++]=(Link){.c=*c,.parent=-1};
    for(g.at=0;g.at<g.count && !g.failed && !count;g.at++) {
        const QlcgCave *here=&g.v[g.at].c;
        CaveDiscovery site=qlcg_cave_site_key(w,here);
        for(int p=0;p<here->portal_count && count<cap;p++) {
            CavePoint mouth=portal(here,p);
            /* 仅可绘制入口可结束搜索 */
            if(known && !qlcg_cave_entrance_known(w,site,p,mouth))continue;
            if(portal_open(w,here,p,comp))out[count++]=(CaveEntrance){site,mouth,(uint8_t)p};
        }
        if(!count)neighbors(w,&g);
    }
    free(g.v);
    const WaterGraph *graph=w->cave_water?&w->cave_water->graph:NULL;
    for(int i=0;comp>=0 && i<graph->mouth_count && count<cap;i++)if(graph->mouths[i].component==comp) {
        QlcgCave hand=hand_portal(w,graph->mouths+i,c->segs[0].ax);
        CaveDiscovery site=qlcg_cave_site_key(w,&hand);
        CavePoint mouth=portal(&hand,0);
        if(!known || qlcg_cave_entrance_known(w,site,0,mouth))out[count++]=(CaveEntrance){site,mouth,0};
    }
    return count;
}
int qlcg_cave_connections(const MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int cap) {
    return connections(w,c,out,cap,false);
}
int qlcg_cave_known_connections(const MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int cap) {
    if(!(qlcg_cave_known(w,c)&CAVE_DISC_ORE_NODE))return 0;
    return connections(w,c,out,cap,true);
}

static bool foot_segment(const QlcgCaveSegment *s) {
    return !s->fissure_axis && s->feature!=CAVE_SEG_WINDOW && s->feature!=CAVE_SEG_CHANNEL &&
           s->feature!=CAVE_SEG_SHAFT && !s->water_kind;
}
static int near_segment(const QlcgCave *c,CavePoint p,CavePoint *point) {
    int best=-1;float score=INFINITY;
    for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        if(!foot_segment(s))continue;
        CavePoint q=nearest(endpoint(s,0),endpoint(s,1),p);float d=distance(p,q);
        if(d<score){best=i;score=d;*point=q;}
    }
    return best;
}
static bool cave_leg(QlcgCaveVisit *path,const QlcgCave *c,CavePoint from,CavePoint to) {
    CavePoint a,b;int start=near_segment(c,from,&a),end=near_segment(c,to,&b);
    if(start<0 || end<0 || !append(path,a))return false;
    int parent[QLCG_CAVE_MAX_SEGS],queue[QLCG_CAVE_MAX_SEGS],tail=1;
    CavePoint joint[QLCG_CAVE_MAX_SEGS];
    for(int i=0;i<c->seg_count;i++)parent[i]=-1;
    parent[start]=start;queue[0]=start;
    for(int head=0;head<tail && parent[end]<0;head++) {
        int src=queue[head];
        for(int i=0;i<c->seg_count;i++) {
            if(parent[i]>=0 || !foot_segment(c->segs+i))continue;
            for(int j=0;j<2 && parent[i]<0;j++)for(int k=0;k<2;k++) {
                CavePoint u=endpoint(c->segs+src,j),v=endpoint(c->segs+i,k);
                if(distance(u,v)<.9f){joint[i]=between(u,v,.5f);queue[tail++]=i;parent[i]=src;break;}
            }
        }
    }
    if(parent[end]<0)return false;
    int n=0;for(int i=end;i!=start;i=parent[i])queue[n++]=i;
    for(int j=n-1;j>=0;j--)if(!append(path,joint[queue[j]]))return false;
    return append(path,b);
}
typedef struct {
    const MacroWorld *w;
    CavePoint origin;
    float radius,best;
    bool mine,known,coal;
    uint32_t secondary_cave;
    QlcgCaveVisit *out;
} Search;
typedef struct {
    QlcgCaveOreInfo ore;
    CavePoint point;
    float bias;
} VisitTarget;

static int visit_targets(const Search *s,const QlcgCave *c,VisitTarget *targets) {
    int count=0;
    for(int i=0;i<(s->mine?QLCG_ORE_KEYS:1);i++) {
        VisitTarget target={0};
        if(s->mine) {
            int segment=i%QLCG_CAVE_MAX_SEGS;
            if(segment>=c->seg_count || c->segs[segment].fissure_axis ||
               !qlcg_cave_ore_node(s->w,c,i,&target.ore))continue;
            if(s->secondary_cave && target.ore.kind==CAVE_ORE_COAL)continue;
            target.point=ore_foot(c,&target.ore);
            if(s->coal && target.ore.kind!=CAVE_ORE_COAL)target.bias=2*s->radius;
        } else {
            target.point=between(endpoint(c->segs,0),endpoint(c->segs,1),.86f);
            if(!c->shelter)target.bias=2*s->radius;
        }
        if(target.bias<s->best && hypotf(target.point.x-s->origin.x,target.point.z-s->origin.z)<=s->radius)
            targets[count++]=target;
    }
    return count;
}

static bool visit_target(Search *s,const Links *g,CavePoint from,const VisitTarget *target,float approach) {
    const QlcgCave *c=&g->v[0].c;
    const QlcgCaveOreInfo *ore=&target->ore;
    QlcgCaveVisit path={.id=c->id,.kind=c->kind,.ore_kind=(uint8_t)ore->kind,.ore_mask=ore->mask,
                        .ore_segment=ore->segment,.ore_point={ore->anchor_x,ore->anchor_y,ore->anchor_z}};
    for(int i=g->at;i>=0;i=g->v[i].parent) {
        CavePoint to=i?g->v[i].joint:target->point;
        if(!cave_leg(&path,&g->v[i].c,from,to))return false;
        from=to;
    }
    if(s->mine && !append(&path,target->point))return false;
    float score=target->bias+approach+path.length;
    if(path.count<2 || score>=s->best || !refine_route(s->w,&path))return false;
    score=target->bias+approach+path.length;
    if(score>=s->best)return false;
    if(s->mine) {
        CavePoint hand;
        if(!qlcg_cave_visit_pose(s->w,&path,1.f,&hand))return false;
        hand.y+=.9f;
        if(qlcg_cave_ore_reachable_element(s->w,path.id,ore->segment,ore->kind,path.ore_point,hand,4.f)<0)return false;
    }
    *s->out=path;s->best=score;
    return true;
}

static bool visit_cluster(Search *s,const Links *g,CavePoint entry,const VisitTarget *target,float approach) {
    if(visit_target(s,g,entry,target,approach))return true;
    if(!s->mine)return false;
    const QlcgCave *c=&g->v[0].c;
    const QlcgCaveSegment *seg=c->segs+target->ore.segment%QLCG_CAVE_MAX_SEGS;
    float cx=target->ore.segment<QLCG_ORE_BODY_KEYS?target->ore.model_x:target->ore.wx;
    float cz=target->ore.segment<QLCG_ORE_BODY_KEYS?target->ore.model_z:target->ore.wz;
    float fy=nearest(endpoint(seg,0),endpoint(seg,1),(CavePoint){cx,target->ore.wy,cz}).y;
    float radius=target->ore.segment<QLCG_ORE_BODY_KEYS?.5f*target->ore.diameter+.6f:1.25f;
    for(unsigned k=0;k<8;k++) {
        float angle=(float)k*(QLCG_TAU/8);
        VisitTarget alt=*target;
        alt.point=(CavePoint){cx+cosf(angle)*radius,fy,cz+sinf(angle)*radius};
        if(hypotf(alt.point.x-s->origin.x,alt.point.z-s->origin.z)<=s->radius &&
           visit_target(s,g,entry,&alt,approach))return true;
    }
    for(unsigned j=target->ore.element+1;j<target->ore.count;j++) {
        VisitTarget alternate=*target;
        if(!qlcg_cave_ore_element(s->w,c,target->ore.segment,j,&alternate.ore))continue;
        alternate.point=ore_foot(c,&alternate.ore);
        if(hypotf(alternate.point.x-s->origin.x,alternate.point.z-s->origin.z)<=s->radius &&
           visit_target(s,g,entry,&alternate,approach))return true;
    }
    return false;
}

static void choose_site(const QlcgCave *c,void *context) {
    Search *s=context;
    if(!c->seg_count || (!s->mine && c->kind!=CAVE_KIND_CLIFF_CAVE) ||
       (s->secondary_cave && c->id!=s->secondary_cave))return;
    bool restricted=s->known && s->w->opt.play_mode==PLAY_MODE_SURVIVAL;
    if(s->mine && restricted && !(qlcg_cave_known(s->w,c)&CAVE_DISC_ORE_NODE))return;
    if(!s->mine && !c->portal_count)return;
    VisitTarget targets[QLCG_ORE_KEYS];
    int count=visit_targets(s,c,targets);
    if(!count)return;
    bool preferred=false;
    for(int i=0;i<count;i++)if(targets[i].ore.kind==CAVE_ORE_COAL)preferred=s->coal;
    Links g={0};
    if(!qlcg_cave_reserve((void**)&g.v,&g.cap,1,sizeof(*g.v)))return;
    g.v[g.count++]=(Link){.c=*c,.parent=-1};
    bool found=false;
    for(g.at=0;g.at<g.count && !g.failed && !found;g.at++) {
        const QlcgCave *here=&g.v[g.at].c;
        for(int p=0;p<here->portal_count;p++) {
            int si=walking_portal_segment(here,p);
            if(si<0 || (restricted && !(qlcg_cave_known(s->w,here)&(1u<<p))))continue;
            CavePoint entry=portal(here,p);
            const QlcgCaveSegment *seg=here->segs+si;
            CavePoint a=endpoint(seg,0),b=endpoint(seg,1);
            entry=distance(a,entry)<distance(b,entry)?a:b;
            float approach=hypotf(s->origin.x-entry.x,s->origin.z-entry.z);
            if(approach>s->radius || approach>=s->best ||
               !ground_walk(s->w,s->origin,entry,NULL,false))continue;
            for(int i=0;i<count;i++) {
                const VisitTarget *target=&targets[i];
                if(approach+target->bias>=s->best)continue;
                if(visit_cluster(s,&g,entry,target,approach) &&
                   (!preferred || target->ore.kind==CAVE_ORE_COAL))found=true;
            }
        }
        if(!found && s->mine)neighbors(s->w,&g);
    }
    free(g.v);
}
static bool search_visits(Search *s) {
    float x=s->origin.x,z=s->origin.z,r=s->radius;
    if(!s->w || !s->out || !isfinite(r) || r<=0 || !s->w->cave_geology)return false;
    s->best=INFINITY;
    qlcg_cave_visit(s->w,x-r,z-r,x+r,z+r,false,choose_site,s);
    return isfinite(s->best);
}

bool qlcg_cave_find_visit(const MacroWorld *w,float wx,float wz,float radius,bool mine,
                          bool known,bool coal,QlcgCaveVisit *out) {
    Search s={.w=w,.origin={wx,0,wz},.radius=radius,.mine=mine,.known=known,.coal=coal,.out=out};
    return search_visits(&s);
}

bool qlcg_cave_find_secondary_visit(const MacroWorld *w,float wx,float wz,float radius,uint32_t cave_id,
                                    QlcgCaveVisit *out) {
    if(!cave_id)return false;
    Search s={.w=w,.origin={wx,0,wz},.radius=radius,.mine=true,.secondary_cave=cave_id,.out=out};
    return search_visits(&s);
}
