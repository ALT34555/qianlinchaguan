#include "world_civ_internal.h"
#include "world_governance_internal.h"
#include "systems/world/road/world_road.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/settlement/world_lot.h"
#include "world_culture.h"
#include "systems/world/world_infinite.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int warehouse_cmp(const QlcgWarehouseEntry *e,const char *id,uint16_t wear) {
    int cmp=strcmp(e->id,id);
    if (cmp) return cmp;
    return e->wear<wear?-1:e->wear>wear?1:0;
}

static int warehouse_pos(const CivHousehold *h,const char *id,uint16_t wear,bool *found) {
    size_t lo=0,hi=h->warehouse_count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        int cmp=warehouse_cmp(&h->warehouse[mid],id,wear);
        if (cmp<0) lo=mid+1;
        else hi=mid;
    }
    *found=lo<h->warehouse_count && warehouse_cmp(&h->warehouse[lo],id,wear)==0;
    return (int)lo;
}

const char *qlcg_civ_ore_item_id(const char *stock_id) {
    if (!stock_id) return NULL;
    if (!strcmp(stock_id,"ore.copper")) return "core:copper_ore";
    if (!strcmp(stock_id,"ore.iron")) return "core:iron_ore";
    return NULL;
}

static const char *ore_stock_id(const char *id,uint16_t wear) {
    if (wear || !id) return NULL;
    if (!strcmp(id,"core:copper_ore")) return "ore.copper";
    if (!strcmp(id,"core:iron_ore")) return "ore.iron";
    return NULL;
}

bool qlcg_civ_warehouse_reserve(CivHousehold *h,size_t needed) {
    if (needed<=h->warehouse_capacity) return true;
    size_t max=SIZE_MAX/sizeof(*h->warehouse);
    if (needed>max || needed>INT_MAX) return false;
    size_t cap=h->warehouse_capacity?h->warehouse_capacity:8;
    if (cap<needed) cap=cap<=max/2 && cap*2>=needed?cap*2:needed;
    QlcgWarehouseEntry *next=realloc(h->warehouse,cap*sizeof(*next));
    if (!next) return false;
    h->warehouse=next;h->warehouse_capacity=cap;
    return true;
}

static bool warehouse_insert(CivHousehold *h,const char *id,uint32_t count,uint16_t wear,bool from_player) {
    if (!h || !id || !qlcg_civ_type_id_valid(id) || !count || count>QLCG_WAREHOUSE_STACK_MAX) return false;
    bool found=false;
    int at=warehouse_pos(h,id,wear,&found);
    if (found) {
        QlcgWarehouseEntry *e=&h->warehouse[at];
        if ((uint64_t)e->count+count>QLCG_WAREHOUSE_STACK_MAX) return false;
        e->count+=count;
        if (from_player) e->player_count+=count;
        return true;
    }
    if (!qlcg_civ_warehouse_reserve(h,h->warehouse_count+1)) return false;
    memmove(&h->warehouse[at+1],&h->warehouse[at],(h->warehouse_count-(size_t)at)*sizeof(*h->warehouse));
    h->warehouse[at]=(QlcgWarehouseEntry){.count=count,.player_count=from_player?count:0,.wear=wear,.flags=0};
    strcpy(h->warehouse[at].id,id);
    h->warehouse_count++;
    return true;
}

static void warehouse_deduct(CivHousehold *h,int at,uint32_t count,uint32_t from_player) {
    QlcgWarehouseEntry *e=&h->warehouse[at];
    e->count-=count;
    e->player_count=from_player>=e->player_count?0:e->player_count-from_player;
    if (e->player_count>e->count) e->player_count=e->count;
    if (!e->count) {
        h->warehouse_count--;
        memmove(&h->warehouse[at],&h->warehouse[at+1],(h->warehouse_count-(size_t)at)*sizeof(*h->warehouse));
    }
}

