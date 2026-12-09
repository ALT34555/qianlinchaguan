#include "doll_life_internal.h"
#include "doll_ops_hooks.h"
#include "doll_family.h"
#include "doll_life_save.h"
#include "doll_affordance.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/world/caves/cave_ore.h"

static bool hook_family_node_exists(const MacroWorld *root,QlcgDollFamilyRef ref) {
    return qlcg_doll_family_node(root,ref)!=NULL;
}

static int hook_governance_patrol_slot(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp) return f->occupations[DOLL_ROLE_PATROL]?0:-1;
    uint32_t people=camp->active_slots&~qlcg_doll_away(camp);
    int chosen=-1;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (people&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->role!=DOLL_ROLE_PATROL || r->controlled || r->placed || !qlcg_doll_adult(r) ||
            r->combat.unconscious || qlcg_doll_work_blocked(r)) continue;
        if (chosen<0 || r->id<camp->residents[chosen].id) chosen=i;
    }
    return chosen;
}

static bool hook_crop_harvest_pending(const MacroWorld *w,const TerritoryFaction *f,int plot) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    return camp && (unsigned)plot<QLCG_CIV_FARMS && camp->crops[plot].pending;
}

static bool hook_camp_chair(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementChair *out) {
    if (out) *out=(QlcgSettlementChair){0};
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp) return false;
    if (out) *out=(QlcgSettlementChair){
        .valid=true,.x=camp->chair_x,.z=camp->chair_z,.yaw=camp->chair_yaw,.has_owner=camp->chair_owner!=0};
    return true;
}

static bool annex_credit_inv_pos(void *ctx,const QlcgWarehouseSink *sink,Inventory *inv,InventoryPosition pos) {
    InventoryItem item=INV_ITEM_NONE;
    uint16_t wear=0;
    unsigned amount=inventory_take_stack(inv,pos,0,&item,&wear);
    if (!amount) return true;
    const InventoryItemInfo *info=inventory_item_info(item);
    return info && sink->credit_item(ctx,info->id,amount,wear);
}

static bool hook_annex_merge_detached(const MacroWorld *w,int faction_id,void *ctx,const QlcgWarehouseSink *sink) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,faction_id);
    if (!camp) return true;
    const QlcgCaravan *party=&camp->caravan;
    if (!sink->add_resources(ctx,party->food,party->energy,party->center_paid)) return false;
    if ((party->packed_flag && !sink->credit_item(ctx,"core:flag",1,0)) ||
        (party->copper_ore && !sink->credit_ore(ctx,"ore.copper",party->copper_ore)) ||
        (party->iron_ore && !sink->credit_ore(ctx,"ore.iron",party->iron_ore))) return false;
    for (int slot=0;slot<QLCG_LIFE_RESIDENTS;slot++) if (camp->reclaim_slots&(1u<<slot)) {
        Inventory inv=camp->residents[slot].inventory;
        for (int grid=INV_GRID_POCKET;grid>=INV_GRID_PACK;grid--) {
            int cols,rows;
            inventory_grid_dimensions(&inv,grid,&cols,&rows);
            for (int y=0;y<rows;y++) for (int x=0;x<cols;x++)
                if (!annex_credit_inv_pos(ctx,sink,&inv,(InventoryPosition){x,y,grid})) return false;
        }
        for (int gear=INV_SLOT_COUNT-1;gear>=0;gear--)
            if (!annex_credit_inv_pos(ctx,sink,&inv,(InventoryPosition){.slot=gear})) return false;
    }
    return true;
}

static bool hook_faction_needs_attention(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp) return false;
    if (qlcg_doll_away(camp)) return true;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=&camp->residents[i];
        if (r->controlled || r->family_id || (r->id!=f->leader_id && (qlcg_doll_named(r) || r->clan.serial)))
            return true;
    }
    return false;
}

