/* 单格海岛目录与连续坡面 */
#include "systems/world/surface/surface_islands.h"
#include "core/binary.h"
#include "core/math_util.h"
#include "core/sync_util.h"
#include "systems/world/gen/gen_height.h"
#include "systems/world/data/island_atlas_data.inc"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int8_t *island_atlas;
static double island_height[256];
static void island_atlas_init(void) {
    uint8_t *raw = malloc(ISLAND_ATLAS_BYTES);
    if (!raw) return;
    if (!qlcg_inflate_raw(island_atlas_z, sizeof(island_atlas_z), raw, ISLAND_ATLAS_BYTES)) {
        free(raw);
        return;
    }
    uint8_t prev = 0;
    for (unsigned i = 0; i < ISLAND_ATLAS_BYTES; i++) {
        prev = (uint8_t)(prev + raw[i]);
        raw[i] = prev;
    }
    if (qlcg_crc32(0, raw, ISLAND_ATLAS_BYTES) != ISLAND_ATLAS_CRC) {
        free(raw);
        return;
    }
    for (int value=INT8_MIN;value<=INT8_MAX;value++) {
        double v=(double)value/127.0;
        island_height[(uint8_t)value]=(v<0.0?-1.0:1.0)*v*v*300.0;
    }
    island_atlas = (int8_t *)raw;
}
static QlcgOnce island_atlas_once = QLCG_ONCE_INIT;
static bool ensure_island_atlas(void) {
    qlcg_once(&island_atlas_once, island_atlas_init);
    return island_atlas != NULL;
}

static const double ISLAND_PI = 3.14159265358979323846;

typedef struct {
    int    cell, variant;
    double wx, wz, sine, cosine, span, peak, delta;
} IslandEntry;

typedef struct { int cell, entry; } IslandRef;

struct IslandCatalog {
    IslandEntry *items;
    int          count;
    IslandRef   *refs;
    int          refs_count;
};

/* 与 base hash 同位运算 */
static uint32_t hash_u32(uint32_t v) {
    v = (v ^ (v >> 16)) * 0x7feb352du;
    v = (v ^ (v >> 15)) * 0x846ca68bu;
    return v ^ (v >> 16);
}

/* 经度短弧：|dx|<C 等价双取模，避开 fmod */
static double wrap_short(double dx, double C) {
    if (dx > C * .5) dx -= C;
    else if (dx < -C * .5) dx += C;
    return dx;
}

/* 末行越界返回 -1，经度取模 */
static int cell_at(const MacroWorld *w, int x, int y) {
    if (y < 0 || y >= w->rows) return -1;
    int columns = w->columns;
    return y * columns + ((x % columns) + columns) % columns;
}

/* 有符号平方根 8 位量化反解 */
static double decode_byte(int8_t raw) {
    return island_height[(uint8_t)raw];
}

/* 模板保形插值，近岸渐退 */
static double template_height(int variant, double u, double v) {
    if (u < 0.0 || v < 0.0 || u > 1.0 || v > 1.0 || !ensure_island_atlas()) return NAN;
    const int side = ISLAND_ATLAS_SIDE, last = side - 1;
    double x = u * last, z = v * last;
    int ix = (int)floor(x), iz = (int)floor(z);
    if (ix > last - 1) ix = last - 1;
    if (iz > last - 1) iz = last - 1;
    double tx = x - ix, tz = z - iz;
    const int8_t *g = island_atlas + (size_t)variant * side * side + (size_t)iz * side + ix;
    double a0=decode_byte(g[0]),a1=decode_byte(g[1]);
    double b0=decode_byte(g[side]),b1=decode_byte(g[side+1]);
    double a = a0 + (a1 - a0) * tx;
    double b = b0 + (b1 - b0) * tx;
    double linear = a + (b - a) * tz;
    if (linear <= 2.0) return linear;
    double samples[4][4];
    const int8_t *atlas = island_atlas + (size_t)variant * side * side;
    for (int row = 0; row < 4; row++) {
        int rz = qlcg_clampi(iz + row - 1, 0, last);
        for (int col = 0; col < 4; col++) {
            int rx = qlcg_clampi(ix + col - 1, 0, last);
            samples[row][col] = decode_byte(atlas[(size_t)rz * side + rx]);
        }
    }
    double cubic = qlcg_monotone_bicubic(samples, tx, tz);
    double weight = qlcg_smooth01d((fmin(linear, cubic) - 2.0) / 10.0);
    return linear + (cubic - linear) * weight;
}