/* 扣款前预校验整张清单 */
static uint32_t road_stock(const MacroWorld *w,const TerritoryFaction *f,const char *id) {
    uint32_t private_stock=0;
    uint32_t total=qlcg_civ_warehouse_count(w,f,id,0,&private_stock);
    return qlcg_civ_player_is_leader(w,f)?total:total-private_stock;
}
static void road_take(CivHousehold *h,const char *id,uint32_t units) {
    if(!units) return;
    bool found;int at=warehouse_pos(h,id,0,&found);
    uint32_t public_stock=h->warehouse[at].count-h->warehouse[at].player_count;
    warehouse_deduct(h,at,units,units>public_stock?units-public_stock:0);
}
bool qlcg_road_upgrade(MacroWorld *w,int edge,const TerritoryFaction *f,int tier,int style) {
    RoadNetwork *n=w?w->roads:NULL;
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if(!n || !h || (unsigned)edge>=(unsigned)n->edges_used || (unsigned)style>3) return false;
    RoadEdge *e=n->edges+edge;
    if(e->retired || e->tunnel || (e->faction>=0 && e->faction!=f->id) ||
       tier!=e->tier+1 || tier>3 || (tier>=2 && f->era<QLCG_CIV_MODERN)) return false;
    double spans=ceil(e->length/CHUNK_SIZE);
    if(spans>QLCG_CIV_RESOURCE_MAX/12) return false;
    int units=(int)spans,materials=tier==1?(int)ceil(e->length/16.):units*(tier==2?5:8),energy=tier==1?0:units*tier;
    if(h->materials<materials || h->energy<energy) return false;
    const char *paving=NULL,*fuel=NULL;
    int stock_steel=0,smelt=0;
    if(tier==2) {
        paving=road_stock(w,f,"core:oil")>=(unsigned)units?"core:oil":"core:stone";
        if(road_stock(w,f,paving)<(unsigned)units) return false;
    }
    if(tier==3) {
        paving="core:steel";
        fuel=road_stock(w,f,"core:coal")>=(unsigned)units?"core:coal":"core:oil";
        stock_steel=(int)fmin(2*units,road_stock(w,f,paving));smelt=2*units-stock_steel;
        if(road_stock(w,f,fuel)<(unsigned)units || h->energy<energy+smelt ||
           road_stock(w,f,"core:iron_ore")<(unsigned)(2*smelt)) return false;
    }
    /* 先扣铁矿账本再提交他项 */
    if(smelt && !qlcg_civ_warehouse_change_ore(h,"ore.iron",-2*smelt)) return false;
    energy+=smelt;
    if(paving) road_take(h,paving,(uint32_t)(tier==3?stock_steel:units));
    if(fuel) road_take(h,fuel,(uint32_t)units);
    h->materials-=materials;h->energy-=energy;w->civ_economy->revision++;
    e->tier=(uint8_t)tier;e->style=(uint8_t)(tier==2?!strcmp(paving,"core:stone"):style);e->origin=ROAD_BUILT;e->faction=f->id;
    e->materials+=materials+(paving?units*(tier==3?2:1):0)+smelt;e->energy+=energy+(fuel?units:0);
    qlcg_road_invalidate(w);qlcg_road_changed(w,edge);return true;
}

static bool warehouse_credit(CivHousehold *h,const char *id,uint32_t count,uint16_t wear,bool from_player) {
    if (!warehouse_insert(h,id,count,wear,from_player)) return false;
    const char *stock=ore_stock_id(id,wear);
    if (stock && !qlcg_civ_stock_change_raw(h,CIV_RARE_ITEM,stock,(int)count)) {
        bool found;
        int at=warehouse_pos(h,id,wear,&found);
        warehouse_deduct(h,at,count,from_player?count:0);
        return false;
    }
    return true;
}

bool qlcg_civ_warehouse_change_ore(CivHousehold *h,const char *stock_id,int delta) {
    const char *id=qlcg_civ_ore_item_id(stock_id);
    if (!h || !id) return false;
    if (!delta) return true;
    if (delta>0) return warehouse_credit(h,id,(uint32_t)delta,0,false);
    bool found;
    int at=warehouse_pos(h,id,0,&found);
    uint32_t take=(uint32_t)(-(int64_t)delta);
    if (!found || take>h->warehouse[at].count ||
        !qlcg_civ_stock_change_raw(h,CIV_RARE_ITEM,stock_id,delta)) return false;
    uint32_t pub=h->warehouse[at].count-h->warehouse[at].player_count;
    warehouse_deduct(h,at,take,take>pub?take-pub:0);
    return true;
}

bool qlcg_civ_warehouse_rebuild_ore_stock(CivHousehold *h) {
    static const char *const minerals[] = {"ore.copper","ore.iron"};
    for (size_t k=0;k<sizeof(minerals)/sizeof(*minerals);k++) {
        const char *stock_id=minerals[k];
        const char *item_id=qlcg_civ_ore_item_id(stock_id);
        bool found;
        int at=warehouse_pos(h,item_id,0,&found);
        int amount=found?(int)h->warehouse[at].count:0;
        if (!qlcg_civ_stock_change_raw(h,CIV_RARE_ITEM,stock_id,amount)) return false;
    }
    return true;
}

static bool clone_ledger(CivHousehold *out,const CivHousehold *source) {
    *out=*source;
    out->stock=NULL;out->warehouse=NULL;out->warehouse_capacity=0;
    if (source->stock_count) {
        out->stock=malloc(source->stock_count*sizeof(*out->stock));
        if (!out->stock) return false;
        memcpy(out->stock,source->stock,source->stock_count*sizeof(*out->stock));
    }
    if (!qlcg_civ_warehouse_reserve(out,source->warehouse_count)) {
        free(out->stock);out->stock=NULL;
        return false;
    }
    if (source->warehouse_count)
        memcpy(out->warehouse,source->warehouse,source->warehouse_count*sizeof(*out->warehouse));
    return true;
}

