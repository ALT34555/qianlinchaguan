#include "building_material.h"
#include <stddef.h>
#include <string.h>

static const QlcgBuildingMaterialInfo catalog[32] = {
#define QLCG_MATERIAL(id, symbol, key, family, color, tex, depth, trans, refl, smooth, emit) \
    [id] = {#key, QLCG_BMAT_##symbol, QLCG_BMAT_FAMILY_##family, color, \
            QLCG_BMAT_##tex, depth, trans, refl, smooth, emit},
#include "systems/model/buildings/materials/metal.inc"
#include "systems/model/buildings/materials/wood.inc"
#include "systems/model/buildings/materials/hide.inc"
#include "systems/model/buildings/materials/stone.inc"
#include "systems/model/buildings/materials/manufactured.inc"
#include "systems/model/buildings/materials/other.inc"
#undef QLCG_MATERIAL
};

const QlcgBuildingMaterialInfo *qlcg_building_material_info(QlcgBuildingMaterial material) {
    unsigned index=(unsigned)material;
    return index < 32 && catalog[index].key ? &catalog[index] : NULL;
}

const QlcgBuildingMaterialInfo *qlcg_building_material_by_key(const char *key) {
    if (!key) return NULL;
    for (size_t i=0; i<32; ++i)
        if (catalog[i].key && strcmp(key,catalog[i].key)==0) return &catalog[i];
    return NULL;
}

const char *qlcg_building_material_family_key(QlcgBuildingMaterialFamily family) {
    static const char *const labels[]={"metal","wood","hide","stone","manufactured","other"};
    return (unsigned)family < sizeof(labels)/sizeof(labels[0]) ? labels[family] : NULL;
}

uint32_t qlcg_building_material_rgb(QlcgBuildingMaterial material) {
    const QlcgBuildingMaterialInfo *info = qlcg_building_material_info(material);
    return info ? info->rgb : 0x948679u;
}

#include "building_material_pool.inc"
