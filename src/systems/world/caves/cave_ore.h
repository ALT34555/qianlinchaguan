#ifndef QLCG_CAVE_ORE_H
#define QLCG_CAVE_ORE_H

#include "world_caves.h"
#include "cave_works.h"
#include "systems/inventory/inventory.h"

typedef enum { CAVE_ORE_NONE, CAVE_ORE_COAL, CAVE_ORE_COPPER, CAVE_ORE_IRON } QlcgCaveOreKind;
#define CAVE_ORE_MASK(kind) ((kind) == CAVE_ORE_NONE ? 0u : 1u << ((kind) - 1))

typedef struct {
    float wx, wy, wz;
    float anchor_x,anchor_y,anchor_z,scale;
    float model_x,model_y,model_z,diameter,yaw;
    uint8_t mask,segment,element,count;
    uint16_t archetype;
    QlcgCaveOreKind kind;
} QlcgCaveOreInfo;

bool qlcg_cave_mine_summary(const struct MacroWorld *w, const QlcgCave *c, QlcgCaveOreInfo *out);
bool qlcg_cave_ore_node(const struct MacroWorld *w,const QlcgCave *c,unsigned segment,QlcgCaveOreInfo *out);
bool qlcg_cave_ore_element(const struct MacroWorld *w,const QlcgCave *c,unsigned segment,unsigned element,
                           QlcgCaveOreInfo *out);
bool qlcg_cave_ore_cluster_available(const struct MacroWorld *w,uint32_t id,unsigned segment,CavePoint anchor);
int qlcg_cave_ore_reachable_element(const struct MacroWorld *w,uint32_t id,unsigned segment,QlcgCaveOreKind kind,
                                   CavePoint anchor,CavePoint from,float reach);
void qlcg_cave_ore_place(const struct MacroWorld *w,QlcgCave *c);
bool qlcg_cave_ore_has_any(const struct MacroWorld *w,const QlcgCave *c);
void qlcg_cave_ore_props(struct RegionData *reg,const struct MacroWorld *w);
void qlcg_cave_ore_route_props(struct RegionData *reg,const struct MacroWorld *w);
InventoryItem qlcg_cave_ore_item(QlcgCaveOreKind ore);

#endif
