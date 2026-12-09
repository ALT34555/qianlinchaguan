#include "world_governance_internal.h"
#include <stdlib.h>
#include <string.h>

static uint8_t octet(QlCodec *io,uint8_t value) {return (uint8_t)qlcg_io_uint(io,value,1);}

void qlcg_governance_profile_fields(QlCodec *io,TerritoryFaction *f) {
    QlcgGovernanceProfile *p=&f->governance;
    p->regime=octet(io,p->regime);
    p->unlocked=octet(io,p->unlocked);
    p->candidate=octet(io,p->candidate);
    p->active_policies=(uint16_t)qlcg_io_uint(io,p->active_policies,2);
    for (int i=0;i<GOV_TRAITS;i++) {
        p->traits[i]=octet(io,p->traits[i]);
        if (p->traits[i]>9) io->ok=false;
    }
    p->streak=(uint16_t)qlcg_io_uint(io,p->streak,2);
    p->orders=octet(io,p->orders);
    p->topics=octet(io,p->topics);
    p->works=octet(io,p->works);
    p->founded_by_caravan=qlcg_io_bool(io,p->founded_by_caravan);
    p->last_policy=qlcg_io_i32(io,p->last_policy);
    p->last_planning=qlcg_io_i32(io,p->last_planning);
    p->last_review=qlcg_io_i32(io,p->last_review);
    p->settled_day=qlcg_io_i32(io,p->settled_day);
    p->order_day=qlcg_io_i32(io,p->order_day);
    const QlcgGovRegime *regime=qlcg_governance_regime(p->regime);
    if (p->regime>GOV_CATALOG_SIZE || p->unlocked>4 || (regime && regime->degree>p->unlocked) ||
        p->candidate>GOV_CATALOG_SIZE || p->streak>60 || (p->topics&~31u) ||
        (p->active_policies&~QLCG_FACTION_POLICY_ALL)) io->ok=false;
}

static void ref_fields(QlCodec *io,QlcgDollRef *ref) {
    qlcg_io_string(io,ref->camp_uid,sizeof(ref->camp_uid));
    ref->plane_x=qlcg_io_i32(io,ref->plane_x);
    ref->plane_z=qlcg_io_i32(io,ref->plane_z);
    ref->id=(uint32_t)qlcg_io_uint(io,ref->id,2);
    if (!ref->camp_uid[0] || ref->id>MAX_FACTIONS) io->ok=false;
}

static void order_fields(QlCodec *io,QlcgGovOrder *order,uint32_t serial) {
    order->id=(uint32_t)qlcg_io_uint(io,order->id,4);
    order->issued=qlcg_io_i32(io,order->issued);
    order->finished=qlcg_io_i32(io,order->finished);
    order->kind=octet(io,order->kind);
    order->state=octet(io,order->state);
    order->progress=octet(io,order->progress);
    order->amount=octet(io,order->amount);
    order->targets=octet(io,order->targets);
    order->done=octet(io,order->done);
    order->consent=octet(io,order->consent);
    if (!order->id || order->id>serial || order->state>GOV_CANCELLED || order->kind>=GOV_ORDER_TYPES ||
        !order->amount || order->amount>4 || order->progress>order->amount ||
        !order->targets || order->targets>GOV_MAX_TARGETS ||
        (order->state<GOV_COMPLETE && order->progress>=order->amount) ||
        ((unsigned)(order->done|order->consent)>=(1u<<order->targets)) ||
        ((order->kind==GOV_MATCH || order->kind==GOV_IMPORT) && order->targets!=1+order->amount)) {
        io->ok=false;return;
    }
    for (unsigned i=0;i<order->targets;i++) {
        QlcgGovTarget *t=order->target+i;
        ref_fields(io,&t->faction);
        t->x=qlcg_io_i32(io,t->x);t->z=qlcg_io_i32(io,t->z);
        t->reference=qlcg_io_i32(io,t->reference);t->goal=qlcg_io_i32(io,t->goal);
        t->food=qlcg_io_i32(io,t->food);t->materials=qlcg_io_i32(io,t->materials);t->energy=qlcg_io_i32(io,t->energy);
        if ((unsigned)t->food>1000000u || (unsigned)t->materials>1000000u || (unsigned)t->energy>14000000u ||
            (order->kind==GOV_HARVEST && (unsigned)t->reference>=100u)) io->ok=false;
    }
}

