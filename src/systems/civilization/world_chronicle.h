#ifndef QLCG_WORLD_CHRONICLE_H
#define QLCG_WORLD_CHRONICLE_H

#include "world_polity.h"
#include "core/binary.h"



typedef struct {
    int32_t plane_x, plane_z;
    char uid[sizeof(((TerritoryFaction *)0)->uid)];
    char name[sizeof(((TerritoryFaction *)0)->name)];
} QlcgHistoryFaction;

typedef struct {
    QlcgHistoryFaction first, second;
    QlcgPolityEvent event;
    QlcgPolityStatus before,after;
} QlcgDiplomaticHistory;

typedef struct {
    QlcgDollFamilyRef person;
    QlcgHistoryFaction faction;
    QlcgDollLevels levels;
    char name[QLCG_DOLL_NAME_BYTES];
} QlcgDeathHistory;

typedef struct {
    int32_t day;
    bool death;
    union { QlcgDiplomaticHistory diplomacy; QlcgDeathHistory deceased; };
} QlcgHistoryEntry;

bool qlcg_chronicle_diplomacy(MacroWorld *w,int32_t day,QlcgPolityEvent event,
    const MacroWorld *a_home,const TerritoryFaction *a,const MacroWorld *b_home,const TerritoryFaction *b);
bool qlcg_chronicle_relation(MacroWorld *w,int32_t day,QlcgPolityEvent event,
    const MacroWorld *a_home,const TerritoryFaction *a,const MacroWorld *b_home,const TerritoryFaction *b,
    QlcgPolityStatus before,QlcgPolityStatus after);
bool qlcg_chronicle_reserve(MacroWorld *w,size_t extra);
void qlcg_chronicle_record_death(MacroWorld *w,const TerritoryFaction *f,QlcgDollFamilyRef person,
                                 QlcgDollLevels levels,const char *name,int64_t minute);
void qlcg_doll_family_ref_fields(QlCodec *io,QlcgDollFamilyRef *ref);
const QlcgHistoryEntry *qlcg_chronicle_entries(const MacroWorld *w,size_t *count);
const QlcgHistoryEntry *qlcg_chronicle_find_death(const MacroWorld *w,QlcgDollFamilyRef person);
bool qlcg_chronicle_for_faction(const QlcgHistoryEntry *entry,QlcgDollRef faction);
uint64_t qlcg_chronicle_revision(void);
void qlcg_chronicle_free(MacroWorld *w);
bool qlcg_chronicle_write(FILE *file,const MacroWorld *w);
bool qlcg_chronicle_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt);

#endif
