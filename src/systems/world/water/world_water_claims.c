#include "world_water_claims_internal.h"
#include "systems/world/hydrology/hydrology_lakes.h"
#include "systems/world/hydrology/hydrology_types.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/world/surface/surface_macro.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/world_polity.h"
#include "systems/world/settlement/world_town.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { WATER_SHORE_CACHE=4096 };

struct QlcgWaterClaims *qlcg_water_claims_ensure(MacroWorld *w) {
    if (!w->water_claims) w->water_claims=calloc(1,sizeof(*w->water_claims));
    return w->water_claims;
}

bool qlcg_water_sea_seeded(const MacroWorld *w) {
    return w && w->water_claims && w->water_claims->sea_seeded;
}

void qlcg_water_claims_free(MacroWorld *w) {
    struct QlcgWaterClaims *claims=w->water_claims;
    if (!claims) return;
    free(claims->sea);
    free(claims->sea_overview);
    free(claims->sea_next);
    free(claims->entries);
    free(claims->shores);
    free(claims->shore_changes);
    free(claims->coastal_next);
    free(claims);
    w->water_claims=NULL;
}

int qlcg_water_compare_keys(const QlcgWaterKey *a,const QlcgWaterKey *b) {
    if (a->kind!=b->kind) return a->kind<b->kind?-1:1;
    if (a->z!=b->z) return a->z<b->z?-1:1;
    if (a->x!=b->x) return a->x<b->x?-1:1;
    if (a->body!=b->body) return a->body<b->body?-1:1;
    if (a->piece!=b->piece) return a->piece<b->piece?-1:1;
    return (a->shape>b->shape)-(a->shape<b->shape);
}

bool qlcg_water_same_key(const QlcgWaterKey *a,const QlcgWaterKey *b) {
    return qlcg_water_compare_keys(a,b)==0;
}

static size_t entry_at(const struct QlcgWaterClaims *claims,const QlcgWaterKey *key) {
    size_t lo=0,hi=claims->count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        if (qlcg_water_compare_keys(&claims->entries[mid].target.key,key)<0) lo=mid+1;
        else hi=mid;
    }
    return lo;
}

const QlcgWaterEntry *qlcg_water_entries(const MacroWorld *w,size_t *count) {
    *count=w->water_claims?w->water_claims->count:0;
    return *count?w->water_claims->entries:NULL;
}

int qlcg_water_override(const MacroWorld *w,const QlcgWaterTarget *target) {
    const struct QlcgWaterClaims *claims=w->water_claims;
    if (!claims || !claims->count) return QLCG_WATER_INHERIT;
    size_t i=entry_at(claims,&target->key);
    if (i==claims->count || !qlcg_water_same_key(&claims->entries[i].target.key,&target->key))
        return QLCG_WATER_INHERIT;
    return claims->entries[i].faction;
}

bool qlcg_water_set(MacroWorld *w,const QlcgWaterTarget *target,int faction) {
    if (!w || !target || faction<QLCG_WATER_INHERIT || faction>=w->faction_count ||
        (faction>=0 && !qlcg_faction_has_territory(w->factions+faction))) return false;
    if (!w->water_claims && faction==QLCG_WATER_INHERIT) return true;
    struct QlcgWaterClaims *claims=qlcg_water_claims_ensure(w);
    if (!claims) return false;
    size_t i=entry_at(claims,&target->key);
    bool present=i<claims->count && qlcg_water_same_key(&claims->entries[i].target.key,&target->key);
    int previous=present?claims->entries[i].faction:QLCG_WATER_INHERIT;
    if (faction==QLCG_WATER_INHERIT) {
        if (!present) return true;
        memmove(claims->entries+i,claims->entries+i+1,(--claims->count-i)*sizeof(*claims->entries));
    } else {
        if (present && claims->entries[i].faction==faction) return true;
        if (!present) {
            if (claims->count>=QLCG_MAX_CHUNK_CLAIMS) return false;
            if (claims->count==claims->capacity) {
                size_t capacity=claims->capacity?claims->capacity*2:16;
                QlcgWaterEntry *items=realloc(claims->entries,capacity*sizeof(*items));
                if (!items) return false;
                claims->entries=items;
                claims->capacity=capacity;
            }
            memmove(claims->entries+i+1,claims->entries+i,(claims->count-i)*sizeof(*claims->entries));
            claims->count++;
        }
        claims->entries[i]=(QlcgWaterEntry){*target,faction};
    }
    if (previous>=0) claims->explicit_count[previous]--;
    if (faction>=0) claims->explicit_count[faction]++;
    w->water_claim_revision++;
    return true;
}

