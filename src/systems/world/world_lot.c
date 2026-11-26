#include "world_town.h"
#include "world_lot.h"
#include "world_polity.h"
#include "world_delta.h"
#include "surface_stream.h"
#include "systems/dolls/doll_life.h"
#include "systems/dolls/doll_caravan.h"
#include "model/editor_buildings.h"
#include "model/flag_plot.h"
#include "world_claims.h"
#include "climate_season.h"
#include <limits.h>
#include "world_infinite.h"
#include "model/plant_material.h"
#include "model/plant_def.h"
#include "world_settlement.h"
#include "core/binary.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static size_t lot_slot(QlcgLotEntry *const *index,size_t capacity,int cx,int cz) {
    size_t at=qlcg_hash_u32((uint32_t)cx*73856093u^(uint32_t)cz*19349663u)&(capacity-1);
    while (index[at] && (index[at]->cx!=cx || index[at]->cz!=cz)) at=(at+1)&(capacity-1);
    return at;
}

static bool lot_reserve(MacroWorld *w,size_t count) {
    if (count<=w->lot_capacity/2) return true;
    size_t capacity=w->lot_capacity?w->lot_capacity:16;
    while (count>capacity/2) capacity*=2;
    QlcgLotEntry **index=calloc(capacity,sizeof(*index));
    if (!index) return false;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) index[lot_slot(index,capacity,e->cx,e->cz)]=e;
    free(w->lot_index);
    w->lot_capacity=capacity;
    w->lot_index=index;
    return true;
}

static QlcgLotEntry *lot_find(const MacroWorld *w,int cx,int cz) {
    if (w->lot_index) return w->lot_index[lot_slot(w->lot_index,w->lot_capacity,cx,cz)];
    for (QlcgLotEntry *e=w->lots;e && e->cz<=cz;e=e->next)
        if (e->cx==cx && e->cz==cz) return e;
    return NULL;
}

static void lot_index_add(MacroWorld *w,QlcgLotEntry *e) {
    if (w->lot_index) w->lot_index[lot_slot(w->lot_index,w->lot_capacity,e->cx,e->cz)]=e;
    w->lot_count++;
    w->spanning_lots+=e->lot.extra_x || e->lot.extra_z;
}

static void lot_index_remove(MacroWorld *w,const QlcgLotEntry *e) {
    w->lot_count--;
    w->spanning_lots-=e->lot.extra_x || e->lot.extra_z;
    QlcgLotEntry **index=w->lot_index;
    if (!index) return;
    size_t mask=w->lot_capacity-1,at=lot_slot(index,w->lot_capacity,e->cx,e->cz);
    index[at]=NULL;
    for (at=(at+1)&mask;index[at];at=(at+1)&mask) {
        QlcgLotEntry *next=index[at];
        index[at]=NULL;
        index[lot_slot(index,w->lot_capacity,next->cx,next->cz)]=next;
    }
}

const QlcgLotEntry *qlcg_lot_entry(const MacroWorld *w,int cx,int cz) {
    return w && w->lots && qlcg_claims_canonical(w,&cx,cz)?lot_find(w,cx,cz):NULL;
}
const QlcgLot *qlcg_lot_local(const MacroWorld *w,int cx,int cz) {
    const QlcgLotEntry *e=qlcg_lot_entry(w,cx,cz);
    return e?&e->lot:NULL;
}
void qlcg_lot_accept_plan(MacroWorld *w,int cx,int cz,bool instant) {
    QlcgLotEntry *e=lot_find(w,cx,cz);
    bool changed=false;
    for (int i=0;e && i<e->lot.count;i++) {
        QlcgSettlementPart *p=e->lot.parts+i;
        if (!p->planned) continue;
        p->planned=false;
        if (!instant) qlcg_lot_start_part(p);
        changed=true;
    }
    if (changed) e->lot.revision=++w->territory_revision;
}
const QlcgLot *qlcg_lot_at(const MacroWorld *w,int cx,int cz) {
    if (!w || (!w->lots && !w->planes)) return NULL;
    if (!qlcg_world_flat(w)) return qlcg_lot_local(w,cx,cz);
    double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE;
    const MacroWorld *owner=qlcg_infinite_resolve(w,x,z,&x,&z);
    return qlcg_lot_local(owner,(int)floor(x/CHUNK_SIZE),(int)floor(z/CHUNK_SIZE));
}
const QlcgLot *qlcg_lot_scene_at(const MacroWorld *w,int cx,int cz) {
    if (!w || (!w->lots && !w->caravan_sites && !w->planes)) return NULL;
    if (qlcg_world_flat(w)) {
        double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE;
        w=qlcg_infinite_resolve(w,x,z,&x,&z);
        if (!w) return NULL;
        cx=(int)floor(x/CHUNK_SIZE);cz=(int)floor(z/CHUNK_SIZE);
    }
    const QlcgLot *lot=qlcg_lot_local(w,cx,cz);
    return lot?lot:qlcg_caravan_site(w,cx,cz);
}
const QlcgLot *qlcg_lot_neighbor(const MacroWorld *w,const QlcgLot *lot,int cx,int cz,int dx,int dz) {
    if(!lot || lot->type!=LOT_CUSTOM) return NULL;
    int x=lot->offset_x+dx,z=lot->offset_z+dz;
    if(x<0 || z<0 || x>lot->extra_x || z>lot->extra_z) return NULL;
    const QlcgLot *next=qlcg_lot_at(w,cx+dx,cz+dz);
    return next && next->type==LOT_CUSTOM && next->offset_x==x && next->offset_z==z &&
        next->extra_x==lot->extra_x && next->extra_z==lot->extra_z?next:NULL;
}
int qlcg_lot_crew_limit(int level) {
    return 5+3*level;
}
static QlcgLotEntry *project_member(const MacroWorld *w,const QlcgLot *anchor,int cx,int cz,int x,int z) {
    cx+=x;cz+=z;
    if (!qlcg_claims_canonical(w,&cx,cz)) return NULL;
    QlcgLotEntry *e=lot_find(w,cx,cz);
    return e && e->lot.type==anchor->type && e->lot.extra_x==anchor->extra_x && e->lot.extra_z==anchor->extra_z &&
        e->lot.offset_x==x && e->lot.offset_z==z?e:NULL;
}
void qlcg_lot_work_amount(const MacroWorld *w,int cx,int cz,const QlcgLot *lot,int *total,int *left) {
    *total=*left=0;
    if (!w || !lot) return;
    int64_t planned=0,pending=0;
    cx-=lot->offset_x;cz-=lot->offset_z;
    for (int z=0;z<=lot->extra_z;z++) for (int x=0;x<=lot->extra_x;x++) {
        QlcgLotEntry *e=project_member(w,lot,cx,cz,x,z);
        for (int i=0;e && i<e->lot.count;i++) {
            planned+=e->lot.parts[i].work_total;pending+=e->lot.parts[i].work_left;
        }
    }
    *total=planned>INT_MAX?INT_MAX:(int)planned;
    *left=pending>INT_MAX?INT_MAX:(int)pending;
}
static void lot_relative(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz,float *x,float *z) {
    *x+=(cx+.5f)*CHUNK_SIZE-f->wx;
    *z+=(cz+.5f)*CHUNK_SIZE-f->wz;
    if (!qlcg_world_flat(w) && w->circumference>0) *x=remainderf(*x,w->circumference);
}

