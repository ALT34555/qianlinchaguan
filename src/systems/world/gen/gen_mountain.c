/* 山脉：脊线→Kruskal 连链→分支→栅格化 */
#include "gen_mountain.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define MR_TAU 6.283185307179586f
#define MR_MAX_NODES 4096
#define MR_MAX_RIDGES 256

typedef struct {
    int *cells;
    int  len;
    int  cap;
    int  kind;          /* 0 主脊 1 分支 */
    int  parent;
    int  start_joined;
    int  end_joined;
    int  pass;          /* -1 表示无 */
    float amplitude;
    float width;
} MrRidge;

typedef struct {
    int *items;
    int  count;
    int  cap;
} IntVec;

typedef struct {
    int cols, rows, size, width;
    IntVec *buckets;
} MrSpatial;

/* ---------- 基础 ---------- */

static int mr_wrap(int x, int w) {
    int r = x % w;
    return r < 0 ? r + w : r;
}

static float mr_delta(int x, int w) {
    return (float)(mr_wrap(x + w / 2, w) - w / 2);
}

static float mr_random(int i, uint32_t seed) {
    uint32_t v = (uint32_t)i ^ seed;
    v *= 0x45d9f3bu;
    v = (v ^ (v >> 16)) * 0x45d9f3bu;
    return (float)((double)(v ^ (v >> 16)) / 4294967296.0);
}

static float mr_latitude(const MacroWorld *g, int y) {
    float v = sinf(((float)y + 0.5f) * 3.14159265358979f / (float)g->rows);
    return fmaxf(0.22f, v);
}

static float mr_lat(const MacroWorld *g, const float *lat_tab, int y) {
    return ((unsigned)y < (unsigned)g->rows && g->rows <= 1024) ? lat_tab[y] : mr_latitude(g, y);
}

static int mr_cell(const MacroWorld *g, int x, int y) {
    int yy = (int)lroundf((float)y);
    if (yy < 0) yy = 0;
    if (yy >= g->rows) yy = g->rows - 1;
    return yy * g->columns + mr_wrap(x, g->columns);
}

static float mr_distance(const MacroWorld *g, const float *lat_tab, int a, int b) {
    int ay = a / g->columns, by = b / g->columns;
    float dx = mr_delta(b % g->columns - a % g->columns, g->columns) *
               mr_lat(g, lat_tab, (ay + by) / 2);
    float dy = (float)(by - ay);
    return sqrtf(dx * dx + dy * dy);
}

/* 动态数组 */

static bool iv_push(IntVec *v, int x) {
    if (v->count >= v->cap) {
        int nc = v->cap ? v->cap * 2 : 16;
        int *p = (int *)realloc(v->items, (size_t)nc * sizeof(int));
        if (!p) return false;
        v->items = p;
        v->cap = nc;
    }
    v->items[v->count++] = x;
    return true;
}

static void iv_free(IntVec *v) {
    free(v->items);
    v->items = NULL;
    v->count = v->cap = 0;
}

static void ridge_push(MrRidge *r, int cell) {
    if (r->len >= r->cap) {
        int nc = r->cap ? r->cap * 2 : 32;
        int *p = (int *)realloc(r->cells, (size_t)nc * sizeof(int));
        if (!p) return;
        r->cells = p;
        r->cap = nc;
    }
    if (r->len > 0 && r->cells[r->len - 1] == cell) return;
    r->cells[r->len++] = cell;
}

/* ------ 周期空间索引 ------ */

static void spatial_init(MrSpatial *sp, const MacroWorld *g, int size) {
    memset(sp, 0, sizeof(*sp));
    sp->size = size > 0 ? size : 1;
    sp->cols = (g->columns+sp->size-1)/sp->size;
    if (sp->cols<1) sp->cols=1;
    sp->width=sp->size;
    sp->rows = (g->rows - 1) / sp->size + 1;
    sp->buckets = (IntVec *)calloc((size_t)(sp->cols * sp->rows), sizeof(IntVec));
}

static void spatial_free(MrSpatial *sp) {
    if (!sp->buckets) return;
    for (int i = 0; i < sp->cols * sp->rows; i++) iv_free(&sp->buckets[i]);
    free(sp->buckets);
    sp->buckets = NULL;
}

/* 平滑与软顶 */