void qlcg_water_transfer_faction(MacroWorld *w,int from,int to) {
    struct QlcgWaterClaims *claims=w->water_claims;
    if (!claims || from==to || (unsigned)from>=MAX_FACTIONS || (unsigned)to>=MAX_FACTIONS) return;
    for (size_t i=0;i<claims->count;i++) if (claims->entries[i].faction==from)
        claims->entries[i].faction=(int16_t)to;
    for (size_t i=0;i<claims->sea_count;i++) if (claims->sea[i].faction==from)
        claims->sea[i].faction=(int16_t)to;
    claims->explicit_count[to]+=claims->explicit_count[from];
    claims->explicit_count[from]=0;
    qlcg_water_sea_index(claims);
    qlcg_water_district_changed(w);
}

void qlcg_water_remove_faction(MacroWorld *w,int faction) {
    struct QlcgWaterClaims *claims=w->water_claims;
    if (!claims || (unsigned)faction>=MAX_FACTIONS) return;
    size_t n=0;
    for (size_t i=0;i<claims->count;i++) {
        if (claims->entries[i].faction!=faction) claims->entries[n++]=claims->entries[i];
    }
    claims->count=n;
    claims->explicit_count[faction]=0;
    n=0;
    for (size_t i=0;i<claims->sea_count;i++) {
        if (claims->sea[i].faction!=faction) claims->sea[n++]=claims->sea[i];
    }
    claims->sea_count=n;
    qlcg_water_sea_index(claims);
    qlcg_water_district_changed(w);
}

int qlcg_water_land_owner(const MacroWorld *w,int cx,int cz) {
    if (!qlcg_claims_canonical(w,&cx,cz)) return -1;
    int id=qlcg_district_owner(w,cx,cz);
    if (id<0 && !w->chunk_claims && w->claim_faction) {
        int cell=qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE);
        if ((unsigned)cell<(unsigned)w->cell_count) id=w->claim_faction[cell];
    }
    return (unsigned)id<(unsigned)w->faction_count && qlcg_faction_has_territory(w->factions+id)?id:-1;
}

static double short_x(const MacroWorld *w,double origin,double x) {
    return qlcg_world_wrap_near_d(w,x,origin);
}

static bool shore_version(const MacroWorld *w,uint32_t *dirty,const double b[4],uint32_t revision,bool write) {
    double step=(double)w->circumference/w->columns;
    int x0=(int)floor(b[0]/step+w->columns*.5),x1=(int)floor(b[2]/step+w->columns*.5);
    int z0=qlcg_clampi((int)floor(b[1]/step+w->rows*.5),0,w->rows-1);
    int z1=qlcg_clampi((int)floor(b[3]/step+w->rows*.5),0,w->rows-1);
    if (qlcg_world_flat(w)) {x0=qlcg_clampi(x0,0,w->columns-1);x1=qlcg_clampi(x1,0,w->columns-1);}
    else if (x1-x0>=w->columns) {x0=0;x1=w->columns-1;}
    for (int z=z0;z<=z1;z++) for (int x=x0;x<=x1;x++) {
        int cell=qlcg_macro_index(w,x,z);
        if (write) dirty[cell]=revision;
        else if ((int32_t)(dirty[cell]-revision)>0) return false;
    }
    return true;
}

void qlcg_water_bounds_changed(MacroWorld *w,double x0,double z0,double x1,double z1) {
    struct QlcgWaterClaims *claims=w->water_claims;
    w->water_claim_revision++;
    if (claims && claims->shore_changes)
        shore_version(w,claims->shore_changes,(double[]){x0,z0,x1,z1},w->water_claim_revision,true);
}

void qlcg_water_shore_changed(MacroWorld *w,int x,int z) {
    qlcg_water_bounds_changed(w,x*(double)CHUNK_SIZE,z*(double)CHUNK_SIZE,
        (x+1.)*CHUNK_SIZE,(z+1.)*CHUNK_SIZE);
}

void qlcg_water_river_changed(MacroWorld *w,int cell) {
    if ((unsigned)cell>=(unsigned)w->cell_count) return;
    float x,z;
    qlcg_world_cell_center(w,cell,&x,&z);
    double radius=1.5*w->circumference/w->columns;
    qlcg_water_bounds_changed(w,x-radius,z-radius,x+radius,z+radius);
}

