#include "world_polity.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include "world_chronicle.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "systems/calendar/calendar.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct QlcgPolityTie {
    QlcgDollRef a,b;
    QlcgPolityStatus status,broken;
    int32_t changed;
    uint8_t breacher;
    bool binding;
} QlcgPolityTie;

QlcgDollRef qlcg_polity_faction_ref(const MacroWorld *w,const TerritoryFaction *f) {
    QlcgDollRef ref={0};
    if (w && f && f->active) {
        ref.plane_x=w->opt.plane_x;
        ref.plane_z=w->opt.plane_z;
        memcpy(ref.camp_uid,f->uid,sizeof(ref.camp_uid));
    }
    return ref;
}

const TerritoryFaction *qlcg_polity_find_faction(const MacroWorld *w,const char *uid) {
    if (!w || !uid || !*uid) return NULL;
    for (int i=0;i<w->faction_count;i++)
        if (w->factions[i].active && !strcmp(w->factions[i].uid,uid)) return w->factions+i;
    return NULL;
}

static int compare_ref(QlcgDollRef a,QlcgDollRef b) {
    if (a.plane_x!=b.plane_x) return a.plane_x<b.plane_x?-1:1;
    if (a.plane_z!=b.plane_z) return a.plane_z<b.plane_z?-1:1;
    return strcmp(a.camp_uid,b.camp_uid);
}

static QlcgPolityTie ordered(QlcgDollRef a,QlcgDollRef b) {
    return compare_ref(a,b)<0?(QlcgPolityTie){.a=a,.b=b}:(QlcgPolityTie){.a=b,.b=a};
}

static int compare_tie(QlcgPolityTie a,QlcgPolityTie b) {
    int order=compare_ref(a.a,b.a);
    return order?order:compare_ref(a.b,b.b);
}

static size_t tie_index(const MacroWorld *home,QlcgPolityTie key) {
    size_t lo=0,hi=home->polity_tie_count;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        if (compare_tie(home->polity_ties[mid],key)<0) lo=mid+1;
        else hi=mid;
    }
    return lo;
}

static bool valid_ref(QlcgDollRef ref) {
    return ref.camp_uid[0] && memchr(ref.camp_uid,0,sizeof(ref.camp_uid));
}

static const QlcgPolityTie *direct_tie(const MacroWorld *w,QlcgDollRef a,QlcgDollRef b) {
    if (!compare_ref(a,b)) return NULL;
    QlcgPolityTie key=ordered(a,b);
    const MacroWorld *home=qlcg_infinite_find(w,key.a.plane_x,key.a.plane_z);
    if (!home || !home->polity_tie_count) return NULL;
    size_t i=tie_index(home,key);
    return i<home->polity_tie_count && !compare_tie(home->polity_ties[i],key)?home->polity_ties+i:NULL;
}

static const TerritoryFaction *parent(const MacroWorld *w,const TerritoryFaction *f) {
    return (unsigned)f->polity_parent<(unsigned)w->faction_count && f->depth?
        w->factions+f->polity_parent:NULL;
}

bool qlcg_polity_descendant(const MacroWorld *w,const TerritoryFaction *child,const TerritoryFaction *ancestor) {
    if (!w || !qlcg_faction_has_territory(child) || !qlcg_faction_has_territory(ancestor)) return false;
    for (const TerritoryFaction *f=child;f;f=parent(w,f)) if (f==ancestor) return true;
    return false;
}

static int precedence(QlcgPolityStatus status) {
    switch (status) {
    case POLITY_AT_WAR: return 4;
    case POLITY_FRIENDLY: return 3;
    case POLITY_ALLIED: return 2;
    default: return 1;
    }
}

