#include "terrain_caves.h"
#include "systems/world/caves/world_caves.h"
#include "core/math_util.h"
#include <math.h>

/* 比较洞段与穿过洞口的视线 */
static bool visible_through_portal(const QlcgCave *c,int p,float x,float y,float z) {
    float px=c->portal_x[p], py=c->portal_y[p], pz=c->portal_z[p];
    float dx=px-x, dy=py-y, dz=pz-z;
    float length=sqrtf(dx*dx+dy*dy+dz*dz), aperture=c->portal_r[p];
    float bx=fmaxf(0,fabsf(px)-16), bz=fmaxf(0,fabsf(pz)-16);
    if (bx*bx+bz*bz<(aperture+4)*(aperture+4)) return true;
    for (int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        float vx=s->bx-s->ax, vz=s->bz-s->az;
        float t=qlcg_clampf(-(s->ax*vx+s->az*vz)/fmaxf(.01f,vx*vx+vz*vz),0,1);
        float sx=s->ax+t*vx, sz=s->az+t*vz;
        if (fabsf(sx)>17+s->rx || fabsf(sz)>17+s->rx) continue;
        float ax=sx-px, ay=qlcg_lerpf(s->ay,s->by,t)+(s->fissure_axis?0:s->ry)-py, az=sz-pz;
        float reach=length>1?(ax*dx+ay*dy+az*dz)/length:0;
        if (length<aperture+6 || (length<28 && ax*ax+ay*ay+az*az<40*40)) return true;
        if (reach<0) continue;
        float tolerance=s->rx+3+aperture*(1+reach/length);
        if (ax*ax+ay*ay+az*az-reach*reach<=tolerance*tolerance) return true;
    }
    return false;
}

bool qlcg_terrain_cave_visible(const RegionData *chunk,float x,float y,float z,bool underground) {
    const QlcgChunkCaves *cc=chunk->caves;
    if (!cc) return false;
    if (cc->has_cutout) return true;
    if (underground && fabsf(x)<64 && fabsf(z)<64 && y>cc->min_y-8 && y<cc->max_y+8) return true;
    if (cc->buried_only) return false;
    for (int i=0;i<cc->count;i++) {
        const QlcgCave *c=cc->caves+i;
        if (c->kind==CAVE_KIND_HAND_EDIT && fabsf(x)<80 && fabsf(z)<80 && y<c->max_y+12) return true;
        for (int p=0;p<c->portal_count;p++) if (visible_through_portal(c,p,x,y,z)) return true;
    }
    return false;
}
