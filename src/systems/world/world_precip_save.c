/* RAIN1–3 量化降水尾段 */
#include "world_precip_save.h"
#include "precip.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_PRECIP_COLUMNS=4096 };

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t get_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t quant(float v) {
    float q = v * PRECIP_SAVE_SCALE;
    if (q < 0.0f) q = 0.0f;
    if (q > 65535.0f) q = 65535.0f;
    return (uint16_t)lrintf(q);
}

/* 有效文件尾：limit>0 取槽尾，否则文件末 */
static bool precip_dims_valid(int cols, int rows, uint64_t *out_cells) {
    if (cols <= 0 || rows <= 0 || cols > MAX_PRECIP_COLUMNS || rows > 4096) return false;
    uint64_t cells = (uint64_t)(uint32_t)cols * (uint64_t)(uint32_t)rows;
    if (cells == 0 || cells > 4u * 1024u * 1024u) return false;
    *out_cells = cells;
    return true;
}

/* 1 有效，-1 损坏 */
static int parse_header(const uint8_t raw[PRECIP_SAVE_HEADER_BYTES], size_t total,
                        int *day, int *cols, int *rows,
                        uint32_t *seed, uint32_t *payload, uint32_t *checksum, uint32_t *raw_size) {
    if (raw[0] != 'R' || raw[1] != 'A' || raw[2] != 'I' || raw[3] != 'N') return -1;
    if (get_u32(raw+4)!=PRECIP_SAVE_VERSION) return -1;
    *payload = get_u32(raw + 8);
    *day = (int)get_u32(raw + 12);
    *cols = (int)get_u32(raw + 16);
    *rows = (int)get_u32(raw + 20);
    *seed = get_u32(raw + 24);
    uint32_t scale = get_u32(raw + 28);
    *checksum = get_u32(raw + 32);
    *raw_size = get_u32(raw + 36);
    if (scale != (uint32_t)PRECIP_SAVE_SCALE) return -1;
    uint64_t cells = 0;
    if (!precip_dims_valid(*cols, *rows, &cells)) return -1;
    uint64_t expected_raw=cells*4u+(cells+7u)/8u;
    if ((uint64_t)*raw_size!=expected_raw || !*payload) return -1;
    if ((uint64_t)total != (uint64_t)PRECIP_SAVE_HEADER_BYTES + *payload) return -1;
    return 1;
}

static void fill_header(uint8_t raw[PRECIP_SAVE_HEADER_BYTES], uint32_t payload,
                        const PrecipField *f, uint32_t checksum, uint32_t extra) {
    memset(raw, 0, PRECIP_SAVE_HEADER_BYTES);
    raw[0] = 'R'; raw[1] = 'A'; raw[2] = 'I'; raw[3] = 'N';
    put_u32(raw + 4, PRECIP_SAVE_VERSION);
    put_u32(raw + 8, payload);
    put_u32(raw + 12, (uint32_t)f->day);
    put_u32(raw + 16, (uint32_t)f->columns);
    put_u32(raw + 20, (uint32_t)f->rows);
    put_u32(raw + 24, f->seed);
    put_u32(raw + 28, (uint32_t)PRECIP_SAVE_SCALE);
    put_u32(raw + 32, checksum);
    put_u32(raw + 36, extra);
}

static uint16_t predict(uint16_t left, uint16_t above, uint16_t diagonal) {
    uint16_t low=left<above?left:above, high=left>above?left:above;
    if (diagonal>=high) return low;
    if (diagonal<=low) return high;
    return (uint16_t)(left+above-diagonal);
}

static void pack_lane(uint8_t *low,uint8_t *high,const float *values,int cols,int rows) {
    uint16_t prior[MAX_PRECIP_COLUMNS]={0};
    size_t i=0;
    for (int y=0;y<rows;y++) {
        uint16_t left=0,diagonal=0;
        for (int x=0;x<cols;x++,i++) {
            uint16_t value=quant(values[i]), above=prior[x];
            uint16_t delta=(uint16_t)(value-predict(left,above,diagonal));
            uint16_t code=(uint16_t)(((uint32_t)delta<<1) ^ (0u-(delta>>15)));
            low[i]=(uint8_t)code; high[i]=(uint8_t)(code>>8);
            prior[x]=left=value; diagonal=above;
        }
    }
}

static void unpack_lane(float *values,const uint8_t *low,const uint8_t *high,int cols,int rows) {
    uint16_t prior[MAX_PRECIP_COLUMNS]={0};
    size_t i=0;
    for (int y=0;y<rows;y++) {
        uint16_t left=0,diagonal=0;
        for (int x=0;x<cols;x++,i++) {
            uint16_t code=(uint16_t)((uint16_t)low[i] | (uint16_t)high[i]<<8);
            uint16_t delta=(uint16_t)((code>>1) ^ (0u-(code&1u))), above=prior[x];
            uint16_t value=(uint16_t)(predict(left,above,diagonal)+delta);
            values[i]=(float)value/PRECIP_SAVE_SCALE;
            prior[x]=left=value; diagonal=above;
        }
    }
}

