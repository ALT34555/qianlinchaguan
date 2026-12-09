#include "doll_reputation.h"
#include "systems/civilization/world_governance.h"
#include "doll_family.h"
#include "systems/civilization/world_polity.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t actor, target;
    int32_t target_x, target_z;
    int64_t attack_minute;
    uint8_t deeds;
    bool attack;
} DeedPair;

struct QlcgDollReputationLedger {
    DeedPair *pairs;
    size_t count, capacity;
    uint64_t serial;
    int32_t day;
};

static uint8_t level(uint32_t xp) {
    static const uint16_t thresholds[]={0,1,3,8,18,35,60,100,160,DOLL_REPUTATION_MAX_XP};
    uint8_t result=0;
    while (result<9 && xp>=thresholds[result+1]) result++;
    return result;
}

QlcgDollLevels qlcg_doll_levels(const QlcgDollLifeResident *r) {
    if (!r || !qlcg_doll_named(r)) return (QlcgDollLevels){0};
    uint8_t fame=level(r->reputation.fame_xp),infamy=level(r->reputation.infamy_xp);
    return (QlcgDollLevels){fame>infamy?fame:infamy,fame,infamy};
}

bool qlcg_doll_reputation_visible(QlcgDollRef observer,QlcgDollRef target,const QlcgDollLifeResident *r,bool leisure) {
    if (!r || !qlcg_doll_named(r)) return false;
    if (leisure || qlcg_doll_ref_equal(&observer,&target)) return true;
    if (!observer.id) return false;
    unsigned influence=qlcg_doll_levels(r).influence;
    return influence>=DOLL_REPUTATION_PUBLIC || (influence>=4 && observer.camp_uid[0] &&
        observer.plane_x==target.plane_x && observer.plane_z==target.plane_z &&
        !strcmp(observer.camp_uid,target.camp_uid));
}

bool qlcg_doll_reputation_active(const QlcgDollLifeResident *r,int32_t day) {
    const QlcgDollReputation *rep=&r->reputation;
    return (rep->attempted && day<=rep->attempt_day) || (rep->engaged && (int64_t)day<=1+(int64_t)rep->deed_day);
}

bool qlcg_doll_reputation_at_war(const MacroWorld *root,const MacroWorld *a_home,int a_faction,
                                const MacroWorld *b_home,int b_faction) {
    if (a_faction<0 || b_faction<0) return false;
    const TerritoryFaction *a=a_home->factions+a_faction,*b=b_home->factions+b_faction;
    if (a==b) return false;
    (void)root;
    return qlcg_polity_relation(a_home,a,b_home,b).status==POLITY_AT_WAR;
}

static struct QlcgDollReputationLedger *ledger(MacroWorld *w) {
    if (!w->doll_reputation) {
        w->doll_reputation=calloc(1,sizeof(*w->doll_reputation));
        if (w->doll_reputation) w->doll_reputation->day=INT32_MIN;
    }
    return w->doll_reputation;
}

static bool assign_serial(MacroWorld *w,QlcgDollLifeResident *r) {
    if (r->reputation.serial) return true;
    struct QlcgDollReputationLedger *state=ledger(w);
    if (!state || state->serial==UINT64_MAX) return false;
    r->reputation.serial=++state->serial;
    return true;
}

static int pair_order(const DeedPair *a,const DeedPair *b) {
    if (a->actor!=b->actor) return a->actor<b->actor?-1:1;
    if (a->target_x!=b->target_x) return a->target_x<b->target_x?-1:1;
    if (a->target_z!=b->target_z) return a->target_z<b->target_z?-1:1;
    return (a->target>b->target)-(a->target<b->target);
}

static size_t pair_index(const struct QlcgDollReputationLedger *state,const DeedPair *key) {
    size_t lo=0,hi=state->count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        if (pair_order(state->pairs+mid,key)<0) lo=mid+1;
        else hi=mid;
    }
    return lo;
}

static DeedPair pair_key(const QlcgDollLifeResident *r,const MacroWorld *target_home,const QlcgDollLifeResident *target) {
    return (DeedPair){.actor=r->reputation.serial,.target=target->reputation.serial,
        .target_x=target_home->opt.plane_x,.target_z=target_home->opt.plane_z};
}

static bool active_attack(const DeedPair *pair,int64_t minute) {
    return pair->attack && minute>=pair->attack_minute &&
        (uint64_t)minute-(uint64_t)pair->attack_minute<DOLL_COMBAT_QUIET;
}