void qlcg_lot_assign_crew(const MacroWorld *w,const TerritoryFaction *f,uint32_t carpenters,uint32_t masons,QlcgConstructionCrew *crew) {
    *crew=(QlcgConstructionCrew){0};
    uint32_t available=carpenters|masons;
    int slot=0;
    for (const QlcgLotEntry *site=w->lots;available && site;site=site->next) {
        const QlcgLot *anchor=&site->lot;
        if (site->faction!=f->id || anchor->offset_x || anchor->offset_z ||
            (anchor->type!=LOT_PRESET && anchor->type!=LOT_CUSTOM)) continue;
        int capacity=-1;
        for (int z=0;available && capacity && z<=anchor->extra_z;z++) for (int x=0;available && capacity && x<=anchor->extra_x;x++) {
            QlcgLotEntry *e=project_member(w,anchor,site->cx,site->cz,x,z);
            if (!e || e->faction!=f->id) continue;
            for (int i=0;available && capacity && i<e->lot.count;i++) {
                const QlcgSettlementPart *p=e->lot.parts+i;
                if (!p->work_left) continue;
                if (capacity<0) capacity=qlcg_lot_crew_limit(qlcg_lot_energy(w,site->cx,site->cz,anchor,NULL)-1);
                const QlcgBuildingModel *m=qlcg_lot_model(p->model);
                float half_x=(float)fmax(m->plot_size[0]*.5,fmax(-m->bounds_min[0],m->bounds_max[0]))*p->scale+.75f;
                float half_z=(float)fmax(m->plot_size[2]*.5,fmax(-m->bounds_min[2],m->bounds_max[2]))*p->scale+.75f;
                float cx=p->x,cz=p->z;
                lot_relative(w,f,e->cx,e->cz,&cx,&cz);
                float c=cosf(p->yaw),s=sinf(p->yaw);
                for (int n=0;available && capacity && n<p->work_left;n++) {
                    while (!(available&(1u<<slot))) slot++;
                    uint32_t bit=1u<<slot;
                    float dx=cosf(slot*2.39996323f),dz=sinf(slot*2.39996323f),edge=fmaxf(fabsf(dx),fabsf(dz));
                    dx=dx*half_x/edge;dz=dz*half_z/edge;
                    float ox=c*dx-s*dz,oz=s*dx+c*dz;
                    crew->workers[slot]=(QlcgWorkstation){e->cx,e->cz,i,cx+ox,cz+oz,atan2f(-ox,-oz)};
                    crew->slots|=bit;available&=~bit;capacity--;
                    if (carpenters&bit) crew->carpenters++;else crew->masons++;
                }
            }
        }
    }
}
void qlcg_lot_work_day(MacroWorld *w,const QlcgConstructionCrew *crew) {
    if (!crew || !crew->slots) return;
    uint32_t stamp=++w->construction_revision;
    for (int i=0;i<QLCG_CIV_POP_MAX;i++) if (crew->slots&(1u<<i)) {
        const QlcgWorkstation *job=crew->workers+i;
        QlcgLotEntry *e=lot_find(w,job->cx,job->cz);
        if (!e || (unsigned)job->part>=(unsigned)e->lot.count) continue;
        QlcgSettlementPart *p=e->lot.parts+job->part;
        if (!p->work_left) continue;
        e->lot.work_revision=stamp;
        if (!--p->work_left) e->lot.revision=++w->territory_revision;
    }
}
bool qlcg_lot_copy(QlcgLot *out,const QlcgLot *src) {
    QlcgLot copy=src?*src:(QlcgLot){.type=LOT_LAND};
    copy.parts=NULL;
    if(copy.count) {
        copy.parts=malloc((size_t)copy.count*sizeof(*copy.parts));
        if(!copy.parts) return false;
        memcpy(copy.parts,src->parts,(size_t)copy.count*sizeof(*copy.parts));
    }
    *out=copy;
    return true;
}
static bool valid(const QlcgLot *lot) {
    if(lot->type!=LOT_CUSTOM && lot->type!=LOT_PRESET && lot->type!=LOT_LAND && lot->type!=LOT_FLAG &&
        (lot->type<9010 || lot->type>9019)) return false;
    if(lot->extra_x>=LOT_MAX_SIDE || lot->extra_z>=LOT_MAX_SIDE || lot->offset_x>lot->extra_x ||
       lot->offset_z>lot->extra_z || (lot->type!=LOT_CUSTOM && (lot->extra_x || lot->extra_z))) return false;
    if(lot->pack<0 || lot->pack>=qlcg_lot_style_count() || lot->turn<0 || lot->turn>3 ||
       !(fabsf(lot->flag_x)<=16 && fabsf(lot->flag_z)<=16) || lot->count<0 || lot->count>UINT16_MAX ||
       (lot->count && (!lot->parts || (lot->type!=LOT_CUSTOM && lot->type!=LOT_PRESET && lot->type!=LOT_FLAG)))) return false;
    if (lot->flag_phase>QLCG_FLAG_READY || lot->flag_level>QLCG_CIV_LEVEL_MAX ||
        !isfinite(lot->flag_complete_day) ||
        (lot->flag_phase!=QLCG_FLAG_BUILDING && lot->flag_complete_day!=0)) return false;
    if ((lot->flag_underlay_land || lot->flag_default_camp) && lot->type!=LOT_FLAG) return false;
    if (lot->type==LOT_FLAG && (!lot->flag_phase || lot->count>1 ||
        (lot->flag_phase==QLCG_FLAG_BARE && lot->count))) return false;
    for(int i=0;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        if (lot->type==LOT_FLAG && (qlcg_flag_plot_level(p->model)!=qlcg_clampi(lot->flag_level,0,3) || p->work_total)) return false;
        if((p->model>=LOT_SITE_BASE && !(lot->type==LOT_FLAG && qlcg_flag_plot_level(p->model)>=0)) || p->work_left>p->work_total || !qlcg_lot_model(p->model) || !(fabsf(p->x)<=(p->parent>=0 && lot->extra_x?48:16) &&
           fabsf(p->z)<=(p->parent>=0 && lot->extra_z?48:16) && fabsf(p->y)<=64 &&
           fabsf(p->yaw)<=16 && p->scale>=.05f && p->scale<=4) || p->slot < -1 || p->slot>15 ||
           (p->flags&~(QLCG_PART_FLAT|QLCG_PART_SLOPE|QLCG_PART_ANCHOR)) ||
           ((p->flags&QLCG_PART_ANCHOR) && (p->parent>=0 || !isfinite(p->base_y) || !isfinite(p->slope_x) || !isfinite(p->slope_z))) || p->parent < -1 || p->parent>=i) return false;
    }
    return true;
}
/* 交换节点以支持无分配回滚。 */
static bool lot_before(const QlcgLotEntry *a,const QlcgLotEntry *b) {
    return a->cz<b->cz || (a->cz==b->cz && a->cx<b->cx);
}
static void lot_unlink(MacroWorld *w,QlcgLotEntry *e) {
    if (e->prev) e->prev->next=e->next;else w->lots=e->next;
    if (e->next) e->next->prev=e->prev;
    e->prev=e->next=NULL;
    lot_index_remove(w,e);
}
/* 交换节点的数据，保留地块遍历顺序 */
static bool swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **entry) {
    QlcgLotEntry *old=lot_find(owner,cx,cz);
    QlcgLotEntry *replacement=*entry;
    if (old && replacement) {
        QlcgLotEntry previous=*old;
        owner->spanning_lots-=old->lot.extra_x || old->lot.extra_z;
        old->lot=replacement->lot;old->faction=replacement->faction;old->expires=replacement->expires;
        owner->spanning_lots+=old->lot.extra_x || old->lot.extra_z;
        *replacement=previous;replacement->prev=replacement->next=NULL;
        old->lot.revision=++owner->territory_revision;
        return true;
    }
    if (old) {
        lot_unlink(owner,old);
        *entry=old;
        owner->territory_revision++;
    } else if (replacement) {
        if (!lot_reserve(owner,owner->lot_count+1)) return false;
        replacement->cx=cx;replacement->cz=cz;
        QlcgLotEntry *prev=NULL,*next=owner->lots;
        if (!owner->seeding_lots) {
            while (next && lot_before(next,replacement)) {prev=next;next=next->next;}
        }
        replacement->prev=prev;replacement->next=next;
        if (prev) prev->next=replacement;else owner->lots=replacement;
        if (next) next->prev=replacement;
        replacement->lot.revision=++owner->territory_revision;
        lot_index_add(owner,replacement);
        *entry=NULL;
    }
    return true;
}
static QlcgLotEntry *merge_lots(QlcgLotEntry *left,QlcgLotEntry *right) {
    QlcgLotEntry *sorted=NULL,**tail=&sorted;
    while (left && right) {
        QlcgLotEntry **first=lot_before(left,right)?&left:&right;
        *tail=*first;
        *first=(*first)->next;
        tail=&(*tail)->next;
    }
    *tail=left?left:right;
    return sorted;
}
static QlcgLotEntry *sort_lots(QlcgLotEntry *list,size_t count) {
    if (count<2) return list;
    size_t middle=count/2;
    QlcgLotEntry *last=list;
    for (size_t i=1;i<middle;i++) last=last->next;
    QlcgLotEntry *right=last->next;
    last->next=NULL;
    return merge_lots(sort_lots(list,middle),sort_lots(right,count-middle));
}
static void link_lot_predecessors(MacroWorld *w) {
    QlcgLotEntry *prev=NULL;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) {e->prev=prev;prev=e;}
}
void qlcg_lot_finish_seeding(MacroWorld *w) {
    w->seeding_lots=false;
    w->lots=sort_lots(w->lots,w->lot_count);
    link_lot_predecessors(w);
}
bool qlcg_lot_swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **entry) {
    if (!owner || !entry || !qlcg_claims_canonical(owner,&cx,cz)) return false;
    const QlcgChunkClaim *claim=qlcg_claims_at(owner,cx,cz);
    const QlcgLotEntry *old=lot_find(owner,cx,cz);
    if ((claim && claim->type==QLCG_FLAG_CHUNK) || (old && old->lot.flag_phase) ||
        (*entry && ((*entry)->lot.flag_phase || (*entry)->lot.type==LOT_FLAG))) return false;
    return swap_entry(owner,cx,cz,entry);
}

static bool exchange_owned(MacroWorld *w,QlcgCivTerritory t,QlcgLotEntry **entry) {
    MacroWorld *owner=(MacroWorld *)t.owner;
    if (!qlcg_claims_canonical(owner,&t.cx,t.cz) || (*entry && !valid(&(*entry)->lot))) return false;
    if (*entry) (*entry)->faction=t.faction->id;
    if (!qlcg_lot_swap_entry(owner,t.cx,t.cz,entry)) return false;
    if (owner!=w) w->territory_revision++;
    return true;
}
bool qlcg_lot_exchange(MacroWorld *w,int cx,int cz,QlcgLotEntry **entry) {
    QlcgCivTerritory t;
    return w && entry && w->opt.artificial_enabled &&
        qlcg_civ_territory_at(w,cx,cz,&t) && (t.faction->is_player || qlcg_civ_player_is_leader(t.owner,t.faction)) && exchange_owned(w,t,entry);
}
bool qlcg_lot_commit(MacroWorld *w,int cx,int cz,const QlcgLot *lot) {
    QlcgLotEntry *e=NULL;
    if(lot) {
        e=calloc(1,sizeof(*e));
        if(!e || !qlcg_lot_copy(&e->lot,lot)) {free(e);return false;}
        QlcgCivTerritory t;
        if (lot->type>=9010 && lot->type<=9019 && !lot->farm_frozen && qlcg_civ_territory_at(w,cx,cz,&t) &&
            t.owner->last_civ_day!=INT_MIN) {
            const QlcgLot *old=qlcg_lot_local(t.owner,t.cx,t.cz);
            e->lot.farm_sown=true;
            e->lot.farm_sown_day=old && old->type==lot->type && !strcmp(old->crop,lot->crop) && old->farm_sown?
                old->farm_sown_day:t.owner->last_civ_day;
        }
    }
    bool ok=qlcg_lot_exchange(w,cx,cz,&e);
    if(e) {free(e->lot.parts);free(e);}
    return ok;
}
static bool vacant_land(const MacroWorld *w,int cx,int cz);