static void contact_fields(QlCodec *io,QlcgGovContact *p) {
    ref_fields(io,&p->other);
    p->seen=qlcg_io_i32(io,p->seen);
    p->peaceful_since=qlcg_io_i32(io,p->peaceful_since);
    p->dispute=qlcg_io_i32(io,p->dispute);
    p->decay=qlcg_io_i32(io,p->decay);
    p->review=qlcg_io_i32(io,p->review);
    p->changed=qlcg_io_i32(io,p->changed);
    p->claim_day=qlcg_io_i32(io,p->claim_day);
    p->harm_day=qlcg_io_i32(io,p->harm_day);
    p->proposal_day=qlcg_io_i32(io,p->proposal_day);
    p->friction=octet(io,p->friction);
    p->low=octet(io,p->low);
    p->proposal=octet(io,p->proposal);
    p->incoming=qlcg_io_bool(io,p->incoming);
    if (p->friction>9 || p->low>2 || p->proposal>POLITY_FORM_FRIENDSHIP+1) io->ok=false;
}

bool qlcg_governance_write(FILE *file,const MacroWorld *w) {
    long start=qlcg_section_begin(file,"GOVR");
    if (start<0) return false;
    const struct QlcgGovernance *g=w->governance;
    uint32_t serial=g?g->next_order:0;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_io_uint(&io,serial,4);
    unsigned n=0;
    for (int i=0;g && i<w->faction_count;i++) n+=qlcg_gov_ledger(w,w->factions+i)!=NULL;
    qlcg_io_uint(&io,n,2);
    for (int i=0;g && i<w->faction_count && io.ok;i++) {
        const QlcgGovLedger *ledger=qlcg_gov_ledger(w,w->factions+i);
        if (!ledger) continue;
        qlcg_io_uint(&io,(unsigned)i,2);
        qlcg_io_i32(&io,ledger->review_day);
        qlcg_io_uint(&io,ledger->reviewed,1);
        qlcg_io_bool(&io,ledger->border);
        unsigned orders=0;
        for (int j=0;ledger->orders && j<GOV_ORDER_SLOTS;j++) orders+=ledger->orders[j].id!=0;
        qlcg_io_uint(&io,orders,1);
        qlcg_io_uint(&io,ledger->contacts_count,1);
        for (int j=0;ledger->orders && j<GOV_ORDER_SLOTS;j++) if (ledger->orders[j].id) {
            QlcgGovOrder order=ledger->orders[j];order_fields(&io,&order,serial);
        }
        for (unsigned j=0;j<ledger->contacts_count;j++) {
            QlcgGovContact p=ledger->contacts[j];contact_fields(&io,&p);
        }
    }
    return io.ok && qlcg_section_finish(file,start);
}

bool qlcg_governance_read(FILE *file,long limit,MacroWorld *w,const char (*owners)[17]) {
    long end;
    if (!qlcg_section_open(file,"GOVR",limit,&end)) return false;
    long pos=ftell(file);
    if (pos<0) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-pos));
    uint32_t serial=(uint32_t)qlcg_io_uint(&io,0,4);
    unsigned count=(unsigned)qlcg_io_uint(&io,0,2);
    if (count>MAX_FACTIONS) return false;
    int prior=-1;
    for (unsigned i=0;i<count && io.ok;i++) {
        unsigned id=(unsigned)qlcg_io_uint(&io,0,2);
        int32_t review=qlcg_io_i32(&io,0);
        uint8_t used=octet(&io,0);
        bool border=qlcg_io_bool(&io,false);
        uint8_t orders=octet(&io,0),contacts=octet(&io,0);
        if (id>=MAX_FACTIONS || (int)id<=prior || !owners[id][0] ||
            (w && id>=(unsigned)w->faction_count) || used>GOV_REVIEW_LIMIT ||
            orders>GOV_ORDER_SLOTS || contacts>GOV_CONTACT_LIMIT) return false;
        prior=(int)id;
        QlcgGovLedger *ledger=w?qlcg_gov_allocate(w,w->factions+id):NULL;
        if (w && !ledger) return false;
        if (ledger) {
            w->governance->next_order=serial;
            ledger->review_day=review;ledger->reviewed=used;ledger->border=border;
            if (orders) ledger->orders=calloc(GOV_ORDER_SLOTS,sizeof(*ledger->orders));
            if (contacts) ledger->contacts=calloc(contacts,sizeof(*ledger->contacts));
            if ((orders && !ledger->orders) || (contacts && !ledger->contacts)) return false;
        }
        for (unsigned j=0;j<orders && io.ok;j++) {
            QlcgGovOrder order={0};order_fields(&io,&order,serial);
            if (ledger) ledger->orders[j]=order;
        }
        QlcgDollRef previous={0};
        for (unsigned j=0;j<contacts && io.ok;j++) {
            QlcgGovContact p={0};contact_fields(&io,&p);
            if (j && qlcg_gov_compare_ref(previous,p.other)>=0) return false;
            previous=p.other;
            if (ledger) ledger->contacts[ledger->contacts_count++]=p;
        }
    }
    if (w && !w->governance && serial) {
        w->governance=calloc(1,sizeof(*w->governance));
        if (!w->governance) return false;
        w->governance->next_order=serial;
    }
    return io.ok && ftell(file)==end;
}
