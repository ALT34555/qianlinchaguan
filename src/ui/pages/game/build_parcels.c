#include "build_internal.h"
#include "systems/world/world_infinite.h"
#include "systems/model/plants/plant_material.h"
#include "systems/dolls/doll_life.h"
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
    QlcgParcel r=qlcg_lot_footprint(lot);
    return qlcg_parcel_contains(r,x,z)?qlcg_parcel_world(r,cx,cz):(QlcgParcel){0};
}
bool build_parcel_selected(void) {
    if(!build.parcel.width) return false;
    int cx=(int)floor(build.parcel.x/32.),cz=(int)floor(build.parcel.z/32.);
    QlcgParcel local=qlcg_parcel_local(build.parcel,cx,cz);
    return qlcg_parcel_equal(build.parcel,build_parcel_at(cx,cz,(float)local.x+.5f,(float)local.z+.5f));
}
bool build_can_open_parcel(void) {
    if(build.mode!=BUILD_MACRO || (build.parcel.type!=LOT_CUSTOM && build.parcel.type!=LOT_PRESET) ||
       !build_parcel_selected()) return false;
    int cx=(int)floor((build.parcel.x+build.parcel.width*.5)/32.);
    int cz=(int)floor((build.parcel.z+build.parcel.depth*.5)/32.);
    QlcgCivTerritory t;
    return qlcg_civ_territory_at(build.world,cx,cz,&t) && t.faction==build.faction && !build_flag_target(cx,cz);
}
bool build_open_parcel(void) {
    if(!build_can_open_parcel()) return false;
    QlcgParcel r=build.parcel;
    if(r.type==LOT_PRESET) {
        QlcgParcel custom=r;
        custom.type=LOT_CUSTOM;
        if(!build_parcel_change(custom,&r)) return false;
        build.pack=r.pack;
    }
    build.cx=(int)floor((r.x+r.width*.5)/32.);
    build.cz=(int)floor((r.z+r.depth*.5)/32.);
    build_mode(BUILD_HOUSE);
    return build.mode==BUILD_HOUSE;
}
int build_parcel_energy(QlcgParcel r,int *sockets) {
    if(sockets) *sockets=0;
    if(!r.width) return 0;
    int cx=(int)floor((r.x+r.width*.5)/32.),cz=(int)floor((r.z+r.depth*.5)/32.);
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t) || t.faction!=build.faction) return 0;
    return qlcg_lot_parcel_energy(t.owner,t.cx,t.cz,qlcg_parcel_local(r,cx,cz),sockets);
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
QlcgParcel build_preset_size(int pack,uint32_t seed,int turn) {
    enum { SIZE_CACHE=32 };
    static struct {bool ready;QlcgParcel rect;} sizes[SIZE_CACHE];
    unsigned key=(seed+4u*(unsigned)pack+(unsigned)turn)%SIZE_CACHE;
    QlcgParcel cached=sizes[key].rect;
    if(sizes[key].ready && cached.pack==pack && cached.seed==seed && cached.turn==turn) return cached;
    QlcgLot lot={0};
    if(!qlcg_lot_preset(&lot,pack,seed,turn)) return (QlcgParcel){0};
    QlcgParcel rect=qlcg_lot_footprint(&lot);
    free(lot.parts);sizes[key].ready=true;sizes[key].rect=rect;
    return rect;
}
QlcgParcel build_footprint(double wx,double wz) {
    QlcgParcel r={0,0,32,32,build.lot_type};
    if(r.type==LOT_CUSTOM) {r.width=build.width;r.depth=build.depth;}
    else if(r.type==LOT_PRESET) r=build_preset_size(build.pack,build.seed,(int)(build.angle/90)%4);
    r.x=(int)floor(wx-r.width*.5+.5);r.z=(int)floor(wz-r.depth*.5+.5);
    return r;
}
bool build_parcel_check(QlcgParcel rect,const QlcgParcel *old) {
    QlcgParcel flag={build.flag_move.cx*32,build.flag_move.cz*32,32,32};
    if((build.flag_move.pending && qlcg_parcel_intersects(rect,flag)) ||
       !qlcg_parcel_available(build.world,build.faction,rect,old)) return false;
    if(old && rect.x>=old->x && rect.z>=old->z &&
       rect.x+rect.width<=old->x+old->width && rect.z+rect.depth<=old->z+old->depth) return true;
    double x,z;
    MacroWorld *owner=qlcg_infinite_resolve(build.world,rect.x+.5,rect.z+.5,&x,&z);
    if(!owner) return false;
    RoadNetwork *roads=owner->roads;
    if(owner==build_material_owner()) owner->roads=(RoadNetwork *)build_road_network(owner);
    bool clear=qlcg_road_built_parcel_clear(owner,(int)floor(x),(int)floor(z),rect.width,rect.depth);
    owner->roads=roads;
    return clear;
}
int build_parcel_purpose(QlcgParcel parcel) {
    int cx=(int)floor(parcel.x/32.),cz=(int)floor(parcel.z/32.);
    QlcgCivTerritory territory;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&territory) || territory.faction!=build.faction)
        return LAND_UNASSIGNED;
    return qlcg_land_purpose(territory.owner,territory.cx,territory.cz,territory.faction->id);
}
static bool parcel_in_purpose(QlcgParcel parcel,int purpose) {
    return parcel.type!=LOT_CUSTOM || purpose==LAND_UNASSIGNED || build_parcel_purpose(parcel)==purpose;
}
bool build_parcel_place_check(QlcgParcel parcel,const QlcgParcel *old) {
    return parcel_in_purpose(parcel,build.lot_purpose) && build_parcel_check(parcel,old);
}
bool build_parcel_move_check(QlcgParcel parcel) {
    return (parcel.type!=LOT_CUSTOM || parcel_in_purpose(parcel,build_parcel_purpose(build.parcel))) &&
        build_parcel_check(parcel,&build.parcel);
}
static bool inside_old(const QlcgLot *lot,int index,QlcgParcel old) {
    while(lot->parts[index].parent>=0) index=lot->parts[index].parent;
    return qlcg_parcel_contains(old,lot->parts[index].x,lot->parts[index].z);
}
static void retype_lot(QlcgLot *lot) {
    const QlcgParcel *farm=qlcg_parcel_main(lot),*preset=NULL;
    bool custom=false;
    for(unsigned i=0;i<lot->parcel_count;i++) {
        const QlcgParcel *p=lot->parcels+i;
        custom|=p->type==LOT_CUSTOM;
        if(p->type==LOT_PRESET && qlcg_parcel_contains((QlcgParcel){-16,-16,32,32},
            p->x+p->width*.5,p->z+p->depth*.5)) preset=p;
    }
    lot->type=custom?LOT_CUSTOM:preset?LOT_PRESET:farm?farm->type:lot->parcel_count?LOT_CUSTOM:LOT_LAND;
    if(preset) {lot->pack=preset->pack;lot->seed=preset->seed;lot->turn=preset->turn;}
}

