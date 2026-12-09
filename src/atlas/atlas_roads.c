#include "atlas_view.h"
#include "ui/ui_widgets.h"
#include "systems/world/road/world_road.h"
#include "systems/world/world_infinite.h"
#include <math.h>

typedef struct {
    const AtlasRenderer *ar;
    const MacroWorld *root,*source;
    UiContext *ui;
    AtlasViewport vp;
    double ox,oz,clip[4];
    bool explored;
    float scale;
} MapRoads;
static bool visible(const MapRoads *m,RoadPoint p,float *x,float *y) {
    if(m->ar->planet_view==PLANET_VIEW_GLOBE)
        return qlcg_atlas_world_to_screen_vis(m->ar,m->root,p.x+m->ox,p.z+m->oz,
            m->vp.x,m->vp.y,m->vp.w,m->vp.h,x,y);
    qlcg_atlas_world_to_screen(m->ar,m->root,p.x+m->ox,p.z+m->oz,m->vp.x,m->vp.y,m->vp.w,m->vp.h,x,y);
    return true;
}
static bool clip_axis(double a,double d,double low,double high,double *t0,double *t1) {
    if(fabs(d)<1e-10) return a>=low && a<=high;
    double first=(low-a)/d,last=(high-a)/d;
    *t0=fmax(*t0,fmin(first,last));*t1=fmin(*t1,fmax(first,last));
    return *t1>*t0;
}
static void line(const RoadSegment *s,void *data) {
    MapRoads *m=data;
    if(s->length*m->scale<1.4f) return;
    const RoadEdge *e=m->source->roads->edges+s->edge;
    RoadPoint a=s->a,b=s->b;
    if(m->explored) {
        double center=(m->clip[0]+m->clip[2])*.5,dx=b.x-a.x,dz=b.z-a.z,lo=0,hi=1;
        a.x=center+qlcg_road_dx(m->source,center,a.x);
        if(!clip_axis(a.x,dx,m->clip[0],m->clip[2],&lo,&hi) ||
           !clip_axis(a.z,dz,m->clip[1],m->clip[3],&lo,&hi)) return;
        b=(RoadPoint){a.x+dx*hi,a.z+dz*hi};a=(RoadPoint){a.x+dx*lo,a.z+dz*lo};
    }
    float x,y,u,v;
    if(!visible(m,a,&x,&y) || !visible(m,b,&u,&v)) return;
    if(!qlcg_world_flat(m->root) && m->ar->planet_view!=PLANET_VIEW_GLOBE) {
        float ring=m->root->circumference*m->scale;
        if(ring>0) u-=roundf((u-x)/ring)*ring;
    }
    double lo=0,hi=1,dx=(double)u-x,dy=(double)v-y;
    if(!clip_axis(x,dx,m->vp.x,m->vp.x+m->vp.w,&lo,&hi) || !clip_axis(y,dy,m->vp.y,m->vp.y+m->vp.h,&lo,&hi)) return;
    u=(float)(x+hi*dx);v=(float)(y+hi*dy);x=(float)(x+lo*dx);y=(float)(y+lo*dy);
    static const int rgb[][3]={{150,107,67},{185,150,98},{88,95,99},{60,62,62}};
    const int *col=rgb[e->tier];
    ui_draw_line(m->ui,x,y,u,v,fminf(5,fmaxf(.9f+e->tier*.27f,m->scale*qlcg_road_width(e->tier))),
        ui_rgba(col[0],col[1],col[2],215));
}
void qlcg_atlas_draw_roads(const AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,AtlasViewport vp) {
    MapRoads m={.ar=ar,.root=w,.ui=ui,.vp=vp,.scale=calc_zoom_scale(ar,w,vp.w)};
    if(m.scale<=0) return;
    double bounds[4]={-w->circumference,-w->circumference,w->circumference,w->circumference};
    if(ar->planet_view!=PLANET_VIEW_GLOBE) qlcg_atlas_planar_bounds(ar,w,vp.w,vp.h,bounds);
    ui_clip_push(ui,vp.x,vp.y,vp.w,vp.h);
    for(size_t i=0;i<(w->planes?w->planes->count:1);i++) {
        m.source=w->planes?w->planes->items[i]:w;
        if(!m.source->roads) continue;
        double period=w->circumference+(double)w->circumference/w->columns;
        m.ox=(m.source->opt.plane_x-w->opt.plane_x)*period;m.oz=(m.source->opt.plane_z-w->opt.plane_z)*period;
        double left=bounds[0]-m.ox,right=bounds[2]-m.ox,top=bounds[1]-m.oz,bottom=bounds[3]-m.oz;
        m.explored=m.source->opt.play_mode==PLAY_MODE_SURVIVAL;
        if(!m.explored) {qlcg_road_visit_rect(m.source,left,top,right,bottom,line,&m);continue;}
        int width=m.source->equator_chunks;
        if(width<=0) continue;
        double center=(left+right)*.5;
        for(size_t j=0;j<m.source->explored_count;j++) {
            uint64_t key=m.source->explored_chunks[j];bool flat=qlcg_world_flat(m.source);
            int cx=flat?(int32_t)(key>>32):(int)(key%width)-width/2;
            int cz=flat?(int32_t)key:(int)(key/width)-width/4;
            double x=cx*(double)CHUNK_SIZE,z=cz*(double)CHUNK_SIZE;
            if(z>bottom || z+CHUNK_SIZE<top) continue;
            x=center+qlcg_road_dx(m.source,center,x+CHUNK_SIZE*.5)-CHUNK_SIZE*.5;
            if(x>right || x+CHUNK_SIZE<left) continue;
            m.clip[0]=x;m.clip[1]=z;m.clip[2]=x+CHUNK_SIZE;m.clip[3]=z+CHUNK_SIZE;
            qlcg_road_visit_chunk(m.source,cx,cz,line,&m);
        }
    }
    ui_clip_pop(ui);
}
