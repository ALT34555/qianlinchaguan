#include "world_polity.h"
#include "world_infinite.h"
#include <stdlib.h>
#include <string.h>

typedef struct QlcgPolityTie {
    QlcgDollRef a,b;
    QlcgPolityStatus status;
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

QlcgPolityStatus qlcg_polity_status(const MacroWorld *w,QlcgDollRef a,QlcgDollRef b) {
    if (!valid_ref(a) || !valid_ref(b) || !compare_ref(a,b)) return POLITY_NEUTRAL;
    QlcgPolityTie key=ordered(a,b);
    const MacroWorld *home=qlcg_infinite_find(w,key.a.plane_x,key.a.plane_z);
    if (!home || !home->polity_tie_count) return POLITY_NEUTRAL;
    size_t i=tie_index(home,key);
    return i<home->polity_tie_count && !compare_tie(home->polity_ties[i],key)?
        home->polity_ties[i].status:POLITY_NEUTRAL;
}

bool qlcg_polity_friendly(const MacroWorld *w,const MacroWorld *a_home,const TerritoryFaction *a,
                         const MacroWorld *b_home,const TerritoryFaction *b) {
    if (!w || !a_home || !b_home || !a || !b || !a->active || !b->active) return false;
    const TerritoryFaction *a_root=qlcg_polity_root(a_home,a),*b_root=qlcg_polity_root(b_home,b);
    if (a_home==b_home && a_root==b_root) return true;
    if (qlcg_polity_status(w,qlcg_polity_faction_ref(a_home,a),qlcg_polity_faction_ref(b_home,b))==POLITY_ALLIED)
        return true;
    return (a_root!=a || b_root!=b) && qlcg_polity_status(w,qlcg_polity_faction_ref(a_home,a_root),
                                                        qlcg_polity_faction_ref(b_home,b_root))==POLITY_ALLIED;
}

bool qlcg_polity_event(MacroWorld *w,QlcgDollRef a,QlcgDollRef b,QlcgPolityEvent event) {
    if (!w || (unsigned)event>POLITY_END_ALLIANCE ||
        !valid_ref(a) || !valid_ref(b) || !compare_ref(a,b)) return false;
    QlcgPolityTie key=ordered(a,b);
    MacroWorld *home=qlcg_infinite_find(w,key.a.plane_x,key.a.plane_z);
    const MacroWorld *other=qlcg_infinite_find(w,key.b.plane_x,key.b.plane_z);
    if (!qlcg_polity_find_faction(home,key.a.camp_uid) ||
        !qlcg_polity_find_faction(other,key.b.camp_uid)) return false;

    size_t i=tie_index(home,key),count=home->polity_tie_count;
    bool exists=i<count && !compare_tie(home->polity_ties[i],key);
    QlcgPolityStatus prior=exists?home->polity_ties[i].status:POLITY_NEUTRAL;
    if ((event==POLITY_PEACE && prior!=POLITY_AT_WAR) ||
        (event==POLITY_END_ALLIANCE && prior!=POLITY_ALLIED)) return true;
    key.status=event==POLITY_DECLARE_WAR?POLITY_AT_WAR:
        event==POLITY_FORM_ALLIANCE?POLITY_ALLIED:POLITY_NEUTRAL;
    if (prior==key.status) return true;
    if (key.status==POLITY_NEUTRAL) {
        memmove(home->polity_ties+i,home->polity_ties+i+1,(count-i-1)*sizeof(key));
        home->polity_tie_count--;
    } else if (exists) {
        home->polity_ties[i].status=key.status;
    } else {
        if (count>=QLCG_FILE_LIMIT/sizeof(key)) return false;
        QlcgPolityTie *ties=realloc(home->polity_ties,(count+1)*sizeof(key));
        if (!ties) return false;
        memmove(ties+i+1,ties+i,(count-i)*sizeof(key));
        ties[i]=key;
        home->polity_ties=ties;home->polity_tie_count++;
    }
    home->territory_revision++;
    return true;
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
            (tie.status!=POLITY_AT_WAR && tie.status!=POLITY_ALLIED)) io->ok=false;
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
