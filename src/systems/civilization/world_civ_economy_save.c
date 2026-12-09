#include "world_civ_internal.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_infinite.h"
#include "systems/model/plants/plant_def.h"
#include "core/binary.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { FARM_STRESS_LIMIT=7 };

static CivHousehold *household(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_civ_household_mut(w,f);
}

static bool type_id_valid(const char *id) {return qlcg_civ_type_id_valid(id);}

static int stock_limit(QlcgCivStockKind kind,const char *id) {
    return kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(id)?QLCG_WAREHOUSE_STACK_MAX:QLCG_CIV_RESOURCE_MAX;
}

static bool projected_stock(const QlcgCivStockEntry *entry) {
    return entry->kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(entry->id);
}

static void fields_household(QlCodec *io,CivHousehold *h) {
    qlcg_io_bytes(io,h->uid,17);
    h->initialized=qlcg_io_i32(io,h->initialized);h->population=qlcg_io_i32(io,h->population);
    h->food=qlcg_io_i32(io,h->food);
    h->materials=qlcg_io_i32(io,h->materials);
    h->energy=qlcg_io_i32(io,h->energy);
    h->last_day=qlcg_io_i32(io,h->last_day);h->starvation=qlcg_io_i32(io,h->starvation);
    h->growth_days=qlcg_io_i32(io,h->growth_days);h->work_days=qlcg_io_i32(io,h->work_days);h->expanded=qlcg_io_i32(io,h->expanded);
    h->harvests=qlcg_io_i32(io,h->harvests);
    h->cycle_days=qlcg_io_i32(io,h->cycle_days);
    int slots=2;
    {
        h->start_pending=qlcg_io_bool(io,h->start_pending);
        if (!io->reading) for (int p=2;p<QLCG_CIV_FARMS;p++) if (h->farms[p].active) slots=p+1;
        slots=(int)qlcg_io_uint(io,slots,1);
        if (slots>QLCG_CIV_FARMS) {io->ok=false;return;}
    }
    for (int p=0;p<slots;p++) {
        CivFarm *farm=h->farms+p;
        farm->active=qlcg_io_i32(io,farm->active);farm->cx=qlcg_io_i32(io,farm->cx);farm->cz=qlcg_io_i32(io,farm->cz);
        farm->age=qlcg_io_i32(io,farm->age);farm->last_harvest=qlcg_io_i32(io,farm->last_harvest);
        farm->stage=qlcg_io_i32(io,farm->stage);farm->season=qlcg_io_i32(io,farm->season);
        qlcg_io_string(io,farm->farm_type_id,QLCG_CIV_TYPE_ID);
        qlcg_io_string(io,farm->crop_id,QLCG_CIV_TYPE_ID);
        farm->stress_days=qlcg_io_i32(io,farm->stress_days);
    }
}

static void stock_fields(QlCodec *io,CivHousehold *h) {
    uint16_t count=h->stock_count;
    if (!io->reading) {
        for (int i=0;i<h->stock_count;i++) if (projected_stock(h->stock+i)) count--;
    }
    count=(uint16_t)qlcg_io_uint(io,count,2);
    if (io->reading) {
        const size_t entry_bytes=1+2+sizeof(h->stock->id)+4;
        if (!io->ok || count>(io->limit-io->bytes)/entry_bytes ||
            (count && !(h->stock=calloc(count,sizeof(*h->stock))))) {io->ok=false;return;}
        h->stock_count=count;
    }
    const QlcgCivStockEntry *previous=NULL;
    for (int i=0;io->ok && i<h->stock_count;i++) {
        QlcgCivStockEntry *entry=h->stock+i;
        if (!io->reading && projected_stock(entry)) continue;
        entry->kind=(QlcgCivStockKind)qlcg_io_uint(io,entry->kind,1);
        qlcg_io_string(io,entry->id,sizeof(entry->id));
        entry->amount=qlcg_io_i32(io,entry->amount);
        if ((unsigned)entry->kind>CIV_RARE_ITEM || !type_id_valid(entry->id) || entry->amount<=0 ||
            entry->amount>stock_limit(entry->kind,entry->id) || projected_stock(entry) ||
            (previous && (previous->kind>entry->kind ||
            (previous->kind==entry->kind && strcmp(previous->id,entry->id)>=0)))) io->ok=false;
        previous=entry;
    }
}

