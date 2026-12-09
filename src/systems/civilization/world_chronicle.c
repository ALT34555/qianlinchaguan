#include "world_chronicle.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "systems/world/world_infinite.h"
#include "faction_naming.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct QlcgChronicle {
    QlcgHistoryEntry *entries;
    size_t count, capacity;
};

static uint64_t revision=1;

static struct QlcgChronicle *chronicle(const MacroWorld *w) {
    return w->planes?w->planes->chronicle:w->chronicle;
}

static void set_chronicle(MacroWorld *w,struct QlcgChronicle *log) {
    if (w->planes) w->planes->chronicle=log;
    else w->chronicle=log;
}

bool qlcg_chronicle_reserve(MacroWorld *w,size_t extra) {
    struct QlcgChronicle *log=chronicle(w);
    if (!log) {
        log=calloc(1,sizeof(*log));
        if (!log) return false;
        set_chronicle(w,log);
    }
    if (extra>QLCG_FILE_LIMIT/sizeof(QlcgHistoryEntry)-log->count) return false;
    if (log->count+extra>log->capacity) {
        size_t capacity=log->capacity?2*log->capacity:16;
        if (capacity<log->count+extra) capacity=log->count+extra;
        if (capacity>QLCG_FILE_LIMIT/sizeof(QlcgHistoryEntry)) capacity=log->count+extra;
        QlcgHistoryEntry *entries=realloc(log->entries,capacity*sizeof(*entries));
        if (!entries) return false;
        log->entries=entries;log->capacity=capacity;
    }
    return true;
}

static bool append(MacroWorld *w,QlcgHistoryEntry entry) {
    if (!qlcg_chronicle_reserve(w,1)) return false;
    struct QlcgChronicle *log=chronicle(w);
    size_t at=log->count;
    while (at && log->entries[at-1].day>entry.day) at--;
    memmove(log->entries+at+1,log->entries+at,(log->count-at)*sizeof(entry));
    log->entries[at]=entry;
    log->count++;
    revision++;
    return true;
}

static QlcgHistoryFaction snapshot(const MacroWorld *w,const TerritoryFaction *f) {
    QlcgHistoryFaction copy={.plane_x=w->opt.plane_x,.plane_z=w->opt.plane_z};
    if (f) {
        memcpy(copy.uid,f->uid,sizeof(copy.uid));
        const char *name=qlcg_faction_display_name(f);
        snprintf(copy.name,sizeof(copy.name),"%s",name && *name?name:f->uid);
    }
    return copy;
}

bool qlcg_chronicle_diplomacy(MacroWorld *w,int32_t day,QlcgPolityEvent event,
        const MacroWorld *a_home,const TerritoryFaction *a,const MacroWorld *b_home,const TerritoryFaction *b) {
    return qlcg_chronicle_relation(w,day,event,a_home,a,b_home,b,POLITY_NEUTRAL,POLITY_NEUTRAL);
}

bool qlcg_chronicle_relation(MacroWorld *w,int32_t day,QlcgPolityEvent event,
        const MacroWorld *a_home,const TerritoryFaction *a,const MacroWorld *b_home,const TerritoryFaction *b,
        QlcgPolityStatus before,QlcgPolityStatus after) {
    return append(w,(QlcgHistoryEntry){.day=day,.diplomacy={
        snapshot(a_home,a),snapshot(b_home?b_home:a_home,b),event,before,after
    }});
}

void qlcg_doll_family_ref_fields(QlCodec *io,QlcgDollFamilyRef *ref) {
    ref->id=(uint32_t)qlcg_io_uint(io,ref->id,4);
    ref->plane_x=qlcg_io_i32(io,ref->plane_x);
    ref->plane_z=qlcg_io_i32(io,ref->plane_z);
    if (!ref->id && (ref->plane_x || ref->plane_z)) io->ok=false;
}

void qlcg_chronicle_record_death(MacroWorld *w,const TerritoryFaction *f,QlcgDollFamilyRef person,
                                 QlcgDollLevels levels,const char *name,int64_t minute) {
    if (!person.id || levels.influence<DOLL_REPUTATION_PUBLIC || !name || !name[0] ||
        qlcg_chronicle_find_death(w,person)) return;
    QlcgHistoryEntry entry={.day=qlcg_doll_game_day(minute),.death=true,.deceased={
        .person=person,.faction=snapshot(w,f),.levels=levels
    }};
    snprintf(entry.deceased.name,sizeof(entry.deceased.name),"%s",name);
    append(w,entry);
}

const QlcgHistoryEntry *qlcg_chronicle_entries(const MacroWorld *w,size_t *count) {
    const struct QlcgChronicle *log=w?chronicle(w):NULL;
    *count=log?log->count:0;
    return log?log->entries:NULL;
}

const QlcgHistoryEntry *qlcg_chronicle_find_death(const MacroWorld *w,QlcgDollFamilyRef person) {
    if (!person.id) return NULL;
    size_t count;
    const QlcgHistoryEntry *entries=qlcg_chronicle_entries(w,&count);
    for (size_t i=count;i>0;i--) {
        const QlcgHistoryEntry *entry=entries+i-1;
        if (entry->death && qlcg_doll_family_same(person,entry->deceased.person)) return entry;
    }
    return NULL;
}

static bool same_faction(const QlcgHistoryFaction *side,QlcgDollRef faction) {
    return faction.camp_uid[0] && side->plane_x==faction.plane_x && side->plane_z==faction.plane_z &&
        !strcmp(side->uid,faction.camp_uid);
}

bool qlcg_chronicle_for_faction(const QlcgHistoryEntry *entry,QlcgDollRef faction) {
    if (entry->death) return same_faction(&entry->deceased.faction,faction);
    return same_faction(&entry->diplomacy.first,faction) || same_faction(&entry->diplomacy.second,faction);
}

