#include "atlas_view.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/surface/surface_macro.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/water/world_water_claims.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>

enum { WATER_VIEW_COLS=96, WATER_VIEW_ROWS=64, WATER_VIEW_BUDGET=160 };

typedef struct {
    const MacroWorld *plane;
    int faction;
    float coverage;
} WaterPixel;

struct AtlasWaterCache {
    const MacroWorld *world;
    uint64_t revision;
    AtlasViewport view;
    double x,z;
    float lon,lat,zoom;
    int projection,width,height,next;
    WaterPixel pixels[WATER_VIEW_ROWS*WATER_VIEW_COLS];
    WaterPixel shore[WATER_VIEW_ROWS*WATER_VIEW_COLS];
};

void qlcg_atlas_water_release(AtlasRenderer *ar) {
    free(ar->water_cache);
    ar->water_cache=NULL;
}

static uint64_t water_revision(const MacroWorld *w) {
    uint64_t revision=w->explored_count+w->jurisdiction_revision;
    if (!w->planes) return revision+w->water_claim_revision;
    for (size_t i=0;i<w->planes->count;i++) {
        const MacroWorld *plane=w->planes->items[i];
        revision+=plane->water_claim_revision+plane->explored_count+1u;
    }
    return revision;
}

static bool possible_water(const MacroWorld *w,double x,double z) {
    SurfaceMacroContext c=qlcg_macro_context(w,x,z);
    int cell=qlcg_macro_cell_at(w,x,z);
    if (w->water[c.a] || w->water[c.b] || w->water[c.c] || w->water[c.d]) return true;
    if (w->river_width && w->river_width[cell]>0) return true;
    if (qlcg_lake_overlaps_cell(w,cell)) return true;
    return w->river_archive || w->chunk_deltas || w->delta_count;
}

static WaterPixel sample_water(const AtlasRenderer *ar,const MacroWorld *w,AtlasViewport view,float x,float z,bool fine) {
    double wx,wz,lx,lz;
    if (!qlcg_atlas_screen_to_world_d(ar,w,x,z,view.x,view.y,view.w,view.h,&wx,&wz)) return (WaterPixel){0};
    const MacroWorld *plane=qlcg_infinite_resolve(w,wx,wz,&lx,&lz);
    if (!plane || !plane->opt.artificial_enabled || !plane->faction_count || !plane->water ||
        !qlcg_world_chunk_explored(plane,(int)floor(lx/CHUNK_SIZE),(int)floor(lz/CHUNK_SIZE))) return (WaterPixel){0};
    QlcgWaterTarget target;
    if (!fine) {
        LakeShoreField lake=qlcg_lake_field(plane,lx,lz);
        if (!lake.body || lake.d>=0 || lake.bed>=0) return (WaterPixel){0};
        target=(QlcgWaterTarget){.key={.kind=WATER_KIND_LAKE,.body=lake.body,
            .x=(int)floor(lx/CHUNK_SIZE),.z=(int)floor(lz/CHUNK_SIZE)},.x=lx,.z=lz};
    } else {
        if (!possible_water(plane,lx,lz) || !qlcg_water_target(plane,lx,lz,&target) ||
            target.key.kind==WATER_KIND_RIVER) return (WaterPixel){0};
    }
    int id=qlcg_water_owner(plane,&target);
    return id>=0?(WaterPixel){plane,id,1}:(WaterPixel){0};
}

static void coast_pixel(const AtlasRenderer *ar,const MacroWorld *w,struct AtlasWaterCache *cache,
                        const MacroWorld *source,double x,double z,int id,float area) {
    AtlasViewport view=cache->view;
    float sx,sy;
    if (!qlcg_atlas_world_to_screen_vis(ar,w,x,z,view.x,view.y,view.w,view.h,&sx,&sy)) return;
    int col=(int)floorf((sx-view.x)*cache->width/view.w),row=(int)floorf((sy-view.y)*cache->height/view.h);
    if ((unsigned)col>=(unsigned)cache->width || (unsigned)row>=(unsigned)cache->height) return;
    WaterPixel *pixel=cache->shore+row*cache->width+col;
    if (area>0 && (!pixel->plane || area>pixel->coverage)) {
        pixel->plane=source;
        pixel->faction=id;
    }
    pixel->coverage=qlcg_clampf(pixel->coverage+area,0,1);
}

