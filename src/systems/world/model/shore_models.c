#include "shore_models.h"
#include "plant_forms.h"
#include "rocks/rock_def.h"
#include "core/binary.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#endif

typedef struct {
    uint32_t xyz_off, idx_off, rgb_off, cidx_off;
    uint16_t palette_offsets[CORAL_PALETTE_COUNT];
    int triangles;
    double height, radius;
} ShoreMesh;

typedef struct {
    CoralModel model;
    ShoreMesh forms[SHORE_FORM_COUNT];
} ShoreCoral;

#include "shore_mesh_data.inc"

#define ARRAY_LEN(a) (sizeof(a)/sizeof((a)[0]))
#define SHORE_COORD_UNIT 4096.0
_Static_assert(ARRAY_LEN(corals) == CORAL_MODEL_COUNT, "coral catalog count");
_Static_assert((int)CORAL_ARCH_BASE >= (int)ROCK_CATALOG_CAPACITY && CORAL_ARCH_BASE + CORAL_MODEL_COUNT <= 256,
               "coral archetypes must fit in the prop index");

static int16_t *shore_xyz;
static uint16_t *shore_idx;
static uint8_t *shore_rgb;
static uint8_t *shore_cidx;
static RockGeometry *coral_cache;

static void shore_data_init(void) {
    size_t blob_sz = (size_t)SHORE_XYZ_COUNT * 2u + (size_t)SHORE_IDX_COUNT * 2u +
                     (size_t)SHORE_RGB_COUNT + (size_t)SHORE_CIDX_COUNT;
    uint8_t *blob = malloc(blob_sz);
    int16_t *xyz = malloc((size_t)SHORE_XYZ_COUNT * sizeof(*xyz));
    uint16_t *idx = malloc((size_t)SHORE_IDX_COUNT * sizeof(*idx));
    uint8_t *rgb = malloc(SHORE_RGB_COUNT);
    uint8_t *cidx = malloc(SHORE_CIDX_COUNT);
    if (!blob || !xyz || !idx || !rgb || !cidx ||
        !qlcg_inflate_raw(shore_blob_z, sizeof(shore_blob_z), blob, blob_sz)) {
        free(blob); free(xyz); free(idx); free(rgb); free(cidx);
        return;
    }
    uint32_t crc = 0;
    uint8_t chunk[4096];
    unsigned chunk_pos = 0;
    const uint8_t *p_xyz = blob;
    uint16_t prev = 0;
    for (unsigned i = 0; i < SHORE_XYZ_COUNT; i++) {
        uint16_t d = (uint16_t)p_xyz[i] | ((uint16_t)p_xyz[SHORE_XYZ_COUNT + i] << 8);
        prev = (uint16_t)(prev + d);
        xyz[i] = prev <= 32767u ? (int16_t)prev : (int16_t)(-1 - (int)(65535u - prev));
        chunk[chunk_pos++] = (uint8_t)(prev & 0xffu);
        chunk[chunk_pos++] = (uint8_t)(prev >> 8);
        if (chunk_pos == sizeof(chunk)) { crc = qlcg_crc32(crc, chunk, chunk_pos); chunk_pos = 0; }
    }
    const uint8_t *p_idx = p_xyz + (size_t)SHORE_XYZ_COUNT * 2u;
    prev = 0;
    for (unsigned i = 0; i < SHORE_IDX_COUNT; i++) {
        uint16_t d = (uint16_t)p_idx[i] | ((uint16_t)p_idx[SHORE_IDX_COUNT + i] << 8);
        prev = (uint16_t)(prev + d);
        idx[i] = prev;
        chunk[chunk_pos++] = (uint8_t)(prev & 0xffu);
        chunk[chunk_pos++] = (uint8_t)(prev >> 8);
        if (chunk_pos == sizeof(chunk)) { crc = qlcg_crc32(crc, chunk, chunk_pos); chunk_pos = 0; }
    }
    if (chunk_pos) crc = qlcg_crc32(crc, chunk, chunk_pos);
    const uint8_t *p_rgb = p_idx + (size_t)SHORE_IDX_COUNT * 2u;
    const uint8_t *p_cidx = p_rgb + SHORE_RGB_COUNT;
    memcpy(rgb, p_rgb, SHORE_RGB_COUNT);
    memcpy(cidx, p_cidx, SHORE_CIDX_COUNT);
    crc = qlcg_crc32(crc, rgb, SHORE_RGB_COUNT);
    crc = qlcg_crc32(crc, cidx, SHORE_CIDX_COUNT);
    free(blob);
    if (crc != SHORE_BLOB_CRC) {
        free(xyz); free(idx); free(rgb); free(cidx);
        return;
    }
    shore_xyz = xyz; shore_idx = idx; shore_rgb = rgb; shore_cidx = cidx;
}
#ifdef _WIN32
static INIT_ONCE shore_data_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK shore_data_cb(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx;
    shore_data_init();
    return TRUE;
}
static bool ensure_shore_data(void) {
    InitOnceExecuteOnce(&shore_data_once, shore_data_cb, NULL, NULL);
    return shore_xyz != NULL;
}
#else
static pthread_once_t shore_data_once = PTHREAD_ONCE_INIT;
static bool ensure_shore_data(void) {
    pthread_once(&shore_data_once, shore_data_init);
    return shore_xyz != NULL;
}
#endif