static bool was_attacked(const MacroWorld *home,const QlcgDollLifeResident *r,
                         const MacroWorld *other_home,const QlcgDollLifeResident *other,int64_t minute) {
    const struct QlcgDollReputationLedger *state=other_home->doll_reputation;
    if (!state || !other->reputation.serial || !r->reputation.serial) return false;
    DeedPair key=pair_key(other,home,r);
    size_t index=pair_index(state,&key);
    return index<state->count && !pair_order(state->pairs+index,&key) && active_attack(state->pairs+index,minute);
}

static void advance_deeds(struct QlcgDollReputationLedger *state,int32_t day) {
    if (state->day==day) return;
    size_t keep=0;
    for (size_t i=0;i<state->count;i++) {
        DeedPair pair=state->pairs[i];
        if (active_attack(&pair,(int64_t)day*1440)) {
            pair.deeds=0;
            state->pairs[keep++]=pair;
        }
    }
    state->count=keep;
    state->day=day;
}

static DeedPair *get_pair(MacroWorld *home,QlcgDollLifeResident *r,MacroWorld *target_home,
                          QlcgDollLifeResident *target,int32_t day) {
    struct QlcgDollReputationLedger *state=ledger(home);
    if (!state || day<state->day || !assign_serial(home,r) || !assign_serial(target_home,target)) return NULL;
    advance_deeds(state,day);
    DeedPair key=pair_key(r,target_home,target);
    size_t index=pair_index(state,&key);
    if (index<state->count && !pair_order(state->pairs+index,&key)) return state->pairs+index;
    if (state->count==state->capacity) {
        size_t capacity=state->capacity?state->capacity*2:16;
        if (capacity>QLCG_FILE_LIMIT/sizeof(key)) return NULL;
        DeedPair *pairs=realloc(state->pairs,capacity*sizeof(key));
        if (!pairs) return NULL;
        state->pairs=pairs;
        state->capacity=capacity;
    }
    memmove(state->pairs+index+1,state->pairs+index,(state->count-index)*sizeof(key));
    state->pairs[index]=key;
    state->count++;
    return state->pairs+index;
}

static bool increase(MacroWorld *home,int faction,QlcgDollLifeResident *r,QlcgDollDeed deed) {
    static const uint8_t award[DOLL_DEED_COUNT]={1,1,3,3};
    if (!qlcg_doll_named(r)) return false;
    uint32_t *xp=deed==DOLL_STEAL_FOOD || deed==DOLL_PROVOKE?&r->reputation.infamy_xp:&r->reputation.fame_xp;
    uint32_t next=*xp+award[deed];
    if (next>DOLL_REPUTATION_MAX_XP) next=DOLL_REPUTATION_MAX_XP;
    bool becomes_public=qlcg_doll_levels(r).influence<DOLL_REPUTATION_PUBLIC && level(next)>=DOLL_REPUTATION_PUBLIC;
    if (becomes_public && !qlcg_doll_family_register(home,faction,r).id) return false;
    if (becomes_public) home->doll_importance_revision++;
    *xp=next;
    return true;
}

static void mark_contact(QlcgDollLifeResident *r,QlcgDollLifeResident *target,int32_t day) {
    if (!r->reputation.engaged || day>r->reputation.deed_day) r->reputation.deed_day=day;
    if (!target->reputation.engaged || day>target->reputation.deed_day) target->reputation.deed_day=day;
    r->reputation.engaged=target->reputation.engaged=true;
}

bool qlcg_doll_reputation_award(MacroWorld *home,int faction,QlcgDollLifeResident *r,
    MacroWorld *target_home,QlcgDollLifeResident *target,QlcgDollDeed deed,int64_t minute) {
    if (!r || !target || r==target || r->durability<=0 || !qlcg_doll_named(r) || (unsigned)deed>=DOLL_PROVOKE) return false;
    int32_t day=qlcg_doll_game_day(minute);
    DeedPair *pair=get_pair(home,r,target_home,target,day);
    uint8_t bit=(uint8_t)(1u<<deed);
    if (!pair || (pair->deeds&bit)) return false;
    bool credited=increase(home,faction,r,deed);
    pair->deeds|=bit;
    mark_contact(r,target,day);
    return credited;
}

