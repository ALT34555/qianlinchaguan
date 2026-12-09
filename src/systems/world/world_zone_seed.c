#include "systems/world/settlement/world_lot.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/road/world_road.h"
#include "systems/world/settlement/world_town.h"
#include <math.h>
#include <stdlib.h>

typedef struct { QlcgZone zone;int priority; } SeedZone;
typedef struct { SeedZone *items;size_t count,capacity; } ZoneSeed;

static bool add_zone_owned(ZoneSeed *plan,int cx,int cz,int faction,int purpose,int priority) {
    if(plan->count==plan->capacity) {
        size_t capacity=plan->capacity?plan->capacity*2:128;
        SeedZone *next=realloc(plan->items,capacity*sizeof(*next));
        if(!next) return false;
        plan->items=next;plan->capacity=capacity;
    }
    plan->items[plan->count++]=(SeedZone){{cx,cz,faction,purpose},priority};
    return true;
}

static bool add_zone(const MacroWorld *w,ZoneSeed *plan,int cx,int cz,int faction,int purpose,int priority) {
    if(faction<0 || !purpose || qlcg_district_owner(w,cx,cz)!=faction || !qlcg_claims_canonical(w,&cx,cz)) return true;
    return add_zone_owned(plan,cx,cz,faction,purpose,priority);
}

static bool plan_center(const MacroWorld *w,ZoneSeed *plan,int cx,int cz,int faction) {
    static const int uses[5][5]={
        {LAND_FARM,LAND_FARM,LAND_CRAFT,LAND_FARM,LAND_FARM},
        {LAND_FARM,LAND_HOUSING,LAND_HOUSING,LAND_HOUSING,LAND_FARM},
        {LAND_CRAFT,LAND_TRADE,LAND_PUBLIC,LAND_TRADE,LAND_CRAFT},
        {LAND_FARM,LAND_HOUSING,LAND_HOUSING,LAND_HOUSING,LAND_FARM},
        {LAND_FARM,LAND_FARM,LAND_CRAFT,LAND_FARM,LAND_FARM}
    };
    if (faction<0) return true;
    for(int z=-2;z<=2;z++) for(int x=-2;x<=2;x++) {
        int tx=cx+x,tz=cz+z;
        if(qlcg_district_owner(w,tx,tz)!=faction || !qlcg_claims_land(w,tx,tz) ||
           !qlcg_claims_canonical(w,&tx,tz)) continue;
        if(!add_zone_owned(plan,tx,tz,faction,uses[z+2][x+2],1+(2-abs(x))+(2-abs(z)))) return false;
    }
    return true;
}

static int zone_order(const void *a,const void *b) {
    const SeedZone *p=a,*q=b;
    if(p->zone.cz!=q->zone.cz) return (p->zone.cz>q->zone.cz)-(p->zone.cz<q->zone.cz);
    if(p->zone.cx!=q->zone.cx) return (p->zone.cx>q->zone.cx)-(p->zone.cx<q->zone.cx);
    if(p->priority!=q->priority) return q->priority-p->priority;
    return p->zone.purpose-q->zone.purpose;
}

bool qlcg_land_seed_zones(MacroWorld *w) {
    ZoneSeed plan={0};
    size_t expected=w->lot_count+(size_t)w->faction_count*25;
    if (expected) {
        size_t capacity=128;
        while (capacity<expected) capacity*=2;
        plan.items=malloc(capacity*sizeof(*plan.items));
        if (plan.items) plan.capacity=capacity;
    }
    bool ok=true;
    for(const QlcgLotEntry *e=w->lots;e && ok;e=e->next) {
        int purpose=e->lot.type==LOT_FLAG?LAND_PUBLIC:qlcg_parcel_required_purpose(e->lot.type,e->lot.pack);
        if(e->lot.type==LOT_CUSTOM && e->lot.count) purpose=LAND_HOUSING;
        ok=add_zone(w,&plan,e->cx,e->cz,e->faction,purpose,8);
    }
    for(int i=0;ok && i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if(!f->active) continue;
        QlcgFarmPlot farms[QLCG_CIV_FARMS];
        int used=qlcg_civ_farms(w,f,farms,QLCG_CIV_FARMS);
        for(int j=0;ok && j<used;j++)
            ok=add_zone(w,&plan,farms[j].cx,farms[j].cz,f->id,LAND_FARM,8);
        if(ok) ok=plan_center(w,&plan,f->cx,f->cz,f->id);
    }
    for(int i=0;ok && w->roads && i<w->roads->nodes_used;i++) {
        const RoadNode *node=w->roads->nodes+i;
        if(node->kind==ROAD_VILLAGE && node->faction>=0)
            ok=plan_center(w,&plan,(int)floor(node->p.x/CHUNK_SIZE),(int)floor(node->p.z/CHUNK_SIZE),node->faction);
    }
    if(ok && plan.count) {
        qsort(plan.items,plan.count,sizeof(*plan.items),zone_order);
        int capacity=(int)(plan.count<QLCG_MAX_CHUNK_CLAIMS?plan.count:QLCG_MAX_CHUNK_CLAIMS);
        QlcgZone *zones=malloc((size_t)capacity*sizeof(*zones));
        ok=zones!=NULL;
        if(zones) {
            int count=0;
            for(size_t i=0;i<plan.count && count<capacity;i++) {
                QlcgZone zone=plan.items[i].zone;
                if(!count || zone.cx!=zones[count-1].cx || zone.cz!=zones[count-1].cz) zones[count++]=zone;
            }
            free(w->zones);w->zones=zones;w->zone_count=count;w->zone_capacity=capacity;
            w->territory_revision++;
        }
    }
    free(plan.items);
    return ok;
}