static bool hook_construction_crew_masks(const MacroWorld *w,const TerritoryFaction *f,
                                        uint32_t *carpenters,uint32_t *masons) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp) return false;
    uint32_t c=0,m=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        uint32_t bit=1u<<i;
        if (!(camp->active_slots&bit) || (qlcg_doll_away(camp)&bit)) continue;
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->controlled || r->placed || r->combat.unconscious || !qlcg_doll_adult(r) || qlcg_doll_work_blocked(r))
            continue;
        int job=qlcg_doll_job(r->role);
        if (job==DOLL_JOB_CARPENTER) c|=bit;
        if (job==DOLL_JOB_MASON) m|=bit;
    }
    *carpenters=c;*masons=m;
    return true;
}

static bool hook_daily_labor(const MacroWorld *w,const TerritoryFaction *f,int watch_slot,QlcgDollDailyLabor *out) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp) return false;
    QlcgDollDailyLabor result={0};
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        bool adult=qlcg_doll_adult(r);
        if (adult) result.adults++;
        if (r->controlled) continue;
        int points=r->gestation_minutes?4:adult?3:r->age_days<6*QLCG_DOLL_YEAR_DAYS?1:2;
        if (qlcg_doll_away(camp)&(1u<<i)) {result.away+=points;continue;}
        result.food+=points;
        bool unfit=qlcg_doll_work_blocked(r) || r->combat.unconscious;
        if (!r->placed && !unfit && i!=watch_slot && r->role!=DOLL_ROLE_CARPENTER && r->role!=DOLL_ROLE_MASON) {
            result.helpers++;
            if (adult && r->role==DOLL_ROLE_PROCESS) result.idle_helper=true;
        }
        if (adult && !r->placed) {
            if (unfit) {
                result.blocked++;
                if (r->role==DOLL_ROLE_GATHER) result.blocked_farmers++;
                continue;
            }
            if (r->role==DOLL_ROLE_GATHER) result.farmers++;
            if (r->role==DOLL_ROLE_FORAGER) result.foragers++;
            if (r->role==DOLL_ROLE_CARPENTER) result.carpenters++;
            if (r->role==DOLL_ROLE_MASON) result.masons++;
        }
    }
    for (unsigned i=0;i<camp->bucket_count;i++) {
        const QlcgDollPopulationBucket *b=camp->buckets+i;
        bool adult=b->age>=4;
        result.food+=b->count*(b->pregnant?4:adult?3:b->age<3?1:2);
        if (!adult) continue;
        result.adults+=b->count;
        result.farmers+=b->count*(b->job==qlcg_doll_job(DOLL_ROLE_GATHER));
        result.foragers+=b->count*(b->job==DOLL_JOB_FORAGER);
        result.carpenters+=b->count*(b->job==DOLL_JOB_CARPENTER);
        result.masons+=b->count*(b->job==DOLL_JOB_MASON);
        result.helpers+=b->count*(b->job!=DOLL_JOB_CARPENTER && b->job!=DOLL_JOB_MASON);
    }
    *out=result;
    return true;
}

static void hook_mine_forecast(const MacroWorld *w,const TerritoryFaction *f,int ore[3]) {
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
    if (!camp || !w->cave_geology) return;
    const QlcgCaveVisit *visits[QLCG_LIFE_RESIDENTS];
    int count=0;
    uint32_t members=camp->active_slots&~qlcg_doll_away(camp);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (members&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        const QlcgCaveVisit *visit=&r->cave_visit;
        if (r->controlled || r->placed || r->combat.unconscious || r->role!=DOLL_ROLE_MASON ||
            qlcg_doll_work_blocked(r) || r->cave_mode!=DOLL_CAVE_MINE || !visit->id ||
            qlcg_cave_deposit_spent(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z)) continue;
        bool counted=false;
        for (int j=0;j<count;j++) counted|=visits[j]->id==visit->id && visits[j]->ore_segment==visit->ore_segment &&
            visits[j]->ore_point.x==visit->ore_point.x && visits[j]->ore_point.z==visit->ore_point.z;
        if (counted) continue;
        visits[count++]=visit;
        if (visit->ore_kind==CAVE_ORE_COAL) ore[0]++;
        if (visit->ore_kind==CAVE_ORE_COPPER) ore[1]++;
        if (visit->ore_kind==CAVE_ORE_IRON) ore[2]++;
    }
}

