#include "world_governance_internal.h"
#include "world_civ_internal.h"
#include "world_culture.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_lot.h"
#include "core/math_util.h"
#include <stdlib.h>
#include <string.h>

#define P(name) QLCG_FACTION_POLICY_##name
#define COMMON (P(EXCLUSION)|P(PRAYER))
static const QlcgGovRegime regimes[GOV_CATALOG_SIZE]={
    {"gov.regime.clan",1,{0,0,0,0,2},1,COMMON|P(FOOD)|P(FARM)|P(LOCAL),{{GOV_HARVEST,1},{GOV_STOCK_FOOD,1}}},
    {"gov.regime.tribe",1,{0,1,0,0,1},1,COMMON|P(PARENT)|P(WATCH)|P(FOOD),{{GOV_CLAIM,1},{GOV_WATCH,2}}},
    {"gov.regime.camps",1,{0,0,0,1,1},1,COMMON|P(REPORT)|P(ALLIES)|P(LOCAL),{{GOV_MATCH,1},{GOV_STOCK_FOOD,1}}},
    {"gov.regime.priest",2,{1,1,0,0,1},2,COMMON|P(FARM)|P(FOOD)|P(CONSTRUCTION),{{GOV_ALTAR,1},{GOV_HARVEST,1}}},
    {"gov.regime.chiefdom",2,{0,1,1,0,1},2,COMMON|P(PARENT)|P(WATCH)|P(MATERIALS)|P(CONSTRUCTION),{{GOV_CLAIM,2},{GOV_WATCH,3}}},
    {"gov.regime.city",2,{1,0,0,1,1},2,COMMON|P(MATERIALS)|P(REPORT)|P(LOCAL)|P(ALLIES),{{GOV_ROAD,1},{GOV_IMPORT,1}}},
    {"gov.regime.county",3,{1,2,0,0,1},2,COMMON|P(PARENT)|P(CONSTRUCTION)|P(MATERIALS)|P(FARM)|P(FOOD),{{GOV_CHILD_FOOD,2},{GOV_ROAD,2}}},
    {"gov.regime.lords",3,{0,1,2,0,1},2,COMMON|P(LOCAL)|P(WATCH)|P(DEFENSIVE)|P(FOOD)|P(MATERIALS),{{GOV_WATCH,4},{GOV_CHILD_FOOD,2}}},
    {"gov.regime.merchants",3,{1,0,0,2,1},2,COMMON|P(REPORT)|P(ALLIES)|P(MATERIALS)|P(ENERGY)|P(LOCAL),{{GOV_MATCH,2},{GOV_LINK,1}}},
    {"gov.regime.monarchy",4,{1,2,1,0,1},3,COMMON|P(PARENT)|P(CONSTRUCTION)|P(MATERIALS)|P(ENERGY)|P(WATCH),{{GOV_WORKS,2},{GOV_CHILD_FOOD,3}}},
    {"gov.regime.assembly",4,{2,1,0,1,1},3,COMMON|P(FOOD)|P(ENERGY)|P(LOCAL)|P(REPORT)|P(DEFENSIVE)|P(FARM),{{GOV_STOCK_ENERGY,1},{GOV_WORKS,2}}},
    {"gov.regime.federation",4,{1,1,0,2,1},3,COMMON|P(LOCAL)|P(ALLIES)|P(REPORT)|P(FOOD)|P(MATERIALS)|P(CONSTRUCTION),{{GOV_REPORT,3},{GOV_MATCH,2}}}
};
static const QlcgGovPolicy policies[]={
    {"gov.policy.exclusion",GOV_FOREIGN,P(REPORT)},
    {"gov.policy.prayer",GOV_ADMIN,0},
    {"gov.policy.food",GOV_CIVIC,0},
    {"gov.policy.farm",GOV_CIVIC,0},
    {"gov.policy.materials",GOV_CIVIC,0},
    {"gov.policy.energy",GOV_CIVIC,0},
    {"gov.policy.local",GOV_ADMIN,P(PARENT)},
    {"gov.policy.parent",GOV_ADMIN,P(LOCAL)},
    {"gov.policy.construction",GOV_ADMIN,0},
    {"gov.policy.watch",GOV_MILITARY,0},
    {"gov.policy.defensive",GOV_MILITARY,0},
    {"gov.policy.report",GOV_FOREIGN,P(EXCLUSION)},
    {"gov.policy.allies",GOV_FOREIGN,0}
};
static const char *const order_keys[GOV_ORDER_TYPES]={
    "gov.order.food","gov.order.harvest","gov.order.claim","gov.order.watch","gov.order.match",
    "gov.order.altar","gov.order.road","gov.order.child_food","gov.order.link","gov.order.works",
    "gov.order.energy","gov.order.report","gov.order.import"
};
#undef COMMON

