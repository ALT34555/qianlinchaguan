#include "world_governance_internal.h"
#include "world_civ_internal.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_infinite.h"
#include "core/math_util.h"
#include <stdlib.h>
#include <string.h>

typedef struct { int quantity, coverage, resource; } Match;

static QlcgGovContact *contact(QlcgGovLedger *ledger,QlcgDollRef other,int day,bool insert) {
    if (!ledger) return NULL;
    unsigned at=0;
    while (at<ledger->contacts_count && qlcg_gov_compare_ref(ledger->contacts[at].other,other)<0) at++;
    if (at<ledger->contacts_count && !qlcg_gov_compare_ref(ledger->contacts[at].other,other))
        return ledger->contacts+at;
    if (!insert || ledger->contacts_count>=GOV_CONTACT_LIMIT) return NULL;
    size_t n=ledger->contacts_count;
    QlcgGovContact *entries=realloc(ledger->contacts,(n+1)*sizeof(*entries));
    if (!entries) return NULL;
    ledger->contacts=entries;
    memmove(entries+at+1,entries+at,(n-at)*sizeof(*entries));
    entries[at]=(QlcgGovContact){.other=other,.seen=day,.peaceful_since=day,.decay=day,
        .dispute=INT_MIN,.review=INT_MIN,.changed=INT_MIN,.claim_day=INT_MIN,.harm_day=INT_MIN,.proposal_day=INT_MIN};
    ledger->contacts_count++;
    return entries+at;
}

static QlcgPolityStatus status_between(const MacroWorld *w,const TerritoryFaction *f,const MacroWorld *other,const TerritoryFaction *g) {
    return qlcg_polity_relation(w,f,other,g).status;
}

static void dispute(QlcgGovContact *pair,int day,unsigned friction) {
    if (day>pair->seen) pair->seen=day;
    if (!friction) return;
    int32_t *last=friction==2?&pair->claim_day:&pair->harm_day;
    if (day<=*last) return;
    *last=day;
    pair->friction=(uint8_t)qlcg_clampi(pair->friction+(int)friction,0,9);
    pair->dispute=day;pair->decay=day;pair->peaceful_since=day;
}

static void touch_pair(MacroWorld *w,const TerritoryFaction *f,MacroWorld *other,const TerritoryFaction *g,int day,unsigned friction) {
    QlcgGovLedger *first=qlcg_gov_allocate(w,f),*second=qlcg_gov_allocate(other,g);
    QlcgGovContact *a=contact(first,qlcg_gov_ref(other,g),day,true);
    QlcgGovContact *b=contact(second,qlcg_gov_ref(w,f),day,true);
    if (a) dispute(a,day,friction);
    if (b) dispute(b,day,friction);
}

void qlcg_governance_contact(MacroWorld *w,const TerritoryFaction *f,MacroWorld *other,const TerritoryFaction *g,int day,unsigned friction) {
    if (!w || !other || !f || !g || !w->opt.artificial_enabled || !other->opt.artificial_enabled ||
        !qlcg_faction_has_territory(f) || !qlcg_faction_has_territory(g) || day==INT_MIN) return;
    const TerritoryFaction *a=qlcg_polity_root(w,f),*b=qlcg_polity_root(other,g);
    if (w==other && f==g) return;
    touch_pair(w,f,other,g,day,friction);
    if ((w!=other || a!=b) && (a!=f || b!=g)) touch_pair(w,a,other,b,day,friction);
}

static Match match_quantity(const MacroWorld *w,const TerritoryFaction *f,const MacroWorld *other,const TerritoryFaction *g,
                            const QlcgGovBalance own[GOV_RESOURCES_BASE],bool imports) {
    Match result={0};
    QlcgPolityStatus status=status_between(w,f,other,g);
    if (status==POLITY_AT_WAR) return result;
    QlcgGovBalance partner[GOV_RESOURCES_BASE];
    qlcg_governance_balance(other,g,partner);
    if ((status==POLITY_ALLIED || status==POLITY_FRIENDLY) || (qlcg_governance_policies(other,g)&QLCG_FACTION_POLICY_REPORT)) {
        for (int r=0;r<GOV_RESOURCES_BASE;r++) {
            int q=qlcg_clampi(partner[r].offer,0,own[r].need);
            int score=q?(int)((int64_t)q*100/own[r].need):0;
            if (score>result.coverage || (score==result.coverage && q>result.quantity)) result=(Match){q,score,r};
        }
    }
    if (!imports && ((status==POLITY_ALLIED || status==POLITY_FRIENDLY) || (qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_REPORT))) {
        for (int r=0;r<GOV_RESOURCES_BASE;r++) {
            int q=qlcg_clampi(own[r].offer,0,partner[r].need);
            int score=q?(int)((int64_t)q*100/partner[r].need):0;
            if (score>result.coverage || (score==result.coverage && q>result.quantity)) result=(Match){q,score,r};
        }
    }
    return result;
}

