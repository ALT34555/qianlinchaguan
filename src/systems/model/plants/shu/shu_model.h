#ifndef QLCG_SHU_MODEL_H
#define QLCG_SHU_MODEL_H

#include "systems/model/plants/plant_arch_internal.h"
#include "woody_parts.h"

typedef struct {
    double density, size, droop;
} ShuSeason;

enum { SHU_LEAF_SIMPLE, SHU_LEAF_COMPOUND, SHU_LEAF_FAN, SHU_LEAF_LOBED };

typedef struct {
    int limbs, leaf_style, bloom_season, cold, heat;
    double crown_base, reach, rise, hang, lean;
    double cluster, leaf_width, winter_leaf;
    double summer_fullness;
} ShuProfile;

typedef struct {
    double height, crown, trunk;
    int branches;
} ShuShape;

void qlcg_pa_shu_reproductive_simple(LpBuilder *b, const PdDef *def);

double qlcg_pa_shu_trunk_depth(double radius);
ShuSeason qlcg_pa_shu_season(const PdDef *def, int season, double winter_leaf, int cold, int heat);
void qlcg_pa_shu_broadleaf(LpBuilder *b, const PdDef *def, int season, int form,
                           const ShuProfile *profile, const ShuShape *shape, PaFruitBuilder draw_fruit);

void qlcg_pa_shu_seedling_broadleaf(LpBuilder *b, const PdDef *def, const ShuShape *shape);
void qlcg_pa_shu_withered_broadleaf(LpBuilder *b, const PdDef *def, const ShuShape *shape);
void qlcg_pa_shu_withered_tropical(LpBuilder *b, const PdDef *def, const ShuShape *shape);
void qlcg_pa_shu_seedling_tropical(LpBuilder *b, const PdDef *def, const ShuShape *shape);

typedef struct {
    double height_default, trunk_default, trunk_scale, radius_min, radius_default;
    double base_length, base_width, upper_at, upper_taper, upper_length, upper_width;
    double branch_pitch, branch_pitch_range, branch_at, branch_at_range;
    double branch_length, branch_length_range, branch_width;
    double fork_chance, fork_turn, fork_pitch, fork_drop, fork_length, fork_width;
} ShuWitheredNeedles;

void qlcg_pa_shu_simple_crown(LpBuilder *b, const PdDef *def, double foliage_size);
void qlcg_pa_shu_feather_palm(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                              ShuSeason growth, double frond_scale, double droop_offset,
                              double frond_width, double leaflet_scale);
void qlcg_pa_shu_wide_crown(LpBuilder *b, const PdDef *def, const ShuShape *shape, int season,
                            ShuSeason growth, unsigned crown_variant, PlantCrownKind top_kind,
                            unsigned top_variant, PlantLeafShape tip_leaf, PaFruitBuilder draw_fruit);
void qlcg_pa_shu_withered_needles(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                                 const ShuWitheredNeedles *profile);
void qlcg_pa_shu_seedling_needles(LpBuilder *b, const PdDef *def, const ShuShape *shape,
                                 double stem_taper);

#endif