static void smooth_heights(const MacroWorld *g, float *heights, float weight) {
    int n = g->cell_count;
    float *src = (float *)malloc((size_t)n * sizeof(float));
    if (!src) return;
    memcpy(src, heights, (size_t)n * sizeof(float));
    for (int i = 0; i < n; i++) {
        float sum = 0.0f;
        for (int d = 0; d < 8; d++) sum += src[g->neighbors[i * 8 + d]];
        heights[i] = src[i] * (1.0f - weight) + sum * 0.125f * weight;
    }
    free(src);
}

static void soft_cap(float *heights, int n, float start, float span) {
    for (int i = 0; i < n; i++) {
        float h = heights[i];
        if (h > start) heights[i] = start + span * tanhf((h - start) / span);
    }
}

/* 节点与链 */

typedef struct {int cell;float uplift;} MrNode;

static int compare_nodes(const void *left,const void *right) {
    const MrNode *a=left,*b=right;
    if (a->uplift>b->uplift) return -1;
    if (a->uplift<b->uplift) return 1;
    return a->cell-b->cell;
}

static bool bucket_clash(const MacroWorld *g,const float *lat_tab,const MrSpatial *sp,int row,int col,int cell,int gap) {
    const IntVec *b=&sp->buckets[row*sp->cols+col];
    for (int i=0;i<b->count;i++) if (mr_distance(g,lat_tab,cell,b->items[i])<gap) return true;
    return false;
}

static bool node_clash(const MacroWorld *g,const float *lat_tab,const MrSpatial *sp,int cell,int gap) {
    int x=cell%g->columns,y=cell/g->columns;
    int min_y=qlcg_clampi(y-gap,0,g->rows-1),max_y=qlcg_clampi(y+gap,0,g->rows-1);
    float latitude=fminf(mr_lat(g,lat_tab,min_y),mr_lat(g,lat_tab,max_y));
    int rx=(int)ceilf(gap/latitude);
    int first=2*rx+1>=g->columns?0:mr_wrap(x-rx,g->columns);
    int end=first+qlcg_clampi(2*rx+1,1,g->columns)-1;
    for (int row=min_y/sp->size;row<=max_y/sp->size;row++) {
        for (int left=first,right=end;left<=right;left=0,right-=g->columns) {
            int last=qlcg_clampi(right,0,g->columns-1)/sp->width;
            for (int col=left/sp->width;col<=last;col++)
                if (bucket_clash(g,lat_tab,sp,row,col,cell,gap)) return true;
        }
    }
    return false;
}

static int belt_nodes(const MacroWorld *g, const float *lat_tab, const float *heights, const float *uplift,
                      const uint8_t *boundary, int gap, int *nodes, int cap) {
    int w = g->columns;
    IntVec cand = {0};
    for (int i = 0; i < g->cell_count; i++) {
        if (heights[i] <= 0.0f || uplift[i] < 0.16f) continue;
        int x = i % w, y = i / w;
        float c = mr_lat(g, lat_tab, y);
        float gx = (uplift[mr_cell(g, x + 1, y)] - uplift[mr_cell(g, x - 1, y)]) / c;
        float gy = uplift[mr_cell(g, x, y + 1)] - uplift[mr_cell(g, x, y - 1)];
        float len = hypotf(gx, gy);
        float ox = len > 1e-6f ? gx / len * (float)gap / c : 0.0f;
        float oy = len > 1e-6f ? gy / len * (float)gap : 0.0f;
        if (boundary[i] == 1 ||
            (uplift[i] >= uplift[mr_cell(g, x + (int)lroundf(ox), y + (int)lroundf(oy))] &&
             uplift[i] >= uplift[mr_cell(g, x - (int)lroundf(ox), y - (int)lroundf(oy))])) {
            iv_push(&cand, i);
        }
    }
    if (!cand.count) return 0;
    MrNode *ordered=malloc((size_t)cand.count*sizeof(*ordered));
    if (!ordered) {iv_free(&cand);return 0;}
    for (int i=0;i<cand.count;i++) ordered[i]=(MrNode){cand.items[i],uplift[cand.items[i]]};
    qsort(ordered,(size_t)cand.count,sizeof(*ordered),compare_nodes);
    MrSpatial sp;
    spatial_init(&sp,g,gap);
    if (!sp.buckets) {free(ordered);iv_free(&cand);return 0;}
    int count = 0;
    int limit = (int)lroundf((float)w * 1.4f);
    for (int k = 0; k < cand.count && count < cap && count < limit; k++) {
        int i=ordered[k].cell;
        if (node_clash(g,lat_tab,&sp,i,gap)) continue;
        int x=i%w,y=i/w,col=(x/sp.width)%sp.cols;
        nodes[count++]=i;
        iv_push(&sp.buckets[(y/sp.size)*sp.cols+col],i);
    }
    free(ordered);
    spatial_free(&sp);
    iv_free(&cand);
    return count;
}