void qlcg_water_district_changed(MacroWorld *w) {
    if (w->water_claims && w->water_claims->shores)
        memset(w->water_claims->shores,0,WATER_SHORE_CACHE*sizeof(*w->water_claims->shores));
    w->water_claim_revision++;
}

static bool add_owner(int *owner,int id) {
    if (id<0 || (*owner>=0 && *owner!=id)) return false;
    *owner=id;
    return true;
}

static bool lake_wet_at(const MacroWorld *w,int body,double x,double z) {
    int cx=(int)floor(x/CHUNK_SIZE),cz=(int)floor(z/CHUNK_SIZE);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    if (body>=QLCG_OXBOW_BODY || w->delta_count || w->chunk_deltas) {
        QlcgOwnershipWater s=qlcg_surface_ownership_water(w,(float)x,(float)z);
        return s.kind==WATER_KIND_LAKE && s.body==body;
    }
    LakeShoreField s=qlcg_lake_field(w,x,z);
    return s.body==body && s.d<0 && s.d*s.bed>.02f;
}

static bool lake_wet_chunk(const MacroWorld *w,int body,int x,int z) {
    return lake_wet_at(w,body,(x+.5)*CHUNK_SIZE,(z+.5)*CHUNK_SIZE);
}

static bool lake_bank_owner(const MacroWorld *w,double x,double z,int *owner,unsigned *edges) {
    if (w->height && w->river_width) {
        QlcgOwnershipWater water=qlcg_surface_ownership_water(w,(float)x,(float)z);
        if (water.kind!=WATER_KIND_DRY) return true;
    }
    (*edges)++;
    return add_owner(owner,qlcg_water_land_owner(w,(int)floor(x/CHUNK_SIZE),(int)floor(z/CHUNK_SIZE)));
}

typedef struct { int x,z,width,height; } ShoreRect;

static bool lake_shore(const MacroWorld *w,int body,ShoreRect r,int *owner,unsigned *edges) {
    int xs[]={r.x,r.x+r.width/2,r.x+r.width},zs[]={r.z,r.z+r.height/2,r.z+r.height};
    unsigned wet=0;
    for (int j=0;j<3;j++) for (int i=0;i<3;i++) wet+=lake_wet_chunk(w,body,xs[i],zs[j]);
    int coarse=w->opt.chunks_per_cell/8;
    if (coarse<4) coarse=4;
    if (body>=QLCG_OXBOW_BODY) coarse=1;
    if ((wet==0 || wet==9) && r.width<=coarse && r.height<=coarse) return true;
    if (r.width>1 || r.height>1) {
        if (r.width>=r.height) {
            int left=r.width/2;
            return lake_shore(w,body,(ShoreRect){r.x,r.z,left,r.height},owner,edges) &&
                lake_shore(w,body,(ShoreRect){r.x+left,r.z,r.width-left,r.height},owner,edges);
        }
        int top=r.height/2;
        return lake_shore(w,body,(ShoreRect){r.x,r.z,r.width,top},owner,edges) &&
            lake_shore(w,body,(ShoreRect){r.x,r.z+top,r.width,r.height-top},owner,edges);
    }
    bool a=lake_wet_chunk(w,body,r.x,r.z),b=lake_wet_chunk(w,body,r.x+1,r.z),c=lake_wet_chunk(w,body,r.x,r.z+1);
    if (a!=b) {
        if (!lake_bank_owner(w,(r.x+a+.5)*CHUNK_SIZE,(r.z+.5)*CHUNK_SIZE,owner,edges)) return false;
    }
    if (a!=c) {
        if (!lake_bank_owner(w,(r.x+.5)*CHUNK_SIZE,(r.z+a+.5)*CHUNK_SIZE,owner,edges)) return false;
    }
    return true;
}

static bool lake_shore_complete(const MacroWorld *w,int body,const double bounds[4],int *owner,unsigned *edges) {
    int step=body>=QLCG_OXBOW_BODY?CHUNK_SIZE/4:CHUNK_SIZE;
    int x0=(int)floor(bounds[0]/step),z0=(int)floor(bounds[1]/step);
    int x1=(int)ceil(bounds[2]/step),z1=(int)ceil(bounds[3]/step);
    unsigned width=(unsigned)(x1-x0+1);
    uint8_t *row=malloc(width);
    if (!row) return false;
    for (unsigned i=0;i<width;i++) row[i]=(uint8_t)lake_wet_at(w,body,(x0+(double)i+.5)*step,(z0+.5)*step);
    bool ok=true;
    for (int z=z0+1;z<=z1 && ok;z++) {
        bool left=false;
        for (unsigned i=0;i<width && ok;i++) {
            double x=(x0+(double)i+.5)*step;
            bool wet=lake_wet_at(w,body,x,(z+.5)*step);
            if (i && wet!=left) ok=lake_bank_owner(w,x-(wet?step:0),(z+.5)*step,owner,edges);
            if (ok && wet!=(row[i]!=0))
                ok=lake_bank_owner(w,x,(z+.5-(wet?1:0))*step,owner,edges);
            left=wet;
            row[i]=(uint8_t)wet;
        }
    }
    free(row);
    return ok;
}