static QlcgPolityRelation relation(const MacroWorld *a_home,const TerritoryFaction *a,
                                   const MacroWorld *b_home,const TerritoryFaction *b,bool omit_direct) {
    QlcgPolityRelation result={.changed=INT32_MIN};
    if (!a_home || !b_home || !qlcg_faction_has_territory(a) || !qlcg_faction_has_territory(b) || a==b) return result;
    if (!a_home->planes && !a_home->polity_tie_count) return result;
    const QlcgPolityTie *best=NULL,*history=NULL;
    int limit=QLCG_POLITY_DEPTH_MAX*2,history_distance=limit;
    bool reverse=false,history_reverse=false;
    int x=0;
    for (const TerritoryFaction *fa=a;fa && x<=limit;fa=parent(a_home,fa),x++) {
        QlcgDollRef first=qlcg_polity_faction_ref(a_home,fa);
        int y=0;
        for (const TerritoryFaction *fb=b;fb && x+y<=limit;fb=parent(b_home,fb),y++) {
            if (!x && !y && omit_direct) continue;
            const QlcgPolityTie *candidate=direct_tie(a_home,first,qlcg_polity_faction_ref(b_home,fb));
            if (!candidate) continue;
            if (!candidate->binding) {
                if (!history || x+y<history_distance ||
                    (x+y==history_distance && (candidate->changed>history->changed ||
                     (candidate->changed==history->changed && compare_tie(*candidate,*history)<0)))) {
                    history=candidate;history_distance=x+y;
                    history_reverse=compare_ref(first,candidate->a)!=0;
                }
                continue;
            }
            if (best && x+y==limit) {
                int order=precedence(candidate->status)-precedence(best->status);
                if (order<0 || (!order && compare_tie(*candidate,*best)>=0)) continue;
            }
            best=candidate;limit=x+y;reverse=compare_ref(first,candidate->a)!=0;
        }
    }
    if (best) {
        result=(QlcgPolityRelation){best->status,best->broken,best->changed,best->breacher,limit==0};
        if (reverse && result.breach_side) result.breach_side=3-result.breach_side;
    } else if (history) {
        result.changed=history->changed;result.broken=history->broken;
        result.breach_side=history_reverse && history->breacher?3-history->breacher:history->breacher;
    }
    return result;
}

QlcgPolityRelation qlcg_polity_relation(const MacroWorld *a_home,const TerritoryFaction *a,
                                       const MacroWorld *b_home,const TerritoryFaction *b) {
    return relation(a_home,a,b_home,b,false);
}

QlcgPolityStatus qlcg_polity_status(const MacroWorld *w,QlcgDollRef a,QlcgDollRef b) {
    if (!w || !valid_ref(a) || !valid_ref(b)) return POLITY_NEUTRAL;
    const MacroWorld *first=qlcg_infinite_find(w,a.plane_x,a.plane_z);
    const MacroWorld *second=qlcg_infinite_find(w,b.plane_x,b.plane_z);
    return qlcg_polity_relation(first,qlcg_polity_find_faction(first,a.camp_uid),
                                second,qlcg_polity_find_faction(second,b.camp_uid)).status;
}

bool qlcg_polity_friendly(const MacroWorld *w,const MacroWorld *a_home,const TerritoryFaction *a,
                         const MacroWorld *b_home,const TerritoryFaction *b) {
    if (!w || !a_home || !b_home || !qlcg_faction_has_territory(a) || !qlcg_faction_has_territory(b)) return false;
    QlcgPolityStatus status=qlcg_polity_relation(a_home,a,b_home,b).status;
    if (status==POLITY_AT_WAR) return false;
    return status==POLITY_FRIENDLY || status==POLITY_ALLIED ||
        (a_home==b_home && qlcg_polity_root(a_home,a)==qlcg_polity_root(b_home,b));
}

