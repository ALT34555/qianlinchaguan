#ifndef QLCG_ITEM_MODEL_H
#define QLCG_ITEM_MODEL_H

#include "systems/inventory/item_registry.h"

typedef struct { float x, y; } QlcgItemModelPoint;
typedef struct { float position[3], color[3]; } QlcgItemModelVertex;
typedef struct { float x, y, z, scale, c, s, tilt; } QlcgItemModelTransform;
typedef struct {
    QlcgItemModelVertex vertices[4096];
    int count;
    QlcgItemModelTransform transform;
    float grip[3];
} QlcgItemModelMesh;

void qlcg_item_model_pose(QlcgItemModelMesh *mesh, float x, float y, float z, float scale, float roll, float tilt);
void qlcg_item_model_point(const QlcgItemModelTransform *pose, QlcgItemModelPoint p, float depth, float out[3]);
void qlcg_item_model_build(QlcgItemModelMesh *mesh, InventoryItem item);
void qlcg_item_model_belt(QlcgItemModelMesh *mesh, InventoryItem suspended, float x_limit, float y_limit);
void qlcg_item_model_free(void);

#endif
