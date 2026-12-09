#ifndef QLCG_WORLD_GOVERNANCE_H
#define QLCG_WORLD_GOVERNANCE_H

#include "systems/civilization/world_polity.h"

enum { GOV_TRAITS=6, GOV_RESOURCES_BASE=3, GOV_MAX_TARGETS=3, GOV_CATALOG_SIZE=12 };
enum { GOV_EXPANSION, GOV_MILITANCY, GOV_CENTRALIZATION, GOV_OBEDIENCE, GOV_OPENNESS, GOV_CONSERVATISM };
enum { GOV_FOOD, GOV_MATERIALS, GOV_ENERGY };
enum { GOV_CIVIC, GOV_ADMIN, GOV_MILITARY, GOV_FOREIGN, GOV_WILD, GOV_SLOT_TYPES };
enum { GOV_INTERACTIVE, GOV_NEAR, GOV_INTEREST, GOV_FAR, GOV_REMOTE };

typedef enum {
    GOV_STOCK_FOOD, GOV_HARVEST, GOV_CLAIM, GOV_WATCH, GOV_MATCH, GOV_ALTAR,
    GOV_ROAD, GOV_CHILD_FOOD, GOV_LINK, GOV_WORKS, GOV_STOCK_ENERGY, GOV_REPORT, GOV_IMPORT,
    GOV_ORDER_TYPES
} QlcgGovOrderKind;
typedef enum { GOV_RUNNING, GOV_WAITING, GOV_COMPLETE, GOV_CANCELLED } QlcgGovOrderState;

typedef struct { uint8_t kind, amount; } QlcgGovOrderSpec;
typedef struct {
    const char *key;
    uint8_t degree, slots[GOV_SLOT_TYPES], max_orders;
    uint16_t policies;
    QlcgGovOrderSpec orders[2];
} QlcgGovRegime;
typedef struct { const char *key; uint8_t category; uint16_t conflict; } QlcgGovPolicy;
typedef struct {
    char id[64];
    int stock, reserve, committed, need, produce, exportable, next_harvest;
    bool item, source;
} QlcgGovResource;
typedef struct { int need, offer; } QlcgGovBalance;
typedef struct {
    QlcgDollRef faction;
    int32_t x,z,reference,goal;
    int materials,food,energy;
} QlcgGovTarget;
typedef struct {
    uint32_t id;
    int32_t issued, finished;
    uint8_t kind,state,progress,amount,targets,done,consent;
    QlcgGovTarget target[GOV_MAX_TARGETS];
} QlcgGovOrder;
typedef struct {
    QlcgDollRef partner;
    QlcgPolityStatus status;
    int goodwill, friction, quantity, resource;
    uint8_t proposal;
    bool incoming,local_override;
} QlcgGovDiplomacyView;

const QlcgGovRegime *qlcg_governance_regime(unsigned id);
const QlcgGovPolicy *qlcg_governance_policy(unsigned index);
const char *qlcg_governance_order_key(QlcgGovOrderKind kind);
unsigned qlcg_governance_regime_id(const MacroWorld *w,const TerritoryFaction *f);
unsigned qlcg_governance_unlocked(const MacroWorld *w,const TerritoryFaction *f);
int qlcg_governance_trait(const MacroWorld *w,const TerritoryFaction *f,unsigned axis);
uint16_t qlcg_governance_policies(const MacroWorld *w,const TerritoryFaction *f);
void qlcg_governance_refresh(MacroWorld *w);
void qlcg_governance_init(MacroWorld *w,TerritoryFaction *f);
bool qlcg_governance_player(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_governance_reform(MacroWorld *w,TerritoryFaction *f,unsigned id);
bool qlcg_governance_set_policy(MacroWorld *w,TerritoryFaction *f,unsigned policy,QlcgFactionPolicyMode mode);
size_t qlcg_governance_resources(const MacroWorld *w,const TerritoryFaction *f,QlcgGovResource *rows,size_t cap);
void qlcg_governance_balance(const MacroWorld *w,const TerritoryFaction *f,QlcgGovBalance out[GOV_RESOURCES_BASE]);
bool qlcg_governance_preview_order(MacroWorld *w,const TerritoryFaction *f,unsigned option,QlcgGovOrder *out);
bool qlcg_governance_issue(MacroWorld *w,TerritoryFaction *f,unsigned option);
bool qlcg_governance_order_action(MacroWorld *w,const TerritoryFaction *actor,QlcgDollRef issuer,uint32_t id,bool accept);
size_t qlcg_governance_orders(const MacroWorld *w,const TerritoryFaction *f,bool incoming,QlcgDollRef *issuers,QlcgGovOrder *out,size_t cap);
size_t qlcg_governance_diplomacy(const MacroWorld *w,const TerritoryFaction *f,QlcgGovDiplomacyView *out,size_t cap);
int qlcg_governance_friction(const MacroWorld *w,const TerritoryFaction *f,QlcgDollRef target,int day);
bool qlcg_gov_can_attack(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_gov_declaration_ready(const MacroWorld *w,const TerritoryFaction *f,
                                const MacroWorld *other,const TerritoryFaction *g,int day);
bool qlcg_governance_diplomatic_action(MacroWorld *w,const TerritoryFaction *f,QlcgDollRef other,QlcgPolityEvent event);
void qlcg_governance_contact(MacroWorld *w,const TerritoryFaction *f,MacroWorld *other,const TerritoryFaction *g,int day,unsigned friction);
void qlcg_governance_touch(MacroWorld *w,const TerritoryFaction *f,bool open);
void qlcg_governance_atlas(const void *context,bool (*contains)(const void *,const MacroWorld *,double,double));
int qlcg_governance_batch(const MacroWorld *w,int cx,int cz,bool here);
bool qlcg_governance_border_child(const MacroWorld *w,const TerritoryFaction *f);
int qlcg_governance_attention(const MacroWorld *w,const TerritoryFaction *f,int cx,int cz,bool here);
void qlcg_governance_day(MacroWorld *w,int day,int cx,int cz,bool here);
void qlcg_governance_diplomacy_day(MacroWorld *w,int day);
void qlcg_governance_border(MacroWorld *w,int faction,int x,int z,int day);
void qlcg_governance_borders(MacroWorld *w,int day);
void qlcg_governance_work_finished(MacroWorld *w,const TerritoryFaction *f);
int qlcg_governance_patrol_slot(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_governance_watch_position(const MacroWorld *w,const TerritoryFaction *f,int slot,float *x,float *z);
void qlcg_governance_forget(MacroWorld *w,const char *uid);
void qlcg_governance_free(MacroWorld *w);
void qlcg_governance_profile_fields(QlCodec *io,TerritoryFaction *f);
bool qlcg_governance_write(FILE *file,const MacroWorld *w);
bool qlcg_governance_read(FILE *file,long limit,MacroWorld *w,const char (*owners)[17]);

#endif
