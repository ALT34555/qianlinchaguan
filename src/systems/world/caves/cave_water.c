#include "cave_water_internal.h"
#include "world_caves_internal.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

void qlcg_cave_water_changed(MacroWorld *w) {
    if(!w || (!w->opt.cave_generation && !w->cave_water &&
              (!w->cave_works || !w->cave_works->tile_count)))return;
    if(!w->cave_water)w->cave_water=calloc(1,sizeof(*w->cave_water));
    if(w->cave_water)w->cave_water->dirty=true;
}
void qlcg_cave_water_free(MacroWorld *w) {
    CaveWaterWorld *s=w?w->cave_water:NULL;
    if(s){qlcg_water_graph_free(&s->graph);free(s->inputs);free(s->saved);free(s->reaches);free(s);w->cave_water=NULL;}
}
uint32_t qlcg_cave_water_revision(const MacroWorld *w){return w && w->cave_water?w->cave_water->revision:0;}
uint32_t qlcg_cave_water_topology(const MacroWorld *w){return w && w->cave_water?w->cave_water->topology:0;}
static unsigned appearance(const CaveWaterWorld *s) {
    uint32_t h=QLCG_FNV1A_OFFSET;
    for(int i=0;i<s->graph.basin_count;i++)
        h=qlcg_fnv1a_u32(h,(uint32_t)(int)floorf(s->graph.basins[i].level*20));
    for(int i=0;i<s->reach_count;i++){
        const WaterReach *r=s->reaches+i;
        h=qlcg_fnv1a_u32(h,(uint32_t)(int)floorf(32*r->stored/r->capacity));
        h=qlcg_fnv1a_u32(h,(uint32_t)(int)floorf(32*r->taken/fmaxf(.001f,r->supply)));
    }
    for(int i=0;i<s->graph.river_count;i++){
        const WaterRiver *r=s->graph.rivers+i;
        h=qlcg_fnv1a_u32(h,(uint32_t)(int)floorf(32*(r->intake+r->outlet)/r->supply));
    }
    return h;
}
static void tick_plane(MacroWorld *w,double ms) {
    if(!w)return;
    bool simulate=w->opt.cave_generation!=QLCG_CAVES_NONE;
    if(!w->cave_water && w->cave_works && (w->cave_works->tile_count || (simulate && w->cave_works->route_count)))
        qlcg_cave_water_changed(w);
    CaveWaterWorld *s=w->cave_water;
    if(!s)return;
    uint32_t surface=qlcg_world_terrain_revision(w);
    if(s->surface!=surface || s->delta!=w->delta_version)s->dirty=true;
    if(s->dirty){
        if(!qlcg_water_graph_rebuild(w,s))return;
        s->settled=false;s->dirty=false;s->revision++;s->topology++;s->surface=surface;s->delta=w->delta_version;
    }
    if(!simulate)return;
    if(!s->clock_set || ms<s->clock){s->clock=ms;s->clock_set=true;}
    double dt=(ms-s->clock)*.001;
    if(dt<.20)return;
    if(s->settled){s->clock=ms;return;}
    for(int i=0;i<s->graph.basin_count;i++)s->graph.basins[i].previous=s->graph.basins[i].volume;
    for(int i=0;i<s->reach_count;i++)s->reaches[i].previous=s->reaches[i].stored;
    unsigned before=appearance(s);
    if(s->reach_count || s->graph.port_count || s->graph.sill_count || s->graph.basin_count)qlcg_water_solve(s,w,dt);
    if(appearance(s)!=before)s->revision++;
    else{
        s->settled=true;
        for(int i=0;i<s->graph.basin_count;i++)if(fabs(s->graph.basins[i].volume-s->graph.basins[i].previous)>1e-10)s->settled=false;
        for(int i=0;i<s->reach_count;i++)if(s->reaches[i].stored!=s->reaches[i].previous)s->settled=false;
    }
    s->clock=ms;
}
void qlcg_cave_water_tick(MacroWorld *w,double ms) {
    if(!isfinite(ms) || !w)return;
    tick_plane(w,ms);
    if(w->planes)for(size_t i=0;i<w->planes->count;i++)if(w->planes->items[i]!=w)tick_plane(w->planes->items[i],ms);
}
static float river_projection(const QlcgCaveSegment *s,float x,float z) {
    float dx=s->bx-s->ax,dz=s->bz-s->az;
    return qlcg_clampf(((x-s->ax)*dx+(z-s->az)*dz)/fmaxf(.001f,dx*dx+dz*dz),0,1);
}
float qlcg_cave_river_surface(const QlcgCaveSegment *s,float x,float z,float *level,float *floor) {
    float t=river_projection(s,x,z);
    *level=s->water_kind==CAVE_WATER_LEVEL?s->water_a:qlcg_lerpf(s->water_a,s->water_b,t);
    *floor=qlcg_lerpf(s->ay,s->by,t);
    return s->water_half_width-hypotf(x-qlcg_lerpf(s->ax,s->bx,t),z-qlcg_lerpf(s->az,s->bz,t));
}
void qlcg_cave_river_edge(const QlcgCaveSegment *s,float t,float *x,float *z,float *nx,float *nz) {
    *x=qlcg_lerpf(s->ax,s->bx,t);
    *z=qlcg_lerpf(s->az,s->bz,t);
    float dx=s->bx-s->ax,dz=s->bz-s->az,len=fmaxf(.01f,hypotf(dx,dz));
    *nx=dz/len;*nz=-dx/len;
}
int qlcg_cave_river_section(const QlcgCave *c,float x,float y,float z,float *level) {
    if((c->landform!=CAVE_FORM_RIVER && !c->spring_outlet) || x<c->min_x || x>c->max_x || z<c->min_z || z>c->max_z ||
       y<c->min_y || y>c->max_y)return -1;
    float best=INFINITY;
    int section=-1;
    for(int i=0;i<qlcg_cave_water_segments(c);i++){
        const QlcgCaveSegment *s=c->segs+i;
        if(!s->water_kind || s->water_kind==CAVE_WATER_FALL)continue;
        float water,floor;
        float d=qlcg_cave_river_surface(s,x,z,&water,&floor);
        if(d<0 || y<floor-.08f || y>floor+2*s->ry+.08f)continue;
        float distance=s->water_half_width-d+.25f*fabsf(y-water);
        if(distance<best){best=distance;section=i;*level=water;}
    }
    return section;
}
int qlcg_water_river_index(const WaterGraph *g,uint32_t id) {
    for(int i=0;i<g->river_count;i++)if(g->rivers[i].id==id)return i;
    return -1;
}
static float water_baseline(const RegionData *c,float x,float y,float z,const WaterGraph *active) {
    if(!c || !c->caves)return -1e9f;
    float level=-1e9f;
    for(int i=0;i<c->caves->count;i++){
        const QlcgCave *v=c->caves->caves+i;
        if(v->landform==CAVE_FORM_RIVER || v->spring_outlet){
            float river;
            if((!active || qlcg_water_river_index(active,v->id)<0) &&
               qlcg_cave_river_section(v,x,y,z,&river)>=0 && qlcg_cave_shape_at(v,x,y,z)>0)
                level=fmaxf(level,river);
            continue;
        }
        if(v->kind<CAVE_KIND_SEA || v->water_level<=level)continue;
        if(qlcg_cave_shape_at(v,x,y,z)>0)level=v->water_level;
    }
    return level;
}
float qlcg_cave_water_baseline(const RegionData *c,float x,float y,float z) {
    return water_baseline(c,x,y,z,NULL);
}
static const MacroWorld *owner_at(const RegionData *c,double *x,double *z) {
    const MacroWorld *w=c->water_world;
    if(w && qlcg_world_flat(w))return qlcg_infinite_resolve(w,*x,*z,x,z);
    if(w)*x=qlcg_cave_wrap_x(w,*x);
    return w;
}
uint32_t qlcg_cave_water_chunk_revision(const RegionData *c) {
    double x=c->center_x,z=c->center_z;
    return qlcg_cave_water_revision(owner_at(c,&x,&z));
}
static const WaterRiver *edited_river(const RegionData *c,const QlcgCave *v) {
    double x=c->center_x,z=c->center_z;
    const MacroWorld *w=owner_at(c,&x,&z);
    if(!w || !w->cave_water)return NULL;
    const WaterGraph *g=&w->cave_water->graph;
    int r=qlcg_water_river_index(g,v->id);
    return r<0?NULL:g->rivers+r;
}
bool qlcg_cave_river_edited(const RegionData *c,const QlcgCave *v) {
    return edited_river(c,v)!=NULL;
}
float qlcg_cave_river_feed(const RegionData *c,const QlcgCave *v) {
    const WaterRiver *r=edited_river(c,v);
    return r?fmaxf(r->intake,r->outlet):v->river_flow;
}
float qlcg_cave_river_speed(const QlcgCaveSegment *s,float feed) {
    return qlcg_clampf(feed/fmaxf(.15f,s->water_half_width*.9f),0,3);
}
float qlcg_cave_river_wake(const RegionData *c,float x,float y,float z,float *fx,float *fz) {
    if(!c->caves || !c->caves->has_river)return 0;
    float wake=0;
    for(int i=0;i<c->caves->count;i++){
        const QlcgCave *v=c->caves->caves+i;
        if(v->landform!=CAVE_FORM_RIVER)continue;
        for(int j=0;j<2;j++){
            const QlcgCaveRiverPort *port=j?&v->river_outlet:&v->river_intake;
            float dx=x-v->portal_x[j],dz=z-v->portal_z[j];
            float distance=hypotf(dx,dz),radius=fmaxf(2,v->portal_r[j]);
            if(distance>=radius || fabsf(y-port->level)>1.35f)continue;
            const WaterRiver *r=edited_river(c,v);
            float feed=r?(j?r->outlet:r->intake):v->river_flow;
            float weight=(1-qlcg_smoothf(0,radius,distance))*qlcg_clampf(feed,0,1);
            float speed=(j?1:-1)*1.35f*weight/fmaxf(.45f,distance);
            *fx+=dx*speed;*fz+=dz*speed;
            wake=fmaxf(wake,weight);
        }
    }
    return wake;
}
static int nearby_cell(const RegionData *c,const WaterGraph *g,WaterPoint q,float x,float y,float z,
                        float dx,float dz) {
    int i=qlcg_water_cell(g,q);
    if(i<0)return -1;
    float mx=x+dx*.5f,mz=z+dz*.5f,my=(y+q.y)*.5f;
    if(qlcg_cave_cavity_at(c,mx,my,mz,NULL)<=0)return -1;
    return i;
}
static float water_plane(const RegionData *c,float x,float y,float z,bool known_air) {
    if(!c || !c->caves || y<c->caves->min_y || y>c->caves->max_y)return -1e9f;
    double wx=c->center_x+(double)x,wz=c->center_z+(double)z;
    const MacroWorld *w=owner_at(c,&wx,&wz);
    if(!w || !w->opt.cave_generation)return -1e9f;
    if(!known_air && qlcg_cave_cavity_at(c,x,y,z,NULL)<=0)return -1e9f;
    const CaveWaterWorld *s=w->cave_water;
    if(s && s->graph.count){
        int ix=(int)lround(wx),iz=(int)lround(wz);
        WaterPoint q={qlcg_water_wrap_node(w,ix),(int)lroundf(y),iz};
        float dx=(float)(ix-wx),dz=(float)(iz-wz);
        int i=nearby_cell(c,&s->graph,q,x,y,z,dx,dz);
        if(i<0){
            q.y+=(q.y>y?-1:1);
            i=nearby_cell(c,&s->graph,q,x,y,z,dx,dz);
        }
        if(i>=0){const WaterBasin *b=s->graph.basins+s->graph.cells[i].basin;return b->volume>.0001?b->level:-1e9f;}
    }
    return water_baseline(c,x,y,z,s && s->graph.river_count?&s->graph:NULL);
}
float qlcg_cave_water_plane(const RegionData *c,float x,float y,float z) {
    return water_plane(c,x,y,z,false);
}
float qlcg_cave_water_plane_in_air(const RegionData *c,float x,float y,float z) {
    return water_plane(c,x,y,z,true);
}
float qlcg_cave_river_fall_feed(const RegionData *c,const QlcgCave *v,int segment) {
    float feed=qlcg_cave_river_feed(c,v);
    if(feed<.005f || !qlcg_cave_river_edited(c,v) || segment==0)return feed;
    const QlcgCaveSegment *s=v->segs+segment,*up=s-1;
    float x=qlcg_lerpf(up->bx,up->ax,.12f),z=qlcg_lerpf(up->bz,up->az,.12f);
    float y=fmaxf(up->by+.10f,s->water_a-.25f);
    return qlcg_cave_water_plane(c,x,y,z)>=y?feed:0;
}
static int append_plane(float *levels,int count,int cap,float y) {
    for(int i=0;i<count;i++)if(fabsf(levels[i]-y)<.02f)return count;
    if(count<cap)levels[count++]=y;
    return count;
}
int qlcg_cave_water_planes(const RegionData *c,float *levels,int cap) {
    if(!c || !c->caves || !c->water_world || !c->water_world->opt.cave_generation)return 0;
    double x=c->center_x,z=c->center_z;const MacroWorld *w=owner_at(c,&x,&z);
    const CaveWaterWorld *s=w?w->cave_water:NULL;
    if(!levels)return c->caves->count+(s?s->graph.basin_count:0);
    int n=0;
    for(int i=0;i<c->caves->count;i++){
        const QlcgCave *cv=c->caves->caves+i;
        if(cv->kind>=CAVE_KIND_SEA)n=append_plane(levels,n,cap,cv->water_level);
    }
    for(int i=0;s && i<s->graph.basin_count;i++){
        const WaterBasin *b=s->graph.basins+i;
        if(b->volume<=.0001 || b->minz>z+17 || b->maxz<z-17)continue;
        double near_x=x;
        if(!qlcg_world_flat(w) && w->equator_chunks>0) {
            double middle=((double)b->minx+b->maxx)*.5;
            near_x=middle+remainder(x-middle,(double)w->equator_chunks*CHUNK_SIZE);
        }
        if(b->minx>near_x+17 || b->maxx<near_x-17)continue;
        n=append_plane(levels,n,cap,b->level);
    }
    return n;
}
void qlcg_cave_curtain_edge(const QlcgCave *v,float t,float *x,float *z) {
    const QlcgCaveSegment *lip=v->segs;
    float dx=v->portal_x[0]-lip->bx,dz=v->portal_z[0]-lip->bz;
    float d=fmaxf(.01f,hypotf(dx,dz));
    float reach=fminf(d*.80f,.85f+.95f*sqrtf(fmaxf(0,v->lip_level-v->water_level)));
    float along=reach*sqrtf(qlcg_clampf(1-t,0,1));
    *x=lip->bx+along*dx/d;*z=lip->bz+along*dz/d;
}
float qlcg_cave_curtain_feed(const RegionData *chunk,const QlcgCave *c) {
    if(!chunk || !chunk->water_world || c->kind!=CAVE_KIND_CURTAIN || chunk->water_form==WATER_FORM_DRY)return 0;
    double x=chunk->center_x+(double)c->segs[0].bx,z=chunk->center_z+(double)c->segs[0].bz;
    const MacroWorld *w=owner_at(chunk,&x,&z);
    if(!w)return 0;
    SurfaceWater wet;qlcg_sample_water_reference(w,(float)x,(float)z,chunk->climate_season,&wet,NULL);
    if(wet.depth<=.025f || (wet.kind!=WATER_KIND_FALL && wet.kind!=WATER_KIND_RIVER))return 0;
    return qlcg_cave_reach_water_in_chunk(chunk,wet.station,wet.discharge).flow;
}
static void river_current(const RegionData *c,const QlcgCave *v,float x,float y,float z,CaveWaterSample *out) {
    float level;
    int section=qlcg_cave_river_section(v,x,y,z,&level);
    if(section>=0 && y<out->level){
        const QlcgCaveSegment *s=v->segs+section;
        float dx=s->bx-s->ax,dz=s->bz-s->az,len=fmaxf(.01f,hypotf(dx,dz));
        float feed=qlcg_cave_river_feed(c,v);
        float speed=qlcg_cave_river_speed(s,feed);
        out->flow_x+=speed*dx/len;out->flow_z+=speed*dz/len;
    }
    if(x<v->min_x || x>v->max_x || z<v->min_z || z>v->max_z || y<v->min_y || y>v->max_y)return;
    for(int i=0;i<v->seg_count;i++){
        const QlcgCaveSegment *s=v->segs+i;
        if(s->water_kind!=CAVE_WATER_FALL || y<s->water_b-.08f || y>s->water_a+.08f || y<out->level-.06f)continue;
        float t=qlcg_clampf((s->water_a-y)/fmaxf(.01f,s->water_a-s->water_b),0,1);
        float px,pz,nx,nz;
        qlcg_cave_river_edge(s,t,&px,&pz,&nx,&nz);
        if(fabsf((x-px)*nx+(z-pz)*nz)>s->water_half_width || fabsf((z-pz)*nx-(x-px)*nz)>.55f ||
           qlcg_cave_cavity_at(c,x,y,z,NULL)<=0)continue;
        float feed=qlcg_cave_river_fall_feed(c,v,i);
        if(feed<.005f)continue;
        out->curtain=true;
        out->flow_x-=nz*fminf(2,feed);out->flow_z+=nx*fminf(2,feed);
    }
}
CaveWaterSample qlcg_water_at_xyz(const RegionData *reg,float x,float y,float z) {
    CaveWaterSample out={.level=-1e9f};
    float lx,lz;const RegionData *c=qlcg_region_chunk_at(reg,x,z,&lx,&lz);
    if(!c)return out;
    float bed=qlcg_region_height_at(c,lx,lz);
    if(y>=bed-.015f)out.level=qlcg_region_water_at(c,lx,lz);
    if(y>=bed-.015f && y<out.level)qlcg_cave_river_wake(c,lx,out.level,lz,&out.flow_x,&out.flow_z);
    if(c->caves && y<bed+.02f)out.level=fmaxf(out.level,qlcg_cave_water_plane(c,lx,y,lz));
    if(!c->caves)return out;
    for(int i=0;i<c->caves->count;i++){
        const QlcgCave *v=c->caves->caves+i;
        if((v->landform==CAVE_FORM_RIVER || v->spring_outlet) && y<bed+.02f)river_current(c,v,lx,y,lz,&out);
        if(v->kind!=CAVE_KIND_CURTAIN || y<v->water_level-.7f || y>v->lip_level)continue;
        float dx=v->segs[0].ax-v->segs[0].bx,dz=v->segs[0].az-v->segs[0].bz;
        float len=fmaxf(.01f,hypotf(dx,dz));dx/=len;dz/=len;
        float t=qlcg_clampf((y-v->water_level)/(v->lip_level-v->water_level),0,1);
        float px,pz;qlcg_cave_curtain_edge(v,t,&px,&pz);
        float along=(lx-px)*dx+(lz-pz)*dz,lateral=fabsf((lx-px)*dz-(lz-pz)*dx);
        if(fabsf(along)>1.15f || lateral>v->curtain_width)continue;
        float feed=qlcg_cave_curtain_feed(c,v);
        if(feed<.01f || lateral>v->curtain_width*sqrtf(feed))continue;
        out.curtain=true;
        out.flow_x=dx*feed*(1-t)*.7f;out.flow_z=dz*feed*(1-t)*.7f;
    }
    double wx=c->center_x+(double)lx,wz=c->center_z+(double)lz;
    const MacroWorld *owner=owner_at(c,&wx,&wz);
    const CaveWaterWorld *s=owner?owner->cave_water:NULL;
    if(s && out.level>y)for(int i=0;i<s->graph.port_count;i++){
        const WaterPort *p=s->graph.ports+i;
        float dx=(float)qlcg_cave_wrap_x(owner,p->x-wx),dz=(float)(p->z-wz),d=hypotf(dx,dz);
        if(d<2 && fabsf(y-p->bed)<2 && p->transferred>.001){
            out.flow_x+=dx*.25f;out.flow_z+=dz*.25f;break;
        }
    }
    return out;
}