static bool write_cell(BuildTile *t,QlcgParcel r,const QlcgParcel *before,const QlcgLot *prefab,const char *crop) {
    QlcgParcel cell={-16,-16,32,32},local=qlcg_parcel_local(r,t->cx,t->cz);
    bool adding=r.width && qlcg_parcel_intersects(cell,local);
    QlcgLot lot={.type=LOT_CUSTOM};
    if(t->saved && !qlcg_lot_copy(&lot,&t->saved->lot)) return false;
    if(lot.type==LOT_PRESET && !lot.parcel_count) {lot.parcels[0]=qlcg_lot_footprint(&lot);lot.parcel_count=1;}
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
    retype_lot(&lot);
    const QlcgParcel *farm=qlcg_parcel_main(&lot);
    if(farm && crop && adding && qlcg_parcel_equal(*farm,local)) {
        lot.turn=(int)(build.angle/90)%4;
        snprintf(lot.crop,sizeof(lot.crop),"%s",crop);
    }
    float center_x=local.x+local.width*.5f,center_z=local.z+local.depth*.5f;
    if(adding && prefab && qlcg_parcel_contains(cell,center_x,center_z) && prefab->count) {
        int start=lot.count;
        QlcgSettlementPart *parts=realloc(lot.parts,(size_t)(start+prefab->count)*sizeof(*parts));
        if(!parts) {free(lot.parts);return false;}
        lot.parts=parts;
        for(int j=0;j<prefab->count;j++) {
            QlcgSettlementPart part=prefab->parts[j];
            if(part.parent>=0) part.parent+=start;
            part.x+=center_x;part.z+=center_z;part.planned=true;lot.parts[lot.count++]=part;
        }
    }
    bool ok=qlcg_lot_commit(build.world,t->cx,t->cz,&lot);
    free(lot.parts);return ok;
}
bool build_parcel_change(QlcgParcel r,const QlcgParcel *before) {
    QlcgParcel previous=before?*before:(QlcgParcel){0};
    if(before) {before=&previous;if(r.width) r.assignee=before->assignee;}
    if((r.width && !build_parcel_check(r,before)) || (!r.width && !before)) return false;
    if(before && r.type==LOT_CUSTOM && qlcg_parcel_equal(r,*before)) {build.parcel=r;return true;}
    QlcgLot prefab={0};const char *crop=NULL;
    if(r.type==LOT_PRESET) {
        if(!qlcg_lot_style_available(r.pack,build.faction->level) || !qlcg_lot_preset(&prefab,r.pack,r.seed,r.turn)) return false;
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
        ok=qlcg_civ_territory_at(build.world,x,z,&t) && t.faction==build.faction && t.type!=QLCG_CENTER_CHUNK &&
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
bool build_can_manage_parcel(void) {
    if(build.mode!=BUILD_MACRO || !build_parcel_selected()) return false;
    int cx=(int)floor(build.parcel.x/32.),cz=(int)floor(build.parcel.z/32.);
    QlcgCivTerritory t;
    return qlcg_civ_territory_at(build.world,cx,cz,&t) && t.faction==build.faction && t.type!=QLCG_CENTER_CHUNK;
}

static bool collect_parcel(BuildAction *a,QlcgParcel p,bool source) {
    int west=(int)floor(p.x/32.),north=(int)floor(p.z/32.);
    int east=(int)floor((p.x+p.width-1)/32.),south=(int)floor((p.z+p.depth-1)/32.);
    for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(build.world,x,z,&t) || t.faction!=build.faction || t.type==QLCG_CENTER_CHUNK) return false;
        if(source) {
            float west=fmaxf((float)p.x,x*32.f)-(x+.5f)*32;
            float north=fmaxf((float)p.z,z*32.f)-(z+.5f)*32;
            if(!qlcg_parcel_equal(p,build_parcel_at(x,z,west+.5f,north+.5f))) return false;
        }
        if(!build_capture(a,x,z,true,false)) return false;
    }
    return true;
}
static void farm_state(QlcgLot *out,const QlcgLot *in) {
    memcpy(out->crop,in->crop,sizeof(out->crop));
    out->turn=in->turn;
    out->farm_sown=in->farm_sown;out->farm_sown_day=in->farm_sown_day;
    out->farm_frozen=in->farm_frozen;out->farm_yaw=in->farm_yaw;
    out->farm_stage=in->farm_stage;out->farm_season=in->farm_season;
}
static bool materialize_lot(QlcgLot *out,const BuildTile *tile) {
    const QlcgLot *old=tile->saved?&tile->saved->lot:NULL;
    if(!qlcg_lot_copy(out,old)) return false;
    if(out->parcel_count) return true;
    if(!old) {
        QlcgFarmPlot farm;
        if(!qlcg_civ_farm_at(tile->owner,tile->local_x,tile->local_z,&farm) || !farm.crop_id) return true;
        out->type=qlcg_civ_farm_chunk_type(tile->owner,tile->local_x,tile->local_z);
        snprintf(out->crop,sizeof(out->crop),"%s",farm.crop_id);
        out->farm_frozen=true;out->farm_yaw=farm.yaw;
        out->farm_stage=(uint8_t)farm.stage;out->farm_season=(uint8_t)farm.season;
    }
    if(out->type!=LOT_LAND) {
        QlcgParcel p=qlcg_lot_footprint(out);
        if(!qlcg_parcel_valid(p)) return false;
        out->parcels[out->parcel_count++]=p;
    }
    return true;
}

