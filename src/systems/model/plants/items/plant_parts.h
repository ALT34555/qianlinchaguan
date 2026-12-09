/* 复用植物器官部件（Y朝上，弧度制） */
#ifndef QLCG_PLANT_PARTS_H
#define QLCG_PLANT_PARTS_H

#include "systems/model/lp/lp_builder.h"

typedef enum { CROWN_PINE, CROWN_NEEDLE, CROWN_TREE, CROWN_SHRUB } PlantCrownKind;
enum { PINE_SPIRE = 32, PINE_NARROW_TIER, PINE_MEDIUM_TIER, PINE_BROAD_TIER };
typedef enum {
    LEAF_OVATE, LEAF_HEART, LEAF_LANCE, LEAF_NEEDLE, LEAF_ELLIPTIC,
    LEAF_LINEAR, LEAF_FAN, LEAF_OBOVATE, LEAF_BLADE, LEAF_PAD
} PlantLeafShape;
typedef enum { CENTER_DISC, CENTER_DOME, CENTER_CONE, CENTER_CUP } PlantCenterKind;
typedef enum { STEM_HERB, STEM_TRUNK, STEM_VINE } PlantStemKind;
enum { STEM_LOD_TRIANGLES = 6, PETIOLE_LOD_TRIANGLES = 4 };
typedef enum {
    FRUIT_BERRY, FRUIT_DRUPE, FRUIT_POD, FRUIT_POME, FRUIT_CAPSULE,
    FRUIT_GRAIN, FRUIT_AGGREGATE, FRUIT_CONE
} PlantFruitKind;
typedef enum { ROOT_BASE, ROOT_WOOD, ROOT_FORK, ROOT_BUTTRESS, ROOT_AERIAL } PlantRootKind;

/* 树冠半径与附着点起算高度 */
void qlcg_part_crown(LpBuilder *b, PlantCrownKind kind, unsigned variant, const double at[3],
                     double rx, double height, double rz, double bearing, LpRgb color);
typedef struct {
    double fan, width, tilt, phase, spot_size;
    int sides;
    LpRgb skin, rim, gills, spots;
} PlantCapStyle;
void qlcg_part_mushroom_cap(LpBuilder *b, const double at[3], double radius, double crown_ratio,
                            double bearing, const PlantCapStyle *style);
/* 叶全宽与起落高，支持0/3/5/7裂 */
void qlcg_part_leaf(LpBuilder *b, PlantLeafShape shape, unsigned lobes, const double at[3],
                    double bearing, double length, double width, double rise, double droop,
                    LpRgb color, int mat);
void qlcg_part_blade(LpBuilder *b, const double at[3], double bearing, double length,
                     double width, double rise, double droop, LpRgb color, LpRgb rib, int mat);
void qlcg_part_rosette_leaf(LpBuilder *b, const double at[3], double bearing,
                            double length, double width, double rise, double curl, LpRgb color);
/* 沿中脉拼接的羽叶双侧半宽 */
void qlcg_part_frond_segment(LpBuilder *b, const double from[3], const double to[3],
                             double bearing, double width, double end_width, LpRgb color,
                             double midpoint[3]);
void qlcg_part_pad(LpBuilder *b, const double at[3], double radius, double bearing,
                   double rim_height, int notch, LpRgb color, LpRgb vein, int mat);
void qlcg_part_lotus_leaf(LpBuilder *b, const double at[3], double radius, double rise,
                         double bearing, LpRgb color, LpRgb vein);
void qlcg_part_thallus(LpBuilder *b, const double at[3], double spread, double depth,
                      int bands, int sectors, int lobes, int cups, LpRgb thallus,
                      LpRgb rim, LpRgb underside);
void qlcg_part_center(LpBuilder *b, PlantCenterKind kind, const double at[3],
                      double radius, double height, LpRgb color, int mat);
void qlcg_part_bell(LpBuilder *b, unsigned variant, const double at[3], double bearing,
                    double size, LpRgb color);
/* 弯曲茎段保持两端附着，含尖端比 */
void qlcg_part_stem(LpBuilder *b, PlantStemKind kind, unsigned variant,
                    const double from[3], const double to[3], double radius, double taper,
                    double bearing, LpRgb color);
void qlcg_part_stem_mat(LpBuilder *b, PlantStemKind kind, unsigned variant,
                        const double from[3], const double to[3], double radius, double taper,
                        double bearing, LpRgb color, int mat);
/* 按既有双端关节原地重筑简模茎 */
void qlcg_part_stem_lod(LpBuilder *b, unsigned instance, int triangles, LpRgb color);
void qlcg_part_stipe_skirt(LpBuilder *b, const double bend[3], const double top[3],
                          double radius, double flare, LpRgb color, int sides);
/* 圆柱茎段，支持仅查询或附带法线 */
int qlcg_part_stem_section(LpBuilder *b, const double from[3], const double to[3],
                           double radius, double taper, int sides, double bearing,
                           LpRgb color, double normals[][3]);
void qlcg_part_fork(LpBuilder *b, unsigned variant, const double from[3], const double joint[3],
                    const double tip_a[3], const double tip_b[3], double radius, LpRgb color);
/* 果实三轴半径与附着材质 */
void qlcg_part_fruit(LpBuilder *b, PlantFruitKind kind, unsigned variant, const double at[3],
                     double rx, double ry, double rz, double bearing, LpRgb color, int mat);
void qlcg_part_gourd(LpBuilder *b, unsigned variant, const double at[3], double length,
                     double bearing, LpRgb color, int simple);
void qlcg_part_lotus_pod(LpBuilder *b, const double at[3], double radius, double height,
                        double bearing, LpRgb color, int mat);
void qlcg_part_root(LpBuilder *b, PlantRootKind kind, unsigned variant, const double at[3],
                    double radius, double height, double bearing, LpRgb color);
/* 三支撑点弯曲支柱根，支持单实例LOD */
void qlcg_part_prop_root(LpBuilder *b, unsigned variant, const double from[3],
                         const double knee[3], const double to[3], double radius,
                         double taper, double bearing, LpRgb color);
void qlcg_part_aerial_root(LpBuilder *b, unsigned variant, const double from[3], const double to[3],
                          double radius, double taper, double bearing, LpRgb color);
void qlcg_part_taproot(LpBuilder *b, const double at[3], double radius, double depth,
                       double fullness, double bearing, LpRgb color, int mat);

#endif