uint64_t qlcg_chronicle_revision(void) { return revision; }

static void free_log(struct QlcgChronicle *log) {
    if (!log) return;
    free(log->entries);
    free(log);
}

void qlcg_chronicle_free(MacroWorld *w) {
    struct QlcgChronicle *log=chronicle(w);
    if (log) revision++;
    free_log(log);
    set_chronicle(w,NULL);
}

static void faction_fields(QlCodec *io,QlcgHistoryFaction *f) {
    f->plane_x=qlcg_io_i32(io,f->plane_x);
    f->plane_z=qlcg_io_i32(io,f->plane_z);
    qlcg_io_string(io,f->uid,sizeof(f->uid));
    qlcg_io_string(io,f->name,sizeof(f->name));
    if ((!f->uid[0])!=(!f->name[0])) io->ok=false;
}

static void entry_fields(QlCodec *io,QlcgHistoryEntry *entry) {
    entry->day=qlcg_io_i32(io,entry->day);
    entry->death=qlcg_io_bool(io,entry->death);
    if (entry->day==INT32_MIN || entry->day>INT32_MAX-2440588) io->ok=false;
    if (entry->death) {
        QlcgDeathHistory *death=&entry->deceased;
        qlcg_doll_family_ref_fields(io,&death->person);
        faction_fields(io,&death->faction);
        qlcg_io_string(io,death->name,sizeof(death->name));
        death->levels.fame=(uint8_t)qlcg_io_uint(io,death->levels.fame,1);
        death->levels.infamy=(uint8_t)qlcg_io_uint(io,death->levels.infamy,1);
        death->levels.influence=(uint8_t)qlcg_io_uint(io,death->levels.influence,1);
        unsigned best=death->levels.fame>death->levels.infamy?death->levels.fame:death->levels.infamy;
        if (!death->person.id || !death->name[0] || best<DOLL_REPUTATION_PUBLIC || best>9 ||
            death->levels.influence!=best || death->person.plane_x!=death->faction.plane_x ||
            death->person.plane_z!=death->faction.plane_z) io->ok=false;
    } else {
        QlcgDiplomaticHistory *diplomacy=&entry->diplomacy;
        diplomacy->event=(QlcgPolityEvent)qlcg_io_uint(io,diplomacy->event,1);
        diplomacy->before=(QlcgPolityStatus)qlcg_io_uint(io,diplomacy->before,1);
        diplomacy->after=(QlcgPolityStatus)qlcg_io_uint(io,diplomacy->after,1);
        faction_fields(io,&diplomacy->first);
        faction_fields(io,&diplomacy->second);
        const QlcgHistoryFaction *a=&diplomacy->first,*b=&diplomacy->second;
        if (!a->uid[0] || (!b->uid[0] && diplomacy->event<=POLITY_CLEAR_OVERRIDE) ||
            (unsigned)diplomacy->event>=POLITY_EVENT_COUNT ||
            (unsigned)diplomacy->before>POLITY_FRIENDLY || (unsigned)diplomacy->after>POLITY_FRIENDLY ||
            (a->plane_x==b->plane_x && a->plane_z==b->plane_z && !strcmp(a->uid,b->uid))) io->ok=false;
    }
}

bool qlcg_chronicle_write(FILE *file,const MacroWorld *w) {
    long begin=qlcg_section_begin(file,"CHRN");
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    size_t count;
    const QlcgHistoryEntry *entries=qlcg_chronicle_entries(w,&count);
    qlcg_io_uint(&io,count,4);
    for (size_t i=0;i<count && io.ok;i++) {
        QlcgHistoryEntry entry=entries[i];
        entry_fields(&io,&entry);
    }
    return io.ok && qlcg_section_finish(file,begin);
}

static bool known_plane(const MacroWorld *w,const WorldCreatorOptions *opt,int32_t x,int32_t z) {
    if (w) return qlcg_infinite_find(w,x,z)!=NULL;
    return opt->map_mode==WORLD_MAP_INFINITE || (opt->plane_x==x && opt->plane_z==z);
}

bool qlcg_chronicle_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt) {
    long end;
    if (!qlcg_section_open(file,"CHRN",limit,&end)) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    size_t count=(size_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>(io.limit-io.bytes)/32 || count>QLCG_FILE_LIMIT/sizeof(QlcgHistoryEntry)) return false;
    struct QlcgChronicle *log=w && count?calloc(1,sizeof(*log)):NULL;
    if (w && count && !log) return false;
    if (log) {
        log->count=log->capacity=count;
        log->entries=malloc(count*sizeof(*log->entries));
        if (!log->entries) {free_log(log);return false;}
    }
    int32_t previous=INT32_MIN;
    for (size_t i=0;i<count && io.ok;i++) {
        QlcgHistoryEntry entry={0};
        entry_fields(&io,&entry);
        const QlcgHistoryFaction *a=entry.death?&entry.deceased.faction:&entry.diplomacy.first;
        const QlcgHistoryFaction *b=entry.death?a:&entry.diplomacy.second;
        const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
        if (entry.day<previous || !known_plane(w,opt,a->plane_x,a->plane_z) ||
            !known_plane(w,opt,b->plane_x,b->plane_z) ||
            (w && entry.death && (!hooks || !hooks->family_node_exists || !hooks->family_node_exists(w,entry.deceased.person)))) io.ok=false;
        if (log) log->entries[i]=entry;
        previous=entry.day;
    }
    if (!io.ok || ftell(file)!=end) {free_log(log);return false;}
    if (w) {
        qlcg_chronicle_free(w);
        set_chronicle(w,log);
        revision++;
    }
    return true;
}