/* 峰高包络（对齐 coast-scale.mjs） */
static double island_relief_peak(const MacroWorld *w, const MacroIsland *island,
                                 double scale, double cap, double activity) {
    double original = fmax(1.0, (double)w->height[island->cell]);
    double seed_height = qlcg_clampd(original / (160.0 * scale), 0.0, 1.0);
    double uplift = qlcg_clampd((double)w->uplift[island->cell], 0.0, 1.0);
    double fraction = .01 + .035 * seed_height +
        activity * (.04 + .16 * uplift) * (.35 + .65 * seed_height);
    return fmin(cap * .3, fmax(original, cap * fraction));
}

/* 孤立深海单格岛判据：八邻全海、三乘三无湖无主河 */
static int island_eligible(const MacroWorld *w, const MacroIsland *island) {
    int columns = w->columns, col = island->cell % columns, row = island->cell / columns;
    if (row < 1 || row >= w->rows - 1) return 0;
    if (cos((((double)row + .5) / w->rows - .5) * ISLAND_PI) < 0.2) return 0;
    if (!(w->height[island->cell] > 0.0f) || w->water[island->cell] != 0) return 0;
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        int i = cell_at(w, col + dx, row + dz);
        if (i < 0) return 0;
        if (w->water[i] == 2) return 0;
        if (w->main_river_width && w->main_river_width[i] > 0.0f) return 0;
        if ((dx || dz) && (w->height[i] >= 0.0f || w->water[i] != 1)) return 0;
    }
    return 1;
}

static int compare_island_refs(const void *left, const void *right) {
    const IslandRef *a=left,*b=right;
    if (a->cell!=b->cell) return (a->cell>b->cell)-(a->cell<b->cell);
    return (a->entry>b->entry)-(a->entry<b->entry);
}

static struct IslandCatalog *build_catalog(const MacroWorld *w) {
    struct IslandCatalog *c = (struct IslandCatalog *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    size_t n = (size_t)w->macro_island_count;
    c->items = (IslandEntry *)calloc(n ? n : 1, sizeof(*c->items));
    c->refs = (IslandRef *)calloc(n ? n * 9 : 1, sizeof(*c->refs));
    if (!c->items || !c->refs) { free(c->items); free(c->refs); free(c); return NULL; }
    double C = (double)w->circumference, span = C / (double)w->columns;
    double scale = w->height_scale > 0.0f ? (double)w->height_scale : 1.0;
    double cap=(double)qlcg_terrain_height_cap(&w->opt);
    double activity=pow(qlcg_clampd((double)w->opt.tectonic_activity,0.0,9.0)/9.0,1.504);
    for (int k = 0; k < w->macro_island_count; k++) {
        const MacroIsland *src = &w->macro_islands[k];
        if (!island_eligible(w, src)) continue;
        int col = src->cell % w->columns, row = src->cell / w->columns;
        uint32_t seed = hash_u32(w->opt.seed ^ (uint32_t)((src->cell + 1) * 374761393));
        double angle = (double)hash_u32(seed ^ 0x726f7461u) / 4294967296.0 * 2.0 * ISLAND_PI;
        IslandEntry *e = &c->items[c->count++];
        e->cell = src->cell;
        e->variant = (int)(seed % (uint32_t)ISLAND_ATLAS_COUNT);
        e->span = span;
        e->wx = ((double)col + .5) * span - C * .5;
        e->wz = ((double)row + .5) * span - C * qlcg_world_z_offset(w);
        e->sine = sin(angle);
        e->cosine = cos(angle);
        e->peak = island_relief_peak(w, src, scale, cap, activity);
        e->delta = (double)w->height[src->cell] - (double)src->base_height * scale;
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
            int cell = cell_at(w, col + dx, row + dz);
            if (cell < 0) continue;
            c->refs[c->refs_count++] = (IslandRef){cell, c->count - 1};
        }
    }
    /* 同格保留目录次序 */
    qsort(c->refs,(size_t)c->refs_count,sizeof(*c->refs),compare_island_refs);
    return c;
}