static bool apply_event(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,QlcgPolityEvent event,int32_t day,bool agreed) {
    if (!w || (unsigned)event>POLITY_CLEAR_OVERRIDE || day==INT32_MIN ||
        !valid_ref(a) || !valid_ref(b) || !compare_ref(a,b)) return false;
    QlcgPolityTie key=ordered(a,b);
    MacroWorld *home=qlcg_infinite_find(w,key.a.plane_x,key.a.plane_z);
    MacroWorld *a_home=qlcg_infinite_find(w,a.plane_x,a.plane_z);
    MacroWorld *b_home=qlcg_infinite_find(w,b.plane_x,b.plane_z);
    const TerritoryFaction *first=qlcg_polity_find_faction(a_home,a.camp_uid);
    const TerritoryFaction *second=qlcg_polity_find_faction(b_home,b.camp_uid);
    if (!home || !qlcg_faction_has_territory(first) || !qlcg_faction_has_territory(second)) return false;

    size_t i=tie_index(home,key),count=home->polity_tie_count;
    bool exists=i<count && !compare_tie(home->polity_ties[i],key);
    QlcgPolityRelation previous=qlcg_polity_relation(a_home,first,b_home,second);
    QlcgPolityStatus prior=previous.status;
    unsigned side=compare_ref(a,key.a)==0?1:2;
    key.changed=day;
    key.binding=true;
    switch (event) {
    case POLITY_DECLARE_WAR:
        if (prior==POLITY_AT_WAR) return true;
        if (prior==POLITY_ALLIED) return false;
        key.status=POLITY_AT_WAR;
        if (prior==POLITY_FRIENDLY) {
            key.broken=prior;key.breacher=(uint8_t)side;
        } else if (previous.breach_side && day>=previous.changed) {
            key.broken=previous.broken;
            key.breacher=(uint8_t)(previous.breach_side==1?side:3-side);
        }
        break;
    case POLITY_FORM_ALLIANCE:
        if (prior==POLITY_AT_WAR) return false;
        key.status=POLITY_ALLIED;
        break;
    case POLITY_FORM_FRIENDSHIP:
        if (prior==POLITY_AT_WAR || prior==POLITY_ALLIED) return false;
        key.status=POLITY_FRIENDLY;
        break;
    case POLITY_PEACE:
    case POLITY_END_ALLIANCE:
    case POLITY_END_FRIENDSHIP: {
        QlcgPolityStatus expected=event==POLITY_PEACE?POLITY_AT_WAR:
            event==POLITY_END_ALLIANCE?POLITY_ALLIED:POLITY_FRIENDLY;
        if (prior!=expected) return true;
        key.binding=first->depth || second->depth;
        if (event!=POLITY_PEACE && !agreed) {
            key.broken=prior;key.breacher=(uint8_t)side;
        }
        break;
    }
    case POLITY_CLEAR_OVERRIDE:
        if (!exists || !home->polity_ties[i].binding) return false;
        key.binding=false;
        break;
    default: return false;
    }
    if (exists && event!=POLITY_CLEAR_OVERRIDE && home->polity_ties[i].status==key.status &&
        home->polity_ties[i].binding==key.binding && prior==key.status) return true;
    if (!exists) {
        if (count>=QLCG_FILE_LIMIT/sizeof(key)) return false;
        QlcgPolityTie *ties=realloc(home->polity_ties,(count+1)*sizeof(key));
        if (!ties) return false;
        home->polity_ties=ties;
    }
    QlcgPolityStatus after=event==POLITY_CLEAR_OVERRIDE?
        relation(a_home,first,b_home,second,true).status:key.status;
    if (!qlcg_chronicle_relation(w,day,event,a_home,first,b_home,second,prior,after)) return false;
    QlcgPolityTie *ties=home->polity_ties;
    if (!exists) {
        memmove(ties+i+1,ties+i,(count-i)*sizeof(key));
        home->polity_tie_count++;
    }
    ties[i]=key;
    home->territory_revision++;
    qlcg_governance_contact(a_home,first,b_home,second,day,0);
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (hooks && hooks->armies_revalidate) {
        if (!w->planes) hooks->armies_revalidate(w);
        else for (size_t plane=0;plane<w->planes->count;plane++) {
            MacroWorld *scene=w->planes->items[plane];
            if (scene->armies || scene->caravan_sites) hooks->armies_revalidate(scene);
        }
    }
    return true;
}

bool qlcg_polity_event_at(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,QlcgPolityEvent event,int32_t day) {
    return apply_event(w,a,b,event,day,false);
}

bool qlcg_polity_end_alliance_by_agreement(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,int32_t day) {
    return apply_event(w,a,b,POLITY_END_ALLIANCE,day,true);
}

bool qlcg_polity_event(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,QlcgPolityEvent event) {
    if (!w) return false;
    int32_t day=w->life_clock_ready?qlcg_doll_game_day(w->life_minute):w->last_civ_day;
    if (day==INT_MIN) {
        CalendarClock clock;
        qlcg_calendar_init(&clock,w->opt.calendar_mode,w->opt.start_year,w->opt.start_month,w->opt.start_day,1);
        day=qlcg_doll_game_day((int64_t)(clock.unix_ms/60000.0));
    }
    return qlcg_polity_event_at(w,a,b,event,day);
}

