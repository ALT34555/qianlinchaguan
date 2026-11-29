#ifndef QLCG_LEGACY_BUILDING_ITEMS_H
#define QLCG_LEGACY_BUILDING_ITEMS_H

#include "../../../world_lot.h"
#include "items.h"

enum {
    HAND_FENCE = QLCG_BUILDING_ITEM_BASE,
    HAND_STONE_WALL,
    HAND_STEPS,
    HAND_DECK,
    HAND_LAMP,
    HAND_TIMBER,
    HAND_PLASTER,
    HAND_GATE,
    HAND_WIDE_GATE,
    HAND_WOOD_CHAIR,
    HAND_STUMP,
    HAND_POT,
    HAND_WOOD_TABLE,
    HAND_STONE_TABLE,
    HAND_TEA_CUP,
    HAND_STONE_STOOL,
    HAND_BAMBOO_SHELTER,
    HAND_TORCH
};

typedef struct {
    LpBuilder mesh;
    QlcgBuildingMaterialSpan *spans;
    unsigned count, capacity;
    bool failed;
} QlcgItemBuilder;

void qlcg_item_box(QlcgItemBuilder *builder, double x, double y, double z,
                   double half_x, double half_y, double half_z, QlcgBuildingMaterial material, LpRgb color);
void qlcg_item_prism(QlcgItemBuilder *builder, const double center[3], double rx, double rz,
                     double bottom, double top, int sides, QlcgBuildingMaterial material, LpRgb color);
void qlcg_item_cone(QlcgItemBuilder *builder, const double base[3], double rx, double rz,
                    double height, int sides, QlcgBuildingMaterial material, LpRgb color);
void qlcg_item_triangle(QlcgItemBuilder *builder, const double a[3], const double b[3],
                        const double c[3], QlcgBuildingMaterial material, LpRgb color);
void qlcg_item_quad(QlcgItemBuilder *builder, const double a[3], const double b[3],
                    const double c[3], const double d[3], QlcgBuildingMaterial material, LpRgb color);

static inline LpRgb qlcg_material_lp_rgb(QlcgBuildingMaterial material) {
    uint32_t c = qlcg_building_material_rgb(material);
    return (LpRgb){(unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c};
}

static inline LpRgb qlcg_material_lp_rgb_shade(QlcgBuildingMaterial material, double scale) {
    uint32_t c = qlcg_building_material_rgb(material);
    double r = ((c >> 16) & 255u) * scale;
    double g = ((c >> 8) & 255u) * scale;
    double b = (c & 255u) * scale;
    return (LpRgb){
        r > 255.0 ? 255.0 : (r < 0.0 ? 0.0 : r),
        g > 255.0 ? 255.0 : (g < 0.0 ? 0.0 : g),
        b > 255.0 ? 255.0 : (b < 0.0 ? 0.0 : b)
    };
}

void qlcg_item_legacy_wall(QlcgItemBuilder *builder, int id);
void qlcg_item_fitted_wall(QlcgItemBuilder *builder,int id,double width,double height);
void qlcg_item_legacy_fence(QlcgItemBuilder *builder, int id);
void qlcg_item_legacy_gate(QlcgItemBuilder *builder, int id);
void qlcg_item_legacy_seating(QlcgItemBuilder *builder, int id);
void qlcg_item_legacy_pot(QlcgItemBuilder *builder);
void qlcg_item_legacy_lamp(QlcgItemBuilder *builder);
void qlcg_item_lot_table(QlcgItemBuilder *builder, int id);
void qlcg_item_lot_tea_cup(QlcgItemBuilder *builder);
void qlcg_item_lot_stone_steps(QlcgItemBuilder *builder);
void qlcg_item_lot_bamboo_shelter(QlcgItemBuilder *builder);
void qlcg_item_torch(QlcgItemBuilder *builder);

extern const QlcgBuildingSocket qlcg_item_wood_seat[];
extern const QlcgBuildingSocket qlcg_item_stump_seat[];
extern const QlcgBuildingSocket qlcg_item_wood_table_seats[];
extern const QlcgBuildingSocket qlcg_item_stone_table_seats[];
extern const QlcgBuildingSocket qlcg_item_pot_socket[];
extern const QlcgBuildingSocket qlcg_item_stone_lamp[];
extern const QlcgBuildingSocket qlcg_item_torch_flame[];

#endif
