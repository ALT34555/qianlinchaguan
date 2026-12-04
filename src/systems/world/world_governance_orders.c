#include "world_governance_internal.h"
#include "world_civ_internal.h"
#include "world_claims.h"
#include "world_lot.h"
#include "world_town.h"
#include "world_road.h"
#include "../dolls/doll_life.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    TerritoryFaction *issuer;
    QlcgGovOrder *order;
    unsigned target;
    int priority;
} Work;

static bool live(const QlcgGovOrder *order) {
    return order->id && (order->state==GOV_RUNNING || order->state==GOV_WAITING);
}

static const TerritoryFaction *up(const MacroWorld *w,const TerritoryFaction *f) {
    if (!f->parent_uid[0] || (unsigned)f->polity_parent>=(unsigned)w->faction_count) return NULL;
    const TerritoryFaction *parent=w->factions+f->polity_parent;
    return parent->active && !strcmp(parent->uid,f->parent_uid)?parent:NULL;
}

static int owned_target(const MacroWorld *w,const TerritoryFaction *actor,const QlcgGovOrder *order) {
    QlcgDollRef id=qlcg_gov_ref(w,actor);
    for (unsigned j=0;j<order->targets;j++)
        if (!(order->done&(1u<<j)) && !qlcg_gov_compare_ref(id,order->target[j].faction)) return (int)j;
    return -1;
}

static bool assignment(const QlcgGovOrder *order,unsigned at) {
    return (order->kind!=GOV_MATCH && order->kind!=GOV_IMPORT) || at==0;
}

static bool suitable_site(const MacroWorld *w,const TerritoryFaction *f,const QlcgLotEntry *e) {
    return e->faction==f->id && !e->lot.offset_x && !e->lot.offset_z &&
        (e->lot.type==LOT_CUSTOM || e->lot.type==LOT_PRESET) && e->lot.count &&
        qlcg_district_owner(w,e->cx,e->cz)==f->id;
}

static bool works_targets(const MacroWorld *w,const TerritoryFaction *f,QlcgGovOrder *order) {
    for (const QlcgLotEntry *e=qlcg_lot_faction_next(w,f->id,NULL);e && order->targets<order->amount;
         e=qlcg_lot_faction_next(w,f->id,e)) {
        if (!suitable_site(w,f,e)) continue;
        int total,left;qlcg_lot_work_amount(w,e->cx,e->cz,&e->lot,&total,&left);
        if (!left || !total) continue;
        order->target[order->targets++]=(QlcgGovTarget){.faction=qlcg_gov_ref(w,f),
            .x=e->cx,.z=e->cz,.reference=e->lot.parts[0].model,.goal=total};
    }
    return order->targets==order->amount;
}

static bool settlement_node(const RoadNode *n) {
    return n->kind==ROAD_FLAG || n->kind==ROAD_VILLAGE;
}

static bool road_targets(const MacroWorld *w,const TerritoryFaction *f,QlcgGovOrder *order) {
    const RoadNetwork *net=w->roads;
    if (!net) return false;
    for (int i=net->owned[f->id];i>=0 && order->targets<order->amount;i=net->nodes[i].next_owned) {
        for (int j=net->nodes[i].first;j>=0 && order->targets<order->amount;) {
            const RoadEdge *edge=net->edges+j;
            int index=j;j=edge->next[edge->b==i];
            if (edge->a!=i || edge->tier || edge->retired || edge->tunnel || edge->faction!=f->id) continue;
            if (order->kind==GOV_LINK && (!settlement_node(net->nodes+edge->a) || !settlement_node(net->nodes+edge->b))) continue;
            order->target[order->targets++]=(QlcgGovTarget){.faction=qlcg_gov_ref(w,f),
                .x=edge->a,.z=edge->b,.reference=index,.goal=1,.materials=(int)ceil(edge->length/16.)};
        }
    }
    return order->targets==order->amount;
}

