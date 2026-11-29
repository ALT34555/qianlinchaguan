#include "build_internal.h"
#include "systems/world/model/plant_material.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QlcgParcel build_parcel_at(int cx,int cz,float x,float z) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    const QlcgParcel *p=qlcg_parcel_at(lot,x,z);
    if(p) return qlcg_parcel_world(*p,cx,cz);
    if(!lot) {
        int farm=qlcg_civ_farm_chunk_type(build.world,cx,cz);
        return farm?(QlcgParcel){cx*32,cz*32,32,32,farm}:(QlcgParcel){0};
    }
    if(lot->parcel_count || lot->type==LOT_LAND || lot->type==LOT_FLAG) return (QlcgParcel){0};
    return (QlcgParcel){(cx-lot->offset_x)*32,(cz-lot->offset_z)*32,(1+lot->extra_x)*32,(1+lot->extra_z)*32,lot->type};
}
bool build_parcel_selected(void) {
    if(!build.parcel.width) return false;
    int cx=(int)floor(build.parcel.x/32.),cz=(int)floor(build.parcel.z/32.);
    QlcgParcel local=qlcg_parcel_local(build.parcel,cx,cz);
    return qlcg_parcel_equal(build.parcel,build_parcel_at(cx,cz,(float)local.x+.5f,(float)local.z+.5f));
}
QlcgParcel build_active_bounds(void) {
    if(build.parcel.width) return build.parcel;
    const QlcgLot *l=build_lot();
    return (QlcgParcel){(build.cx-(l?l->offset_x:0))*32,(build.cz-(l?l->offset_z:0))*32,
        32*(l?l->extra_x+1:1),32*(l?l->extra_z+1:1),l?l->type:LOT_LAND};
}
bool build_parcel_hit(int cx,int cz,float x,float z) {
    return build_contains(cx,cz) && (!build.parcel.width ||
        qlcg_parcel_contains(qlcg_parcel_local(build.parcel,cx,cz),x,z));
}
bool build_part_belongs(const QlcgLot *lot,int cx,int cz,int index) {
    if(!lot || index<0 || index>=lot->count) return false;
    const QlcgSettlementPart *p=lot->parts+index;
    while(p->parent>=0) p=lot->parts+p->parent;
    return !build.parcel.width || qlcg_parcel_contains(qlcg_parcel_local(build.parcel,cx,cz),p->x,p->z);
}
QlcgParcel build_footprint(double wx,double wz) {
    int w=build.lot_type==LOT_CUSTOM?build.width:32,d=build.lot_type==LOT_CUSTOM?build.depth:32;
    return (QlcgParcel){(int)floor(wx-w*.5+.5),(int)floor(wz-d*.5+.5),w,d,build.lot_type};
}
bool build_parcel_check(QlcgParcel rect,const QlcgParcel *old) {
    QlcgParcel flag={build.flag_move.cx*32,build.flag_move.cz*32,32,32};
    return (!build.flag_move.pending || !qlcg_parcel_intersects(rect,flag)) &&
        qlcg_parcel_available(build.world,build.faction,rect,old);
}
static bool inside_old(const QlcgLot *lot,int index,QlcgParcel old) {
    while(lot->parts[index].parent>=0) index=lot->parts[index].parent;
    return qlcg_parcel_contains(old,lot->parts[index].x,lot->parts[index].z);
}
static bool write_cell(BuildTile *t,QlcgParcel r,const QlcgParcel *before,const QlcgLot *prefab,const char *crop) {
    QlcgParcel cell={-16,-16,32,32},local=qlcg_parcel_local(r,t->cx,t->cz);
    bool adding=r.width && qlcg_parcel_intersects(cell,local);
    QlcgLot lot={.type=LOT_CUSTOM};
    if(t->saved && !qlcg_lot_copy(&lot,&t->saved->lot)) return false;
    if(before) {
        QlcgParcel old=qlcg_parcel_local(*before,t->cx,t->cz);
        for(int k=lot.count-1;k>=0;k--) if(inside_old(&lot,k,old)) {
            if(!r.width || r.type!=LOT_CUSTOM) qlcg_lot_remove(&lot,k);
            else if(!qlcg_lot_fits_rect(&lot,lot.parts+k,local)) {free(lot.parts);return false;}
        }
        for(unsigned i=0;i<lot.parcel_count;i++) if(qlcg_parcel_equal(lot.parcels[i],old)) {
            lot.parcels[i]=lot.parcels[--lot.parcel_count];break;
        }
        if(qlcg_chunk_is_farm(old.type) && old.x+16>=-16 && old.x+16<16 && old.z+16>=-16 && old.z+16<16) {
            lot.crop[0]=0;lot.farm_sown=lot.farm_frozen=false;
        }
    }
    lot.extra_x=lot.extra_z=lot.offset_x=lot.offset_z=0;
    if(adding) {
        if(lot.parcel_count>=QLCG_PARCELS_PER_CELL) {free(lot.parts);return false;}
        lot.parcels[lot.parcel_count++]=local;
    }
    const QlcgParcel *main=qlcg_parcel_main(&lot);
    bool custom=false;
    for(unsigned i=0;i<lot.parcel_count;i++) if(lot.parcels[i].type==LOT_CUSTOM) custom=true;
    lot.type=custom || !main?LOT_CUSTOM:main->type;
    if(!lot.parcel_count) lot.type=LOT_LAND;
    if(main && adding && qlcg_parcel_equal(*main,local)) {
        lot.turn=(int)(build.angle/90)%4;
        if(crop) snprintf(lot.crop,sizeof(lot.crop),"%s",crop);
        if(prefab) {
            int start=lot.count;
            QlcgSettlementPart *parts=realloc(lot.parts,(size_t)(start+prefab->count)*sizeof(*parts));
            if(!parts && prefab->count) {free(lot.parts);return false;}
            lot.parts=parts;lot.pack=prefab->pack;lot.seed=prefab->seed;
            for(int j=0;j<prefab->count;j++) {
                QlcgSettlementPart part=prefab->parts[j];
                if(part.parent>=0) part.parent+=start;
                part.x+=local.x+16;part.z+=local.z+16;part.planned=true;lot.parts[lot.count++]=part;
            }
        }
    }
    bool ok=qlcg_lot_commit(build.world,t->cx,t->cz,&lot);
    free(lot.parts);return ok;
}
bool build_parcel_change(QlcgParcel r,const QlcgParcel *before) {
    QlcgParcel previous=before?*before:(QlcgParcel){0};
    if(before) before=&previous;
    if((r.width && !build_parcel_check(r,before)) || (!r.width && !before)) return false;
    if(before && r.type==LOT_CUSTOM && qlcg_parcel_equal(r,*before)) {build.parcel=r;return true;}
    QlcgLot prefab={0};const char *crop=NULL;
    if(r.type==LOT_PRESET) {
        if(!qlcg_lot_style_available(build.pack,build.faction->level) ||
           !qlcg_lot_preset(&prefab,build.pack,build.seed,(int)(build.angle/90)%4)) return false;
    } else if(qlcg_chunk_is_farm(r.type)) {
        const QlcgCropType *c=build.crop>=0?qlcg_crop_type_at(build.crop):NULL;
        crop=c?c->id:build.crop<0?qlcg_plant_species_id(-1-build.crop):NULL;
        if(!crop) return false;
    }
    BuildAction a={.changes_parcel=true,.selection=build.parcel,.cx=build.cx,.cz=build.cz};bool ok=true;
    QlcgParcel bounds=r.width?r:*before;
    if(before) {
        int end_x=fmax(bounds.x+bounds.width,before->x+before->width),end_z=fmax(bounds.z+bounds.depth,before->z+before->depth);
        bounds.x=(int)fmin(bounds.x,before->x);bounds.z=(int)fmin(bounds.z,before->z);
        bounds.width=end_x-bounds.x;bounds.depth=end_z-bounds.z;
    }
    int x0=(int)floor(bounds.x/32.),z0=(int)floor(bounds.z/32.);
    int x1=(int)floor((bounds.x+bounds.width-1)/32.),z1=(int)floor((bounds.z+bounds.depth-1)/32.);
    for(int z=z0;z<=z1 && ok;z++) for(int x=x0;x<=x1 && ok;x++) {
        QlcgParcel cell={32*x,32*z,32,32};QlcgCivTerritory t;
        if((!r.width || !qlcg_parcel_intersects(r,cell)) && (!before || !qlcg_parcel_intersects(*before,cell))) continue;
        if(before && qlcg_parcel_intersects(*before,cell)) {
            float px=(float)(fmax(cell.x,before->x)-cell.x-15.5),pz=(float)(fmax(cell.z,before->z)-cell.z-15.5);
            if(!qlcg_parcel_equal(build_parcel_at(x,z,px,pz),*before)) {ok=false;break;}
        }
        ok=qlcg_civ_territory_at(build.world,x,z,&t) && t.faction==build.faction && t.type!=QLCG_FLAG_CHUNK &&
            build_capture(&a,x,z,true,!r.width && before && before->width==32 && before->depth==32 && before->x==x*32 && before->z==z*32);
    }
    if(ok) for(int i=0;i<a.count && ok;i++) {
        ok=write_cell(a.tiles+i,r,before,r.type==LOT_PRESET?&prefab:NULL,crop);
        if(ok && a.tiles[i].ground) qlcg_chd_lot_reset(build.world,a.tiles[i].cx,a.tiles[i].cz);
    }
    free(prefab.parts);
    if(!ok) {build_discard(&a,true);return false;}
    build.parcel=r;
    if(r.width) {
        build.cx=(int)floor((r.x+r.width*.5)/32.);build.cz=(int)floor((r.z+r.depth*.5)/32.);
    }
    build_remember(a);build.message[0]=0;return true;
}
void build_clip_brush(ChdLotBrush *brush,int cx,int cz) {
    if(!build.parcel.width) return;
    QlcgParcel r=qlcg_parcel_local(build.parcel,cx,cz);
    brush->clipped=true;brush->west=r.x;brush->north=r.z;
    brush->east=r.x+r.width;brush->south=r.z+r.depth;
}