void qlcg_doll_reputation_attack(MacroWorld *home,int faction,QlcgDollLifeResident *r,
        MacroWorld *target_home,int target_faction,QlcgDollLifeResident *target,int64_t minute) {
    if (!r || !target || r==target || r->durability<=0) return;
    if (home && target_home && (unsigned)faction<(unsigned)home->faction_count &&
        (unsigned)target_faction<(unsigned)target_home->faction_count)
        qlcg_governance_contact(home,home->factions+faction,target_home,target_home->factions+target_faction,
            qlcg_doll_game_day(minute),3);
    if (qlcg_doll_reputation_at_war(home,home,faction,target_home,target_faction) ||
        was_attacked(home,r,target_home,target,minute)) return;
    QlcgDollRef opponent=qlcg_doll_ref(target_home,target_faction,target->id);
    if (qlcg_doll_ref_equal(&r->battle_opponent,&opponent)) return;
    int32_t day=qlcg_doll_game_day(minute);
    DeedPair *pair=get_pair(home,r,target_home,target,day);
    if (!pair) return;
    uint8_t bit=1u<<DOLL_PROVOKE;
    if (!active_attack(pair,minute) && !(pair->deeds&bit)) {
        increase(home,faction,r,DOLL_PROVOKE);
        pair->deeds|=bit;
    }
    pair->attack=true;
    pair->attack_minute=minute;
    mark_contact(r,target,day);
}

void qlcg_doll_reputation_free(MacroWorld *w) {
    if (!w->doll_reputation) return;
    free(w->doll_reputation->pairs);
    free(w->doll_reputation);
    w->doll_reputation=NULL;
}

static bool has_profile(const QlcgDollLifeResident *r) {
    const QlcgDollReputation *rep=&r->reputation;
    return rep->serial || rep->fame_xp || rep->infamy_xp || rep->attempted;
}

static void profile_fields(QlCodec *io,QlcgDollReputation *rep) {
    rep->serial=qlcg_io_uint(io,rep->serial,8);
    rep->fame_xp=(uint32_t)qlcg_io_uint(io,rep->fame_xp,4);
    rep->infamy_xp=(uint32_t)qlcg_io_uint(io,rep->infamy_xp,4);
    unsigned flags=(unsigned)qlcg_io_uint(io,rep->attempted+2u*rep->engaged,1);
    rep->attempted=(flags&1)!=0;
    rep->engaged=(flags&2)!=0;
    if (rep->attempted) rep->attempt_day=qlcg_io_i32(io,rep->attempt_day);
    if (rep->engaged) rep->deed_day=qlcg_io_i32(io,rep->deed_day);
    if (flags>3 || rep->fame_xp>DOLL_REPUTATION_MAX_XP || rep->infamy_xp>DOLL_REPUTATION_MAX_XP ||
        (!rep->serial && (rep->engaged || rep->fame_xp || rep->infamy_xp || !rep->attempted))) io->ok=false;
}

static void write_profile(QlCodec *io,const QlcgDollLifeResident *r) {
    qlcg_io_uint(io,r->id,4);
    QlcgDollReputation rep=r->reputation;
    profile_fields(io,&rep);
}

static void pair_fields(QlCodec *io,DeedPair *pair) {
    pair->actor=qlcg_io_uint(io,pair->actor,8);
    pair->target=qlcg_io_uint(io,pair->target,8);
    pair->target_x=qlcg_io_i32(io,pair->target_x);
    pair->target_z=qlcg_io_i32(io,pair->target_z);
    pair->deeds=(uint8_t)qlcg_io_uint(io,pair->deeds,1);
    pair->attack=qlcg_io_bool(io,pair->attack);
    if (pair->attack) pair->attack_minute=(int64_t)qlcg_io_uint(io,(uint64_t)pair->attack_minute,8);
}

static void write_profiles(QlCodec *io,const MacroWorld *w,const uint32_t *retained) {
    uint32_t independents=0,camp_count=0;
    for (const QlcgDollLifeResident *r=w->independent;r;r=r->next_independent)
        independents+=has_profile(r);
    for (int i=0;i<w->faction_count;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        for (int s=0;camp && s<QLCG_LIFE_RESIDENTS;s++)
            if ((retained[i]&(1u<<s)) && has_profile(camp->residents+s)) camp_count++;
    }
    qlcg_io_uint(io,independents,4);
    for (const QlcgDollLifeResident *r=w->independent;r && io->ok;r=r->next_independent)
        if (has_profile(r)) write_profile(io,r);
    qlcg_io_uint(io,camp_count,4);
    for (int i=0;i<w->faction_count && io->ok;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        for (int s=0;camp && s<QLCG_LIFE_RESIDENTS && io->ok;s++) {
            const QlcgDollLifeResident *r=camp->residents+s;
            if (!(retained[i]&(1u<<s)) || !has_profile(r)) continue;
            qlcg_io_uint(io,(unsigned)(i*QLCG_LIFE_RESIDENTS+s),4);
            write_profile(io,r);
        }
    }
}