static int lake_owner(const MacroWorld *w,int body,double bounds[4]) {
    if (!body || !qlcg_water_lake_bounds(w,body,bounds)) return -1;
    int x=(int)floor(bounds[0]/CHUNK_SIZE),z=(int)floor(bounds[1]/CHUNK_SIZE);
    int end_x=(int)ceil(bounds[2]/CHUNK_SIZE),end_z=(int)ceil(bounds[3]/CHUNK_SIZE);
    int owner=-1;
    unsigned edges=0;
    if (end_x<=x || end_z<=z) return -1;
    return lake_shore(w,body,(ShoreRect){x,z,end_x-x,end_z-z},&owner,&edges) &&
        lake_shore_complete(w,body,bounds,&owner,&edges) && edges?owner:-1;
}

static bool bank_owner(const MacroWorld *w,double x0,double z0,double x1,double z1,int *owner,double bounds[4]) {
    bounds[0]=fmin(bounds[0],fmin(x0,x1)); bounds[1]=fmin(bounds[1],fmin(z0,z1));
    bounds[2]=fmax(bounds[2],fmax(x0,x1)); bounds[3]=fmax(bounds[3],fmax(z0,z1));
    double dx=(x1-x0)/CHUNK_SIZE,dz=(z1-z0)/CHUNK_SIZE;
    int x=(int)floor(x0/CHUNK_SIZE),z=(int)floor(z0/CHUNK_SIZE);
    int last_x=(int)floor(x1/CHUNK_SIZE),last_z=(int)floor(z1/CHUNK_SIZE);
    int sx=(dx>0)-(dx<0),sz=(dz>0)-(dz<0);
    double next_x=sx?(x+(sx>0)-x0/CHUNK_SIZE)/dx:INFINITY;
    double next_z=sz?(z+(sz>0)-z0/CHUNK_SIZE)/dz:INFINITY;
    for (;;) {
        if (!add_owner(owner,qlcg_water_land_owner(w,x,z))) return false;
        if (x==last_x && z==last_z) return true;
        if (x!=last_x && (next_x<=next_z || z==last_z)) {
            x+=sx;
            next_x+=1/fabs(dx);
        } else {
            z+=sz;
            next_z+=1/fabs(dz);
        }
    }
}

static int river_owner(const MacroWorld *w,const QlcgWaterTarget *target,double bounds[4]) {
    QlcgWaterSectionPoint p[QLCG_WATER_RIVER_POINTS];
    QlcgWaterTarget found;
    if (!qlcg_water_river_piece(w,&target->key,0,&found,p) ||
        !qlcg_water_same_key(&target->key,&found.key)) return -1;
    bounds[0]=bounds[2]=found.x; bounds[1]=bounds[3]=found.z;
    int owner=-1;
    for (int i=1;i<QLCG_WATER_RIVER_POINTS;i++) {
        const QlcgWaterSectionPoint *a=p+i-1,*b=p+i;
        if (!bank_owner(w,short_x(w,found.x,a->left_x),a->left_z,short_x(w,found.x,b->left_x),b->left_z,&owner,bounds) ||
            !bank_owner(w,short_x(w,found.x,a->right_x),a->right_z,short_x(w,found.x,b->right_x),b->right_z,&owner,bounds)) return -1;
    }
    return owner;
}

