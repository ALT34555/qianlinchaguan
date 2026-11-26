#include "build_internal.h"
#include <stdlib.h>

static bool bounds(int *cx,int *cz,int *width,int *depth) {
    const QlcgLot *old=qlcg_lot_at(build.world,*cx,*cz);
    if(!old || old->type!=LOT_CUSTOM) return false;
    *cx-=old->offset_x;*cz-=old->offset_z;
    *width=old->extra_x+1;*depth=old->extra_z+1;
    return true;
}
bool build_area_available(int cx,int cz,int width,int depth) {
    int old_w=1,old_d=1;
    bounds(&cx,&cz,&old_w,&old_d);
    if(width<1 || width>LOT_MAX_SIDE || depth<1 || depth>LOT_MAX_SIDE) return false;
    /* 缩放前校验新增及移出的区块。 */
    for(int z=0;z<depth || z<old_d;z++) for(int x=0;x<width || x<old_w;x++) {
        if((x>=width || z>=depth) && (x>=old_w || z>=old_d)) continue;
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(build.world,cx+x,cz+z,&t) || t.faction!=build.faction ||
           t.type==QLCG_FLAG_CHUNK || build_flag_target(cx+x,cz+z)) return false;
        const QlcgLot *old=qlcg_lot_local(t.owner,t.cx,t.cz);
        if(old && (old->extra_x || old->extra_z) &&
           (old->offset_x!=x || old->offset_z!=z || old->extra_x+1!=old_w || old->extra_z+1!=old_d)) return false;
    }
    return true;
}
bool build_resize(int cx,int cz,int width,int depth) {
    if(!build_area_available(cx,cz,width,depth)) {
        snprintf(build.message,sizeof(build.message),"用地须完全位于己方领地，且不能重叠其他多区块用地");return false;
    }
    int old_w=1,old_d=1;
    bool existing=bounds(&cx,&cz,&old_w,&old_d);
    if(existing && width==old_w && depth==old_d) return true;
    BuildAction a={0};
    for(int z=0;z<old_d || z<depth;z++) for(int x=0;x<old_w || x<width;x++) {
        bool member=x<width && z<depth;
        if(!member && (x>=old_w || z>=old_d)) continue;
        if(!build_capture(&a,cx+x,cz+z,true,false)) {build_discard(&a,false);return false;}
    }
    for(int i=0;i<a.count;i++) {
        BuildTile *tile=a.tiles+i;
        int x=tile->cx-cx,z=tile->cz-cz;
        const QlcgLot *old=tile->saved?&tile->saved->lot:NULL;
        QlcgLot next=old?*old:(QlcgLot){0};
        next.type=LOT_CUSTOM;
        if(x<width && z<depth) {
            next.offset_x=x;next.offset_z=z;next.extra_x=width-1;next.extra_z=depth-1;
        } else next.offset_x=next.offset_z=next.extra_x=next.extra_z=0;
        if(existing && (width<old_w || depth<old_d)) for(int k=0;k<next.count;k++) {
            if(!qlcg_lot_fits(&next,next.parts+k)) {
                snprintf(build.message,sizeof(build.message),"缩小前请先移动跨越新边界的建筑");
                build_discard(&a,true);return false;
            }
        }
        if(!qlcg_lot_commit(build.world,tile->cx,tile->cz,&next)) {build_discard(&a,true);return false;}
    }
    build.cx=cx;build.cz=cz;
    build_remember(a);
    build.message[0]=0;return true;
}