static int flag_tier(const TerritoryFaction *f) {
    return qlcg_clampi(f->level,0,3);
}
static double flag_day(const MacroWorld *owner) {
    return owner->life_clock_ready ? owner->life_minute/1440. :
        owner->last_civ_day==INT_MIN ? 0. : owner->last_civ_day;
}
static bool flag_empty(const QlcgLotEntry *e) {
    return !e || (e->lot.type==LOT_LAND && !e->lot.count && !e->lot.has_chair && !e->lot.natural_camp);
}
static bool flag_piece(QlcgLot *lot,QlcgFlagPhase phase,int level,double complete) {
    QlcgSettlementPart part;
    bool display=phase!=QLCG_FLAG_BARE &&
        qlcg_flag_plot_part(qlcg_clampi(level,0,3),lot->seed,phase==QLCG_FLAG_BUILDING,lot->turn,&part);
    if (!display && phase==QLCG_FLAG_READY) return false;
    QlcgSettlementPart *parts=display ? malloc(sizeof(*parts)) : NULL;
    if (display && !parts) return false;
    if (parts) {
        *parts=part;
        parts->x=lot->flag_x;parts->z=lot->flag_z;
    }
    free(lot->parts);lot->parts=parts;lot->count=display;
    lot->flag_phase=(uint8_t)phase;lot->flag_level=(uint8_t)level;lot->flag_complete_day=complete;
    return true;
}
static float flag_offset_limit(int level) {
    return level>=3 ? 4.f : 8.f;
}
static void flag_position(MacroWorld *w,TerritoryFaction *f,int cx,int cz,float x,float z) {
    int old=f->flag_cell;
    bool moved=f->cx!=cx || f->cz!=cz;
    f->cx=cx;f->cz=cz;
    f->wx=(cx+.5f)*CHUNK_SIZE+x;f->wz=(cz+.5f)*CHUNK_SIZE+z;
    int cell=qlcg_world_cell_at_wxz(w,f->wx,f->wz);
    f->flag_cell=cell;
    if (w->chunk_claims) {
        if (old!=cell) qlcg_claims_refresh_flag_cell(w,old);
        bool changed=qlcg_claims_refresh_flag_cell(w,cell);
        if (w->jurisdiction && (old!=cell || changed)) qlcg_polity_jurisdictions(w);
        else if (moved && w->districts) qlcg_district_index(w);
        return;
    }
    if (!w->claim_faction || !w->claim_type) return;
    if (old!=cell && old>=0 && old<w->cell_count && w->claim_faction[old]==f->id && w->claim_type[old]==QLCG_FLAG_CHUNK) {
        w->claim_type[old]=QLCG_TERRITORY_CHUNK;
        if (w->chunk_type && w->chunk_type[old]==9001) w->chunk_type[old]=LOT_LAND;
    }
    if (cell>=0 && cell<w->cell_count && (w->claim_faction[cell]<0 || w->claim_faction[cell]==f->id)) {
        w->claim_faction[cell]=(int16_t)f->id;
        w->claim_type[cell]=QLCG_FLAG_CHUNK;
        if (w->chunk_type) w->chunk_type[cell]=9001;
    }
}
static void flag_fit_model(MacroWorld *w,TerritoryFaction *f,QlcgLot *lot) {
    if (!lot->count) return;
    float limit=flag_offset_limit(lot->flag_level);
    lot->flag_x=fmaxf(-limit,fminf(limit,lot->flag_x));
    lot->flag_z=fmaxf(-limit,fminf(limit,lot->flag_z));
    lot->parts[0].x=lot->flag_x;lot->parts[0].z=lot->flag_z;
    flag_position(w,f,f->cx,f->cz,lot->flag_x,lot->flag_z);
}
static void flag_dirty(MacroWorld *root,MacroWorld *owner,QlcgLot *lot) {
    lot->revision=++owner->territory_revision;
    if (owner!=root) root->territory_revision++;
}

bool qlcg_flag_site_get(const MacroWorld *w,int cx,int cz,QlcgFlagSite *out) {
    QlcgCivTerritory t;
    if (!out || !qlcg_civ_territory_at(w,cx,cz,&t) || t.type!=QLCG_FLAG_CHUNK) return false;
    const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
    *out=(QlcgFlagSite){.phase=QLCG_FLAG_READY,.level=flag_tier(t.faction)};
    if (lot && lot->flag_phase) {
        *out=(QlcgFlagSite){.phase=lot->flag_phase,.level=qlcg_clampi(lot->flag_level,0,3),
            .x=lot->flag_x,.z=lot->flag_z,.complete_day=lot->flag_complete_day,
            .has_model=lot->type==LOT_FLAG && lot->count>0};
    } else if (lot && lot->flag_moved) {
        out->x=lot->flag_x;out->z=lot->flag_z;
    }
    return true;
}

bool qlcg_flag_site_seed(MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !f || !f->active) return false;
    const QlcgChunkClaim *claim=qlcg_claims_at(w,f->cx,f->cz);
    if (!claim || claim->faction!=f->id || claim->type!=QLCG_FLAG_CHUNK) return false;
    QlcgLotEntry *old=lot_find(w,claim->cx,claim->cz);
    if (old && old->lot.flag_phase) return true;
    int max_level=w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS?
        (f->era<=1?0:f->era<=3?1:f->era==4?2:QLCG_CIV_LEVEL_MAX):QLCG_CIV_LEVEL_MAX;
    int level=qlcg_clampi(f->level,0,max_level);
    if (!flag_empty(old)) {
        old->lot.flag_phase=QLCG_FLAG_READY;
        old->lot.flag_level=(uint8_t)level;
        flag_dirty(w,w,&old->lot);
        return true;
    }
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    entry->faction=f->id;
    entry->lot.type=LOT_FLAG;
    entry->lot.flag_underlay_land=old!=NULL;
    entry->lot.flag_default_camp=true;
    entry->lot.seed=qlcg_hash_str(f->uid)^w->opt.seed;
    if (old && old->lot.flag_moved) {
        float limit=flag_offset_limit(level);
        entry->lot.flag_x=fmaxf(-limit,fminf(limit,old->lot.flag_x));
        entry->lot.flag_z=fmaxf(-limit,fminf(limit,old->lot.flag_z));
        entry->lot.flag_moved=true;
    }
    bool saved=flag_piece(&entry->lot,QLCG_FLAG_READY,level,0) && swap_entry(w,claim->cx,claim->cz,&entry);
    if (entry) {free(entry->lot.parts);free(entry);}
    return saved;
}

static bool flag_claim_coords(const MacroWorld *w,float wx,float wz,int *cx,int *cz) {
    if (!w || !w->opt.artificial_enabled || !isfinite(wx) || !isfinite(wz) ||
        fabs((double)wx/CHUNK_SIZE)>INT_MAX-1. || fabs((double)wz/CHUNK_SIZE)>INT_MAX-1.) return false;
    *cx=(int)floorf(wx/CHUNK_SIZE);*cz=(int)floorf(wz/CHUNK_SIZE);
    return qlcg_claims_canonical(w,cx,*cz) && qlcg_claims_land(w,*cx,*cz) &&
        qlcg_district_owner(w,*cx,*cz)<0 && !qlcg_lot_local(w,*cx,*cz);
}
bool qlcg_flag_site_can_claim(const MacroWorld *w,float wx,float wz) {
    int cx,cz;
    return flag_claim_coords(w,wx,wz,&cx,&cz);
}
bool qlcg_flag_site_claim(MacroWorld *w,int faction,float wx,float wz) {
    int cx,cz;
    if (!flag_claim_coords(w,wx,wz,&cx,&cz) || faction<0 || faction>=w->faction_count ||
        !w->factions[faction].active || !lot_reserve(w,w->lot_count+1)) return false;
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    TerritoryFaction *f=w->factions+faction;
    float x=(wx/CHUNK_SIZE-floorf(wx/CHUNK_SIZE)-.5f)*CHUNK_SIZE;
    float z=wz-(cz+.5f)*CHUNK_SIZE;
    if (!qlcg_claims_add(w,cx,cz,faction,QLCG_FLAG_CHUNK)) {free(entry);return false;}
    entry->faction=faction;
    entry->lot=(QlcgLot){.type=LOT_FLAG,.seed=qlcg_hash_str(f->uid)^w->opt.seed,
        .flag_phase=QLCG_FLAG_BARE,.flag_x=x,.flag_z=z,.flag_moved=x!=0 || z!=0};
    swap_entry(w,cx,cz,&entry);
    flag_position(w,f,cx,cz,x,z);
    return true;
}
int qlcg_flag_site_build_cost(void) {
    QlcgSettlementPart part;
    return qlcg_flag_plot_part(0,0,false,0,&part) ? qlcg_lot_part_price(part.model,1.f) : 0;
}

