#ifndef QLCG_BUILDING_MATERIAL_H
#define QLCG_BUILDING_MATERIAL_H

#include <stdint.h>

typedef enum {
    QLCG_BMAT_FAMILY_METAL, QLCG_BMAT_FAMILY_WOOD, QLCG_BMAT_FAMILY_HIDE,
    QLCG_BMAT_FAMILY_STONE, QLCG_BMAT_FAMILY_MANUFACTURED, QLCG_BMAT_FAMILY_OTHER
} QlcgBuildingMaterialFamily;

typedef enum {
#define QLCG_MATERIAL(id, symbol, key, family, rgb, texture, depth, transparency, reflectivity, smoothness, emission) QLCG_BMAT_##symbol = id,
#include "systems/model/buildings/materials/metal.inc"
#include "systems/model/buildings/materials/wood.inc"
#include "systems/model/buildings/materials/hide.inc"
#include "systems/model/buildings/materials/stone.inc"
#include "systems/model/buildings/materials/manufactured.inc"
#include "systems/model/buildings/materials/other.inc"
#undef QLCG_MATERIAL
    QLCG_BMAT_COUNT = QLCG_BMAT_WATER + 1,
    QLCG_BMAT_NONE = QLCG_BMAT_COUNT
} QlcgBuildingMaterial;

typedef struct {
    const char *key;
    QlcgBuildingMaterial material;
    QlcgBuildingMaterialFamily family;
    uint32_t rgb;
    uint8_t texture, texture_depth, transparency, reflectivity, smoothness, emission;
} QlcgBuildingMaterialInfo;

/* 高十一位存连续三角数减一 */
typedef uint16_t QlcgBuildingMaterialSpan;
enum { QLCG_MATERIAL_SPAN_MAX = 2048 };
#define QLCG_MAT_RUN(triangles, symbol) ((QlcgBuildingMaterialSpan)((((triangles)-1u)<<5) | QLCG_BMAT_##symbol))

static inline QlcgBuildingMaterialSpan qlcg_material_span(unsigned triangles, QlcgBuildingMaterial material) {
    return (QlcgBuildingMaterialSpan)(((triangles - 1u) << 5) | (unsigned)material);
}
static inline unsigned qlcg_material_triangles(QlcgBuildingMaterialSpan span) { return (span >> 5) + 1u; }
static inline QlcgBuildingMaterial qlcg_material_code(QlcgBuildingMaterialSpan span) {
    return (QlcgBuildingMaterial)(span & 31u);
}

extern const QlcgBuildingMaterialSpan qlcg_building_material_pool[];

const QlcgBuildingMaterialInfo *qlcg_building_material_info(QlcgBuildingMaterial material);
const QlcgBuildingMaterialInfo *qlcg_building_material_by_key(const char *key);
const char *qlcg_building_material_family_key(QlcgBuildingMaterialFamily family);
uint32_t qlcg_building_material_rgb(QlcgBuildingMaterial material);

#endif
