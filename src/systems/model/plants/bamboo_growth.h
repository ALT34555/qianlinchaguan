#ifndef QLCG_BAMBOO_GROWTH_H
#define QLCG_BAMBOO_GROWTH_H

#include "systems/model/plants/plant_arch_internal.h"

typedef struct {
    double height, spread, culm_radius, node_step, leaf_length, lean, jitter;
    int culms, blades, sides;
    LpRgb stem, node, leaf, leaf_dark;
} BambooGrowth;

typedef struct {
    double base[3], dir[3], len, angle;
} BambooTwig;

/* 上四节每竿至多六枝 */
enum { BAMBOO_TWIGS_PER_CULM = 6 };

/* 竿群构建，可选输出枝条与竿顶 */
int qlcg_pa_bamboo_culms(LpBuilder *b, const BambooGrowth *growth, LpRng *rng,
                        BambooTwig *twigs, double (*tops)[3]);
/* 幼竹构型，返回叶径并写雪挂点 */
double qlcg_pa_bamboo_seedling(LpBuilder *b, const PdDef *def, double height_scale,
                               double leaf_scale, double snow_at[3]);
void qlcg_pa_bamboo_withered(LpBuilder *b, const PdDef *def, double height_scale,
                             double spread_scale, int culm_delta);
void qlcg_pa_bamboo_withered_short(LpBuilder *b, const PdDef *def, double height);

#endif
