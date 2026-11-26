#include "world_caves_internal.h"
#include "../../core/math_util.h"
#include <math.h>

/* 沿已有洞道传递天窗光照 */
static void light_branches(QlcgCave *c,int joint,float shaft_length) {
    int parent[QLCG_CAVE_MAX_SEGS];
    float lengths[QLCG_CAVE_MAX_SEGS], distance[QLCG_CAVE_MAX_SEGS+1];
    distance[0]=INFINITY;
    for (int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        parent[i]=0;
        for (int j=i-1;j>=0;j--) {
            const QlcgCaveSegment *p=c->segs+j;
            if (s->ax==p->bx && s->az==p->bz && s->ay==p->by) {parent[i]=j+1;break;}
        }
        lengths[i]=hypotf(hypotf(s->bx-s->ax,s->bz-s->az),s->by-s->ay);
        distance[i+1]=INFINITY;
    }
    distance[joint+1]=shaft_length;
    for (int node=joint+1;node;node=parent[node-1])
        distance[parent[node-1]]=distance[node]+lengths[node-1];
    for (int i=0;i<c->seg_count;i++) {
        float from=distance[parent[i]];
        distance[i+1]=fminf(distance[i+1],from+lengths[i]);
        c->segs[i].sky_a=fmaxf(c->segs[i].sky_a,qlcg_cave_portal_light(from));
        c->segs[i].sky_b=fmaxf(c->segs[i].sky_b,qlcg_cave_portal_light(distance[i+1]));
    }
}

void qlcg_cave_add_skylight(const struct MacroWorld *w,QlcgCave *c) {
    uint32_t pick=qlcg_hash_u32(c->id^0x736b796cu);
    if (pick%5 || c->seg_count<4 || c->seg_count>=QLCG_CAVE_MAX_SEGS) return;
    for (int i=c->seg_count-1;i>=2;i--) {
        const QlcgCaveSegment *s=c->segs+i;
        float x=s->bx, z=s->bz, h, water;
        if (hypotf(x-c->portal_x[0],z-c->portal_z[0])<35) continue;
        qlcg_cave_sample_ground(w,x,z,&h,&water);
        float bottom=s->by+s->ry, rise=h-bottom;
        if (h<=fmaxf(0,water)+2 || rise<5 || rise>30 || qlcg_cave_portal_reserved(w,x,z)) continue;
        float width=1.45f+.5f*((pick>>8)&255)/255.0f;
        light_branches(c,i,rise);
        c->segs[c->seg_count++]=(QlcgCaveSegment){.ax=x,.ay=bottom,.az=z,
            .bx=x,.by=h+3,.bz=z,.rx=width*1.5f,.ry=width,.noise_amp=.12f,
            .sky_a=qlcg_cave_portal_light(rise),.sky_b=1,.portal_mask=2,
            .fissure_axis=(uint8_t)(1+(pick&7u))};
        c->portal_count=2;
        c->portal_x[1]=x; c->portal_y[1]=h; c->portal_z[1]=z; c->portal_r[1]=width*1.5f+1.5f;
        return;
    }
}