static bool merge_ledger(CivHousehold *target,const CivHousehold *source) {
    if (target->food>QLCG_CIV_RESOURCE_MAX-source->food ||
        target->materials>QLCG_CIV_RESOURCE_MAX-source->materials ||
        target->energy>QLCG_CIV_RESOURCE_MAX-source->energy) return false;

    for (size_t i=0;i<source->warehouse_count;i++) {
        const QlcgWarehouseEntry *entry=source->warehouse+i;
        if (!warehouse_insert(target,entry->id,entry->count,entry->wear,false)) return false;
        bool found=false;
        int at=warehouse_pos(target,entry->id,entry->wear,&found);
        target->warehouse[at].player_count+=entry->player_count;
        target->warehouse[at].flags|=entry->flags;
    }
    for (unsigned i=0;i<source->stock_count;i++) {
        const QlcgCivStockEntry *entry=source->stock+i;
        if (entry->kind==CIV_RARE_ITEM && qlcg_civ_ore_item_id(entry->id)) continue;
        if (!qlcg_civ_stock_change_raw(target,entry->kind,entry->id,entry->amount)) return false;
    }
    if (!qlcg_civ_warehouse_rebuild_ore_stock(target)) return false;
    target->food+=source->food;target->materials+=source->materials;target->energy+=source->energy;
    int next=0;
    for (int i=0;i<QLCG_CIV_FARMS;i++) {
        if (!source->farms[i].active) continue;
        while (next<QLCG_CIV_FARMS && target->farms[next].active) next++;
        if (next==QLCG_CIV_FARMS) break;
        target->farms[next++]=source->farms[i];
    }
    return true;
}

static bool merge_inventory_position(CivHousehold *target,Inventory *inventory,InventoryPosition position) {
    InventoryItem item=INV_ITEM_NONE;
    uint16_t wear=0;
    unsigned amount=inventory_take_stack(inventory,position,0,&item,&wear);
    if (!amount) return true;
    const InventoryItemInfo *info=inventory_item_info(item);
    return info && warehouse_credit(target,info->id,amount,wear,false);
}

static bool annex_credit_item(void *ctx,const char *item_id,unsigned amount,uint16_t wear) {
    return warehouse_credit((CivHousehold *)ctx,item_id,amount,wear,false);
}

static bool annex_credit_ore(void *ctx,const char *ore_key,int delta) {
    return qlcg_civ_warehouse_change_ore((CivHousehold *)ctx,ore_key,delta);
}

static bool annex_add_resources(void *ctx,int food,int energy,int materials) {
    CivHousehold *target=(CivHousehold *)ctx;
    if (target->food>QLCG_CIV_RESOURCE_MAX-food ||
        target->energy>QLCG_CIV_RESOURCE_MAX-energy ||
        target->materials>QLCG_CIV_RESOURCE_MAX-materials) return false;
    target->food+=food;target->energy+=energy;target->materials+=materials;
    return true;
}

static bool merge_detached_stores(const MacroWorld *w,int faction_id,CivHousehold *target) {
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (!hooks || !hooks->annex_merge_detached) return true;
    static const QlcgWarehouseSink sink={annex_credit_item,annex_credit_ore,annex_add_resources};
    return hooks->annex_merge_detached(w,faction_id,target,&sink);
}

struct QlcgCivAnnexLedger {
    CivHousehold joined;
};

void qlcg_civ_annex_abort(QlcgCivAnnexLedger *staged) {
    if (!staged) return;
    free(staged->joined.stock);
    free(staged->joined.warehouse);
    free(staged);
}

QlcgCivAnnexLedger *qlcg_civ_annex_prepare(const MacroWorld *w,const TerritoryFaction *target,
                                           const bool *annex_flags,int64_t extra_food) {
    CivHousehold *ledger=qlcg_civ_household_mut(w,target);
    if (!ledger || !annex_flags) return NULL;
    QlcgCivAnnexLedger *staged=calloc(1,sizeof(*staged));
    if (!staged) return NULL;
    if (!clone_ledger(&staged->joined,ledger)) {
        qlcg_civ_annex_abort(staged);
        return NULL;
    }
    for (int i=0;i<w->faction_count;i++) if (annex_flags[i]) {
        CivHousehold *stores=qlcg_civ_household_mut(w,w->factions+i);
        if ((stores && !merge_ledger(&staged->joined,stores)) ||
            !merge_detached_stores(w,i,&staged->joined)) {
            qlcg_civ_annex_abort(staged);
            return NULL;
        }
    }
    if (extra_food>QLCG_CIV_RESOURCE_MAX-staged->joined.food) {
        qlcg_civ_annex_abort(staged);
        return NULL;
    }
    return staged;
}

void qlcg_civ_annex_commit(MacroWorld *w,const TerritoryFaction *target,QlcgCivAnnexLedger *staged) {
    if (!staged) return;
    CivHousehold *ledger=qlcg_civ_household_mut(w,target);
    if (!ledger) {
        qlcg_civ_annex_abort(staged);
        return;
    }
    free(ledger->stock);
    free(ledger->warehouse);
    *ledger=staged->joined;
    free(staged);
}

