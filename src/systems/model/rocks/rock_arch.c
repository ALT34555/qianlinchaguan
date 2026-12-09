/* 岩石原型分派 */
#include "systems/model/rocks/archetypes/common.h"

#include <string.h>

static const struct { const char *name; RockArchFn fn; } ARCH_TABLE[] = {
    { "deadwood", qlcg_rock_arch_deadwood },
    { "boulder", qlcg_rock_arch_boulder },
    { "block", qlcg_rock_arch_block },
    { "rubble", qlcg_rock_arch_rubble },
    { "slab", qlcg_rock_arch_slab }, { "ledge", qlcg_rock_arch_ledge }, { "shard", qlcg_rock_arch_shard },
    { "spire", qlcg_rock_arch_spire }, { "stub", qlcg_rock_arch_stub }, { "floe", qlcg_rock_arch_floe },
    { "escarpment", qlcg_rock_arch_mega }, { "landmark", qlcg_rock_arch_mega },
    { "stoneForest", qlcg_rock_arch_stone_forest },
};

RockArchFn qlcg_rock_arch_fn(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < (int)(sizeof(ARCH_TABLE) / sizeof(ARCH_TABLE[0])); i++)
        if (strcmp(ARCH_TABLE[i].name, name) == 0) return ARCH_TABLE[i].fn;
    return NULL;
}

int qlcg_rock_arch_build(const RockBuildDef *def, RockGeometry *out) {
    RockArchFn fn = qlcg_rock_arch_fn(def->archetype);
    if (!fn) return 0;
    LpRng rng;
    qlcg_lp_rng_seed(&rng, (uint32_t)(def->build_seed ^ def->shape_seed));
    RockBuilder b;
    qlcg_rock_builder_init(&b, &rng);
    fn(&b, def);
    qlcg_rock_build(&b, out);
    qlcg_rock_builder_free(&b);
    if (out->vertex_count > 0 && def->height_m > 0.0 && def->form == ROCK_FORM_OUTCROP)
        qlcg_rock_geometry_scale(out, def->height_m / out->height);
    return out->vertex_count > 0;
}
