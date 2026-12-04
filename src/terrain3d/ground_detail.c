/* 地表与洞内的周期材质，启动时烘焙 */
#include "ground_detail.h"
#include "../core/math_util.h"
#include <math.h>
#include <stdlib.h>

/* 材质基色：冰封/寒带/温带/亚热/热带 */
static const float BAND_GRASS[QLCG_GROUND_BAND_N][3] = {
    { 138, 146, 126 }, { 129, 145, 118 }, { 120, 140, 93 }, { 120, 142, 87 }, { 138, 153, 89 }
};
static const float BAND_SOIL[QLCG_GROUND_BAND_N][3] = {
    { 172, 171, 150 }, { 165, 163, 148 }, { 150, 128, 96 }, { 158, 132, 94 }, { 146, 104, 74 }
};
static const float BAND_GRAVEL[QLCG_GROUND_BAND_N][3] = {
    { 156, 158, 152 }, { 150, 149, 141 }, { 139, 134, 130 }, { 148, 138, 120 }, { 152, 134, 112 }
};

static float ss(float a, float b, float v) {
    float t = qlcg_clampf((v - a) / ((b - a) != 0.0f ? (b - a) : 1.0f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* 周期哈希：格点对 n 取模，纹理首尾相接 */
static float phash(int x, int z, int n, uint32_t s) {
    int m = ((x % n) + n) % n;
    int q = ((z % n) + n) % n;
    uint32_t h = (uint32_t)m * 73856093u ^ (uint32_t)q * 19349663u ^ s;
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return (float)((double)(h ^ (h >> 16)) / 2147483648.0) - 1.0f;
}

static float pnoise(float x, float z, int n, uint32_t s) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float tx = x - (float)ix, tz = z - (float)iz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    float a = phash(ix, iz, n, s),     b = phash(ix + 1, iz, n, s);
    float c = phash(ix, iz + 1, n, s), d = phash(ix + 1, iz + 1, n, s);
    float x0 = a + (b - a) * tx, x1 = c + (d - c) * tx;
    return x0 + (x1 - x0) * tz;
}

static void ground_tex_sample(float wx, float wz, uint32_t seed,
                              float *out_soil, float *out_stone, float *out_k) {
    const float span = QLCG_GROUND_TEX_SPAN;
    wx -= floorf(wx / span) * span;
    wz -= floorf(wz / span) * span;
    float n32 = pnoise(wx / 32.0f, wz / 32.0f, 8, seed ^ 0x11u);
    float n8  = pnoise(wx / 8.0f,  wz / 8.0f,  32, seed ^ 0x22u);
    /* 细纹错开格网方向，保持整图周期 */
    float x = wx + 1.10f * n8 + 0.65f * n32;
    float z = wz - 0.73f * n8 + 1.03f * n32;
    float n2 = pnoise((4.0f * x + 3.0f * z) * (26.0f / span),
                      (4.0f * z - 3.0f * x) * (26.0f / span), 26, seed ^ 0x33u);
    float n05 = pnoise((4.0f * x - 3.0f * z) * (102.0f / span),
                       (4.0f * z + 3.0f * x) * (102.0f / span), 102, seed ^ 0x44u);

    float soil_base = qlcg_clampf(0.35f + n32 * 0.25f + n8 * 0.15f, 0.0f, 1.0f);
    float patch = ss(-0.13f, 0.46f, n8 * 0.66f + n32 * 0.34f);
    float tuft = ss(-0.25f, 0.30f, n2 * 0.68f + n05 * 0.42f);
    float stone = ss(0.13f, 0.46f, n05 + soil_base * 0.22f) *
                  (0.35f + 0.45f * soil_base) * (0.48f + 0.52f * patch);
    *out_soil = soil_base;
    *out_stone = stone;
    *out_k = 1.008f + (0.23f + 0.77f * patch) * (n05 * 0.095f + n2 * 0.025f + (tuft - 0.5f) * 0.055f);
}

static void ground_tex_shade(int band, float soil_base, float stone, float k, float out[3]) {
    const float *gr = BAND_GRASS[band];
    const float *so = BAND_SOIL[band];
    const float *gv = BAND_GRAVEL[band];
    for (int ch = 0; ch < 3; ch++) {
        float c = gr[ch];
        c += (so[ch] - c) * soil_base * 0.74f;
        c += (gv[ch] - c) * stone * 0.70f;
        c *= k;
        out[ch] = qlcg_clampf(c, 0.0f, 255.0f);
    }
}

void qlcg_ground_tex_at(float wx, float wz, uint32_t seed, int band, float out[3]) {
    if (band < 0) band = 0;
    if (band >= QLCG_GROUND_BAND_N) band = QLCG_GROUND_BAND_N - 1;
    float soil_base, stone, k;
    ground_tex_sample(wx, wz, seed, &soil_base, &stone, &k);
    ground_tex_shade(band, soil_base, stone, k, out);
}

void qlcg_ground_tex_build(uint8_t *rgb, int px, float span, int band, uint32_t seed) {
    if (!rgb || px <= 0) return;
    if (band < 0) band = 0;
    if (band >= QLCG_GROUND_BAND_N) band = QLCG_GROUND_BAND_N - 1;
    float step = span / (float)px;
    for (int z = 0; z < px; z++) {
        float wz = ((float)z + 0.5f) * step;
        for (int x = 0; x < px; x++) {
            float wx = ((float)x + 0.5f) * step;
            float soil_base, stone, k, c[3];
            ground_tex_sample(wx, wz, seed, &soil_base, &stone, &k);
            ground_tex_shade(band, soil_base, stone, k, c);
            size_t o = ((size_t)z * (size_t)px + (size_t)x) * 3;
            rgb[o + 0] = (uint8_t)qlcg_clampi((int)(c[0] + 0.5f), 0, 255);
            rgb[o + 1] = (uint8_t)qlcg_clampi((int)(c[1] + 0.5f), 0, 255);
            rgb[o + 2] = (uint8_t)qlcg_clampi((int)(c[2] + 0.5f), 0, 255);
        }
    }
}

/* 五气候带共用一次噪声采样 */
void qlcg_ground_tex_build_bands(uint8_t *const rgb[QLCG_GROUND_BAND_N], int px, float span, uint32_t seed) {
    if (!rgb || px <= 0) return;
    for (int b = 0; b < QLCG_GROUND_BAND_N; b++) if (!rgb[b]) return;
    float step = span / (float)px;
    for (int z = 0; z < px; z++) {
        float wz = ((float)z + 0.5f) * step;
        for (int x = 0; x < px; x++) {
            float wx = ((float)x + 0.5f) * step;
            float soil_base, stone, k;
            ground_tex_sample(wx, wz, seed, &soil_base, &stone, &k);
            size_t o = ((size_t)z * (size_t)px + (size_t)x) * 3;
            for (int b = 0; b < QLCG_GROUND_BAND_N; b++) {
                float c[3];
                ground_tex_shade(b, soil_base, stone, k, c);
                rgb[b][o + 0] = (uint8_t)qlcg_clampi((int)(c[0] + 0.5f), 0, 255);
                rgb[b][o + 1] = (uint8_t)qlcg_clampi((int)(c[1] + 0.5f), 0, 255);
                rgb[b][o + 2] = (uint8_t)qlcg_clampi((int)(c[2] + 0.5f), 0, 255);
            }
        }
    }
}

bool qlcg_ground_grain_build(uint8_t *rgba, uint32_t seed) {
    const int px = QLCG_GROUND_GRAIN_PX;
    float (*height)[2] = malloc((size_t)px * px * sizeof(*height));
    if (!height) return false;

    for (int z = 0; z < px; z++) for (int x = 0; x < px; x++) {
        float u = (x + 0.5f) / px, v = (z + 0.5f) / px;
        float patch = ss(-0.26f, 0.39f, 0.70f * pnoise(6*u, 6*v, 6, seed) +
                                       0.30f * pnoise(14*u, 14*v, 14, seed + 1));
        float a = u + 0.022f * pnoise(15*u, 15*v, 15, seed + 2);
        float b = v + 0.022f * pnoise(16*u, 16*v, 16, seed + 3);
        float clod = fmaxf(0.05f, 0.69f * pnoise(26*a, 26*b, 26, seed + 4) +
                                  0.31f * pnoise(45*a, 45*b, 45, seed + 5));
        clod *= 0.55f + 0.45f * clod;
        size_t at = (size_t)z * px + x;
        height[at][0] = (0.0021f + 0.0092f * patch) * clod +
                        (0.0008f + 0.0013f * patch) * pnoise(68*u, 68*v, 68, seed + 6);
        height[at][1] = (0.0011f + 0.0019f * patch) * pnoise(96*u, 96*v, 96, seed + 7) +
                         0.00045f * pnoise(112*u, 112*v, 112, seed + 8);
    }

    /* RG 为土团坡度，BA 为细砂坡度 */
    const float scale = 255.0f * px / (2.0f * QLCG_GROUND_GRAIN_SPAN);
    for (int z = 0; z < px; z++) for (int x = 0; x < px; x++) {
        size_t row = (size_t)z * px;
        size_t left = row + (x + px - 1) % px, right = row + (x + 1) % px;
        size_t back = (size_t)((z + px - 1) % px) * px + x;
        size_t front = (size_t)((z + 1) % px) * px + x;
        uint8_t *dst = rgba + 4 * (row + x);
        for (int layer = 0; layer < 2; layer++) {
            float dx = (height[right][layer] - height[left][layer]) * scale;
            float dz = (height[front][layer] - height[back][layer]) * scale;
            dst[2*layer] = (uint8_t)qlcg_clampi((int)lroundf(128.0f + dx), 0, 255);
            dst[2*layer + 1] = (uint8_t)qlcg_clampi((int)lroundf(128.0f + dz), 0, 255);
        }
    }
    free(height);
    return true;
}

/* 单片砾屑跨贴图边缘连续落印 */
static void stamp_cave_grit(uint8_t *rgb, int px, float cx, float cz, float radius,
                            float aspect, float angle, float pigment) {
    float extent = 1.5f * radius, cs = cosf(angle), sn = sinf(angle);
    for (int z = (int)floorf(cz - extent); z <= cz + extent; z++) {
        for (int x = (int)floorf(cx - extent); x <= cx + extent; x++) {
            float dx = x - cx, dz = z - cz;
            float along = fabsf(cs * dx + sn * dz) / radius;
            float across = fabsf(cs * dz - sn * dx) / (radius * aspect);
            float edge = fmaxf(.82f * along + .35f * across, .26f * along + .88f * across);
            if (edge >= 1.17f) continue;
            float face = 1.0f - ss(.74f, 1.02f, edge), rim = 1.0f - ss(.93f, 1.17f, edge);
            float grit = pigment * face - .14f * rim;
            int wrap_x = (x % px + px) % px, wrap_z = (z % px + px) % px;
            uint8_t *channel = rgb + 3 * ((size_t)wrap_z * px + wrap_x) + 2;
            if (fabsf(grit) * 127 > abs((int)*channel - 128))
                *channel = (uint8_t)lroundf(128 + 127 * qlcg_clampf(grit, -1, 1));
        }
    }
}

static void bake_cave_grit(uint8_t *rgb, int px, uint32_t seed) {
    const int cells = 40;
    float step = (float)px / cells;
    for (int z = 0; z < cells; z++) {
        for (int x = 0; x < cells; x++) {
            float u = (x + .5f + .49f * phash(x, z, cells, seed + 1)) / cells;
            float v = (z + .5f + .49f * phash(x, z, cells, seed + 2)) / cells;
            float patch = pnoise(5 * u, 5 * v, 5, seed + 3);
            if (phash(x, z, cells, seed) < .10f - .70f * patch) continue;
            float size = .5f + .5f * phash(x, z, cells, seed + 4);
            float radius = step * (.07f + .20f * size * size);
            float aspect = .65f + .24f * phash(x, z, cells, seed + 5);
            float angle = QLCG_PI * phash(x, z, cells, seed + 6);
            float pigment = .28f + .76f * phash(x, z, cells, seed + 7);
            stamp_cave_grit(rgb, px, u * px - .5f, v * px - .5f, radius, aspect, angle, pigment);
        }
    }
}

/* 红为散土，绿为层理，蓝为砾屑 */
void qlcg_cave_soil_build(uint8_t *rgb, int px, uint32_t seed) {
    if (!rgb || px <= 0) return;
    for (int z = 0; z < px; z++) {
        for (int x = 0; x < px; x++) {
            float u = (x + .5f) / px, v = (z + .5f) / px;
            float patch = pnoise(u * 5, v * 5, 5, seed);
            float clod = pnoise(u * 21 + .65f * patch, v * 21 - .48f * patch, 21, seed + 1);
            float grain = pnoise(u * 112, v * 112, 112, seed + 2);
            float silt = pnoise(u * 234, v * 234, 234, seed + 3);
            float bed = pnoise(u * 6 + .45f * clod, v * 42 + 2.1f * patch + .28f * clod, 6, seed + 4);
            float seam = (1.0f - ss(.025f, .15f, fabsf(bed + .13f * clod))) *
                         ss(-.52f, .28f, patch + .45f * clod);
            float soil = .50f + .15f * patch + .18f * clod + .19f * grain + .10f * silt;
            float wall = .52f + .10f * patch + .12f * clod + .19f * bed - .24f * seam + .11f * grain + .065f * silt;
            uint8_t *dst = rgb + 3 * ((size_t)z * px + x);
            dst[0] = (uint8_t)lroundf(255 * qlcg_clampf(soil, 0, 1));
            dst[1] = (uint8_t)lroundf(255 * qlcg_clampf(wall, 0, 1));
            dst[2] = 128;
        }
    }
    bake_cave_grit(rgb, px, seed + 8);
}

/* 周期细胞距离，供焦散与泡沫 */
static float pworley(float u, float v, int n, uint32_t s, float *out_edge) {
    float gu = u * (float)n, gv = v * (float)n;
    int ix = (int)floorf(gu), iz = (int)floorf(gv);
    float f1 = 1e9f, f2 = 1e9f;
    for (int dz = -1; dz <= 1; dz++) {
        for (int dx = -1; dx <= 1; dx++) {
            int cx = ix + dx, cz = iz + dz;
            float jx = 0.5f + 0.38f * phash(cx, cz, n, s);
            float jz = 0.5f + 0.38f * phash(cx, cz, n, s + 101u);
            float rx = ((float)cx + jx) - gu, rz = ((float)cz + jz) - gv;
            float d = sqrtf(rx * rx + rz * rz);
            if (d < f1) { f2 = f1; f1 = d; }
            else if (d < f2) { f2 = d; }
        }
    }
    if (out_edge) *out_edge = f2 - f1;
    return f1;
}

/* 水面细节图：RG法线坡度，B焦散，A泡沫 */
bool qlcg_water_detail_build(uint8_t *rgba, uint32_t seed) {
    if (!rgba) return false;
    const int px = QLCG_WATER_DETAIL_PX;
    const float tau = 2.0f * QLCG_PI;
    float *height = malloc((size_t)px * px * sizeof(float));
    if (!height) return false;

    for (int z = 0; z < px; z++) {
        for (int x = 0; x < px; x++) {
            float u = (x + 0.5f) / px, v = (z + 0.5f) / px;
            float wu = u + 0.045f * pnoise(4.0f * u, 4.0f * v, 4, seed + 1u);
            float wv = v + 0.045f * pnoise(4.0f * u, 4.0f * v, 4, seed + 2u);
            static const int kx[4] = { 2, -1, 3, -2 }, kz[4] = { 1, 3, -2, -3 };
            static const float amp[4] = { 0.34f, 0.27f, 0.20f, 0.16f };
            static const float ph[4] = { 0.4f, 1.9f, 3.7f, 5.1f };
            float h = 0.0f;
            for (int k = 0; k < 4; k++) {
                float w = sinf(tau * (kx[k] * wu + kz[k] * wv) + ph[k]);
                h += amp[k] * (w + 0.22f * w * w);
            }
            h += 0.30f * pnoise(8.0f * u, 8.0f * v, 8, seed + 3u);
            h += 0.16f * pnoise(16.0f * u, 16.0f * v, 16, seed + 4u);
            h += 0.07f * pnoise(32.0f * u, 32.0f * v, 32, seed + 5u);
            height[(size_t)z * px + x] = h;
        }
    }

    float max_grad = 1e-4f;
    for (int z = 0; z < px; z++) {
        size_t row = (size_t)z * px;
        size_t back = (size_t)((z + px - 1) % px) * px;
        size_t front = (size_t)((z + 1) % px) * px;
        for (int x = 0; x < px; x++) {
            int xl = (x + px - 1) % px, xr = (x + 1) % px;
            float gx = (height[row + xr] - height[row + xl]) * 0.5f;
            float gz = (height[front + x] - height[back + x]) * 0.5f;
            max_grad = fmaxf(max_grad, fmaxf(fabsf(gx), fabsf(gz)));
        }
    }

    const float gscale = 120.0f / max_grad;
    for (int z = 0; z < px; z++) {
        size_t row = (size_t)z * px;
        size_t back = (size_t)((z + px - 1) % px) * px;
        size_t front = (size_t)((z + 1) % px) * px;
        for (int x = 0; x < px; x++) {
            int xl = (x + px - 1) % px, xr = (x + 1) % px;
            float gx = (height[row + xr] - height[row + xl]) * 0.5f;
            float gz = (height[front + x] - height[back + x]) * 0.5f;
            float u = (x + 0.5f) / px, v = (z + 0.5f) / px;
            float wu = u + 0.045f * pnoise(4.0f * u, 4.0f * v, 4, seed + 1u);
            float wv = v + 0.045f * pnoise(4.0f * u, 4.0f * v, 4, seed + 2u);
            float e0 = 0.0f, e1 = 0.0f;
            float f0 = pworley(wu, wv, 8, seed + 10u, &e0);
            float f1 = pworley(u, v, 14, seed + 11u, &e1);
            float cell0 = powf(qlcg_clampf(f0, 0.0f, 1.0f), 1.55f);
            float cell1 = powf(qlcg_clampf(f1, 0.0f, 1.0f), 1.45f);
            float ridge = 0.65f * (1.0f - ss(0.0f, 0.26f, e0)) + 0.35f * (1.0f - ss(0.0f, 0.24f, e1));
            float caust = qlcg_clampf(0.55f * (0.65f * cell0 + 0.35f * cell1) + 0.55f * ridge, 0.0f, 1.0f);

            float ef = 0.0f;
            float ff = pworley(wu, wv, 10, seed + 20u, &ef);
            float lace = 1.0f - ss(0.06f, 0.46f, ff);
            float fn = 0.5f + 0.26f * pnoise(10.0f * wu, 10.0f * wv, 10, seed + 21u)
                             + 0.16f * pnoise(22.0f * u, 22.0f * v, 22, seed + 22u)
                             + 0.10f * pnoise(44.0f * u, 44.0f * v, 44, seed + 23u);
            float foam = qlcg_clampf(0.58f * lace + 0.46f * fn - 0.08f, 0.0f, 1.0f);

            uint8_t *dst = rgba + 4 * (row + x);
            dst[0] = (uint8_t)qlcg_clampi((int)lroundf(128.0f + gx * gscale), 0, 255);
            dst[1] = (uint8_t)qlcg_clampi((int)lroundf(128.0f + gz * gscale), 0, 255);
            dst[2] = (uint8_t)qlcg_clampi((int)lroundf(255.0f * caust), 0, 255);
            dst[3] = (uint8_t)qlcg_clampi((int)lroundf(255.0f * foam), 0, 255);
        }
    }
    free(height);
    return true;
}