const QlcgGovRegime *qlcg_governance_regime(unsigned id) {
    return id && id<=GOV_CATALOG_SIZE?regimes+id-1:NULL;
}
const QlcgGovPolicy *qlcg_governance_policy(unsigned index) {
    return index<sizeof(policies)/sizeof(*policies)?policies+index:NULL;
}
const char *qlcg_governance_order_key(QlcgGovOrderKind kind) {
    return (unsigned)kind<GOV_ORDER_TYPES?order_keys[kind]:"";
}

static const TerritoryFaction *parent(const MacroWorld *w,const TerritoryFaction *f) {
    int id=f->polity_parent;
    if (!f->parent_uid[0] || (unsigned)id>=(unsigned)w->faction_count) return NULL;
    const TerritoryFaction *p=w->factions+id;
    return p->active && !strcmp(p->uid,f->parent_uid)?p:NULL;
}

bool qlcg_gov_descendant(const MacroWorld *w,const TerritoryFaction *f,const TerritoryFaction *issuer) {
    for (int depth=0;f && depth<QLCG_POLITY_DEPTH_MAX;depth++,f=parent(w,f))
        if (f==issuer) return true;
    return false;
}

static uint32_t seed_for(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_hash_u32(w->opt.seed ^ qlcg_hash_str(f->uid) ^
        qlcg_hash_u32((uint32_t)w->opt.plane_x) ^ qlcg_hash_u32((uint32_t)w->opt.plane_z+0x8146u));
}

static unsigned degree_for(const TerritoryFaction *f) {
    return f->governance.unlocked?f->governance.unlocked:(unsigned)qlcg_clampi(f->era,1,4);
}

unsigned qlcg_governance_unlocked(const MacroWorld *w,const TerritoryFaction *f) {
    return degree_for(qlcg_polity_root(w,f));
}

unsigned qlcg_governance_regime_id(const MacroWorld *w,const TerritoryFaction *f) {
    const TerritoryFaction *root=qlcg_polity_root(w,f);
    if (root->governance.regime) return root->governance.regime;
    return (degree_for(root)-1)*3+1+seed_for(w,root)%3;
}

int qlcg_governance_trait(const MacroWorld *w,const TerritoryFaction *f,unsigned axis) {
    if (axis>=GOV_TRAITS) return 0;
    if (f->governance.regime) return f->governance.traits[axis];
    uint32_t draw=qlcg_hash_u32(seed_for(w,f)+0x9e3779b9u*(axis+1));
    if (axis!=GOV_EXPANSION) return (int)(draw%10);
    const QlcgCulture *culture=qlcg_culture_for_faction(w,f);
    int rate=culture?culture->expansion_willingness:50;
    return qlcg_clampi((rate*9+50)/100+(int)(draw%5)-2,0,9);
}

int qlcg_gov_day(const MacroWorld *w) {
    if (w->last_civ_day!=INT_MIN) return w->last_civ_day;
    return w->life_clock_ready?qlcg_doll_game_day(w->life_minute):0;
}

bool qlcg_gov_due(int day,int last,int interval) {
    return (int64_t)day-last>=interval;
}