static bool flag_player(const MacroWorld *w,const QlcgCivTerritory *t) {
    return w->opt.artificial_enabled && t->faction->is_player;
}
bool qlcg_flag_site_build(MacroWorld *w,int cx,int cz) {
    QlcgCivTerritory t;
    if (!qlcg_civ_territory_at(w,cx,cz,&t) || t.type!=QLCG_FLAG_CHUNK || !flag_player(w,&t)) return false;
    MacroWorld *owner=(MacroWorld *)t.owner;
    QlcgLotEntry *e=lot_find(owner,t.cx,t.cz);
    if (!e || e->lot.flag_phase!=QLCG_FLAG_BARE || e->lot.type!=LOT_FLAG) return false;
    int price=qlcg_flag_site_build_cost();
    if (price<=0 || !qlcg_civ_materials_change(owner,t.faction,-price)) return false;
    if (!flag_piece(&e->lot,QLCG_FLAG_BUILDING,0,flag_day(owner)+1.)) {
        qlcg_civ_materials_change(owner,t.faction,price);
        return false;
    }
    flag_fit_model(owner,owner->factions+e->faction,&e->lot);
    flag_dirty(w,owner,&e->lot);
    return true;
}

static bool flag_destination(const MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z,
                             QlcgCivTerritory *source,QlcgCivTerritory *target) {
    if (!qlcg_civ_territory_at(w,cx,cz,source) || source->type!=QLCG_FLAG_CHUNK || !flag_player(w,source) ||
        !qlcg_civ_territory_at(w,tx,tz,target) || target->owner!=source->owner || target->faction!=source->faction) return false;
    const MacroWorld *owner=source->owner;
    const QlcgLotEntry *e=lot_find(owner,source->cx,source->cz);
    if (!e || !e->lot.flag_phase || !isfinite(x) || !isfinite(z)) return false;
    float limit=flag_offset_limit(e->lot.flag_phase==QLCG_FLAG_BARE ? 0 : e->lot.flag_level);
    if (fabsf(x)>limit || fabsf(z)>limit) return false;
    if (target->cx==source->cx && target->cz==source->cz) return e->lot.type==LOT_FLAG;
    return target->type==QLCG_TERRITORY_CHUNK && qlcg_claims_land(owner,target->cx,target->cz) &&
        vacant_land(owner,target->cx,target->cz) && flag_empty(lot_find(owner,target->cx,target->cz));
}

bool qlcg_flag_site_can_move(const MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z) {
    QlcgCivTerritory source,target;
    return flag_destination(w,cx,cz,tx,tz,x,z,&source,&target);
}
bool qlcg_flag_site_move(MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z) {
    QlcgCivTerritory source,target;
    if (!flag_destination(w,cx,cz,tx,tz,x,z,&source,&target)) return false;
    MacroWorld *owner=(MacroWorld *)source.owner;
    QlcgLotEntry *old=lot_find(owner,source.cx,source.cz);
    bool cross=source.cx!=target.cx || source.cz!=target.cz;
    QlcgLotEntry *active=old;
    if (cross) {
        QlcgLotEntry *entry=calloc(1,sizeof(*entry));
        if (!entry || !lot_reserve(owner,owner->lot_count+1)) {free(entry);return false;}
        entry->faction=old->faction;
        if (old->lot.type==LOT_FLAG) {
            if (!qlcg_lot_copy(&entry->lot,&old->lot)) {free(entry);return false;}
        } else {
            entry->lot.type=LOT_FLAG;entry->lot.seed=qlcg_hash_str(source.faction->uid)^owner->opt.seed;
            if (!flag_piece(&entry->lot,QLCG_FLAG_READY,qlcg_clampi(source.faction->level,0,QLCG_CIV_LEVEL_MAX),0)) {free(entry);return false;}
        }
        entry->lot.flag_underlay_land=lot_find(owner,target.cx,target.cz)!=NULL;
        QlcgLotEntry *underlay=NULL;
        if (old->lot.flag_underlay_land) {
            underlay=calloc(1,sizeof(*underlay));
            if (!underlay) {free(entry->lot.parts);free(entry);return false;}
            underlay->faction=old->faction;underlay->lot.type=LOT_LAND;
        }
        if (!qlcg_claims_relocate_flag(owner,entry->faction,source.cx,source.cz,target.cx,target.cz)) {
            free(underlay);free(entry->lot.parts);free(entry);return false;
        }
        swap_entry(owner,target.cx,target.cz,&entry);
        if (entry) {free(entry->lot.parts);free(entry);}
        if (old->lot.type==LOT_FLAG) {
            swap_entry(owner,source.cx,source.cz,&underlay);
            free(underlay->lot.parts);free(underlay);
        } else {
            old->lot.flag_phase=QLCG_FLAG_NONE;old->lot.flag_level=0;old->lot.flag_complete_day=0;
            old->lot.flag_moved=false;old->lot.flag_x=0;old->lot.flag_z=0;
            flag_dirty(w,owner,&old->lot);
        }
        active=lot_find(owner,target.cx,target.cz);
    }
    active->lot.flag_x=x;active->lot.flag_z=z;active->lot.flag_moved=x!=0 || z!=0;
    if (active->lot.count) {active->lot.parts[0].x=x;active->lot.parts[0].z=z;}
    flag_position(owner,owner->factions+active->faction,target.cx,target.cz,x,z);
    flag_dirty(w,owner,&active->lot);
    qlcg_civ_economy_invalidate_farms(owner,cross);
    if (owner!=w && cross) qlcg_civ_economy_invalidate_farms(w,true);
    return true;
}

void qlcg_flag_sites_advance(MacroWorld *w,double game_day) {
    if (!w || !w->opt.artificial_enabled || !isfinite(game_day)) return;
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!f->active || !qlcg_flag_site_seed(w,f)) continue;
        QlcgLotEntry *e=lot_find(w,f->cx,f->cz);
        QlcgLot *lot=&e->lot;
        if (lot->type!=LOT_FLAG || lot->flag_phase==QLCG_FLAG_BARE) continue;
        int wanted=qlcg_clampi(f->level,0,f->era<=1?0:f->era<=3?1:f->era==4?2:QLCG_CIV_LEVEL_MAX);
        if (lot->flag_phase==QLCG_FLAG_BUILDING) {
            if (game_day<lot->flag_complete_day || !flag_piece(lot,QLCG_FLAG_READY,lot->flag_level,0)) continue;
            flag_fit_model(w,f,lot);
            flag_dirty(w,w,lot);
        }
        if (lot->flag_level==wanted ||
            !flag_piece(lot,QLCG_FLAG_BUILDING,wanted,game_day+1.)) continue;
        flag_fit_model(w,f,lot);
        flag_dirty(w,w,lot);
    }
}

