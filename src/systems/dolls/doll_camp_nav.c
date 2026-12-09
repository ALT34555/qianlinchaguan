#include "doll_affordance.h"
#include "doll_life.h"
#include "systems/world/world_coords.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

void qlcg_camp_nav_clear_usage(QlcgCampNavCache *nav) {
    if (!nav) return;
    if (++nav->usage_epoch==0) {
        for (int i=0;i<nav->slot_count;i++) {
            nav->slots[i].used=0;nav->slots[i].usage_epoch=0;
        }
    }
}

static int slot_used(const QlcgCampNavCache *nav,const QlcgAffordance *s) {
    return nav->usage_epoch==s->usage_epoch?s->used:0;
}

bool qlcg_camp_nav_mark_used(QlcgCampNavCache *nav, int slot_idx, uint32_t owner_id) {
    if (!nav || slot_idx < 0 || slot_idx >= nav->slot_count) return false;
    QlcgAffordance *s=nav->slots+slot_idx;
    int used=slot_used(nav,s);
    for (int i=0;i<used;i++) if (s->owners[i]==owner_id) return true;
    if (used>=s->capacity || used>=(int)(sizeof(s->owners)/sizeof(*s->owners))) return false;
    s->usage_epoch=nav->usage_epoch;s->used=(uint8_t)(used+1);s->owners[used]=owner_id;
    return true;
}

void qlcg_camp_nav_release_slot(QlcgCampNavCache *nav,int slot_idx,uint32_t owner_id) {
    if (!nav || slot_idx<0 || slot_idx>=nav->slot_count) return;
    QlcgAffordance *s=nav->slots+slot_idx;
    for (int i=0;i<slot_used(nav,s);i++) if (s->owners[i]==owner_id) {
        s->owners[i]=s->owners[--s->used];
        return;
    }
}

static bool slot_allowed(const QlcgCampNavCache *nav,const QlcgAffordance *s,
                         QlcgAffordanceKind kind,bool named,uint32_t self_id) {
    if (s->kind != kind) return false;
    if (s->perm == AFF_PERM_NAMED_ONLY && !named) return false;
    int used=slot_used(nav,s);
    if (used<s->capacity) return true;
    for (int i=0;self_id && i<used;i++) if (s->owners[i]==self_id) return true;
    return false;
}

int qlcg_camp_seat_at(const QlcgCampNavCache *nav,float x,float z,float radius) {
    if (!nav) return -1;
    int best=-1;
    float distance=radius*radius;
    for (int i=0;i<nav->slot_count;i++) {
        const QlcgAffordance *s=nav->slots+i;
        if (s->kind!=AFF_SEAT_SOCKET && s->kind!=AFF_SEAT_FREE) continue;
        float dx=s->x-x,dz=s->z-z,d2=dx*dx+dz*dz;
        if (d2<distance) {best=i;distance=d2;}
    }
    return best;
}

int qlcg_camp_workbench_at(const QlcgCampNavCache *nav,float x,float z,float radius) {
    if(!nav || !nav->workbench_count) return -1;
    int best=-1;
    float distance=radius*radius;
    for(int i=0;i<nav->slot_count;i++){
        const QlcgAffordance *slot=nav->slots+i;
        if(slot->kind!=AFF_WORKBENCH || !slot->capacity) continue;
        float dx=slot->x-x,dz=slot->z-z,d2=dx*dx+dz*dz;
        if(d2<distance){best=i;distance=d2;}
    }
    return best;
}

static int nearest_chunk_pt(const QlcgCampNavCache *nav,float x,float z) {
    int best=-1;
    float best_d2=1e18f;
    for (int i=0;i<nav->chunk_count;i++) {
        float dx=nav->chunks[i].center_x-x,dz=nav->chunks[i].center_z-z,d2=dx*dx+dz*dz;
        if (d2<best_d2) {
            best_d2=d2;
            best=i;
        }
    }
    return best;
}