void qlcg_world_set_active_host(MacroWorld *root,QlcgDollRef host) {
    if (!root || (!host.id && !root->active_host.id) || qlcg_doll_ref_equal(&root->active_host,&host)) return;
    root->active_host=host;
    if (root->planes) for (size_t i=0;i<root->planes->count;i++)
        if (root->planes->items[i]) root->planes->items[i]->active_host=host;
}

bool qlcg_civ_player_is_leader(const MacroWorld *w,const TerritoryFaction *f) {
    return w && f && f->active && f->is_player && f->leader_id &&
        w->active_host.id==f->leader_id && !strcmp(w->active_host.camp_uid,f->uid) &&
        w->active_host.plane_x==w->opt.plane_x && w->active_host.plane_z==w->opt.plane_z;
}

const QlcgWarehouseEntry *qlcg_civ_warehouse_entries(const MacroWorld *w,const TerritoryFaction *f,size_t *count) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (count) *count=h?h->warehouse_count:0;
    return h?h->warehouse:NULL;
}

uint32_t qlcg_civ_warehouse_count(const MacroWorld *w,const TerritoryFaction *f,const char *id,uint16_t wear,uint32_t *player_out) {
    if (player_out) *player_out=0;
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !id) return 0;
    bool found=false;
    int at=warehouse_pos(h,id,wear,&found);
    if (!found) return 0;
    if (player_out) *player_out=h->warehouse[at].player_count;
    return h->warehouse[at].count;
}

bool qlcg_civ_warehouse_add_id(MacroWorld *w,const TerritoryFaction *f,const char *id,uint32_t count,uint16_t wear,bool from_player) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !count) return false;
    if (!warehouse_credit(h,id,count,wear,from_player)) return false;
    w->civ_economy->revision++;
    return true;
}

bool qlcg_civ_warehouse_add(MacroWorld *w,const TerritoryFaction *f,InventoryItem item,uint32_t count,uint16_t wear,bool from_player) {
    const InventoryItemInfo *info=inventory_item_info(item);
    if (!info) return false;
    uint32_t limit=inventory_wear_limit(info);
    if (!limit) wear=0;
    else if (wear>limit) wear=(uint16_t)limit;
    return qlcg_civ_warehouse_add_id(w,f,info->id,count,wear,from_player);
}

unsigned qlcg_civ_warehouse_deposit_slot(MacroWorld *w,const TerritoryFaction *f,Inventory *inv,InventoryPosition pos,unsigned max_count,bool from_player) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !inv) return 0;
    Inventory backup=*inv;
    InventoryItem item=INV_ITEM_NONE;
    uint16_t wear=0;
    unsigned taken=inventory_take_stack(inv,pos,max_count,&item,&wear);
    if (!taken) return 0;
    if (!qlcg_civ_warehouse_add(w,f,item,taken,wear,from_player)) {
        *inv=backup;
        return 0;
    }
    return taken;
}

unsigned qlcg_civ_warehouse_withdraw(MacroWorld *w,const TerritoryFaction *f,Inventory *inv,const char *id,uint16_t wear,unsigned max_count,bool as_leader) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !inv || !id) return 0;
    bool found=false;
    int at=warehouse_pos(h,id,wear,&found);
    if (!found) return 0;
    as_leader=as_leader && qlcg_civ_player_is_leader(w,f);
    uint32_t allowed=as_leader?h->warehouse[at].count:h->warehouse[at].player_count;
    if (!allowed) return 0;
    InventoryItem item=inventory_item_find(id);
    if (!item) return 0;
    unsigned want=max_count?max_count:allowed;
    if (want>allowed) want=allowed;
    Inventory next=*inv;
    unsigned given=inventory_add_worn(&next,item,want,wear);
    if (!given) return 0;
    const char *stock=ore_stock_id(id,wear);
    if (stock && !qlcg_civ_stock_change_raw(h,CIV_RARE_ITEM,stock,-(int)given)) return 0;
    uint32_t pl=given<h->warehouse[at].player_count?given:h->warehouse[at].player_count;
    warehouse_deduct(h,at,given,as_leader?pl:given);
    *inv=next;
    w->civ_economy->revision++;
    return given;
}