void qlcg_governance_init(MacroWorld *w,TerritoryFaction *f) {
    if (!qlcg_faction_has_territory(f) || f->governance.regime) return;
    QlcgGovernanceProfile profile={
        .last_policy=INT_MIN,.last_planning=INT_MIN,.last_review=INT_MIN,.settled_day=INT_MIN,.order_day=INT_MIN,
        .founded_by_caravan=f->governance.founded_by_caravan,
        .regime=(uint8_t)qlcg_governance_regime_id(w,f),.unlocked=(uint8_t)qlcg_governance_unlocked(w,f)
    };
    for (unsigned axis=0;axis<GOV_TRAITS;axis++) profile.traits[axis]=(uint8_t)qlcg_governance_trait(w,f,axis);
    f->governance=profile;
}

static bool put_policy(uint16_t *set,uint8_t slots[GOV_SLOT_TYPES],unsigned index) {
    const QlcgGovPolicy *policy=policies+index;
    if (*set&policy->conflict) return false;
    unsigned slot=slots[policy->category]?policy->category:GOV_WILD;
    if (!slots[slot]) return false;
    slots[slot]--;
    *set|=(uint16_t)(1u<<index);
    return true;
}

uint16_t qlcg_governance_policies(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f)) return 0;
    const QlcgGovRegime *regime=qlcg_governance_regime(qlcg_governance_regime_id(w,f));
    uint16_t effective=0,available=regime->policies,previous=f->governance.active_policies;
    uint8_t slots[GOV_SLOT_TYPES];memcpy(slots,regime->slots,sizeof(slots));
    for (int depth=0;f && available && depth<QLCG_POLITY_DEPTH_MAX;depth++,f=parent(w,f)) {
        uint16_t candidates=f->policies_enabled&f->policies_declared&available;
        available&=(uint16_t)~f->policies_declared;
        for (int pass=0;pass<2;pass++) {
            uint16_t mask=candidates&(pass?(uint16_t)~previous:previous);
            for (unsigned i=0;mask;i++,mask>>=1) if (mask&1u) put_policy(&effective,slots,i);
        }
    }
    return effective;
}

static void refresh(MacroWorld *w,TerritoryFaction *f) {
    qlcg_governance_init(w,f);
    const TerritoryFaction *root=qlcg_polity_root(w,f);
    if (root!=f) {
        f->governance.regime=(uint8_t)qlcg_governance_regime_id(w,root);
        f->governance.unlocked=(uint8_t)degree_for(root);
    }
    f->governance.active_policies=qlcg_governance_policies(w,f);
}

void qlcg_governance_refresh(MacroWorld *w) {
    for (int i=0;i<w->faction_count;i++) if (qlcg_faction_has_territory(w->factions+i)) refresh(w,w->factions+i);
    w->doll_importance_revision++;
}

bool qlcg_governance_player(const MacroWorld *w,const TerritoryFaction *f) {
    return w && qlcg_faction_has_territory(f) && f->leader_id && f->leader_id==w->active_host.id &&
        w->active_host.plane_x==w->opt.plane_x && w->active_host.plane_z==w->opt.plane_z &&
        !strcmp(w->active_host.camp_uid,f->uid);
}

static bool reform(MacroWorld *w,TerritoryFaction *f,unsigned id) {
    const QlcgGovRegime *next=qlcg_governance_regime(id);
    if (!next || parent(w,f) || next->degree>degree_for(f)) return false;
    qlcg_governance_init(w,f);
    if (id==f->governance.regime) return true;
    f->governance.regime=(uint8_t)id;
    f->governance.candidate=0;
    qlcg_governance_refresh(w);
    return true;
}

bool qlcg_governance_reform(MacroWorld *w,TerritoryFaction *f,unsigned id) {
    return qlcg_governance_player(w,f) && reform(w,f,id);
}

static bool can_change_policy(const MacroWorld *w,const TerritoryFaction *f,int day) {
    return !f->governance.regime || qlcg_gov_due(day,f->governance.last_policy,
        3+3*qlcg_governance_trait(w,f,GOV_CONSERVATISM));
}

