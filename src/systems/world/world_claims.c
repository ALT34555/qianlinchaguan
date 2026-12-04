#include "world_town.h"
#include "world_claims.h"
#include "world_governance.h"
#include "world_polity.h"
#include "world_civ_internal.h"
#include "world_lot.h"
#include "world_delta.h"
#include "surface_internal.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const int qlcg_claim_directions[4][2]={{0,-1},{1,0},{0,1},{-1,0}};

struct WorldClaims {
    QlcgChunkClaim *items;
    uint32_t *index;
    size_t count,capacity,index_capacity,vacant_count,vacant_capacity;
    QlcgVacancy *vacant;
    uint32_t surface_revision,delta_version;
    uint32_t first[MAX_FACTIONS],last[MAX_FACTIONS],totals[MAX_FACTIONS];
    uint32_t first_boundary[MAX_FACTIONS];
};

bool qlcg_claims_canonical(const MacroWorld *w,int *cx,int cz) {
    int width=w->equator_chunks>0?w->equator_chunks:(int)lroundf(w->circumference/CHUNK_SIZE);
    int half=width/2;
    if(width<=0) return false;
    if(qlcg_world_flat(w)) return *cx>=-half&&*cx<half&&cz>=-half&&cz<half;
    if(cz < -width/4 || cz>=width/4) return false;
    *cx%=width;
    if(*cx< -half) *cx+=width;
    if(*cx>=half) *cx-=width;
    return true;
}

static size_t index_slot(const struct WorldClaims *claims,int cx,int cz) {
    const size_t mask=claims->index_capacity-1;
    size_t at=qlcg_hash_u32((unsigned)cx^qlcg_hash_u32((unsigned)cz))&mask;
    for(;claims->index[at];at=(at+1)&mask) {
        const QlcgChunkClaim *entry=claims->items+claims->index[at]-1;
        if(entry->cx==cx&&entry->cz==cz) break;
    }
    return at;
}

const QlcgChunkClaim *qlcg_claims_list(const MacroWorld *w,size_t *count) {
    *count=w->chunk_claims?w->chunk_claims->count:0;
    return *count?w->chunk_claims->items:NULL;
}

const QlcgChunkClaim *qlcg_claims_first(const MacroWorld *w,int faction) {
    const struct WorldClaims *claims=w->chunk_claims;
    if (!claims || (unsigned)faction>=MAX_FACTIONS || !claims->first[faction]) return NULL;
    return claims->items+claims->first[faction]-1;
}

const QlcgChunkClaim *qlcg_claims_at(const MacroWorld *w,int cx,int cz) {
    const struct WorldClaims *claims=w->chunk_claims;
    if(!claims||!claims->count||!qlcg_claims_canonical(w,&cx,cz)) return NULL;
    uint32_t entry=claims->index[index_slot(claims,cx,cz)];
    return entry?claims->items+entry-1:NULL;
}

bool qlcg_claims_reserve(MacroWorld *w,size_t count) {
    if(count>QLCG_MAX_CHUNK_CLAIMS) return false;
    if(!w->chunk_claims) {
        w->chunk_claims=calloc(1,sizeof(*w->chunk_claims));
        if(!w->chunk_claims) return false;
    }
    struct WorldClaims *claims=w->chunk_claims;
    if(count<=claims->capacity) return true;
    size_t capacity=claims->capacity?claims->capacity:16;
    while(capacity<count) capacity*=2;
    uint32_t *index=calloc(capacity*2,sizeof(*index));
    if(!index) return false;
    QlcgChunkClaim *items=realloc(claims->items,capacity*sizeof(*items));
    if(!items) {free(index);return false;}
    free(claims->index);
    claims->items=items;claims->index=index;
    claims->capacity=capacity;claims->index_capacity=capacity*2;
    for(size_t i=0;i<claims->count;i++) index[index_slot(claims,items[i].cx,items[i].cz)]=(uint32_t)(i+1);
    return true;
}

