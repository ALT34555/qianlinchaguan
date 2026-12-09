/* ICE1 尾段：可选、小端、含编辑/过渡记录 */
#ifndef QLCG_WORLD_ICE_SAVE_H
#define QLCG_WORLD_ICE_SAVE_H

#include "systems/world/planet_macro.h"
#include <stdio.h>

/* 尾段版本独立于 QLCG_SAVE_VERSION */
#define ICE_SAVE_VERSION        1u
#define ICE_SAVE_MODEL_VERSION  1u

/* 固定长度：头40，编辑40，过渡40 */
#define ICE_SAVE_HEADER_BYTES   40u
#define ICE_SAVE_EDIT_BYTES     40u
#define ICE_SAVE_TRANS_BYTES    40u

/* 编辑上限=cap/2，保证装载率 ≤ 50% */
#define ICE_SAVE_EDIT_LIMIT     32768u

/* 冰状态段必须完整 */
bool qlcg_ice_write(FILE *file, const MacroWorld *world);
/* limit<=0 表示以文件尾为界 */
bool qlcg_ice_read(FILE *file, MacroWorld *world, long limit);

#endif /* QLCG_WORLD_ICE_SAVE_H */
