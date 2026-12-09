#include "world_town.h"
#include "world_lot.h"
#include "world_lot_internal.h"
#include "systems/world/road/world_road.h"
#include "systems/world/world_coords.h"
#include "systems/world/water/world_water_claims.h"
#include "systems/civilization/world_polity.h"
#include "systems/civilization/world_chronicle.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/contract/world_doll_hooks.h"


#include "systems/model/buildings/editor_buildings.h"
#include "systems/model/buildings/flag_plot.h"
#include "world_claims.h"
#include "systems/world/climate/climate_season.h"
#include <limits.h>
#include "systems/world/world_infinite.h"
#include "systems/model/plants/plant_material.h"
#include "systems/model/plants/plant_def.h"
#include "world_settlement.h"
#include "core/binary.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const QlcgLot *caravan_site_lot(const MacroWorld *w,int cx,int cz) {
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    return hooks && hooks->caravan_site?hooks->caravan_site(w,cx,cz):NULL;
}

static size_t lot_slot(QlcgLotEntry *const *index,size_t capacity,int cx,int cz) {
    size_t at=qlcg_hash_u32((uint32_t)cx*73856093u^(uint32_t)cz*19349663u)&(capacity-1);
    while (index[at] && (index[at]->cx!=cx || index[at]->cz!=cz)) at=(at+1)&(capacity-1);
    return at;
}

void qlcg_lot_internal_rebuild_factions(MacroWorld *w) {
    if (!w->lots_by_faction) {
        if (!w->lots) return;
        w->lots_by_faction=calloc(MAX_FACTIONS,sizeof(*w->lots_by_faction));
        if (!w->lots_by_faction) return;
    } else memset(w->lots_by_faction,0,MAX_FACTIONS*sizeof(*w->lots_by_faction));
    QlcgLotEntry *last=NULL;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) last=e;
    for (QlcgLotEntry *e=last;e;e=e->prev) {
        e->prev_faction=e->next_faction=NULL;
        if ((unsigned)e->faction>=MAX_FACTIONS) continue;
        QlcgLotEntry **head=w->lots_by_faction+e->faction;
        e->next_faction=*head;
        if (*head) (*head)->prev_faction=e;
        *head=e;
    }
}

const QlcgLotEntry *qlcg_lot_faction_next(const MacroWorld *w,int faction,const QlcgLotEntry *after) {
    if (!w || (unsigned)faction>=MAX_FACTIONS) return NULL;
    if (w->lots_by_faction && !w->seeding_lots)
        return after?after->next_faction:w->lots_by_faction[faction];
    for (const QlcgLotEntry *e=after?after->next:w->lots;e;e=e->next)
        if (e->faction==faction) return e;
    return NULL;
}