static int find_slot(const QlcgCampNavCache *nav, QlcgAffordanceKind kind, int part, bool named,
                        float from_x, float from_z, uint32_t self_id,
                        float avoid_x, float avoid_z) {
    if (!nav || !nav->slot_count) return -1;
    int home_ci=nearest_chunk_pt(nav,from_x,from_z);
    int start=home_ci>=0?nav->chunks[home_ci].slot_start:0;
    int end=home_ci>=0?start+nav->chunks[home_ci].slot_count:0;
    int ranges[][2]={{start,end},{0,start},{end,nav->slot_count}};
    int best = -1;
    float best_d2 = 1e18f;
    for (int range=0;range<3;range++) {
        for (int i=ranges[range][0];i<ranges[range][1];i++) {
            const QlcgAffordance *s = nav->slots + i;
            if ((part>=0 && s->part_idx!=part) || !slot_allowed(nav,s,kind,named,self_id)) continue;
            float ax=s->x-avoid_x,az=s->z-avoid_z;
            if (ax*ax+az*az<.0625f) continue;
            float dx=s->entry_x-from_x,dz=s->entry_z-from_z,d2=dx*dx+dz*dz;
            if (d2<best_d2) {
                best_d2=d2;
                best = i;
            }
        }
        if (!range && best>=0) return best;
    }
    return best;
}

int qlcg_camp_find_slot(const QlcgCampNavCache *nav,QlcgAffordanceKind kind,bool named,
                        float from_x,float from_z,uint32_t self_id,float avoid_x,float avoid_z) {
    return find_slot(nav,kind,-1,named,from_x,from_z,self_id,avoid_x,avoid_z);
}

int qlcg_camp_find_field_work(const QlcgCampNavCache *nav,int plot,float x,float z,uint32_t self_id) {
    return find_slot(nav,AFF_FIELD_WORK,plot,true,x,z,self_id,1e6f,1e6f);
}

int qlcg_camp_find_seat(const QlcgCampNavCache *nav, bool named,
                        float from_x, float from_z, uint32_t self_id) {
    if (!named) return qlcg_camp_find_slot(nav, AFF_SEAT_SOCKET, false, from_x, from_z, self_id, 1e6f, 1e6f);
    if (!nav || !nav->slot_count) return -1;
    int home_ci=nearest_chunk_pt(nav,from_x,from_z);
    int start=home_ci>=0?nav->chunks[home_ci].slot_start:0;
    int end=home_ci>=0?start+nav->chunks[home_ci].slot_count:0;
    int ranges[][2]={{start,end},{0,start},{end,nav->slot_count}};
    int best_sock=-1,best_free=-1;
    float sock_d2=1e18f,free_d2=1e18f;
    for (int range=0;range<3;range++) {
        for (int i=ranges[range][0];i<ranges[range][1];i++) {
            const QlcgAffordance *s=nav->slots+i;
            if (s->kind==AFF_SEAT_SOCKET && slot_allowed(nav,s,AFF_SEAT_SOCKET,true,self_id)) {
                float dx=s->entry_x-from_x,dz=s->entry_z-from_z,d2=dx*dx+dz*dz;
                if (d2<sock_d2) {sock_d2=d2;best_sock=i;}
            } else if (best_sock<0 && s->kind==AFF_SEAT_FREE && slot_allowed(nav,s,AFF_SEAT_FREE,true,self_id)) {
                float dx=s->entry_x-from_x,dz=s->entry_z-from_z,d2=dx*dx+dz*dz;
                if (d2<free_d2) {free_d2=d2;best_free=i;}
            }
        }
        if (!range && best_sock>=0) return best_sock;
    }
    return best_sock>=0?best_sock:best_free;
}

QlcgCampHome qlcg_camp_home_address(const QlcgCampNavCache *nav,int slot) {
    const QlcgAffordance *s=nav->slots+slot;
    if (s->home_part_idx==QLCG_CUSTOM_HOME_PART) {
        const QlcgNavChunk *anchor=nav->chunks+s->custom_home_chunk;
        return (QlcgCampHome){anchor->cx,anchor->cz,QLCG_CUSTOM_HOME_PART};
    }
    return (QlcgCampHome){s->cx,s->cz,(uint16_t)s->home_part_idx};
}

int qlcg_camp_home_at(const QlcgCampNavCache *nav,QlcgCampHome home) {
    int chunk=nav?qlcg_camp_nav_find_chunk(nav,home.cx,home.cz):-1;
    if (chunk<0) return -1;
    const QlcgNavChunk *area=nav->chunks+chunk;
    if (home.part==QLCG_CUSTOM_HOME_PART) return area->custom_home_slot-1;
    for (int i=area->slot_start;i<area->slot_start+area->slot_count;i++)
        if (nav->slots[i].kind==AFF_RABBIT_HOLE && nav->slots[i].home_part_idx==home.part) return i;
    return -1;
}

void qlcg_camp_bind_home(const QlcgCampNavCache *nav,int slot,QlcgDollLifeResident *r) {
    QlcgCampHome home=qlcg_camp_home_address(nav,slot);
    r->home_slot=slot;
    r->home_bound=true;
    r->home_cx=home.cx;r->home_cz=home.cz;r->home_part=home.part;
}

