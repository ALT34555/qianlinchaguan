#include "world_lot.h"
#include "world_claims.h"
#include "systems/model/buildings/editor_buildings.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

uint32_t qlcg_land_purpose_rgb(int purpose) {
    static const uint32_t colors[]={0xA8A8A8,0xE1926C,0x77B971,0xDFB853,0x67A7D0,0xAF8DCC};
    return colors[(unsigned)purpose<LAND_PURPOSE_COUNT?purpose:LAND_UNASSIGNED];
}

static int zone_slot(const MacroWorld *w,int cx,int cz) {
    int lo=0,hi=w->zone_count;
    while(lo<hi) {
        int mid=lo+(hi-lo)/2;
        const QlcgZone *z=w->zones+mid;
        if(z->cz<cz || (z->cz==cz && z->cx<cx)) lo=mid+1;
        else hi=mid;
    }
    return lo;
}
int qlcg_land_purpose(const MacroWorld *w,int cx,int cz,int faction) {
    if(!w || !w->zone_count || !qlcg_claims_canonical(w,&cx,cz)) return LAND_UNASSIGNED;
    int i=zone_slot(w,cx,cz);
    if(i==w->zone_count) return LAND_UNASSIGNED;
    QlcgZone z=w->zones[i];
    return z.cx==cx && z.cz==cz && z.faction==faction?z.purpose:LAND_UNASSIGNED;
}
bool qlcg_land_restore_purpose(MacroWorld *w,int cx,int cz,int faction,int purpose) {
    if(!w || (unsigned)purpose>=LAND_PURPOSE_COUNT || !qlcg_claims_canonical(w,&cx,cz)) return false;
    int i=zone_slot(w,cx,cz);
    bool exists=i<w->zone_count && w->zones[i].cx==cx && w->zones[i].cz==cz;
    if(!purpose) {
        if(!exists) return true;
        memmove(w->zones+i,w->zones+i+1,(size_t)(--w->zone_count-i)*sizeof(*w->zones));
    } else {
        if(!exists) {
            if(w->zone_count>=QLCG_MAX_CHUNK_CLAIMS) return false;
            if(w->zone_count==w->zone_capacity) {
                int cap=w->zone_capacity?w->zone_capacity*2:16;
                QlcgZone *v=realloc(w->zones,(size_t)cap*sizeof(*v));
                if(!v) return false;
                w->zones=v;w->zone_capacity=cap;
            }
            memmove(w->zones+i+1,w->zones+i,(size_t)(w->zone_count-i)*sizeof(*w->zones));
            w->zone_count++;
        }
        w->zones[i]=(QlcgZone){cx,cz,faction,purpose};
    }
    w->territory_revision++;
    return true;
}
bool qlcg_land_zone_group(const MacroWorld *w,int cx,int cz,const TerritoryFaction *f,QlcgZone **cells,int *count) {
    *cells=NULL;*count=0;
    if(!w || !f || !qlcg_civ_player_is_leader(w,f)) return false;
    int used=1,cap=16;
    QlcgZone *v=malloc((size_t)cap*sizeof(*v));
    if(!v) return false;
    v[0]=(QlcgZone){cx,cz,f->id};
    for(int n=0;n<used;n++) {
        int x=v[n].cx,z=v[n].cz;
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(w,x,z,&t) || t.owner!=w || t.faction!=f) {free(v);return false;}
        v[n].purpose=qlcg_land_purpose(w,t.cx,t.cz,f->id);
        const QlcgLot *lot=qlcg_lot_local(w,t.cx,t.cz);
        if(!lot) continue;
        for(int k=0;k<4;k++) {
            int dx=qlcg_claim_directions[k][0],dz=qlcg_claim_directions[k][1],nx=x+dx,nz=z+dz;
            QlcgParcel neighbor={dx*CHUNK_SIZE-CHUNK_SIZE/2,dz*CHUNK_SIZE-CHUNK_SIZE/2,CHUNK_SIZE,CHUNK_SIZE};
            bool linked=(lot->extra_x || lot->extra_z) && (int)lot->offset_x+dx>=0 && lot->offset_x+dx<=lot->extra_x &&
                (int)lot->offset_z+dz>=0 && lot->offset_z+dz<=lot->extra_z;
            for(unsigned j=0;!linked && j<lot->parcel_count;j++) linked=qlcg_parcel_intersects(lot->parcels[j],neighbor);
            if(!linked) continue;
            bool known=false;
            for(int i=0;i<used;i++) if(v[i].cz==nz && (v[i].cx==nx ||
                (!qlcg_world_flat(w) && w->equator_chunks>0 && (v[i].cx-nx)%w->equator_chunks==0))) {known=true;break;}
            if(known) continue;
            if(used==cap) {
                if(used>=QLCG_MAX_CHUNK_CLAIMS) {free(v);return false;}
                cap*=2;QlcgZone *next=realloc(v,(size_t)cap*sizeof(*v));
                if(!next) {free(v);return false;}v=next;
            }
            v[used++]=(QlcgZone){nx,nz,f->id};
        }
    }
    *cells=v;*count=used;return true;
}
bool qlcg_land_set_purpose(MacroWorld *w,const TerritoryFaction *f,const QlcgZone *group,int count,int purpose) {
    if(!group || count<=0 || (unsigned)purpose>=LAND_PURPOSE_COUNT || !qlcg_civ_player_is_leader(w,f)) return false;
    int i=0;
    for(;i<count;i++) {
        const QlcgZone *z=group+i;
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(w,z->cx,z->cz,&t) || t.owner!=w || t.faction!=f ||
           !qlcg_land_restore_purpose(w,z->cx,z->cz,f->id,purpose)) break;
    }
    bool ok=i==count;
    if(!ok) while(i-->0) qlcg_land_restore_purpose(w,group[i].cx,group[i].cz,f->id,group[i].purpose);
    return ok;
}
bool qlcg_parcel_contains(QlcgParcel r,double x,double z) {
    return x>=r.x && z>=r.z && x<(double)r.x+r.width && z<(double)r.z+r.depth;
}
bool qlcg_parcel_intersects(QlcgParcel a,QlcgParcel b) {
    return (int64_t)a.x<(int64_t)b.x+b.width && (int64_t)b.x<(int64_t)a.x+a.width &&
           (int64_t)a.z<(int64_t)b.z+b.depth && (int64_t)b.z<(int64_t)a.z+a.depth;
}
bool qlcg_parcel_equal(QlcgParcel a,QlcgParcel b) {
    return a.x==b.x && a.z==b.z && a.width==b.width && a.depth==b.depth && a.type==b.type;
}
bool qlcg_parcel_valid(QlcgParcel r) {
    if(r.type==LOT_PRESET) return r.width>=16 && r.width<=CHUNK_SIZE && r.width%8==0 &&
        r.depth>=16 && r.depth<=CHUNK_SIZE && r.depth%8==0 && qlcg_lot_style_id(r.pack) && r.turn<4;
    if(r.type!=LOT_CUSTOM) return qlcg_chunk_is_farm(r.type) && r.width==CHUNK_SIZE && r.depth==CHUNK_SIZE;
    return r.width>=QLCG_PARCEL_MIN && r.width<=QLCG_PARCEL_MAX && r.depth>=QLCG_PARCEL_MIN && r.depth<=QLCG_PARCEL_MAX;
}
QlcgParcel qlcg_parcel_local(QlcgParcel p,int cx,int cz) {
    p.x-=cx*CHUNK_SIZE+CHUNK_SIZE/2;p.z-=cz*CHUNK_SIZE+CHUNK_SIZE/2;
    return p;
}
QlcgParcel qlcg_parcel_world(QlcgParcel p,int cx,int cz) {
    p.x+=cx*CHUNK_SIZE+CHUNK_SIZE/2;p.z+=cz*CHUNK_SIZE+CHUNK_SIZE/2;
    return p;
}
const QlcgParcel *qlcg_parcel_at(const QlcgLot *lot,float x,float z) {
    for(unsigned i=0;lot && i<lot->parcel_count;i++) if(qlcg_parcel_contains(lot->parcels[i],x,z)) return lot->parcels+i;
    return NULL;
}
const QlcgParcel *qlcg_parcel_main(const QlcgLot *lot) {
    const QlcgParcel chunk={-CHUNK_SIZE/2,-CHUNK_SIZE/2,CHUNK_SIZE,CHUNK_SIZE};
    for(unsigned i=0;lot && i<lot->parcel_count;i++) {
        const QlcgParcel *p=lot->parcels+i;
        if(qlcg_chunk_is_farm(p->type) && qlcg_parcel_contains(chunk,p->x+p->width*.5,p->z+p->depth*.5)) return p;
    }
    return NULL;
}
int qlcg_lot_farm_type(const QlcgLot *lot) {
    if(!lot) return 0;
    const QlcgParcel *p=qlcg_parcel_main(lot);
    int type=p?p->type:lot->type;
    return qlcg_chunk_is_farm(type)?type:0;
}
int qlcg_parcel_required_purpose(int type,int style) {
    if(qlcg_chunk_is_farm(type)) return LAND_FARM;
    if(type==LOT_PRESET) {
        const char *id=qlcg_lot_style_id(style);
        if(qlcg_lot_style_is_altar(style)) return LAND_PUBLIC;
        if(id && (!strncmp(id,"house_",6) || !strncmp(id,"tent_",5))) return LAND_HOUSING;
    }
    return LAND_UNASSIGNED;
}
bool qlcg_parcel_available(const MacroWorld *w,const TerritoryFaction *f,QlcgParcel p,const QlcgParcel *previous) {
    if(!w || !f || !qlcg_parcel_valid(p) || (w->circumference>0 && p.width>w->circumference)) return false;
    int x0=(int)floor((double)p.x/CHUNK_SIZE),z0=(int)floor((double)p.z/CHUNK_SIZE);
    int x1=(int)floor(((double)p.x+p.width-1)/CHUNK_SIZE),z1=(int)floor(((double)p.z+p.depth-1)/CHUNK_SIZE);
    int purpose=qlcg_parcel_required_purpose(p.type,p.pack);
    if(purpose==LAND_UNASSIGNED) purpose=-1;
    for(int cz=z0;cz<=z1;cz++) for(int cx=x0;cx<=x1;cx++) {
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(w,cx,cz,&t) || t.faction!=f || t.type==QLCG_CENTER_CHUNK) return false;
        int value=qlcg_land_purpose(t.owner,t.cx,t.cz,f->id);
        if(purpose>=0 && purpose!=value) return false;
        purpose=value;
        const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
        if(!lot) {
            int farm=qlcg_civ_farm_chunk_type(t.owner,t.cx,t.cz);
            QlcgParcel field={cx*CHUNK_SIZE,cz*CHUNK_SIZE,CHUNK_SIZE,CHUNK_SIZE,farm};
            if(farm && (!previous || !qlcg_parcel_equal(*previous,field))) return false;
            continue;
        }
        if(lot->type==LOT_LAND) continue;
        if(!lot->parcel_count) {
            QlcgParcel whole_plot=qlcg_parcel_world(qlcg_lot_footprint(lot),cx,cz);
            if(qlcg_parcel_intersects(p,whole_plot) && (!previous || !qlcg_parcel_equal(*previous,whole_plot))) return false;
        }
        for(unsigned k=0;k<lot->parcel_count;k++) {
            QlcgParcel other=qlcg_parcel_world(lot->parcels[k],cx,cz);
            if((!previous || !qlcg_parcel_equal(other,*previous)) && qlcg_parcel_intersects(p,other)) return false;
        }
    }
    return true;
}