static bool transfer_parts(const QlcgLot *src,QlcgLot *lots,const BuildAction *a,int from,
                           QlcgParcel old,QlcgParcel to) {
    const BuildTile *tile=a->tiles+from;
    int dx=to.x-old.x,dz=to.z-old.z;
    QlcgParcel local=qlcg_parcel_local(old,tile->cx,tile->cz);
    int old_x=(int)floor((old.x+old.width*.5)/32.),old_z=(int)floor((old.z+old.depth*.5)/32.);
    if(old.type==LOT_PRESET && (tile->cx!=old_x || tile->cz!=old_z)) return true;
    if(!src || !src->count) return true;
    typedef struct {int lot,index;} MovePart;
    MovePart *moved=malloc((size_t)src->count*sizeof(*moved));
    if(!moved) return false;
    bool ok=true;
    for(int i=0;i<src->count && ok;i++) {
        QlcgSettlementPart part=src->parts[i];
        moved[i]=(MovePart){.lot=-1};
        int target;
        if(part.parent>=0) {
            MovePart parent=moved[part.parent];
            if(parent.lot<0) continue;
            target=parent.lot;part.parent=parent.index;
        } else {
            if(!qlcg_parcel_contains(local,part.x,part.z)) continue;
            int cx=(int)floor((tile->cx+.5)+(part.x+dx)/32.);
            int cz=(int)floor((tile->cz+.5)+(part.z+dz)/32.);
            if(old.type==LOT_PRESET) {
                cx=(int)floor((to.x+to.width*.5)/32.);
                cz=(int)floor((to.z+to.depth*.5)/32.);
            }
            for(target=0;target<a->count;target++)
                if(a->tiles[target].cx==cx && a->tiles[target].cz==cz) break;
            if(target==a->count) {ok=false;break;}
            part.flags&=~QLCG_PART_ANCHOR;
        }
        QlcgLot *lot=lots+target;
        QlcgSettlementPart *parts=realloc(lot->parts,(size_t)(lot->count+1)*sizeof(*parts));
        if(!parts) {ok=false;break;}
        part.x+=dx+32*(tile->cx-a->tiles[target].cx);
        part.z+=dz+32*(tile->cz-a->tiles[target].cz);
        lot->parts=parts;moved[i]=(MovePart){target,lot->count};parts[lot->count++]=part;
    }
    free(moved);
    return ok;
}

