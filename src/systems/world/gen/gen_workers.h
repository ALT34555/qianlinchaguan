#ifndef QLCG_GEN_WORKERS_H
#define QLCG_GEN_WORKERS_H

#include "core/frame_workers.h"

typedef struct QlcgGenWorkers {
    QlcgFrameWorkers *pool;
    int lanes;
} QlcgGenWorkers;

typedef void (*QlcgGenRows)(void *context, int first, int end);

typedef struct {
    QlcgGenRows work;
    void *context;
    int rows, lanes;
} QlcgGenRowBatch;

static inline void qlcg_gen_row_lane(void *context, int lane) {
    QlcgGenRowBatch *batch = context;
    int first = batch->rows * lane / batch->lanes;
    int end = batch->rows * (lane + 1) / batch->lanes;
    batch->work(batch->context, first, end);
}

static inline void qlcg_gen_rows(const QlcgGenWorkers *workers, int rows,
                                 QlcgGenRows work, void *context) {
    if (!workers || !workers->pool || workers->lanes < 2 || rows < 2) {
        work(context, 0, rows);
        return;
    }
    int lanes = workers->lanes < rows ? workers->lanes : rows;
    QlcgGenRowBatch batch = { work, context, rows, lanes };
    qlcg_frame_workers_run(workers->pool, qlcg_gen_row_lane, &batch, lanes);
}

#endif