const QlcgVacancy *qlcg_claims_vacancies(const MacroWorld *w,size_t *count) {
    *count=w->chunk_claims?w->chunk_claims->vacant_count:0;
    return *count?w->chunk_claims->vacant:NULL;
}
static size_t vacancy_at(const struct WorldClaims *q,int x,int z) {
    size_t lo=0,hi=q->vacant_count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        QlcgVacancy v=q->vacant[mid];
        if (v.cz<z || (v.cz==z && v.cx<x)) lo=mid+1;else hi=mid;
    }
    return lo;
}
bool qlcg_claims_vacant(const MacroWorld *w,int x,int z) {
    const struct WorldClaims *q=w->chunk_claims;
    if (!q || !q->vacant_count) return false;
    size_t i=vacancy_at(q,x,z);
    return i<q->vacant_count && q->vacant[i].cx==x && q->vacant[i].cz==z;
}
bool qlcg_claims_set_vacant(MacroWorld *w,int x,int z,bool vacant) {
    struct WorldClaims *q=w->chunk_claims;
    if (!q || !qlcg_claims_canonical(w,&x,z)) return false;
    size_t i=vacancy_at(q,x,z);
    bool present=i<q->vacant_count && q->vacant[i].cx==x && q->vacant[i].cz==z;
    if (present==vacant) return true;
    if (vacant) {
        if (q->vacant_count+q->count>=QLCG_MAX_CHUNK_CLAIMS) return false;
        if (q->vacant_count==q->vacant_capacity) {
            size_t cap=q->vacant_capacity?2*q->vacant_capacity:8;
            QlcgVacancy *items=realloc(q->vacant,cap*sizeof(*items));
            if (!items) return false;
            q->vacant=items;q->vacant_capacity=cap;
        }
        memmove(q->vacant+i+1,q->vacant+i,(q->vacant_count-i)*sizeof(*q->vacant));
        q->vacant[i]=(QlcgVacancy){x,z};q->vacant_count++;
    } else memmove(q->vacant+i,q->vacant+i+1,(--q->vacant_count-i)*sizeof(*q->vacant));
    qlcg_district_claim_change(w,x,z,-1,vacant?1:-1);
    return true;
}
void qlcg_claims_clear(MacroWorld *w) {
    struct WorldClaims *claims=w->chunk_claims;
    if(!claims) return;
    w->claim_revision++;
    claims->count=claims->vacant_count=0;
    memset(claims->first_boundary,0,sizeof(claims->first_boundary));
    if(claims->index) memset(claims->index,0,claims->index_capacity*sizeof(*claims->index));
    memset(claims->first,0,sizeof(claims->first));
    memset(claims->last,0,sizeof(claims->last));
    memset(claims->totals,0,sizeof(claims->totals));
}

