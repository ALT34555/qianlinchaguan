#ifndef QLCG_WORLD_GEN_PROGRESS_H
#define QLCG_WORLD_GEN_PROGRESS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    QLCG_GEN_STAGE_NONE = 0,
    QLCG_GEN_STAGE_TERRAIN,
    QLCG_GEN_STAGE_CIV,
    QLCG_GEN_STAGE_ROADS,
    QLCG_GEN_STAGE_SEA,
    QLCG_GEN_STAGE_PREPARE
} QlcgGenStage;

typedef struct {
    volatile long stage;
    volatile long permille;
    int range_lo, range_hi;
    int sub_lo, sub_hi;
} QlcgGenProgress;

void qlcg_gen_progress_init(QlcgGenProgress *p);
void qlcg_gen_progress_bind(QlcgGenProgress *p);
void qlcg_gen_progress_span(int lo, int hi);
void qlcg_gen_progress_subspan(int lo, int hi);
void qlcg_gen_progress_report(QlcgGenStage stage, int permille);
void qlcg_gen_progress_read(const QlcgGenProgress *p, QlcgGenStage *stage, float *fraction);

#endif