bool qlcg_civ_warehouse_reclaim_inventory(MacroWorld *w,const TerritoryFaction *f,Inventory *inv) {
    if (!inv) return false;
    if (!inventory_has_items(inv)) return true;
    if (!qlcg_civ_household_mut(w,f)) {
        if (!w || !f || !f->active || !w->opt.artificial_enabled) return false;
        int day=w->last_civ_day;
        if (day==INT_MIN && w->life_clock_ready) day=(int)floor(w->life_minute/1440.);
        if (day==INT_MIN || !qlcg_civ_economy_update(w,day,day,false) || !qlcg_civ_household_mut(w,f)) return false;
        if (w->last_civ_day==INT_MIN) w->last_civ_day=day;
    }
    for (int grid=INV_GRID_POCKET;grid>=INV_GRID_PACK;grid--) {
        int cols,rows;
        inventory_grid_dimensions(inv,grid,&cols,&rows);
        for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
            if (inventory_grid_item(inv,grid,x,y))
                qlcg_civ_warehouse_deposit_slot(w,f,inv,(InventoryPosition){x,y,grid},0,false);
        }
    }
    for (int slot=INV_SLOT_COUNT-1;slot>=0;slot--) {
        if (inventory_equipped(inv,(InventorySlot)slot))
            qlcg_civ_warehouse_deposit_slot(w,f,inv,(InventoryPosition){.slot=slot},0,false);
    }
    return !inventory_has_items(inv);
}

static bool entry_convertible(const QlcgWarehouseEntry *e,const InventoryItemInfo **out_info) {
    if (!e || e->wear) return false;
    const InventoryItemInfo *info=inventory_item_info(inventory_item_find(e->id));
    if (!info || info->stock_id || (!info->materials && !info->food && !info->energy)) return false;
    if (out_info) *out_info=info;
    return true;
}

bool qlcg_civ_warehouse_convert_entry(MacroWorld *w,const TerritoryFaction *f,const char *id,uint16_t wear,uint32_t count,bool as_leader) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !as_leader || !id || !count || !qlcg_civ_player_is_leader(w,f)) return false;
    bool found=false;
    int at=warehouse_pos(h,id,wear,&found);
    if (!found) return false;
    const InventoryItemInfo *info=NULL;
    if (!entry_convertible(&h->warehouse[at],&info)) return false;
    uint32_t qty=count<h->warehouse[at].count?count:h->warehouse[at].count;
    if (info->food) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->food)/info->food;
        if (qty>room) qty=room;
    }
    if (info->materials) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->materials)/info->materials;
        if (qty>room) qty=room;
    }
    if (info->energy) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->energy)/info->energy;
        if (qty>room) qty=room;
    }
    if (!qty) return false;
    h->food+=(int)(qty*info->food);
    h->materials+=(int)(qty*info->materials);
    h->energy+=(int)(qty*info->energy);
    uint32_t pub=h->warehouse[at].count-h->warehouse[at].player_count;
    uint32_t pl=qty>pub?qty-pub:0;
    warehouse_deduct(h,at,qty,pl);
    w->civ_economy->revision++;
    return true;
}

typedef struct { uint32_t total,player; } DeficitAvail;

static void consume_entry(DeficitAvail *avail,const InventoryItemInfo *info,
                          int *need_food,int *need_mat,int *need_en,int *food_cur,int *mat_cur,int *en_cur,
                          bool pub_only,int target_kind) {
    uint32_t pub=avail->total-avail->player;
    uint32_t stock=pub_only?pub:avail->player;
    if (!stock) return;
    int per=target_kind==0?info->materials:target_kind==1?info->food:info->energy;
    int *need=target_kind==0?need_mat:target_kind==1?need_food:need_en;
    if (!per || *need<=0) return;
    uint32_t want=1u+(uint32_t)(*need-1)/(unsigned)per;
    if (want>stock) want=stock;
    if (info->food) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-*food_cur)/info->food;
        if (want>room) want=room;
    }
    if (info->materials) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-*mat_cur)/info->materials;
        if (want>room) want=room;
    }
    if (info->energy) {
        uint32_t room=(uint32_t)(QLCG_CIV_RESOURCE_MAX-*en_cur)/info->energy;
        if (want>room) want=room;
    }
    if (!want) return;
    int df=(int)(want*info->food),dm=(int)(want*info->materials),de=(int)(want*info->energy);
    *food_cur+=df;*mat_cur+=dm;*en_cur+=de;
    *need_food=df>=*need_food?0:*need_food-df;
    *need_mat=dm>=*need_mat?0:*need_mat-dm;
    *need_en=de>=*need_en?0:*need_en-de;
    avail->total-=want;
    if (!pub_only) avail->player-=want;
}