bool qlcg_governance_set_policy(MacroWorld *w,TerritoryFaction *f,unsigned index,QlcgFactionPolicyMode mode) {
    const QlcgGovPolicy *policy=qlcg_governance_policy(index);
    if (!policy || !qlcg_governance_player(w,f) || !can_change_policy(w,f,qlcg_gov_day(w))) return false;
    unsigned bit=1u<<index;
    const QlcgGovRegime *regime=qlcg_governance_regime(qlcg_governance_regime_id(w,f));
    if (!(regime->policies&bit)) return false;
    uint16_t declared=f->policies_declared,enabled=f->policies_enabled;
    if (!qlcg_faction_policy_set(w,f,(QlcgFactionPolicy)bit,mode)) return false;
    if (declared!=f->policies_declared || enabled!=f->policies_enabled) f->governance.last_policy=qlcg_gov_day(w);
    return true;
}

QlcgGovLedger *qlcg_gov_ledger(const MacroWorld *w,const TerritoryFaction *f) {
    if (!w || !qlcg_faction_has_territory(f) || (unsigned)f->id>=(unsigned)w->faction_count || !w->governance) return NULL;
    QlcgGovLedger *ledger=w->governance->factions[f->id];
    return ledger && !strcmp(ledger->uid,f->uid)?ledger:NULL;
}

static void free_ledger(QlcgGovLedger *ledger) {
    if (!ledger) return;
    free(ledger->orders);
    free(ledger->contacts);
    free(ledger);
}

QlcgGovLedger *qlcg_gov_allocate(MacroWorld *w,const TerritoryFaction *f) {
    QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
    if (ledger) return ledger;
    if (!qlcg_faction_has_territory(f) || (unsigned)f->id>=(unsigned)w->faction_count) return NULL;
    if (!w->governance) w->governance=calloc(1,sizeof(*w->governance));
    if (!w->governance) return NULL;
    ledger=calloc(1,sizeof(*ledger));
    if (!ledger) return NULL;
    memcpy(ledger->uid,f->uid,sizeof(ledger->uid));
    ledger->last_interest_day=INT_MIN;
    ledger->review_day=INT_MIN;
    ledger->layer=GOV_REMOTE;
    free_ledger(w->governance->factions[f->id]);
    w->governance->factions[f->id]=ledger;
    return ledger;
}

QlcgDollRef qlcg_gov_ref(const MacroWorld *w,const TerritoryFaction *f) {
    QlcgDollRef ref=qlcg_polity_faction_ref(w,f);
    if (ref.camp_uid[0]) ref.id=(uint32_t)f->id+1;
    return ref;
}

int qlcg_gov_compare_ref(QlcgDollRef a,QlcgDollRef b) {
    if (a.plane_x!=b.plane_x) return a.plane_x<b.plane_x?-1:1;
    if (a.plane_z!=b.plane_z) return a.plane_z<b.plane_z?-1:1;
    return strcmp(a.camp_uid,b.camp_uid);
}

TerritoryFaction *qlcg_gov_resolve(const MacroWorld *w,QlcgDollRef ref,MacroWorld **home) {
    MacroWorld *plane=w?qlcg_infinite_find(w,ref.plane_x,ref.plane_z):NULL;
    if (home) *home=plane;
    if (!plane || !ref.camp_uid[0]) return NULL;
    if (ref.id && ref.id<=(unsigned)plane->faction_count) {
        TerritoryFaction *candidate=plane->factions+ref.id-1;
        if (qlcg_faction_has_territory(candidate) && !strcmp(ref.camp_uid,candidate->uid)) return candidate;
    }
    const TerritoryFaction *f=qlcg_polity_find_faction(plane,ref.camp_uid);
    return qlcg_faction_has_territory(f)?(TerritoryFaction *)f:NULL;
}

void qlcg_governance_free(MacroWorld *w) {
    if (!w->governance) return;
    for (int i=0;i<MAX_FACTIONS;i++) free_ledger(w->governance->factions[i]);
    free(w->governance);w->governance=NULL;
}

