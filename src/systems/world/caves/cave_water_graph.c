#include "cave_water_internal.h"
#include "cave_sites_internal.h"
#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/world_infinite.h"
#include "systems/world/surface/surface_stream.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { GRID=QLCG_CHUNK_GRID };
typedef struct {int x,z;RegionData reg;float height[GRID*GRID];} WaterChunk;
typedef struct {MacroWorld *world;WaterGraph graph;WaterChunk **chunks;int count,cap;bool failed;} Survey;
static const int offsets[6][3]={{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},{0,1,0},{0,-1,0}};

int qlcg_water_wrap_node(const MacroWorld *w,int x) {
    if(qlcg_world_flat(w) || !w->equator_chunks)return x;
    int n=w->equator_chunks*CHUNK_SIZE;
    if(x>=n/2)return x-n;
    if(x< -n/2)return x+n;
    return x;
}
static uint32_t key(WaterPoint p) {
    return qlcg_hash_u32((uint32_t)p.x*73856093u ^ (uint32_t)p.y*83492791u ^ (uint32_t)p.z*19349663u);
}
static int cmp_point(WaterPoint a,WaterPoint b) {
    if(a.y!=b.y)return a.y<b.y?-1:1;
    if(a.x!=b.x)return a.x<b.x?-1:1;
    return (a.z>b.z)-(a.z<b.z);
}
static int slot(const WaterGraph *g,WaterPoint p) {
    int i=(int)(key(p)&(g->hash_cap-1));
    while(g->hash[i] && cmp_point(g->cells[g->hash[i]-1].p,p))i=(i+1)&(g->hash_cap-1);
    return i;
}
int qlcg_water_cell(const WaterGraph *g,WaterPoint p) {
    return g->hash_cap?g->hash[slot(g,p)]-1:-1;
}
static bool index_cells(WaterGraph *g,int cap) {
    int *table=calloc((size_t)cap,sizeof(int));
    if(!table)return false;
    free(g->hash);g->hash=table;g->hash_cap=cap;
    for(int i=0;i<g->count;i++)g->hash[slot(g,g->cells[i].p)]=i+1;
    return true;
}
static WaterChunk *chunk(Survey *s,int x,int z){
    int cx=(int)floor(x/(double)CHUNK_SIZE),cz=(int)floor(z/(double)CHUNK_SIZE);
    for(int k=s->count-1;k>=0;k--)if(s->chunks[k]->x==cx && s->chunks[k]->z==cz)return s->chunks[k];
    if(!qlcg_cave_reserve((void**)&s->chunks,&s->cap,s->count+1,sizeof(*s->chunks))){s->failed=true;return NULL;}
    WaterChunk *c=calloc(1,sizeof(*c));
    if(!c){s->failed=true;return NULL;}
    s->chunks[s->count++]=c;c->x=cx;c->z=cz;
    c->reg=(RegionData){.center_x=cx*32.f+16,.center_z=cz*32.f+16,.center_cx=cx,.center_cz=cz,.step=2};
    c->reg.caves=qlcg_chunk_caves_build(s->world,&c->reg,NULL);
    c->reg.width=c->reg.height=GRID;c->reg.heights=c->height;
    for(int i=0;i<GRID*GRID;i++)c->height[i]=NAN;
    return c;
}
static float bed_at(Survey *s,WaterChunk *c,int x,int z) {
    int gx=(x-c->x*32)/2+1,gz=(z-c->z*32)/2+1;
    for(int j=gz;j<=gz+1;j++)for(int i=gx;i<=gx+1;i++){
        float *h=c->height+j*GRID+i;
        if(!isfinite(*h))qlcg_cave_sample_ground(s->world,c->x*32+(i-1)*2,c->z*32+(j-1)*2,h,NULL);
    }
    return qlcg_region_height_at(&c->reg,x-c->reg.center_x,z-c->reg.center_z);
}
static int river_index(Survey *s,const WaterChunk *c,const QlcgCave *v) {
    WaterGraph *g=&s->graph;
    int i=qlcg_water_river_index(g,v->id);
    if(i>=0)return i;
    if(!qlcg_cave_reserve((void**)&g->rivers,&g->river_cap,g->river_count+1,sizeof(*g->rivers))){s->failed=true;return -1;}
    WaterRiver *r=&g->rivers[g->river_count];
    *r=(WaterRiver){.id=v->id,.ports={v->river_intake,v->river_outlet},.supply=v->river_flow};
    for(int k=0;k<2;k++){
        r->x[k]=(float)qlcg_cave_wrap_x(s->world,c->reg.center_x+(double)v->portal_x[k]);
        r->z[k]=c->reg.center_z+v->portal_z[k];
        r->radius[k]=fmaxf(1.8f,v->portal_r[k]+.6f);
    }
    if(v->spring_outlet){
        const QlcgCaveSegment *wet=v->segs+v->seg_count;
        float dx=wet->bx-wet->ax,dz=wet->bz-wet->az,len=fmaxf(.01f,hypotf(dx,dz));
        r->spring=true;r->head=v->spring_head;r->half_width=wet->water_half_width;
        r->dx=dx/len;r->dz=dz/len;r->feed_basin=-1;r->feed_distance=INFINITY;r->reach=-1;
        r->feed_x=(float)qlcg_cave_wrap_x(s->world,c->reg.center_x+(double)wet->ax);
        r->feed_y=wet->ay;r->feed_z=c->reg.center_z+wet->az;
        r->x[1]=(float)qlcg_cave_wrap_x(s->world,c->reg.center_x+(double)wet->bx);
        r->z[1]=c->reg.center_z+wet->bz;
    }
    return g->river_count++;
}
static void visit(Survey *s,WaterPoint p) {
    WaterGraph *g=&s->graph;
    p.x=qlcg_water_wrap_node(s->world,p.x);
    if(s->failed || qlcg_water_cell(g,p)>=0)return;
    WaterChunk *c=chunk(s,p.x,p.z);
    if(!c || !c->reg.caves || p.y<c->reg.caves->min_y-1 || p.y>c->reg.caves->max_y+1)return;
    float x=p.x-c->reg.center_x,z=p.z-c->reg.center_z;
    float bed=bed_at(s,c,p.x,p.z);
    if(p.y>bed+CAVE_SURFACE_TOLERANCE)return;
    int river=0,section=0;
    float base=-1e9f;
    bool air=qlcg_cave_cavity_at(&c->reg,x,p.y,z,NULL)>.015f;
    for(int k=0;c->reg.caves->has_river && k<c->reg.caves->count;k++){
        const QlcgCave *v=c->reg.caves->caves+k;
        if(!v->spring_outlet)continue;
        float water,floor;
        const QlcgCaveSegment *wet=v->segs+v->seg_count;
        if(qlcg_cave_river_surface(wet,x,z,&water,&floor)<-.28f || p.y+.5f<floor+.06f ||
           p.y-.5f>v->spring_head)continue;
        float probe=fmaxf(p.y,floor+.08f);
        if(probe>bed+.02f || qlcg_cave_cavity_at(&c->reg,x,probe,z,NULL)<=.025f)continue;
        int index=river_index(s,c,v);
        if(index<0)return;
        air=true;base=water;river=index+1;section=v->seg_count+1;
        break;
    }
    if(!air)return;
    if(!river && s->world->opt.cave_generation){
        base=qlcg_cave_water_baseline(&c->reg,x,p.y,z);
        for(int k=0;c->reg.caves->has_river && k<c->reg.caves->count;k++){
            const QlcgCave *v=c->reg.caves->caves+k;
            if(v->landform!=CAVE_FORM_RIVER || v->river_flow<=0)continue;
            float h;
            int at=qlcg_cave_river_section(v,x,p.y,z,&h);
            if(at<0 || qlcg_cave_shape_at(v,x,p.y,z)<=0)continue;
            int index=river_index(s,c,v);
            if(index<0)return;
            river=index+1;section=at+1;break;
        }
    }
    if((g->count+1)*2>g->hash_cap && !index_cells(g,g->hash_cap?2*g->hash_cap:128)){s->failed=true;return;}
    if(!qlcg_cave_reserve((void**)&g->cells,&g->cell_cap,g->count+1,sizeof(*g->cells))){s->failed=true;return;}
    bool mouth=bed<p.y+1.04f && qlcg_cave_cavity_at(&c->reg,x,bed-.015f,z,NULL)>0 &&
        qlcg_cave_cavity_at(&c->reg,x,(p.y+bed)*.5f,z,NULL)>0;
    int i=g->count++;
    g->cells[i]=(WaterCell){.p=p,.flat=i,.basin=-1,.river=river,.section=section,
        .baseline=qlcg_clampf(base-p.y+.5f,0,1),.bed=bed,.mouth=mouth};
    g->hash[slot(g,p)]=i+1;
}
static WaterPoint neighbor(const MacroWorld *w,WaterPoint p,int k) {
    return (WaterPoint){qlcg_water_wrap_node(w,p.x+offsets[k][0]),p.y+offsets[k][1],p.z+offsets[k][2]};
}