static bool harvest_target(const MacroWorld *w,const TerritoryFaction *f,QlcgGovTarget *target) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h) return false;
    int best=-1;
    for (int i=0;i<QLCG_CIV_FARMS;i++) {
        const CivFarm *farm=h->farms+i;
        const QlcgCropType *crop=farm->active?qlcg_crop_type_find(farm->crop_id):NULL;
        if (!crop || !crop->annual_food || qlcg_district_owner(w,farm->cx,farm->cz)!=f->id) continue;
        if (best<0 || farm->age>h->farms[best].age) best=i;
    }
    if (best<0) return false;
    *target=(QlcgGovTarget){.faction=qlcg_gov_ref(w,f),.reference=best,.x=h->farms[best].cx,
        .z=h->farms[best].cz,.goal=h->farms[best].last_harvest};
    return true;
}

static int patrol_slot(const MacroWorld *w,const TerritoryFaction *f) {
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

bool qlcg_gov_patrol_ready(const MacroWorld *w,const TerritoryFaction *f) {
    return patrol_slot(w,f)>=0;
}

static void watch_post(const MacroWorld *w,const TerritoryFaction *f,int *x,int *z) {
    *x=f->cx;*z=f->cz;
    size_t count;
    const QlcgChunkClaim *all=qlcg_claims_list(w,&count);
    int best=INT_MAX;
    for (const QlcgChunkClaim *p=qlcg_claims_first(w,f->id);p;p=p->next?all+p->next-1:NULL) {
        if (!p->edges) continue;
        int distance=abs(p->cx-f->cx)+abs(p->cz-f->cz);
        if (distance>=best) continue;
        for (int dir=0;dir<4;dir++) {
            int neighbor=qlcg_district_owner(w,p->cx+qlcg_claim_directions[dir][0],p->cz+qlcg_claim_directions[dir][1]);
            if (neighbor==f->id) continue;
            best=distance;*x=p->cx;*z=p->cz;break;
        }
    }
}

static bool child_targets(const MacroWorld *w,const TerritoryFaction *f,QlcgGovOrder *order,bool direct) {
    for (unsigned at=0;at<order->amount;at++) {
        const TerritoryFaction *best=NULL;int goal=0,best_need=-1;
        for (int i=0;i<w->faction_count;i++) {
            const TerritoryFaction *child=w->factions+i;
            if (!child->active || child==f || (direct?up(w,child)!=f:!qlcg_gov_descendant(w,child,f))) continue;
            bool chosen=false;
            for (unsigned j=0;j<at;j++) chosen|=order->target[j].faction.id==(unsigned)i+1;
            if (chosen) continue;
            const CivHousehold *stock=qlcg_civ_household_mut(w,child);
            if (!stock) continue;
            int reserve=order->kind==GOV_CHILD_FOOD?qlcg_civ_food_reserve(w,child,stock):0;
            int need=order->kind==GOV_CHILD_FOOD?reserve-stock->food:0;
            if (need<0 || (order->kind==GOV_CHILD_FOOD && !need)) continue;
            if (!best || need>best_need || (need==best_need && strcmp(child->uid,best->uid)<0)) {
                best=child;goal=reserve;best_need=need;
            }
        }
        if (!best) return false;
        order->target[at]=(QlcgGovTarget){.faction=qlcg_gov_ref(w,best),.goal=goal};
        order->targets++;
    }
    return true;
}

static bool match_targets(const MacroWorld *w,const TerritoryFaction *f,QlcgGovOrder *order) {
    QlcgDollRef other={0},any={0};
    int quantity=0,resource=0;
    for (unsigned i=0;i<order->amount;i++) {
        if (!qlcg_gov_match(w,f,order->kind==GOV_IMPORT,any,other,&other,&quantity,&resource)) return false;
        order->target[i+1]=(QlcgGovTarget){.faction=other,.goal=quantity,.reference=resource};
        order->targets++;
    }
    return true;
}

bool qlcg_governance_preview_order(MacroWorld *w,const TerritoryFaction *f,unsigned option,QlcgGovOrder *out) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!out || option>=2 || !h || !qlcg_civ_has_community_center(w,f)) return false;
    const QlcgGovRegime *regime=qlcg_governance_regime(qlcg_governance_regime_id(w,f));
    QlcgGovOrderSpec spec=regime->orders[option];
    *out=(QlcgGovOrder){.kind=spec.kind,.amount=spec.amount,.targets=1,.issued=qlcg_gov_day(w)};
    QlcgGovTarget *target=out->target;
    target->faction=qlcg_gov_ref(w,f);
    switch (spec.kind) {
    case GOV_STOCK_FOOD:
        target->goal=qlcg_civ_food_reserve(w,f,h);
        return h->food<target->goal;
    case GOV_HARVEST: return harvest_target(w,f,target);
    case GOV_CLAIM: {
        QlcgCivExpansion expansion;
        if (!qlcg_civ_expansion_candidate(w,f,&expansion) || expansion.water.key.kind ||
            qlcg_civ_economy_expand_block(w,f)==CIV_BLOCK_LAND_LIMIT) return false;
        target->x=expansion.x;target->z=expansion.z;
        QlcgCivCost cost=qlcg_civ_expand_cost();
        target->food=cost.food*spec.amount;target->materials=cost.materials*spec.amount;
        return true;
    }
    case GOV_WATCH:
        watch_post(w,f,&target->x,&target->z);
        return patrol_slot(w,f)>=0;
    case GOV_MATCH:
    case GOV_IMPORT: return match_targets(w,f,out);
    case GOV_ALTAR: {
        float x,z;
        if (qlcg_lot_altar(w,f,&x,&z) || !qlcg_lot_altar_site(w,f,&target->x,&target->z)) return false;
        target->materials=30;
        return true;
    }
    case GOV_ROAD:
    case GOV_LINK:
        out->targets=0;return road_targets(w,f,out);
    case GOV_WORKS:
        out->targets=0;return works_targets(w,f,out);
    case GOV_CHILD_FOOD:
    case GOV_REPORT:
        out->targets=0;return child_targets(w,f,out,qlcg_governance_regime_id(w,f)==7);
    case GOV_STOCK_ENERGY: {
        QlcgGovResource rows[GOV_RESOURCES_BASE]={0};
        qlcg_gov_stock(w,f,rows);
        int reserve=rows[GOV_ENERGY].reserve;
        target->goal=qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_ENERGY?reserve:2*reserve;
        target->energy=target->goal-reserve;
        return h->energy<target->goal;
    }
    }
    return false;
}