bool qlcg_lot_preset(QlcgLot *lot,int pack,uint32_t seed,int turn) {
    if(pack>=qlcg_camp_pack_count()) return qlcg_extra_preset(lot,pack,seed,turn);
    QlcgCampLayout layout;
    if(!qlcg_camp_generate(pack,seed,&layout)) return false;
    float angle=turn*1.57079632679f,c=cosf(angle),s=sinf(angle);
    for(int i=0;i<layout.count;i++) {
        QlcgSettlementPart *p=layout.parts+i;
        float x=p->x,z=p->z;
        p->x=c*x-s*z;p->z=s*x+c*z;p->yaw+=angle;
    }
    QlcgLot src={.type=LOT_PRESET,.pack=pack,.turn=turn,.seed=seed,.count=layout.count,.parts=layout.parts};
    return qlcg_lot_copy(lot,&src);
}
typedef struct { float x,z,rx,rz,c,s; } Footprint;
static Footprint footprint(const QlcgSettlementPart *p) {
    const QlcgBuildingModel *m=qlcg_lot_model(p->model);
    const double *lo=m->bounds_min,*hi=m->bounds_max;
    float x=(float)(hi[0]+lo[0])*.5f*p->scale,z=(float)(hi[2]+lo[2])*.5f*p->scale;
    float c=cosf(p->yaw),s=sinf(p->yaw);
    if((m->kind==QLCG_BUILDING_ROOM || (m->kind==QLCG_BUILDING_YARD && hi[0]-lo[0]>=7.6 && hi[2]-lo[2]>=7.6)) && m->plot_size[0]>0 && m->plot_size[2]>0)
        return (Footprint){p->x,p->z,(float)m->plot_size[0]*.5f*p->scale,(float)m->plot_size[2]*.5f*p->scale,c,s};
    return (Footprint){p->x+c*x-s*z,p->z+s*x+c*z,(float)(hi[0]-lo[0])*.5f*p->scale,
        (float)(hi[2]-lo[2])*.5f*p->scale,c,s};
}
static float extent(Footprint a,float x,float z) {
    return a.rx*fabsf(a.c*x+a.s*z)+a.rz*fabsf(-a.s*x+a.c*z);
}
static bool overlap(Footprint a,Footprint b) {
    float axes[4][2]={{a.c,a.s},{-a.s,a.c},{b.c,b.s},{-b.s,b.c}};
    for(int i=0;i<4;i++) {
        float x=axes[i][0],z=axes[i][1];
        if(fabsf((a.x-b.x)*x+(a.z-b.z)*z)>=extent(a,x,z)+extent(b,x,z)-.01f) return false;
    }
    return true;
}
bool qlcg_lot_fits(const QlcgLot *lot,const QlcgSettlementPart *p) {
    Footprint a=footprint(p);
    float rx=extent(a,1,0),rz=extent(a,0,1);
    return a.x-rx>=-16.01f-32*lot->offset_x && a.x+rx<=16.01f+32*(lot->extra_x-lot->offset_x) &&
           a.z-rz>=-16.01f-32*lot->offset_z && a.z+rz<=16.01f+32*(lot->extra_z-lot->offset_z);
}
bool qlcg_lot_overlaps(const QlcgLot *lot,const QlcgSettlementPart *p,int ignore) {
    Footprint a=footprint(p);
    for(int i=0;i<lot->count;i++)
        if(i!=ignore && !(ignore>=0 && lot->parts[i].parent==ignore) && overlap(a,footprint(lot->parts+i))) return true;
    return false;
}
bool qlcg_lot_placeable(const QlcgLot *lot,const QlcgSettlementPart *p,int ignore) {
    if(!lot || !p || !qlcg_lot_model(p->model)) return false;
    Footprint a=footprint(p);
    if(!qlcg_lot_fits(lot,p)) return false;
    for(int i=0;i<lot->count;i++) {
        if(i==ignore || i==p->parent || (ignore>=0 && lot->parts[i].parent==ignore) ||
            (p->parent>=0 && lot->parts[i].parent==p->parent)) continue;
        if(overlap(a,footprint(lot->parts+i))) return false;
    }
    return true;
}
int qlcg_lot_pick(const QlcgLot *lot,float x,float z,float pad) {
    if(lot) for(int i=lot->count-1;i>=0;i--) {
        Footprint a=footprint(lot->parts+i);
        float dx=x-a.x,dz=z-a.z;
        if(fabsf(dx*a.c+dz*a.s)<=a.rx+pad && fabsf(-dx*a.s+dz*a.c)<=a.rz+pad) return i;
    }
    return -1;
}
bool qlcg_lot_door(const QlcgLot *lot,QlcgSettlementPart *door) {
    float best=4;QlcgSettlementPart result=*door;
    for(int i=0;i<lot->count;i++) {
        QlcgSettlementPart p=*door;
        if(!qlcg_lot_socket(lot->parts+i,&p)) continue;
        float distance=hypotf(p.x-door->x,p.z-door->z);
        if(distance<best) {best=distance;p.parent=i;result=p;}
    }
    *door=result;return best<4;
}
bool qlcg_lot_put(QlcgLot *lot,QlcgSettlementPart part,int index) {
    if(!lot || lot->flag_phase || lot->type==LOT_FLAG || part.model>=LOT_SITE_BASE || !qlcg_lot_model(part.model)) return false;
    if(index< -1 || index>=lot->count || part.parent>=lot->count || part.parent< -1) return false;
    if(part.parent>=0) {
        if(qlcg_lot_model(part.model)->kind!=QLCG_BUILDING_DOOR ||
           qlcg_lot_model(lot->parts[part.parent].model)->kind!=QLCG_BUILDING_ROOM) return false;
        for(int i=0;i<lot->count;i++) if(lot->parts[i].parent==part.parent && i!=index) {
            if(index>=0) return false;
            index=i;break;
        }
    }
    if(!qlcg_lot_placeable(lot,&part,index)) return false;
    if(index>=0 && part.parent>=index) {
        /* 重新挂载的门序列化时紧随新父级 */
        memmove(lot->parts+index,lot->parts+index+1,(lot->count-index-1)*sizeof(part));
        for(int i=index;i<lot->count-1;i++) if(lot->parts[i].parent>index) lot->parts[i].parent--;
        part.parent--;lot->parts[lot->count-1]=part;return true;
    }
    if(index>=0) for(int i=index+1;i<lot->count;i++) if(lot->parts[i].parent==index) {
        QlcgSettlementPart child=lot->parts[i];
        if(!qlcg_lot_socket(&part,&child) || !qlcg_lot_placeable(lot,&child,i)) return false;
    }
    if(index<0) {
        if(lot->count==UINT16_MAX) return false;
        QlcgSettlementPart *parts=realloc(lot->parts,(lot->count+1)*sizeof(*parts));
        if(!parts) return false;
        lot->parts=parts;index=lot->count++;
    }
    lot->parts[index]=part;
    for(int i=index+1;i<lot->count;i++) if(lot->parts[i].parent==index) qlcg_lot_socket(&part,lot->parts+i);
    return true;
}
void qlcg_lot_remove(QlcgLot *lot,int index) {
    if(!lot || lot->flag_phase || lot->type==LOT_FLAG || index<0 || index>=lot->count) return;
    for(int i=lot->count-1;i>index;i--) if(lot->parts[i].parent==index) qlcg_lot_remove(lot,i);
    memmove(lot->parts+index,lot->parts+index+1,(lot->count-index-1)*sizeof(*lot->parts));
    lot->count--;
    for(int i=index;i<lot->count;i++) if(lot->parts[i].parent>index) lot->parts[i].parent--;
}
static QlcgSettlementPart relative_part(const MacroWorld *w,const TerritoryFaction *f,const QlcgLotEntry *e,int i) {
    QlcgSettlementPart p=e->lot.parts[i];
    lot_relative(w,f,e->cx,e->cz,&p.x,&p.z);
    p.parent=-1;return p;
}
static bool altar_room(const QlcgBuildingModel *m) {
    return m && m->kind==QLCG_BUILDING_ROOM && !strncmp(m->pack,"temple_",7);
}
/* 预设祭场或自定义主坛判定 */
static bool altar_area(const QlcgLot *lot,int i,float *x,float *z,float *half,float *yaw) {
    if (lot->type==LOT_PRESET && qlcg_lot_style_is_altar(lot->pack) && i==0) {
        for (int j=0;j<lot->count;j++) if (lot->parts[j].work_left) return false;
        *x=*z=*yaw=0;*half=8;
        return true;
    }
    if (lot->type!=LOT_CUSTOM) return false;
    const QlcgSettlementPart *part=lot->parts+i;
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if (part->work_left || !altar_room(model)) return false;
    *x=part->x;*z=part->z;*half=(float)model->plot_size[0]*part->scale*.5f;*yaw=part->yaw;
    return true;
}
bool qlcg_lot_altar(const MacroWorld *w,const TerritoryFaction *f,float *x,float *z) {
    float best=INFINITY;
    for (const QlcgLotEntry *e=w?w->lots:NULL;e;e=e->next) if (e->faction==f->id) {
        QlcgCivTerritory land;
        if (!qlcg_civ_territory_at(w,e->cx,e->cz,&land) || land.owner!=w || land.faction!=f) continue;
        for (int i=0;i<e->lot.count;i++) {
            float ax,az,half,yaw;
            if (!altar_area(&e->lot,i,&ax,&az,&half,&yaw)) continue;
            lot_relative(w,f,e->cx,e->cz,&ax,&az);
            float distance=ax*ax+az*az;
            if (distance<best) {best=distance;*x=ax;*z=az;}
        }
    }
    return isfinite(best);
}
bool qlcg_lot_on_altar(const MacroWorld *w,const TerritoryFaction *f,float x,float z) {
    if (!w || !w->lots || !f) return false;
    x+=f->wx-(f->cx+.5f)*CHUNK_SIZE;
    z+=f->wz-(f->cz+.5f)*CHUNK_SIZE;
    int dx=(int)floorf(x/CHUNK_SIZE+.5f),dz=(int)floorf(z/CHUNK_SIZE+.5f);
    int cx=f->cx+dx,cz=f->cz+dz;
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    const QlcgLotEntry *e=lot_find(w,cx,cz);
    if (!e || e->faction!=f->id) return false;
    QlcgCivTerritory land;
    if (!qlcg_civ_territory_at(w,cx,cz,&land) || land.owner!=w || land.faction!=f) return false;
    x-=dx*CHUNK_SIZE;z-=dz*CHUNK_SIZE;
    for (int i=0;i<e->lot.count;i++) {
        float ax,az,half,yaw;
        if (!altar_area(&e->lot,i,&ax,&az,&half,&yaw)) continue;
        float c=cosf(yaw),s=sinf(yaw),rx=x-ax,rz=z-az;
        if (fabsf(c*rx+s*rz)<=half && fabsf(-s*rx+c*rz)<=half) return true;
    }
    return false;
}
static bool vacant_land(const MacroWorld *w,int cx,int cz) {
    const QlcgLot *lot=qlcg_lot_local(w,cx,cz);
    if (lot && lot->type!=LOT_LAND &&
        (lot->type!=LOT_CUSTOM || lot->count || lot->extra_x || lot->extra_z)) return false;
    return !qlcg_caravan_site(w,cx,cz) && !qlcg_civ_farm_chunk_type(w,cx,cz);
}
bool qlcg_lot_altar_site(const MacroWorld *w,const TerritoryFaction *f,int *cx,int *cz) {
    for (const QlcgLotEntry *e=w->lots;e;e=e->next) if (e->faction==f->id) {
        for (int i=0;i<e->lot.count;i++) if (e->lot.parts[i].work_left &&
            ((e->lot.type==LOT_PRESET && qlcg_lot_style_is_altar(e->lot.pack)) ||
             altar_room(qlcg_lot_model(e->lot.parts[i].model)))) return false;
    }
    size_t count;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&count);
    float best=INFINITY;
    for (size_t i=0;i<count;i++) {
        const QlcgChunkClaim *p=claims+i;
        if (p->faction!=f->id || p->type!=QLCG_TERRITORY_CHUNK) continue;
        float dx=(float)(p->cx-f->cx),dz=(float)(p->cz-f->cz);
        if (!qlcg_world_flat(w) && w->circumference>0) dx=remainderf(dx,w->circumference/CHUNK_SIZE);
        float d=dx*dx+dz*dz;
        if (d<best && vacant_land(w,p->cx,p->cz)) {best=d;*cx=p->cx;*cz=p->cz;}
    }
    if (!w->chunk_claims && w->claim_type && w->claim_faction) {
        for (int i=0;i<w->cell_count;i++) {
            if (w->claim_type[i]!=QLCG_TERRITORY_CHUNK || w->claim_faction[i]!=f->id) continue;
            float x,z;qlcg_world_cell_center(w,i,&x,&z);
            int px=(int)floorf(x/CHUNK_SIZE),pz=(int)floorf(z/CHUNK_SIZE);
            if (vacant_land(w,px,pz)) {*cx=px;*cz=pz;return true;}
        }
    }
    return isfinite(best);
}
bool qlcg_lot_build_altar(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,uint32_t seed) {
    static const char *const styles[]={"temple_0001","temple_0002","temple_0003"};
    QlcgCivTerritory t;
    if (!w->opt.artificial_enabled || !qlcg_civ_territory_at(w,cx,cz,&t) || t.owner!=w ||
        t.faction!=f || t.type!=QLCG_TERRITORY_CHUNK || !vacant_land(w,cx,cz)) return false;
    int pack=qlcg_lot_style_find(styles[seed%3]);
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    bool built=false;
    if (qlcg_lot_preset(&entry->lot,pack,seed,(seed>>16)&3)) {
        int price=qlcg_lot_price(&entry->lot);
        qlcg_lot_start_project(&entry->lot);
        if (price>0 && qlcg_civ_materials_change(w,f,-price)) {
            built=exchange_owned(w,t,&entry);
            if (!built) qlcg_civ_materials_change(w,f,price);
        }
    }
    if (entry) {free(entry->lot.parts);free(entry);}
    return built;
}
int qlcg_lot_homes(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementPart *out,int cap) {
    int n=0;
    for(const QlcgLotEntry *e=w->lots;e && n<cap;e=e->next) if(e->faction==f->id && e->lot.type!=LOT_FLAG)
        for(int i=0;i<e->lot.count && n<cap;i++) {
            const QlcgBuildingModel *model=qlcg_lot_model(e->lot.parts[i].model);
            if(!e->lot.parts[i].work_left && model->kind==QLCG_BUILDING_ROOM && !altar_room(model)) out[n++]=relative_part(w,f,e,i);
        }
    return n;
}
bool qlcg_lot_facility(const MacroWorld *w,const TerritoryFaction *f,bool tea,QlcgSettlementPart *out) {
    float best=INFINITY;
    bool has_furniture=false;
    if(!w || !f) return false;
    for(const QlcgLotEntry *e=w->lots;e;e=e->next) if(e->faction==f->id)
        for(int i=0;i<e->lot.count;i++) {
            const QlcgSettlementPart *obj=e->lot.parts+i;
            if (obj->work_left || obj->planned) continue;
            bool furniture=tea && qlcg_lot_is_seat(obj->model);
            if(has_furniture && !furniture) continue;
            const QlcgBuildingModel *m=qlcg_lot_model(obj->model);
            const QlcgBuildingSocket *mount=NULL;
            if(!furniture) {
                for(int j=0;j<m->socket_count;j++) {
                    const char *name=m->sockets[j].name;
                    if(tea?qlcg_settlement_seat_socket(name)==QLCG_SEAT_CHAIR:qlcg_settlement_fire_socket(name)) {
                        mount=m->sockets+j;break;
                    }
                }
                if(!mount && (tea || (!strstr(m->unit_id,"campfire") && !strstr(m->unit_id,"stove")))) continue;
            }
            QlcgSettlementPart p=relative_part(w,f,e,i);
            if(mount) {
                const double *v=mount->position,*q=mount->quaternion;float c=cosf(p.yaw),s=sinf(p.yaw);
                p.x+=(float)(c*v[0]-s*v[2])*p.scale;p.z+=(float)(s*v[0]+c*v[2])*p.scale;
                if(tea) p.yaw-=(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
            }
            float d=p.x*p.x+p.z*p.z;
            if(d<best || (furniture && !has_furniture)) {*out=p;best=d;has_furniture=furniture;}
        }
    return isfinite(best);
}
bool qlcg_lot_farm(const QlcgLot *lot,const QlcgCivTerritory *t,QlcgFarmPlot *out) {
    if(!lot || lot->type<9010 || lot->type>9019) return false;
    const QlcgCropType *crop=qlcg_crop_type_find(lot->crop);
    const QlcgFarmlandType *type=crop?qlcg_farmland_type_find(crop->farmland_id):NULL;
    if(!type || type->chunk_type!=lot->type) {
        type=NULL;
        for(int i=0;i<qlcg_farmland_type_count();i++) {
            const QlcgFarmlandType *item=qlcg_farmland_type_at(i);
            if(item->chunk_type==lot->type&&(!type||item->priority>type->priority)) type=item;
        }
    }
    const char *plant=crop?crop->plant_id:qlcg_plant_species_id(qlcg_plant_species_index(lot->crop));
    if(!type || !plant) return false;
    *out=(QlcgFarmPlot){.id=t->faction?t->faction->id:-1,.cx=t->cx,.cz=t->cz,.width=QLCG_FARMLAND_SIDE,.depth=QLCG_FARMLAND_SIDE,
        .yaw=lot->turn*1.57079632679f,.stage=PD_STATE_SUBADULT,.season=PD_SEASON_SUMMER,
        .crop_id=lot->crop,.farm_type_id=type->id,.plant_id=plant};
    if (lot->farm_frozen) {
        out->width=type->width;out->depth=type->depth;out->yaw=lot->farm_yaw;
        out->stage=lot->farm_stage;out->season=lot->farm_season;
    } else if (crop && type->chunk_type==9013 && !strcmp(type->id,crop->farmland_id)) {
        /* 园圃随当地季节开花结实 */
        out->stage=PD_STATE_NORMAL;
        out->seasonal_garden=true;
    }
    if (!lot->farm_frozen && lot->farm_sown && t->owner && crop) {
        int64_t age=(int64_t)t->owner->last_civ_day-lot->farm_sown_day;
        int days=crop->maturity_days;
        out->stage=age<=0?PD_STATE_PLANTED:age<days/3?PD_STATE_SEEDLING:
            age<2*days/3?PD_STATE_SUBADULT:age<days?PD_STATE_FLOWERING:PD_STATE_FRUITING;
    }
    return true;
}
bool qlcg_lot_reap(MacroWorld *owner,const QlcgCivTerritory *t,const QlcgLot *lot,const QlcgFarmPlot *plot,bool commit) {
    const QlcgCropType *crop=qlcg_crop_type_find(plot->crop_id);
    if (lot->farm_frozen || !crop || (lot->farm_sown && plot->stage!=PD_STATE_FRUITING)) return false;
    if (!crop->annual_food && !crop->annual_wood && !crop->annual_fiber) return false;
    if (!commit) return true;
    QlcgLotEntry *entry=lot_find(owner,t->cx,t->cz);
    if (!entry || &entry->lot!=lot || entry->faction!=t->faction->id) return false;
    int days=crop->maturity_days>360?360:crop->maturity_days;
    if (!qlcg_civ_economy_credit_harvest(owner,t->faction,crop->annual_food*days/360,
        crop->annual_wood*days/360,crop->annual_fiber*days/360)) return false;
    entry->lot.farm_sown=true;entry->lot.farm_sown_day=owner->last_civ_day;
    entry->lot.revision=++owner->territory_revision;
    qlcg_civ_economy_invalidate_farms(owner,false);
    return true;
}
void qlcg_lot_free(MacroWorld *w) {
    w->territory_revision++;
    w->next_lot_expiry=0;
    free(w->lot_index);
    w->lot_index=NULL;w->lot_capacity=w->lot_count=w->spanning_lots=0;
    w->seeding_lots=false;
    while(w->lots) {
        QlcgLotEntry *e=w->lots;w->lots=e->next;free(e->lot.parts);free(e);
    }
}

/* 坐标与角度采用定点小端厘米/厘度编码 */
static float fixed(QlCodec *io,float v,float units) {
    return (int16_t)qlcg_io_uint(io,(uint16_t)(int16_t)lroundf(v*units),2)/units;
}
static bool migrate_merchant_preset(QlcgLot *lot) {
    QlcgLot replacement={0};
    if(!qlcg_lot_preset(&replacement,lot->pack,lot->seed,lot->turn)) return false;
    unsigned total=0,left=0;
    for(int i=0;i<lot->count;i++) {
        total+=lot->parts[i].work_total;
        left+=lot->parts[i].work_left;
    }
    for(int i=0;total && i<replacement.count;i++) {
        QlcgSettlementPart *p=replacement.parts+i;
        qlcg_lot_start_part(p);
        p->work_left=(uint16_t)(((uint64_t)p->work_total*left+total-1)/total);
    }
    free(lot->parts);
    lot->parts=replacement.parts;
    lot->count=replacement.count;
    return valid(lot);
}
static bool lot_codec(QlCodec *io,QlcgLotEntry *e,unsigned version) {
    QlcgLot *l=&e->lot;
    e->cx=qlcg_io_i32(io,e->cx);e->cz=qlcg_io_i32(io,e->cz);
    e->faction=qlcg_io_i32(io,e->faction);
    e->expires=qlcg_io_f64(io,e->expires);
    if (!isfinite(e->expires) || e->expires<0 || e->faction < -1 ||
        ((e->faction==-1)!=(e->expires>0))) return false;
    /* 最高位标记含网格槽与地基标志的记录 */
    unsigned rectangle=(l->extra_x || l->extra_z)?0x4000u:0;
    unsigned code=(unsigned)qlcg_io_uint(io,(unsigned)l->type|0x8000u|rectangle,2);
    if(code&0x4000u) {
        unsigned size=(unsigned)qlcg_io_uint(io,l->extra_x|(l->extra_z<<4),1);
        unsigned offset=(unsigned)qlcg_io_uint(io,l->offset_x|(l->offset_z<<4),1);
        l->extra_x=size&15;l->extra_z=size>>4;l->offset_x=offset&15;l->offset_z=offset>>4;
    }
    bool has_slot=(code&0x8000u)!=0;
    l->type=(int)(code&0x3fffu);l->pack=(int)qlcg_io_uint(io,l->pack,1);
    bool legacy=io->reading && version<2;
    bool merchant_preset=legacy && l->type==LOT_PRESET && l->pack==LOT_REASSIGNED_TENT_STYLE;
    if(legacy) l->pack=qlcg_lot_legacy_style(l->pack);
    l->turn=(int)qlcg_io_uint(io,l->turn,1);l->seed=(uint32_t)qlcg_io_uint(io,l->seed,4);
    l->flag_moved=qlcg_io_bool(io,l->flag_moved);l->flag_x=fixed(io,l->flag_x,100);l->flag_z=fixed(io,l->flag_z,100);
    qlcg_io_string(io,l->crop,sizeof(l->crop));
    unsigned camp=(unsigned)qlcg_io_uint(io,(unsigned)l->has_chair|((unsigned)l->natural_camp<<1)|((unsigned)l->farm_sown<<2)|((unsigned)(l->flag_phase!=0)<<3),1);
    if (camp>15) return false;
    if (camp&8) {
        unsigned phase=(unsigned)qlcg_io_uint(io,l->flag_phase|(l->flag_underlay_land?128u:0)|(l->flag_default_camp?64u:0),1);
        l->flag_underlay_land=(phase&128u)!=0;
        l->flag_default_camp=(phase&64u)!=0;
        l->flag_phase=(uint8_t)(phase&63u);
        l->flag_level=(uint8_t)qlcg_io_uint(io,l->flag_level,1);
        l->flag_complete_day=qlcg_io_f64(io,l->flag_complete_day);
        if (!l->flag_phase || e->faction<0) return false;
    }
    l->farm_sown=(camp&4)!=0;
    if (l->farm_sown) {
        l->farm_sown_day=qlcg_io_i32(io,l->farm_sown_day);
        if (l->type<9010 || l->type>9019 || l->farm_sown_day==INT_MIN) return false;
    }
    l->has_chair=(camp&1)!=0;l->natural_camp=(camp&2)!=0;
    if (l->natural_camp) l->camp_yaw=qlcg_io_f32(io,l->camp_yaw);
    if (l->has_chair) {
        l->chair_x=qlcg_io_f32(io,l->chair_x);l->chair_z=qlcg_io_f32(io,l->chair_z);
        l->chair_yaw=qlcg_io_f32(io,l->chair_yaw);
    }
    l->farm_frozen=qlcg_io_bool(io,l->farm_frozen);
    if (l->farm_frozen) {
        l->farm_yaw=qlcg_io_f32(io,l->farm_yaw);
        l->farm_stage=(uint8_t)qlcg_io_uint(io,l->farm_stage,1);
        l->farm_season=(uint8_t)qlcg_io_uint(io,l->farm_season,1);
        if (l->type<9010 || l->type>9019 || l->farm_season>3 || l->farm_stage>15) return false;
    }
    l->count=(int)qlcg_io_uint(io,l->count,2);
    if(io->reading && l->count) {
        if(!io->ok || (io->limit-io->bytes)/(has_slot?16:14)<(unsigned)l->count) return false;
        l->parts=calloc(l->count,sizeof(*l->parts));
        if(!l->parts) return false;
    }
    for(int i=0;io->ok && i<l->count;i++) {
        QlcgSettlementPart p=l->parts[i];
        if (!io->reading && p.planned) return false;
        p.model=(int)qlcg_io_uint(io,p.model,2);p.parent=(int)qlcg_io_uint(io,p.parent+1,2)-1;
        if(legacy) p.model=qlcg_lot_legacy_model(p.model);
        p.x=fixed(io,p.x,100);p.y=fixed(io,p.y,100);p.z=fixed(io,p.z,100);
        p.yaw=fixed(io,remainderf(p.yaw,6.28318530718f),5729.577951f);
        p.scale=fixed(io,p.scale,1000);
        if(has_slot) {
            unsigned slot=(unsigned)qlcg_io_uint(io,p.slot<0?255u:(unsigned)p.slot,1);
            p.slot=slot==255?-1:(int)slot;
            unsigned flags=(unsigned)qlcg_io_uint(io,p.flags|(p.work_total?8u:0u),1);
            p.flags=flags&~8u;
            if (p.flags&QLCG_PART_ANCHOR) {
                p.base_y=qlcg_io_f32(io,p.base_y);p.slope_x=qlcg_io_f32(io,p.slope_x);p.slope_z=qlcg_io_f32(io,p.slope_z);
            }
            if (flags&8u) {
                p.work_total=(uint16_t)qlcg_io_uint(io,p.work_total,2);
                p.work_left=(uint16_t)qlcg_io_uint(io,p.work_left,2);
                if (!p.work_total || p.work_left>p.work_total) return false;
            }
        } else p.slot=-1;
        if(io->reading) l->parts[i]=p;
    }
    return io->ok && valid(l) && (!merchant_preset || migrate_merchant_preset(l));
}
bool qlcg_lot_write(FILE *file,const MacroWorld *w) {
    const unsigned version=2;
    long start=qlcg_section_begin_ver(file,"LOT1",version);
    if(start<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    for(const QlcgLotEntry *e=w->lots;e;e=e->next) {
        QlcgLotEntry copy=*e;
        if(!lot_codec(&io,&copy,version)) return false;
    }
    return qlcg_section_finish(file,start);
}
bool qlcg_lot_read(FILE *file,long limit,MacroWorld *w) {
    long end;
    uint32_t version;
    if(!qlcg_section_open_ver(file,"LOT1",limit,2,&version,&end)) return false;
    QlCodec io=qlcg_codec(file,true,end-ftell(file));
    QlcgLotEntry *head=NULL,**tail=&head,*prev=NULL;
    bool ok=true;int count=0;
    while(io.bytes<io.limit && ok) {
        QlcgLotEntry *e=calloc(1,sizeof(*e));
        if(!e) {ok=false;break;}
        *tail=e;tail=&e->next;e->prev=prev;
        ok=++count<=QLCG_MAX_CHUNK_CLAIMS && lot_codec(&io,e,version) && e->faction<MAX_FACTIONS &&
           (!prev || prev->cz<e->cz || (prev->cz==e->cz && prev->cx<e->cx));
        if(ok && w) {
            const QlcgChunkClaim *claim=qlcg_claims_at(w,e->cx,e->cz);
            ok=e->faction==-1 ? !claim : qlcg_district_owner(w,e->cx,e->cz)==e->faction &&
                (!e->lot.flag_phase || (claim && claim->type==QLCG_FLAG_CHUNK));
        }
        prev=e;
    }
    if(ok && io.ok && w) {qlcg_lot_free(w);w->lots=head;head=NULL;w->next_lot_expiry=0;
        w->lot_count=(size_t)count;
        lot_reserve(w,w->lot_count);
        for (QlcgLotEntry *e=w->lots;e;e=e->next) {
            w->spanning_lots+=e->lot.extra_x || e->lot.extra_z;
            if (e->expires>0 && (!w->next_lot_expiry || e->expires<w->next_lot_expiry)) w->next_lot_expiry=e->expires;
        }
    }
    while(head) {QlcgLotEntry *next=head->next;free(head->lot.parts);free(head);head=next;}
    return ok && io.ok;
}

void qlcg_lot_claimed(MacroWorld *w,int cx,int cz,int faction) {
    QlcgLotEntry *e=lot_find(w,cx,cz);
    if (e && e->cx==cx && e->cz==cz && e->faction==-1) {
        e->faction=faction;e->expires=0;e->lot.revision=++w->territory_revision;
    }
}

typedef struct {
    QlcgLot *lot;
    int incoming,outgoing,written;
    int *indices;
    QlcgSettlementPart *parts;
} LotSplit;

static LotSplit *part_owner(const MacroWorld *w,const QlcgChunkClaim *claims,int i,
                            const QlcgSettlementPart *p,LotSplit *plan) {
    if (p->parent<0) return plan+i;
    int dx=(int)floorf((p->x+16)/32),dz=(int)floorf((p->z+16)/32);
    if (!dx && !dz) return plan+i;
    const QlcgChunkClaim *to=qlcg_claims_at(w,claims[i].cx+dx,claims[i].cz+dz);
    return to && to->faction==claims[i].faction && plan[to-claims].lot ? plan+(to-claims) : plan+i;
}

/* 按构件中心拆分跨区挂件，保留原地基。 */
static bool split_parts(MacroWorld *w,int faction,const QlcgChunkClaim *claims,size_t n) {
    LotSplit *plan=NULL;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) {
        if (e->faction!=faction || (!e->lot.extra_x && !e->lot.extra_z)) continue;
        const QlcgChunkClaim *claim=qlcg_claims_at(w,e->cx,e->cz);
        if (!claim) continue;
        if (!plan) {plan=calloc(n,sizeof(*plan));if (!plan) return false;}
        plan[claim-claims].lot=&e->lot;
    }
    if (!plan) return true;
    for (size_t i=0;i<n;i++) if (plan[i].lot) {
        const QlcgLot *lot=plan[i].lot;
        for (int j=0;j<lot->count;j++) {
            LotSplit *to=part_owner(w,claims,(int)i,lot->parts+j,plan);
            if (to!=plan+i) {to->incoming++;plan[i].outgoing++;}
        }
    }
    bool ok=true;
    for (size_t i=0;i<n && ok;i++) {
        LotSplit *p=plan+i;
        if (!p->incoming && !p->outgoing) continue;
        int final=p->lot->count+p->incoming-p->outgoing;
        if (final>UINT16_MAX) {ok=false;break;}
        p->parts=final?malloc(final*sizeof(*p->parts)):NULL;
        p->indices=p->lot->count?malloc(p->lot->count*sizeof(*p->indices)):NULL;
        ok=(!final || p->parts) && (!p->lot->count || p->indices);
    }
    for (size_t i=0;i<n && ok;i++) {
        LotSplit *p=plan+i;
        if (!p->outgoing && !p->incoming) continue;
        RegionData *surface=NULL;
        if (p->outgoing) {
            GameSettings settings={0};
            RegionBuildJob *job=qlcg_chunk_build_begin(w,claims[i].cx,claims[i].cz,1,&settings);
            if (!job) {ok=false;break;}
            qlcg_chunk_build_surface(job,w,INFINITY);
            surface=qlcg_chunk_build_take(job);
        }
        for (int j=0;j<p->lot->count;j++) {
            QlcgSettlementPart part=p->lot->parts[j];
            LotSplit *to=part_owner(w,claims,(int)i,&part,plan);
            p->indices[j]=to->written;
            if (part.parent>=0) {
                const QlcgSettlementPart *parent=p->lot->parts+part.parent;
                if (to==part_owner(w,claims,(int)i,parent,plan)) part.parent=p->indices[part.parent];
                else {
                    while (parent->parent>=0) parent=p->lot->parts+parent->parent;
                    float base,dx,dz;
                    if (!qlcg_settlement_part_base(surface,parent,&base,&dx,&dz)) {ok=false;break;}
                    part.base_y=base+(part.x-parent->x)*dx+(part.z-parent->z)*dz;
                    part.slope_x=dx;part.slope_z=dz;part.flags=QLCG_PART_ANCHOR;
                    part.parent=-1;
                }
            }
            if (to!=p) {
                part.x-=32*floorf((part.x+16)/32);part.z-=32*floorf((part.z+16)/32);
            }
            to->parts[to->written++]=part;
        }
        qlcg_region_free(surface);
    }
    for (size_t i=0;i<n;i++) {
        LotSplit *p=plan+i;
        if (ok && (p->incoming || p->outgoing)) {
            free(p->lot->parts);p->lot->parts=p->parts;p->lot->count=p->written;
        } else free(p->parts);
        free(p->indices);
    }
    free(plan);return ok;
}
bool qlcg_lot_abandon(MacroWorld *w,TerritoryFaction *f,double day,double unix_ms) {
    size_t count=0;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&count);
    QlcgLotEntry *add=NULL;
    size_t added=0;
    for (size_t i=0;i<count;i++) {
        const QlcgChunkClaim *c=claims+i;
        if (c->faction!=f->id) continue;
        const QlcgLot *existing=qlcg_lot_local(w,c->cx,c->cz);
        if (existing && !(c->type==QLCG_FLAG_CHUNK && existing->type==LOT_FLAG && existing->flag_default_camp)) continue;
        QlcgLotEntry *e=calloc(1,sizeof(*e));
        if (!e) goto failed;
        e->cx=c->cx;e->cz=c->cz;e->faction=f->id;e->lot.type=LOT_LAND;
        e->next=add;add=e;
        added++;
        if (c->type==QLCG_FLAG_CHUNK) {
            QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS];
            QlcgLot original={.type=LOT_CUSTOM,.parts=parts,.natural_camp=true,.camp_yaw=qlcg_settlement_yaw(f)};
            original.count=qlcg_settlement_layout(f,parts);
            const QlcgDollLifeCamp *life=qlcg_doll_life_camp(w,f);
            QlcgSettlementPart seat;
            if (life && existing && existing->flag_default_camp) {
                float c=cosf(original.camp_yaw),s=sinf(original.camp_yaw);
                original.has_chair=true;
                original.chair_x=11.55f*c+2.25f*s;original.chair_z=11.55f*s-2.25f*c;
                original.chair_yaw=-original.camp_yaw;
            } else if (life && !qlcg_lot_facility(w,f,true,&seat)) {
                original.has_chair=true;original.chair_x=life->chair_x;original.chair_z=life->chair_z;
                original.chair_yaw=life->chair_yaw;
            }
            if (!qlcg_lot_copy(&e->lot,&original)) goto failed;
        } else {
            QlcgFarmPlot plot;
            if (qlcg_civ_farm_at(w,c->cx,c->cz,&plot)) {
                const QlcgFarmlandType *type=qlcg_farmland_type_find(plot.farm_type_id);
                if (type) {
                    e->lot.type=type->chunk_type;e->lot.farm_frozen=true;
                    e->lot.farm_stage=(uint8_t)plot.stage;e->lot.farm_season=(uint8_t)plot.season;e->lot.farm_yaw=plot.yaw;
                    e->lot.turn=((int)lroundf(plot.yaw/1.57079632679f))&3;
                    snprintf(e->lot.crop,sizeof(e->lot.crop),"%s",plot.crop_id);
                }
            }
        }
    }
    if (!lot_reserve(w,w->lot_count+added) || !split_parts(w,f->id,claims,count)) goto failed;
    if (add) {
        QlcgLotEntry *original=w->lots;
        size_t old_count=w->lot_count;
        w->seeding_lots=true;
        while (add) {
            QlcgLotEntry *e=add;add=e->next;
            swap_entry(w,e->cx,e->cz,&e);
            if (e) {free(e->lot.parts);free(e);}
        }
        w->seeding_lots=false;
        if (original!=w->lots) {
            if (original) original->prev->next=NULL;
            QlcgLotEntry *inserted=sort_lots(w->lots,w->lot_count-old_count);
            w->lots=merge_lots(inserted,original);
            link_lot_predecessors(w);
        }
    }
    for (QlcgLotEntry *e=w->lots;e;e=e->next) if (e->faction==f->id) {
        if (e->lot.type==LOT_FLAG) {
            free(e->lot.parts);e->lot.parts=NULL;e->lot.count=0;e->lot.type=LOT_LAND;
        }
        e->lot.flag_phase=QLCG_FLAG_NONE;e->lot.flag_level=0;e->lot.flag_complete_day=0;e->lot.flag_underlay_land=false;e->lot.flag_default_camp=false;
        e->faction=-1;e->expires=day+QLCG_TERRAIN_KEEP_DAYS;e->lot.flag_moved=false;
    }
    double expires=day+QLCG_TERRAIN_KEEP_DAYS;
    if (!w->next_lot_expiry || expires<w->next_lot_expiry) w->next_lot_expiry=expires;
    qlcg_claims_remove_faction(w,f->id,qlcg_terrain_edit_day(unix_ms));
    int first=w->chunk_claims?f->flag_cell:0, end=w->chunk_claims?first+1:w->cell_count;
    if (w->claim_faction && first>=0 && end<=w->cell_count) for (int i=first;i<end;i++) if (w->claim_faction[i]==f->id) {
        w->claim_faction[i]=-1;w->claim_type[i]=0;
    }
    f->active=false;f->leader_id=0;f->leader_name[0]=0;
    memset(f->occupations,0,sizeof(f->occupations));
    if (w->chunk_claims) qlcg_claims_refresh_flag_cell(w,f->flag_cell);
    qlcg_polity_disband(w,f->uid);
    w->territory_revision++;
    qlcg_civ_economy_invalidate_farms(w,true);
    return true;
failed:
    while(add) {QlcgLotEntry *e=add;add=e->next;free(e->lot.parts);free(e);}
    return false;
}

void qlcg_lot_expire(MacroWorld *w,double day) {
    if (!w->next_lot_expiry || day<w->next_lot_expiry) return;
    w->next_lot_expiry=0;
    bool changed=false;
    for (QlcgLotEntry **at=&w->lots;*at;) {
        QlcgLotEntry *e=*at;
        if (e->expires>0 && e->expires<=day) {
            qlcg_chd_lot_clear_workbenches(w,e->cx,e->cz);
            lot_unlink(w,e);
            free(e->lot.parts);free(e);changed=true;continue;
        }
        if (e->expires>0 && (!w->next_lot_expiry || e->expires<w->next_lot_expiry)) w->next_lot_expiry=e->expires;
        at=&e->next;
    }
    if (changed) {w->territory_revision++;qlcg_civ_economy_invalidate_farms(w,true);}
}
