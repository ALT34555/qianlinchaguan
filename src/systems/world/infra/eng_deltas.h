/* 工程微调增量与宏观河道改道契约 */
#ifndef QLCG_ENG_DELTAS_H
#define QLCG_ENG_DELTAS_H

#include "systems/world/planet_macro.h"

bool  push_sparse_delta(MacroWorld *w, EngToolType tool, float wx, float wz,
                        float ex, float ez, float radius, float dh, float width_m);
bool  qlcg_eng_has_delta_capacity(const MacroWorld *w, int count);
void  qlcg_eng_append_delta(MacroWorld *w, SparseDeltaRecord delta, uint8_t origin);
bool  qlcg_eng_remove_local_deltas(MacroWorld *w, int first, int end);
bool  qlcg_eng_install_saved_deltas(MacroWorld *w, const SparseDeltaRecord *records,
                                    const uint8_t *origins, int count);
void  qlcg_eng_restore_macro_deltas(MacroWorld *w);
float qlcg_eng_macro_river_distance(const MacroWorld *w, const SparseDeltaRecord *d, float x, float z);
float qlcg_eng_macro_river_cut(const MacroWorld *w, const SparseDeltaRecord *d, int cell);
void  qlcg_eng_atlas_rivers(MacroWorld *w);

#endif