/* 链：并查集 + 最多 4 条最近邻边 */
typedef struct { int a, b; float score; } MrEdge;

static int cmp_edge(const void *x, const void *y) {
    const MrEdge *a = (const MrEdge *)x, *b = (const MrEdge *)y;
    if (a->score < b->score) return -1;
    if (a->score > b->score) return 1;
    if (a->a != b->a) return a->a - b->a;
    return a->b - b->b;
}

typedef struct {
    int  *cells;
    int   len;
    int   start_joined;
    int   end_joined;
    float level;
} MrChain;

static int cmp_node_index(const void *left, const void *right) {
    int a = *(const int *)left, b = *(const int *)right;
    return (a > b) - (a < b);
}

static int nearby_chain_nodes(const MacroWorld *g, const MrSpatial *sp, int x, int y,
                              int max_dx, int max_dy, int *candidates) {
    int w=g->columns;
    int first=2*max_dx+1>=w?0:mr_wrap(x-max_dx,w);
    int end=first+qlcg_clampi(2*max_dx+1,1,w)-1;
    int first_col=first/sp->width;
    int last_col=(end%w)/sp->width+(end>=w?sp->cols:0);
    int col_count=qlcg_clampi(last_col-first_col+1,1,sp->cols);
    int first_row=qlcg_clampi(y-max_dy,0,g->rows-1)/sp->size;
    int last_row=qlcg_clampi(y+max_dy,0,g->rows-1)/sp->size;
    int count=0;
    for(int row=first_row;row<=last_row;row++) for(int q=0;q<col_count;q++) {
        const IntVec *bucket=&sp->buckets[row*sp->cols+(first_col+q)%sp->cols];
        if(!bucket->count) continue;
        memcpy(candidates+count,bucket->items,(size_t)bucket->count*sizeof(*candidates));
        count+=bucket->count;
    }
    /* 同分边按原节点序处理 */
    qsort(candidates,(size_t)count,sizeof(*candidates),cmp_node_index);
    return count;
}