void qlcg_claims_dispose(struct WorldClaims *claims) {
    if (!claims) return;
    free(claims->vacant);
    free(claims->items);
    free(claims->index);
    free(claims);
}
void qlcg_claims_free(MacroWorld *w) {
    if (w->chunk_claims) w->claim_revision++;
    qlcg_claims_dispose(w->chunk_claims);
    w->chunk_claims=NULL;
}
bool qlcg_claims_copy_for_edit(MacroWorld *w,struct WorldClaims **original) {
    struct WorldClaims *src=w->chunk_claims;
    if (!src || !src->count) return false;
    struct WorldClaims *copy=malloc(sizeof(*copy));
    if (!copy) return false;
    *copy=*src;
    copy->vacant=src->vacant_capacity?malloc(src->vacant_capacity*sizeof(*copy->vacant)):NULL;
    if (src->vacant_capacity && !copy->vacant) {free(copy);return false;}
    if (src->vacant_count) memcpy(copy->vacant,src->vacant,src->vacant_count*sizeof(*copy->vacant));
    copy->items=malloc(src->capacity*sizeof(*copy->items));
    copy->index=malloc(src->index_capacity*sizeof(*copy->index));
    if (!copy->items || !copy->index) {qlcg_claims_dispose(copy);return false;}
    memcpy(copy->items,src->items,src->count*sizeof(*copy->items));
    memcpy(copy->index,src->index,src->index_capacity*sizeof(*copy->index));
    *original=src;w->chunk_claims=copy;return true;
}
void qlcg_claims_apply_land(MacroWorld *w,int cx,int cz,int faction,bool claimed) {
    qlcg_terrain_edit_claim(w,cx,cz,claimed,w->terrain_edit_day);
    if(!claimed && w->zone_count) qlcg_land_restore_purpose(w,cx,cz,faction,0);
    if (claimed && w->next_lot_expiry>0) qlcg_lot_claimed(w,cx,cz,faction);
}
static bool add_claim(MacroWorld *w,int cx,int cz,int faction,int type,bool preview) {
    if(faction<0||faction>=MAX_FACTIONS||(type!=QLCG_CENTER_CHUNK&&type!=QLCG_TERRITORY_CHUNK)||
       !qlcg_claims_canonical(w,&cx,cz)||qlcg_claims_at(w,cx,cz)) return false;
    if (faction<w->faction_count && w->factions[faction].active && w->factions[faction].provisional) return false;
    if (type==QLCG_CENTER_CHUNK && w->chunk_claims)
        for (uint32_t at=w->chunk_claims->first[faction];at;at=w->chunk_claims->items[at-1].next)
            if (w->chunk_claims->items[at-1].type==QLCG_CENTER_CHUNK) return false;
    size_t count=w->chunk_claims?w->chunk_claims->count:0;
    bool hole=qlcg_claims_vacant(w,cx,cz);
    if (w->chunk_claims && count+w->chunk_claims->vacant_count-(size_t)hole>=QLCG_MAX_CHUNK_CLAIMS) return false;
    if(!qlcg_claims_reserve(w,count+1)) return false;
    if (hole) qlcg_claims_set_vacant(w,cx,cz,false);
    struct WorldClaims *claims=w->chunk_claims;
    uint32_t entry=(uint32_t)(count+1);
    QlcgChunkClaim *claim=claims->items+count;
    *claim=(QlcgChunkClaim){.cx=cx,.cz=cz,.faction=(uint16_t)faction,.type=(uint8_t)type,.edges=15};
    claims->index[index_slot(claims,cx,cz)]=entry;
    claims->count++;
    claim->prev=claims->last[faction];
    if(claim->prev) claims->items[claim->prev-1].next=entry;
    else claims->first[faction]=entry;
    claims->last[faction]=entry;
    claims->totals[faction]++;
    w->claim_revision++;
    qlcg_district_claim_change(w,cx,cz,faction,1);
    if (!preview) {
        qlcg_claims_apply_land(w,cx,cz,faction,true);
        if (w->life_clock_ready) qlcg_governance_border(w,faction,cx,cz,w->last_civ_day);
    }
    for(int dir=0;dir<4;dir++) {
        int nx=cx+qlcg_claim_directions[dir][0],nz=cz+qlcg_claim_directions[dir][1];
        if(!qlcg_claims_canonical(w,&nx,nz)) continue;
        uint32_t neighbor=claims->index[index_slot(claims,nx,nz)];
        if(neighbor&&claims->items[neighbor-1].faction==faction) {
            claim->edges&=(uint8_t)~(1u<<dir);
            claims->items[neighbor-1].edges&=(uint8_t)~(1u<<((dir+2)%4));
        }
    }
    return true;
}

bool qlcg_claims_add(MacroWorld *w,int cx,int cz,int faction,int type) {
    return add_claim(w,cx,cz,faction,type,false);
}