static int inland_owner(const MacroWorld *w,const QlcgWaterTarget *target) {
    QlcgWaterKey key=target->key;
    if (key.kind==WATER_KIND_LAKE) {
        if (!key.body) return -1;
        key.x=key.z=0;
    }
    struct QlcgWaterClaims *claims=qlcg_water_claims_ensure((MacroWorld *)w);
    QlcgWaterShore item={.key=key,.revision=w->water_claim_revision,.bounds={target->x,target->z,target->x,target->z}};
    if (claims && !claims->shores) claims->shores=calloc(WATER_SHORE_CACHE,sizeof(*claims->shores));
    if (claims && !claims->shore_changes) claims->shore_changes=calloc((size_t)w->cell_count,sizeof(*claims->shore_changes));
    uint32_t hash=qlcg_hash_u32((uint32_t)key.x^qlcg_hash_u32((uint32_t)key.z)^key.shape^(uint32_t)key.body);
    QlcgWaterShore *cached=claims && claims->shores && claims->shore_changes?claims->shores+hash%WATER_SHORE_CACHE:NULL;
    if (cached && qlcg_water_same_key(&cached->key,&key) &&
        shore_version(w,claims->shore_changes,cached->bounds,cached->revision,false)) return cached->faction;
    item.faction=key.kind==WATER_KIND_LAKE?lake_owner(w,key.body,item.bounds):river_owner(w,target,item.bounds);
    if (cached) *cached=item;
    return item.faction;
}

int qlcg_water_owner(const MacroWorld *w,const QlcgWaterTarget *target) {
    if (!w || !target || !w->opt.artificial_enabled || !w->faction_count) return -1;
    int id=qlcg_water_override(w,target);
    if (id==QLCG_WATER_INHERIT) {
        switch (target->key.kind) {
            case WATER_KIND_SEA: id=qlcg_water_sea_owner(w,target->key.x,target->key.z); break;
            case WATER_KIND_LAKE:
            case WATER_KIND_RIVER: id=inland_owner(w,target); break;
            default: id=-1; break;
        }
    }
    return (unsigned)id<(unsigned)w->faction_count && qlcg_faction_has_territory(w->factions+id)?id:-1;
}

const TerritoryFaction *qlcg_water_territory_at(const MacroWorld *w,double x,double z) {
    QlcgWaterTarget target;
    if (!w || !w->faction_count || !qlcg_water_target(w,x,z,&target)) return NULL;
    int id=qlcg_water_owner(w,&target);
    return id>=0?w->factions+id:NULL;
}

static bool point_owned(const MacroWorld *w,double x,double z,int faction) {
    QlcgWaterTarget spot;
    if (qlcg_water_target(w,x,z,&spot)) return qlcg_water_owner(w,&spot)==faction;
    return qlcg_water_land_owner(w,(int)floor(x/CHUNK_SIZE),(int)floor(z/CHUNK_SIZE))==faction;
}

static bool water_edge_owned(const MacroWorld *w,const QlcgWaterTarget *target,int dx,int dz,
                              double lateral,int faction) {
    double x=(target->key.x+.5)*CHUNK_SIZE,z=(target->key.z+.5)*CHUNK_SIZE;
    x+=dx*CHUNK_SIZE*.5+dz*lateral;
    z+=dz*CHUNK_SIZE*.5+dx*lateral;
    QlcgWaterTarget inside;
    return qlcg_water_target(w,x-dx*.125,z-dz*.125,&inside) &&
        qlcg_water_same_key(&target->key,&inside.key) && point_owned(w,x+dx*.125,z+dz*.125,faction);
}

static bool end_owned(const MacroWorld *w,const QlcgWaterTarget *target,
                      const QlcgWaterSectionPoint *a,const QlcgWaterSectionPoint *b,int faction) {
    double dx=short_x(w,b->x,a->x)-b->x,dz=a->z-b->z;
    double scale=2/fmax(.01,hypot(dx,dz));
    QlcgWaterTarget nearby;
    return qlcg_water_target(w,a->x+dx*scale,a->z+dz*scale,&nearby) &&
        !qlcg_water_same_key(&target->key,&nearby.key) && qlcg_water_owner(w,&nearby)==faction;
}