static void coast_coverage(const AtlasRenderer *ar,const MacroWorld *w,struct AtlasWaterCache *cache) {
    AtlasViewport view=cache->view;
    float scale=calc_zoom_scale(ar,w,view.w);
    if (ar->planet_view==PLANET_VIEW_GLOBE) scale=qlcg_atlas_globe_radius(ar,view.w,view.h)*6.2831853f/w->circumference;
    float pw=view.w/cache->width,ph=view.h/cache->height;
    float coverage=(CHUNK_SIZE*scale)*(CHUNK_SIZE*scale)/(pw*ph);
    size_t worlds=w->planes?w->planes->count:1;
    double period=w->circumference+(double)w->circumference/w->columns;
    for (size_t plane=0;plane<worlds;plane++) {
        const MacroWorld *source=w->planes?w->planes->items[plane]:w;
        size_t count;
        const QlcgSeaRun *runs=qlcg_water_sea_runs(source,&count);
        double ox=((double)source->opt.plane_x-w->opt.plane_x)*period;
        double oz=((double)source->opt.plane_z-w->opt.plane_z)*period;
        if (source->opt.play_mode==PLAY_MODE_SURVIVAL) {
            int width=source->equator_chunks;
            if (width<=0) continue;
            for (size_t i=0;i<source->explored_count;i++) {
                uint64_t key=source->explored_chunks[i];
                int cx=qlcg_world_flat(source)?(int32_t)(key>>32):(int)(key%(uint64_t)width)-width/2;
                int cz=qlcg_world_flat(source)?(int32_t)key:(int)(key/(uint64_t)width)-width/4;
                QlcgWaterTarget target={.key={.kind=WATER_KIND_SEA,.x=cx,.z=cz}};
                int id=qlcg_water_owner(source,&target);
                if (id>=0) coast_pixel(ar,w,cache,source,(cx+.5)*CHUNK_SIZE+ox,(cz+.5)*CHUNK_SIZE+oz,id,coverage);
            }
            continue;
        }
        size_t overview_count=0;
        const QlcgSeaOverview *overview=NULL;
        if (count>50000 && (ar->planet_view==PLANET_VIEW_GLOBE ||
            source->opt.chunks_per_cell*CHUNK_SIZE*scale<=fminf(pw,ph)))
            overview=qlcg_water_sea_overview(source,&overview_count);
        if (overview) {
            for (size_t i=0;i<overview_count;i++) {
                const QlcgSeaOverview *p=overview+i;
                if ((unsigned)p->faction>=(unsigned)source->faction_count || !source->factions[p->faction].active) continue;
                coast_pixel(ar,w,cache,source,p->x+ox,p->z+oz,p->faction,(float)p->area*coverage);
            }
        } else {
            double bounds[4]={-INFINITY,-INFINITY,INFINITY,INFINITY};
            if (ar->planet_view!=PLANET_VIEW_GLOBE) qlcg_atlas_planar_bounds(ar,w,view.w,view.h,bounds);
            size_t lo=0,hi=count;
            while (lo<hi) {
                size_t mid=lo+(hi-lo)/2;
                if ((runs[mid].z+1.)*CHUNK_SIZE+oz<bounds[1]) lo=mid+1; else hi=mid;
            }
            for (size_t i=lo;i<count;i++) {
                const QlcgSeaRun *r=runs+i;
                double x=(r->x+r->length*.5)*CHUNK_SIZE+ox,z=(r->z+.5)*CHUNK_SIZE+oz;
                if (z>bounds[3]) break;
                if ((unsigned)r->faction>=(unsigned)source->faction_count || !source->factions[r->faction].active) continue;
                coast_pixel(ar,w,cache,source,x,z,r->faction,(float)r->length*coverage);
            }
        }
        const QlcgWaterEntry *entries=qlcg_water_entries(source,&count);
        for (size_t i=0;i<count;i++) {
            const QlcgWaterEntry *entry=entries+i;
            if (entry->target.key.kind!=WATER_KIND_SEA) continue;
            coast_pixel(ar,w,cache,source,entry->target.x+ox,entry->target.z+oz,
                entry->faction,entry->faction<0?-coverage:coverage);
        }
    }
}

void qlcg_atlas_draw_water_claims(AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,AtlasViewport view,
                                 float opacity,bool filter) {
    if (!w->opt.artificial_enabled || opacity<=0 || view.w<2 || view.h<2) return;
    if (!ar->water_cache) ar->water_cache=calloc(1,sizeof(*ar->water_cache));
    struct AtlasWaterCache *cache=ar->water_cache;
    if (!cache) return;
    uint64_t revision=water_revision(w);
    float scale=calc_zoom_scale(ar,w,view.w);
    bool fine=CHUNK_SIZE*scale>=.55f;
    if (cache->world!=w || cache->revision!=revision || view.w!=cache->view.w || view.h!=cache->view.h ||
        cache->x!=ar->cam_wx || cache->z!=ar->cam_wz || ar->zoom!=cache->zoom ||
        ar->globe_lon!=cache->lon || ar->globe_lat!=cache->lat || (int)ar->planet_view!=cache->projection) {
        cache->world=w; cache->revision=revision; cache->view=view;
        cache->x=ar->cam_wx; cache->z=ar->cam_wz; cache->lon=ar->globe_lon; cache->lat=ar->globe_lat;
        cache->zoom=ar->zoom; cache->projection=ar->planet_view; cache->next=0;
        cache->width=qlcg_clampi((int)(view.w/7),1,WATER_VIEW_COLS);
        cache->height=qlcg_clampi((int)(view.h/7),1,WATER_VIEW_ROWS);
        for (int i=0;i<cache->width*cache->height;i++) cache->pixels[i]=cache->shore[i]=(WaterPixel){0};
        if (!fine) coast_coverage(ar,w,cache);
    }
    float pw=view.w/cache->width,ph=view.h/cache->height;
    for (int i=0;i<WATER_VIEW_BUDGET && cache->next<cache->width*cache->height;i++) {
        int at=cache->next++,x=at%cache->width,z=at/cache->width;
        cache->pixels[at]=sample_water(ar,w,view,view.x+(x+.5f)*pw,view.y+(z+.5f)*ph,fine);
    }
    for (int at=0;at<cache->width*cache->height;at++) {
        WaterPixel p=cache->pixels[at];
        if (!p.plane) p=cache->shore[at];
        if (!p.plane) continue;
        const TerritoryFaction *f=p.plane->factions+p.faction;
        if (!filter) f=qlcg_polity_at_depth(p.plane,f,ar->polity_depth);
        float x=view.x+(at%cache->width)*pw,z=view.y+(at/cache->width)*ph;
        uint8_t alpha=(uint8_t)(opacity*(filter?175:106)*fminf(1,p.coverage));
        if (alpha) ui_draw_rect(ui,x,z,pw,ph,ui_rgb_hex(f->main_color,alpha));
    }
    qlcg_atlas_draw_owned_rivers(ar,w,ui,view,opacity);
}