static int belt_chains(const MacroWorld *g, const float *lat_tab, const int *nodes, int node_count,
                       const float *heights, const float *uplift, int gap,
                       MrChain *chains, int chain_cap) {
    if (node_count < 2) return 0;
    int w = g->columns;
    MrEdge *edges = (MrEdge *)calloc((size_t)node_count * 4, sizeof(MrEdge));
    if (!edges) return 0;
    float max_len = (float)gap * 3.8f;
    int max_dy = (int)floorf(max_len);
    int max_dx = (int)ceilf(max_len / 0.22f);
    MrSpatial spatial;
    spatial_init(&spatial,g,(int)ceilf(max_len));
    if(spatial.buckets) for(int b=0;b<node_count;b++) {
        int j=nodes[b],row=(j/w)/spatial.size,col=(j%w)/spatial.width;
        if(!iv_push(&spatial.buckets[row*spatial.cols+col],b)) {
            spatial_free(&spatial);
            break;
        }
    }
    int candidates[MR_MAX_NODES];
    int ec = 0;
    for (int a = 0; a < node_count; a++) {
        int i = nodes[a], x = i % w, y = i / w;
        MrEdge near[4];
        int nc = 0;
        int available=spatial.buckets?nearby_chain_nodes(g,&spatial,x,y,max_dx,max_dy,candidates):node_count;
        for (int at = 0; at < available; at++) {
            int b=spatial.buckets?candidates[at]:at;
            if (a == b) continue;
            int j = nodes[b];
            int dy = j / w - y;
            if (abs(dy) > max_dy) continue;
            float len = mr_distance(g, lat_tab, i, j);
            if (len > max_len) continue;
            int dx=j%w-x;
            dx=(int)mr_delta(dx,w);
            int steps = (int)ceilf(fmaxf((float)abs(dx), (float)abs(dy)));
            if (steps < 1) steps = 1;
            int valid = 1;
            float strength = 0.0f;
            for (int s = 0; s <= steps; s++) {
                int k = mr_cell(g, x + (int)lroundf((float)dx * (float)s / (float)steps),
                                y + (int)lroundf((float)dy * (float)s / (float)steps));
                if (heights[k] <= 0.0f) { valid = 0; break; }
                strength += uplift[k];
            }
            if (!valid) continue;
            MrEdge e = { a, b, len / (0.4f + strength / (float)(steps + 1)) };
            /* 插入排序保留最近 4 条 */
            if (nc < 4) near[nc++] = e;
            else {
                int worst = 0;
                for (int q = 1; q < 4; q++) if (near[q].score > near[worst].score) worst = q;
                if (e.score < near[worst].score) near[worst] = e;
            }
        }
        for (int q = 0; q < nc; q++) edges[ec++] = near[q];
    }
    spatial_free(&spatial);
    qsort(edges, (size_t)ec, sizeof(MrEdge), cmp_edge);

    int *parent = (int *)malloc((size_t)node_count * sizeof(int));
    int *adj_count = (int *)calloc((size_t)node_count, sizeof(int));
    int *adj = (int *)calloc((size_t)node_count * 3, sizeof(int));
    if (!parent || !adj_count || !adj) {
        free(parent); free(adj_count); free(adj); free(edges);
        return 0;
    }
    for (int i = 0; i < node_count; i++) parent[i] = i;

    for (int e = 0; e < ec; e++) {
        int a = edges[e].a, b = edges[e].b;
        if (qlcg_uf_find(parent, a) == qlcg_uf_find(parent, b)) continue;
        if (adj_count[a] >= 3 || adj_count[b] >= 3) continue;
        /* 角度拥挤：与已有边夹角 > 0.72 则拒绝 */
        int clash = 0;
        for (int dir = 0; dir < 2 && !clash; dir++) {
            int src = dir ? b : a, dst = dir ? a : b;
            int si = nodes[src], di = nodes[dst];
            int sy = si / w;
            float c = mr_lat(g, lat_tab, sy);
            float dx = mr_delta(di % w - si % w, w) * c;
            float dy = (float)(di / w - si / w);
            float dl = hypotf(dx, dy);
            for (int q = 0; q < adj_count[src]; q++) {
                int qi = nodes[adj[src * 3 + q]];
                float qx = mr_delta(qi % w - si % w, w) * c;
                float qy = (float)(qi / w - si / w);
                float ql = hypotf(qx, qy);
                if (ql < 1e-6f || dl < 1e-6f) continue;
                if ((qx * dx + qy * dy) / ql / dl > 0.72f) { clash = 1; break; }
            }
        }
        if (clash) continue;
        parent[qlcg_uf_find(parent, a)] = qlcg_uf_find(parent, b);
        adj[a * 3 + adj_count[a]++] = b;
        adj[b * 3 + adj_count[b]++] = a;
    }

    /* 抽链 */
    uint8_t *used=calloc((size_t)node_count,1);
    int chain_count = 0;
    if (used) {
        for (int start = 0; start < node_count && chain_count < chain_cap; start++) {
            if (adj_count[start] == 2) continue;
            for (int f = 0; f < adj_count[start] && chain_count < chain_cap; f++) {
                int first = adj[start * 3 + f];
                if (used[start]&(1u<<f)) continue;
                MrChain *ch = &chains[chain_count];
                memset(ch, 0, sizeof(*ch));
                ch->cells = (int *)malloc((size_t)node_count * sizeof(int));
                if (!ch->cells) continue;
                int prev = start, cur = first;
                ch->cells[ch->len++] = nodes[start];
                for (;;) {
                    for (int k=0;k<adj_count[prev];k++) if (adj[prev*3+k]==cur) used[prev]|=(uint8_t)(1u<<k);
                    for (int k=0;k<adj_count[cur];k++) if (adj[cur*3+k]==prev) used[cur]|=(uint8_t)(1u<<k);
                    ch->cells[ch->len++] = nodes[cur];
                    if (adj_count[cur] != 2) break;
                    int next = adj[cur * 3 + 0] != prev ? adj[cur * 3 + 0] : adj[cur * 3 + 1];
                    prev = cur;
                    cur = next;
                    if (ch->len >= node_count) break;
                }
                ch->start_joined = adj_count[start] > 1;
                ch->end_joined = adj_count[cur] > 1;
                float sum = 0.0f;
                for (int q = 0; q < ch->len; q++) sum += uplift[ch->cells[q]];
                ch->level = sum / (float)ch->len;
                chain_count++;
            }
        }
        free(used);
    }
    free(parent); free(adj_count); free(adj); free(edges);

    /* 按 level 降序、起点升序 */
    for (int a = 1; a < chain_count; a++) {
        MrChain tmp = chains[a];
        int j = a - 1;
        while (j >= 0 && (chains[j].level < tmp.level ||
               (chains[j].level == tmp.level && chains[j].cells[0] > tmp.cells[0]))) {
            chains[j + 1] = chains[j];
            j--;
        }
        chains[j + 1] = tmp;
    }
    return chain_count;
}

