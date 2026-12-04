/* 地表和洞内的可平铺材质 */
#ifndef QLCG_GROUND_DETAIL_H
#define QLCG_GROUND_DETAIL_H

#include <stdbool.h>
#include <stdint.h>

#define QLCG_GROUND_TEX_PX    1024
#define QLCG_GROUND_TEX_SPAN  256.0f
#define QLCG_GROUND_BAND_N    5
#define QLCG_GROUND_GRAIN_PX  256
#define QLCG_GROUND_GRAIN_SPAN 8.0f
#define QLCG_GROUND_GRAIN_UNIT 12
#define QLCG_WATER_DETAIL_PX   256
#define QLCG_WATER_DETAIL_UNIT 13
#define QLCG_CAVE_SOIL_PX     512
#define QLCG_CAVE_SOIL_SPAN   8.0f

/* 生成可平铺材质：需 px*px*3 字节 */
void qlcg_ground_tex_build(uint8_t *rgb, int px, float span, int band, uint32_t seed);
void qlcg_ground_tex_build_bands(uint8_t *const rgb[QLCG_GROUND_BAND_N], int px, float span, uint32_t seed);
void qlcg_cave_soil_build(uint8_t *rgb, int px, uint32_t seed);
bool qlcg_ground_grain_build(uint8_t *rgba, uint32_t seed);
bool qlcg_water_detail_build(uint8_t *rgba, uint32_t seed);

/* 单点材质色（舆图瓦片按世界坐标采样） */
void qlcg_ground_tex_at(float wx, float wz, uint32_t seed, int band, float out[3]);

#endif