static bool same_job(const QlcgGovOrder *order,const QlcgGovOrder *other) {
    if (order->kind!=other->kind || order->targets!=other->targets) return false;
    for (unsigned i=0;i<order->targets;i++) {
        const QlcgGovTarget *a=order->target+i,*b=other->target+i;
        if (a->x!=b->x || a->z!=b->z || a->reference!=b->reference || qlcg_gov_compare_ref(a->faction,b->faction))
            return false;
    }
    return true;
}

static bool issue(MacroWorld *w,TerritoryFaction *f,QlcgGovOrder *order) {
    QlcgGovLedger *ledger=qlcg_gov_allocate(w,f);
    if (!ledger) return false;
    if (!ledger->orders) ledger->orders=calloc(GOV_ORDER_SLOTS,sizeof(*ledger->orders));
    if (!ledger->orders) return false;
    int active=0,slot=-1;
    for (int i=0;i<GOV_ORDER_SLOTS;i++) {
        const QlcgGovOrder *prior=ledger->orders+i;
        if (live(prior)) {
            if (prior->kind==order->kind) return false;
            active++;
        } else {
            if (prior->id && same_job(order,prior) && !qlcg_gov_due(order->issued,prior->finished,7)) return false;
            if (slot<0 || prior->id<ledger->orders[slot].id) slot=i;
        }
    }
    const QlcgGovRegime *regime=qlcg_governance_regime(qlcg_governance_regime_id(w,f));
    if (slot<0 || active>=regime->max_orders || w->governance->next_order==UINT32_MAX) return false;
    order->id=++w->governance->next_order;
    for (unsigned i=0;i<order->targets;i++) {
        if (!assignment(order,i)) continue;
        TerritoryFaction *target=qlcg_gov_resolve(w,order->target[i].faction,NULL);
        bool awaiting=false;
        for (const TerritoryFaction *a=target;a && a!=f;a=up(w,a))
            if (qlcg_governance_player(w,a)) {awaiting=true;break;}
        if (target && !awaiting) order->consent|=(uint8_t)(1u<<i);
    }
    ledger->orders[slot]=*order;
    return true;
}