/* 补齐相邻格 */
static int densify(const MacroWorld *g, const int *nodes, int node_count, int *out, int cap) {
    if (node_count <= 0 || cap <= 0) return 0;
    int len = 0;
    out[len++] = nodes[0];
    int w = g->columns;
    for (int k = 1; k < node_count; k++) {
        int a = nodes[k - 1], b = nodes[k];
        int x = a % w, y = a / w;
        int dx=b%w-x,dy=b/w-y;
        dx=(int)mr_delta(dx,w);
        int steps = (int)ceilf(fmaxf((float)abs(dx), (float)abs(dy)));
        if (steps < 1) steps = 1;
        for (int s = 1; s <= steps && len < cap; s++) {
            int i = mr_cell(g, x + (int)lroundf((float)dx * (float)s / (float)steps),
                            y + (int)lroundf((float)dy * (float)s / (float)steps));
            if (len == 0 || out[len - 1] != i) out[len++] = i;
        }
    }
    return len;
}

/* 内侧方向：高的一侧 */
static void inland(const MacroWorld *g, const float *lat_tab, const float *heights, int i,
                   float tx, float ty, const float *pushX, const float *pushY, float scale,
                   float *out_x, float *out_y) {
    int w = g->columns, x = i % w, y = i / w;
    float c = mr_lat(g, lat_tab, y);
    float nx = -ty, ny = tx;
    float s_pos = 0.0f, s_neg = 0.0f;
    int steps[3] = { 5, 12, 22 };
    for (int q = 0; q < 3; q++) {
        int s = steps[q];
        s_pos += heights[mr_cell(g, x + (int)lroundf(nx * (float)s * scale / c), y + (int)lroundf(ny * (float)s * scale))];
        s_neg += heights[mr_cell(g, x - (int)lroundf(nx * (float)s * scale / c), y - (int)lroundf(ny * (float)s * scale))];
    }
    if (s_neg > s_pos) { nx = -nx; ny = -ny; }
    float px = pushX ? pushX[i] : 0.0f;
    float py = pushY ? pushY[i] : 0.0f;
    float pn = hypotf(px, py);
    if (pn > 1e-6f) {
        float sign = (px * nx + py * ny < 0.0f) ? -1.0f : 1.0f;
        nx = nx * 0.8f + px / pn * 0.2f * sign;
        ny = ny * 0.8f + py / pn * 0.2f * sign;
    }
    float len = hypotf(nx, ny);
    if (len < 1e-6f) len = 1.0f;
    *out_x = nx / len;
    *out_y = ny / len;
}

/* 分支：从主脊连续延伸，遇海即断 */
static int branch(const MacroWorld *g, const float *lat_tab, const float *heights, int root,
                  float angle, float length, uint32_t seed, float bend,
                  int *out, int cap) {
    int w = g->columns;
    float x = (float)(root % w), y = (float)(root / w);
    int len = 0;
    out[len++] = root;
    float phase = mr_random(root, seed) * MR_TAU;
    int total = (int)ceilf(length * 2.0f);
    for (int s = 1; s <= total && len < cap - 64; s++) {
        float t = (float)s / (float)(total > 0 ? total : 1);
        float direction = angle + bend * t + 0.13f * sinf(t * 5.0f + phase);
        float nx = x + cosf(direction) * 0.5f / mr_lat(g, lat_tab, (int)y);
        float ny = y + sinf(direction) * 0.5f;
        if (ny < 1.0f || ny >= (float)(g->rows - 1)) break;
        int seg[64];
        int pair[2] = { mr_cell(g, (int)lroundf(x), (int)lroundf(y)),
                        mr_cell(g, (int)lroundf(nx), (int)lroundf(ny)) };
        int segn = densify(g, pair, 2, seg, 64);
        int blocked = 0;
        for (int q = 0; q < segn; q++) if (heights[seg[q]] <= 0.0f) { blocked = 1; break; }
        if (blocked) break;
        for (int q = 0; q < segn && len < cap; q++) {
            if (len == 0 || out[len - 1] != seg[q]) out[len++] = seg[q];
        }
        x = nx; y = ny;
    }
    return len;
}