static bool deficit_pass(CivHousehold *h,int need_food,int need_mat,int need_en,bool allow_player,
                         MacroWorld *w,bool partial,bool (*apply)(void *),void *context,uint32_t *public_remaining) {
    if (need_food<=0 && need_mat<=0 && need_en<=0) return !apply || apply(context);
    size_t n=h->warehouse_count;
    if (!n) return false;
    DeficitAvail local[64],*avail=n<=64?local:malloc(n*sizeof(*avail));
    if (!avail) return false;
    for (size_t i=0;i<n;i++) avail[i]=(DeficitAvail){h->warehouse[i].count,h->warehouse[i].player_count};
    int fc=h->food,mc=h->materials,ec=h->energy;
    static const char *const mat_pref[]={"core:soil","core:fiber","core:stone","core:wood"};
    static const char *const food_pref[]={"core:produce","core:grain"};
    static const char *const en_pref[]={"core:coal"};
    for (int pass=0;pass<(allow_player?2:1);pass++) {
        bool pub_only=pass==0;
        for (int k=0;k<4 && need_mat>0;k++) {
            bool found=false;int at=warehouse_pos(h,mat_pref[k],0,&found);
            const InventoryItemInfo *info=NULL;
            if (found && entry_convertible(&h->warehouse[at],&info))
                consume_entry(avail+at,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,0);
        }
        for (size_t i=0;i<n && need_mat>0;i++) {
            const InventoryItemInfo *info=NULL;
            if (entry_convertible(&h->warehouse[i],&info) && info->materials && !info->food && !info->energy)
                consume_entry(avail+i,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,0);
        }
        for (size_t i=0;i<n && need_mat>0;i++) {
            const InventoryItemInfo *info=NULL;
            if (entry_convertible(&h->warehouse[i],&info) && info->materials)
                consume_entry(avail+i,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,0);
        }
        for (int k=0;k<2 && need_food>0;k++) {
            bool found=false;int at=warehouse_pos(h,food_pref[k],0,&found);
            const InventoryItemInfo *info=NULL;
            if (found && entry_convertible(&h->warehouse[at],&info))
                consume_entry(avail+at,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,1);
        }
        for (size_t i=0;i<n && need_food>0;i++) {
            const InventoryItemInfo *info=NULL;
            if (entry_convertible(&h->warehouse[i],&info) && info->food)
                consume_entry(avail+i,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,1);
        }
        for (int k=0;k<1 && need_en>0;k++) {
            bool found=false;int at=warehouse_pos(h,en_pref[k],0,&found);
            const InventoryItemInfo *info=NULL;
            if (found && entry_convertible(&h->warehouse[at],&info))
                consume_entry(avail+at,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,2);
        }
        for (size_t i=0;i<n && need_en>0;i++) {
            const InventoryItemInfo *info=NULL;
            if (entry_convertible(&h->warehouse[i],&info) && info->energy)
                consume_entry(avail+i,info,&need_food,&need_mat,&need_en,&fc,&mc,&ec,pub_only,2);
        }
    }
    bool covered=need_food<=0 && need_mat<=0 && need_en<=0;
    if (covered && apply) covered=apply(context);
    if (w && (covered || partial) && (fc!=h->food || mc!=h->materials || ec!=h->energy)) {
        size_t keep=0;
        for (size_t i=0;i<n;i++) {
            if (!avail[i].total) continue;
            h->warehouse[keep]=h->warehouse[i];
            h->warehouse[keep].count=avail[i].total;
            h->warehouse[keep].player_count=avail[i].player;
            keep++;
        }
        h->warehouse_count=keep;
        h->food=fc;h->materials=mc;h->energy=ec;
        w->civ_economy->revision++;
    }
    if (public_remaining) for (size_t i=0;i<n;i++) public_remaining[i]=avail[i].total-avail[i].player;
    if (avail!=local) free(avail);
    return covered;
}

bool qlcg_civ_warehouse_can_cover(const MacroWorld *w,const TerritoryFaction *f,int need_food,int need_materials,int need_energy,bool allow_player) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    return h && deficit_pass(h,need_food,need_materials,need_energy,allow_player,NULL,false,NULL,NULL,NULL);
}

bool qlcg_civ_warehouse_convert_deficit(MacroWorld *w,const TerritoryFaction *f,int need_food,int need_materials,int need_energy,bool allow_player) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    return h && deficit_pass(h,need_food,need_materials,need_energy,allow_player,w,false,NULL,NULL,NULL);
}

bool qlcg_civ_warehouse_convert_if(MacroWorld *w,CivHousehold *h,int food,int materials,
                                  bool (*apply)(void *),void *context) {
    return deficit_pass(h,food,materials,0,true,w,false,apply,context,NULL);
}

size_t qlcg_gov_export_items(const MacroWorld *w,const TerritoryFaction *f,
                            const QlcgGovResource *base,QlcgGovResource *rows,size_t cap) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !cap || !h->warehouse_count) return 0;
    size_t n=h->warehouse_count;
    uint32_t local[64],*remain=n<=64?local:malloc(n*sizeof(*remain));
    if (!remain) return 0;
    for (size_t i=0;i<n;i++) remain[i]=h->warehouse[i].count-h->warehouse[i].player_count;
    deficit_pass(h,base[GOV_FOOD].need,base[GOV_MATERIALS].need,base[GOV_ENERGY].need,
        false,NULL,false,NULL,NULL,remain);
    size_t used=0;
    for (size_t i=0;i<n;) {
        const char *id=h->warehouse[i].id;
        uint64_t stock=0,available=0;
        do {
            stock+=h->warehouse[i].count-h->warehouse[i].player_count;
            available+=remain[i++];
        } while (i<n && !strcmp(id,h->warehouse[i].id));
        if (!stock || used>=cap) continue;
        QlcgGovResource *row=rows+used++;
        *row=(QlcgGovResource){.item=true,.stock=(int)(stock>INT_MAX?INT_MAX:stock),
            .exportable=(int)(available>INT_MAX?INT_MAX:available),.next_harvest=INT_MAX};
        memcpy(row->id,id,strlen(id)+1);
    }
    if (remain!=local) free(remain);
    return used;
}

