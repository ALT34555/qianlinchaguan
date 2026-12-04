#include "atlas_tiles.h"
#include "systems/world/cave_sites_internal.h"
#include "systems/world/cave_ore.h"
#include "systems/world/cave_water.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum {
    CAVE_MAP_MIN_LEVEL = 14,
    CAVE_MARK_MOUTHS = CAVE_DISC_ENTRANCE_0 | CAVE_DISC_ENTRANCE_1,
    KNOWN_CAVE_SETS=128,KNOWN_CAVE_WAYS=4
};

typedef struct {
    CaveDiscovery key;
    CavePoint mouth[2],ore;
    uint8_t mouths,kind,links;
    CaveEntrance link[4];
} CaveMark;
typedef struct {
    CaveMark mark;
    CaveDiscovery key;
    uint64_t used;
} KnownCave;
typedef struct { int slot; uint32_t next,seen; } SurveyCell;
typedef struct AtlasCaves {
    struct AtlasCaves *next;
    const MacroWorld *w;
    uint32_t surface,delta,water,deposits;
    unsigned layers;
    int x0,z0,nx,nz,stride,cursor,count,live,marks,cap;
    SurveyCell *cells;
    CaveMark *mark;
    KnownCave *known;
    uint32_t discovery;
    size_t explored;
    uint64_t clock;
} AtlasCaves;
typedef struct {
    AtlasRenderer *ar;
    const MacroWorld *view,*world;
    UiContext *ui;
    float x,y,w,h,wrap;
    double ox,oz;
    unsigned layers;
    bool survival;
    CaveDiscovery match;
    CaveMark *result;
} Map;