/* 横截面核：按宽度与纬度取缓存 */
typedef struct { float radius,width,c; int *offs; float *vals; int n; uint32_t used; } MrKernel;

static int build_kernel(MrKernel *k, float width, float c) {
    k->width = width;
    k->radius = width * 2.8f;
    k->c = c;
    int rx = (int)ceilf(k->radius / c), ry = (int)ceilf(k->radius);
    int cap = (2 * rx + 1) * (2 * ry + 1);
    k->offs = (int *)malloc((size_t)cap * 2 * sizeof(int));
    k->vals = (float *)malloc((size_t)cap * sizeof(float));
    k->n = 0;
    if (!k->offs || !k->vals) return 0;
    for (int dy = -ry; dy <= ry; dy++) {
        for (int dx = -rx; dx <= rx; dx++) {
            float d = hypotf((float)dx * c, (float)dy);
            if (d > k->radius) continue;
            float q = d / width;
            float value = 0.78f * expf(-q * q * 2.0f) + 0.22f * expf(-q * q * 0.35f);
            k->offs[k->n * 2 + 0] = dx;
            k->offs[k->n * 2 + 1] = dy;
            k->vals[k->n] = value;
            k->n++;
        }
    }
    return 1;
}

static void free_kernel(MrKernel *k) {
    free(k->offs);
    free(k->vals);
    k->offs = NULL;
    k->vals = NULL;
    k->n = 0;
}

static void raster_ridges(const MacroWorld *g, const float *lat_tab, MrRidge *ridges, int ridge_count,
                          float *field, const float *heights) {
    enum { KERNEL_SLOTS=64 };
    MrKernel cache[KERNEL_SLOTS]={0};
    uint32_t stamp=0;
    for (int r = 0; r < ridge_count; r++) {
        MrRidge *rd = &ridges[r];
        int total = rd->len > 1 ? rd->len - 1 : 1;
        float width = rd->width;
        for (int s = 0; s < rd->len; s++) {
            int i = rd->cells[s];
            int x = i % g->columns, y = i / g->columns;
            float along = (float)s / (float)total;
            float c = roundf(mr_lat(g, lat_tab, y) * 16.0f) / 16.0f;
            MrKernel *k = NULL;
            for (int q = 0; q < KERNEL_SLOTS; q++) {
                if (cache[q].n && cache[q].width == width && cache[q].c == c) {
                    k = &cache[q];
                    break;
                }
            }
            if (!k) {
                k=cache;
                for (int q=1;q<KERNEL_SLOTS;q++) if (cache[q].used<k->used) k=cache+q;
                free_kernel(k);
                if (!build_kernel(k,width,c)) {free_kernel(k);k->used=0;continue;}
            }
            k->used=++stamp;
            int start_joined = rd->start_joined, end_joined = rd->end_joined;
            float taper = fminf(start_joined ? 1.0f : qlcg_smooth01f(along / 0.12f),
                                end_joined ? 1.0f : qlcg_smooth01f((1.0f - along) / 0.18f));
            float envelope = (rd->kind == 1) ? (1.0f - 0.65f * qlcg_smooth01f(along))
                                             : (0.88f + 0.12f * sinf(3.14159265f * along));
            float pass = 1.0f;
            if (rd->pass >= 0) {
                float u = fabsf((float)(s - rd->pass)) / fmaxf(2.0f, width * 1.8f / c);
                if (u < 1.0f) pass = 0.46f + 0.54f * qlcg_smooth01f(u);
            }
            float amplitude = rd->amplitude * taper * envelope * pass;
            for (int q = 0; q < k->n; q++) {
                int yy = y + k->offs[q * 2 + 1];
                if (yy < 0 || yy >= g->rows) continue;
                int xx = x + k->offs[q * 2];
                if (xx < 0) xx += g->columns;
                else if (xx >= g->columns) xx -= g->columns;
                int j = yy * g->columns + xx;
                if (heights[j] <= 0.0f) continue;
                float value = amplitude * k->vals[q];
                if (value > field[j]) field[j] = value;
            }
        }
    }
    for (int q = 0; q < KERNEL_SLOTS; q++) free_kernel(&cache[q]);
}