bool qlcg_civ_leader_logistics(MacroWorld *w,const TerritoryFaction *f,int daily_food,int daily_energy) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || qlcg_civ_player_is_leader(w,f)) return false;
    bool changed=false;
    int nf=h->food<daily_food?daily_food-h->food:0;
    int ne=h->energy<daily_energy?daily_energy-h->energy:0;
    if ((nf>0 || ne>0) && h->warehouse_count) {
        int f0=h->food,e0=h->energy;
        deficit_pass(h,nf,0,ne,true,w,true,NULL,NULL,NULL);
        if (h->food!=f0 || h->energy!=e0) changed=true;
    }
    int reserve=qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_MATERIALS?24:16;
    if (h->materials<reserve && h->warehouse_count) {
        int m0=h->materials;
        deficit_pass(h,0,reserve-h->materials,0,false,w,true,NULL,NULL,NULL);
        if (h->materials!=m0) changed=true;
    }
    /* 留存底仓外超额折算（不动玩家物品） */
    size_t keep=0;
    for (size_t i=0;i<h->warehouse_count;i++) {
        QlcgWarehouseEntry e=h->warehouse[i];
        const InventoryItemInfo *info=NULL;
        if (entry_convertible(&e,&info)) {
            uint32_t reserve=info->materials?16u:info->food?12u:8u;
            uint32_t pub=e.count-e.player_count;
            if (pub>reserve) {
                uint32_t excess=pub-reserve;
                if (info->food) {uint32_t r=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->food)/info->food;if(excess>r)excess=r;}
                if (info->materials) {uint32_t r=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->materials)/info->materials;if(excess>r)excess=r;}
                if (info->energy) {uint32_t r=(uint32_t)(QLCG_CIV_RESOURCE_MAX-h->energy)/info->energy;if(excess>r)excess=r;}
                if (excess) {
                    h->food+=(int)(excess*info->food);
                    h->materials+=(int)(excess*info->materials);
                    h->energy+=(int)(excess*info->energy);
                    e.count-=excess;changed=true;
                }
            }
        }
        if (e.count) h->warehouse[keep++]=e;
    }
    h->warehouse_count=keep;
    if (changed) w->civ_economy->revision++;
    return changed;
}

bool qlcg_civ_request_deficit(MacroWorld *w,const TerritoryFaction *f,QlcgCivDeficitKind kind,int need_food,int need_materials,int need_energy,int day) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !qlcg_civ_player_is_leader(w,f) || h->deficit.declined_day==day) return false;
    if (h->deficit.pending) return h->deficit.kind==kind && h->deficit.day==day;
    if (!qlcg_civ_warehouse_can_cover(w,f,need_food,need_materials,need_energy,true)) return false;
    h->deficit=(QlcgCivDeficitPrompt){.pending=true,.kind=kind,.need_food=need_food,
        .need_materials=need_materials,.need_energy=need_energy,.day=day,.declined_day=h->deficit.declined_day};
    return true;
}

bool qlcg_civ_deficit_pending(const MacroWorld *w,const TerritoryFaction *f,QlcgCivDeficitPrompt *out) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !h->deficit.pending) return false;
    if (out) *out=h->deficit;
    return true;
}

static bool apply_expansion(void *context) {
    QlcgCivExpansion *claim=context;
    MacroWorld *w=claim->world;
    if (claim->water.key.kind) return qlcg_water_set(w,&claim->water,claim->faction);
    if (claim->cell<0) return qlcg_claims_add(w,claim->x,claim->z,claim->faction,QLCG_TERRITORY_CHUNK);
    w->claim_faction[claim->cell]=(int16_t)claim->faction;
    w->claim_type[claim->cell]=1;
    return true;
}

bool qlcg_civ_expansion_candidate(MacroWorld *w,const TerritoryFaction *f,QlcgCivExpansion *claim) {
    *claim=(QlcgCivExpansion){.world=w,.faction=f->id,.cell=-1};
    if (w->chunk_claims) {
        size_t count;qlcg_claims_list(w,&count);
        if (qlcg_claims_candidate(w,f->id,&claim->x,&claim->z)) return qlcg_claims_reserve(w,count+1);
        return qlcg_water_expansion_candidate(w,f->id,&claim->water);
    }
    if (!w->neighbors || !w->claim_faction || !w->claim_type || !w->water) return false;
    for (int cell=0;cell<w->cell_count;cell++) if (w->claim_faction[cell]==f->id) {
        for (int k=0;k<8;k++) {
            int nb=w->neighbors[cell*8+k];
            if (nb>=0 && nb<w->cell_count && w->claim_faction[nb]<0 && !w->water[nb]) {
                claim->cell=nb;
                return true;
            }
        }
    }
    return false;
}

