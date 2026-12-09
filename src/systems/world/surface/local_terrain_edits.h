#ifndef QLCG_LOCAL_TERRAIN_EDITS_H
#define QLCG_LOCAL_TERRAIN_EDITS_H

#include "systems/world/planet_macro.h"
#include "core/binary.h"

void qlcg_local_edits_appended(MacroWorld *world,int index);
void qlcg_local_edits_remove(MacroWorld *world,int first,int end);
void qlcg_local_edits_expire(MacroWorld *world);
void qlcg_local_edits_claim(MacroWorld *world,int cx,int cz,bool claimed,uint32_t day);
bool qlcg_local_edit_visible(const MacroWorld *world,int index,float x,float z);
void qlcg_local_edit_write(QlCodec *io,const MacroWorld *world,int index);
bool qlcg_local_edit_read(QlCodec *io,const WorldCreatorOptions *opt,MacroWorld *staging,int index);
void qlcg_local_edits_install(MacroWorld *world,MacroWorld *staging);
void qlcg_local_edits_free(MacroWorld *world);

#endif