/* 高原/盆地地貌 */
static void raster_landform(const MacroWorld *g, const float *lat_tab, const float *form, float *field,
                            const float *heights) {
    float x = form[0], y = form[1], tx = form[2], ty = form[3];
    float nx = form[4], ny = form[5], length = form[6], width = form[7];
    float amplitude = form[8];
    int kind = (int)form[9];
    float c = mr_lat(g, lat_tab, (int)y);
    float radius = hypotf(length, width);
    int rx = (int)ceilf(radius / c), ry = (int)ceilf(radius);
    int cx = (int)lroundf(x), cy = (int)lroundf(y);
    for (int dy = -ry; dy <= ry; dy++) {
        int yy = cy + dy;
        if (yy < 0 || yy >= g->rows) continue;
        for (int dx = -rx; dx <= rx; dx++) {
            int xx = cx + dx;
            int i = yy * g->columns + mr_wrap(xx, g->columns);
            if (heights[i] <= 0.0f) continue;
            float px = mr_delta(dx, g->columns) * c;
            float py = (float)dy;
            float u = (px * tx + py * ty) / length;
            float v = (px * nx + py * ny) / width;
            /* 椭圆边缘保留舍入余量 */
            if (u*u+v*v > 1.0f+4.0f*FLT_EPSILON) continue;
            float r = hypotf(u, v);
            if (r >= 1.0f) continue;
            float edge = 1.0f - qlcg_smooth01f((r - 0.48f) / 0.52f);
            float profile = (kind == 0) ? edge : (0.10f + 0.85f * qlcg_smooth01f(r / 0.72f)) * edge;
            float outlet = (kind == 2)
                ? 1.0f - 0.85f * (1.0f - qlcg_smooth01f(fabsf(u) / 0.3f)) * qlcg_smooth01f((v + 0.1f) / 0.8f)
                : 1.0f;
            float value = amplitude * profile * outlet;
            if (value > field[i]) field[i] = value;
        }
    }
}

