#ifndef QLCG_ROCK_ARCH_COMMON_H
#define QLCG_ROCK_ARCH_COMMON_H

#include "systems/model/rocks/rock_arch.h"

#define TAU 6.283185307179586476925286766559
#define PI  3.14159265358979323846

/* 原型内部状态 */
typedef struct {
    double diameter;
    double height;
    int    sides;
    double jitter;
    LpRng  rng;      /* 布局序列，与 builder 内的抖色序列独立同源 */
} RockRes;

typedef struct { LpRgb body, band, cap, base; } RockTones;

typedef struct {
    LpRgb color;
    int   mat;
    double amount;
    double slope;
    double blend;
    int   has_color;
} RockPlan;

double qlcg_ra_number(const RockBuildDef *d, const char *k, double dflt);
int qlcg_ra_round(double v);
void qlcg_ra_tones(const RockBuildDef *d, RockTones *t);
void qlcg_ra_crust_plan(const RockBuildDef *d, RockPlan *p);
void qlcg_ra_crust_args(const RockPlan *p, RockCrust *out, int *has);
int qlcg_ra_wants_stack(const RockBuildDef *d);
void qlcg_ra_resolve(const RockBuildDef *d, RockRes *r);
double qlcg_ra_random(RockRes *r);
void qlcg_ra_shell_defaults(RockShellOpts *o);
void qlcg_ra_column_defaults(RockColumnOpts *o);
void qlcg_ra_blob_defaults(RockBlobOpts *o);
void qlcg_ra_ripple(RockRes *r, int sides, int layers, double *out);
void qlcg_ra_wobble(RockRes *r, int sides, int layers, double *out);
void qlcg_ra_stack(RockBuilder *b, const RockBuildDef *def, RockRes *r,
                       const RockTones *t, const RockPlan *plan);
void qlcg_rock_arch_boulder(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_block(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_rubble(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_slab(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_ledge(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_shard(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_spire(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_stub(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_floe(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_mega(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_stone_forest(RockBuilder *b, const RockBuildDef *def);
void qlcg_rock_arch_deadwood(RockBuilder *b, const RockBuildDef *def);

#endif