static void seed_spring_edit(Survey *s,WaterPoint p) {
    WaterChunk *c=chunk(s,p.x,p.z);
    if(!c || !c->reg.caves || !c->reg.caves->has_river)return;
    float x=p.x-c->reg.center_x,z=p.z-c->reg.center_z;
    for(int i=0;i<c->reg.caves->count;i++) {
        const QlcgCave *v=c->reg.caves->caves+i;
        if(!v->spring_outlet)continue;
        const QlcgCaveSegment *wet=v->segs+v->seg_count;
        float level,floor;
        if(qlcg_cave_river_surface(wet,x,z,&level,&floor)<-1.25f || fabsf(p.y-level)>1.9f)continue;
        int index=river_index(s,c,v);
        if(index<0 || s->graph.rivers[index].seeded)continue;
        s->graph.rivers[index].seeded=true;
        WaterRiver r=s->graph.rivers[index];
        int fx=(int)lroundf(r.feed_x),fz=(int)lroundf(r.feed_z),fy=(int)ceilf(r.feed_y+.025f);
        for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++)
            visit(s,(WaterPoint){fx+dx,fy,fz+dz});
    }
}

static void seed_works(Survey *s,const CaveWaterWorld *state) {
    const CaveWorks *works=s->world->cave_works;
    for(int t=0;works && t<works->tile_count;t++){
        const CaveTile *tile=works->tiles+t;
        for(int k=0;k<512;k++){
            int v=qlcg_cave_tile_value(tile->cells,k);
            if(!v)continue;
            WaterPoint p={tile->key.x*8+k%8,tile->key.y*8+k/64,tile->key.z*8+(k/8)%8};
            seed_spring_edit(s,p);
            if(v==1)visit(s,p);else for(int j=0;j<6;j++)visit(s,neighbor(s->world,p,j));
        }
    }
    for(int i=0;works && i<works->route_count;i++){
        const CaveRoute *r=works->routes+i;
        for(int k=1;k<r->count;k++){
            CavePoint a=r->points[k-1],b=r->points[k];
            int steps=(int)ceilf(hypotf(b.x-a.x,b.z-a.z)/3);
            for(int j=0;j<=steps;j++){
                float t=(float)j/fmaxf(1,(float)steps);
                visit(s,(WaterPoint){(int)lroundf(qlcg_lerpf(a.x,b.x,t)),(int)ceilf(qlcg_lerpf(a.y,b.y,t)+.4f),(int)lroundf(qlcg_lerpf(a.z,b.z,t))});
            }
        }
    }
    for(int i=0;i<state->saved_count;i++){
        WaterPoint p=state->saved[i].p;visit(s,p);
        for(int j=0;j<6;j++)visit(s,neighbor(s->world,p,j));
    }
    for(int i=0;i<state->graph.count;i++){
        const WaterCell *c=state->graph.cells+i;
        if(state->graph.basins[c->basin].volume>0 || c->baseline>0)visit(s,c->p);
    }
    for(int i=0;i<s->graph.count && !s->failed;i++){
        WaterPoint p=s->graph.cells[i].p;
        for(int j=0;j<6;j++)visit(s,neighbor(s->world,p,j));
    }
}
static int cmp_cell(const void *a,const void *b){return cmp_point(((const WaterCell*)a)->p,((const WaterCell*)b)->p);}
static int root(WaterCell *cells,int i) {
    while(i!=cells[i].flat){cells[i].flat=cells[cells[i].flat].flat;i=cells[i].flat;}
    return i;
}
static bool sill(WaterGraph *g,int a,int b,float h) {
    if(a==b)return true;
    if(a>b){int tmp=a;a=b;b=tmp;}
    for(int i=0;i<g->sill_count;i++){
        WaterSill *e=g->sills+i;
        if(e->a==a && e->b==b){
            if(h<e->sill-.01f){e->sill=h;e->area=1;}
            else if(fabsf(e->sill-h)<.01f)e->area+=1;
            return true;
        }
    }
    if(!qlcg_cave_reserve((void**)&g->sills,&g->sill_cap,g->sill_count+1,sizeof(*g->sills)))return false;
    g->sills[g->sill_count++]=(WaterSill){a,b,h,1};return true;
}
static bool same_section(const WaterCell *a,const WaterCell *b) {
    return a->river==b->river && a->section==b->section;
}
static bool partition(Survey *s) {
    WaterGraph *g=&s->graph;
    if(!g->count)return true;
    qsort(g->cells,g->count,sizeof(*g->cells),cmp_cell);
    if(!index_cells(g,g->hash_cap))return false;
    for(int i=0;i<g->count;i++)g->cells[i].flat=i;
    for(int start=0;start<g->count;){
        int y=g->cells[start].p.y,end=start+1;
        while(end<g->count && g->cells[end].p.y==y)end++;
        for(int i=start;i<end;i++)for(int k=0;k<4;k+=2){
            int j=qlcg_water_cell(g,neighbor(s->world,g->cells[i].p,k));
            if(j<0 || !same_section(g->cells+i,g->cells+j))continue;
            int a=root(g->cells,i),b=root(g->cells,j);
            if(a!=b)g->cells[a>b?a:b].flat=a>b?b:a;
        }
        for(int i=start;i<end;i++){
            int a=root(g->cells,i),below=qlcg_water_cell(g,neighbor(s->world,g->cells[i].p,5));
            if(below<0 || !same_section(g->cells+i,g->cells+below))continue;
            int b=g->cells[below].basin;
            if(g->cells[a].basin<0 || b<g->cells[a].basin)g->cells[a].basin=b;
        }
        for(int i=start;i<end;i++){
            WaterCell *v=g->cells+i;int a=root(g->cells,i);
            if(g->cells[a].basin<0){
                if(!qlcg_cave_reserve((void**)&g->basins,&g->basin_cap,g->basin_count+1,sizeof(*g->basins)))return false;
                WaterPoint p=g->cells[a].p;
                g->basins[g->basin_count]=(WaterBasin){.anchor=p,.minx=p.x,.maxx=p.x,.minz=p.z,.maxz=p.z,.reference=-1e9f};
                g->cells[a].basin=g->basin_count++;
            }
            v->basin=g->cells[a].basin;
            WaterBasin *b=g->basins+v->basin;
            b->count++;b->baseline+=v->baseline;
            int x=v->p.x;
            if(!qlcg_world_flat(s->world) && s->world->equator_chunks)
                x=b->anchor.x+qlcg_water_wrap_node(s->world,x-b->anchor.x);
            if(x<b->minx)b->minx=x;if(x>b->maxx)b->maxx=x;
            if(v->p.z<b->minz)b->minz=v->p.z;if(v->p.z>b->maxz)b->maxz=v->p.z;
            int j=qlcg_water_cell(g,neighbor(s->world,v->p,5));
            if(j>=0 && !sill(g,v->basin,g->cells[j].basin,y-.5f))return false;
        }
        for(int i=start;i<end;i++)for(int k=0;k<4;k+=2){
            int j=qlcg_water_cell(g,neighbor(s->world,g->cells[i].p,k));
            if(j>=0 && !sill(g,g->cells[i].basin,g->cells[j].basin,y-.5f))return false;
        }
        start=end;
    }
    if(!s->world->opt.cave_generation)return true;
    g->order=malloc(g->count*sizeof(*g->order));
    g->passage=malloc(g->basin_count*sizeof(*g->passage));
    if(!g->order || !g->passage)return false;
    int n=0;
    for(int i=0;i<g->basin_count;i++){g->basins[i].first=n;n+=g->basins[i].count;g->basins[i].count=0;}
    for(int i=0;i<g->count;i++){WaterBasin *b=g->basins+g->cells[i].basin;g->order[b->first+b->count++]=i;}
    return true;
}
static bool add_port(WaterGraph *g,int basin,int reach,float level,float bed,WaterPoint p,int river,bool outlet) {
    for(int i=0;i<g->port_count;i++){
        WaterPort *port=g->ports+i;
        if(port->basin==basin && port->reach==reach && port->river==river && port->outlet==outlet &&
           fabsf(level-port->level)<.16f && fabsf(bed-port->bed)<.55f){
            port->area+=1;return true;
        }
    }
    if(!qlcg_cave_reserve((void**)&g->ports,&g->port_cap,g->port_count+1,sizeof(*g->ports)))return false;
    g->ports[g->port_count++]=(WaterPort){.basin=basin,.reach=reach,.level=level,.bed=bed,.area=1,
        .x=(float)p.x,.z=(float)p.z,.river=river,.outlet=outlet};
    return true;
}
static int basin_component(WaterGraph *g,int i) {
    while(i!=g->basins[i].component) {
        g->basins[i].component=g->basins[g->basins[i].component].component;
        i=g->basins[i].component;
    }
    return i;
}
static bool collect_hand_mouths(const MacroWorld *w,WaterGraph *g,const CaveWorks *e,bool known_first) {
    for(int i=0;i<g->count;i++) {
        const WaterCell *v=g->cells+i;
        if(!v->mouth)continue;
        WaterPoint p=v->p;
        CaveTileKey k={(int)floor(p.x/8.),(int)floor(p.z/8.),(int)floor(p.y/8.)};
        int at=qlcg_cave_tile_index(e,k),n=p.x-8*k.x+8*(p.z-8*k.z+8*(p.y-8*k.y));
        if(at>=e->tile_count || qlcg_cave_key_cmp(e->tiles[at].key,k) ||
           qlcg_cave_tile_value(e->tiles[at].cells,n)!=1)continue;
        if(w->cave_discoveries) {
            unsigned flags=qlcg_cave_known_key(w,qlcg_cave_hand_key(w,p.x,p.y,p.z));
            if(((flags&CAVE_DISC_ENTRANCE_0)!=0)!=known_first)continue;
        }
        int component=g->basins[v->basin].component,j=0;
        for(;j<g->mouth_count;j++) {
            const struct HandMouth *m=g->mouths+j;
            double dx=(double)p.x-m->p.x;
            dx=qlcg_world_dx_d(w,dx);
            if(m->component==component && fabs(dx)<=4 && abs(m->p.z-p.z)<=4 && abs(m->p.y-p.y)<=3)break;
        }
        if(j<g->mouth_count)continue;
        if(!qlcg_cave_reserve((void**)&g->mouths,&g->mouth_cap,j+1,sizeof(*g->mouths)))return false;
        g->mouths[g->mouth_count++]=(struct HandMouth){p,component};
    }
    return true;
}
static bool hand_mouths(const MacroWorld *w,WaterGraph *g) {
    for(int i=0;i<g->basin_count;i++)g->basins[i].component=i;
    for(int i=0;i<g->sill_count;i++) {
        int a=basin_component(g,g->sills[i].a),b=basin_component(g,g->sills[i].b);
        if(a!=b)g->basins[a].component=b;
    }
    for(int i=0;i<g->basin_count;i++)g->basins[i].component=basin_component(g,i);
    const CaveWorks *e=w->cave_works;
    if(!e || !e->tile_count)return true;
    return (!w->cave_discoveries || collect_hand_mouths(w,g,e,true)) && collect_hand_mouths(w,g,e,false);
}
static bool river_contact(Survey *s,const WaterCell *v,const SurfaceWater *wet,bool flooded,int *river,bool *outlet) {
    float best=INFINITY;
    for(int j=0;j<s->graph.river_count;j++){
        const WaterRiver *r=s->graph.rivers+j;
        if(r->spring)continue;
        for(int k=0;k<2;k++){
            const QlcgCaveRiverPort *port=r->ports+k;
            float dx=(float)qlcg_cave_wrap_x(s->world,v->p.x-(double)r->x[k]);
            float d=hypotf(dx,v->p.z-r->z[k]);
            if(d>r->radius[k] || d>=best)continue;
            if(!flooded){
                if(!k || port->kind!=WATER_KIND_SEA || v->bed>port->level+1)continue;
            }else{
                if(wet->station.source!=port->source || (port->source && wet->station.cell!=port->cell) ||
                   (port->source && fabsf(wet->station.arc-port->arc)>r->radius[k]+3))continue;
                if(!port->source && wet->kind!=port->kind)continue;
            }
            best=d;*river=j+1;*outlet=k!=0;
        }
    }
    return *river!=0;
}

