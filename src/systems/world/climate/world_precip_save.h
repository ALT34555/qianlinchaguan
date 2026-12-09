/* RAIN1 尾段：可选、小端、量化降水场 */
#ifndef QLCG_WORLD_PRECIP_SAVE_H
#define QLCG_WORLD_PRECIP_SAVE_H

#include "systems/world/planet_macro.h"
#include <stdio.h>

#define PRECIP_SAVE_VERSION      3u
#define PRECIP_SAVE_HEADER_BYTES 40u
#define PRECIP_SAVE_SCALE        64.0f

bool qlcg_precip_encode_compact(const MacroWorld *world, uint8_t **out_buf, size_t *out_size);
/* limit<=0 表示以文件尾为界 */
bool qlcg_precip_read_strict_mem(const uint8_t *data, size_t size, MacroWorld *world, const WorldCreatorOptions *opt);


#endif