bool qlcg_civ_confirm_deficit(MacroWorld *w,TerritoryFaction *f,bool accept) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h || !h->deficit.pending || !qlcg_civ_player_is_leader(w,f)) return false;
    QlcgCivDeficitPrompt p=h->deficit;
    h->deficit.pending=false;
    if (!accept) {h->deficit.declined_day=p.day;return true;}
    if (p.kind==CIV_DEFICIT_RATION) {
        if (p.day!=h->last_day || !h->starvation) return false;
        int need=p.need_food>h->food?p.need_food-h->food:0;
        if (!qlcg_civ_warehouse_convert_deficit(w,f,need,0,0,true)) return false;
        h->food-=p.need_food;h->starvation=0;w->civ_economy->revision++;
        return true;
    }
    if (p.kind==CIV_DEFICIT_UPGRADE) {
        if (qlcg_civ_pay_cost(w,f,qlcg_civ_upgrade_cost(f->level),0,true,true,NULL,NULL)!=CIV_BLOCK_NONE)
            return false;
        double day=w->life_clock_ready ? w->life_minute/1440. : w->last_civ_day;
        qlcg_community_center_seed(w,f);
        f->level++;w->territory_revision++;
        qlcg_community_centers_advance(w,day);
        if (f->level==4) qlcg_culture_evolve(w,f);
        return true;
    }
    QlcgCivExpansion claim;
    if (p.kind!=CIV_DEFICIT_EXPAND || !qlcg_civ_expansion_candidate(w,f,&claim) ||
        !qlcg_civ_expansion_commit(&claim,f,true)) return false;
    if (!claim.water.key.kind) w->territory_revision++;
    return true;
}

bool qlcg_civ_expansion_commit(QlcgCivExpansion *claim,const TerritoryFaction *f,bool warehouse) {
    return qlcg_civ_pay_cost(claim->world,f,qlcg_civ_expand_cost(),1,true,warehouse,apply_expansion,claim)==CIV_BLOCK_NONE;
}

void qlcg_civ_touch_faction(MacroWorld *w,const TerritoryFaction *f) {
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (h) h->touch_serial=++w->civ_economy->touch_clock;
}

QlcgFactionAttention qlcg_civ_faction_attention(const MacroWorld *w,const TerritoryFaction *f,int player_cx,int player_cz,bool same_plane) {
    if (!w || !f || !f->active) return CIV_ATTN_DISTANT;
    if (same_plane) {
        double dx=(double)qlcg_world_chunk_dx(w,(int64_t)f->cx-player_cx),dz=(double)f->cz-player_cz;
        (void)0;
        double dist_sq=(dx*dx+dz*dz)*((double)CHUNK_SIZE*CHUNK_SIZE);
        if (dist_sq<=256.0*256.0) return CIV_ATTN_ACTIVE;
        if (dist_sq<=800.0*800.0) return CIV_ATTN_CONCERNED;
    }
    if (f->is_player) return CIV_ATTN_CONCERNED;
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (h && h->touch_serial && h->touch_serial+8>w->civ_economy->touch_clock) return CIV_ATTN_CONCERNED;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (hooks && hooks->faction_needs_attention && hooks->faction_needs_attention(w,f))
        return CIV_ATTN_CONCERNED;
    return CIV_ATTN_DISTANT;
}

static bool shortfall_for(const MacroWorld *w,const TerritoryFaction *f,QlcgCivCost cost,bool expansion,int *nf,int *nm) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!qlcg_civ_has_community_center(w,f) || !h) return false;
    if (!expansion && f->level>=QLCG_CIV_LEVEL_MAX) return false;
    if (expansion && h->expanded>=h->population*4+f->level*8) return false;
    if (h->population<cost.population || h->starvation) return false;
    int reserve=qlcg_civ_food_reserve(w,f,h);
    *nf=h->food<cost.food+reserve?cost.food+reserve-h->food:0;
    *nm=h->materials<cost.materials?cost.materials-h->materials:0;
    return *nf>0 || *nm>0;
}

bool qlcg_civ_expand_shortfall(const MacroWorld *w,const TerritoryFaction *f,int *need_food,int *need_materials) {
    return shortfall_for(w,f,qlcg_civ_expand_cost(),true,need_food,need_materials);
}

bool qlcg_civ_upgrade_shortfall(const MacroWorld *w,const TerritoryFaction *f,int *need_food,int *need_materials) {
    return shortfall_for(w,f,qlcg_civ_upgrade_cost(f?f->level:1),false,need_food,need_materials);
}
