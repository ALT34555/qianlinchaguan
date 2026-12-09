#include "math_util.h"
#include <limits.h>
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>

/* Mulberry32 确定性随机数 */
float qlcg_rand01(uint32_t *state) {
    return (float)(qlcg_mulberry32_next(state) >> 8) * (1.0f / 16777216.0f);
}

/* 32位整数混淆哈希 */
uint32_t qlcg_hash_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

/* 字符串种子稳定哈希（对齐 base） */
uint32_t qlcg_hash_str(const char *str) {
    if (!str || !*str) return 20261027u;
    char *end = NULL;
    long long val = strtoll(str, &end, 10);
    if (end && *end == '\0') return (uint32_t)val;
    uint32_t h = qlcg_fnv1a_str(QLCG_FNV1A_OFFSET, str);
    return h ? h : 1u;
}

/* 二维格点哈希转 [0,1) 浮点 */
float qlcg_hash2(int x, int z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

static inline float hash3_f(int x, int y, int z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u +
                 (uint32_t)z * 2147483647u + seed * 1664525u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0x00FFFFFFu) * (2.0f / 16777215.0f) - 1.0f;
}

/* 三维连续平滑值噪声 */
float qlcg_noise3(float x, float y, float z, uint32_t seed) {
    int ix = (int)floorf(x);
    int iy = (int)floorf(y);
    int iz = (int)floorf(z);
    float fx = x - (float)ix;
    float fy = y - (float)iy;
    float fz = z - (float)iz;
    float u = fx * fx * (3.0f - 2.0f * fx);
    float v = fy * fy * (3.0f - 2.0f * fy);
    float w = fz * fz * (3.0f - 2.0f * fz);

    float n000 = hash3_f(ix,     iy,     iz,     seed);
    float n100 = hash3_f(ix + 1, iy,     iz,     seed);
    float n010 = hash3_f(ix,     iy + 1, iz,     seed);
    float n110 = hash3_f(ix + 1, iy + 1, iz,     seed);
    float n001 = hash3_f(ix,     iy,     iz + 1, seed);
    float n101 = hash3_f(ix + 1, iy,     iz + 1, seed);
    float n011 = hash3_f(ix,     iy + 1, iz + 1, seed);
    float n111 = hash3_f(ix + 1, iy + 1, iz + 1, seed);

    float nx00 = qlcg_mixf(n000, n100, u);
    float nx10 = qlcg_mixf(n010, n110, u);
    float nx01 = qlcg_mixf(n001, n101, u);
    float nx11 = qlcg_mixf(n011, n111, u);
    return qlcg_mixf(qlcg_mixf(nx00, nx10, v), qlcg_mixf(nx01, nx11, v), w);
}

/* 三维分形布朗运动噪声 */
float qlcg_fbm3(float x, float y, float z, uint32_t seed, int octaves) {
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * qlcg_noise3(x * freq, y * freq, z * freq, seed + (uint32_t)i * 101u);
        norm += amp;
        freq *= 2.02f;
        amp *= 0.5f;
    }
    return norm > 0.0f ? (sum / norm) : 0.0f;
}

/* 高精度毫秒计时器 */
double qlcg_now_ms(void) { return qlcg_platform_now_ms(); }

void qlcg_mat4_identity(float m[16]) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

void qlcg_mat4_perspective(float m[16], float fovy_rad, float aspect, float zn, float zf) {
    float f = 1.0f / tanf(fovy_rad * 0.5f);
    memset(m, 0, 16 * sizeof(float));
    m[0]  = f / (aspect > 0.01f ? aspect : 1.0f);
    m[5]  = f;
    m[10] = (zf + zn) / (zn - zf);
    m[11] = -1.0f;
    m[14] = (2.0f * zf * zn) / (zn - zf);
}

void qlcg_mat4_look_dir(float m[16], const float eye[3], float yaw, float pitch) {
    float cy = cosf(yaw), sy = sinf(yaw);
    float cp = cosf(pitch), sp = sinf(pitch);
    float fx = sy * cp, fy = sp, fz = -cy * cp;
    float rx = cy, ry = 0.0f, rz = sy;
    float ux = ry * fz - rz * fy;
    float uy = rz * fx - rx * fz;
    float uz = rx * fy - ry * fx;

    m[0] = rx;  m[4] = ry;  m[8]  = rz;  m[12] = -(rx * eye[0] + ry * eye[1] + rz * eye[2]);
    m[1] = ux;  m[5] = uy;  m[9]  = uz;  m[13] = -(ux * eye[0] + uy * eye[1] + uz * eye[2]);
    m[2] = -fx; m[6] = -fy; m[10] = -fz; m[14] =  (fx * eye[0] + fy * eye[1] + fz * eye[2]);
    m[3] = 0;   m[7] = 0;   m[11] = 0;   m[15] = 1.0f;
}

void qlcg_mat4_mul(const float a[16], const float b[16], float out[16]) {
    float r[16];
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r[c * 4 + row] =
                a[0 * 4 + row] * b[c * 4 + 0] +
                a[1 * 4 + row] * b[c * 4 + 1] +
                a[2 * 4 + row] * b[c * 4 + 2] +
                a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    memcpy(out, r, sizeof(r));
}

bool qlcg_heap_init(MinHeap *h, int cap) {
    cap = cap > 16 ? cap : 16;
    *h = (MinHeap){0};
    if ((size_t)cap > SIZE_MAX / sizeof(*h->entries)) return false;
    h->entries = malloc((size_t)cap * sizeof(*h->entries));
    if (!h->entries) return false;
    h->cap = cap;
    return true;
}

void qlcg_heap_free(MinHeap *h) {
    free(h->entries);
    *h = (MinHeap){0};
}

bool qlcg_heap_push(MinHeap *h, int32_t node, float key) {
    if (h->size >= h->cap) {
        if (!h->cap || h->cap > INT_MAX / 2) return false;
        int cap = h->cap * 2;
        if ((size_t)cap > SIZE_MAX / sizeof(*h->entries)) return false;
        MinHeapEntry *entries = realloc(h->entries,(size_t)cap * sizeof(*entries));
        if (!entries) return false;
        h->entries = entries;
        h->cap = cap;
    }
    MinHeapEntry *entries = h->entries;
    int i = h->size++;
    while (i > 0) {
        int p = (i - 1) >> 1;
        if (entries[p].key < key || (entries[p].key == key && entries[p].node <= node)) break;
        entries[i] = entries[p];
        i = p;
    }
    entries[i] = (MinHeapEntry){key,node};
    return true;
}

bool qlcg_heap_pop(MinHeap *h, int32_t *out_node, float *out_key) {
    if (h->size <= 0) return false;
    MinHeapEntry *entries = h->entries;
    *out_node = entries[0].node;
    *out_key  = entries[0].key;
    int last = --h->size;
    if (last > 0) {
        MinHeapEntry tail = entries[last];
        int i = 0;
        while (i < last / 2) {
            int l = (i << 1) + 1;
            int r = l + 1;
            int c = (r < last && (entries[r].key < entries[l].key ||
                     (entries[r].key == entries[l].key && entries[r].node < entries[l].node))) ? r : l;
            if (tail.key < entries[c].key || (tail.key == entries[c].key && tail.node <= entries[c].node)) break;
            entries[i] = entries[c];
            i = c;
        }
        entries[i] = tail;
    }
    return true;
}
