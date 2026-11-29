#ifndef QLCG_ITEMS_PREVIEW_INC
#define QLCG_ITEMS_PREVIEW_INC

#include "preview_builder.inc"
#include "tools/farm_preview.inc"
#include "kitchen/kitchen_preview.inc"
#include "materials/twig_preview.inc"
#include "tools/small_tools_preview.inc"

typedef struct {
    const char *id;
    const char *name;
    const char *category;
    void (*build)(PvMesh *m);
} PvItemEntry;

static const PvItemEntry pv_item_catalog[] = {
    {"inventory.preview:sickle",         "镰刀",         "farm",        pv_item_sickle},
    {"inventory.preview:billhook",       "柴刀",         "farm",        pv_item_billhook},
    {"inventory.preview:wok",            "炒锅",         "kitchen",     pv_item_wok},
    {"inventory.preview:frying_pan",     "平底锅",       "kitchen",     pv_item_frying_pan},
    {"inventory.preview:soup_pot",       "汤锅",         "kitchen",     pv_item_soup_pot},
    {"inventory.preview:saucepan",       "小汤锅",       "kitchen",     pv_item_saucepan},
    {"inventory.preview:chopping_board", "砧板",         "kitchen",     pv_item_chopping_board},
    {"inventory.preview:cleaver",        "菜刀",         "kitchen",     pv_item_cleaver},
    {"inventory.preview:pointed_knife",  "尖头刀",       "kitchen",     pv_item_pointed_knife},
    {"inventory.preview:boning_knife",   "剔骨刀",       "kitchen",     pv_item_boning_knife},
    {"inventory.preview:fruit_knife",    "水果刀",       "kitchen",     pv_item_fruit_knife},
    {"inventory.preview:soup_ladle",     "汤勺",         "kitchen",     pv_item_soup_ladle},
    {"inventory.preview:twig_straight",  "树枝·直木棍",  "misc",        pv_item_twig_straight},
    {"inventory.preview:twig_forked",    "树枝·丫杈枝",  "misc",        pv_item_twig_forked},
    {"inventory.preview:twig_hooked",    "树枝·弯钩枝",  "misc",        pv_item_twig_hooked},
    {"inventory.preview:twig_leafy",     "树枝·带叶嫩枝","misc",        pv_item_twig_leafy},
    {"inventory.preview:twig_gnarled",   "树枝·枯节柴枝","misc",        pv_item_twig_gnarled},
    {"inventory.preview:hammer",         "锤子",         "small_tools", pv_item_hammer},
    {"inventory.preview:saw",            "锯子",         "small_tools", pv_item_saw},
    {"inventory.preview:broom",          "扫帚",         "small_tools", pv_item_broom},
};

#endif