bool qlcg_claims_transfer(MacroWorld *w,int cx,int cz,int from,int to,int type) {
    if ((unsigned)to>=(unsigned)w->faction_count || !qlcg_faction_has_territory(w->factions+to) ||
        !qlcg_claims_canonical(w,&cx,cz) ||
        (type!=QLCG_TERRITORY_CHUNK && type!=QLCG_CENTER_CHUNK)) return false;
    const QlcgChunkClaim *old=qlcg_claims_at(w,cx,cz);
    if (!old) {
        if (qlcg_district_owner(w,cx,cz)!=from || !qlcg_claims_add(w,cx,cz,to,type)) return false;
        qlcg_lot_transfer(w,cx,cz,from,to,false);
        qlcg_civ_transfer_farm(w,cx,cz,from,to);
        return true;
    }
    if (old->faction!=from) return false;
    struct WorldClaims *claims=w->chunk_claims;
    if (from==to && old->type==type) return true;
    if (type==QLCG_CENTER_CHUNK)
        for (uint32_t i=claims->first[to];i;i=claims->items[i-1].next)
            if (claims->items[i-1].type==QLCG_CENTER_CHUNK) return false;
    QlcgChunkClaim *claim=claims->items+(old-claims->items);
    bool old_center=claim->type==QLCG_CENTER_CHUNK;
    if (from!=to) {
        if (claim->prev) claims->items[claim->prev-1].next=claim->next;
        else claims->first[from]=claim->next;
        if (claim->next) claims->items[claim->next-1].prev=claim->prev;
        else claims->last[from]=claim->prev;
        uint32_t at=(uint32_t)(claim-claims->items)+1;
        claim->next=0;claim->prev=claims->last[to];
        if (claim->prev) claims->items[claim->prev-1].next=at;
        else claims->first[to]=at;
        claims->last[to]=at;
        claims->totals[from]--;claims->totals[to]++;
        claims->first_boundary[from]=claims->first_boundary[to]=0;
        claim->faction=(uint16_t)to;
        qlcg_district_transfer(w,cx,cz,from,to);
        qlcg_lot_transfer(w,cx,cz,from,to,old_center && type!=QLCG_CENTER_CHUNK);
        qlcg_civ_transfer_farm(w,cx,cz,from,to);
    }
    claim->type=(uint8_t)type;
    claim->edges=15;claim->blocked_edges=0;
    for (int dir=0;dir<4;dir++) {
        int nx=cx+qlcg_claim_directions[dir][0],nz=cz+qlcg_claim_directions[dir][1];
        if (!qlcg_claims_canonical(w,&nx,nz)) continue;
        uint32_t id=claims->index[index_slot(claims,nx,nz)];
        if (!id) continue;
        QlcgChunkClaim *neighbor=claims->items+id-1;
        uint8_t edge=(uint8_t)(1u<<((dir+2)%4));
        if (neighbor->faction==to) {
            neighbor->edges&=(uint8_t)~edge;
            claim->edges&=(uint8_t)~(1u<<dir);
        } else if (neighbor->faction==from) neighbor->edges|=edge;
        neighbor->blocked_edges&=(uint8_t)~edge;
        claims->first_boundary[neighbor->faction]=0;
    }
    w->claim_revision++;w->territory_revision++;
    if (old_center || type==QLCG_CENTER_CHUNK) {
        int cell=qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE);
        qlcg_claims_refresh_center_cell(w,cell);
    }
    qlcg_governance_border(w,to,cx,cz,w->last_civ_day);
    return true;
}

bool qlcg_claims_refresh_center_cell(MacroWorld *w,int cell) {
    if (!w->claim_faction || !w->claim_type || cell<0 || cell>=w->cell_count) return false;
    int owner=-1;
    for (int i=0;i<w->faction_count;i++) {
        if (qlcg_faction_has_territory(w->factions+i) && w->factions[i].flag_cell==cell) {owner=i;break;}
    }
    bool changed=owner!=w->claim_faction[cell];
    w->claim_faction[cell]=(int16_t)owner;
    w->claim_type[cell]=owner<0?0:QLCG_CENTER_CHUNK;
    return changed;
}

bool qlcg_claims_relocate_center(MacroWorld *w,int faction,int cx,int cz,int tx,int tz) {
    const QlcgChunkClaim *old=qlcg_claims_at(w,cx,cz);
    const QlcgChunkClaim *target=qlcg_claims_at(w,tx,tz);
    if (!target && old && old->faction==faction && old->type==QLCG_CENTER_CHUNK && qlcg_district_owner(w,tx,tz)==faction) {
        if (!qlcg_claims_add(w,tx,tz,faction,QLCG_TERRITORY_CHUNK)) return false;
        old=qlcg_claims_at(w,cx,cz);target=qlcg_claims_at(w,tx,tz);
    }
    if (!old || !target || old->faction!=faction || target->faction!=faction ||
        old->type!=QLCG_CENTER_CHUNK || target->type!=QLCG_TERRITORY_CHUNK) return false;
    w->chunk_claims->items[old-w->chunk_claims->items].type=QLCG_TERRITORY_CHUNK;
    w->chunk_claims->items[target-w->chunk_claims->items].type=QLCG_CENTER_CHUNK;
    w->claim_revision++;
    return true;
}

bool qlcg_claims_land(const MacroWorld *w,int cx,int cz) {
    if(!qlcg_claims_canonical(w,&cx,cz)) return false;
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
    if(!w->height) return w->water&&!w->water[qlcg_world_cell_at_wxz(w,x,z)];
    float ground,water;
    if(w->decor_ready) qlcg_sample_surface_point(w,x,z,&ground,&water,NULL,NULL,NULL,NULL,NULL,NULL);
    else qlcg_sample_surface_map(w,x,z,&ground,&water,NULL,NULL);
    return isfinite(ground)&&ground>water+.02f;
}

