#ifndef QLCG_ROOF_MESH_H
#define QLCG_ROOF_MESH_H
#include <stdint.h>
#include "roof_shape.h"
#include "systems/model/buildings/items/item_geometry.h"

/* 高十一位存连续三角数减一，低五位存材质 */
typedef struct QlcgRoofRun { uint16_t first,count_mat; } QlcgRoofRun;
#define QLCG_ROOF_RUN(first, count, material) \
    ((QlcgRoofRun){(uint16_t)(first), (uint16_t)((((unsigned)(count)-1u)<<5)|((unsigned)(material)&31u))})
static inline unsigned qlcg_roof_run_count(const QlcgRoofRun *run) { return (run->count_mat>>5)+1u; }
static inline uint8_t qlcg_roof_run_material(const QlcgRoofRun *run) { return (uint8_t)(run->count_mat&31u); }
void qlcg_roof_prefab_geometry(const char *file,unsigned offset,LpGeometry *mesh);
int qlcg_roof_prefab_material(const LpGeometry *mesh,unsigned triangle);
bool qlcg_roof_bounds(const QlcgRoofSpec *spec,int kind,QlcgBuildingModel *model,double anchor[3]);
bool qlcg_roof_mesh(const QlcgRoofSpec *spec,int kind,const QlcgBuildingItem *style,QlcgItemBuilder *builder,
                    int material,bool keep_finishes);
void qlcg_roof_swatches_free(void);
#endif
