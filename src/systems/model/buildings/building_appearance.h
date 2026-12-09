#ifndef QLCG_BUILDING_APPEARANCE_H
#define QLCG_BUILDING_APPEARANCE_H

#include "building_model.h"

enum { QLCG_WINDOW_PAPER_RGB = 0xf0e6cf };
/* 阵营染色记录通道，固定染色记录 RGB */
enum { QLCG_DYE_RGB = 0xffffff, QLCG_DYE_SET = 1u << 29, QLCG_FINISH_CUSTOM = 1u << 30 };
#define QLCG_DYE_FACTION (UINT32_C(1) << 31)
#define QLCG_DYE_FACTION_MAIN (QLCG_DYE_FACTION | QLCG_DYE_SET)
#define QLCG_DYE_FACTION_TRIM (QLCG_DYE_FACTION_MAIN | 1u)
#define QLCG_DYE_MASK (QLCG_DYE_FACTION_MAIN | QLCG_DYE_RGB)
enum { QLCG_MCTL_TEXTURE_STRENGTH, QLCG_MCTL_TRANSPARENCY, QLCG_MCTL_REFLECTIVITY,
       QLCG_MCTL_SMOOTHNESS, QLCG_MCTL_EMISSION, QLCG_MCTL_COUNT };
enum { QLCG_MATERIAL_CONTROL_BITS = 6, QLCG_MATERIAL_CONTROL_MAX = 63 };
enum { QLCG_MATERIAL_TEXTURE_SET = 1u << 30, QLCG_MATERIAL_TEXTURE_NONE = QLCG_BMAT_COUNT };
typedef uint64_t QlcgSurfaceFinish;
typedef struct { uint8_t value[QLCG_MCTL_COUNT],texture,texture_depth; } QlcgMaterialControls;
typedef struct QlcgSavedMaterial {
    uint32_t controls;
    uint8_t material,texture_depth;
} QlcgSavedMaterial;
typedef struct {
    uint32_t mask;
    QlcgSurfaceFinish slots[QLCG_BMAT_COUNT];
    uint8_t texture_depths[QLCG_BMAT_COUNT];
} QlcgBuildingAppearance;

uint32_t qlcg_building_surface_mask(const QlcgBuildingModel *model);
uint32_t qlcg_building_surface_rgb(const QlcgBuildingModel *model, int source);
uint32_t qlcg_surface_dye_rgb(QlcgSurfaceFinish finish, uint32_t main_color, uint32_t trim_color);
int qlcg_surface_material(QlcgSurfaceFinish finish, int source);
QlcgSurfaceFinish qlcg_surface_replace(QlcgSurfaceFinish finish, int source, int material);
QlcgSurfaceFinish qlcg_surface_custom(QlcgSurfaceFinish finish, uint32_t controls);
bool qlcg_surface_assign(QlcgBuildingAppearance *appearance, int source, QlcgSurfaceFinish finish);
bool qlcg_surface_assign_with_depth(QlcgBuildingAppearance *appearance, int source, QlcgSurfaceFinish finish, uint8_t depth);
QlcgMaterialControls qlcg_surface_controls(QlcgSurfaceFinish finish, int source, uint8_t depth);
int qlcg_material_texture(QlcgMaterialControls controls, int material);
uint32_t qlcg_material_pack(QlcgMaterialControls controls);
bool qlcg_saved_material_valid(QlcgSavedMaterial material);

#endif