bool qlcg_governance_issue(MacroWorld *w,TerritoryFaction *f,unsigned option) {
    QlcgGovOrder order;
    return qlcg_governance_player(w,f) && qlcg_governance_preview_order(w,f,option,&order) && issue(w,f,&order);
}

int qlcg_gov_order_topic(unsigned kind) {
    switch (kind) {
    case GOV_HARVEST: return GOV_TOPIC_PRODUCTION;
    case GOV_CLAIM: case GOV_WATCH: return GOV_TOPIC_BORDER;
    case GOV_MATCH: case GOV_IMPORT: case GOV_REPORT: return GOV_TOPIC_FOREIGN;
    case GOV_ROAD: case GOV_LINK: case GOV_ALTAR: case GOV_WORKS: return GOV_TOPIC_WORK;
    default: return GOV_TOPIC_STOCK;
    }
}

int qlcg_gov_order_priority(const MacroWorld *w,const TerritoryFaction *issuer,const TerritoryFaction *f,const QlcgGovOrder *order) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h) return INT_MIN;
    uint16_t policy=qlcg_governance_policies(w,f);
    int urgency=3;
    if (order->kind==GOV_STOCK_FOOD || order->kind==GOV_CHILD_FOOD || order->kind==GOV_STOCK_ENERGY) {
        int at=owned_target(w,f,order);
        int target=at>=0?order->target[at].goal:0;
        int stock=order->kind==GOV_STOCK_ENERGY?h->energy:h->food;
        urgency=target>stock?(int)(((int64_t)(target-stock)*9+target-1)/target):0;
        if (h->starvation || !stock) urgency=9;
    } else if (order->kind==GOV_WORKS || (order->kind==GOV_ALTAR && order->progress)) return 22;
    int modifier=issuer==f?(policy&QLCG_FACTION_POLICY_LOCAL?3:0):0;
    if (issuer!=f) {
        modifier=12;
        for (const TerritoryFaction *a=f,*p=up(w,f);p;a=p,p=up(w,p)) {
            int hop=qlcg_governance_trait(w,p,GOV_CENTRALIZATION)+qlcg_governance_trait(w,a,GOV_OBEDIENCE)-9;
            if (qlcg_governance_policies(w,a)&QLCG_FACTION_POLICY_PARENT) hop+=3;
            if (hop<modifier) modifier=hop;
            if (p==issuer) break;
        }
    }
    return 2*urgency+modifier;
}

void qlcg_gov_choose_order(MacroWorld *w,TerritoryFaction *f,int day) {
    QlcgGovOrder orders[2];
    bool available[2];
    int value[2];
    for (unsigned i=0;i<2;i++) {
        available[i]=qlcg_governance_preview_order(w,f,i,orders+i);
        value[i]=available[i]?qlcg_gov_order_priority(w,f,f,orders+i):INT_MIN;
        if (available[i] && !(f->governance.topics&(1u<<qlcg_gov_order_topic(orders[i].kind)))) value[i]+=3;
        orders[i].issued=day;
    }
    unsigned first=value[1]>value[0]?1:0;
    for (unsigned i=0;i<2;i++) {
        unsigned at=(first+i)%2;
        if (available[at] && issue(w,f,orders+at)) break;
    }
}

static bool earlier(Work a,Work b) {
    if (!b.order || a.priority!=b.priority) return !b.order || a.priority>b.priority;
    if ((a.order->progress!=0)!=(b.order->progress!=0)) return a.order->progress!=0;
    if (a.order->issued!=b.order->issued) return a.order->issued<b.order->issued;
    return a.order->id<b.order->id;
}

static bool targets_live(const MacroWorld *w,const TerritoryFaction *issuer,const QlcgGovOrder *order) {
    for (unsigned j=0;j<order->targets;j++) {
        if (order->done&(1u<<j)) continue;
        MacroWorld *home=NULL;
        const TerritoryFaction *target=qlcg_gov_resolve(w,order->target[j].faction,&home);
        if (!assignment(order,j)) {
            if (!target && home) return false;
        } else if (!target || home!=w || !qlcg_gov_descendant(w,target,issuer)) return false;
    }
    return true;
}