bool qlcg_water_can_claim(const MacroWorld *w,const QlcgWaterTarget *target,int faction) {
    if (!w || !target || (unsigned)faction>=(unsigned)w->faction_count ||
        !qlcg_faction_has_territory(w->factions+faction) || qlcg_water_owner(w,target)>=0) return false;
    if (target->key.kind==WATER_KIND_RIVER) {
        QlcgWaterTarget adjacent;
        for (int i=-1;i<=1;i+=2) if (qlcg_water_river_piece(w,&target->key,i,&adjacent,NULL) &&
            qlcg_water_owner(w,&adjacent)==faction) return true;
        QlcgWaterSectionPoint bank[QLCG_WATER_RIVER_POINTS];
        if (!qlcg_water_river_piece(w,&target->key,0,&adjacent,bank)) return false;
        int last=QLCG_WATER_RIVER_POINTS-1;
        if (end_owned(w,target,bank,bank+1,faction) || end_owned(w,target,bank+last,bank+last-1,faction)) return true;
        for (int i=0;i<QLCG_WATER_RIVER_POINTS;i++) {
            if (qlcg_water_land_owner(w,(int)floor(bank[i].left_x/CHUNK_SIZE),(int)floor(bank[i].left_z/CHUNK_SIZE))==faction ||
                qlcg_water_land_owner(w,(int)floor(bank[i].right_x/CHUNK_SIZE),(int)floor(bank[i].right_z/CHUNK_SIZE))==faction) return true;
        }
        return false;
    }
    for (int k=0;k<4;k++) {
        int dx=qlcg_claim_directions[k][0],dz=qlcg_claim_directions[k][1];
        double lateral=dx?target->z-(target->key.z+.5)*CHUNK_SIZE:target->x-(target->key.x+.5)*CHUNK_SIZE;
        if (water_edge_owned(w,target,dx,dz,lateral,faction)) return true;
        for (int i=-12;i<=12;i+=8) if (water_edge_owned(w,target,dx,dz,i,faction)) return true;
    }
    if (qlcg_water_land_owner(w,target->key.x,target->key.z)==faction) {
        double left=target->key.x*(double)CHUNK_SIZE,top=target->key.z*(double)CHUNK_SIZE;
        for (int z=4;z<CHUNK_SIZE;z+=8) for (int x=4;x<CHUNK_SIZE;x+=8) {
            QlcgWaterTarget spot;
            if (!qlcg_water_target(w,left+x,top+z,&spot)) return true;
        }
    }
    return false;
}

static bool expansion_at(const MacroWorld *w,double x,double z,int faction,QlcgWaterTarget *out) {
    return qlcg_water_target(w,x,z,out) && qlcg_water_can_claim(w,out,faction);
}

static bool expand_grid(const MacroWorld *w,int x,int z,int faction,QlcgWaterTarget *out) {
    for (int k=0;k<4;k++) {
        int nx=x+qlcg_claim_directions[k][0],nz=z+qlcg_claim_directions[k][1];
        if (expansion_at(w,(nx+.5)*CHUNK_SIZE,(nz+.5)*CHUNK_SIZE,faction,out)) return true;
    }
    return false;
}

bool qlcg_water_expansion_candidate(const MacroWorld *w,int faction,QlcgWaterTarget *out) {
    if (!w || !w->opt.artificial_enabled || !w->water || (unsigned)faction>=(unsigned)w->faction_count) return false;
    const struct QlcgWaterClaims *claims=w->water_claims;
    size_t count;
    const QlcgWaterEntry *entries=qlcg_water_entries(w,&count);
    if (!claims || !claims->explicit_count[faction]) count=0;
    for (size_t i=count;i>0;i--) {
        const QlcgWaterEntry *e=entries+i-1;
        if (e->faction!=faction) continue;
        if (e->target.key.kind==WATER_KIND_RIVER) {
            QlcgWaterTarget nearby;
            for (int k=1;k>=-1;k-=2) if (qlcg_water_river_piece(w,&e->target.key,k,&nearby,NULL) &&
                expansion_at(w,nearby.x,nearby.z,faction,out)) return true;
        }
        if (expand_grid(w,(int)floor(e->target.x/CHUNK_SIZE),(int)floor(e->target.z/CHUNK_SIZE),faction,out)) return true;
    }
    const QlcgSeaRun *runs=qlcg_water_sea_runs(w,&count);
    if (count && claims->sea_index_capacity>=count) {
        for (uint32_t at=claims->first_run[faction];at;at=claims->sea_next[at-1]) {
            const QlcgSeaRun *run=runs+at-1;
            if (expand_grid(w,run->x,run->z,faction,out) ||
                expand_grid(w,run->x+run->length-1,run->z,faction,out)) return true;
        }
    }
    const QlcgChunkClaim *land=qlcg_claims_list(w,&count);
    for (const QlcgChunkClaim *p=qlcg_claims_first(w,faction);p;p=p->next?land+p->next-1:NULL) {
        if (!p->edges && !w->districts) continue;
        if (expansion_at(w,(p->cx+.5)*CHUNK_SIZE,(p->cz+.5)*CHUNK_SIZE,faction,out) ||
            expand_grid(w,p->cx,p->cz,faction,out)) return true;
    }
    return qlcg_water_ai_coast(w,faction,out);
}