bool qlcg_doll_reputation_write(FILE *file,const MacroWorld *w,const uint32_t *retained) {
    long begin=qlcg_section_begin(file,"DPER");
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    const struct QlcgDollReputationLedger *state=w->doll_reputation;
    qlcg_io_uint(&io,state?state->serial:0,8);
    qlcg_io_i32(&io,state?state->day:INT32_MIN);
    qlcg_io_uint(&io,state?state->count:0,4);
    for (size_t i=0;state && i<state->count && io.ok;i++) {
        DeedPair pair=state->pairs[i];
        pair_fields(&io,&pair);
    }
    write_profiles(&io,w,retained);
    return io.ok && qlcg_section_finish(file,begin);
}

static void read_profile(QlCodec *io,MacroWorld *stage,QlcgDollLifeResident *r,uint32_t id,bool materialized) {
    QlcgDollReputation rep={0};
    profile_fields(io,&rep);
    if (!id || (rep.serial && (!stage->doll_reputation || rep.serial>stage->doll_reputation->serial))) io->ok=false;
    if (!materialized || !io->ok) return;
    if (!r || r->id!=id || ((rep.fame_xp || rep.infamy_xp) && !qlcg_doll_named(r)) ||
        ((level(rep.fame_xp)>=DOLL_REPUTATION_PUBLIC || level(rep.infamy_xp)>=DOLL_REPUTATION_PUBLIC) && !r->family_id)) {
        io->ok=false;
        return;
    }
    r->reputation=rep;
}

static void read_profiles(QlCodec *io,MacroWorld *stage,const uint32_t *retained,bool materialized) {
    uint32_t count=(uint32_t)qlcg_io_uint(io,0,4),previous_id=0;
    if (count>stage->independent_serial || count>(io->limit-io->bytes)/21) io->ok=false;
    QlcgDollLifeResident *independent=stage->independent;
    for (uint32_t i=0;i<count && io->ok;i++) {
        uint32_t id=(uint32_t)qlcg_io_uint(io,0,4);
        if (id<=previous_id) {io->ok=false;break;}
        while (independent && independent->id<id) independent=independent->next_independent;
        read_profile(io,stage,independent,id,materialized);
        previous_id=id;
    }
    count=(uint32_t)qlcg_io_uint(io,0,4);
    if (count>MAX_FACTIONS*QLCG_LIFE_RESIDENTS || count>(io->limit-io->bytes)/25) io->ok=false;
    uint32_t previous_slot=0;
    for (uint32_t i=0;i<count && io->ok;i++) {
        uint32_t key=(uint32_t)qlcg_io_uint(io,0,4);
        unsigned faction=key/QLCG_LIFE_RESIDENTS,slot=key%QLCG_LIFE_RESIDENTS;
        if (faction>=MAX_FACTIONS || (i && key<=previous_slot) || !(retained[faction]&(1u<<slot))) {
            io->ok=false;
            break;
        }
        uint32_t id=(uint32_t)qlcg_io_uint(io,0,4);
        QlcgDollLifeResident *r=NULL;
        if (materialized) {
            QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(stage,(int)faction);
            if (camp) r=camp->residents+slot;
        }
        read_profile(io,stage,r,id,materialized);
        previous_slot=key;
    }
}

bool qlcg_doll_reputation_read(FILE *file,long limit,MacroWorld *stage,const uint32_t *retained,bool materialized) {
    long end;
    if (!qlcg_section_open(file,"DPER",limit,&end)) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    uint64_t serial=qlcg_io_uint(&io,0,8);
    int32_t day=qlcg_io_i32(&io,0);
    size_t count=(size_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>(io.limit-io.bytes)/26 || count>QLCG_FILE_LIMIT/sizeof(DeedPair) ||
        (count && (!serial || day==INT32_MIN))) return false;
    struct QlcgDollReputationLedger *state=NULL;
    if (serial || day!=INT32_MIN) {
        state=ledger(stage);
        if (!state) return false;
        state->serial=serial;
        state->day=day;
        if (materialized && count) {
            state->pairs=malloc(count*sizeof(*state->pairs));
            if (!state->pairs) return false;
            state->count=state->capacity=count;
        }
    }
    DeedPair previous={0};
    for (size_t i=0;i<count && io.ok;i++) {
        DeedPair pair={0};
        pair_fields(&io,&pair);
        if (!pair.actor || pair.actor>serial || !pair.target || (i && pair_order(&previous,&pair)>=0) ||
            pair.deeds>=(1u<<DOLL_DEED_COUNT) || (!pair.deeds && !pair.attack) ||
            (pair.attack && (pair.attack_minute>=((int64_t)day+1)*1440 ||
                pair.attack_minute<(int64_t)day*1440-DOLL_COMBAT_QUIET))) io.ok=false;
        if (state->pairs) state->pairs[i]=pair;
        previous=pair;
    }
    if (io.ok) read_profiles(&io,stage,retained,materialized);
    return io.ok && ftell(file)==end;
}