static void seed_neighbors(MacroWorld *w,const TerritoryFaction *f) {
    for(int dir=0;dir<4;dir++) {
        int x=f->cx+qlcg_claim_directions[dir][0],z=f->cz+qlcg_claim_directions[dir][1];
        if(qlcg_claims_land(w,x,z)) qlcg_claims_add(w,x,z,f->id,QLCG_TERRITORY_CHUNK);
    }
}

bool qlcg_claims_seed(MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !f || (unsigned)f->id>=MAX_FACTIONS) return false;
    int cells[12][2],used=0;
    for (int dz=-1;dz<=1;dz++) for (int dx=-1;dx<=1;dx++) {
        int x=f->cx+dx,z=f->cz+dz;
        if (!qlcg_claims_canonical(w,&x,z) || !qlcg_claims_land(w,x,z) || qlcg_district_owner(w,x,z)>=0) return false;
        cells[used][0]=x;cells[used++][1]=z;
    }
    static const int rim[][2]={
        {-2,-2},{-1,-2},{0,-2},{1,-2},{2,-2},{2,-1},{2,0},{2,1},
        {2,2},{1,2},{0,2},{-1,2},{-2,2},{-2,1},{-2,0},{-2,-1}
    };
    enum { RIM_SIZE=sizeof(rim)/sizeof(rim[0]) };
    int order[RIM_SIZE];
    for (int i=0;i<RIM_SIZE;i++) order[i]=i;
    uint32_t seed=qlcg_hash_str(f->uid)^w->opt.seed;
    for (int i=0;i<RIM_SIZE && used<12;i++) {
        seed=qlcg_hash_u32(seed+(uint32_t)i);
        int j=i+(int)(seed%(unsigned)(RIM_SIZE-i)),edge=order[j];
        order[j]=order[i];
        int x=f->cx+rim[edge][0],z=f->cz+rim[edge][1];
        if (qlcg_claims_canonical(w,&x,z) && qlcg_claims_land(w,x,z) && qlcg_district_owner(w,x,z)<0) {
            cells[used][0]=x;cells[used++][1]=z;
        }
    }
    size_t count;
    qlcg_claims_list(w,&count);
    if (used!=12) return false;
    for (int i=0;i<12;i++) for (int j=0;j<i;j++)
        if (cells[i][0]==cells[j][0] && cells[i][1]==cells[j][1]) return false;
    if (!qlcg_claims_reserve(w,count+12)) return false;
    if (!qlcg_claims_add(w,f->cx,f->cz,f->id,QLCG_CENTER_CHUNK)) return false;
    for (int i=0;i<12;i++) if (i!=4)
        qlcg_claims_add(w,cells[i][0],cells[i][1],f->id,QLCG_TERRITORY_CHUNK);
    return true;
}

bool qlcg_claims_candidate(MacroWorld *w,int faction,int *cx,int *cz) {
    struct WorldClaims *claims=w->chunk_claims;
    if(!claims||faction<0||faction>=MAX_FACTIONS) return false;
    if(claims->surface_revision!=w->surface_revision||claims->delta_version!=w->delta_version) {
        for(size_t i=0;i<claims->count;i++) claims->items[i].blocked_edges=0;
        claims->surface_revision=w->surface_revision;
        claims->delta_version=w->delta_version;
    }
    uint32_t first=claims->first_boundary[faction];
    if (!first) first=claims->first[faction];
    while (first && !claims->items[first-1].edges) first=claims->items[first-1].next;
    claims->first_boundary[faction]=first;
    for(uint32_t at=first;at;at=claims->items[at-1].next) {
        QlcgChunkClaim *claim=claims->items+at-1;
        if (!(claim->edges & ~claim->blocked_edges)) continue;
        for(int dir=0;dir<4;dir++) {
            uint8_t edge=(uint8_t)(1u<<dir);
            if(!(claim->edges&edge)||(claim->blocked_edges&edge)) continue;
            int x=claim->cx+qlcg_claim_directions[dir][0],z=claim->cz+qlcg_claim_directions[dir][1];
            if(qlcg_district_owner(w,x,z)>=0) continue;
            if(qlcg_claims_land(w,x,z)) {
                *cx=x;*cz=z;return true;
            }
            claim->blocked_edges|=edge;
        }
    }
    return qlcg_district_frontier(w,faction,cx,cz);
}

