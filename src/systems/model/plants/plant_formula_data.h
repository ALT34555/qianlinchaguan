#ifndef QLCG_PLANT_FORMULA_DATA_H
#define QLCG_PLANT_FORMULA_DATA_H

#include "systems/model/lp/lp_builder.h"

enum {
    QLCG_GROWTH_BLADES, QLCG_GROWTH_FERN, QLCG_GROWTH_ROSETTE, QLCG_GROWTH_SUCCULENT,
    QLCG_GROWTH_BAMBOO, QLCG_GROWTH_REED, QLCG_GROWTH_BRAMBLE, QLCG_GROWTH_ARCHING,
    QLCG_GROWTH_SHRUB, QLCG_GROWTH_DENSE_SHRUB,
    QLCG_GROWTH_BLOSSOM_TREE, QLCG_GROWTH_FORB, QLCG_GROWTH_LOTUS, QLCG_GROWTH_GRAIN,
    QLCG_GROWTH_PAD, QLCG_GROWTH_ROOT_CROP, QLCG_GROWTH_VINE, QLCG_GROWTH_CONIFER,
    QLCG_GROWTH_WEEPING_TREE, QLCG_GROWTH_COLUMN_TREE,
    QLCG_GROWTH_WIDE_TREE, QLCG_GROWTH_PALM, QLCG_GROWTH_TREE, QLCG_GROWTH_SUBMERGED,
    QLCG_GROWTH_FUNGUS, QLCG_GROWTH_SEA_BLADE, QLCG_GROWTH_SEA_BRANCH, QLCG_GROWTH_SEA_FAN,
    QLCG_GROWTH_SEA_WHORL,
};

enum {
    QLCG_PALETTE_HERBACEOUS, QLCG_PALETTE_XERIC, QLCG_PALETTE_AQUATIC, QLCG_PALETTE_MARINE_BROWN,
    QLCG_PALETTE_MARINE_RED, QLCG_PALETTE_FUNGAL,
    QLCG_PALETTE_DECIDUOUS, QLCG_PALETTE_DECIDUOUS_NEEDLE, QLCG_PALETTE_EVERGREEN, QLCG_PALETTE_NEEDLE,
    QLCG_PALETTE_TROPICAL,
};

enum {
    FORM_SITE_SNOW = 1, FORM_SITE_CLING = 2, FORM_SITE_SEED = 4, FORM_SITE_FRUIT = 8, FORM_SITE_CROP = 16, FORM_SITE_FIBER = 32, FORM_SITE_FIXED_LAYOUT = 64,
    FORM_HOST_LOG = 1 << LP_SOCKET_FUNGUS, FORM_HOST_TRUNK = 1 << LP_SOCKET_CLING,
};

typedef struct PlantSpeciesFormulaData {
    unsigned char architecture, palette, branches, leaves, sites;
    uint16_t hosts;
    const char *native_stem, *native_body, *native_accent;
} PlantSpeciesFormulaData;

/* 物种生长轮廓与季相配方宏 */
#define QLCG_SPECIES_FORMULA(category, species, growth, color, branches, leaves, sites, hosts) \
    const PlantSpeciesFormulaData qlcg_species_formula_##category##_##species = { \
        QLCG_GROWTH_##growth, QLCG_PALETTE_##color, branches, leaves, sites, hosts, NULL, NULL, NULL \
    }

/* 含原生器官配色的物种配方宏 */
#define QLCG_SPECIES_FORMULA_TONES(category, species, growth, color, branches, leaves, sites, hosts, stem, body, accent) \
    const PlantSpeciesFormulaData qlcg_species_formula_##category##_##species = { \
        QLCG_GROWTH_##growth, QLCG_PALETTE_##color, branches, leaves, sites, hosts, stem, body, accent \
    }

#endif