static bool stage_placed_objects(BuildAction *a,QlcgParcel old,QlcgParcel to,ChdLotSnapshot **next) {
    int dx=to.x-old.x,dz=to.z-old.z;
    QlcgParcel cell={0,0,32,32};
    for(int i=0;i<a->count;i++) {
        BuildTile *source=a->tiles+i;
        cell.x=source->cx*32;cell.z=source->cz*32;
        if(!qlcg_parcel_intersects(old,cell) || !qlcg_chd_lot_has_placed(build.world,source->cx,source->cz)) continue;
        if(!build_capture(a,source->cx,source->cz,false,true)) return false;
        QlcgParcel translated={cell.x+dx,cell.z+dz,32,32};
        for(int j=0;j<a->count;j++) {
            BuildTile *target=a->tiles+j;
            QlcgParcel at={target->cx*32,target->cz*32,32,32};
            if(qlcg_parcel_intersects(translated,at) && qlcg_parcel_intersects(to,at) &&
               !build_capture(a,target->cx,target->cz,false,true)) return false;
        }
    }
    for(int i=0;i<a->count;i++) {
        const BuildTile *tile=a->tiles+i;
        if(!tile->ground) continue;
        next[i]=qlcg_chd_lot_snapshot(build.world,tile->cx,tile->cz);
        if(!next[i]) return false;
        int x=100*(old.x-tile->cx*32),z=100*(old.z-tile->cz*32);
        qlcg_chd_lot_clear_placed(next[i],x,z,old.width*100,old.depth*100);
    }
    for(int i=0;i<a->count;i++) {
        const BuildTile *source=a->tiles+i;
        if(!source->ground) continue;
        int x=100*(old.x-source->cx*32),z=100*(old.z-source->cz*32);
        if(x>=3200 || z>=3200 || x+old.width*100<=0 || z+old.depth*100<=0) continue;
        for(int j=0;j<a->count;j++) if(next[j]) {
            int xx=100*(dx+32*(source->cx-a->tiles[j].cx)),zz=100*(dz+32*(source->cz-a->tiles[j].cz));
            if(abs(xx)>=3200 || abs(zz)>=3200) continue;
            if(!qlcg_chd_lot_translate_placed(next[j],source->ground,x,z,old.width*100,old.depth*100,xx,zz)) return false;
        }
    }
    return true;
}