float qlcg_build_mountain_ridges(MacroWorld *w) {
    if (!w) return 0.0f;
    int n = w->cell_count;
    float scale = qlcg_clampf((float)w->columns / 1024.0f, 0.3f, 1.0f);
    int gap = (int)fmaxf(2.0f, 6.0f * scale);

    int *nodes = (int *)malloc((size_t)MR_MAX_NODES * sizeof(int));
    MrChain *chains = (MrChain *)calloc(512, sizeof(MrChain));
    MrRidge *ridges = (MrRidge *)calloc(MR_MAX_RIDGES, sizeof(MrRidge));
    float *ridge_field = (float *)calloc((size_t)n, sizeof(float));
    float *region_field = (float *)calloc((size_t)n, sizeof(float));
    if (!nodes || !chains || !ridges || !ridge_field || !region_field) {
        free(nodes); free(chains); free(ridges); free(ridge_field); free(region_field);
        return 0.0f;
    }

    float lat_tab[1024];
    for (int y = 0; y < w->rows && y < 1024; y++) lat_tab[y] = mr_latitude(w, y);

    int node_count = belt_nodes(w, lat_tab, w->height, w->uplift, w->boundary, gap, nodes, MR_MAX_NODES);
    int chain_count = belt_chains(w, lat_tab, nodes, node_count, w->height, w->uplift, gap, chains, 512);

    int ridge_count = 0;
    int budget = w->columns * 10;
    for (int ci = 0; ci < chain_count && ridge_count < MR_MAX_RIDGES; ci++) {
        MrChain *ch = &chains[ci];
        int *path = (int *)malloc((size_t)(MR_MAX_NODES * 4) * sizeof(int));
        if (!path) continue;
        int path_len = densify(w, ch->cells, ch->len, path, MR_MAX_NODES * 4);
        if (path_len < 4) { free(path); continue; }

        float amplitude = roundf(600.0f + 1050.0f * qlcg_clampf(ch->level, 0.0f, 1.0f));
        float width = roundf(fmaxf(1.2f, (2.2f + ch->level * 0.7f) * scale) * 4.0f) / 4.0f;
        int pass = -1;
        if ((float)path_len > 24.0f * scale) {
            pass = (int)floorf((float)path_len * (0.36f + 0.28f * mr_random(path[0], w->opt.seed)));
        }
        int trunk=ridge_count;
        MrRidge *rd = &ridges[ridge_count++];
        rd->cells = path;
        rd->len = path_len;
        rd->cap = MR_MAX_NODES * 4;
        rd->kind = 0;
        rd->parent = -1;
        rd->start_joined = ch->start_joined;
        rd->end_joined = ch->end_joined;
        rd->pass = pass;
        rd->amplitude = amplitude;
        rd->width = width;

        int mid = path[path_len / 2];
        int first = path[(int)((float)path_len * 0.2f)];
        int last = path[(int)((float)path_len * 0.8f)];
        int yy = mid / w->columns;
        float c = mr_lat(w, lat_tab, yy);
        float dx = mr_delta(last % w->columns - first % w->columns, w->columns) * c;
        float dy = (float)(last / w->columns - first / w->columns);
        float span = hypotf(dx, dy);
        if (span < 12.0f * scale || budget <= 0) continue;

        float tx = dx / span, ty = dy / span;
        float nx = 0.0f, ny = 0.0f;
        inland(w, lat_tab, w->height, mid, tx, ty, w->ridge_push_e, w->ridge_push_n, scale, &nx, &ny);

        float arm_len = fminf(42.0f * scale, fmaxf(15.0f * scale, span * 0.65f));
        int arms = 0;
        int count = span > 40.0f * scale ? 3 : 2;
        int arm_first[3] = {0}, arm_last[3] = {0};
        for (int k = 0; k < count && budget > 0; k++) {
            int at = (int)lroundf((0.2f + 0.6f * (float)k / (float)(count - 1)) * (float)(path_len - 1));
            int root = path[at];
            float angle = atan2f(ny, nx) + ((float)k / (float)(count - 1) - 0.5f) * 0.45f;
            float b_len = fminf(arm_len, (float)budget);
            int acap = (int)ceilf(b_len * 2.0f) * 8 + 65;
            if (acap > MR_MAX_NODES * 4) acap = MR_MAX_NODES * 4;
            int *acells = (int *)malloc((size_t)acap * sizeof(int));
            if (!acells) continue;
            int alen = branch(w, lat_tab, w->height, root, angle, b_len,
                              w->opt.seed, (0.5f - (float)k / (float)(count - 1)) * 0.35f,
                              acells, acap);
            if (alen < 4) { free(acells); continue; }
            budget -= alen;
            arms++;
            int arm=arms-1;
            arm_first[arm] = acells[0];
            arm_last[arm] = acells[alen - 1];
            if (ridge_count < MR_MAX_RIDGES) {
                MrRidge *br = &ridges[ridge_count++];
                br->cells = acells;
                br->len = alen;
                br->cap = acap;
                br->kind = 1;
                br->parent = trunk;
                br->start_joined = 1;
                br->end_joined = 0;
                br->pass = -1;
                br->amplitude = roundf(amplitude * 0.8f);
                br->width = fmaxf(1.0f, roundf(width * 0.72f * 4.0f) / 4.0f);
            } else {
                free(acells);
            }
        }
        if (arms < 2) continue;

        float reach = 1e9f;
        for (int k = 0; k < arms; k++) {
            float d = mr_distance(w, lat_tab, arm_first[k], arm_last[k]);
            if (d < reach) reach = d;
        }
        if (reach < 8.0f * scale) continue;

        float form[10];
        form[0] = (float)mr_wrap((int)lroundf((float)(mid % w->columns) + nx * reach * 0.42f / c), w->columns);
        form[1] = (float)yy + ny * reach * 0.42f;
        form[2] = tx; form[3] = ty; form[4] = nx; form[5] = ny;
        form[6] = span * 0.64f;
        form[7] = reach * 0.68f;
        form[8] = roundf(amplitude * 0.52f);
        form[9] = (mr_random(mid, w->opt.seed ^ 0x706c6174u) > 0.48f) ? 0.0f : 2.0f;
        raster_landform(w, lat_tab, form, region_field, w->height);
    }

    raster_ridges(w, lat_tab, ridges, ridge_count, ridge_field, w->height);

    float peak = 0.0f;
    for (int i = 0; i < n; i++) {
        float add = ridge_field[i] + region_field[i];
        if (add > peak) peak = add;
        w->height[i] += add;
    }
    soft_cap(w->height, n, 3000.0f, 300.0f);
    smooth_heights(w, w->height, 0.16f);

    for (int r = 0; r < ridge_count; r++) free(ridges[r].cells);
    for (int c = 0; c < chain_count; c++) free(chains[c].cells);
    free(nodes); free(chains); free(ridges);
    free(ridge_field); free(region_field);
    return peak;
}