static bool home_bound_to(const QlcgDollLifeResident *r,QlcgCampHome home) {
    return r->home_bound && r->home_cx==home.cx && r->home_cz==home.cz && r->home_part==home.part;
}

int qlcg_camp_resolve_home(const QlcgCampNavCache *nav, const QlcgDollLifeCamp *camp,
                           QlcgDollLifeResident *r) {
    if (!nav || !r) return -1;
    bool is_named = qlcg_doll_named(r);
    if (is_named && r->home_bound) {
        if (r->home_slot>=0 && r->home_slot<nav->slot_count) {
            if (nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE &&
                home_bound_to(r,qlcg_camp_home_address(nav,r->home_slot)))
                return r->home_slot;
        }
        int slot=qlcg_camp_home_at(nav,(QlcgCampHome){r->home_cx,r->home_cz,r->home_part});
        if (slot>=0) return r->home_slot=slot;
        r->home_bound = false;
    }
    if (is_named && camp) {
        QlcgCampHome claimed_homes[QLCG_LIFE_RESIDENTS];
        int claimed_count = 0;
        for (uint32_t slots = camp->active_slots; slots; slots &= slots - 1) {
            const QlcgDollLifeResident *o = camp->residents + qlcg_ctz32(slots);
            if (o->id != r->id && o->home_bound)
                claimed_homes[claimed_count++] = (QlcgCampHome){o->home_cx, o->home_cz, o->home_part};
        }
        int best_free = -1, best_any = -1;
        float df2 = 1e18f, da2 = 1e18f;
        for (int i = 0; i < nav->slot_count; i++) {
            const QlcgAffordance *s = nav->slots + i;
            if (s->kind != AFF_RABBIT_HOLE) continue;
            float dx=s->entry_x-r->x,dz=s->entry_z-r->z,d2=dx*dx+dz*dz;
            if (d2 >= df2 && d2 >= da2) continue;
            bool claimed = false;
            if (claimed_count) {
                QlcgCampHome home=qlcg_camp_home_address(nav,i);
                for (int k = 0; k < claimed_count; k++) {
                    if (claimed_homes[k].cx == home.cx && claimed_homes[k].cz == home.cz &&
                        claimed_homes[k].part == home.part) {
                        claimed = true;
                        break;
                    }
                }
            }
            if (!claimed && d2 < df2) {
                df2 = d2;
                best_free = i;
            }
            if (d2 < da2) {
                da2 = d2;
                best_any = i;
            }
        }
        int pick = best_free >= 0 ? best_free : best_any;
        if (pick>=0) qlcg_camp_bind_home(nav,pick,r);
        else r->home_slot=-1;
        return pick;
    }
    if (r->indoor && r->home_slot>=0 && r->home_slot<nav->slot_count &&
        slot_allowed(nav,nav->slots+r->home_slot,AFF_RABBIT_HOLE,false,r->id)) return r->home_slot;
    r->home_slot=qlcg_camp_find_slot(nav,AFF_RABBIT_HOLE,false,r->x,r->z,r->id,1e6f,1e6f);
    return r->home_slot;
}

int qlcg_camp_nav_obstacles_near(const QlcgCampNavCache *nav, float x, float z,
                                 float radius, QlcgWatchObstacle *out, int cap) {
    if (!nav || !out || cap <= 0) return 0;
    int n = 0;
    for (int ci=0;ci<nav->chunk_count;ci++) {
        const QlcgNavChunk *area=nav->chunks+ci;
        if (!area->obs_count || fabsf(area->center_x-x)>radius+area->obs_extent_x ||
            fabsf(area->center_z-z)>radius+area->obs_extent_z) continue;
        for (int i=area->obs_start;i<area->obs_start+area->obs_count;i++) {
            const QlcgNavObstacle *o=nav->obstacles+i;
            float dx=o->x-x,dz=o->z-z,c=o->cos_yaw,s=o->sin_yaw;
            if(fabsf(dx*c+dz*s)>radius+o->half_x || fabsf(-dx*s+dz*c)>radius+o->half_z) continue;
            int index=n;
            if(n<cap) n++;
            else {
                float farthest=dx*dx+dz*dz;
                for(int k=0;k<n;k++) {
                    float rx=out[k].x-x,rz=out[k].z-z,d=rx*rx+rz*rz;
                    if(d>farthest) {farthest=d;index=k;}
                }
                if(index==n) continue;
            }
            out[index]=(QlcgWatchObstacle){o->x,o->z,o->half_x,o->half_z,o->yaw,o->cos_yaw,o->sin_yaw};
        }
    }
    return n;
}

