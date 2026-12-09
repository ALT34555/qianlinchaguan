/* 气候区：热量带×冬季档×湿润档 */
#ifndef QLCG_CLIMATE_ZONE_H
#define QLCG_CLIMATE_ZONE_H

#include "systems/world/planet_macro.h"
#include "systems/civilization/civ_content.h"

struct QlcgGenWorkers;

/* 纯函数：求气候区 */
int qlcg_climate_zone_of(float tmean, float amp, float moisture,
                         float rainfall, float monsoon);

/* 生成期填充每格 */
void qlcg_climate_zone_build(MacroWorld *w);
void qlcg_climate_zone_build_generated(MacroWorld *w, const struct QlcgGenWorkers *workers);
void qlcg_climate_zone_release(MacroWorld *w);

/* 查询入口，均为常数时间 */
int  qlcg_climate_zone_cell(const MacroWorld *w, int cell);
int  qlcg_climate_zone_at(const MacroWorld *w, float wx, float wz);
int  qlcg_climate_zone_chunk(const MacroWorld *w, int cx, int cz);
int  qlcg_climate_zone_world(const MacroWorld *w, double wx, double wz);
void qlcg_climate_zone_row(const MacroWorld *w, int row, uint8_t *out);
int qlcg_climate_type_index_cell(const MacroWorld *w,int cell);
const QlcgClimateType *qlcg_climate_type_cell(const MacroWorld *w,int cell);
const QlcgClimateType *qlcg_climate_type_world(const MacroWorld *w,double wx,double wz);
const QlcgCropType *qlcg_crop_type_select(const MacroWorld *w,int cell,const char *role);

#endif /* QLCG_CLIMATE_ZONE_H */