void qlcg_governance_forget(MacroWorld *w,const char *uid) {
    qlcg_gov_relations_forget(w,uid);
    if (!w->governance) return;
    for (int i=0;i<w->faction_count;i++) {
        QlcgGovLedger *ledger=w->governance->factions[i];
        if (!ledger || strcmp(ledger->uid,uid)) continue;
        free_ledger(ledger);w->governance->factions[i]=NULL;
        break;
    }
    if (!strcmp(w->governance->opened,uid)) w->governance->opened[0]=0;
}

int qlcg_gov_reserve_food(const MacroWorld *w,const TerritoryFaction *f,int base,int daily) {
    return base+((qlcg_governance_policies(w,f)&P(FOOD))?7*daily:0);
}

void qlcg_governance_touch(MacroWorld *w,const TerritoryFaction *f,bool open) {
    if (!w) return;
    if (!open) {if (w->governance) w->governance->opened[0]=0;return;}
    QlcgGovLedger *ledger=qlcg_gov_allocate(w,f);
    if (!ledger) return;
    memcpy(w->governance->opened,f->uid,sizeof(ledger->uid));
    ledger->last_interest_day=qlcg_gov_day(w);
}

static const void *atlas_context;
static bool (*atlas_contains)(const void *,const MacroWorld *,double,double);

void qlcg_governance_atlas(const void *context,bool (*contains)(const void *,const MacroWorld *,double,double)) {
    atlas_context=context;atlas_contains=contains;
}

bool qlcg_governance_border_child(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
    return parent(w,f) && ledger && ledger->border;
}

int qlcg_governance_attention(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz,bool here) {
    if (qlcg_governance_player(w,f) || (w->governance && !strcmp(w->governance->opened,f->uid)))
        return GOV_INTERACTIVE;
    int attention=qlcg_civ_faction_attention(w,f,cx,cz,here);
    if (attention==CIV_ATTN_ACTIVE) return GOV_NEAR;
    if (attention==CIV_ATTN_CONCERNED || qlcg_gov_related(w,f) ||
        (atlas_contains && atlas_contains(atlas_context,w,f->wx,f->wz))) return GOV_INTEREST;
    if (w->active_host.camp_uid[0] && w->active_host.plane_x==w->opt.plane_x && w->active_host.plane_z==w->opt.plane_z) {
        const TerritoryFaction *host=qlcg_polity_find_faction(w,w->active_host.camp_uid);
        if (host && qlcg_gov_descendant(w,f,host)) return GOV_INTEREST;
    }
    return here?GOV_FAR:GOV_REMOTE;
}

int qlcg_governance_batch(const MacroWorld *w,int cx,int cz,bool here) {
    if (!w->opt.artificial_enabled) return 32;
    int batch=here?7:28;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!qlcg_faction_has_territory(f)) continue;
        if ((here || w->active_host.camp_uid[0] || atlas_contains || qlcg_gov_ledger(w,f)) &&
            qlcg_governance_attention(w,f,cx,cz,here)<=GOV_INTEREST) return 32;
    }
    return batch;
}

void qlcg_governance_work_finished(MacroWorld *w,const TerritoryFaction *f) {
    TerritoryFaction *root=(TerritoryFaction *)qlcg_polity_root(w,f);
    qlcg_governance_init(w,root);
    if (root->governance.works<UINT8_MAX) root->governance.works++;
}