bool qlcg_gov_match(const MacroWorld *w,const TerritoryFaction *f,bool imports,QlcgDollRef target,QlcgDollRef skip,
                    QlcgDollRef *partner,int *quantity,int *resource) {
    const QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
    if (!ledger || !ledger->contacts_count) return false;
    QlcgGovBalance own[GOV_RESOURCES_BASE];qlcg_governance_balance(w,f,own);
    bool prefer_allies=!!(qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_ALLIES);
    int best_coverage=-1,best_ally=0;
    for (unsigned i=0;i<ledger->contacts_count;i++) {
        QlcgDollRef ref=ledger->contacts[i].other;
        if ((target.camp_uid[0] && qlcg_gov_compare_ref(target,ref)) ||
            (skip.camp_uid[0] && !qlcg_gov_compare_ref(skip,ref))) continue;
        MacroWorld *home=NULL;
        const TerritoryFaction *candidate=qlcg_gov_resolve(w,ref,&home);
        if (!candidate || w->last_civ_day!=home->last_civ_day) continue;
        Match match=match_quantity(w,f,home,candidate,own,imports);
        if (!match.quantity) continue;
        int ally=prefer_allies && status_between(w,f,home,candidate)==POLITY_ALLIED;
        if (match.coverage>best_coverage || (match.coverage==best_coverage && ally>best_ally)) {
            best_coverage=match.coverage;best_ally=ally;*partner=ref;*quantity=match.quantity;
            if (resource) *resource=match.resource;
        }
    }
    return best_coverage>=0;
}

bool qlcg_gov_can_attack(const MacroWorld *w,const TerritoryFaction *f) {
    if (qlcg_governance_policies(w,f)&QLCG_FACTION_POLICY_DEFENSIVE) return false;
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    return h && !h->starvation && h->food>=qlcg_civ_food_reserve(w,f,h) && qlcg_gov_patrol_ready(w,f);
}

static void decay(QlcgGovContact *p,int day) {
    int64_t weeks=((int64_t)day-p->decay)/7;
    if (weeks>0) {
        p->friction=(uint8_t)(weeks>=p->friction?0:p->friction-weeks);
        p->decay=(int32_t)(p->decay+weeks*7);
    }
    if (p->proposal && qlcg_gov_due(day,p->proposal_day,30)) p->proposal=0;
}

static int goodwill(const MacroWorld *w,const TerritoryFaction *f,const QlcgGovContact *p,int day,int coverage) {
    int64_t peace=(int64_t)day-p->peaceful_since;
    int days=peace>=30?30:peace>=0?(int)peace:0;
    int co=qlcg_clampi((coverage*9+50)/100,0,9);
    int history=days*9/30;
    return qlcg_governance_trait(w,f,GOV_OPENNESS)+(co>history?co:history)-p->friction;
}

static bool peace_willing(const MacroWorld *w,const TerritoryFaction *f,const QlcgGovContact *p,int day) {
    const CivHousehold *h=qlcg_civ_household_mut(w,f);
    return (qlcg_gov_due(day,p->changed,14) && qlcg_gov_due(day,p->dispute,14)) ||
        (h && (h->starvation || h->food<qlcg_civ_food_reserve(w,f,h)));
}

static void propose(QlcgGovContact *a,QlcgGovContact *b,QlcgPolityEvent action,int day) {
    a->proposal=b->proposal=(uint8_t)(action+1);
    a->incoming=false;b->incoming=true;
    a->proposal_day=b->proposal_day=day;
}