static void finish(MacroWorld *w,Work job,bool ok,int day) {
    QlcgGovOrder *o=job.order;
    o->state=ok?GOV_COMPLETE:GOV_CANCELLED;
    o->finished=day;
    if (!ok) return;
    TerritoryFaction *root=(TerritoryFaction *)qlcg_polity_root(w,job.issuer);
    qlcg_governance_init(w,root);
    if (root->governance.orders<UINT8_MAX) root->governance.orders++;
    root->governance.topics|=(uint8_t)(1u<<qlcg_gov_order_topic(o->kind));
}

static Work priority_work(MacroWorld *w,const TerritoryFaction *f,int day,bool validate) {
    Work best={0};
    for (const TerritoryFaction *a=f;a;a=up(w,a)) {
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,a);
        if (!ledger || !ledger->orders) continue;
        for (int i=0;i<GOV_ORDER_SLOTS;i++) {
            QlcgGovOrder *o=ledger->orders+i;
            if (!live(o)) continue;
            if (validate && a==f && !targets_live(w,a,o)) {
                finish(w,(Work){.issuer=(TerritoryFaction *)a,.order=o},false,day);continue;
            }
            if (validate && o->kind==GOV_REPORT && o->progress && o->finished!=day) {
                o->done=0;o->progress=0;
            }
            int target=owned_target(w,f,o);
            if (target<0 || !(o->consent&(1u<<target))) continue;
            Work job={(TerritoryFaction *)a,o,(unsigned)target,qlcg_gov_order_priority(w,a,f,o)};
            if (earlier(job,best)) best=job;
        }
    }
    return best;
}

bool qlcg_gov_has_claim_order(MacroWorld *w,const TerritoryFaction *f,int day) {
    Work job=priority_work(w,f,day,false);
    return job.order && job.order->kind==GOV_CLAIM && job.order->issued<day;
}

int qlcg_governance_patrol_slot(const MacroWorld *w,const TerritoryFaction *f) {
    if (qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_WATCH) return patrol_slot(w,f);
    Work job=priority_work((MacroWorld *)w,f,0,false);
    return job.order && job.order->kind==GOV_WATCH?patrol_slot(w,f):-1;
}

bool qlcg_governance_watch_position(const MacroWorld *w,const TerritoryFaction *f,int slot,float *x,float *z) {
    if (qlcg_governance_patrol_slot(w,f)!=slot) return false;
    Work job=priority_work((MacroWorld *)w,f,0,false);
    int cx=f->cx,cz=f->cz;
    if (job.order && job.order->kind==GOV_WATCH) {
        cx=job.order->target[job.target].x;cz=job.order->target[job.target].z;
    }
    *x=(cx+.5f)*CHUNK_SIZE-f->wx;*z=(cz+.5f)*CHUNK_SIZE-f->wz;
    return true;
}

void qlcg_gov_reserved(const MacroWorld *w,const TerritoryFaction *f,int out[GOV_RESOURCES_BASE]) {
    memset(out,0,GOV_RESOURCES_BASE*sizeof(*out));
    for (const TerritoryFaction *a=f;a;a=up(w,a)) {
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,a);
        if (!ledger || !ledger->orders) continue;
        for (int i=0;i<GOV_ORDER_SLOTS;i++) {
            const QlcgGovOrder *o=ledger->orders+i;
            if (!live(o)) continue;
            QlcgDollRef id=qlcg_gov_ref(w,f);
            for (unsigned j=0;j<o->targets;j++) if (!(o->done&(1u<<j)) && (o->consent&(1u<<j))) {
                const QlcgGovTarget *t=o->target+j;
                if (qlcg_gov_compare_ref(id,t->faction)) continue;
                out[GOV_FOOD]+=t->food;
                out[GOV_MATERIALS]+=t->materials;
                out[GOV_ENERGY]+=t->energy;
            }
        }
    }
}

