#ifndef QLCG_WOODY_PARTS_H
#define QLCG_WOODY_PARTS_H

#include "systems/model/plants/items/plant_parts.h"

/* 复用木本构型并保留后续随机流 */
void qlcg_pa_woody_leaf(LpBuilder *b, PlantLeafShape shape, const double at[3],
                       double bearing, double length, double width, LpRgb color, const LpOpts *opts);
void qlcg_pa_woody_crown(LpBuilder *b, PlantCrownKind kind, unsigned variant, const double center[3],
                        double rx, double height, double rz, double sides, LpRgb color, const LpOpts *opts);
void qlcg_pa_woody_fruit(LpBuilder *b, PlantFruitKind kind, const double at[3], const double radius[3],
                        double sides, LpRgb color, const LpOpts *opts);
void qlcg_pa_woody_root(LpBuilder *b, const double at[3], double radius, double height,
                       double sides, LpRgb color, const LpOpts *opts);
void qlcg_pa_woody_stem(LpBuilder *b, const double at[3], const double dir[3], double length,
                        double radius, LpRgb color, const LpOpts *opts);
void qlcg_pa_woody_upright(LpBuilder *b, const double at[3], double bottom, double top,
                           double rx, double rz, double taper, double sides, LpRgb color,
                           const LpOpts *opts);
void qlcg_pa_woody_pine_tier(LpBuilder *b, const double at[3], double radius, double height,
                            double sides, LpRgb color, const LpOpts *opts);

#endif
