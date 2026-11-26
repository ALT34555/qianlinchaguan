#ifndef QLCG_DOLL_COMBAT_H
#define QLCG_DOLL_COMBAT_H

#include "core/config.h"
#include "systems/inventory/inventory.h"

typedef enum {
    DOLL_HIT_TORSO, DOLL_HIT_HEAD, DOLL_HIT_LEFT_HAND, DOLL_HIT_RIGHT_HAND,
    DOLL_HIT_LEFT_LEG, DOLL_HIT_RIGHT_LEG, DOLL_HIT_LEFT_FOOT, DOLL_HIT_RIGHT_FOOT, DOLL_HIT_PARTS
} QlcgDollHitPart;

enum {
    DOLL_COMBAT_QUIET = 8, DOLL_WOUND_LIGHT = 180, DOLL_WOUND_MAX = 720,
    DOLL_BLEED_LIGHT = 8, DOLL_BLEED_MAX = 24, DOLL_UNCONSCIOUS_MAX = 6,
    DOLL_HIT_MIN = 40, DOLL_HIT_MAX = 180, DOLL_AILMENT_SLOTS = 6,
    DOLL_TRAUMA_BLEED = 1u<<0, DOLL_TRAUMA_HEMORRHAGE = 1u<<1,
    DOLL_TRAUMA_UNCONSCIOUS = 1u<<2, DOLL_TRAUMA_HEAD = 1u<<3
};

typedef struct {
    uint16_t limb[4];
    uint8_t bleeding, unconscious, capacity, spent, quiet;
    uint8_t bout_spent, trauma_flags, heal_accum;
    bool struck;
} QlcgDollCombat;

struct QlcgDollLifeResident;
int qlcg_doll_attack_power(InventoryItem item);
int qlcg_doll_attack_cooldown(InventoryItem item);
float qlcg_doll_attack_reach(InventoryItem item);
InventoryDamageType qlcg_doll_damage_type(InventoryItem item);
int qlcg_doll_armor_pen(InventoryItem item);
InventorySlot qlcg_doll_armor_slot(QlcgDollHitPart part);
int qlcg_doll_part_armor(const struct QlcgDollLifeResident *r,QlcgDollHitPart part);
float qlcg_doll_trait_strength(uint32_t id);
float qlcg_doll_trait_vitality(uint32_t id);
float qlcg_doll_trait_dexterity(uint32_t id);
int qlcg_doll_hit_capacity(const struct QlcgDollLifeResident *r);
int qlcg_doll_hit_capacity_for(const struct QlcgDollLifeResident *r,DollQuality quality);
double qlcg_doll_combat_trauma_loss(const QlcgDollCombat *c,DollQuality quality);
int qlcg_doll_combat_hit(struct QlcgDollLifeResident *r,QlcgDollHitPart part,int power,bool edged,uint32_t roll);
int qlcg_doll_combat_hit_ex(struct QlcgDollLifeResident *r,QlcgDollHitPart part,int power,
                            InventoryDamageType dmg_type,int armor_pen,DollQuality quality,uint32_t roll);
void qlcg_doll_combat_advance(struct QlcgDollLifeResident *r,int64_t minutes);
void qlcg_doll_combat_advance_for(struct QlcgDollLifeResident *r,int64_t minutes,DollQuality quality,bool sheltered_rest);
double qlcg_doll_bleed_rate(const struct QlcgDollLifeResident *r);
double qlcg_doll_bleed_rate_for(const struct QlcgDollLifeResident *r,DollQuality quality);
int64_t qlcg_doll_combat_span(const QlcgDollCombat *c,int64_t minutes);
int64_t qlcg_doll_combat_span_for(const struct QlcgDollLifeResident *r,int64_t minutes,bool sheltered_rest);
float qlcg_doll_leg_speed(const QlcgDollCombat *c);
float qlcg_doll_hand_strength(const QlcgDollCombat *c,bool left);
const char *qlcg_doll_ailment(const QlcgDollCombat *c,int slot);
int qlcg_doll_condition_grade(const struct QlcgDollLifeResident *r);
const char *qlcg_doll_grade_name(int grade);

#endif