struct QlcgNavRouteStep {
    float cost,estimate;
    int parent,portal,chain;
    bool closed;
};

int qlcg_camp_nav_route(QlcgCampNavCache *nav, float sx, float sz,
                        float gx, float gz, float out_x[], float out_z[], int max_pts) {
    if (!out_x || !out_z || max_pts <= 0) return 0;
    if (!nav || nav->chunk_count <= 1 || max_pts == 1) {
        out_x[0] = gx;
        out_z[0] = gz;
        return 1;
    }
    int sc = nearest_chunk_pt(nav, sx, sz), gc = nearest_chunk_pt(nav, gx, gz);
    if (sc < 0 || gc < 0 || sc == gc) {
        out_x[0] = gx;
        out_z[0] = gz;
        return 1;
    }
    int n = nav->chunk_count;
    if (!nav->route_steps) nav->route_steps=malloc((size_t)n*sizeof(*nav->route_steps));
    struct QlcgNavRouteStep *nodes=nav->route_steps;
    int out_n = 0;
    if (!nodes) goto done;
    for (int i=0;i<n;i++) nodes[i]=(struct QlcgNavRouteStep){.cost=INFINITY,.estimate=INFINITY,.parent=-1,.portal=-1};
    nodes[sc].cost=0;
    nodes[sc].estimate=hypotf(nav->chunks[gc].center_x-nav->chunks[sc].center_x,
                              nav->chunks[gc].center_z-nav->chunks[sc].center_z);
    for (int step = 0; step < n; step++) {
        int cur = -1;
        float bf = INFINITY;
        for (int i = 0; i < n; i++) {
            if (!nodes[i].closed && nodes[i].estimate<bf) {
                bf=nodes[i].estimate;
                cur = i;
            }
        }
        if (cur < 0 || cur == gc) break;
        nodes[cur].closed=true;
        const QlcgNavChunk *nc = nav->chunks + cur;
        for (int p = 0; p < nc->portal_count; p++) {
            const QlcgNavPortal *pt = nav->portals + nc->portal_start + p;
            int nb = pt->to_chunk;
            if (nodes[nb].closed) continue;
            float cost=nodes[cur].cost+pt->step_cost;
            if (cost<nodes[nb].cost) {
                nodes[nb].cost=cost;
                nodes[nb].estimate=cost+hypotf(nav->chunks[gc].center_x-nav->chunks[nb].center_x,
                                               nav->chunks[gc].center_z-nav->chunks[nb].center_z);
                nodes[nb].parent=cur;nodes[nb].portal=nc->portal_start+p;
            }
        }
    }
    if (nodes[gc].parent>=0) {
        int len = 0;
        for (int at=gc;at!=sc && at>=0 && len<n;at=nodes[at].parent)
            nodes[len++].chain=nodes[at].portal;
        int keep = len < max_pts - 1 ? len : max_pts - 1;
        for (int k = 0; k < keep; k++) {
            int idx = len - 1 - (k * len) / keep;
            const QlcgNavPortal *pt=nav->portals+nodes[idx].chain;
            out_x[out_n] = pt->x;
            out_z[out_n] = pt->z;
            out_n++;
        }
    }
done:
    out_x[out_n] = gx;
    out_z[out_n] = gz;
    return out_n + 1;
}

bool qlcg_camp_seat_occupied(const MacroWorld *w, const TerritoryFaction *f,
                             float camp_rel_x, float camp_rel_z) {
    const QlcgDollLifeCamp *camp = qlcg_doll_life_camp(w, f);
    if (!camp || !camp->nav) return false;
    const QlcgCampNavCache *nav = camp->nav;
    for (int i = 0; i < nav->slot_count; i++) {
        const QlcgAffordance *s = nav->slots + i;
        if (s->kind != AFF_SEAT_SOCKET && s->kind != AFF_SEAT_FREE) continue;
        if (slot_used(nav,s)>0 && qlcg_dist_within(s->x-camp_rel_x,s->z-camp_rel_z,.35f,false))
            return true;
    }
    for (int i = 0; i < QLCG_LIFE_RESIDENTS; i++) {
        if (!(camp->active_slots & (1u << i))) continue;
        const QlcgDollLifeResident *r = camp->residents + i;
        if (!r->placed && r->seat_slot >= 0 && r->task == DOLL_LIFE_TEA && !r->moving &&
            qlcg_dist_within(r->x-camp_rel_x,r->z-camp_rel_z,.35f,false))
            return true;
    }
    return false;
}
