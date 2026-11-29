#pragma once
#include <stdbool.h>

unsigned char *qlcg_building_pack_read(const char *name, unsigned offset,
                                      unsigned vertices, unsigned indices, bool wide);
void qlcg_building_pack_clear(void);
unsigned char *qlcg_building_float_pack_read(const char *name,unsigned offset,unsigned vertices,unsigned indices);