int qlcg_shore_model_form(int plant_form) {
    if (plant_form == VEG_FORM_SIMPLE) return SHORE_SIMPLE;
    return qlcg_plant_model_variant(plant_form);
}

static void face_xyz(const ShoreMesh *mesh, int face, double p[3][3]) {
    const int16_t *xyz = shore_xyz + mesh->xyz_off;
    const uint16_t *indices = shore_idx + mesh->idx_off;
    for (int j = 0; j < 3; j++)
        for (int k = 0; k < 3; k++)
            p[j][k] = xyz[indices[face*3+j]*3+k] / SHORE_COORD_UNIT;
}

const CoralModel *qlcg_coral_model(int index) {
    return (unsigned)index < CORAL_MODEL_COUNT ? &corals[index].model : NULL;
}

int qlcg_coral_index(int archetype) {
    return archetype >= CORAL_ARCH_BASE && archetype < CORAL_ARCH_BASE + CORAL_MODEL_COUNT
        ? archetype - CORAL_ARCH_BASE : -1;
}

float qlcg_coral_height(int index) {
    return (unsigned)index < CORAL_MODEL_COUNT ? (float)corals[index].forms[SHORE_BASE].height : 0.0f;
}

const RockGeometry *qlcg_coral_geometry(int index, int form, int palette) {
    if (!qlcg_coral_model(index) || (unsigned)form >= SHORE_FORM_COUNT || (unsigned)palette >= CORAL_PALETTE_COUNT)
        return NULL;
    if (!ensure_shore_data()) return NULL;
    if (!coral_cache) {
        coral_cache = calloc((size_t)CORAL_MODEL_COUNT * SHORE_FORM_COUNT * CORAL_PALETTE_COUNT, sizeof(*coral_cache));
        if (!coral_cache) return NULL;
    }
    RockGeometry *geometry = coral_cache + ((index * SHORE_FORM_COUNT + form) * CORAL_PALETTE_COUNT + palette);
    if (geometry->triangle_count) return geometry;
    const ShoreMesh *mesh = &corals[index].forms[form];
    const uint8_t *colors = shore_rgb + mesh->rgb_off + 3*mesh->palette_offsets[palette];
    const uint8_t *color_indices = shore_cidx + mesh->cidx_off + mesh->triangles*palette;
    RockBuilder builder;
    qlcg_rock_builder_init(&builder, NULL);
    for (int i = 0; i < mesh->triangles; i++) {
        double p[3][3];
        face_xyz(mesh, i, p);
        const uint8_t *rgb = colors + 3*color_indices[i];
        qlcg_rock_push(&builder, p[0], 3, qlcg_lp_rgb(rgb[0],rgb[1],rgb[2]), ROCK_MAT_SOLID, 1);
    }
    qlcg_rock_build(&builder, geometry);
    qlcg_rock_builder_free(&builder);
    if (geometry->triangle_count == mesh->triangles) {
        geometry->radius = mesh->radius;
        return geometry;
    }
    qlcg_rock_geometry_free(geometry);
    return NULL;
}

void qlcg_coral_shutdown(void) {
    if (!coral_cache) return;
    for (int i = 0; i < CORAL_MODEL_COUNT * SHORE_FORM_COUNT * CORAL_PALETTE_COUNT; i++)
        qlcg_rock_geometry_free(coral_cache + i);
    free(coral_cache);
    coral_cache = NULL;
}
