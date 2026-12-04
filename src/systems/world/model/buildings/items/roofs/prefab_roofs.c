#include "roof_mesh.h"
#include "core/binary.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#endif

typedef struct { unsigned offset,first,count; } RoofMeshRow;
typedef struct { const char *file; const RoofMeshRow *rows; unsigned count; } RoofPack;
#include <systems/world/model/buildings/items/roofs/prefab_roof_runs.inc>

static QlcgRoofRun *roof_runs;
static void roof_runs_init(void) {
    const unsigned n = ROOF_RUNS_COUNT;
    uint8_t *planes = malloc((size_t)n * 4);
    QlcgRoofRun *out = malloc((size_t)n * sizeof(*out));
    if (!planes || !out || !qlcg_inflate_raw(roof_runs_z, sizeof(roof_runs_z), planes, (size_t)n * 4)) {
        free(planes);
        free(out);
        return;
    }
    uint16_t prev_f = 0;
    uint32_t crc = 0;
    uint8_t chunk[4096];
    unsigned chunk_pos = 0;
    for (unsigned i = 0; i < n; i++) {
        uint16_t df = (uint16_t)planes[i] | ((uint16_t)planes[n + i] << 8);
        prev_f = (uint16_t)(prev_f + df);
        uint16_t cm = (uint16_t)planes[2u * n + i] | ((uint16_t)planes[3u * n + i] << 8);
        out[i].first = prev_f;
        out[i].count_mat = cm;
        chunk[chunk_pos++] = (uint8_t)(prev_f & 0xffu);
        chunk[chunk_pos++] = (uint8_t)(prev_f >> 8);
        chunk[chunk_pos++] = (uint8_t)(cm & 0xffu);
        chunk[chunk_pos++] = (uint8_t)(cm >> 8);
        if (chunk_pos == sizeof(chunk)) {
            crc = qlcg_crc32(crc, chunk, chunk_pos);
            chunk_pos = 0;
        }
    }
    if (chunk_pos) crc = qlcg_crc32(crc, chunk, chunk_pos);
    free(planes);
    if (crc != ROOF_RUNS_CRC) { free(out); return; }
    roof_runs = out;
}
#ifdef _WIN32
static INIT_ONCE roof_runs_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK roof_runs_cb(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx;
    roof_runs_init();
    return TRUE;
}
static bool ensure_roof_runs(void) {
    InitOnceExecuteOnce(&roof_runs_once, roof_runs_cb, NULL, NULL);
    return roof_runs != NULL;
}
#else
static pthread_once_t roof_runs_once = PTHREAD_ONCE_INIT;
static bool ensure_roof_runs(void) {
    pthread_once(&roof_runs_once, roof_runs_init);
    return roof_runs != NULL;
}
#endif

void qlcg_roof_prefab_geometry(const char *file,unsigned offset,LpGeometry *mesh) {
    if(!mesh || !file || !ensure_roof_runs()) return;
    for(unsigned i=0;i<sizeof(roof_packs)/sizeof(*roof_packs);i++) {
        const RoofPack *pack=roof_packs+i;
        if(strcmp(file,pack->file)) continue;
        unsigned lo=0,hi=pack->count;
        while(lo<hi) {
            unsigned m=lo+(hi-lo)/2;
            if(pack->rows[m].offset<offset) lo=m+1;else hi=m;
        }
        if(lo<pack->count && pack->rows[lo].offset==offset) {
            const RoofMeshRow *row=pack->rows+lo;
            const QlcgRoofRun *last=roof_runs+row->first+row->count-1;
            if((unsigned)last->first+qlcg_roof_run_count(last)<=(unsigned)mesh->triangle_count) {
                mesh->roof_runs=roof_runs+row->first;mesh->roof_run_count=row->count;
            }
        }
        break;
    }
}

int qlcg_roof_prefab_material(const LpGeometry *mesh,unsigned triangle) {
    unsigned lo=0,hi=mesh?mesh->roof_run_count:0;
    while(lo<hi) {
        unsigned m=lo+(hi-lo)/2;
        const QlcgRoofRun *run=mesh->roof_runs+m;
        if(triangle<(unsigned)run->first) hi=m;
        else if(triangle>=(unsigned)run->first+qlcg_roof_run_count(run)) lo=m+1;
        else return qlcg_roof_run_material(run);
    }
    return -1;
}