static bool valid_household(const CivHousehold *h) {
    if (h->uid[16] || h->initialized!=1 || h->population<0 || h->population>QLCG_TOWN_RESIDENTS ||
        h->food<0 || h->food>QLCG_CIV_RESOURCE_MAX || h->materials<0 || h->materials>QLCG_CIV_RESOURCE_MAX ||
        h->energy<0 || h->energy>QLCG_CIV_RESOURCE_MAX || h->starvation<0 || h->starvation>1000000 ||
        h->last_day==INT_MIN || h->last_day>INT_MAX-2440588 ||
        h->growth_days<0 || h->growth_days>30 || h->work_days<0 || h->work_days>1000000 || h->expanded<0 || h->expanded>1000000 ||
        h->harvests<0 || h->harvests>1000000 || h->cycle_days<1 || h->cycle_days>3650) return false;
    for (int p=0;p<QLCG_CIV_FARMS;p++) {
        const CivFarm *farm=h->farms+p;
        if (farm->active<0 || farm->active>1 || farm->age<-1 || farm->age>3650 ||
            farm->stage<0 || farm->stage>PD_STATE_WITHERED || farm->season<0 || farm->season>3 ||
            farm->stress_days<0 || farm->stress_days>FARM_STRESS_LIMIT ||
            (farm->age<0 && farm->stage!=PD_STATE_PLANTED && farm->stage!=PD_STATE_WITHERED) ||
            (farm->active && (farm->last_harvest>h->last_day || !type_id_valid(farm->farm_type_id) || !type_id_valid(farm->crop_id)))) return false;
    }
    return true;
}

static void compact_warehouse_entry(QlCodec *io,QlcgWarehouseEntry *e,const QlcgWarehouseEntry *prev) {
    enum { WH_WEAR=1, WH_PLAYER=2, WH_ALL_PLAYER=4, WH_FLAGS=8 };
    bool same=prev && !strcmp(prev->id,e->id);
    unsigned size=(unsigned)qlcg_io_uint(io,same?0:strlen(e->id),1);
    if (size>=sizeof(e->id) || (!size && !prev)) {io->ok=false;return;}
    if (size) {
        qlcg_io_bytes(io,e->id,size);
        if (io->reading && memchr(e->id,'\0',size)) io->ok=false;
    } else if (io->reading) memcpy(e->id,prev->id,sizeof(e->id));

    unsigned flags=(e->wear?WH_WEAR:0)|(e->flags?WH_FLAGS:0)|
        (e->player_count==e->count?WH_ALL_PLAYER:e->player_count?WH_PLAYER:0);
    flags=(unsigned)qlcg_io_uint(io,flags,1);
    if (flags>15 || (flags&(WH_PLAYER|WH_ALL_PLAYER))==(WH_PLAYER|WH_ALL_PLAYER)) {io->ok=false;return;}
    e->count=(uint32_t)qlcg_io_uint(io,e->count,4);
    if (flags&WH_WEAR) e->wear=(uint16_t)qlcg_io_uint(io,e->wear,2);
    if (flags&WH_FLAGS) e->flags=(uint16_t)qlcg_io_uint(io,e->flags,2);
    if (flags&WH_PLAYER) e->player_count=(uint32_t)qlcg_io_uint(io,e->player_count,4);
    if (flags&WH_ALL_PLAYER) e->player_count=e->count;
}

static void warehouse_fields(QlCodec *io,CivHousehold *h) {
    uint32_t count=(uint32_t)qlcg_io_uint(io,h->warehouse_count,4);
    if (io->reading) {
        const size_t entry_min=6;
        if (!io->ok || count>(io->limit-io->bytes)/entry_min) {io->ok=false;return;}
    }
    const QlcgWarehouseEntry *prev=NULL;
    for (uint32_t i=0;io->ok && i<count;i++) {
        QlcgWarehouseEntry e=io->reading?(QlcgWarehouseEntry){0}:h->warehouse[i];
        compact_warehouse_entry(io,&e,prev);
        if (!type_id_valid(e.id) || !e.count || e.count>QLCG_WAREHOUSE_STACK_MAX || e.player_count>e.count) io->ok=false;
        if (io->ok && prev) {
            int cmp=strcmp(prev->id,e.id);
            if (cmp>0 || (!cmp && prev->wear>=e.wear)) io->ok=false;
        }
        if (io->ok) {
            const InventoryItemInfo *info=inventory_item_info(inventory_item_find(e.id));
            if (info && e.wear>inventory_wear_limit(info)) io->ok=false;
        }
        if (io->ok && io->reading) {
            if (!qlcg_civ_warehouse_reserve(h,i+1)) {io->ok=false;return;}
            h->warehouse[i]=e;
            h->warehouse_count++;
        }
        if (io->ok) prev=h->warehouse+i;
    }
}