static bool spring_air(Survey *s,const WaterRiver *r,WaterPoint p,float y) {
    for(int i=1;i<=7;i++) {
        float x=(float)qlcg_cave_wrap_x(s->world,p.x+.5*r->dx*i),z=p.z+.5f*r->dz*i;
        int ix=(int)floorf(x),iz=(int)floorf(z);
        WaterChunk *c=chunk(s,ix,iz);
        if(!c)return false;
        bed_at(s,c,ix,iz);
        float lx=x-c->reg.center_x,lz=z-c->reg.center_z;
        float ground=qlcg_region_height_at(&c->reg,lx,lz);
        if(y>ground+CAVE_SURFACE_TOLERANCE)return true;
        if(qlcg_cave_cavity_at(&c->reg,lx,y,lz,NULL)<=.025f)return false;
    }
    return false;
}

static bool spring_reaches(Survey *s,CaveWaterWorld *state) {
    for(int i=0;i<s->graph.river_count;i++) {
        WaterRiver *r=s->graph.rivers+i;
        if(!r->spring)continue;
        const QlcgCaveRiverPort *p=r->ports+1;
        SurfaceWater water={.level=p->level,.bed=p->bed,.width_m=r->half_width*2,
            .depth=p->level-p->bed,.discharge=r->supply,.station={p->cell,p->source,p->arc}};
        r->reach=qlcg_water_reach(state,s->world,&water,(int)lroundf(r->x[1]),(int)lroundf(r->z[1]));
        if(r->reach<0)return false;
        qlcg_water_route(state,s->world,state->reaches+r->reach);
    }
    return true;
}