static bool parcel_transfer(QlcgParcel to,bool moving) {
    QlcgParcel old=build.parcel;
    BuildAction a={.changes_parcel=true,.selection=old,.cx=build.cx,.cz=build.cz};
    bool ok=collect_parcel(&a,old,true) && (!moving || collect_parcel(&a,to,false));
    QlcgLot *lots=ok?calloc((size_t)a.count,sizeof(*lots)):NULL;
    ok=lots!=NULL;
    QlcgLot farm={0};
    if(qlcg_chunk_is_farm(old.type)) {
        int cx=(int)floor((old.x+16.)/32.),cz=(int)floor((old.z+16.)/32.);
        for(int i=0;i<a.count && ok;i++) if(a.tiles[i].cx==cx && a.tiles[i].cz==cz) {
            ok=materialize_lot(&farm,a.tiles+i);break;
        }
    }
    for(int i=0;i<a.count && ok;i++) {
        const BuildTile *tile=a.tiles+i;
        QlcgLot *lot=lots+i;
        if(!materialize_lot(lot,tile)) {ok=false;break;}
        QlcgParcel from=qlcg_parcel_local(old,tile->cx,tile->cz);
        QlcgParcel dest=qlcg_parcel_local(to,tile->cx,tile->cz);
        QlcgParcel cell={-16,-16,32,32};
        if(qlcg_parcel_intersects(cell,from)) {
            unsigned j=0;
            for(;j<lot->parcel_count;j++) if(qlcg_parcel_equal(lot->parcels[j],from)) break;
            if(j==lot->parcel_count) {ok=false;break;}
            if(!moving) {lot->parcels[j].assignee=to.assignee;continue;}
            lot->parcels[j]=lot->parcels[--lot->parcel_count];
            if(qlcg_chunk_is_farm(from.type) && qlcg_parcel_contains(cell,from.x+16,from.z+16))
                farm_state(lot,&(QlcgLot){0});
            else if(!qlcg_chunk_is_farm(from.type)) {
                for(int k=lot->count-1;k>=0;k--) if(inside_old(lot,k,from)) qlcg_lot_remove(lot,k);
            }
            lot->extra_x=lot->extra_z=lot->offset_x=lot->offset_z=0;
        }
        if(qlcg_parcel_intersects(cell,dest)) {
            if(lot->parcel_count>=QLCG_PARCELS_PER_CELL) {ok=false;break;}
            lot->parcels[lot->parcel_count++]=dest;
            if(qlcg_chunk_is_farm(dest.type) && qlcg_parcel_contains(cell,dest.x+16,dest.z+16)) farm_state(lot,&farm);
        }
        retype_lot(lot);
    }
    if(moving && !qlcg_chunk_is_farm(old.type)) for(int i=0;i<a.count && ok;i++) {
        const BuildTile *tile=a.tiles+i;
        if(tile->saved && qlcg_parcel_intersects(old,(QlcgParcel){tile->cx*32,tile->cz*32,32,32}))
            ok=transfer_parts(&tile->saved->lot,lots,&a,i,old,to);
    }
    ChdLotSnapshot **ground=moving && ok?calloc((size_t)a.count,sizeof(*ground)):NULL;
    if(moving && ok) ok=ground && stage_placed_objects(&a,old,to,ground);
    int installed=0;
    for(int i=0;i<a.count && ok;i++) {
        QlcgLotEntry *entry=calloc(1,sizeof(*entry));
        if(!entry) {ok=false;break;}
        entry->lot=lots[i];
        if(qlcg_lot_exchange(build.world,a.tiles[i].cx,a.tiles[i].cz,&entry)) {
            lots[i].parts=NULL;installed++;
            if(entry) {free(entry->lot.parts);free(entry);}
        } else {free(entry);ok=false;}
    }
    int applied_ground=0;
    for(int i=0;ground && i<a.count && ok;i++) {
        if(ground[i]) ok=qlcg_chd_lot_swap(build.world,a.tiles[i].cx,a.tiles[i].cz,ground[i]);
        if(ok) applied_ground=i+1;
    }
    if(!ok) for(int i=applied_ground-1;i>=0;i--) if(ground[i])
        qlcg_chd_lot_swap(build.world,a.tiles[i].cx,a.tiles[i].cz,ground[i]);
    for(int i=0;ground && i<a.count;i++) qlcg_chd_lot_dispose(ground[i]);
    free(ground);
    free(farm.parts);
    for(int i=0;lots && i<a.count;i++) free(lots[i].parts);
    free(lots);
    if(!ok) {
        for(int i=installed-1;i>=0;i--) {
            BuildTile *tile=a.tiles+i;
            qlcg_lot_swap_entry(tile->owner,tile->local_x,tile->local_z,&tile->saved);
        }
        build_discard(&a,false);return false;
    }
    build.parcel=to;build.energy_cached=false;
    build.cx=(int)floor((to.x+to.width*.5)/32.);
    build.cz=(int)floor((to.z+to.depth*.5)/32.);
    build_remember(a);
    return true;
}
bool build_move_parcel(QlcgParcel to) {
    QlcgParcel p=build.parcel;
    p.x=to.x;p.z=to.z;
    return build_can_manage_parcel() && !qlcg_parcel_equal(p,build.parcel) &&
        build_parcel_move_check(p) && parcel_transfer(p,true);
}
bool build_assign_parcel(uint32_t id) {
    if(!build_can_manage_parcel() || id==build.parcel.assignee) return false;
    MacroWorld *home=build_material_owner();
    const QlcgDollLifeResident *resident=id && home?qlcg_doll_life_find(home,build.faction,id):NULL;
    if(id && (!resident || !qlcg_doll_named(resident))) return false;
    QlcgParcel p=build.parcel;
    p.assignee=id;
    return parcel_transfer(p,false);
}

void build_clip_brush(ChdLotBrush *brush,int cx,int cz) {
    if(!build.parcel.width) return;
    QlcgParcel r=qlcg_parcel_local(build.parcel,cx,cz);
    brush->clipped=true;brush->west=r.x;brush->north=r.z;
    brush->east=r.x+r.width;brush->south=r.z+r.depth;
}