bool qlcg_lot_reserve(MacroWorld *w,size_t count) {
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

QlcgLotEntry *qlcg_lot_internal_find(const MacroWorld *w,int cx,int cz) {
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

const ChunkTypeDef *qlcg_lot_type_def(int type) {
    static const ChunkTypeDef custom={LOT_CUSTOM,"9002","custom_lot","自定义用地",0x668C71FFu,false,false,false,false,true,"自由建造的领地区块"};
    static const ChunkTypeDef preset={LOT_PRESET,"9003","preset_camp","预设营地",0xB18C60FFu,false,false,false,false,true,"已规划的合院营地"};
    if (type==LOT_CUSTOM) return &custom;
    if (type==LOT_PRESET) return &preset;
    return qlcg_get_chunk_type(type);
}

const QlcgLotEntry *qlcg_lot_entry(const MacroWorld *w,int cx,int cz) {
    return w && w->lots && qlcg_claims_canonical(w,&cx,cz)?qlcg_lot_internal_find(w,cx,cz):NULL;
}
const QlcgLot *qlcg_lot_local(const MacroWorld *w,int cx,int cz) {
    const QlcgLotEntry *e=qlcg_lot_entry(w,cx,cz);
    return e?&e->lot:NULL;
}
void qlcg_lot_accept_plan(MacroWorld *w,int cx,int cz,bool instant) {
    QlcgLotEntry *e=qlcg_lot_internal_find(w,cx,cz);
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
    const QlcgLot *camp=(!lot || lot->type==LOT_LAND)?caravan_site_lot(w,cx,cz):NULL;
    return camp?camp:lot;
}
const QlcgLot *qlcg_lot_neighbor(const MacroWorld *w,const QlcgLot *lot,int cx,int cz,int dx,int dz) {
    if(lot && lot->parcel_count) {
        QlcgParcel cell={dx*32-16,dz*32-16,32,32};
        for(unsigned i=0;i<lot->parcel_count;i++) if(qlcg_parcel_intersects(lot->parcels[i],cell)) {
            const QlcgLot *next=qlcg_lot_at(w,cx+dx,cz+dz);
            QlcgParcel p=lot->parcels[i];p.x-=dx*32;p.z-=dz*32;
            for(unsigned j=0;next && j<next->parcel_count;j++) if(qlcg_parcel_equal(next->parcels[j],p)) return next;
        }
        return NULL;
    }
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
    QlcgLotEntry *e=qlcg_lot_internal_find(w,cx,cz);
    return e && e->lot.type==anchor->type && e->lot.extra_x==anchor->extra_x && e->lot.extra_z==anchor->extra_z &&
        e->lot.offset_x==x && e->lot.offset_z==z?e:NULL;
}
static bool has_finished_house_room(const QlcgLot *lot,const QlcgParcel *area) {
    for (int i=0;i<lot->count;i++) {
        const QlcgSettlementPart *part=lot->parts+i;
        if (part->planned || part->work_left || qlcg_building_item_from_handle(part->model) ||
            (area && !qlcg_parcel_contains(*area,part->x,part->z))) continue;
        const QlcgBuildingModel *model=qlcg_lot_model(part->model);
        if (model && model->kind==QLCG_BUILDING_ROOM && !strncmp(model->pack,"house_",6)) return true;
    }
    return false;
}
bool qlcg_lot_is_private_residence(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot) {
    if (!lot || (lot->type!=LOT_PRESET && lot->type!=LOT_CUSTOM)) return false;
    if (has_finished_house_room(lot,NULL)) return true;
    for(unsigned i=0;i<lot->parcel_count;i++) {
        QlcgParcel rect=qlcg_parcel_world(lot->parcels[i],cx,cz);
        if(qlcg_chunk_is_farm(rect.type)) continue;
        int west=(int)floor(rect.x/32.),north=(int)floor(rect.z/32.);
        int east=(int)floor((rect.x+rect.width-1)/32.),south=(int)floor((rect.z+rect.depth-1)/32.);
        for(int z=north;z<=south;z++) for(int x=west;x<=east;x++) {
            if(x==cx && z==cz) continue;
            const QlcgLot *member=qlcg_lot_local(owner,x,z);
            QlcgParcel local=qlcg_parcel_local(rect,x,z);
            if(member && has_finished_house_room(member,&local)) return true;
        }
    }
    if (!lot->extra_x && !lot->extra_z) return false;
    int west=cx-lot->offset_x,north=cz-lot->offset_z;
    for (int z=0;z<=lot->extra_z;z++) for (int x=0;x<=lot->extra_x;x++) {
        if (x==lot->offset_x && z==lot->offset_z) continue;
        const QlcgLotEntry *member=project_member(owner,lot,west,north,x,z);
        if (member && has_finished_house_room(&member->lot,NULL)) return true;
    }
    return false;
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
    *x=qlcg_world_dx_f(w,*x);
}

static void assign_project(const MacroWorld *w,const TerritoryFaction *f,const QlcgLotEntry *site,
                           uint32_t carpenters,uint32_t *available,int *slot,QlcgConstructionCrew *crew) {
    const QlcgLot *anchor=&site->lot;
    int capacity=-1;
    for (int z=0;(*available) && capacity && z<=anchor->extra_z;z++) for (int x=0;(*available) && capacity && x<=anchor->extra_x;x++) {
        QlcgLotEntry *e=project_member(w,anchor,site->cx,site->cz,x,z);
        if (!e || e->faction!=f->id) continue;
        for (int i=0;(*available) && capacity && i<e->lot.count;i++) {
            const QlcgSettlementPart *p=e->lot.parts+i;
            if (!p->work_left) continue;
            if (capacity<0) capacity=qlcg_lot_crew_limit(qlcg_lot_energy(w,site->cx,site->cz,anchor,NULL)-1);
            const QlcgBuildingModel *m=qlcg_lot_model(p->model);
            float half_x=(float)fmax(m->plot_size[0]*.5,fmax(-m->bounds_min[0],m->bounds_max[0]))*p->scale+.75f;
            float half_z=(float)fmax(m->plot_size[2]*.5,fmax(-m->bounds_min[2],m->bounds_max[2]))*p->scale+.75f;
            float cx=p->x,cz=p->z;
            lot_relative(w,f,e->cx,e->cz,&cx,&cz);
            float c=cosf(p->yaw),s=sinf(p->yaw);
            for (int n=0;(*available) && capacity && n<p->work_left;n++) {
                while (!((*available)&(1u<<*slot))) (*slot)++;
                uint32_t bit=1u<<*slot;
                float dx=cosf(*slot*2.39996323f),dz=sinf(*slot*2.39996323f),edge=fmaxf(fabsf(dx),fabsf(dz));
                dx=dx*half_x/edge;dz=dz*half_z/edge;
                float ox=c*dx-s*dz,oz=s*dx+c*dz;
                crew->workers[*slot]=(QlcgWorkstation){e->cx,e->cz,i,cx+ox,cz+oz,atan2f(-ox,-oz)};
                crew->slots|=bit;(*available)&=~bit;capacity--;
                if (carpenters&bit) crew->carpenters++;else crew->masons++;
            }
        }
    }
}

static bool crew_site(const TerritoryFaction *f,const QlcgLotEntry *site) {
    const QlcgLot *lot=&site->lot;
    return site->faction==f->id && !lot->offset_x && !lot->offset_z &&
        (lot->type==LOT_PRESET || lot->type==LOT_CUSTOM);
}

void qlcg_lot_assign_crew(const MacroWorld *w,const TerritoryFaction *f,uint32_t carpenters,uint32_t masons,QlcgConstructionCrew *crew) {
    *crew=(QlcgConstructionCrew){0};
    uint32_t available=carpenters|masons;
    int slot=0;
    if (!available) return;
    if (!(qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_CONSTRUCTION)) {
        for (const QlcgLotEntry *site=qlcg_lot_faction_next(w,f->id,NULL);available && site;
             site=qlcg_lot_faction_next(w,f->id,site))
            if (crew_site(f,site)) assign_project(w,f,site,carpenters,&available,&slot,crew);
        return;
    }
    struct { const QlcgLotEntry *site; int total,left; } project[QLCG_CORE_RESIDENTS];
    unsigned count=0;
    for (const QlcgLotEntry *site=qlcg_lot_faction_next(w,f->id,NULL);site;site=qlcg_lot_faction_next(w,f->id,site)) {
        if (!crew_site(f,site)) continue;
        int total,left;
        qlcg_lot_work_amount(w,site->cx,site->cz,&site->lot,&total,&left);
        if (!left || !total) continue;
        unsigned at=0;
        while (at<count && (int64_t)project[at].left*total<=(int64_t)left*project[at].total) at++;
        if (at==QLCG_CORE_RESIDENTS) continue;
        if (count<QLCG_CORE_RESIDENTS) count++;
        memmove(project+at+1,project+at,(count-at-1)*sizeof(*project));
        project[at].site=site;project[at].total=total;project[at].left=left;
    }
    for (unsigned i=0;available && i<count;i++)
        assign_project(w,f,project[i].site,carpenters,&available,&slot,crew);
}
void qlcg_lot_work_day(MacroWorld *w,const QlcgConstructionCrew *crew) {
    if (!crew || !crew->slots) return;
    uint32_t stamp=++w->construction_revision;
    for (int i=0;i<QLCG_CIV_POP_MAX;i++) if (crew->slots&(1u<<i)) {
        const QlcgWorkstation *job=crew->workers+i;
        QlcgLotEntry *e=qlcg_lot_internal_find(w,job->cx,job->cz);
        if (!e || (unsigned)job->part>=(unsigned)e->lot.count) continue;
        QlcgSettlementPart *p=e->lot.parts+job->part;
        if (!p->work_left) continue;
        e->lot.work_revision=stamp;
        if (!--p->work_left) {
            e->lot.revision=++w->territory_revision;
            int cx=e->cx-e->lot.offset_x,cz=e->cz-e->lot.offset_z;
            if (!qlcg_claims_canonical(w,&cx,cz) || (unsigned)e->faction>=(unsigned)w->faction_count) continue;
            const QlcgLot *anchor=qlcg_lot_local(w,cx,cz);
            int total,left;
            qlcg_lot_work_amount(w,cx,cz,anchor,&total,&left);
            if (total>0 && !left && w->factions[e->faction].active)
                qlcg_governance_work_finished(w,w->factions+e->faction);
        }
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
bool qlcg_lot_planting_same_place(const QlcgBuildingSocket *a,const QlcgBuildingSocket *b) {
    return fabs(a->position[0]-b->position[0])<.01 && fabs(a->position[1]-b->position[1])<.01 &&
           fabs(a->position[2]-b->position[2])<.01;
}

static bool planting_slot(const QlcgBuildingSocket *socket) {
    return !socket->plant_model && !strncmp(socket->name,"socket_plant_",13);
}

static bool planting_accepts(const QlcgBuildingSocket *socket,int species) {
    const char *key=qlcg_pd_category_key(qlcg_plant_species_category(species));
    const char *id=qlcg_plant_species_id(species);
    if(!key || !id || !planting_slot(socket)) return false;
    size_t state=socket->plant_state?1+strlen(socket->plant_state):0;
    if(strlen(id)+state>=QLCG_LOT_PLANT_ID_BYTES || strlen(socket->name)>=QLCG_LOT_PLANT_ID_BYTES) return false;
    size_t n=strlen(key);
    const char *role=socket->name+13;
    return !strncmp(role,key,n) && (role[n]=='_' || !role[n]);
}

bool qlcg_lot_planting_accepts(const QlcgSettlementPart *part,int socket,int species) {
    if(!part || species<0 || species>=UINT16_MAX || !qlcg_building_item_from_handle(part->model)) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    return (unsigned)socket<(unsigned)model->socket_count && socket<=UINT16_MAX && planting_accepts(model->sockets+socket,species);
}

int qlcg_lot_planting_species(const QlcgSettlementPart *part,int socket) {
    if(part && part->planting_count<=QLCG_PART_PLANTINGS) for(unsigned i=0;i<part->planting_count;i++)
        if(part->planting[i].socket==socket) return (int)part->planting[i].species-1;
    return -1;
}

bool qlcg_lot_planting_set(QlcgSettlementPart *part,int socket,int species) {
    if(!part || species < -1 || part->planting_count>QLCG_PART_PLANTINGS || !qlcg_building_item_from_handle(part->model)) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if((unsigned)socket>=(unsigned)model->socket_count || socket>UINT16_MAX || !planting_slot(model->sockets+socket) ||
       (species>=0 && !qlcg_lot_planting_accepts(part,socket,species))) return false;
    for(unsigned i=0;i<part->planting_count;i++) {
        QlcgPartPlanting *p=part->planting+i;
        if(p->socket>=model->socket_count || !qlcg_lot_planting_same_place(model->sockets+socket,model->sockets+p->socket)) continue;
        if(species<0) {
            memmove(p,p+1,(part->planting_count-i-1u)*sizeof(*p));
            part->planting[--part->planting_count]=(QlcgPartPlanting){0};
        } else {
            if(p->socket==socket && (int)p->species==species+1) return false;
            *p=(QlcgPartPlanting){(uint16_t)socket,(uint16_t)(species+1)};
        }
        return true;
    }
    if(species<0 || part->planting_count==QLCG_PART_PLANTINGS) return false;
    part->planting[part->planting_count++]=(QlcgPartPlanting){(uint16_t)socket,(uint16_t)(species+1)};
    return true;
}

const char *qlcg_lot_planting_model(const QlcgSettlementPart *part,const QlcgBuildingSocket *socket,
                                   int socket_index,char id[QLCG_LOT_PLANT_ID_BYTES]) {
    if(socket->plant_model) return socket->plant_model;
    int species=qlcg_lot_planting_species(part,socket_index);
    const char *base=species<0?NULL:qlcg_plant_species_id(species);
    if(!base || !socket->plant_state) return base;
    int size=snprintf(id,QLCG_LOT_PLANT_ID_BYTES,"%s@%s",base,socket->plant_state);
    return size>0 && size<QLCG_LOT_PLANT_ID_BYTES?id:NULL;
}

bool qlcg_lot_internal_valid_plantings(const QlcgSettlementPart *part) {
    if(part->planting_count>QLCG_PART_PLANTINGS) return false;
    if(!part->planting_count) return true;
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if(!model) return false;
    for(unsigned i=0;i<part->planting_count;i++) {
        QlcgPartPlanting p=part->planting[i];
        if(!qlcg_lot_planting_accepts(part,p.socket,(int)p.species-1)) return false;
        for(unsigned j=0;j<i;j++)
            if(qlcg_lot_planting_same_place(model->sockets+p.socket,model->sockets+part->planting[j].socket)) return false;
    }
    return true;
}

bool qlcg_lot_internal_mounted_pillar(const QlcgSettlementPart *part) {
    return part->parent>=0 && qlcg_lot_is_pillar(part->model);
}

bool qlcg_lot_internal_derived_wall_corner(int model) {
    int base;
    return qlcg_lot_is_pillar(model) && qlcg_building_item_fit_info(model,&base,NULL,NULL,NULL) &&
        !qlcg_lot_is_pillar(base);
}

bool qlcg_lot_internal_pillar_slot_taken(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore) {
    for(int i=part->parent+1;i<lot->count;i++) {
        const QlcgSettlementPart *other=lot->parts+i;
        if(other->parent==part->parent && other->slot==part->slot && qlcg_lot_internal_mounted_pillar(other) &&
           !qlcg_lot_branch_contains(lot,ignore,i)) return true;
    }
    return false;
}

static bool same_pillar_height(int saved,int aligned,int frame) {
    int saved_base,aligned_base;
    unsigned saved_height,aligned_height;
    if(!qlcg_building_item_fit_info(saved,&saved_base,NULL,&saved_height,NULL) ||
       !qlcg_building_item_fit_info(aligned,&aligned_base,NULL,&aligned_height,NULL) ||
       saved_base!=aligned_base) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(frame);
    /* 框架按千分位存缩放 */
    unsigned tolerance=(unsigned)ceil((model->bounds_max[1]-model->bounds_min[1])*.05);
    return saved_height<=aligned_height+tolerance && aligned_height<=saved_height+tolerance;
}

bool qlcg_lot_entrance_candidate(int id) {
    const QlcgBuildingModel *model=qlcg_lot_model(id);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
    if (!model || (model->kind!=QLCG_BUILDING_DOOR && (!item || item->category!=QLCG_ITEM_DOOR))) return false;
    for (int i=0;i<model->socket_count;i++)
        if (!strcmp(model->sockets[i].name,"socket_rabbit_hole")) return true;
    return false;
}

int qlcg_lot_primary_entrance(const QlcgLot *lot) {
    if (lot && lot->type==LOT_CUSTOM)
        for (int i=0;i<lot->count;i++) if (lot->parts[i].primary_entrance) return i;
    return -1;
}

bool qlcg_lot_entrance_ready(const QlcgLot *lot,int door) {
    if (!lot || door<0 || door>=lot->count || !lot->parts[door].primary_entrance) return false;
    for (int i=door;i>=0;i=lot->parts[i].parent)
        if (lot->parts[i].planned || lot->parts[i].work_left) return false;
    return true;
}

bool qlcg_lot_internal_valid_ground_part(const QlcgSettlementPart *p,const QlcgBuildingItem *item) {
    if(item && item->category==QLCG_ITEM_FOUNDATION)
        return p->parent<0 && p->flags==QLCG_PART_ANCHOR && p->scale==1 && p->y==0 &&
            isfinite(p->base_y) && p->slope_x==0 && p->slope_z==0;
    if(!item || item->category!=QLCG_ITEM_FLOOR_TILE) return true;
    if(p->scale!=1) return false;
    return p->parent>=0?p->flags==QLCG_PART_SURFACE:
        p->flags==QLCG_PART_ANCHOR && isfinite(p->base_y) && p->slope_x==0 && p->slope_z==0 && p->y==0;
}

static bool valid_part_height(const QlcgLot *lot,int index) {
    const QlcgSettlementPart *part=lot->parts+index;
    if(fabsf(part->y)<=64) return true;
    if(!isfinite(part->y)) return false;
    while(part->parent>=0 && part->parent<index) {
        if(part->flags==QLCG_PART_SURFACE && part->slot==QLCG_FRAME_SUPPORT_SLOT && qlcg_lot_is_room_frame(part->model) &&
           qlcg_lot_is_room_frame(lot->parts[part->parent].model)) return true;
        index=part->parent;part=lot->parts+index;
    }
    return false;
}

bool qlcg_lot_internal_valid(const QlcgLot *lot) {
    if(lot->type!=LOT_CUSTOM && lot->type!=LOT_PRESET && lot->type!=LOT_LAND && lot->type!=LOT_FLAG &&
        !qlcg_chunk_is_farm(lot->type)) return false;
    if(lot->extra_x>=LOT_MAX_SIDE || lot->extra_z>=LOT_MAX_SIDE || lot->offset_x>lot->extra_x ||
       lot->offset_z>lot->extra_z || (lot->type!=LOT_CUSTOM && (lot->extra_x || lot->extra_z))) return false;
    if(!qlcg_lot_style_id(lot->pack) || lot->turn<0 || lot->turn>3 ||
       !(fabsf(lot->flag_x)<=16 && fabsf(lot->flag_z)<=16) || lot->count<0 || lot->count>UINT16_MAX ||
       (lot->count && (!lot->parts || (lot->type!=LOT_CUSTOM && lot->type!=LOT_PRESET && lot->type!=LOT_FLAG)))) return false;
    if (lot->flag_phase>QLCG_FLAG_READY || lot->flag_level>QLCG_CIV_LEVEL_MAX ||
        !isfinite(lot->flag_complete_day) ||
        (lot->flag_phase!=QLCG_FLAG_BUILDING && lot->flag_complete_day!=0)) return false;
    if ((lot->flag_underlay_land || lot->flag_default_camp) && lot->type!=LOT_FLAG) return false;
    if (lot->type==LOT_FLAG && (!lot->flag_phase || lot->count>1 ||
        (lot->flag_phase==QLCG_FLAG_BARE && lot->count))) return false;
    QlcgParcel cell={-16,-16,32,32,0};
    if(lot->parcel_count>QLCG_PARCELS_PER_CELL) return false;
    for(unsigned i=0;i<lot->parcel_count;i++) {
        QlcgParcel p=lot->parcels[i];
        if(!qlcg_parcel_valid(p) || !qlcg_parcel_intersects(p,cell) || lot->extra_x || lot->extra_z) return false;
        for(unsigned j=0;j<i;j++) if(qlcg_parcel_intersects(p,lot->parcels[j])) return false;
    }
    bool has_entrance=false;
    uint64_t parcel_entrances=0;
    for(int i=0;i<lot->count;i++) {
        const QlcgSettlementPart *p=lot->parts+i;
        const bool surface=(p->flags&QLCG_PART_SURFACE)!=0;
        const bool chair=p->parent>=0 && qlcg_lot_is_chair(p->model);
        const bool mounted_item=qlcg_lot_mounted_item(p);
        if(!qlcg_lot_internal_valid_ground_part(p,qlcg_building_item_from_handle(p->model))) return false;
        if (p->primary_entrance) {
            if ((has_entrance && !lot->parcel_count) || lot->type!=LOT_CUSTOM || !qlcg_lot_entrance_candidate(p->model)) return false;
            if(lot->parcel_count) {
                int root=i;
                while(root>=0 && lot->parts[root].parent>=0 && lot->parts[root].parent<root) root=lot->parts[root].parent;
                const QlcgParcel *parcel=qlcg_parcel_at(lot,lot->parts[root].x,lot->parts[root].z);
                if(!parcel || parcel->type!=LOT_CUSTOM) return false;
                uint64_t mask=UINT64_C(1)<<(parcel-lot->parcels);
                if(parcel_entrances&mask) return false;
                parcel_entrances|=mask;
            }
            has_entrance=true;
        }
        if (qlcg_lot_internal_derived_wall_corner(p->model)) return false;
        if (p->appearance.mask && (lot->type!=LOT_CUSTOM || (p->appearance.mask >> QLCG_BMAT_COUNT))) return false;
        if (p->planting_count && (lot->type!=LOT_CUSTOM || !qlcg_lot_internal_valid_plantings(p))) return false;
        if (lot->type==LOT_FLAG && (qlcg_flag_plot_level(p->model)!=qlcg_clampi(lot->flag_level,0,3) || p->work_total)) return false;
        if((qlcg_lot_reserved_editor_id(p->model) && !(lot->type==LOT_FLAG && qlcg_flag_plot_level(p->model)>=0)) || p->work_left>p->work_total || !qlcg_lot_model(p->model) || !(fabsf(p->x)<=(lot->parcel_count?48:p->parent>=0 && (lot->extra_x || mounted_item)?48:16) &&
           fabsf(p->z)<=(lot->parcel_count?48:p->parent>=0 && (lot->extra_z || mounted_item)?48:16) && valid_part_height(lot,i) &&
           fabsf(p->yaw)<=16 && p->scale>=.05f && p->scale<=4) || p->slot < -1 || p->slot>15 ||
           (p->flags&~(QLCG_PART_FLAT|QLCG_PART_SLOPE|QLCG_PART_ANCHOR|QLCG_PART_SURFACE)) ||
           (surface && p->flags!=QLCG_PART_SURFACE) ||
           ((p->flags&QLCG_PART_ANCHOR) && (p->parent>=0 || !isfinite(p->base_y) || !isfinite(p->slope_x) || !isfinite(p->slope_z))) || p->parent < -1 || p->parent>=i) return false;
        if(mounted_item) {
            QlcgSettlementPart aligned=*p;
            const bool pillar=qlcg_lot_internal_mounted_pillar(p);
            if(lot->type!=LOT_CUSTOM || p->parent<0 || p->slot<0) return false;
            const QlcgSettlementPart *host=lot->parts+p->parent;
            if(!qlcg_lot_socket(host,&aligned)) return false;
            if(qlcg_building_roof_info(p->model,NULL) && (p->flags || p->slot!=aligned.slot)) return false;
            if(pillar && (p->flags || qlcg_lot_internal_pillar_slot_taken(lot,p,i))) return false;
            const bool same_model=p->model==aligned.model || (pillar && same_pillar_height(p->model,aligned.model,host->model));
            const float position_tolerance=pillar?.04f:.025f;
            if((surface || chair || pillar || qlcg_building_item_fit_info(aligned.model,NULL,NULL,NULL,NULL)) &&
               (!same_model || fabsf(p->x-aligned.x)>position_tolerance || fabsf(p->y-aligned.y)>position_tolerance ||
               fabsf(p->z-aligned.z)>position_tolerance || fabsf(p->scale-aligned.scale)>.002f ||
               fabsf(remainderf(p->yaw-aligned.yaw,6.28318530718f))>.001f)) return false;
        }
    }
    return true;
}
/* 交换节点以支持无分配回滚。 */
static bool lot_before(const QlcgLotEntry *a,const QlcgLotEntry *b) {
    return a->cz<b->cz || (a->cz==b->cz && a->cx<b->cx);
}
static void add_faction_lot(MacroWorld *w,QlcgLotEntry *e) {
    if (w->seeding_lots || (unsigned)e->faction>=MAX_FACTIONS) return;
    if (!w->lots_by_faction) {qlcg_lot_internal_rebuild_factions(w);return;}
    QlcgLotEntry **head=w->lots_by_faction+e->faction;
    QlcgLotEntry *prev=NULL,*next=*head;
    while (next && lot_before(next,e)) {prev=next;next=next->next_faction;}
    e->prev_faction=prev;e->next_faction=next;
    if (prev) prev->next_faction=e;else *head=e;
    if (next) next->prev_faction=e;
}
static void remove_faction_lot(MacroWorld *w,QlcgLotEntry *e) {
    if (w->lots_by_faction && !w->seeding_lots && (unsigned)e->faction<MAX_FACTIONS) {
        if (e->prev_faction) e->prev_faction->next_faction=e->next_faction;
        else w->lots_by_faction[e->faction]=e->next_faction;
        if (e->next_faction) e->next_faction->prev_faction=e->prev_faction;
    }
    e->prev_faction=e->next_faction=NULL;
}
static void lot_unlink(MacroWorld *w,QlcgLotEntry *e) {
    if (e->prev) e->prev->next=e->next;else w->lots=e->next;
    if (e->next) e->next->prev=e->prev;
    e->prev=e->next=NULL;
    remove_faction_lot(w,e);
    lot_index_remove(w,e);
}
/* 交换节点的数据，保留地块遍历顺序 */
static bool swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **entry) {
    QlcgLotEntry *old=qlcg_lot_internal_find(owner,cx,cz);
    QlcgLotEntry *replacement=*entry;
    if (old && replacement) {
        QlcgLotEntry previous=*old;
        bool moved=old->faction!=replacement->faction;
        if (moved) remove_faction_lot(owner,old);
        owner->spanning_lots-=old->lot.extra_x || old->lot.extra_z;
        old->lot=replacement->lot;old->faction=replacement->faction;old->expires=replacement->expires;
        owner->spanning_lots+=old->lot.extra_x || old->lot.extra_z;
        *replacement=previous;replacement->prev=replacement->next=NULL;
        replacement->prev_faction=replacement->next_faction=NULL;
        if (moved) add_faction_lot(owner,old);
        old->lot.revision=++owner->territory_revision;
        return true;
    }
    if (old) {
        lot_unlink(owner,old);
        *entry=old;
        owner->territory_revision++;
    } else if (replacement) {
        if (!qlcg_lot_reserve(owner,owner->lot_count+1)) return false;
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
        add_faction_lot(owner,replacement);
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
void qlcg_lot_internal_link_predecessors(MacroWorld *w) {
    QlcgLotEntry *prev=NULL;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) {e->prev=prev;prev=e;}
    qlcg_lot_internal_rebuild_factions(w);
}
void qlcg_lot_finish_seeding(MacroWorld *w) {
    w->seeding_lots=false;
    w->lots=sort_lots(w->lots,w->lot_count);
    qlcg_lot_internal_link_predecessors(w);
}
bool qlcg_lot_swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **entry) {
    if (!owner || !entry || !qlcg_claims_canonical(owner,&cx,cz)) return false;
    const QlcgChunkClaim *claim=qlcg_claims_at(owner,cx,cz);
    const QlcgLotEntry *old=qlcg_lot_internal_find(owner,cx,cz);
    if ((claim && claim->type==QLCG_CENTER_CHUNK) || (old && old->lot.flag_phase) ||
        (*entry && ((*entry)->lot.flag_phase || (*entry)->lot.type==LOT_FLAG))) return false;
    return swap_entry(owner,cx,cz,entry);
}

static bool entrance_conflicts(const MacroWorld *w,int cx,int cz,const QlcgLot *lot) {
    if ((!lot->extra_x && !lot->extra_z) || qlcg_lot_primary_entrance(lot)<0) return false;
    for (int z=0;z<=lot->extra_z;z++) for (int x=0;x<=lot->extra_x;x++) {
        if (x==lot->offset_x && z==lot->offset_z) continue;
        const QlcgLotEntry *other=project_member(w,lot,cx-lot->offset_x,cz-lot->offset_z,x,z);
        if (other && qlcg_lot_primary_entrance(&other->lot)>=0) return true;
    }
    return false;
}

static bool exchange_owned(MacroWorld *w,QlcgCivTerritory t,QlcgLotEntry **entry) {
    MacroWorld *owner=(MacroWorld *)t.owner;
    if (!qlcg_claims_canonical(owner,&t.cx,t.cz) ||
        (*entry && (!qlcg_lot_internal_valid(&(*entry)->lot) || entrance_conflicts(owner,t.cx,t.cz,&(*entry)->lot)))) return false;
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
        if (qlcg_lot_farm_type(lot) && !lot->farm_frozen && qlcg_civ_territory_at(w,cx,cz,&t) &&
            t.owner->last_civ_day!=INT_MIN) {
            const QlcgLot *old=qlcg_lot_local(t.owner,t.cx,t.cz);
            e->lot.farm_sown=true;
            e->lot.farm_sown_day=old && qlcg_lot_farm_type(old)==qlcg_lot_farm_type(lot) && !strcmp(old->crop,lot->crop) && old->farm_sown?
                old->farm_sown_day:t.owner->last_civ_day;
        }
    }
    bool ok=qlcg_lot_exchange(w,cx,cz,&e);
    if(e) {free(e->lot.parts);free(e);}
    return ok;
}
static bool vacant_land(const MacroWorld *w,int cx,int cz);

static int flag_level_for(const MacroWorld *w,const TerritoryFaction *f) {
    int limit=QLCG_CIV_LEVEL_MAX;
    if (w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS && !f->is_player)
        limit=f->era<=1?0:f->era<=3?1:f->era==4?2:QLCG_CIV_LEVEL_MAX;
    return qlcg_clampi(f->level,0,limit);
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
    if (f->provisional) return;
    if (w->chunk_claims) {
        if (old!=cell) qlcg_claims_refresh_center_cell(w,old);
        bool changed=qlcg_claims_refresh_center_cell(w,cell);
        if (w->jurisdiction && (old!=cell || changed)) qlcg_polity_jurisdictions(w);
        else if (moved && w->districts) qlcg_district_index(w);
        return;
    }
    if (!w->claim_faction || !w->claim_type) return;
    if (old!=cell && old>=0 && old<w->cell_count && w->claim_faction[old]==f->id && w->claim_type[old]==QLCG_CENTER_CHUNK) {
        w->claim_type[old]=QLCG_TERRITORY_CHUNK;
    }
    if (cell>=0 && cell<w->cell_count && (w->claim_faction[cell]<0 || w->claim_faction[cell]==f->id)) {
        w->claim_faction[cell]=(int16_t)f->id;
        w->claim_type[cell]=QLCG_CENTER_CHUNK;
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

const QlcgLotEntry *qlcg_main_flag_at(const MacroWorld *w,int cx,int cz,const MacroWorld **home) {
    if (home) *home=NULL;
    if (!w || (!w->lots && !w->planes)) return NULL;
    if (qlcg_world_flat(w)) {
        double x=((double)cx+.5)*CHUNK_SIZE,z=((double)cz+.5)*CHUNK_SIZE;
        w=qlcg_infinite_resolve(w,x,z,&x,&z);
        if (!w) return NULL;
        cx=(int)floor(x/CHUNK_SIZE);cz=(int)floor(z/CHUNK_SIZE);
    }
    const QlcgLotEntry *entry=qlcg_lot_entry(w,cx,cz);
    if (!entry || entry->lot.type!=LOT_FLAG || (unsigned)entry->faction>=(unsigned)w->faction_count) return NULL;
    const TerritoryFaction *f=w->factions+entry->faction;
    if (!f->active || !f->provisional || f->cx!=entry->cx || f->cz!=entry->cz) return NULL;
    if (home) *home=w;
    return entry;
}

bool qlcg_community_center_get(const MacroWorld *w,int cx,int cz,QlcgCommunityCenter *out) {
    QlcgCivTerritory t;
    if (!out || !qlcg_civ_territory_at(w,cx,cz,&t) || t.type!=QLCG_CENTER_CHUNK) return false;
    const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
    *out=(QlcgCommunityCenter){.phase=QLCG_FLAG_READY,.level=qlcg_clampi(flag_level_for(t.owner,t.faction),0,3)};
    if (lot && lot->flag_phase) {
        *out=(QlcgCommunityCenter){.phase=lot->flag_phase,.level=qlcg_clampi(lot->flag_level,0,3),
            .x=lot->flag_x,.z=lot->flag_z,.complete_day=lot->flag_complete_day,
            .has_model=lot->type==LOT_FLAG && lot->count>0};
    } else if (lot && lot->flag_moved) {
        out->x=lot->flag_x;out->z=lot->flag_z;
    }
    return true;
}

const char *qlcg_site_display_name(const MacroWorld *w,int cx,int cz) {
    const MacroWorld *home=NULL;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    const QlcgLotEntry *camp=hooks && hooks->temporary_site_at?hooks->temporary_site_at(w,cx,cz,&home):NULL;
    if (camp) {
        if (camp->expedition) {
            const char *key=hooks->expedition_site_key?hooks->expedition_site_key(home,camp->expedition):NULL;
            if (key) return qlcg_t(key);

        }
        return qlcg_t(camp->lot.flag_phase==QLCG_FLAG_BUILDING?"flag.buildingSite":"flag.provisionalSite");
    }
    const QlcgLotEntry *main=qlcg_main_flag_at(w,cx,cz,NULL);
    if (main) return qlcg_t(main->lot.flag_phase==QLCG_FLAG_BUILDING?"flag.buildingSite":"camp.mainFlag");
    QlcgCommunityCenter site;
    if (!qlcg_community_center_get(w,cx,cz,&site)) return "";
    return qlcg_chunk_type_name(qlcg_get_chunk_type(QLCG_CHUNK_COMMUNITY_CENTER));
}

bool qlcg_community_center_seed(MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f)) return false;
    const QlcgChunkClaim *claim=qlcg_claims_at(w,f->cx,f->cz);
    if (!claim || claim->faction!=f->id || claim->type!=QLCG_CENTER_CHUNK) return false;
    QlcgLotEntry *old=qlcg_lot_internal_find(w,claim->cx,claim->cz);
    if (old && old->lot.flag_phase) return true;
    int level=flag_level_for(w,f);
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

static const TerritoryFaction *camp_host(const MacroWorld *w,int cx,int cz,const MacroWorld **home,bool *center) {
    QlcgCivTerritory host;
    *home=w;*center=false;
    if (qlcg_civ_territory_at(w,cx,cz,&host)) {
        *home=host.owner;*center=host.type==QLCG_CENTER_CHUNK;
        return host.faction;
    }
    int district=qlcg_district_owner(w,cx,cz);
    return district>=0 && district<w->faction_count?w->factions+district:NULL;
}

bool qlcg_territory_allows_army_camp(const MacroWorld *place,int cx,int cz,
                                     const MacroWorld *home,const TerritoryFaction *party) {
    if (!place || !place->opt.artificial_enabled || !home || !party || !party->active ||
        !qlcg_claims_canonical(place,&cx,cz)) return false;
    const MacroWorld *owner;
    bool center;
    const TerritoryFaction *host=camp_host(place,cx,cz,&owner,&center);
    return !center && (!host || (home==owner && qlcg_polity_descendant(home,host,party)) ||
        qlcg_polity_relation(home,party,owner,host).status==POLITY_ALLIED);
}

bool qlcg_territory_allows_camp(const MacroWorld *w,int cx,int cz,int faction) {
    if (!w || !w->opt.artificial_enabled || faction<0 || faction>=w->faction_count || !w->factions[faction].active ||
        !qlcg_claims_canonical(w,&cx,cz)) return false;
    QlcgCivTerritory host;
    if (qlcg_civ_territory_at(w,cx,cz,&host)) {
        if (host.type==QLCG_CENTER_CHUNK || !qlcg_polity_friendly(w,w,w->factions+faction,host.owner,host.faction)) return false;
    } else {
        int district=qlcg_district_owner(w,cx,cz);
        if (district>=0 && (district>=w->faction_count ||
            !qlcg_polity_friendly(w,w,w->factions+faction,w,w->factions+district))) return false;
    }
    return true;
}

static bool flag_claim_coords(const MacroWorld *w,float wx,float wz,int *cx,int *cz) {
    if (!w || !w->opt.artificial_enabled || !isfinite(wx) || !isfinite(wz) ||
        fabs((double)wx/CHUNK_SIZE)>INT_MAX-1. || fabs((double)wz/CHUNK_SIZE)>INT_MAX-1.) return false;
    *cx=(int)floorf(wx/CHUNK_SIZE);*cz=(int)floorf(wz/CHUNK_SIZE);
    return qlcg_claims_canonical(w,cx,*cz) && qlcg_claims_land(w,*cx,*cz) &&
        qlcg_district_owner(w,*cx,*cz)<0 && !qlcg_lot_local(w,*cx,*cz);
}
bool qlcg_main_flag_can_place(const MacroWorld *w,float wx,float wz) {
    int cx,cz;
    return flag_claim_coords(w,wx,wz,&cx,&cz) && !caravan_site_lot(w,cx,cz);
}
static bool claim_flag_lot(MacroWorld *w,int faction,float wx,float wz,bool ready) {
    int cx,cz;
    if (!flag_claim_coords(w,wx,wz,&cx,&cz) || faction<0 || faction>=w->faction_count ||
        !w->factions[faction].active || w->factions[faction].provisional || qlcg_claims_first(w,faction) ||
        !qlcg_lot_reserve(w,w->lot_count+1)) return false;
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    TerritoryFaction *f=w->factions+faction;
    float x=(wx/CHUNK_SIZE-floorf(wx/CHUNK_SIZE)-.5f)*CHUNK_SIZE;
    float z=wz-(cz+.5f)*CHUNK_SIZE;
    entry->faction=faction;
    entry->lot=(QlcgLot){.type=LOT_FLAG,.seed=qlcg_hash_str(f->uid)^w->opt.seed,
        .flag_phase=QLCG_FLAG_BARE,.flag_x=x,.flag_z=z,.flag_moved=x!=0 || z!=0};
    if (ready) {
        float limit=flag_offset_limit(0);
        x=qlcg_clampf(x,-limit,limit);z=qlcg_clampf(z,-limit,limit);
        entry->lot.flag_x=x;entry->lot.flag_z=z;
        if (!flag_piece(&entry->lot,QLCG_FLAG_READY,0,0)) {free(entry);return false;}
    }
    if (ready && !qlcg_claims_add(w,cx,cz,faction,QLCG_CENTER_CHUNK)) {free(entry->lot.parts);free(entry);return false;}
    swap_entry(w,cx,cz,&entry);
    f->provisional=!ready;
    flag_position(w,f,cx,cz,x,z);
    return true;
}
bool qlcg_main_flag_place(MacroWorld *w,int faction,float wx,float wz) {
    return qlcg_main_flag_can_place(w,wx,wz) && claim_flag_lot(w,faction,wx,wz,false);
}
bool qlcg_caravan_claim_center(MacroWorld *w,int origin,int faction,float wx,float wz) {
    int cx,cz;
    if (!flag_claim_coords(w,wx,wz,&cx,&cz)) return false;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    const QlcgLotEntry *site=hooks && hooks->caravan_flag_at?hooks->caravan_flag_at(w,cx,cz,NULL):NULL;
    return site && site->faction==origin && site->lot.flag_phase==QLCG_FLAG_BUILDING &&
        claim_flag_lot(w,faction,wx,wz,true);
}
int qlcg_community_center_build_cost(void) {
    QlcgSettlementPart part;
    return qlcg_flag_plot_part(0,0,false,0,&part) ? qlcg_lot_part_price(part.model,1.f) : 0;
}

static bool flag_player(const MacroWorld *w,const QlcgCivTerritory *t) {
    return w->opt.artificial_enabled && t->faction->is_player;
}
bool qlcg_main_flag_build_center(MacroWorld *w,int cx,int cz) {
    const MacroWorld *home=NULL;
    const QlcgLotEntry *site=qlcg_main_flag_at(w,cx,cz,&home);
    if (!site || !w->opt.artificial_enabled || site->lot.flag_phase!=QLCG_FLAG_BARE) return false;
    MacroWorld *owner=(MacroWorld *)home;
    TerritoryFaction *f=owner->factions+site->faction;
    if (!f->is_player && !qlcg_civ_player_is_leader(owner,f)) return false;
    QlcgLotEntry *e=qlcg_lot_internal_find(owner,site->cx,site->cz);
    int price=qlcg_community_center_build_cost();
    if (price<=0 || !qlcg_civ_materials_change(owner,f,-price)) return false;
    if (!flag_piece(&e->lot,QLCG_FLAG_BUILDING,0,flag_day(owner)+1.)) {
        qlcg_civ_materials_change(owner,f,price);
        return false;
    }
    flag_fit_model(owner,f,&e->lot);
    flag_dirty(w,owner,&e->lot);
    return true;
}

bool qlcg_army_can_build_community_center(const MacroWorld *w,int cx,int cz) {
    const QlcgLot *existing=qlcg_lot_local(w,cx,cz);
    return qlcg_claims_land(w,cx,cz) && !caravan_site_lot(w,cx,cz) &&
        !qlcg_chd_workbench_count(w,cx,cz) && !qlcg_civ_farm_chunk_type(w,cx,cz) &&
        (!existing || (existing->type==LOT_LAND && !existing->count && !existing->flag_phase));
}

bool qlcg_army_start_community_center(MacroWorld *w,int origin,int faction,int cx,int cz,int previous_owner,double day) {
    if (!w || (unsigned)origin>=(unsigned)w->faction_count || (unsigned)faction>=(unsigned)w->faction_count ||
        !qlcg_faction_has_territory(w->factions+origin) || qlcg_claims_first(w,faction) ||
        !qlcg_army_can_build_community_center(w,cx,cz) || qlcg_district_owner(w,cx,cz)!=previous_owner ||
        !qlcg_lot_reserve(w,w->lot_count+1)) return false;
    int price=qlcg_community_center_build_cost();
    if (price<=0 || qlcg_civ_materials(w,w->factions+origin)<price) return false;
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    TerritoryFaction *f=w->factions+faction;
    entry->faction=faction;
    const QlcgLot *prior=qlcg_lot_local(w,cx,cz);
    if (prior && !qlcg_lot_copy(&entry->lot,prior)) {free(entry);return false;}
    entry->lot.seed=qlcg_hash_str(f->uid)^w->opt.seed;
    entry->lot.flag_underlay_land=prior!=NULL;
    entry->lot.type=LOT_FLAG;
    if (!flag_piece(&entry->lot,QLCG_FLAG_BUILDING,0,day+1.) ||
        !qlcg_civ_materials_change(w,w->factions+origin,-price)) {
        free(entry->lot.parts);free(entry);return false;
    }
    f->provisional=true;
    flag_fit_model(w,f,&entry->lot);
    flag_dirty(w,w,&entry->lot);
    swap_entry(w,cx,cz,&entry);
    if (entry) {free(entry->lot.parts);free(entry);}
    flag_position(w,f,cx,cz,0,0);
    return true;
}

static bool flag_destination(const MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z,
                             QlcgCivTerritory *source,QlcgCivTerritory *target) {
    if (!qlcg_civ_territory_at(w,cx,cz,source) || source->type!=QLCG_CENTER_CHUNK || !flag_player(w,source) ||
        !qlcg_civ_territory_at(w,tx,tz,target) || target->owner!=source->owner || target->faction!=source->faction) return false;
    const MacroWorld *owner=source->owner;
    const QlcgLotEntry *e=qlcg_lot_internal_find(owner,source->cx,source->cz);
    if (!e || !e->lot.flag_phase || !isfinite(x) || !isfinite(z)) return false;
    float limit=flag_offset_limit(e->lot.flag_phase==QLCG_FLAG_BARE ? 0 : e->lot.flag_level);
    if (fabsf(x)>limit || fabsf(z)>limit) return false;
    if (target->cx==source->cx && target->cz==source->cz) return e->lot.type==LOT_FLAG;
    return target->type==QLCG_TERRITORY_CHUNK && qlcg_claims_land(owner,target->cx,target->cz) &&
        vacant_land(owner,target->cx,target->cz) && flag_empty(qlcg_lot_internal_find(owner,target->cx,target->cz));
}

bool qlcg_community_center_can_move(const MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z) {
    QlcgCivTerritory source,target;
    return flag_destination(w,cx,cz,tx,tz,x,z,&source,&target);
}
bool qlcg_community_center_move(MacroWorld *w,int cx,int cz,int tx,int tz,float x,float z) {
    QlcgCivTerritory source,target;
    if (!flag_destination(w,cx,cz,tx,tz,x,z,&source,&target)) return false;
    MacroWorld *owner=(MacroWorld *)source.owner;
    QlcgLotEntry *old=qlcg_lot_internal_find(owner,source.cx,source.cz);
    bool cross=source.cx!=target.cx || source.cz!=target.cz;
    QlcgLotEntry *active=old;
    if (cross) {
        QlcgLotEntry *entry=calloc(1,sizeof(*entry));
        if (!entry || !qlcg_lot_reserve(owner,owner->lot_count+1)) {free(entry);return false;}
        entry->faction=old->faction;
        if (old->lot.type==LOT_FLAG) {
            if (!qlcg_lot_copy(&entry->lot,&old->lot)) {free(entry);return false;}
        } else {
            entry->lot.type=LOT_FLAG;entry->lot.seed=qlcg_hash_str(source.faction->uid)^owner->opt.seed;
            if (!flag_piece(&entry->lot,QLCG_FLAG_READY,flag_level_for(owner,source.faction),0)) {free(entry);return false;}
        }
        entry->lot.flag_underlay_land=qlcg_lot_internal_find(owner,target.cx,target.cz)!=NULL;
        QlcgLotEntry *underlay=NULL;
        if (old->lot.flag_underlay_land) {
            underlay=calloc(1,sizeof(*underlay));
            if (!underlay) {free(entry->lot.parts);free(entry);return false;}
            underlay->faction=old->faction;underlay->lot.type=LOT_LAND;
        }
        if (!qlcg_claims_relocate_center(owner,entry->faction,source.cx,source.cz,target.cx,target.cz)) {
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
        active=qlcg_lot_internal_find(owner,target.cx,target.cz);
    }
    active->lot.flag_x=x;active->lot.flag_z=z;active->lot.flag_moved=x!=0 || z!=0;
    if (active->lot.count) {active->lot.parts[0].x=x;active->lot.parts[0].z=z;}
    flag_position(owner,owner->factions+active->faction,target.cx,target.cz,x,z);
    flag_dirty(w,owner,&active->lot);
    qlcg_civ_economy_invalidate_farms(owner,cross);
    if (owner!=w && cross) qlcg_civ_economy_invalidate_farms(w,true);
    return true;
}

static void complete_founding(MacroWorld *w,TerritoryFaction *f,QlcgLot *lot,double day) {
    if (lot->flag_phase!=QLCG_FLAG_BUILDING || day<lot->flag_complete_day ||
        !qlcg_claims_land(w,f->cx,f->cz)) return;
    int holder=qlcg_district_owner(w,f->cx,f->cz);
    if ((holder>=0 && !f->governance.founded_by_caravan) || !qlcg_chronicle_reserve(w,1)) return;
    QlcgLot ready=*lot;
    ready.parts=NULL;
    if (!flag_piece(&ready,QLCG_FLAG_READY,lot->flag_level,0)) return;
    bool claimed=qlcg_claims_at(w,f->cx,f->cz)!=NULL;
    f->provisional=false;
    if (!qlcg_claims_transfer(w,f->cx,f->cz,holder,f->id,QLCG_CENTER_CHUNK)) {
        f->provisional=true;
        free(ready.parts);
        return;
    }
    free(lot->parts);
    *lot=ready;
    flag_fit_model(w,f,lot);
    if (claimed && w->jurisdiction) qlcg_polity_jurisdictions(w);
    qlcg_polity_summary(w);
    qlcg_governance_init(w,f);
    qlcg_road_seed_town(w,f);
    qlcg_chronicle_diplomacy(w,(int32_t)floor(day),POLITY_INDEPENDENCE,w,f,w,NULL);
    flag_dirty(w,w,lot);
}

void qlcg_community_centers_advance(MacroWorld *w,double game_day) {
    if (!w || !w->opt.artificial_enabled || !isfinite(game_day)) return;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (hooks && hooks->caravan_centers_advance) hooks->caravan_centers_advance(w,game_day);
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!f->active) continue;
        if (f->provisional) {
            QlcgLotEntry *site=qlcg_lot_internal_find(w,f->cx,f->cz);
            if (site && site->faction==i) complete_founding(w,f,&site->lot,game_day);
            continue;
        }
        if (!qlcg_community_center_seed(w,f)) continue;
        QlcgLotEntry *e=qlcg_lot_internal_find(w,f->cx,f->cz);
        QlcgLot *lot=&e->lot;
        if (lot->type!=LOT_FLAG || lot->flag_phase==QLCG_FLAG_BARE) continue;
        int wanted=flag_level_for(w,f);
        if (wanted<lot->flag_level) wanted=qlcg_clampi(f->level,wanted,lot->flag_level);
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
    for (const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e;e=qlcg_lot_faction_next(w,f->id,e)) {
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
    const QlcgLotEntry *e=qlcg_lot_internal_find(w,cx,cz);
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
        (lot->type!=LOT_CUSTOM || lot->parcel_count || lot->count || lot->extra_x || lot->extra_z)) return false;
    return !caravan_site_lot(w,cx,cz) && !qlcg_civ_farm_chunk_type(w,cx,cz);
}
static bool nearest_vacant(const MacroWorld *w,const TerritoryFaction *f,int *cx,int *cz) {
    size_t count;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&count);
    float best=INFINITY;
    const QlcgChunkClaim *chosen=NULL;
    for (const QlcgChunkClaim *p=qlcg_claims_first(w,f->id);p;p=p->next?claims+p->next-1:NULL) {
        if (p->type!=QLCG_TERRITORY_CHUNK) continue;
        float dx=(float)qlcg_world_chunk_dx(w,(int64_t)p->cx-f->cx),dz=(float)(p->cz-f->cz);
        (void)0;
        float d=dx*dx+dz*dz;
        if ((d<best || (d==best && chosen && p<chosen)) && vacant_land(w,p->cx,p->cz)) {
            best=d;chosen=p;*cx=p->cx;*cz=p->cz;
        }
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
bool qlcg_lot_altar_site(const MacroWorld *w,const TerritoryFaction *f,int *cx,int *cz) {
    for (const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e;e=qlcg_lot_faction_next(w,f->id,e)) {
        for (int i=0;i<e->lot.count;i++) if (e->lot.parts[i].work_left &&
            ((e->lot.type==LOT_PRESET && qlcg_lot_style_is_altar(e->lot.pack)) ||
             altar_room(qlcg_lot_model(e->lot.parts[i].model)))) return false;
    }
    return nearest_vacant(w,f,cx,cz);
}
static bool build_on_vacant(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,int pack,uint32_t seed) {
    QlcgCivTerritory t;
    if (!w->opt.artificial_enabled || !qlcg_civ_territory_at(w,cx,cz,&t) || t.owner!=w ||
        t.faction!=f || t.type!=QLCG_TERRITORY_CHUNK || !vacant_land(w,cx,cz)) return false;
    if(pack<0 || !qlcg_lot_style_available(pack,f->level)) return false;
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
bool qlcg_lot_build_altar(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,uint32_t seed) {
    char style[20];
    snprintf(style,sizeof(style),"temple_%d00%u",f->era>=QLCG_CIV_PREMODERN,1u+seed%4u);
    return build_on_vacant(w,f,cx,cz,qlcg_lot_style_find(style),seed);
}
bool qlcg_lot_build_manor(MacroWorld *w,const TerritoryFaction *f,uint32_t seed) {
    if(!w || !f || f->is_player || !f->active || f->level<4 || !w->opt.artificial_enabled) return false;
    int tier=f->level>=5?5:4;
    for(const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e;e=qlcg_lot_faction_next(w,f->id,e)) if(e->lot.type==LOT_PRESET) {
        const char *id=qlcg_lot_style_id(e->lot.pack);
        if(id && !strncmp(id,"house_",6) && qlcg_lot_style_level(e->lot.pack)==tier) return false;
    }
    int cx,cz;
    if(!nearest_vacant(w,f,&cx,&cz)) return false;
    char id[24];snprintf(id,sizeof(id),"house_%d00%d",tier,1+(int)(seed%7));
    return build_on_vacant(w,f,cx,cz,qlcg_lot_style_find(id),seed);
}
int qlcg_lot_homes(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementPart *out,int cap) {
    int n=0;
    for(const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e && n<cap;e=qlcg_lot_faction_next(w,f->id,e)) if(e->lot.type!=LOT_FLAG) {
        if (e->lot.type==LOT_CUSTOM) {
            int door=qlcg_lot_primary_entrance(&e->lot);
            if (!qlcg_lot_entrance_ready(&e->lot,door)) continue;
            int room=e->lot.parts[door].parent;
            if (room>=0) {
                const QlcgSettlementPart *part=e->lot.parts+room;
                const QlcgBuildingModel *model=qlcg_lot_model(part->model);
                if (model && model->kind==QLCG_BUILDING_ROOM)
                    out[n++]=relative_part(w,f,e,room);
            }
            continue;
        }
        for(int i=0;i<e->lot.count && n<cap;i++) {
            const QlcgBuildingModel *model=qlcg_lot_model(e->lot.parts[i].model);
            if(!e->lot.parts[i].work_left && model->kind==QLCG_BUILDING_ROOM && !altar_room(model)) out[n++]=relative_part(w,f,e,i);
        }
    }
    return n;
}
bool qlcg_lot_facility(const MacroWorld *w,const TerritoryFaction *f,bool tea,QlcgSettlementPart *out) {
    float best=INFINITY;
    bool has_furniture=false;
    if(!w || !f) return false;
    for(const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e;e=qlcg_lot_faction_next(w,f->id,e))
        for(int i=0;i<e->lot.count;i++) {
            const QlcgSettlementPart *obj=e->lot.parts+i;
            if (obj->work_left || obj->planned) continue;
            if (!tea && !qlcg_building_item_allows_hearth(obj->model)) continue;
            bool furniture=tea && qlcg_lot_is_seat(obj->model);
            if(has_furniture && !furniture) continue;
            const QlcgBuildingModel *m=qlcg_lot_model(obj->model);
            const QlcgBuildingSocket *mount=NULL;
            if(!furniture || qlcg_building_item_from_handle(obj->model)) {
                for(int j=0;j<m->socket_count;j++) {
                    const char *name=m->sockets[j].name;
                    QlcgSeatKind seat=qlcg_settlement_seat_socket(name);
                    if(tea?seat==QLCG_SEAT_CHAIR || (furniture && seat==QLCG_SEAT_GROUND):qlcg_settlement_fire_socket(name)) {
                        mount=m->sockets+j;break;
                    }
                }
                if(!mount && (tea || (!strstr(m->unit_id,"campfire") && !strstr(m->unit_id,"stove")))) continue;
            }
            QlcgSettlementPart p=relative_part(w,f,e,i);
            if(mount) {
                const float *v=mount->position,*q=mount->quaternion;float c=cosf(p.yaw),s=sinf(p.yaw);
                p.x+=(float)(c*v[0]-s*v[2])*p.scale;p.z+=(float)(s*v[0]+c*v[2])*p.scale;
                if(tea) p.yaw-=(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
            }
            float d=p.x*p.x+p.z*p.z;
            if(d<best || (furniture && !has_furniture)) {*out=p;best=d;has_furniture=furniture;}
        }
    return isfinite(best);
}
bool qlcg_lot_farm(const QlcgLot *lot,const QlcgCivTerritory *t,QlcgFarmPlot *out) {
    int farm_type=qlcg_lot_farm_type(lot);
    if(!farm_type) return false;
    const QlcgCropType *crop=qlcg_crop_type_find(lot->crop);
    const QlcgFarmlandType *type=crop?qlcg_farmland_type_find(crop->farmland_id):NULL;
    if(!type || type->chunk_type!=farm_type) {
        type=NULL;
        for(int i=0;i<qlcg_farmland_type_count();i++) {
            const QlcgFarmlandType *item=qlcg_farmland_type_at(i);
            if(item->chunk_type==farm_type&&(!type||item->priority>type->priority)) type=item;
        }
    }
    const char *plant=crop?crop->plant_id:qlcg_plant_species_id(qlcg_plant_species_index(lot->crop));
    if(!type || !plant) return false;
    *out=(QlcgFarmPlot){.id=t->faction?t->faction->id:-1,.cx=t->cx,.cz=t->cz,.width=QLCG_FARMLAND_SIDE,.depth=QLCG_FARMLAND_SIDE,
        .yaw=lot->turn*1.57079632679f,.stage=PD_STATE_SUBADULT,.season=PD_SEASON_SUMMER,
        .crop_id=lot->crop,.farm_type_id=type->id,.plant_id=plant};
    const QlcgParcel *parcel=qlcg_parcel_main(lot);
    if(parcel) {out->x=(float)(parcel->x+16);out->z=(float)(parcel->z+16);}
    if (lot->farm_frozen) {
        out->width=type->width;out->depth=type->depth;out->yaw=lot->farm_yaw;
        out->stage=lot->farm_stage;out->season=lot->farm_season;
    } else if (crop && type->chunk_type==QLCG_CHUNK_GARDEN && !strcmp(type->id,crop->farmland_id)) {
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
    QlcgLotEntry *entry=qlcg_lot_internal_find(owner,t->cx,t->cz);
    if (!entry || &entry->lot!=lot || entry->faction!=t->faction->id) return false;
    int days=crop->maturity_days>360?360:crop->maturity_days;
    if (!qlcg_civ_economy_credit_harvest(owner,t->faction,crop->annual_food*days/360,
        crop->annual_wood*days/360,crop->annual_fiber*days/360)) return false;
    entry->lot.farm_sown=true;entry->lot.farm_sown_day=owner->last_civ_day;
    entry->lot.revision=++owner->territory_revision;
    qlcg_civ_economy_invalidate_farms(owner,false);
    return true;
}
MacroWorld *qlcg_lot_material_world(MacroWorld *w) {
    if(!w || !qlcg_world_flat(w)) return w;
    MacroWorld *home=qlcg_infinite_find(w,0,0);
    return home?home:w;
}

bool qlcg_lot_save_material(MacroWorld *w,QlcgSavedMaterial material) {
    w=qlcg_lot_material_world(w);
    if(!w || !qlcg_saved_material_valid(material) || w->saved_material_count>=QLCG_SAVED_MATERIAL_LIMIT) return false;
    if(w->saved_material_count==w->saved_material_capacity) {
        unsigned capacity=w->saved_material_capacity?w->saved_material_capacity*2:8;
        if(capacity>QLCG_SAVED_MATERIAL_LIMIT) capacity=QLCG_SAVED_MATERIAL_LIMIT;
        QlcgSavedMaterial *next=realloc(w->saved_materials,capacity*sizeof(*next));
        if(!next) return false;
        w->saved_materials=next;w->saved_material_capacity=capacity;
    }
    w->saved_materials[w->saved_material_count++]=material;
    return true;
}

void qlcg_lot_transfer(MacroWorld *w,int cx,int cz,int from,int to,bool decommission) {
    QlcgLotEntry *entry=qlcg_lot_internal_find(w,cx,cz);
    if (entry && entry->faction==from) {
        remove_faction_lot(w,entry);
        entry->faction=to;entry->expires=0;
        add_faction_lot(w,entry);
        if (decommission && entry->lot.type==LOT_FLAG) {
            free(entry->lot.parts);entry->lot.parts=NULL;entry->lot.count=0;
            entry->lot.type=LOT_LAND;entry->lot.flag_phase=QLCG_FLAG_NONE;
            entry->lot.flag_complete_day=0.;entry->lot.flag_level=0;
            entry->lot.flag_default_camp=false;entry->lot.flag_underlay_land=false;
        }
        entry->lot.revision=++w->territory_revision;
    }
    for (int i=0;i<w->zone_count;i++) if (w->zones[i].faction==from &&
        w->zones[i].cx==cx && w->zones[i].cz==cz) w->zones[i].faction=to;
}

void qlcg_lot_claimed(MacroWorld *w,int cx,int cz,int faction) {
    QlcgLotEntry *e=qlcg_lot_internal_find(w,cx,cz);
    if (e && e->cx==cx && e->cz==cz && e->faction==-1) {
        e->faction=faction;e->expires=0;e->lot.revision=++w->territory_revision;
        add_faction_lot(w,e);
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
    if (p->parent<0 || qlcg_lot_mounted_item(p)) return plan+i;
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
        if (existing && !(c->type==QLCG_CENTER_CHUNK && existing->type==LOT_FLAG && existing->flag_default_camp)) continue;
        QlcgLotEntry *e=calloc(1,sizeof(*e));
        if (!e) goto failed;
        e->cx=c->cx;e->cz=c->cz;e->faction=f->id;e->lot.type=LOT_LAND;
        e->next=add;add=e;
        added++;
        if (c->type==QLCG_CENTER_CHUNK) {
            QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS];
            QlcgLot original={.type=LOT_CUSTOM,.parts=parts,.natural_camp=true,.camp_yaw=qlcg_settlement_yaw(f)};
            original.count=qlcg_settlement_layout(f,parts);
            const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
            QlcgSettlementChair chair={0};
            bool has_chair=hooks && hooks->camp_chair && hooks->camp_chair(w,f,&chair);
            QlcgSettlementPart seat;
            if (has_chair && existing && existing->flag_default_camp) {
                float c=cosf(original.camp_yaw),s=sinf(original.camp_yaw);
                original.has_chair=true;
                original.chair_x=11.55f*c+2.25f*s;original.chair_z=11.55f*s-2.25f*c;
                original.chair_yaw=-original.camp_yaw;
            } else if (has_chair && !qlcg_lot_facility(w,f,true,&seat)) {
                original.has_chair=true;original.chair_x=chair.x;original.chair_z=chair.z;
                original.chair_yaw=chair.yaw;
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
    if (!qlcg_lot_reserve(w,w->lot_count+added) || !split_parts(w,f->id,claims,count)) goto failed;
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
        }
        qlcg_lot_internal_link_predecessors(w);
    }
    for (QlcgLotEntry *e=w->lots;e;e=e->next) if (e->faction==f->id) {
        if (e->lot.type==LOT_FLAG) {
            free(e->lot.parts);e->lot.parts=NULL;e->lot.count=0;e->lot.type=LOT_LAND;
        }
        e->lot.flag_phase=QLCG_FLAG_NONE;e->lot.flag_level=0;e->lot.flag_complete_day=0;e->lot.flag_underlay_land=false;e->lot.flag_default_camp=false;
        remove_faction_lot(w,e);
        e->faction=-1;e->expires=day+QLCG_TERRAIN_KEEP_DAYS;e->lot.flag_moved=false;
    }
    double expires=day+QLCG_TERRAIN_KEEP_DAYS;
    if (!w->next_lot_expiry || expires<w->next_lot_expiry) w->next_lot_expiry=expires;
    int kept=0;
    for(int i=0;i<w->zone_count;i++) if(w->zones[i].faction!=f->id) w->zones[kept++]=w->zones[i];
    w->zone_count=kept;
    qlcg_claims_remove_faction(w,f->id,qlcg_terrain_edit_day(unix_ms));
    qlcg_water_remove_faction(w,f->id);
    int first=w->chunk_claims?f->flag_cell:0, end=w->chunk_claims?first+1:w->cell_count;
    if (w->claim_faction && first>=0 && end<=w->cell_count) for (int i=first;i<end;i++) if (w->claim_faction[i]==f->id) {
        w->claim_faction[i]=-1;w->claim_type[i]=0;
    }
    f->active=false;f->leader_id=0;f->leader_name[0]=0;
    for (int cell=0;w->annex_owners && cell<w->cell_count;cell++)
        if (w->annex_owners[cell]==f->id+1) w->annex_owners[cell]=0;
    memset(f->occupations,0,sizeof(f->occupations));
    if (w->chunk_claims) qlcg_claims_refresh_center_cell(w,f->flag_cell);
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
