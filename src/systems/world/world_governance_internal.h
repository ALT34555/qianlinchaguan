#ifndef QLCG_WORLD_GOVERNANCE_INTERNAL_H
#define QLCG_WORLD_GOVERNANCE_INTERNAL_H

#include "world_governance.h"
#include <limits.h>

enum { GOV_ORDER_SLOTS=7, GOV_CONTACT_LIMIT=128, GOV_REVIEW_LIMIT=8 };
enum { GOV_TOPIC_STOCK, GOV_TOPIC_PRODUCTION, GOV_TOPIC_WORK, GOV_TOPIC_BORDER, GOV_TOPIC_FOREIGN };

typedef struct {
    QlcgDollRef other;
    int32_t seen, peaceful_since, dispute, decay, review, changed, claim_day, harm_day, proposal_day;
    uint8_t friction, low, proposal, quiet_days;
    bool incoming;
} QlcgGovContact;
typedef struct {
    char uid[17];
    QlcgGovOrder *orders;
    QlcgGovContact *contacts;
    uint8_t contacts_count,reviewed;
    int review_day;
    int last_interest_day;
    uint8_t layer;
    bool border;
} QlcgGovLedger;
struct QlcgGovernance {
    QlcgGovLedger *factions[MAX_FACTIONS];
    uint32_t next_order;
    char opened[17];
    uint32_t jurisdiction;
    bool borders_known;
};

QlcgGovLedger *qlcg_gov_ledger(const MacroWorld *w,const TerritoryFaction *f);
QlcgGovLedger *qlcg_gov_allocate(MacroWorld *w,const TerritoryFaction *f);
QlcgDollRef qlcg_gov_ref(const MacroWorld *w,const TerritoryFaction *f);
TerritoryFaction *qlcg_gov_resolve(const MacroWorld *w,QlcgDollRef ref,MacroWorld **home);
int qlcg_gov_compare_ref(QlcgDollRef a,QlcgDollRef b);
int qlcg_gov_day(const MacroWorld *w);
bool qlcg_gov_due(int day,int last,int interval);
bool qlcg_gov_descendant(const MacroWorld *w,const TerritoryFaction *f,const TerritoryFaction *issuer);
void qlcg_gov_execute(MacroWorld *w,TerritoryFaction *f,int day,bool match_phase);
void qlcg_gov_choose_order(MacroWorld *w,TerritoryFaction *f,int day);
int qlcg_gov_order_topic(unsigned kind);
int qlcg_gov_order_priority(const MacroWorld *w,const TerritoryFaction *issuer,const TerritoryFaction *f,const QlcgGovOrder *order);
void qlcg_gov_reserved(const MacroWorld *w,const TerritoryFaction *f,int out[GOV_RESOURCES_BASE]);
bool qlcg_gov_match(const MacroWorld *w,const TerritoryFaction *f,bool imports,QlcgDollRef target,QlcgDollRef skip,QlcgDollRef *partner,int *quantity,int *resource);
void qlcg_gov_relations_day(MacroWorld *w,TerritoryFaction *f,int day);
void qlcg_gov_relations_forget(MacroWorld *w,const char *uid);
bool qlcg_gov_has_claim_order(MacroWorld *w,const TerritoryFaction *f,int day);
bool qlcg_gov_patrol_ready(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_gov_related(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_gov_production(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows,bool forecast);
size_t qlcg_gov_export_items(const MacroWorld *w,const TerritoryFaction *f,
                             const QlcgGovResource *base,QlcgGovResource *rows,size_t cap);
void qlcg_gov_stock(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows);
int qlcg_gov_reserve_food(const MacroWorld *w,const TerritoryFaction *f,int base,int daily);

#endif
