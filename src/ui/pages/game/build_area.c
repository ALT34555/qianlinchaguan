#include "build_internal.h"
#include <stdlib.h>
#include <math.h>

bool build_set_primary_entrance(int part) {
    const QlcgLot *lot=build_lot();
    if (!lot || lot->type!=LOT_CUSTOM || part<0 || part>=lot->count ||
        !build_part_belongs(lot,build.cx,build.cz,part) || !qlcg_lot_entrance_candidate(lot->parts[part].model) || !build_contains(build.cx,build.cz)) return false;
    if (lot->parts[part].primary_entrance) return true;
    QlcgParcel r=build_active_bounds();
    int west=(int)floor(r.x/32.),north=(int)floor(r.z/32.);
    int east=(int)floor((r.x+r.width-1)/32.),south=(int)floor((r.z+r.depth-1)/32.);
    int dx=0,dz=0,selected=-1;const QlcgLot *previous=NULL;
    for(int z=north;z<=south && selected<0;z++) for(int x=west;x<=east && selected<0;x++) {
        const QlcgLot *other=qlcg_lot_at(build.world,x,z);
        for(int i=0;other && i<other->count;i++) if(other->parts[i].primary_entrance && build_part_belongs(other,x,z,i)) {
            previous=other;dx=x-build.cx;dz=z-build.cz;selected=i;break;
        }
    }
    QlcgLot next,old={0};
    if (!qlcg_lot_copy(&next,lot)) return false;
    bool cross=dx || dz;
    if (cross && !qlcg_lot_copy(&old,previous)) {free(next.parts);return false;}
    if (selected>=0) (cross?old.parts:next.parts)[selected].primary_entrance=false;
    next.parts[part].primary_entrance=true;
    int px=build.cx+dx,pz=build.cz+dz;
    BuildAction action={0};
    bool ok=build_capture(&action,build.cx,build.cz,true,false) &&
        (!cross || build_capture(&action,px,pz,true,false));
    if (ok) {
        ok=(!cross || qlcg_lot_commit(build.world,px,pz,&old)) &&
            qlcg_lot_commit(build.world,build.cx,build.cz,&next);
        if (!ok) build_discard(&action,true);
    } else build_discard(&action,false);
    free(next.parts);free(old.parts);
    if (!ok) return false;
    build_remember(action);
    build.surface.revision=build_lot()->revision;
    return true;
}
