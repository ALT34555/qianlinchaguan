#include "item_geometry.h"
#include <stdlib.h>

static void record_faces(QlcgItemBuilder *builder, int first, QlcgBuildingMaterial material) {
    unsigned triangles = 0;
    for (int i = first; i < builder->mesh.count; ++i)
        triangles += (unsigned)(builder->mesh.faces[i].n - 2);
    while (triangles && !builder->failed) {
        unsigned previous = 0;
        if (builder->count && qlcg_material_code(builder->spans[builder->count - 1]) == material) {
            previous = qlcg_material_triangles(builder->spans[builder->count - 1]);
            if (previous < QLCG_MATERIAL_SPAN_MAX) --builder->count;
            else previous = 0;
        }
        if (builder->count == builder->capacity) {
            unsigned capacity = builder->capacity ? builder->capacity * 2 : 4;
            QlcgBuildingMaterialSpan *spans = realloc(builder->spans, capacity * sizeof(*spans));
            if (!spans) {
                builder->failed = true;
                return;
            }
            builder->spans = spans;
            builder->capacity = capacity;
        }
        unsigned count = QLCG_MATERIAL_SPAN_MAX - previous;
        if (count > triangles) count = triangles;
        builder->spans[builder->count++] = qlcg_material_span(previous + count, material);
        triangles -= count;
    }
}

void qlcg_item_box(QlcgItemBuilder *builder, double x, double y, double z,
                   double hx, double hy, double hz, QlcgBuildingMaterial material, LpRgb color) {
    int first = builder->mesh.count;
    qlcg_lp_box(&builder->mesh, (double[]){x, y, z}, (double[]){hx, hy, hz}, color, NULL);
    record_faces(builder, first, material);
}

void qlcg_item_prism(QlcgItemBuilder *builder, const double center[3], double rx, double rz,
                     double bottom, double top, int sides, QlcgBuildingMaterial material, LpRgb color) {
    int first = builder->mesh.count;
    qlcg_lp_prism(&builder->mesh, center, rx, rz, bottom, top, sides, color, NULL);
    record_faces(builder, first, material);
}

void qlcg_item_cone(QlcgItemBuilder *builder, const double base[3], double rx, double rz,
                    double height, int sides, QlcgBuildingMaterial material, LpRgb color) {
    int first = builder->mesh.count;
    qlcg_lp_cone(&builder->mesh, base, rx, rz, height, sides, color, NULL);
    record_faces(builder, first, material);
}

void qlcg_item_triangle(QlcgItemBuilder *builder, const double a[3], const double b[3],
                        const double c[3], QlcgBuildingMaterial material, LpRgb color) {
    int first = builder->mesh.count;
    qlcg_lp_triangle(&builder->mesh, a, b, c, color, LP_MAT_SOLID);
    if (builder->mesh.count == first) builder->failed = true;
    record_faces(builder, first, material);
}

void qlcg_item_quad(QlcgItemBuilder *builder, const double a[3], const double b[3],
                    const double c[3], const double d[3], QlcgBuildingMaterial material, LpRgb color) {
    int first = builder->mesh.count;
    qlcg_lp_quad(&builder->mesh, a, b, c, d, color, LP_MAT_SOLID);
    if (builder->mesh.count != first + 2) builder->failed = true;
    record_faces(builder, first, material);
}