static int policy_priority(const MacroWorld *w,const TerritoryFaction *f,unsigned index,const QlcgGovBalance *stock) {
    switch (1u<<index) {
    case P(EXCLUSION): return qlcg_governance_trait(w,f,GOV_OPENNESS)<=2?5:0;
    case P(PRAYER): return f->occupations[DOLL_JOB_PRIEST]?4:0;
    case P(FOOD): return stock[GOV_FOOD].need?9:4;
    case P(FARM): return stock[GOV_FOOD].need?8:3;
    case P(MATERIALS): return stock[GOV_MATERIALS].need?6:3;
    case P(ENERGY): return stock[GOV_ENERGY].need?7:2;
    case P(LOCAL): return parent(w,f)?9-qlcg_governance_trait(w,f,GOV_OBEDIENCE):2;
    case P(PARENT): return parent(w,f)?qlcg_governance_trait(w,f,GOV_OBEDIENCE):f->direct_children?4:0;
    case P(CONSTRUCTION): return f->occupations[DOLL_JOB_CARPENTER]||f->occupations[DOLL_JOB_MASON]?6:0;
    case P(WATCH): return f->occupations[DOLL_ROLE_PATROL]?4:0;
    case P(DEFENSIVE): return 6-qlcg_governance_trait(w,f,GOV_MILITANCY);
    case P(REPORT): return qlcg_governance_trait(w,f,GOV_OPENNESS);
    case P(ALLIES): return qlcg_governance_trait(w,f,GOV_OPENNESS)>=5?5:1;
    }
    return 0;
}

static uint16_t choose_policies(const QlcgGovRegime *regime,const int *value,int *score) {
    uint16_t set=0,remaining=regime->policies;
    uint8_t slots[GOV_SLOT_TYPES];memcpy(slots,regime->slots,sizeof(slots));
    *score=0;
    while (remaining) {
        int best=-1;
        for (unsigned i=0;i<sizeof(policies)/sizeof(*policies);i++)
            if ((remaining&(1u<<i)) && value[i]>0 && (best<0 || value[i]>value[best])) best=(int)i;
        if (best<0) break;
        remaining&=(uint16_t)~(1u<<best);
        if (put_policy(&set,slots,(unsigned)best)) *score+=value[best];
    }
    return set;
}

static int institutional_score(MacroWorld *w,const TerritoryFaction *f,const QlcgGovRegime *regime,const int *value) {
    int score=0;
    choose_policies(regime,value,&score);
    for (unsigned i=0;i<2;i++) {
        unsigned kind=regime->orders[i].kind;
        if ((kind==GOV_CHILD_FOOD || kind==GOV_REPORT) && (regime==qlcg_governance_regime(7)?f->direct_children:(f->subtree_size?f->subtree_size-1:0))<regime->orders[i].amount) continue;
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
        if ((kind==GOV_MATCH || kind==GOV_IMPORT) && (!ledger || !ledger->contacts_count)) continue;
        if (kind==GOV_WATCH && !f->occupations[DOLL_ROLE_PATROL]) continue;
        int topic=qlcg_gov_order_topic(kind);
        score+=2;
        if (!(f->governance.topics&(1u<<topic)) && degree_for(f)<4) score+=4;
    }
    return score;
}

static void review_policies(MacroWorld *w,TerritoryFaction *f,int day,bool policy_due,bool regime_due) {
    QlcgGovBalance stock[GOV_RESOURCES_BASE];
    qlcg_governance_balance(w,f,stock);
    int value[sizeof(policies)/sizeof(*policies)];
    for (unsigned i=0;i<sizeof(value)/sizeof(*value);i++) value[i]=policy_priority(w,f,i,stock);
    unsigned current=qlcg_governance_regime_id(w,f);
    const QlcgGovRegime *regime=qlcg_governance_regime(current);
    if (regime_due) {
        f->governance.last_review=day;
        int score=institutional_score(w,f,regime,value),best=score;
        unsigned choice=0;
        for (unsigned i=1;i<=3u*degree_for(f);i++) {
            int candidate=institutional_score(w,f,qlcg_governance_regime(i),value);
            if (candidate>=score+3 && candidate>best) {best=candidate;choice=i;}
        }
        if (choice && choice==f->governance.candidate) {
            reform(w,f,choice);
            regime=qlcg_governance_regime(choice);
        } else f->governance.candidate=(uint8_t)choice;
    }
    if (!policy_due || !can_change_policy(w,f,day)) return;
    int score;
    uint16_t picked=choose_policies(regime,value,&score);
    uint16_t declared=picked;
    if (parent(w,f)) declared|=(uint16_t)(qlcg_governance_policies(w,parent(w,f))&~picked);
    uint16_t before=f->policies_enabled;
    if (before==picked && f->policies_declared==declared) return;
    f->policies_enabled=picked;f->policies_declared=declared;f->governance.last_policy=day;
    if (f->subtree_size>1) qlcg_governance_refresh(w);
    else {refresh(w,f);w->doll_importance_revision++;}
}

