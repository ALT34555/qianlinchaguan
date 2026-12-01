#ifndef QLCG_HYDROLOGY_CAVE_SOURCE_H
#define QLCG_HYDROLOGY_CAVE_SOURCE_H

#include <stdbool.h>
#include <stdint.h>

enum { CAVE_OUTFLOW_NONE, CAVE_OUTFLOW_STREAM, CAVE_OUTFLOW_STEP, CAVE_OUTFLOW_FALL };
enum { CAVE_OUTFLOW_SURVEY_M = 12 };

typedef struct {
    int ix, iz, portal, form, generated;
    uint32_t cave_id;
    float ax, ay, az, bx, by, bz;
    float half_width, depth, head, finish;
} CaveSourceOrigin;

struct MacroWorld;
struct SourceRiverNetwork;

bool qlcg_cave_source_candidate(const struct MacroWorld *w, int cell);
bool qlcg_cave_source_plan(const struct MacroWorld *w, struct SourceRiverNetwork *network);

#endif
