#ifndef QLCG_DOLL_WILD_H
#define QLCG_DOLL_WILD_H

#include "doll_life.h"

typedef struct {
    const MacroWorld *world;
    const QlcgDollViewScope *scope;
    float x,z,view_sq,standby_sq,mid_sq;
    double seconds,deadline;
    QlcgDollLifeStats *stats;
} QlcgWildView;

typedef struct {
    QlcgDollRef *refs;
    size_t count,capacity;
} QlcgWildActive;

QlcgWildView qlcg_wild_view(const MacroWorld *world,const QlcgDollViewScope *scope,int cx,int cz);
bool qlcg_doll_in_frustum(const QlcgDollViewScope *scope,float wx,float wz);
bool qlcg_wild_can_found(const MacroWorld *w, const QlcgDollLifeResident *r,
                         int64_t minute, int *out_mat, int *out_food);
bool qlcg_wild_try_found(MacroWorld *w, QlcgDollLifeResident **prev_next, int64_t minute);
void qlcg_wild_update(MacroWorld *home,const QlcgWildView *view,int64_t minute,int64_t elapsed,
                      QlcgWildActive *active);
void qlcg_wild_step_visible(const QlcgWildView *view,const QlcgWildActive *active,float dt);

#endif