bool qlcg_civ_economy_write(FILE *file,const MacroWorld *w) {
    unsigned count=0;
    int ids[MAX_FACTIONS];
    for (int i=0;w && i<w->faction_count && i<MAX_FACTIONS;i++)
        if (household(w,w->factions+i)) ids[count++]=i;
    long begin=qlcg_section_begin_ver(file,"ECON",QLCG_CIV_ECON_SAVE_VERSION);
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_io_uint(&io,count,4);
    for (unsigned k=0;k<count && io.ok;k++) {
        int id=ids[k];
        CivHousehold copy=*household(w,w->factions+id);
        qlcg_io_uint(&io,id,4);fields_household(&io,&copy);stock_fields(&io,&copy);
        warehouse_fields(&io,&copy);
    }
    return io.ok && qlcg_section_finish(file,begin);
}

static bool economy_read(QlCodec io,MacroWorld *w) {
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>MAX_FACTIONS) return false;
    struct CivEconomy *made=w?calloc(1,sizeof(*made)):NULL;
    if (w && !made) return false;
    int previous=-1,recovered_day=INT_MIN;
    for (uint32_t n=0;n<count && io.ok;n++) {
        uint32_t id=(uint32_t)qlcg_io_uint(&io,0,4);
        if (id>=MAX_FACTIONS || (int)id<=previous) {io.ok=false;break;}
        CivHousehold scratch={0};
        previous=(int)id;CivHousehold *h=made?&made->factions[id]:&scratch;
        h->deficit.declined_day=INT_MIN;
        fields_household(&io,h);
        if (io.ok) stock_fields(&io,h);
        if (io.ok) warehouse_fields(&io,h);
        if (io.ok) io.ok=qlcg_civ_warehouse_rebuild_ore_stock(h);
        if (!valid_household(h) || (w && (id>=(uint32_t)w->faction_count || memcmp(h->uid,w->factions[id].uid,17) ||
            (!h->start_pending && w->last_civ_day!=INT_MIN && h->last_day>w->last_civ_day)))) io.ok=false;
        if (io.ok && w) {
            if (!h->start_pending && h->last_day>recovered_day) recovered_day=h->last_day;
            int width=w->equator_chunks>0?w->equator_chunks:(int)lroundf(w->circumference/CHUNK_SIZE);
            for (int p=0;p<QLCG_CIV_FARMS;p++) if (h->farms[p].active) {
                int cx=h->farms[p].cx,cz=h->farms[p].cz;
                if (fabs((double)cx)>width/2.+1. || !qlcg_claims_canonical(w,&cx,cz)) io.ok=false;
            }
        }
        if (!made) {free(scratch.stock);free(scratch.warehouse);}
    }
    bool ok=io.ok && io.bytes==io.limit;
    if (ok && w) {
        made->farm_revision=qlcg_civ_farms_revision(w)+1;made->revision=w->civ_economy?w->civ_economy->revision+1:1;
        qlcg_civ_economy_free(w);w->civ_economy=made;made=NULL;
        for (int i=0;i<w->faction_count;i++) {
            TerritoryFaction *f=w->factions+i;
            const CivHousehold *h=household(w,f);
            if (!h || !h->population || f->leader_id || qlcg_civ_npc_count(w,f)) continue;
            for (int j=0;j<h->population;j++) f->occupations[j%3]++;
            f->leader_id=qlcg_doll_resident_id(f,0);
        }
        if (w->last_civ_day==INT_MIN) w->last_civ_day=recovered_day;
    }
    if (made) for (int i=0;i<MAX_FACTIONS;i++) {free(made->factions[i].stock);free(made->factions[i].warehouse);}
    free(made);return ok;
}

bool qlcg_civ_economy_read(FILE *file,long limit,MacroWorld *w) {
    long end;
    uint32_t version;
    if (!qlcg_section_open_ver(file,"ECON",limit,QLCG_CIV_ECON_SAVE_VERSION,&version,&end) || version!=QLCG_CIV_ECON_SAVE_VERSION) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    return economy_read(io,w) && ftell(file)==end;
}

bool qlcg_civ_economy_read_mem(const void *data,size_t size,MacroWorld *w) {
    if (!data || size>QLCG_FILE_LIMIT) return false;
    return economy_read(qlcg_codec_mem((void *)data,true,size),w);
}
