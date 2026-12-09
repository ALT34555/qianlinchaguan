/* 低模几何构建器，同 geometry.ts */
#ifndef QLCG_LP_BUILDER_H
#define QLCG_LP_BUILDER_H

#include "lp_math.h"

typedef enum {
    LP_ORGAN_NONE, LP_ORGAN_ROOT, LP_ORGAN_STEM, LP_ORGAN_CROWN, LP_ORGAN_LEAF,
    LP_ORGAN_PETAL, LP_ORGAN_CENTER, LP_ORGAN_FRUIT, LP_ORGAN_COUNT
} LpPlantOrgan;

typedef struct {
    double ports[4][3];
    double radius;
    unsigned port_count;
    unsigned flower;     /* 花冠序号，1起计，花瓣花心共用 */
} LpPlantInstance;

/* 单个多边形面 */
typedef struct {
    double        *pos;   /* 顶点数 * 3 */
    int            n;     /* 顶点数 */
    unsigned char  col[3];
    double         nrm[3];
    int            mat;
    int            wind;
    LpPlantOrgan   plant_organ;
    unsigned       plant_instance;  /* 器官实例号，1起计，0为原始面 */
} LpFace;

enum { LP_SOCKET_SNOW_CANOPY, LP_SOCKET_SNOW_GROUND, LP_SOCKET_FRUIT,
       LP_SOCKET_SNOW_SURFACE, LP_SOCKET_SEED, LP_SOCKET_FRUIT_FIBER,
       LP_SOCKET_FRUIT_CROP, LP_SOCKET_CLING, LP_SOCKET_FUNGUS, LP_SOCKET_KIND_COUNT,
       LP_SOCKET_AUTHORED_CAPACITY = 32, LP_CLING_SIDES = 2,
       LP_SOCKET_CAPACITY = LP_SOCKET_AUTHORED_CAPACITY + LP_CLING_SIDES };

typedef struct {
    double translation[3];
    int kind;
} LpSocket;

typedef struct {
    LpFace *faces;
    int     count;
    int     cap;
    LpSocket sockets[LP_SOCKET_AUTHORED_CAPACITY];
    int socket_count;
    double cling_height;
    LpPlantInstance *plant_instances;
    unsigned plant_instance_count, plant_instance_capacity;
} LpBuilder;

typedef struct {
    int mat;
    int start;
    int count;
} LpGroup;

typedef struct {
    float         *positions;  /* v*3 */
    float         *normals;    /* v*3 */
    unsigned char *colors;     /* v*3 */
    unsigned char *wind_parts; /* v   */
    uint32_t      *indices;    /* t*3 */
    int    vertex_count;
    int    triangle_count;
    int    index_count;
    double radius;
    double height;
    double min_y;
    LpGroup groups[4];
    int     group_count;
    LpSocket *sockets;
    int socket_count;
    const struct QlcgRoofRun *roof_runs;
    unsigned roof_run_count;
} LpGeometry;

/* 形状选项：NAN 未设，mat 用 -1 */
typedef struct {
    double rot_y, jitter, cap, floor_on, rings, squash;
    double radius_ratio, bend, both, pitch, cup, sides, tip_ratio;
    LpRng *rand;
    int    mat;
} LpOpts;

LpOpts qlcg_lp_opts(void);

void qlcg_lp_init(LpBuilder *b);
void qlcg_lp_clear(LpBuilder *b);
void qlcg_lp_free(LpBuilder *b);
void qlcg_lp_socket(LpBuilder *b, const double translation[3], int kind);

/* 归属新面至器官，保留嵌套标记 */
LpPlantInstance *qlcg_lp_plant_part(LpBuilder *b, int first, LpPlantOrgan organ,
                                   const double at[3], const double end[3], double radius);
void qlcg_lp_flower_group(LpBuilder *b, unsigned first_instance);

/* 提交面（外侧逆时针） */
void qlcg_lp_push(LpBuilder *b, const double *pos, int n, LpRgb col, int mat);

void qlcg_lp_triangle(LpBuilder *b, const double a[3], const double bb[3], const double c[3], LpRgb col, int mat);
void qlcg_lp_quad(LpBuilder *b, const double a[3], const double bb[3], const double c[3], const double d[3], LpRgb col, int mat);

void qlcg_lp_prism(LpBuilder *b, const double center[3], double rx, double rz,
                   double bottom, double top, double sides, LpRgb color, const LpOpts *o);

void qlcg_lp_cone(LpBuilder *b, const double base[3], double rx, double rz,
                  double height, double sides, LpRgb color, const LpOpts *o);

void qlcg_lp_dome(LpBuilder *b, const double center[3], double rx, double ry, double rz,
                  double sides, LpRgb color, const LpOpts *o);

void qlcg_lp_ico(LpBuilder *b, const double center[3], const double radius[3],
                 double sides, LpRgb color, const LpOpts *o);

void qlcg_lp_box(LpBuilder *b, const double center[3], const double size[3], LpRgb color, const LpOpts *o);

void qlcg_lp_petal(LpBuilder *b, const double center[3], double bearing, double length, double width,
                   LpRgb color, const LpOpts *o);

/* 打包并按材质槽分段 */
void qlcg_lp_build(LpBuilder *b, LpGeometry *out);
void qlcg_lp_geometry_free(LpGeometry *g);
void qlcg_lp_geometry_scale(LpGeometry *g, double scale);

#endif