static CaveMark make_mark(const Map *m,const QlcgCave *c,CaveDiscovery key) {
    const MacroWorld *w=m->world;
    unsigned visible=m->survival ? m->layers & m->match.flags : m->layers;
    CaveMark mark={.key=key};
    if(visible & CAVE_MARK_MOUTHS) {
        mark.mouths=c->portal_count;
        for(int i=0;i<mark.mouths;i++)
            mark.mouth[i]=(CavePoint){c->portal_x[i],c->portal_y[i],c->portal_z[i]};
    }
    QlcgCaveOreInfo ore;
    if((visible & CAVE_DISC_ORE_NODE) && qlcg_cave_mine_summary(w,c,&ore)) {
        mark.kind=(uint8_t)ore.kind;
        mark.ore=(CavePoint){ore.anchor_x,ore.anchor_y,ore.anchor_z};
        if(m->layers & CAVE_MARK_MOUTHS)
            mark.links=(uint8_t)(m->survival ? qlcg_cave_known_connections(w,c,mark.link,4)
                                            : qlcg_cave_connections(w,c,mark.link,4));
    }
    return mark;
}
static bool project(Map *m,CavePoint p,float *x,float *y) {
    double wx=p.x+m->ox,wz=p.z+m->oz;
    if(m->ar->planet_view==PLANET_VIEW_GLOBE)
        return qlcg_atlas_world_to_screen_vis(m->ar,m->view,wx,wz,m->x,m->y,m->w,m->h,x,y);
    qlcg_atlas_world_to_screen(m->ar,m->view,wx,wz,m->x,m->y,m->w,m->h,x,y);return true;
}
static bool on_map(const Map *m,float x,float y) {
    return x>=m->x-6 && x<=m->x+m->w+6 && y>=m->y-6 && y<=m->y+m->h+6;
}
static bool shown_mouth(const Map *m,CaveDiscovery key,int portal,CavePoint p) {
    return !m->survival || qlcg_cave_entrance_known(m->world,key,portal,p);
}
static void draw_mark(Map *m,const CaveMark *v) {
    float x,y;
    uint32_t rim=ui_rgba(249,234,200,245),dark=ui_rgba(48,40,34,246);
    float size=qlcg_clampf(m->ui->met.size,1,2);
    if(v->links && project(m,v->ore,&x,&y)) {
        for(int i=0;i<v->links;i++) {
            const CaveEntrance *e=v->link+i;float a,b;
            if(!shown_mouth(m,e->site,e->portal,e->mouth) || !project(m,e->mouth,&a,&b))continue;
            if(m->wrap>0)a=x+remainderf(a-x,m->wrap);
            for(int j=-1;j<=1;j++) {
                if(j && m->wrap<=0)continue;
                float off=j*m->wrap;
                if(fmaxf(x,a)+off<m->x || fminf(x,a)+off>m->x+m->w ||
                   fmaxf(y,b)<m->y || fminf(y,b)>m->y+m->h)continue;
                ui_draw_line(m->ui,x+off,y,a+off,b,2.7f*size,rim);
                ui_draw_line(m->ui,x+off,y,a+off,b,1.15f*size,dark);
            }
        }
    }
    for(int i=0;i<v->mouths;i++) {
        if(!shown_mouth(m,v->key,i,v->mouth[i]) || !project(m,v->mouth[i],&x,&y) || !on_map(m,x,y))continue;
        float a[]={x-4*size,x-4*size,x,x+4*size,x+4*size},b[]={y+3*size,y,y-4*size,y,y+3*size};
        for(int j=1;j<5;j++)ui_draw_line(m->ui,a[j-1],b[j-1],a[j],b[j],3.4f*size,rim);
        for(int j=1;j<5;j++)ui_draw_line(m->ui,a[j-1],b[j-1],a[j],b[j],1.8f*size,dark);
    }
    if(!v->kind || !project(m,v->ore,&x,&y) || !on_map(m,x,y))return;
    const uint32_t colors[]={0,ui_rgba(56,57,62,255),ui_rgba(36,132,111,255),ui_rgba(157,71,45,255)};
    for(int i=0;i<2;i++) {
        float r=(i?3.3f:4.9f)*size;
        float a[]={x,x+r,x,x-r},b[]={y-r,y,y+r,y};
        ui_draw_poly(m->ui,a,b,4,i?colors[v->kind]:rim);
    }
}
static void draw_site(const QlcgCave *c,void *context) {
    Map *m=context;CaveDiscovery key=qlcg_cave_site_key(m->world,c);
    if(m->survival && (key.id!=m->match.id || key.kind!=m->match.kind ||
       key.x!=m->match.x || key.z!=m->match.z))return;
    CaveMark mark=make_mark(m,c,key);
    if(m->result) *m->result=mark;else draw_mark(m,&mark);
}
static AtlasCaves *cache(AtlasRenderer *ar,const MacroWorld *w) {
    AtlasCaves **at=&ar->cave_marks;
    while(*at && (*at)->w!=w)at=&(*at)->next;
    if(!*at){*at=calloc(1,sizeof(**at));if(*at)(*at)->w=w;}
    return *at;
}
void qlcg_atlas_caves_release(AtlasRenderer *ar) {
    AtlasCaves *c=ar->cave_marks;
    while(c){AtlasCaves *next=c->next;free(c->cells);free(c->mark);free(c->known);free(c);c=next;}
    ar->cave_marks=NULL;
}
static void known_cave(Map *m,AtlasCaves *c,CaveDiscovery key) {
    unsigned hash=qlcg_hash_u32(key.id^qlcg_hash_u32((uint32_t)key.x)^
        qlcg_hash_u32((uint32_t)key.z+key.kind));
    KnownCave *set=c->known+(hash%KNOWN_CAVE_SETS)*KNOWN_CAVE_WAYS,*slot=set;
    for(int i=0;i<KNOWN_CAVE_WAYS;i++) {
        KnownCave *entry=set+i;
        if(entry->used && entry->key.id==key.id && entry->key.kind==key.kind &&
           entry->key.x==key.x && entry->key.z==key.z && entry->key.flags==key.flags) {
            entry->used=++c->clock;
            draw_mark(m,&entry->mark);
            return;
        }
        if(entry->used<slot->used) slot=entry;
    }
    *slot=(KnownCave){.key=key,.used=++c->clock};
    m->match=key;m->result=&slot->mark;
    double x=(key.x+.5)*CHUNK_SIZE,z=(key.z+.5)*CHUNK_SIZE;
    qlcg_cave_visit(m->world,x-17,z-17,x+17,z+17,true,draw_site,m);
    m->result=NULL;
    draw_mark(m,&slot->mark);
}
static void survival(Map *m,const double b[4]) {
    const MacroWorld *w=m->world;
    const CaveDiscoveries *d=w->cave_discoveries;
    if(!d || !d->count) return;
    AtlasCaves *c=cache(m->ar,w);
    uint32_t surface=qlcg_world_terrain_revision(w),water=qlcg_cave_water_topology(w);
    if(c && !c->known) {
        c->known=calloc(KNOWN_CAVE_SETS*KNOWN_CAVE_WAYS,sizeof(*c->known));
        c->marks=0;c->nx=0;
    }
    if(c && c->known && (c->layers!=m->layers || c->discovery!=w->cave_discovery_revision ||
        c->explored!=w->explored_count || c->surface!=surface || c->delta!=w->delta_version ||
        c->water!=water || c->deposits!=w->cave_deposit_revision)) {
        memset(c->known,0,KNOWN_CAVE_SETS*KNOWN_CAVE_WAYS*sizeof(*c->known));
        c->layers=m->layers;c->discovery=w->cave_discovery_revision;c->explored=w->explored_count;
        c->surface=surface;c->delta=w->delta_version;c->water=water;c->deposits=w->cave_deposit_revision;
        c->nx=0;
    }
    for(int j=0;j<d->count;j++) {
        CaveDiscovery key=d->records[j];
        if(!(key.flags&m->layers)) continue;
        double x=(key.x+.5)*CHUNK_SIZE,z=(key.z+.5)*CHUNK_SIZE;
        if(!qlcg_world_flat(w)) {
            double mid=(b[0]+b[2])*.5;
            x=mid+remainder(x-mid,w->circumference);
        }
        double pad=key.kind==CAVE_KIND_CIV_TUNNEL?528:180;
        if(x+pad<b[0] || x-pad>b[2] || z+pad<b[1] || z-pad>b[3]) continue;
        if(c && c->known) known_cave(m,c,key);
        else {
            m->match=key;
            qlcg_cave_visit(w,x-17,z-17,x+17,z+17,true,draw_site,m);
        }
    }
}
static uint32_t reverse_bits(uint32_t v) {
    v=((v&0x55555555u)<<1)|((v>>1)&0x55555555u);
    v=((v&0x33333333u)<<2)|((v>>2)&0x33333333u);
    v=((v&0x0f0f0f0fu)<<4)|((v>>4)&0x0f0f0f0fu);
    v=((v&0x00ff00ffu)<<8)|((v>>8)&0x00ff00ffu);
    return (v<<16)|(v>>16);
}
static void natural(Map *m,const double b[4],double scale,double until) {
    const MacroWorld *w=m->world;
    if(!w->cave_geology)return;
    int wrap,stride=1;double cell=qlcg_cave_lattice_width(w,&wrap),off=wrap?w->circumference*.5:0;
    while((cell*scale*stride<9 || (b[2]-b[0])*(b[3]-b[1])/(160*cell*stride*stride)>24000) && stride<32768)stride*=2;
    int x0=(int)floor(((b[0]+off)/cell-1)/stride),x1=(int)floor(((b[2]+off)/cell+1)/stride);
    int z0=(int)floor((b[1]/160-1)/stride),z1=(int)floor((b[3]/160+1)/stride);
    int nx=x1-x0+1,nz=z1-z0+1;
    if(nx<=0 || nz<=0 || (int64_t)nx*nz>100000)return;
    AtlasCaves *c=cache(m->ar,w);if(!c)return;
    uint32_t surface=qlcg_world_terrain_revision(w),water=qlcg_cave_water_topology(w);
    if(c->layers!=m->layers || c->x0!=x0 || c->z0!=z0 || c->nx!=nx || c->nz!=nz || c->stride!=stride ||
       c->surface!=surface || c->delta!=w->delta_version || c->water!=water ||
       c->deposits!=w->cave_deposit_revision) {
        int n=nx*nz;
        SurveyCell *cells=realloc(c->cells,(size_t)n*sizeof(*cells));if(!cells)return;
        c->cells=cells;c->count=c->live=n;c->cursor=0;c->marks=0;
        for(int i=0;i<n;i++)cells[i]=(SurveyCell){.slot=(i+n/2)%n};
        c->surface=surface;c->delta=w->delta_version;c->water=water;c->deposits=w->cave_deposit_revision;
        if(c->known) memset(c->known,0,KNOWN_CAVE_SETS*KNOWN_CAVE_WAYS*sizeof(*c->known));
        c->x0=x0;c->z0=z0;c->nx=nx;c->nz=nz;c->stride=stride;c->layers=m->layers;
    }
    uint32_t samples=(uint32_t)stride*stride;
    for(int work=0;c->live && work<128 && (!work || qlcg_time_ms()<until);work++) {
        SurveyCell *s=c->cells+c->cursor;
        int gx=x0+s->slot%nx,gz=z0+s->slot/nx;
        uint32_t mix=qlcg_hash_u32((uint32_t)gx*73856093u^(uint32_t)gz*19349663u);
        uint32_t index=(uint32_t)(((uint64_t)reverse_bits(s->next++)*samples)>>32)^(mix&(samples-1));
        int ix=gx*stride+(int)(index%stride),iz=gz*stride+(int)(index/stride);
        QlcgCave cave;
        if(qlcg_cave_lattice_sample(w,ix,iz,&cave)) {
            CaveMark v=make_mark(m,&cave,qlcg_cave_site_key(w,&cave));
            unsigned bits=(v.mouths?CAVE_MARK_MOUTHS:0u)|(v.kind?CAVE_DISC_ORE_NODE:0u);
            if(bits&~s->seen) {
                if(c->marks==c->cap) {
                    int cap=c->cap?c->cap*2:16;
                    CaveMark *list=realloc(c->mark,(size_t)cap*sizeof(*list));if(!list)break;
                    c->cap=cap;c->mark=list;
                }
                c->mark[c->marks++]=v;s->seen|=bits;
            }
        }
        if(s->next==samples || s->seen==m->layers)*s=c->cells[--c->live];
        else c->cursor++;
        if(c->cursor>=c->live)c->cursor=0;
    }
    for(int i=0;i<c->marks;i++)draw_mark(m,c->mark+i);
}
static void bounds(const AtlasRenderer *ar,const MacroWorld *w,float width,float height,double *scale,double b[4]) {
    *scale=calc_zoom_scale(ar,w,width);
    double x=ar->cam_wx,z=ar->cam_wz,dx=width*.5/ *scale,dz=height*.5/ *scale;
    if(ar->planet_view==PLANET_VIEW_GLOBE) {
        double rad=qlcg_atlas_globe_radius(ar,width,height),angle=asin(fmin(1,hypot(width,height)*.5/rad));
        *scale=rad*QLCG_TAU/w->circumference;
        x=ar->globe_lon*w->circumference/QLCG_TAU;z=-ar->globe_lat*w->circumference/QLCG_TAU;
        dx=fabs(ar->globe_lat)+angle>=QLCG_PI*.5?w->circumference*.5:
            asin(fmin(1,sin(angle)/cos(ar->globe_lat)))*w->circumference/QLCG_TAU;
        dz=angle*w->circumference/QLCG_TAU;
    }
    b[0]=x-dx;b[2]=x+dx;b[1]=z-dz;b[3]=z+dz;
    if(ar->planet_view==PLANET_VIEW_MERCATOR)for(int i=1;i<=3;i+=2)
        b[i]=(2*atan(exp(b[i]*5.8/w->circumference))-QLCG_PI*.5)*w->circumference/QLCG_TAU;
}
void qlcg_atlas_draw_caves(AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,float x,float y,float width,float height) {
    if(w->circumference<=0 || width<=0 || height<=0)return;
    unsigned layers=0;
    if(qlcg_atlas_layer_opacity(&ar->display,LAYER_CAVES)>0)layers|=CAVE_MARK_MOUTHS;
    if(qlcg_atlas_layer_opacity(&ar->display,LAYER_MINES)>0)layers|=CAVE_DISC_ORE_NODE;
    if(!layers || qlcg_atlas_river_level(ar,w,width,height)<CAVE_MAP_MIN_LEVEL)return;
    if(ar->planet_view==PLANET_VIEW_GLOBE && qlcg_atlas_globe_radius(ar,width,height)*QLCG_TAU<=
       ldexpf(ATLAS_TILE_SCREEN_PX,CAVE_MAP_MIN_LEVEL-1))return;
    double view[4],scale;bounds(ar,w,width,height,&scale,view);
    Map m={.ar=ar,.view=w,.ui=ui,.x=x,.y=y,.w=width,.h=height,.layers=layers,
           .survival=w->opt.play_mode==PLAY_MODE_SURVIVAL};
    if(!qlcg_world_flat(w) && ar->planet_view!=PLANET_VIEW_GLOBE)m.wrap=(float)(w->circumference*scale);
    size_t planes=w->planes?w->planes->count:1;
    double period=w->circumference+(double)w->circumference/w->columns,until=qlcg_time_ms()+1.7;
    for(size_t i=0;i<planes;i++) {
        m.world=w->planes?w->planes->items[i]:w;
        m.ox=((double)m.world->opt.plane_x-w->opt.plane_x)*period;
        m.oz=((double)m.world->opt.plane_z-w->opt.plane_z)*period;
        double half=qlcg_world_depth(w)*.5;
        double b[]={view[0]-m.ox,fmax(-half,view[1]-m.oz),view[2]-m.ox,fmin(half,view[3]-m.oz)};
        if(qlcg_world_flat(w)){b[0]=fmax(b[0],-half);b[2]=fmin(b[2],half);}
        if(b[2]<b[0] || b[3]<b[1])continue;
        if(m.survival) survival(&m,b);
        else {
            natural(&m,b,scale,until);
            if(m.layers & CAVE_MARK_MOUTHS) {
                if(m.world->cave_works)
                    qlcg_cave_visit_works(m.world,b[0],b[1],b[2],b[3],draw_site,&m);
                qlcg_cave_hand_portals(m.world,b[0],b[1],b[2],b[3],draw_site,&m);
            }
        }
    }
}