static bool material_shortfall(MacroWorld *w,const TerritoryFaction *f,const CivHousehold *h,int materials) {
    return h->materials>=materials ||
        qlcg_civ_warehouse_convert_deficit(w,f,0,materials-h->materials,0,false);
}

static int perform(MacroWorld *w,TerritoryFaction *f,Work job,int day) {
    QlcgGovOrder *o=job.order;
    QlcgGovTarget *t=o->target+job.target;
    CivHousehold *h=qlcg_civ_household_mut(w,f);
    if (!h) return 0;
    switch (o->kind) {
    case GOV_STOCK_FOOD:
    case GOV_CHILD_FOOD: {
        t->goal=qlcg_civ_food_reserve(w,f,h);
        if (h->food<t->goal) qlcg_civ_warehouse_convert_deficit(w,f,t->goal-h->food,0,0,false);
        return h->food>=t->goal && !h->starvation;
    }
    case GOV_HARVEST: {
        const CivFarm *farm=h->farms+t->reference;
        if (!farm->active || farm->cx!=t->x || farm->cz!=t->z || qlcg_district_owner(w,t->x,t->z)!=f->id) return -1;
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
        return farm->last_harvest>t->goal && (!camp || !camp->crops[t->reference].pending);
    }
    case GOV_CLAIM: {
        QlcgCivExpansion claim;
        if (!qlcg_civ_expansion_candidate(w,f,&claim) || claim.water.key.kind) return 0;
        QlcgCivCost cost=qlcg_civ_expand_cost();
        int needed=qlcg_civ_food_reserve(w,f,h)+cost.food-h->food;
        if (needed>0 || h->materials<cost.materials)
            qlcg_civ_warehouse_convert_deficit(w,f,needed,cost.materials-h->materials,0,false);
        if (!qlcg_civ_expansion_commit(&claim,f,false)) return 0;
        w->territory_revision++;
        t->food-=cost.food;t->materials-=cost.materials;o->progress++;
        return o->progress==o->amount?2:0;
    }
    case GOV_WATCH:
        if (h->watch_day!=day || qlcg_district_owner(w,t->x,t->z)!=f->id) return 0;
        o->progress++;
        return o->progress==o->amount?2:0;
    case GOV_MATCH:
    case GOV_IMPORT: {
        unsigned next=o->progress+1;
        int quantity,resource;QlcgDollRef result,none={0};
        if (!qlcg_gov_match(w,f,o->kind==GOV_IMPORT,o->target[next].faction,none,&result,&quantity,&resource)) return 0;
        o->target[next].goal=quantity;o->target[next].reference=resource;o->done|=(uint8_t)(1u<<next);
        o->progress++;
        return o->progress==o->amount?2:0;
    }
    case GOV_ALTAR:
    case GOV_WORKS: {
        const QlcgLot *lot=qlcg_lot_local(w,t->x,t->z);
        if (qlcg_district_owner(w,t->x,t->z)!=f->id) return -1;
        if (o->kind==GOV_ALTAR && t->materials) {
            if (lot && lot->count) return -1;
            if (!material_shortfall(w,f,h,t->materials)) return 0;
            if (!qlcg_lot_build_altar(w,f,t->x,t->z,qlcg_hash_str(f->uid)^(uint32_t)o->issued)) return 0;
            lot=qlcg_lot_local(w,t->x,t->z);
            if (!lot || !lot->count) return 0;
            t->materials=0;t->reference=lot->parts[0].model;o->progress=0;
        }
        if (!lot || !lot->count || lot->parts[0].model!=t->reference) return -1;
        int total,left;
        qlcg_lot_work_amount(w,t->x,t->z,lot,&total,&left);
        return total>0 && !left;
    }
    case GOV_ROAD:
    case GOV_LINK: {
        if (!w->roads || (unsigned)t->reference>=(unsigned)w->roads->edges_used) return -1;
        const RoadEdge *edge=w->roads->edges+t->reference;
        if (edge->retired || edge->a!=t->x || edge->b!=t->z || edge->faction!=f->id) return -1;
        if (edge->tier>=t->goal) return 1;
        return material_shortfall(w,f,h,t->materials) && qlcg_road_upgrade(w,t->reference,f,t->goal,(unsigned)t->reference%4);
    }
    case GOV_STOCK_ENERGY:
        if (h->energy<t->goal) qlcg_civ_warehouse_convert_deficit(w,f,0,0,t->goal-h->energy,false);
        return h->energy>=t->goal;
    case GOV_REPORT:
        if (h->last_day!=day) return 0;
        o->finished=day;
        QlcgGovBalance balance[GOV_RESOURCES_BASE];qlcg_governance_balance(w,f,balance);
        t->x=balance[GOV_FOOD].offer-balance[GOV_FOOD].need;
        t->z=balance[GOV_MATERIALS].offer-balance[GOV_MATERIALS].need;
        t->reference=balance[GOV_ENERGY].offer-balance[GOV_ENERGY].need;
        t->goal=day;
        return 1;
    }
    return -1;
}