bool qlcg_precip_encode_compact(const MacroWorld *world, uint8_t **out_buf, size_t *out_size) {
    if (!out_buf || !out_size) return false;
    *out_buf = NULL; *out_size = 0;
    if (!world || !world->precip || !world->precip->ready) return true;
    qlcg_precip_flush_partial((MacroWorld *)world);
    const PrecipField *f = world->precip;
    uint64_t cell_count;
    if (!precip_dims_valid(f->columns,f->rows,&cell_count) || cell_count!=(uint64_t)f->cell_count) return false;
    size_t cells=(size_t)cell_count;
    size_t packed_bytes = cells * 4u + (cells + 7u) / 8u;
    uint8_t *packed = (uint8_t *)calloc(packed_bytes ? packed_bytes : 1u, 1u);
    if (!packed) return false;
    uint8_t *w_lo = packed, *w_hi = packed + cells;
    uint8_t *r_lo = packed + cells * 2u, *r_hi = packed + cells * 3u;
    uint8_t *p_bits = packed + cells * 4u;
    pack_lane(w_lo,w_hi,f->water,f->columns,f->rows);
    pack_lane(r_lo,r_hi,f->rain,f->columns,f->rows);
    for (size_t i=0;i<cells;i++) if (f->phase[i]) p_bits[i>>3]|=(uint8_t)(1u<<(i&7u));
    uint32_t checksum = qlcg_crc32(0, packed, packed_bytes);
    size_t max_comp = qlcg_lz4_bound(packed_bytes);
    uint8_t *out = (uint8_t *)malloc(PRECIP_SAVE_HEADER_BYTES + max_comp);
    if (!out) { free(packed); return false; }
    size_t comp_size = qlcg_lz4_compress(packed, packed_bytes, out + PRECIP_SAVE_HEADER_BYTES, max_comp);
    free(packed);
    if (!comp_size || comp_size > UINT32_MAX) { free(out); return false; }
    fill_header(out, (uint32_t)comp_size, f, checksum, (uint32_t)packed_bytes);
    *out_buf = out; *out_size = PRECIP_SAVE_HEADER_BYTES + comp_size;
    return true;
}

static bool adopt_precip_data(int day, int cols, int rows, uint32_t seed,
                              const uint8_t *payload, size_t payload_bytes, uint32_t checksum,
                              uint32_t raw_size, MacroWorld *world, const WorldCreatorOptions *opt) {
    uint8_t *unpacked=malloc(raw_size);
    if (!unpacked) return false;
    if (!qlcg_lz4_decompress(payload,payload_bytes,unpacked,raw_size) ||
        qlcg_crc32(0,unpacked,raw_size)!=checksum) {free(unpacked);return false;}
    const uint8_t *src=unpacked;
    int expected_cols = world ? world->columns : opt->columns;
    int expected_rows = world ? world->rows : opt->columns / (opt->map_mode == WORLD_MAP_INFINITE ? 1 : 2);
    if (cols != expected_cols || rows != expected_rows || seed != opt->seed) {
        free(unpacked);
        return false;
    }
    size_t cells = (size_t)cols * (size_t)rows;
    if (!world) { free(unpacked); return true; }
    if (!world->precip) world->precip = qlcg_precip_create(world);
    if (!world->precip) { free(unpacked); return false; }
    float *water = (float *)malloc(cells * sizeof(float));
    float *rain = (float *)malloc(cells * sizeof(float));
    uint8_t *phase = (uint8_t *)malloc(cells);
    if (!water || !rain || !phase) {
        free(water); free(rain); free(phase); free(unpacked);
        return false;
    }
        const uint8_t *w_lo = src, *w_hi = src + cells;
        const uint8_t *r_lo = src + cells * 2u, *r_hi = src + cells * 3u;
        const uint8_t *p_bits = src + cells * 4u;
        unpack_lane(water,w_lo,w_hi,cols,rows);
        unpack_lane(rain,r_lo,r_hi,cols,rows);
        for (size_t i=0;i<cells;i++) phase[i]=(p_bits[i>>3]>>(i&7u))&1u;
    bool ok = qlcg_precip_adopt(world->precip, day, water, rain, phase);
    free(water); free(rain); free(phase); free(unpacked);
    return ok;
}

bool qlcg_precip_read_strict_mem(const uint8_t *data, size_t size, MacroWorld *world, const WorldCreatorOptions *opt) {
    if (!opt) return false;
    if (size == 0) return true;
    if (!data || size < PRECIP_SAVE_HEADER_BYTES) return false;
    uint32_t seed = 0, payload = 0, checksum = 0, raw_size = 0;
    int day = 0, cols = 0, rows = 0;
    if (parse_header(data, size, &day, &cols, &rows, &seed, &payload, &checksum, &raw_size) != 1) return false;
    return adopt_precip_data(day, cols, rows, seed, data + PRECIP_SAVE_HEADER_BYTES, payload, checksum, raw_size, world, opt);
}