static bool change(MacroWorld *w,TerritoryFaction *f,QlcgGovContact *a,MacroWorld *other,
                   TerritoryFaction *g,QlcgGovContact *b,QlcgPolityEvent action,int day) {
    QlcgDollRef from=qlcg_gov_ref(w,f),to=a->other;
    bool mutual=action==POLITY_END_ALLIANCE && a->low==2 && b->low==2 &&
        !qlcg_governance_player(w,f) && !qlcg_governance_player(other,g);
    if (!(mutual?qlcg_polity_end_alliance_by_agreement(w,from,to,day):
            qlcg_polity_event_at(w,from,to,action,day))) return false;
    a=contact(qlcg_gov_ledger(w,f),to,day,false);
    b=contact(qlcg_gov_ledger(other,g),from,day,false);
    QlcgGovContact *sides[]={a,b};
    for (int i=0;i<2;i++) {
        QlcgGovContact *p=sides[i];
        if (!p) continue;
        p->changed=day;p->proposal=0;p->low=0;
        if (action==POLITY_DECLARE_WAR) p->peaceful_since=day;
    }
    return true;
}

static bool willing_to_agree(const MacroWorld *w,const TerritoryFaction *f,const QlcgGovContact *p,
                             QlcgPolityEvent event,int favor,int day) {
    if (event==POLITY_PEACE) return peace_willing(w,f,p,day);
    return favor>=(event==POLITY_FORM_ALLIANCE?9:6);
}

static void decide(MacroWorld *w,TerritoryFaction *f,QlcgGovContact *a,
                   MacroWorld *other,TerritoryFaction *g,QlcgGovContact *b,int day) {
    decay(a,day);decay(b,day);
    QlcgPolityRelation tie=qlcg_polity_relation(w,f,other,g);
    QlcgPolityStatus status=tie.status;
    bool human=qlcg_governance_player(w,f),other_human=qlcg_governance_player(other,g);
    bool local_pair=(qlcg_polity_root(w,f)==f && qlcg_polity_root(other,g)==g) || tie.local;
    QlcgGovBalance own[GOV_RESOURCES_BASE],theirs[GOV_RESOURCES_BASE];
    qlcg_governance_balance(w,f,own);qlcg_governance_balance(other,g,theirs);
    Match ma=match_quantity(w,f,other,g,own,false),mb=match_quantity(other,g,w,f,theirs,false);
    int favor=goodwill(w,f,a,day,ma.coverage),other_favor=goodwill(other,g,b,day,mb.coverage);
    if (status!=POLITY_AT_WAR && (!qlcg_gov_due(day,a->changed,14) ||
        (tie.changed!=INT32_MIN && !qlcg_gov_due(day,tie.changed,14)))) return;

    if (!local_pair && !a->proposal && !b->proposal) return;
    if (status==POLITY_ALLIED) {
        a->low=favor<2?(uint8_t)qlcg_clampi(a->low+1,0,2):0;
        b->low=other_favor<2?(uint8_t)qlcg_clampi(b->low+1,0,2):0;
        if (!human && a->low==2) change(w,f,a,other,g,b,POLITY_END_ALLIANCE,day);
        else if (!other_human && b->low==2) change(other,g,b,w,f,a,POLITY_END_ALLIANCE,day);
        return;
    }
    if (local_pair && status!=POLITY_AT_WAR) {
        int willing=qlcg_governance_trait(w,f,GOV_MILITANCY);
        int other_willing=qlcg_governance_trait(other,g,GOV_MILITANCY);
        if (!human && willing && a->friction>=10-willing && qlcg_gov_can_attack(w,f)) {
            change(w,f,a,other,g,b,POLITY_DECLARE_WAR,day);return;
        }
        if (!other_human && other_willing && b->friction>=10-other_willing && qlcg_gov_can_attack(other,g)) {
            change(other,g,b,w,f,a,POLITY_DECLARE_WAR,day);return;
        }
    }
    unsigned proposal=a->proposal?a->proposal:b->proposal;
    QlcgPolityEvent action=status==POLITY_AT_WAR?POLITY_PEACE:
        (proposal==POLITY_FORM_ALLIANCE+1 || (favor>=9 && other_favor>=9))?POLITY_FORM_ALLIANCE:
        POLITY_FORM_FRIENDSHIP;
    if (status==POLITY_FRIENDLY && action==POLITY_FORM_FRIENDSHIP) return;
    bool yes=willing_to_agree(w,f,a,action,favor,day);
    bool other_yes=willing_to_agree(other,g,b,action,other_favor,day);
    if (!human && yes && a->incoming && a->proposal==action+1) {change(other,g,b,w,f,a,action,day);return;}
    if (!other_human && other_yes && b->incoming && b->proposal==action+1) {change(w,f,a,other,g,b,action,day);return;}
    if (yes && other_yes && !human && !other_human) change(w,f,a,other,g,b,action,day);
    else if (yes && !human && other_human && (other_yes || status==POLITY_AT_WAR)) propose(a,b,action,day);
    else if (other_yes && !other_human && human && (yes || status==POLITY_AT_WAR)) propose(b,a,action,day);
}