void qlcg_gov_execute(MacroWorld *w,TerritoryFaction *f,int day,bool match_phase) {
    if (f->governance.order_day==day) return;
    Work job=priority_work(w,f,day,!match_phase);
    if (!job.order || job.order->issued>=day) return;
    QlcgGovOrder *o=job.order;
    bool matching=o->kind==GOV_MATCH || o->kind==GOV_IMPORT;
    if (matching!=match_phase) return;
    unsigned before=o->progress;
    int result=perform(w,f,job,day);
    if (!match_phase || result || before!=o->progress) f->governance.order_day=day;
    if (result<0) {finish(w,job,false,day);return;}
    if (result) {
        o->done|=(uint8_t)(1u<<job.target);
        if (result==1) o->progress++;
        if (o->progress>=o->amount) {finish(w,job,true,day);return;}
    }
    o->state=result?GOV_RUNNING:GOV_WAITING;
}

static uint8_t routed_targets(const MacroWorld *w,const TerritoryFaction *actor,const QlcgGovOrder *order) {
    uint8_t mask=0;
    for (unsigned j=0;j<order->targets;j++) {
        if (!assignment(order,j) || (order->done&(1u<<j))) continue;
        MacroWorld *home=NULL;
        const TerritoryFaction *target=qlcg_gov_resolve(w,order->target[j].faction,&home);
        if (target && home==w && qlcg_gov_descendant(w,target,actor)) mask|=(uint8_t)(1u<<j);
    }
    return mask;
}

size_t qlcg_governance_orders(const MacroWorld *w,const TerritoryFaction *f,bool incoming,QlcgDollRef *issuers,QlcgGovOrder *out,size_t cap) {
    size_t count=0;
    for (const TerritoryFaction *a=incoming?up(w,f):f;a && count<cap;a=incoming?up(w,a):NULL) {
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,a);
        if (!ledger || !ledger->orders) continue;
        for (int i=0;i<GOV_ORDER_SLOTS && count<cap;i++) {
            const QlcgGovOrder *order=ledger->orders+i;
            if (!order->id || (incoming && (!live(order) || !routed_targets(w,f,order)))) continue;
            out[count]=*order;
            if (issuers) issuers[count]=qlcg_gov_ref(w,a);
            count++;
        }
    }
    return count;
}

bool qlcg_governance_order_action(MacroWorld *w,const TerritoryFaction *actor,QlcgDollRef from,uint32_t id,bool accept) {
    if (!qlcg_governance_player(w,actor)) return false;
    MacroWorld *home=NULL;
    TerritoryFaction *issuer=qlcg_gov_resolve(w,from,&home);
    if (!issuer || home!=w || !qlcg_gov_descendant(w,actor,issuer)) return false;
    QlcgGovLedger *ledger=qlcg_gov_ledger(w,issuer);
    if (!ledger || !ledger->orders) return false;
    for (int i=0;i<GOV_ORDER_SLOTS;i++) {
        QlcgGovOrder *order=ledger->orders+i;
        if (order->id!=id || !live(order)) continue;
        uint8_t route=routed_targets(w,actor,order);
        if (issuer!=actor && !route) return false;
        if (issuer==actor || !accept) finish(w,(Work){.issuer=issuer,.order=order},false,qlcg_gov_day(w));
        else order->consent|=route;
        return true;
    }
    return false;
}
