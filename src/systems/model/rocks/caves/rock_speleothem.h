#ifndef QLCG_ROCK_SPELEOTHEM_H
#define QLCG_ROCK_SPELEOTHEM_H

#include "systems/model/rocks/rock_builder.h"

typedef enum {
    SPELEOTHEM_STALACTITE, SPELEOTHEM_STALAGMITE, SPELEOTHEM_CURTAIN, SPELEOTHEM_KIND_COUNT
} SpeleothemKind;

enum { ROCK_SPELEOTHEM_BASE = 384, ROCK_SPELEOTHEM_VARIANTS = 2,
       ROCK_SPELEOTHEM_COUNT = SPELEOTHEM_KIND_COUNT * ROCK_SPELEOTHEM_VARIANTS };

static inline int qlcg_speleothem_index(int archetype) {
    unsigned index=(unsigned)archetype-ROCK_SPELEOTHEM_BASE;
    return index<ROCK_SPELEOTHEM_COUNT?(int)index:-1;
}

void qlcg_speleothem_build(int index, RockGeometry *out);

#endif
