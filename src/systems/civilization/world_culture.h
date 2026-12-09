#ifndef QLCG_WORLD_CULTURE_H
#define QLCG_WORLD_CULTURE_H
#include "systems/world/planet_macro.h"
#include "core/binary.h"
void qlcg_world_seed_cultures(MacroWorld *w);
void qlcg_culture_assign(const MacroWorld *w,TerritoryFaction *f);
const QlcgCulture *qlcg_culture_for_faction(const MacroWorld *w,const TerritoryFaction *f);
const char *qlcg_culture_language_label(const char *language);
int qlcg_culture_languages(const char *codes[QLCG_MAX_LOCALES],const char *labels[QLCG_MAX_LOCALES]);
QlcgCulture qlcg_culture_draft(const MacroWorld *w,const TerritoryFaction *f);
bool qlcg_culture_customize(MacroWorld *w,TerritoryFaction *f,const QlcgCulture *draft);
void qlcg_culture_evolve(MacroWorld *w,TerritoryFaction *f);
const char *qlcg_culture_pick_name(const MacroWorld *w,const TerritoryFaction *f,uint32_t draw,bool clan);
void qlcg_culture_pick_leader_names(const MacroWorld *w,const char *names[MAX_FACTIONS]);
void qlcg_cultures_write(QlCodec *io,const QlcgCultureSet *cultures,const WorldCreatorOptions *opt);
void qlcg_cultures_read(QlCodec *io,QlcgCultureSet *cultures,const WorldCreatorOptions *opt);
#endif