void qlcg_polity_forget_faction(MacroWorld *w,const char *uid) {
    if (!uid || !*uid || strlen(uid)>=sizeof(((QlcgDollRef *)0)->camp_uid)) return;
    QlcgDollRef gone={.plane_x=w->opt.plane_x,.plane_z=w->opt.plane_z};
    strcpy(gone.camp_uid,uid);
    size_t planes=w->planes?w->planes->count:1;
    for (size_t i=0;i<planes;i++) {
        MacroWorld *plane=w->planes?w->planes->items[i]:w;
        size_t keep=0,count=plane->polity_tie_count;
        for (size_t j=0;j<count;j++) {
            QlcgPolityTie tie=plane->polity_ties[j];
            if (compare_ref(tie.a,gone) && compare_ref(tie.b,gone)) plane->polity_ties[keep++]=tie;
        }
        if (keep!=count) {plane->polity_tie_count=keep;plane->territory_revision++;}
    }
}

static void tie_fields(QlCodec *io,QlcgPolityTie *tie) {
    tie->a.plane_x=qlcg_io_i32(io,tie->a.plane_x);
    tie->a.plane_z=qlcg_io_i32(io,tie->a.plane_z);
    qlcg_io_string(io,tie->a.camp_uid,sizeof(tie->a.camp_uid));
    tie->b.plane_x=qlcg_io_i32(io,tie->b.plane_x);
    tie->b.plane_z=qlcg_io_i32(io,tie->b.plane_z);
    qlcg_io_string(io,tie->b.camp_uid,sizeof(tie->b.camp_uid));
    tie->status=(QlcgPolityStatus)qlcg_io_uint(io,tie->status,1);
    tie->broken=(QlcgPolityStatus)qlcg_io_uint(io,tie->broken,1);
    tie->changed=qlcg_io_i32(io,tie->changed);
    tie->breacher=(uint8_t)qlcg_io_uint(io,tie->breacher,1);
    tie->binding=qlcg_io_bool(io,tie->binding);
}

void qlcg_polity_ties_write(QlCodec *io,const MacroWorld *w) {
    qlcg_io_uint(io,w->polity_tie_count,4);
    for (size_t i=0;i<w->polity_tie_count && io->ok;i++) {
        QlcgPolityTie tie=w->polity_ties[i];
        tie_fields(io,&tie);
    }
}

bool qlcg_polity_ties_read(QlCodec *io,MacroWorld *w,const WorldCreatorOptions *opt) {
    size_t count=(size_t)qlcg_io_uint(io,0,4);
    if (!io->ok || count>(io->limit-io->bytes)/21 || count>QLCG_FILE_LIMIT/sizeof(QlcgPolityTie))
        return false;
    QlcgPolityTie *ties=w && count?calloc(count,sizeof(*ties)):NULL;
    if (w && count && !ties) return false;
    QlcgPolityTie previous={0};
    for (size_t i=0;i<count && io->ok;i++) {
        QlcgPolityTie tie={0};
        tie_fields(io,&tie);
        if (tie.a.plane_x!=opt->plane_x || tie.a.plane_z!=opt->plane_z ||
            !valid_ref(tie.a) || !valid_ref(tie.b) || compare_ref(tie.a,tie.b)>=0 ||
            (i && compare_tie(previous,tie)>=0) ||
            (unsigned)tie.status>POLITY_FRIENDLY || (!tie.binding && tie.status!=POLITY_NEUTRAL) ||
            (tie.broken!=POLITY_NEUTRAL && tie.broken!=POLITY_FRIENDLY && tie.broken!=POLITY_ALLIED) ||
            tie.changed==INT32_MIN || tie.breacher>2 || (!!tie.breacher != !!tie.broken)) io->ok=false;
        if (ties) ties[i]=tie;
        previous=tie;
    }
    if (!io->ok) {free(ties);return false;}
    if (w) {
        free(w->polity_ties);
        w->polity_ties=ties;w->polity_tie_count=count;
    }
    return true;
}
