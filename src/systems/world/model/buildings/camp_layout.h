#ifndef QLCG_CAMP_LAYOUT_H
#define QLCG_CAMP_LAYOUT_H
#include <stdint.h>
#include <stdbool.h>
#include "building_appearance.h"

enum { QLCG_PART_FLAT=1, QLCG_PART_SLOPE=2, QLCG_PART_ANCHOR=4, QLCG_PART_SURFACE=64 };
enum { QLCG_CAMP_SLOTS=4, QLCG_SETTLEMENT_PARTS=7 };
enum { QLCG_PART_PLANTINGS=12 };
typedef struct { uint16_t socket,species; } QlcgPartPlanting;
typedef struct {
    int model, slot, parent;
    float x,y,z,yaw,scale;
    unsigned flags;
    float base_y,slope_x,slope_z;
    uint16_t work_total,work_left;
    bool planned,primary_entrance;
    uint8_t planting_count;
    QlcgBuildingAppearance appearance;
    QlcgPartPlanting planting[QLCG_PART_PLANTINGS];
} QlcgSettlementPart;
typedef struct {
    int units[QLCG_CAMP_SLOTS], mask, count;
    QlcgSettlementPart parts[QLCG_SETTLEMENT_PARTS];
} QlcgCampLayout;

int qlcg_camp_pack_count(void);
const char *qlcg_camp_pack_id(int index);
int qlcg_camp_generate(int pack,uint32_t seed,QlcgCampLayout *out);
#endif