static bool hook_is_festival_day(const MacroWorld *w,const TerritoryFaction *f,double unix_ms,int utc_offset) {
    QlcgDollCamp calendar={.culture=qlcg_culture_for_faction(w,f)};
    return qlcg_doll_camp_day_kind(&calendar,unix_ms,utc_offset)==DOLL_DAY_FESTIVAL;
}

static void hook_spend_away_food(MacroWorld *w,int faction,int food) {
    QlcgDollLifeCamp *camp=qlcg_doll_roster(w,faction,w->life_minute*60000.);
    if (!camp) return;
    int64_t next=(int64_t)camp->caravan.food-food;
    camp->caravan.food=next<=0?0:next>QLCG_CIV_RESOURCE_MAX?QLCG_CIV_RESOURCE_MAX:(int)next;
}

static int hook_starve_resident(MacroWorld *w,int faction,int32_t day) {
    TerritoryFaction *tf=w->factions+faction;
    const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,tf);
    if (!camp) return -1;
    const QlcgDollOpsHooks *ops=qlcg_doll_ops_hooks();
    if (ops && ops->bucket_starve && ops->bucket_starve(w,tf)) return 1;
    for (int slot=QLCG_LIFE_RESIDENTS-1;slot>=0;slot--) {
        const QlcgDollLifeResident *r=&camp->residents[slot];
        if (!(camp->active_slots&(1u<<slot)) || (qlcg_doll_away(camp)&(1u<<slot)) ||
            r->controlled || r->gestation_minutes || qlcg_doll_named(r) ||
            qlcg_doll_contact_age(r,day)<=7) continue;
        int role=qlcg_doll_job(r->role);
        if ((unsigned)role>=DOLL_SETTLEMENT_JOBS || !tf->occupations[role]) continue;
        tf->occupations[role]--;
        qlcg_doll_life_sync_population(w,faction);
        return 1;
    }
    return 0;
}

static int hook_resolve_host_faction(const MacroWorld *w,QlcgDollRef host) {
    int focus=-1;
    qlcg_doll_resolve(w,host,NULL,&focus);
    return focus;
}

/* 仅注册人偶域自身回调 */
void qlcg_doll_register_world_hooks(void) {
    static const QlcgWorldDollHooks hooks={
        .family_node_exists=hook_family_node_exists,
        .governance_patrol_slot=hook_governance_patrol_slot,
        .crop_harvest_pending=hook_crop_harvest_pending,
        .camp_chair=hook_camp_chair,
        .camp_seat_occupied=qlcg_camp_seat_occupied,
        .annex_merge_detached=hook_annex_merge_detached,
        .faction_needs_attention=hook_faction_needs_attention,
        .construction_crew_masks=hook_construction_crew_masks,
        .daily_labor=hook_daily_labor,
        .offer_harvest=qlcg_doll_life_offer_harvest,
        .mine_forecast=hook_mine_forecast,
        .is_festival_day=hook_is_festival_day,
        .appoint_priest=qlcg_doll_appoint_priest,
        .spend_away_food=hook_spend_away_food,
        .starve_resident=hook_starve_resident,
        .reclaim_count=qlcg_doll_life_reclaim_count,
        .sync_population=qlcg_doll_life_sync_population,
        .life_free=qlcg_doll_life_free,
        .resolve_host_faction=hook_resolve_host_faction,
        .life_clock=qlcg_doll_life_clock,
        .life_step=qlcg_doll_life_step,
        .life_calendar=qlcg_doll_life_calendar,
        .life_jump=qlcg_doll_life_jump,
        .life_write=qlcg_doll_life_write,
        .life_read=qlcg_doll_life_read,
        .family_reindex=qlcg_doll_family_reindex,
    };
    qlcg_world_set_doll_hooks(&hooks);
}
