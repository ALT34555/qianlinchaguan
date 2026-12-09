#ifndef QLCG_BUILDING_MODEL_H
#define QLCG_BUILDING_MODEL_H

#include "systems/model/lp/lp_builder.h"
#include "building_material.h"
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *name;
    float position[3];
    float quaternion[4];
    const char *plant_model;
    float plant_height;
    float seat_floor;
    float plant_root[3];  /* 架顶挂点到垄面根部的偏移 */
    const char *plant_state;
    uint16_t ground;
} QlcgBuildingSocket;

typedef struct {
    int start;
    int count;
    uint8_t side;
    uint8_t paint;
    bool polished_glass;
    uint16_t ground;
} QlcgBuildingDraw;

typedef struct {
    float x,z,half_x,half_z,bottom,top;
    bool rounded;
} BuildingCollider;

enum { QLCG_GROUND_RIGID=1, QLCG_GROUND_FOOT, QLCG_GROUND_DRAPE, QLCG_GROUND_HEM };
typedef struct {
    float x,z,foot_x,foot_z,bottom,top;
    uint8_t mode;
} QlcgBuildingGround;

typedef struct {
    BuildingCollider box;
    uint16_t ground;
} QlcgGroundCollider;

typedef struct {
    const QlcgBuildingGround *anchors;
    size_t anchor_count;
    const QlcgGroundCollider *colliders;
    size_t collider_count;
} QlcgBuildingGrounding;

typedef struct {
    const float *scalars;
    const void *boxes;
    const void *indices;
    bool wide_indices,wide_scalars;
} QlcgBuildingColliderPool;

typedef struct {
    const char *id;
    const char *name;
    const LpGeometry *geometry;
    float plot_size[3];
    float bounds_min[3];
    float bounds_max[3];
    const QlcgBuildingSocket *sockets;
    int socket_count;
    const QlcgBuildingDraw *draws;
    int draw_count;
    const char *pack;
    const char *unit_id;
    int kind;
    const void *collider_data; /* 有偏移时指向碰撞池，否则指向碰撞盒 */
    int collider_count;
    int material_price;
    const QlcgBuildingMaterialSpan *material_spans;
    unsigned material_span_count;
    unsigned packed_collider_offset; /* 碰撞序列从一开始编号 */
    const QlcgBuildingGrounding *grounding;
} QlcgBuildingModel;

extern const QlcgBuildingColliderPool qlcg_building_collision_pool;
extern const QlcgBuildingSocket qlcg_building_sockets[];
extern const QlcgBuildingDraw qlcg_building_draws[];

enum { QLCG_BUILDING_ROOM, QLCG_BUILDING_YARD, QLCG_BUILDING_DOOR, QLCG_BUILDING_ITEM };

int qlcg_building_model_count(void);
const QlcgBuildingModel *qlcg_building_model_info(int index);
const QlcgBuildingModel *qlcg_building_model_find_info(const char *id);
const QlcgBuildingModel *qlcg_building_model_at(int index);
const QlcgBuildingModel *qlcg_building_model_find(const char *id);
/* 读取原始盒不套用回退 */
static inline bool qlcg_building_stored_collider(const QlcgBuildingModel *model,int i,BuildingCollider *out) {
    if(!model || !out || !model->collider_data || (unsigned)i>=(unsigned)model->collider_count) return false;
    if(!model->packed_collider_offset) {
        *out=((const BuildingCollider *)model->collider_data)[i];
        return true;
    }
    const QlcgBuildingColliderPool *pool=model->collider_data;
    unsigned ordinal=model->packed_collider_offset-1+(unsigned)i;
    unsigned index=pool->wide_indices?((const uint16_t *)pool->indices)[ordinal]:((const uint8_t *)pool->indices)[ordinal];
    const float *v=pool->scalars;
    if(pool->wide_scalars) {
        const uint16_t *code=(const uint16_t *)pool->boxes+7*index;
        *out=(BuildingCollider){v[code[0]],v[code[1]],v[code[2]],v[code[3]],v[code[4]],v[code[5]],code[6]!=0};
        return true;
    }
    const uint8_t *code=(const uint8_t *)pool->boxes+7*index;
    *out=(BuildingCollider){v[code[0]],v[code[1]],v[code[2]],v[code[3]],v[code[4]],v[code[5]],code[6]!=0};
    return true;
}
bool qlcg_building_collider_at(const QlcgBuildingModel *model,int ordinal,BuildingCollider *out);
void qlcg_building_camps_free(void);

#endif
