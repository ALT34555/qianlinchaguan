#include "building_appearance.h"

_Static_assert(QLCG_BMAT_COUNT <= 31, "material override encoding");
_Static_assert(QLCG_MCTL_COUNT * QLCG_MATERIAL_CONTROL_BITS < 32, "material control encoding");

static bool valid_controls(uint32_t controls) {
    return !(controls & (1u<<31)) && (!(controls&QLCG_MATERIAL_TEXTURE_SET) ||
        (controls&QLCG_MATERIAL_CONTROL_MAX)<=QLCG_MATERIAL_TEXTURE_NONE);
}

static bool valid_texture_depth(uint32_t controls,uint8_t depth) {
    unsigned texture=controls&QLCG_MATERIAL_CONTROL_MAX;
    return !depth || (depth<=QLCG_MATERIAL_CONTROL_MAX &&
        ((controls&QLCG_MATERIAL_TEXTURE_SET)?texture!=QLCG_MATERIAL_TEXTURE_NONE:texture!=0));
}

uint32_t qlcg_material_pack(QlcgMaterialControls controls) {
    uint32_t packed = 0;
    for (int i = 0; i < QLCG_MCTL_COUNT; i++)
        packed |= (uint32_t)(controls.value[i] & QLCG_MATERIAL_CONTROL_MAX) << (i * QLCG_MATERIAL_CONTROL_BITS);
    if(controls.texture)
        packed=(packed&~(uint32_t)QLCG_MATERIAL_CONTROL_MAX)|QLCG_MATERIAL_TEXTURE_SET|(controls.texture-1u);
    return packed;
}

int qlcg_material_texture(QlcgMaterialControls controls,int material) {
    if(controls.texture) return controls.texture-1;
    return controls.value[QLCG_MCTL_TEXTURE_STRENGTH]?material:QLCG_MATERIAL_TEXTURE_NONE;
}

bool qlcg_saved_material_valid(QlcgSavedMaterial material) {
    return material.material < QLCG_BMAT_COUNT && valid_controls(material.controls) &&
        valid_texture_depth(material.controls,material.texture_depth);
}

uint32_t qlcg_building_surface_mask(const QlcgBuildingModel *model) {
    if (!model) return 0;
    if (!model->material_span_count) return 1u << QLCG_BMAT_OTHER;
    uint32_t mask = 0;
    for (unsigned i = 0; i < model->material_span_count; i++)
        mask |= 1u << qlcg_material_code(model->material_spans[i]);
    return mask;
}

uint32_t qlcg_building_surface_rgb(const QlcgBuildingModel *model, int source) {
    const LpGeometry *g = model->geometry;
    if (!g || !g->colors || !g->index_count) return 0xffffff;
    int first = 0;
    for (unsigned i = 0; i < model->material_span_count; i++) {
        if ((int)qlcg_material_code(model->material_spans[i]) == source) break;
        first += 3 * (int)qlcg_material_triangles(model->material_spans[i]);
    }
    if (first >= g->index_count) return 0xffffff;
    const unsigned char *rgb = g->colors + 3 * g->indices[first];
    return ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
}

int qlcg_surface_material(QlcgSurfaceFinish finish, int source) {
    unsigned code = (finish >> 24) & 31u;
    return code ? (int)code - 1 : source;
}

uint32_t qlcg_surface_dye_rgb(QlcgSurfaceFinish finish, uint32_t main_color, uint32_t trim_color) {
    if (finish & QLCG_DYE_FACTION)
        return ((finish & 1u) ? trim_color : main_color) & QLCG_DYE_RGB;
    return (uint32_t)finish & QLCG_DYE_RGB;
}

QlcgSurfaceFinish qlcg_surface_replace(QlcgSurfaceFinish finish, int source, int material) {
    if ((unsigned)material >= QLCG_BMAT_COUNT) return finish;
    return (finish & QLCG_DYE_MASK) |
        (material == source ? 0u : ((uint32_t)material + 1u) << 24);
}

QlcgSurfaceFinish qlcg_surface_custom(QlcgSurfaceFinish finish, uint32_t controls) {
    return (uint32_t)finish | QLCG_FINISH_CUSTOM | ((uint64_t)controls << 32);
}

QlcgMaterialControls qlcg_surface_controls(QlcgSurfaceFinish finish, int source, uint8_t depth) {
    if (!(finish & QLCG_FINISH_CUSTOM)) {
        int material = qlcg_surface_material(finish, source);
        const QlcgBuildingMaterialInfo *info = qlcg_building_material_info((QlcgBuildingMaterial)material);
        if (!info) return (QlcgMaterialControls){0};
        bool textured = info->texture < QLCG_BMAT_COUNT;
        return (QlcgMaterialControls){
            .value = {textured ? 44 : 0, info->transparency, info->reflectivity, info->smoothness, info->emission},
            .texture = (uint8_t)(info->texture + 1u),
            .texture_depth = textured ? info->texture_depth : 0
        };
    }
    QlcgMaterialControls controls = {.texture_depth=depth};
    for (int i = 0; i < QLCG_MCTL_COUNT; i++)
        controls.value[i] = (uint8_t)((finish >> (32 + i * QLCG_MATERIAL_CONTROL_BITS)) & QLCG_MATERIAL_CONTROL_MAX);
    if((finish>>32)&QLCG_MATERIAL_TEXTURE_SET) {
        int texture=controls.value[QLCG_MCTL_TEXTURE_STRENGTH];
        controls.texture=(uint8_t)(texture+1);
        controls.value[QLCG_MCTL_TEXTURE_STRENGTH]=texture==QLCG_MATERIAL_TEXTURE_NONE?0:44;
    }
    return controls;
}

bool qlcg_surface_assign_with_depth(QlcgBuildingAppearance *appearance, int source, QlcgSurfaceFinish finish, uint8_t depth) {
    uint32_t controls = (uint32_t)(finish >> 32);
    uint32_t dye = (uint32_t)finish & QLCG_DYE_MASK;
    if ((unsigned)source >= QLCG_BMAT_COUNT ||
        ((dye & QLCG_DYE_FACTION) && dye != QLCG_DYE_FACTION_MAIN && dye != QLCG_DYE_FACTION_TRIM) ||
        (!(finish & QLCG_FINISH_CUSTOM) && controls) || !valid_controls(controls) ||
        !valid_texture_depth(controls,depth) ||
        (!(finish & QLCG_DYE_SET) && (finish & QLCG_DYE_RGB))) return false;
    unsigned code = (finish >> 24) & 31u;
    if (code > QLCG_BMAT_COUNT || code == (unsigned)source + 1) return false;
    appearance->slots[source] = finish;
    appearance->texture_depths[source] = depth;
    uint32_t bit = 1u << source;
    appearance->mask = finish ? appearance->mask | bit : appearance->mask & ~bit;
    return true;
}

bool qlcg_surface_assign(QlcgBuildingAppearance *appearance, int source, QlcgSurfaceFinish finish) {
    return qlcg_surface_assign_with_depth(appearance,source,finish,0);
}
