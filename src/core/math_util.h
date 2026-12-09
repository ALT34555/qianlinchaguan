#ifndef QLCG_MATH_UTIL_H
#define QLCG_MATH_UTIL_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <float.h>
#include <math.h>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

#define QLCG_PI  3.14159265358979323846f
#define QLCG_TAU 6.28318530717958647692f

/* 非零掩码的最低位 */
static inline unsigned qlcg_ctz32(uint32_t mask) {
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long bit;
    _BitScanForward(&bit,mask);
    return (unsigned)bit;
#elif defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_ctz(mask);
#else
    unsigned bit=0;
    while ((mask&1u)==0) {mask>>=1;bit++;}
    return bit;
#endif
}

/* 双精度限幅与零一平滑 */
static inline double qlcg_clampd(double v,double lo,double hi) {
    return fmax(lo,fmin(hi,v));
}
static inline double qlcg_mixd(double a,double b,double t) {
    return a+(b-a)*t;
}
static inline double qlcg_smooth01d(double t) {
    t=qlcg_clampd(t,0,1);
    return t*t*(3-2*t);
}
static inline double qlcg_smoothd(double e0, double e1, double x) {
    if (e1 == e0) return x < e0 ? 0.0 : 1.0;
    return qlcg_smooth01d((x - e0) / (e1 - e0));
}

/* 相邻区间共用保形切线 */
static inline double qlcg_monotone_tangent(double a, double b) {
    if (a*b <= 0.0) return 0.0;
    double limit = 1.5*fmin(fabs(a), fabs(b));
    return copysign(fmin(fabs(2.0*a*b/(a+b)), limit), a);
}

static inline double qlcg_cubic_segment(double a, double b, double first, double last, double t) {
    if (t <= 0.0) return a;
    if (t >= 1.0) return b;
    double delta = b-a;
    return a + delta*t + t*(1.0-t)*((1.0-t)*(first-delta) + t*(delta-last));
}

/* 节点固定切线，混合偏导为零 */
static inline double qlcg_monotone_bicubic(const double grid[4][4], double x, double z) {
    double rows[2];
    for (int row=1;row<=2;row++) {
        const double *g=grid[row];
        double first=qlcg_monotone_tangent(g[1]-g[0], g[2]-g[1]);
        double last=qlcg_monotone_tangent(g[2]-g[1], g[3]-g[2]);
        rows[row-1]=qlcg_cubic_segment(g[1], g[2], first, last, x);
    }
    double first=qlcg_mixd(qlcg_monotone_tangent(grid[1][1]-grid[0][1], grid[2][1]-grid[1][1]),
                          qlcg_monotone_tangent(grid[1][2]-grid[0][2], grid[2][2]-grid[1][2]), qlcg_smooth01d(x));
    double last=qlcg_mixd(qlcg_monotone_tangent(grid[2][1]-grid[1][1], grid[3][1]-grid[2][1]),
                         qlcg_monotone_tangent(grid[2][2]-grid[1][2], grid[3][2]-grid[2][2]), qlcg_smooth01d(x));
    return qlcg_cubic_segment(rows[0], rows[1], first, last, z);
}

/* 基础标量与插值内联函数 */
static inline float qlcg_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int qlcg_clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float qlcg_mixf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float qlcg_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float qlcg_minf(float a, float b) {
    return a < b ? a : b;
}

static inline float qlcg_maxf(float a, float b) {
    return a > b ? a : b;
}

/* 边界回退以保留浮点舍入 */
static inline bool qlcg_dist_within(float x,float z,float radius,bool inclusive) {
    float limit=radius*radius;
    if (radius>0 && limit>=FLT_MIN && isfinite(limit)) {
        float squared=x*x+z*z,margin=(4.f*FLT_EPSILON)*limit;
        if (squared<limit-margin) return true;
        if (squared>limit+margin) return false;
    }
    float distance=hypotf(x,z);
    return inclusive?distance<=radius:distance<radius;
}

static inline void qlcg_vec3_norm(float *x, float *y, float *z) {
    float l = sqrtf((*x) * (*x) + (*y) * (*y) + (*z) * (*z));
    if (l > 1e-8f) {
        float inv = 1.0f / l;
        *x *= inv; *y *= inv; *z *= inv;
    } else {
        *x = 0.0f; *y = 1.0f; *z = 0.0f;
    }
}

static inline float qlcg_smooth_cubicf(float t) {
    return t * t * (3.0f - 2.0f * t);
}

static inline float qlcg_smooth01f(float t) {
    return qlcg_smooth_cubicf(qlcg_clampf(t,0.0f,1.0f));
}

static inline float qlcg_smoothf(float e0, float e1, float x) {
    if (e1 == e0) return x < e0 ? 0.0f : 1.0f;
    return qlcg_smooth01f((x - e0) / (e1 - e0));
}