static int topics(unsigned mask) {
    int n=0;
    for (;mask;mask&=mask-1) n++;
    return n;
}

static void unlock(MacroWorld *w,TerritoryFaction *root,int children,int secure,bool adequate) {
    QlcgGovernanceProfile *p=&root->governance;
    if (p->unlocked>=4) return;
    if (adequate && secure*3>=children*2) {if (p->streak<60) p->streak++;}
    else p->streak=0;
    const uint8_t minima[3]={7,30,60};
    unsigned tier=p->unlocked;
    if (p->streak<minima[tier-1] || p->orders<2*tier || p->works<tier-1 ||
        (tier>1 && topics(p->topics)<(int)tier)) return;
    if (tier==1) {
        QlcgGovResource production[GOV_RESOURCES_BASE]={0};
        if (!qlcg_gov_production(w,root,production,false) ||
            !(production[GOV_FOOD].source || production[GOV_MATERIALS].source || production[GOV_ENERGY].source)) return;
    }
    p->unlocked++;
    p->streak=0;p->orders=0;p->topics=0;p->works=0;
    if (root->subtree_size>1) qlcg_governance_refresh(w);
}

void qlcg_governance_day(MacroWorld *w,int day,int cx,int cz,bool here) {
    uint16_t children[MAX_FACTIONS]={0},secure[MAX_FACTIONS]={0};
    bool adequate[MAX_FACTIONS]={false},settled[MAX_FACTIONS]={false};
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!qlcg_faction_has_territory(f) || !qlcg_civ_economy_has_household(w,f)) continue;
        qlcg_governance_init(w,f);
        if (f->governance.settled_day>=day) continue;
        if ((int64_t)day-f->governance.settled_day>1) f->governance.streak=0;
        f->governance.settled_day=day;
        settled[i]=true;
        QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
        if (ledger) {
            int level=qlcg_governance_attention(w,f,cx,cz,here);
            if (level<=GOV_INTEREST) ledger->last_interest_day=day;
            if (level<=ledger->layer || qlcg_gov_due(day,ledger->last_interest_day,2)) ledger->layer=(uint8_t)level;
        }
        qlcg_gov_execute(w,f,day,false);
    }
    for (int i=0;i<w->faction_count;i++) if (settled[i]) {
        TerritoryFaction *f=w->factions+i;
        const TerritoryFaction *root=qlcg_polity_root(w,f);
        CivHousehold *house=qlcg_civ_household_mut(w,f);
        bool fed=house->food>=qlcg_civ_food_reserve(w,f,house) && !house->starvation;
        if (root==f) adequate[i]=fed;
        else if (house->population>0) {children[root->id]++;secure[root->id]+=fed;}
    }
    for (int i=0;i<w->faction_count;i++) if (settled[i]) {
        TerritoryFaction *f=w->factions+i;
        if (!parent(w,f)) unlock(w,f,children[i],secure[i],adequate[i]);
        if (qlcg_governance_player(w,f) || w->opt.natural_evolution<=0) continue;
        uint32_t phase=seed_for(w,f);
        bool policy_due=f->governance.last_planning==INT_MIN?((day%7+7)%7==(int)(phase%7)):
            qlcg_gov_due(day,f->governance.last_planning,7);
        bool regime_due=!parent(w,f) && (f->governance.last_review==INT_MIN?((day%30+30)%30==(int)(phase%30)):
            qlcg_gov_due(day,f->governance.last_review,30));
        if (policy_due || regime_due) review_policies(w,f,day,policy_due,regime_due);
        if (policy_due) {
            f->governance.last_planning=day;
            qlcg_gov_choose_order(w,f,day);
        }
    }
}

#undef P