static void review_window(QlcgGovLedger *ledger,int day) {
    if (qlcg_gov_due(day,ledger->review_day,7)) {ledger->review_day=day;ledger->reviewed=0;}
}

void qlcg_gov_relations_day(MacroWorld *w,TerritoryFaction *f,int day) {
    QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
    if (!ledger || !ledger->contacts_count) return;
    review_window(ledger,day);
    while (ledger->reviewed<GOV_REVIEW_LIMIT) {
        QlcgGovContact *first=NULL,*second=NULL;
        MacroWorld *home=NULL;
        TerritoryFaction *partner=NULL;
        QlcgGovLedger *peer=NULL;
        QlcgDollRef identity=qlcg_gov_ref(w,f);
        for (unsigned i=0;i<ledger->contacts_count;i++) {
            QlcgGovContact *p=ledger->contacts+i;
            if (!qlcg_gov_due(day,p->review,7) || (first && p->review>=first->review)) continue;
            MacroWorld *other=NULL;
            TerritoryFaction *g=qlcg_gov_resolve(w,p->other,&other);
            if (!g || other->last_civ_day!=day) continue;
            if (!p->proposal && (f->depth || g->depth) &&
                !qlcg_polity_relation(w,f,other,g).local) continue;
            QlcgGovLedger *l=qlcg_gov_ledger(other,g);
            QlcgGovContact *mirror=contact(l,identity,day,false);
            if (!mirror || !qlcg_gov_due(day,mirror->review,7)) continue;
            review_window(l,day);
            if (l->reviewed>=GOV_REVIEW_LIMIT) continue;
            first=p;second=mirror;home=other;partner=g;peer=l;
        }
        if (!first) break;
        first->review=second->review=day;
        ledger->reviewed++;peer->reviewed++;
        if (qlcg_gov_compare_ref(identity,first->other)<0) decide(w,f,first,home,partner,second,day);
        else decide(home,partner,second,w,f,first,day);
    }
}

void qlcg_governance_diplomacy_day(MacroWorld *w,int day) {
    if (!w->governance) return;
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!f->active || !qlcg_gov_ledger(w,f)) continue;
        if (f->governance.settled_day==day) qlcg_gov_execute(w,f,day,true);
        qlcg_gov_relations_day(w,f,day);
    }
}

static const TerritoryFaction *diplomatic_parent(const MacroWorld *w,const TerritoryFaction *f) {
    return f->depth && (unsigned)f->polity_parent<(unsigned)w->faction_count?w->factions+f->polity_parent:NULL;
}

size_t qlcg_governance_diplomacy(const MacroWorld *w,const TerritoryFaction *f,QlcgGovDiplomacyView *out,size_t cap) {
    if (!cap || !out) return 0;
    size_t n=0;
    QlcgGovBalance own[GOV_RESOURCES_BASE];qlcg_governance_balance(w,f,own);
    int day=qlcg_gov_day(w);
    for (const TerritoryFaction *member=f;member && n<cap;member=diplomatic_parent(w,member)) {
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,member);
        for (unsigned i=0;ledger && i<ledger->contacts_count && n<cap;i++) {
            QlcgGovContact p=ledger->contacts[i];
            if (member!=f) {
                size_t seen=0;
                while (seen<n && qlcg_gov_compare_ref(out[seen].partner,p.other)) seen++;
                if (seen<n) continue;
                p.proposal=0;p.incoming=false;
            }
            MacroWorld *home=NULL;
            const TerritoryFaction *target=qlcg_gov_resolve(w,p.other,&home);
            if (!target || target==f) continue;
            Match trade=match_quantity(w,f,home,target,own,false);
            decay(&p,day);
            QlcgPolityRelation relation=qlcg_polity_relation(w,f,home,target);
            out[n++]=(QlcgGovDiplomacyView){p.other,relation.status,
                goodwill(w,f,&p,day,trade.coverage),p.friction,trade.quantity,trade.resource,
                p.proposal,p.incoming,relation.local && (f->depth || target->depth)};
        }
    }
    return n;
}

