#include "surface_foundation.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/settlement/world_settlement.h"
#include "core/math_util.h"
#include <math.h>

static bool plot_bounds(const MacroWorld *w,int cx,int cz,QlcgFoundation *plot) {
    const QlcgLot *lot=qlcg_lot_scene_at(w,cx,cz);
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    if (lot && lot->type!=LOT_PRESET && lot->type!=LOT_FLAG && !lot->natural_camp) return false;
    const QlcgSettlementPart *parts=lot?lot->parts:generated;
    int count=lot?lot->count:qlcg_settlement_layout(qlcg_settlement_chunk(w,cx,cz),generated);
    float x0=INFINITY,z0=INFINITY,x1=-INFINITY,z1=-INFINITY;
    for (int i=0;i<count;i++) {
        const QlcgSettlementPart *p=parts+i;
        if (p->parent>=0) continue;
        const QlcgBuildingModel *m=qlcg_lot_model(p->model);
        if (!m || (m->kind!=QLCG_BUILDING_ROOM && m->kind!=QLCG_BUILDING_YARD)) continue;
        float hx=(float)fmax(m->plot_size[0]*.5,fmax(-m->bounds_min[0],m->bounds_max[0]))*p->scale;
        float hz=(float)fmax(m->plot_size[2]*.5,fmax(-m->bounds_min[2],m->bounds_max[2]))*p->scale;
        float c=fabsf(cosf(p->yaw)),s=fabsf(sinf(p->yaw));
        float rx=fmaxf(c*hx+s*hz,QLCG_SETTLEMENT_SLOPE_STEP);
        float rz=fmaxf(s*hx+c*hz,QLCG_SETTLEMENT_SLOPE_STEP);
        x0=fminf(x0,p->x-rx);x1=fmaxf(x1,p->x+rx);
        z0=fminf(z0,p->z-rz);z1=fmaxf(z1,p->z+rz);
    }
    if (x0>x1) return false;
    /* 向外对齐网格，忽略直角旋转尾差 */
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
    plot->x0=x+floorf((x0+.0001f)/TERRAIN_GRID)*TERRAIN_GRID;
    plot->z0=z+floorf((z0+.0001f)/TERRAIN_GRID)*TERRAIN_GRID;
    plot->x1=x+ceilf((x1-.0001f)/TERRAIN_GRID)*TERRAIN_GRID;
    plot->z1=z+ceilf((z1-.0001f)/TERRAIN_GRID)*TERRAIN_GRID;
    float short_side=fminf(plot->x1-plot->x0,plot->z1-plot->z0);
    float blend_cells=ceilf(short_side/(4*TERRAIN_GRID));
    plot->blend=qlcg_clampf(blend_cells*TERRAIN_GRID,2*TERRAIN_GRID,QLCG_FOUNDATION_MAX_BLEND);
    return true;
}

typedef struct {
    double x0,z0,x1,z1;
    float lip;
} PlotEntrances;

static void lowest_entrance(const QlcgCave *c,void *context) {
    PlotEntrances *box=context;
    for (int i=0;i<c->portal_count;i++) {
        if (c->portal_x[i]>=box->x0 && c->portal_x[i]<=box->x1 &&
            c->portal_z[i]>=box->z0 && c->portal_z[i]<=box->z1)
            box->lip=fminf(box->lip,c->portal_y[i]);
    }
}

static float plot_level(const MacroWorld *w,const QlcgFoundation *p) {
    float heights[5];
    float xmid=(p->x0+p->x1)*.5f,zmid=(p->z0+p->z1)*.5f;
    const float points[][2]={{xmid,zmid},{p->x0,p->z0},{p->x1,p->z0},{p->x0,p->z1},{p->x1,p->z1}};
    int count=0;
    for (int i=0;i<5;i++) {
        float h=qlcg_surface_before_foundations(w,points[i][0],points[i][1]);
        if (!isfinite(h)) continue;
        int j=count++;
        while (j>0 && heights[j-1]>h) {heights[j]=heights[j-1];j--;}
        heights[j]=h;
    }
    if (!count) return NAN;
    float level=(heights[(count-1)/2]+heights[count/2])*.5f;
    double lx=xmid,lz=zmid;
    const MacroWorld *owner=qlcg_world_flat(w)?qlcg_infinite_resolve(w,xmid,zmid,&lx,&lz):w;
    if (owner && owner->opt.cave_generation && owner->cave_geology) {
        /* 洞口上方最多填一格 */
        double dx=lx-xmid,dz=lz-zmid;
        PlotEntrances box={p->x0+dx,p->z0+dz,p->x1+dx,p->z1+dz,INFINITY};
        qlcg_cave_visit(owner,box.x0,box.z0,box.x1,box.z1,false,lowest_entrance,&box);
        if (isfinite(box.lip)) level=qlcg_clampf(level,box.lip,box.lip+TERRAIN_GRID);
    }
    return level;
}

uint64_t qlcg_foundations_collect(const MacroWorld *w,float x,float z,bool whole_chunk,QlcgFoundations *out) {
    if (out) out->count=0;
    if (!w->opt.artificial_enabled || (!w->faction_count && !w->lots && !w->caravan_sites && !w->planes)) return 0;
    float half=whole_chunk?CHUNK_SIZE*.5f+TERRAIN_GRID:0;
    float reach=half+QLCG_FOUNDATION_MAX_BLEND;
    int cx0=(int)floorf((x-reach)/CHUNK_SIZE),cx1=(int)floorf((x+reach)/CHUNK_SIZE);
    int cz0=(int)floorf((z-reach)/CHUNK_SIZE),cz1=(int)floorf((z+reach)/CHUNK_SIZE);
    uint64_t key=0;
    for (int cz=cz0;cz<=cz1;cz++) for (int cx=cx0;cx<=cx1;cx++) {
        QlcgFoundation p={0};
        if (!plot_bounds(w,cx,cz,&p) || x+half<=p.x0-p.blend || x-half>=p.x1+p.blend ||
            z+half<=p.z0-p.blend || z-half>=p.z1+p.blend) continue;
        if (whole_chunk) {
            const float shape[]={p.x0,p.z0,p.x1,p.z1,p.blend};
            const unsigned char *bytes=(const unsigned char *)shape;
            for (size_t i=0;i<sizeof(shape);i++) key=(key^bytes[i])*1099511628211ull;
        }
        if (out) {
            p.level=plot_level(w,&p);
            if (isfinite(p.level)) out->plots[out->count++]=p;
        }
    }
    return key;
}

float qlcg_foundations_height(const QlcgFoundations *sites,float x,float z,float ground) {
    double offset=0,weights=1,levels=0;
    int cores=0;
    for (int i=0;i<sites->count;i++) {
        const QlcgFoundation *p=sites->plots+i;
        float dx=fmaxf(p->x0-x,x-p->x1),dz=fmaxf(p->z0-z,z-p->z1);
        float distance=fmaxf(dx,dz);
        if (distance>=p->blend) continue;
        float t=qlcg_smoothf(0,p->blend,distance);
        if (t==0) {levels+=p->level;cores++;continue;}
        /* 交叠坡带连续混合，平台优先 */
        double weight=(1.0-t)/t;
        offset+=weight*(p->level-ground);
        weights+=weight;
    }
    return cores?(float)(levels/cores):(float)(ground+offset/weights);
}