static bool spring_contact(Survey *s,const WaterCell *v,WaterRiver *r) {
    float x=(float)qlcg_cave_wrap_x(s->world,v->p.x-(double)r->feed_x),z=v->p.z-r->feed_z;
    float distance=hypotf(x,z)+.35f*fabsf(v->p.y-r->feed_y);
    if(distance<1.85f && distance<r->feed_distance && v->p.y<r->head+.50f) {
        r->feed_distance=distance;r->feed_basin=v->basin;
    }
    x=(float)qlcg_cave_wrap_x(s->world,v->p.x-(double)r->x[1]);z=v->p.z-r->z[1];
    float along=x*r->dx+z*r->dz,across=x*r->dz-z*r->dx;
    const QlcgCaveRiverPort *p=r->ports+1;
    float y=fmaxf(v->p.y,p->bed+.08f);
    if(along< -2.50f || along>.75f || fabsf(across)>r->half_width+.28f ||
       v->p.y+.50f<p->bed || y>r->head+.35f || !spring_air(s,r,v->p,y))return !s->failed;
    float sill=fmaxf(p->bed,v->p.y-.5f);
    r->area[1]+=1;
    return add_port(&s->graph,v->basin,r->reach,sill,sill,v->p,v->river,true);
}

static bool contacts(Survey *s,CaveWaterWorld *state){
    WaterGraph *g=&s->graph;
    if(!spring_reaches(s,state))return false;
    for(int i=0;i<g->count;i++){
        WaterCell *v=g->cells+i;
        if(v->river && g->rivers[v->river-1].spring) {
            if(!spring_contact(s,v,g->rivers+v->river-1))return false;
            continue;
        }
        if(!v->mouth && v->baseline<=0)continue;
        WaterChunk *c=chunk(s,v->p.x,v->p.z);
        if(!c)return false;
        WaterBasin *basin=g->basins+v->basin;
        if(v->baseline>0)for(int k=0;k<c->reg.caves->count;k++){
            const QlcgCave *cv=c->reg.caves->caves+k;
            if(cv->kind==CAVE_KIND_POND && cv->spring_rate>0 && cv->segs[0].ay<v->p.y+.6f &&
                hypotf(v->p.x-c->reg.center_x-cv->segs[0].ax,v->p.z-c->reg.center_z-cv->segs[0].az)<1){
                basin->spring=cv->spring_rate;basin->reference=cv->water_level;
            }
        }
        if(!v->mouth || v->p.y+1<=v->bed-.04f)continue;
        SurfaceWater sw;
        qlcg_sample_water_reference(s->world,(float)v->p.x,(float)v->p.z,0,&sw,NULL);
        float h=v->bed,level=fmaxf(h,sw.level);
        int reach=-1,river=0;bool outlet=false,flooded=sw.level>h+.025f && sw.depth>.02f;
        if(river_contact(s,v,&sw,flooded,&river,&outlet)){
            WaterRiver *r=g->rivers+river-1;
            const QlcgCaveRiverPort *port=r->ports+outlet;
            if(port->source){
                sw.station=(RiverStation){port->cell,port->source,port->arc};
                reach=qlcg_water_reach(state,s->world,&sw,v->p.x,v->p.z);
                if(reach<0)return false;
            }
            r->area[outlet]+=1;
        }else if(!flooded){reach=-2;level=h;}
        else if(sw.station.source==QLCG_RIVER_STATION_MACRO || sw.decorative || sw.kind==WATER_KIND_LAKE || sw.kind==WATER_KIND_STATIC){
            reach=qlcg_water_reach(state,s->world,&sw,v->p.x,v->p.z);
            if(reach<0)return false;
        }
        if(!add_port(g,v->basin,reach,level,h,v->p,river,outlet))return false;
    }
    for(int i=0;i<g->port_count;i++){
        WaterPort *p=g->ports+i;
        if(!p->river)continue;
        const WaterRiver *r=g->rivers+p->river-1;
        p->limit=r->supply*p->area/r->area[p->outlet]*(r->spring?4:1);
    }
    return true;
}
void qlcg_water_graph_free(WaterGraph *g) {
    free(g->mouths);free(g->cells);free(g->hash);free(g->order);free(g->passage);free(g->basins);free(g->ports);free(g->sills);free(g->rivers);*g=(WaterGraph){0};
}
static int *displacement(const MacroWorld *w,const WaterGraph *old,const WaterGraph *g) {
    if(!old->count)return NULL;
    int *map=malloc((size_t)old->count*2*sizeof(int));
    if(!map)return NULL;
    int *queue=map+old->count,count=0;
    for(int i=0;i<old->count;i++){
        int at=qlcg_water_cell(g,old->cells[i].p);map[i]=at<0?-1:g->cells[at].basin;
        if(at>=0)queue[count++]=i;
    }
    for(int k=0;k<count;k++){
        int here=queue[k];WaterPoint p=old->cells[here].p;
        for(int side=0;side<6;side++){
            int i=qlcg_water_cell(old,neighbor(w,p,side));
            if(i<0 || map[i]>=0)continue;
            map[i]=map[here];queue[count++]=i;
        }
    }
    return map;
}
static void release_chunks(Survey *survey) {
    for(int i=0;i<survey->count;i++){
        qlcg_chunk_caves_free(survey->chunks[i]->reg.caves);
        free(survey->chunks[i]);
    }
    free(survey->chunks);
}
static bool displaced_natural(Survey *s,const WaterGraph *old,WaterRecord **pockets,int *count,int *cap) {
    const CaveWorks *works=s->world->cave_works;
    if(!s->graph.river_count)return true;
    for(int i=0;works && i<works->tile_count;i++){
        const CaveTile *tile=works->tiles+i;
        for(int k=0;k<512;k++){
            if(qlcg_cave_tile_value(tile->cells,k)!=2)continue;
            WaterPoint p={tile->key.x*8+k%8,tile->key.y*8+k/64,tile->key.z*8+(k/8)%8};
            WaterChunk *c=chunk(s,p.x,p.z);
            if(!c || !c->reg.caves)continue;
            float x=p.x-c->reg.center_x,z=p.z-c->reg.center_z,base;
            for(int j=0;j<c->reg.caves->count;j++){
                const QlcgCave *v=c->reg.caves->caves+j;
                if(qlcg_water_river_index(&s->graph,v->id)<0 || qlcg_water_river_index(old,v->id)>=0 ||
                   qlcg_cave_river_section(v,x,p.y,z,&base)<0 || qlcg_cave_shape_at(v,x,p.y,z)<=.015f)continue;
                double amount=qlcg_clampd(base-p.y+.5,0,1);
                if(amount<=0)continue;
                int dst=-1;
                for(int side=0;side<6 && dst<0;side++)dst=qlcg_water_cell(&s->graph,neighbor(s->world,p,side));
                if(dst>=0)s->graph.basins[s->graph.cells[dst].basin].volume+=amount;
                else{
                    if(!qlcg_cave_reserve((void**)pockets,cap,*count+1,sizeof(**pockets)))return false;
                    (*pockets)[(*count)++]=(WaterRecord){p,amount,true};
                }
                break;
            }
        }
    }
    return !s->failed;
}
bool qlcg_water_graph_rebuild(MacroWorld *w,CaveWaterWorld *s) {
    Survey survey={.world=w}; WaterGraph *g=&survey.graph,*old=&s->graph;
    bool simulate=w->opt.cave_generation!=QLCG_CAVES_NONE;
    if(simulate || (w->cave_works && w->cave_works->tile_count))seed_works(&survey,s);
    bool ok=!survey.failed && partition(&survey) && hand_mouths(w,g);
    if(!simulate) {
        if(ok){qlcg_water_graph_free(old);*old=*g;}
        else qlcg_water_graph_free(g);
        release_chunks(&survey);
        return ok;
    }
    int old_reaches=s->reach_count,old_inputs=s->input_count;
    ok=ok && contacts(&survey,s);
    int *dest=ok?displacement(w,old,g):NULL;
    if(old->count && !dest)ok=false;
    WaterRecord *pockets=NULL;int count=0,cap=0;
    for(int i=0;ok && i<g->count;i++){
        WaterCell *cell=g->cells+i;int j=qlcg_water_cell(old,cell->p);
        double vol=j<0?cell->baseline:qlcg_clampd(old->basins[old->cells[j].basin].level-cell->p.y+.5,0,1);
        if(j<0 && cell->river && qlcg_water_river_index(old,g->rivers[cell->river-1].id)>=0)vol=0;
        g->basins[cell->basin].volume+=vol;
    }
    for(int i=0;ok && i<old->count;i++){
        WaterCell *c=old->cells+i;
        if(qlcg_water_cell(g,c->p)>=0)continue;
        double v=qlcg_clampd(old->basins[c->basin].level-c->p.y+.5,0,1);
        if(v<=0)continue;
        int b=dest[i];
        if(b>=0){g->basins[b].volume+=v;continue;}
        if(!(ok=qlcg_cave_reserve((void**)&pockets,&cap,count+1,sizeof(*pockets))))break;
        pockets[count++]=(WaterRecord){c->p,v,true};
    }
    for(int i=0;ok && i<s->saved_count;i++){
        WaterRecord r=s->saved[i];int node=qlcg_water_cell(g,r.p),b=node<0?-1:g->cells[node].basin;
        if(b>=0){
            if(s->restoring && !r.pocket && !cmp_point(g->basins[b].anchor,r.p))g->basins[b].volume=r.volume;
            else g->basins[b].volume+=r.volume;
        }else if((ok=qlcg_cave_reserve((void**)&pockets,&cap,count+1,sizeof(*pockets))))pockets[count++]=r;
    }
    for(int i=0;ok && i<old->basin_count;i++){
        WaterBasin *b=old->basins+i;
        if(b->volume<=b->count)continue;
        int index=qlcg_water_cell(old,b->anchor),target=index>=0?dest[index]:-1;double excess=b->volume-b->count;
        if(target>=0)g->basins[target].volume+=excess;
        else if((ok=qlcg_cave_reserve((void**)&pockets,&cap,count+1,sizeof(*pockets))))pockets[count++]=(WaterRecord){b->anchor,excess,true};
    }
    if(ok && !s->restoring)ok=displaced_natural(&survey,old,&pockets,&count,&cap);
    if(ok){
        for(int i=0;i<g->basin_count;i++)qlcg_water_set_level(g,g->basins+i);
        for(int i=0;i<g->river_count;i++){
            WaterRiver *r=g->rivers+i;
            int j=qlcg_water_river_index(old,r->id);
            if(j<0)continue;
            if(r->area[0]>0)r->intake=old->rivers[j].intake;
            if(r->area[1]>0)r->outlet=old->rivers[j].outlet;
        }
        for(int i=0;i<s->reach_count;i++)s->reaches[i].spring=0;
        for(int i=0;i<g->river_count;i++) {
            WaterRiver *river=g->rivers+i;
            if(!river->spring || river->reach<0)continue;
            WaterReach *reach=s->reaches+river->reach;
            reach->spring=i+1;reach->stored=0;
            if(river->area[1]==0)reach->taken=river->supply;
        }
        free(s->saved);s->saved=pockets;s->saved_count=count;s->saved_cap=cap;s->restoring=false;
        qlcg_water_graph_free(old);*old=*g;
        qlcg_water_refresh_natural_diversions(s,w);
    }else{
        s->reach_count=old_reaches;s->input_count=old_inputs;
        free(pockets);qlcg_water_graph_free(g);
    }
    release_chunks(&survey);
    free(dest);return ok;
}