int qlcg_governance_friction(const MacroWorld *w,const TerritoryFaction *f,QlcgDollRef target,int day) {
    QlcgGovContact *record=contact(qlcg_gov_ledger(w,f),target,day,false);
    if (!record) return 0;
    QlcgGovContact current=*record;
    decay(&current,day);
    return current.friction;
}

bool qlcg_gov_declaration_ready(const MacroWorld *w,const TerritoryFaction *f,
                                const MacroWorld *other,const TerritoryFaction *g,int day) {
    QlcgPolityRelation relation=qlcg_polity_relation(w,f,other,g);
    const QlcgGovContact *prior=contact(qlcg_gov_ledger(w,f),qlcg_gov_ref(other,g),day,false);
    return relation.status!=POLITY_ALLIED && qlcg_gov_can_attack(w,f) &&
        (!prior || qlcg_gov_due(day,prior->changed,14)) &&
        (relation.changed==INT32_MIN || qlcg_gov_due(day,relation.changed,14));
}

bool qlcg_governance_diplomatic_action(MacroWorld *w,const TerritoryFaction *actor,QlcgDollRef requested,QlcgPolityEvent event) {
    if (!qlcg_governance_player(w,actor) || (unsigned)event>POLITY_CLEAR_OVERRIDE) return false;
    int day=qlcg_gov_day(w);
    MacroWorld *home=NULL;
    TerritoryFaction *other=qlcg_gov_resolve(w,requested,&home);
    if (!other || other==actor || home->last_civ_day!=w->last_civ_day) return false;
    QlcgPolityRelation tie=qlcg_polity_relation(w,actor,home,other);
    QlcgGovContact *a=contact(qlcg_gov_ledger(w,actor),requested,day,false);
    if (!a) {
        bool known=tie.status!=POLITY_NEUTRAL;
        for (const TerritoryFaction *upper=diplomatic_parent(w,actor);upper && !known;upper=diplomatic_parent(w,upper))
            known=contact(qlcg_gov_ledger(w,upper),requested,day,false)!=NULL;
        if (!known) return false;
        qlcg_governance_contact(w,actor,home,other,day,0);
        a=contact(qlcg_gov_ledger(w,actor),requested,day,false);
    }
    QlcgGovContact *b=contact(qlcg_gov_ledger(home,other),qlcg_gov_ref(w,actor),day,false);
    if (!a || !b) return false;
    QlcgPolityStatus status=tie.status;
    if (event==POLITY_CLEAR_OVERRIDE)
        return tie.local && (actor->depth || other->depth) && change(w,(TerritoryFaction *)actor,a,home,other,b,event,day);
    if (event!=POLITY_PEACE && !qlcg_gov_due(day,a->changed,14)) return false;
    TerritoryFaction *f=(TerritoryFaction *)actor;
    if (event==POLITY_DECLARE_WAR) return status!=POLITY_AT_WAR &&
        qlcg_gov_declaration_ready(w,f,home,other,day) && change(w,f,a,home,other,b,event,day);
    if (event==POLITY_END_ALLIANCE || event==POLITY_END_FRIENDSHIP)
        return status==(event==POLITY_END_ALLIANCE?POLITY_ALLIED:POLITY_FRIENDLY) && change(w,f,a,home,other,b,event,day);
    if ((event==POLITY_PEACE && status!=POLITY_AT_WAR) ||
        (event==POLITY_FORM_ALLIANCE && (status==POLITY_AT_WAR || status==POLITY_ALLIED)) ||
        (event==POLITY_FORM_FRIENDSHIP && status!=POLITY_NEUTRAL)) return false;
    if (a->incoming && a->proposal==event+1) return change(home,other,b,w,f,a,event,day);
    propose(a,b,event,day);
    return true;
}

