/* 值噪声同 base；勿混用 qlcg_noise3 */
#include "gen_noise.h"
#include "core/math_util.h"
#include <math.h>

static inline uint32_t hash_bits(int x, int y, int z, uint32_t seed) {
    uint32_t n = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u)
               ^ ((uint32_t)z * 83492791u) ^ seed;
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return n ^ (n >> 16);
}

static inline float hash_f(int x, int y, int z, uint32_t seed) {
    return (float)(hash_bits(x,y,z,seed) * (1.0 / 2147483648.0)) - 1.0f;
}

float qlcg_base_hash(int x, int y, int z, uint32_t seed) {
    return hash_f(x,y,z,seed);
}

float qlcg_base_noise(float x, float y, float z, uint32_t seed) {
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    float tx = qlcg_smooth_cubicf(x - (float)ix);
    float ty = qlcg_smooth_cubicf(y - (float)iy);
    float tz = qlcg_smooth_cubicf(z - (float)iz);
    float h000 = hash_f(ix, iy, iz, seed);
    float h100 = hash_f(ix + 1, iy, iz, seed);
    float h010 = hash_f(ix, iy + 1, iz, seed);
    float h110 = hash_f(ix + 1, iy + 1, iz, seed);
    float h001 = hash_f(ix, iy, iz + 1, seed);
    float h101 = hash_f(ix + 1, iy, iz + 1, seed);
    float h011 = hash_f(ix, iy + 1, iz + 1, seed);
    float h111 = hash_f(ix + 1, iy + 1, iz + 1, seed);
    float x00 = qlcg_mixf(h000, h100, tx);
    float x10 = qlcg_mixf(h010, h110, tx);
    float x01 = qlcg_mixf(h001, h101, tx);
    float x11 = qlcg_mixf(h011, h111, tx);
    float y0 = qlcg_mixf(x00, x10, ty);
    float y1 = qlcg_mixf(x01, x11, ty);
    return qlcg_mixf(y0, y1, tz);
}

static inline double hash_d(int x,int y,int z,uint32_t seed) {
    return hash_bits(x,y,z,seed)*(1.0/2147483648.0)-1;
}
double qlcg_base_noise_d(double x,double y,double z,uint32_t seed) {
    int ix=(int)floor(x),iy=(int)floor(y),iz=(int)floor(z);
    double tx=x-ix,ty=y-iy,tz=z-iz;
    tx=tx*tx*(3-2*tx); ty=ty*ty*(3-2*ty); tz=tz*tz*(3-2*tz);
    double a=qlcg_mixd(qlcg_mixd(hash_d(ix,iy,iz,seed),hash_d(ix+1,iy,iz,seed),tx),
                   qlcg_mixd(hash_d(ix,iy+1,iz,seed),hash_d(ix+1,iy+1,iz,seed),tx),ty);
    double b=qlcg_mixd(qlcg_mixd(hash_d(ix,iy,iz+1,seed),hash_d(ix+1,iy,iz+1,seed),tx),
                   qlcg_mixd(hash_d(ix,iy+1,iz+1,seed),hash_d(ix+1,iy+1,iz+1,seed),tx),ty);
    return qlcg_mixd(a,b,tz);
}
