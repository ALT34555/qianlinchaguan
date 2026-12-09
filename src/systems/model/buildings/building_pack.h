#pragma once
#include <stdbool.h>
#include "systems/model/lp/lp_builder.h"

unsigned char *qlcg_building_pack_read(const char *name, unsigned offset,
                                      unsigned vertices, unsigned indices, bool wide);
void qlcg_building_pack_clear(void);
unsigned char *qlcg_building_float_pack_read(const char *name,unsigned offset,unsigned vertices,unsigned indices);
bool qlcg_building_pack_face_normals(LpGeometry *mesh);