bool qlcg_gov_related(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgGovLedger *ledger=qlcg_gov_ledger(w,f);
    if (!ledger) return false;
    for (unsigned i=0;i<ledger->contacts_count;i++) {
        const QlcgGovContact *p=ledger->contacts+i;
        if (p->proposal || qlcg_polity_status(w,qlcg_gov_ref(w,f),p->other)!=POLITY_NEUTRAL) return true;
    }
    return false;
}

static void clear_contacts(MacroWorld *w,QlcgDollRef removed) {
    if (!w->governance) return;
    for (int i=0;i<w->faction_count;i++) {
        QlcgGovLedger *ledger=w->governance->factions[i];
        if (!ledger) continue;
        for (unsigned j=0;j<ledger->contacts_count;j++) {
            if (qlcg_gov_compare_ref(ledger->contacts[j].other,removed)) continue;
            ledger->contacts_count--;
            memmove(ledger->contacts+j,ledger->contacts+j+1,(ledger->contacts_count-j)*sizeof(*ledger->contacts));
            break;
        }
    }
}

void qlcg_gov_relations_forget(MacroWorld *w,const char *uid) {
    QlcgDollRef ref={.plane_x=w->opt.plane_x,.plane_z=w->opt.plane_z};
    memcpy(ref.camp_uid,uid,strlen(uid)+1);
    if (!w->planes) clear_contacts(w,ref);
    else for (size_t i=0;i<w->planes->count;i++) clear_contacts(w->planes->items[i],ref);
}


static void territorial_contact(MacroWorld *w,int faction,int other,int day) {
    TerritoryFaction *f=w->factions+faction,*g=w->factions+other;
    qlcg_governance_contact(w,f,w,g,day,0);
    QlcgGovLedger *a=qlcg_gov_ledger(w,f),*b=qlcg_gov_ledger(w,g);
    if (a) a->border=true;
    if (b) b->border=true;
}

void qlcg_governance_border(MacroWorld *w,int faction,int x,int z,int day) {
    if (day==INT_MIN || (unsigned)faction>=(unsigned)w->faction_count || !w->factions[faction].active) return;
    for (int dir=0;dir<4;dir++) {
        const QlcgChunkClaim *neighbor=qlcg_claims_at(w,x+qlcg_claim_directions[dir][0],z+qlcg_claim_directions[dir][1]);
        if (neighbor && neighbor->faction!=faction && neighbor->faction<w->faction_count)
            territorial_contact(w,faction,neighbor->faction,day);
    }
}

void qlcg_governance_borders(MacroWorld *w,int day) {
    if (w->faction_count<2) return;
    if (!w->governance) w->governance=calloc(1,sizeof(*w->governance));
    if (!w->governance) return;
    if (!w->governance->borders_known) {
        size_t n;
        const QlcgChunkClaim *holds=qlcg_claims_list(w,&n);
        for (size_t i=0;i<n;i++) qlcg_governance_border(w,holds[i].faction,holds[i].cx,holds[i].cz,day);
    }
    if ((!w->governance->borders_known || w->governance->jurisdiction!=w->jurisdiction_revision) && w->neighbors) {
        const int16_t *owners=w->jurisdiction?w->jurisdiction:w->chunk_claims?NULL:w->claim_faction;
        for (int i=0;owners && i<w->cell_count;i++) {
            int owner=owners[i];
            if (owner<0 || owner>=w->faction_count || (w->water && (w->water[i]==1 || w->water[i]==2))) continue;
            for (int dir=0;dir<4;dir++) {
                int next=w->neighbors[i*8+dir];
                if (next<=i || next>=w->cell_count || (w->water && (w->water[next]==1 || w->water[next]==2))) continue;
                int other=owners[next];
                if (other>=0 && other<w->faction_count && other!=owner)
                    territorial_contact(w,owner,other,day);
            }
        }
    }
    w->governance->borders_known=true;
    w->governance->jurisdiction=w->jurisdiction_revision;
}