/* 三维向量运算 */
static inline float qlcg_dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline void qlcg_cross3(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static inline void qlcg_unit3(float v[3]) {
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-8f) {
        float inv = 1.0f / l;
        v[0] *= inv; v[1] *= inv; v[2] *= inv;
    } else {
        v[0] = 1.0f; v[1] = 0.0f; v[2] = 0.0f;
    }
}

/* 绕单位轴旋转三维向量并归一 */
static inline void qlcg_rotate_vec3(const float v[3], const float k[3], float a, float out[3]) {
    float ca = cosf(a), sa = sinf(a);
    float d = qlcg_dot3(k, v);
    float cx[3];
    qlcg_cross3(k, v, cx);
    for (int i = 0; i < 3; ++i) {
        out[i] = v[i] * ca + cx[i] * sa + k[i] * d * (1.0f - ca);
    }
    qlcg_unit3(out);
}

/* 逐分量除法，保留极小向量 */
static inline void qlcg_unit3_divide(float v[3]) {
    float n=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if (n<1e-9f) n=1.0f;
    v[0]/=n; v[1]/=n; v[2]/=n;
}

static inline void qlcg_sphere_point(float lon, float y, float out[3]) {
    float r=sqrtf(fmaxf(0.0f,1.0f-y*y));
    out[0]=r*cosf(lon);
    out[1]=y;
    out[2]=r*sinf(lon);
}

static inline int qlcg_uf_find(int *parent, int node) {
    while (parent[node]!=node) { parent[node]=parent[parent[node]]; node=parent[node]; }
    return node;
}

static inline uint32_t qlcg_mulberry32_next(uint32_t *state) {
    uint32_t t=(*state+=0x6D2B79F5u);
    t=(t^(t>>15))*(t|1u);
    t^=t+(t^(t>>7))*(t|61u);
    return t^(t>>14);
}

static inline double qlcg_mulberry32_d(uint32_t *state) {
    return (double)qlcg_mulberry32_next(state)/4294967296.0;
}

static inline float qlcg_mulberry32_f(uint32_t *state) {
    return (float)qlcg_mulberry32_d(state);
}

/* FNV-1a 增量哈希原语 */
#define QLCG_FNV1A_OFFSET 2166136261u
#define QLCG_FNV1A_PRIME  16777619u

static inline uint32_t qlcg_fnv1a_u32(uint32_t h, uint32_t v) {
    return (h ^ v) * QLCG_FNV1A_PRIME;
}

static inline uint32_t qlcg_fnv1a_bytes(uint32_t h, const void *data, size_t len) {
    if (!data) return h;
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < len; ++i) h = (h ^ p[i]) * QLCG_FNV1A_PRIME;
    return h;
}

static inline uint32_t qlcg_fnv1a_str(uint32_t h, const char *s) {
    if (!s) return h;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        h = (h ^ *p) * QLCG_FNV1A_PRIME;
    }
    return h;
}

static inline uint32_t qlcg_fnv1a_str_n(uint32_t h, const char *s, size_t max_len) {
    if (!s) return h;
    const unsigned char *p = (const unsigned char *)s;
    for (size_t i = 0; i < max_len && p[i]; ++i) h = (h ^ p[i]) * QLCG_FNV1A_PRIME;
    return h;
}

/* 随机哈希、三维连续噪声与矩阵 */
float    qlcg_rand01(uint32_t *state);
uint32_t qlcg_hash_u32(uint32_t x);
uint32_t qlcg_hash_str(const char *str);
float    qlcg_hash2(int x, int z, uint32_t seed);
float    qlcg_noise3(float x, float y, float z, uint32_t seed);
float    qlcg_fbm3(float x, float y, float z, uint32_t seed, int octaves);
double   qlcg_now_ms(void);
#define  qlcg_hash32  qlcg_hash_u32
#define  qlcg_time_ms qlcg_now_ms

void     qlcg_mat4_identity(float m[16]);
void     qlcg_mat4_perspective(float m[16], float fovy_rad, float aspect, float zn, float zf);
void     qlcg_mat4_look_dir(float m[16], const float eye[3], float yaw, float pitch);
void     qlcg_mat4_mul(const float a[16], const float b[16], float out[16]);

/* 最小堆结构（用于水文与寻路） */
typedef struct {
    float key;
    int32_t node;
} MinHeapEntry;

typedef struct {
    MinHeapEntry *entries;
    int      size;
    int      cap;
} MinHeap;

bool qlcg_heap_init(MinHeap *h, int cap);
void qlcg_heap_free(MinHeap *h);
bool qlcg_heap_push(MinHeap *h, int32_t node, float key);
bool qlcg_heap_pop(MinHeap *h, int32_t *out_node, float *out_key);

#endif /* QLCG_MATH_UTIL_H */