int qlcg_claims_count(const MacroWorld *w,int faction) {
    return w->chunk_claims&&faction>=0&&faction<MAX_FACTIONS?w->chunk_claims->totals[faction]:0;
}

static void unindex(struct WorldClaims *claims,int cx,int cz) {
    size_t at=index_slot(claims,cx,cz),mask=claims->index_capacity-1;
    claims->index[at]=0;
    for (at=(at+1)&mask;claims->index[at];at=(at+1)&mask) {
        uint32_t entry=claims->index[at];
        const QlcgChunkClaim *c=claims->items+entry-1;
        claims->index[at]=0;
        claims->index[index_slot(claims,c->cx,c->cz)]=entry;
    }
}

static void remove_claim(MacroWorld *w,size_t slot,uint32_t day,bool preview) {
    struct WorldClaims *claims=w->chunk_claims;
    QlcgChunkClaim old=claims->items[slot];
    claims->first_boundary[old.faction]=0;
    if (old.prev) claims->items[old.prev-1].next=old.next;
    else claims->first[old.faction]=old.next;
    if (old.next) claims->items[old.next-1].prev=old.prev;
    else claims->last[old.faction]=old.prev;
    claims->totals[old.faction]--;
    w->claim_revision++;
    qlcg_district_claim_change(w,old.cx,old.cz,old.faction,-1);
    unindex(claims,old.cx,old.cz);
    size_t last=--claims->count;
    if (slot!=last) {
        QlcgChunkClaim moved=claims->items[last];
        claims->first_boundary[moved.faction]=0;
        uint32_t id=(uint32_t)(slot+1);
        claims->index[index_slot(claims,moved.cx,moved.cz)]=id;
        if (moved.prev) claims->items[moved.prev-1].next=id;
        else claims->first[moved.faction]=id;
        if (moved.next) claims->items[moved.next-1].prev=id;
        else claims->last[moved.faction]=id;
        claims->items[slot]=moved;
    }
    for (int dir=0;dir<4;dir++) {
        int x=old.cx+qlcg_claim_directions[dir][0],z=old.cz+qlcg_claim_directions[dir][1];
        if (!qlcg_claims_canonical(w,&x,z)) continue;
        uint32_t id=claims->index[index_slot(claims,x,z)];
        if (!id) continue;
        QlcgChunkClaim *c=claims->items+id-1;
        uint8_t edge=(uint8_t)(1u<<((dir+2)%4));
        c->edges|=edge;c->blocked_edges&=(uint8_t)~edge;
    }
    if (!preview) {
        qlcg_terrain_edit_claim(w,old.cx,old.cz,false,day);
        if(w->zone_count) qlcg_land_restore_purpose(w,old.cx,old.cz,old.faction,0);
    }
}

static bool release_claim(MacroWorld *w,int cx,int cz,int faction,bool preview) {
    const QlcgChunkClaim *removed=qlcg_claims_at(w,cx,cz);
    if ((removed && removed->type==QLCG_CENTER_CHUNK) || qlcg_district_owner(w,cx,cz)!=faction) return false;
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    if (w->districts) {
        int cell=qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE);
        if (qlcg_district_base_owner(w,cell,cx,cz)>=0 && !qlcg_claims_set_vacant(w,cx,cz,true)) return false;
    }
    if (removed) remove_claim(w,(size_t)(removed-w->chunk_claims->items),w->terrain_edit_day,preview);
    else if (!preview) qlcg_claims_apply_land(w,cx,cz,faction,false);
    return true;
}

bool qlcg_claims_release(MacroWorld *w,int cx,int cz,int faction) {
    return release_claim(w,cx,cz,faction,false);
}
bool qlcg_claims_plan(MacroWorld *w,int cx,int cz,int faction,bool claimed) {
    if (!w || (unsigned)faction>=(unsigned)w->faction_count ||
        !qlcg_faction_has_territory(w->factions+faction) ||
        (claimed && qlcg_main_flag_at(w,cx,cz,NULL))) return false;
    return claimed?add_claim(w,cx,cz,faction,QLCG_TERRITORY_CHUNK,true):release_claim(w,cx,cz,faction,true);
}
void qlcg_claims_remove_faction(MacroWorld *w,int faction,uint32_t day) {
    struct WorldClaims *claims=w->chunk_claims;
    if (!claims || faction<0 || faction>=MAX_FACTIONS) return;
    while (claims->first[faction]) remove_claim(w,claims->first[faction]-1,day,false);
}