static const struct IslandCatalog *catalog_at(const MacroWorld *w) {
    MacroWorld *mutable_w = (MacroWorld *)w;
    if (w->island_catalog) return w->island_catalog;
    if (!w->islands_ready || !w->macro_islands || w->macro_island_count <= 0) return NULL;
    mutable_w->island_catalog = build_catalog(w);
    return mutable_w->island_catalog;
}

static int first_ref(const struct IslandCatalog *c, int cell) {
    int lo = 0, hi = c->refs_count;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (c->refs[mid].cell < cell) lo = mid + 1; else hi = mid;
    }
    return lo;
}

bool qlcg_island_coast(const MacroWorld *w, double wx, double wz,
                       double natural, double *out_height) {
    const struct IslandCatalog *c = catalog_at(w);
    if (!c || !c->refs_count) return false;
    double C = (double)w->circumference, span = C / (double)w->columns;
    int x = (int)floor((wx / C + .5) * w->columns);
    int y = (int)floor((wz / C + qlcg_world_z_offset(w)) * w->columns);
    int cell = cell_at(w, x, y);
    if (cell < 0) return false;
    for (int r = first_ref(c, cell); r < c->refs_count && c->refs[r].cell == cell; r++) {
        const IslandEntry *island = &c->items[c->refs[r].entry];
        double dx = wx - island->wx;
        dx = wrap_short(dx, C);
        double dz = wz - island->wz;
        if (fabs(dx) >= span || fabs(dz) >= span) continue;
        double weight = (1.0 - fabs(dx) / span) * (1.0 - fabs(dz) / span);
        double restored = natural - island->delta * weight;
        double physical = span * .92;
        double u = .5 + (dx * island->cosine + dz * island->sine) / physical;
        double v = .5 + (-dx * island->sine + dz * island->cosine) / physical;
        double h = template_height(island->variant, u, v);
        double height = restored;
        if (!isnan(h)) {
            double scale = island->peak / island_atlas_peaks[island->variant];
            double target = fmax(-3000.0, h * scale);
            double blend = h >= 0.0 ? 1.0 : 1.0 - qlcg_smooth01d((-h - 12.0) / 60.0);
            height = restored + (target - restored) * blend;
        }
        if (out_height) *out_height = height;
        return true;
    }
    return false;
}

bool qlcg_island_at(const MacroWorld *w, double wx, double wz) {
    const struct IslandCatalog *c = catalog_at(w);
    if (!c || !c->refs_count) return false;
    double C = (double)w->circumference, span = C / (double)w->columns;
    int cell = cell_at(w, (int)floor((wx / C + .5) * w->columns),
                          (int)floor((wz / C + qlcg_world_z_offset(w)) * w->columns));
    if (cell < 0) return false;
    for (int r = first_ref(c, cell); r < c->refs_count && c->refs[r].cell == cell; r++) {
        const IslandEntry *island = &c->items[c->refs[r].entry];
        double dx = wx - island->wx;
        dx = wrap_short(dx, C);
        if (fabs(dx) < span && fabs(wz - island->wz) < span) return true;
    }
    return false;
}

int qlcg_island_list(const MacroWorld *w, IslandSummary *out, int capacity) {
    const struct IslandCatalog *c = catalog_at(w);
    if (!c) return 0;
    int n = 0;
    for (int k = 0; k < c->count && n < capacity; k++) {
        const IslandEntry *e = &c->items[k];
        out[n++] = (IslandSummary){e->cell, e->variant, (float)e->wx, (float)e->wz,
                                   (float)e->peak, (float)e->span};
    }
    return c->count;
}

void qlcg_islands_free(MacroWorld *w) {
    if (!w || !w->island_catalog) return;
    free(w->island_catalog->items);
    free(w->island_catalog->refs);
    free(w->island_catalog);
    w->island_catalog = NULL;
}
