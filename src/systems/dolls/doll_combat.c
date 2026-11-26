#include "doll_life.h"
#include "core/math_util.h"
#include <math.h>

static const double quality_cap_mult[DOLL_QUALITY_COUNT] = { 1.30, 1.15, 1.00, 0.88, 0.76 };
static const double quality_trauma_mult[DOLL_QUALITY_COUNT] = { 0.25, 0.55, 1.00, 1.65, 2.60 };
static const double quality_bleed_mult[DOLL_QUALITY_COUNT] = { 0.50, 0.75, 1.00, 1.35, 1.80 };

static int clamp_quality(DollQuality q) {
    return qlcg_clampi((int)q,0,DOLL_QUALITY_COUNT-1);
}

int qlcg_doll_attack_power(InventoryItem item) {
    if (item==INV_ITEM_NONE) return 5;
    const InventoryItemInfo *info=inventory_item_info(item);
    return info?info->attack_power:0;
}

int qlcg_doll_attack_cooldown(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    if (info && info->attack_cooldown_ms) return info->attack_cooldown_ms;
    return item==INV_ITEM_NONE?480:470;
}

float qlcg_doll_attack_reach(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    if (info && info->attack_reach_m>0) return info->attack_reach_m;
    if (item==INV_ITEM_NONE) return 2.0f;
    if (item==INV_ITEM_SAPLING) return 2.8f;
    return 3.4f;
}

InventoryDamageType qlcg_doll_damage_type(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    return info?(InventoryDamageType)info->damage_type:INV_DMG_BLUNT;
}

int qlcg_doll_armor_pen(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    return info?info->armor_pen:0;
}

InventorySlot qlcg_doll_armor_slot(QlcgDollHitPart part) {
    static const InventorySlot slots[DOLL_HIT_PARTS] = {
        [DOLL_HIT_TORSO]=INV_SLOT_BODY, [DOLL_HIT_HEAD]=INV_SLOT_HEAD,
        [DOLL_HIT_LEFT_HAND]=INV_SLOT_HANDS, [DOLL_HIT_RIGHT_HAND]=INV_SLOT_HANDS,
        [DOLL_HIT_LEFT_LEG]=INV_SLOT_LEGS, [DOLL_HIT_RIGHT_LEG]=INV_SLOT_LEGS,
        [DOLL_HIT_LEFT_FOOT]=INV_SLOT_FEET, [DOLL_HIT_RIGHT_FOOT]=INV_SLOT_FEET
    };
    return (unsigned)part<DOLL_HIT_PARTS?slots[part]:INV_SLOT_COUNT;
}

int qlcg_doll_part_armor(const QlcgDollLifeResident *r,QlcgDollHitPart part) {
    InventorySlot slot=qlcg_doll_armor_slot(part);
    if (!r || slot==INV_SLOT_COUNT || !inventory_equipment_works(&r->inventory,slot)) return 0;
    const InventoryItemInfo *info=inventory_item_info(inventory_equipped(&r->inventory,slot));
    return info?info->armor_rating:0;
}

static float trait_factor(uint32_t id,uint32_t salt) {
    if (!id) return 1.0f;
    return 0.88f+0.24f*(float)((qlcg_hash_u32(id^salt)&0xFFFFu)/65535.0);
}
float qlcg_doll_trait_strength(uint32_t id) { return trait_factor(id,0x517cc1b7u); }
float qlcg_doll_trait_vitality(uint32_t id) { return trait_factor(id,0x85ebca6bu); }
float qlcg_doll_trait_dexterity(uint32_t id) { return trait_factor(id,0xc2b2ae35u); }

int qlcg_doll_hit_capacity_for(const QlcgDollLifeResident *r,DollQuality quality) {
    double years=r->age_days/QLCG_DOLL_YEAR_DAYS;
    double growth=qlcg_clampd(years/QLCG_DOLL_ADULT_YEARS,0,1);
    double age_loss=qlcg_clampd((years-55)/35,0,1);
    double reserve=qlcg_clampd(r->durability/fmax(1,r->max_days),0,1);
    double raw=(60+25*growth+20*reserve-10*age_loss)*
        qlcg_doll_trait_vitality(r->id)*quality_cap_mult[clamp_quality(quality)];
    return qlcg_clampi((int)round(raw),DOLL_HIT_MIN,DOLL_HIT_MAX);
}

int qlcg_doll_hit_capacity(const QlcgDollLifeResident *r) {
    return qlcg_doll_hit_capacity_for(r,DOLL_QUALITY_NORMAL);
}

static void apply_hit_bleed(QlcgDollCombat *c,InventoryDamageType dmg_type,int percent,int eff_armor) {
    int minutes=0;
    int threshold_bonus=eff_armor/10;
    if (dmg_type==INV_DMG_SLASH || dmg_type==INV_DMG_CLEAVE) {
        if (percent>=6+threshold_bonus) minutes=percent>=19?14:4;
    } else if (dmg_type==INV_DMG_PIERCE) {
        if (percent>=9+threshold_bonus) minutes=percent>=22?12:4;
    } else if (percent>=26) {
        minutes=4;
    }
    if (!minutes) return;
    c->bleeding=(uint8_t)qlcg_clampi(c->bleeding+minutes,0,DOLL_BLEED_MAX);
    c->trauma_flags|=(c->bleeding>DOLL_BLEED_LIGHT)?DOLL_TRAUMA_HEMORRHAGE:DOLL_TRAUMA_BLEED;
}

int qlcg_doll_combat_hit_ex(QlcgDollLifeResident *r,QlcgDollHitPart part,int power,
                            InventoryDamageType dmg_type,int armor_pen,DollQuality quality,uint32_t roll) {
    if (!r || r->durability<=0 || power<=0 || (unsigned)part>=DOLL_HIT_PARTS) return 0;
    QlcgDollCombat *c=&r->combat;
    int q=clamp_quality(quality);
    int low=part==DOLL_HIT_HEAD?145:part==DOLL_HIT_TORSO?95:65;
    int high=part==DOLL_HIT_HEAD?175:part==DOLL_HIT_TORSO?110:85;
    int raw=(power*(low+(int)(roll%(unsigned)(high-low+1)))+50)/100;
    int eff_armor=qlcg_clampi(qlcg_doll_part_armor(r,part)-armor_pen,0,45);
    int damage=(raw*(100-eff_armor)+50)/100;
    if (damage<1) damage=1;
    if (!c->capacity) c->capacity=(uint8_t)qlcg_doll_hit_capacity_for(r,(DollQuality)q);
    int prev_spent=c->spent;
    c->struck=true;
    c->quiet=DOLL_COMBAT_QUIET;
    c->heal_accum=0;
    c->spent=(uint8_t)qlcg_clampi(c->spent+damage,0,c->capacity);
    c->bout_spent=(uint8_t)qlcg_clampi(c->bout_spent+(c->spent-prev_spent),0,c->spent);
    if (c->spent==c->capacity) {r->durability=0;return damage;}
    int percent=(100*damage+c->capacity/2)/c->capacity;
    if (part>=DOLL_HIT_LEFT_HAND) {
        int limb=part-DOLL_HIT_LEFT_HAND;
        if (part>=DOLL_HIT_LEFT_FOOT) limb-=2;
        uint16_t *wound=&c->limb[limb];
        *wound=(uint16_t)qlcg_clampi(*wound+percent*9,0,DOLL_WOUND_MAX);
    }
    apply_hit_bleed(c,dmg_type,percent,eff_armor);
    if (part==DOLL_HIT_HEAD && percent>=18) c->trauma_flags|=DOLL_TRAUMA_HEAD;
    int ko_pct=dmg_type==INV_DMG_BLUNT?22:28;
    if ((part==DOLL_HIT_HEAD && percent>=ko_pct) || c->spent*5>=c->capacity*4) {
        c->unconscious=DOLL_UNCONSCIOUS_MAX;
        c->trauma_flags|=DOLL_TRAUMA_UNCONSCIOUS;
        r->moving=false;
    }
    return damage;
}

int qlcg_doll_combat_hit(QlcgDollLifeResident *r,QlcgDollHitPart part,int power,bool edged,uint32_t roll) {
    return qlcg_doll_combat_hit_ex(r,part,power,edged?INV_DMG_SLASH:INV_DMG_BLUNT,0,DOLL_QUALITY_NORMAL,roll);
}

double qlcg_doll_combat_trauma_loss(const QlcgDollCombat *c,DollQuality quality) {
    if (!c || !c->capacity || !c->bout_spent) return 0;
    int q=clamp_quality(quality);
    double x1=fmin(0.995,(double)c->spent/c->capacity);
    int prev=c->spent>c->bout_spent?c->spent-c->bout_spent:0;
    double x0=fmin(x1,(double)prev/c->capacity);
    double base=1.2*((exp(7.5*x1)-1.0)-(exp(7.5*x0)-1.0));
    double mult=1.0;
    for (int i=0;i<4;i++) if (c->limb[i]) mult+=c->limb[i]>DOLL_WOUND_LIGHT?0.35:0.15;
    uint8_t flags=c->trauma_flags;
    if (c->bleeding>DOLL_BLEED_LIGHT) flags|=DOLL_TRAUMA_HEMORRHAGE;
    else if (c->bleeding) flags|=DOLL_TRAUMA_BLEED;
    if (c->unconscious) flags|=DOLL_TRAUMA_UNCONSCIOUS;
    if (flags&DOLL_TRAUMA_HEMORRHAGE) mult+=0.65;
    else if (flags&DOLL_TRAUMA_BLEED) mult+=0.25;
    if (flags&DOLL_TRAUMA_UNCONSCIOUS) mult+=0.50;
    if (flags&DOLL_TRAUMA_HEAD) mult+=0.35;
    if (mult>3.5) mult=3.5;
    return base*mult*quality_trauma_mult[q];
}

double qlcg_doll_bleed_rate_for(const QlcgDollLifeResident *r,DollQuality quality) {
    if (!r->combat.bleeding) return 0;
    int q=clamp_quality(quality);
    double base=r->max_days*(r->combat.bleeding>DOLL_BLEED_LIGHT?.0006:.0002);
    return base*quality_bleed_mult[q];
}

double qlcg_doll_bleed_rate(const QlcgDollLifeResident *r) {
    return qlcg_doll_bleed_rate_for(r,DOLL_QUALITY_NORMAL);
}

int64_t qlcg_doll_combat_span_for(const QlcgDollLifeResident *r,int64_t minutes,bool sheltered_rest) {
    const QlcgDollCombat *c=&r->combat;
    minutes=qlcg_doll_combat_span(c,minutes);
    if (!c->quiet && c->spent && !c->bleeding && r->satiety>0) {
        int gain=sheltered_rest?3:1;
        int heal=c->spent*2>=c->capacity?c->spent-((c->capacity-1)/2):c->spent;
        int64_t rem=(int64_t)heal*6-c->heal_accum;
        int64_t finish=(rem+gain-1)/gain;
        if (finish>0 && finish<minutes) minutes=finish;
    }
    return minutes;
}

int64_t qlcg_doll_combat_span(const QlcgDollCombat *c,int64_t minutes) {
    int bleed=c->bleeding>DOLL_BLEED_LIGHT?c->bleeding-DOLL_BLEED_LIGHT:c->bleeding;
    if (c->quiet && c->quiet<minutes) minutes=c->quiet;
    if (bleed && bleed<minutes) minutes=bleed;
    return minutes;
}

static int remaining(int value,int64_t minutes) {
    return minutes>=value?0:value-(int)minutes;
}

void qlcg_doll_combat_advance_for(QlcgDollLifeResident *r,int64_t minutes,DollQuality quality,bool sheltered_rest) {
    QlcgDollCombat *c=&r->combat;
    if (minutes<=0) return;
    int64_t wait_m=c->quiet>c->bleeding?c->quiet:c->bleeding;
    int64_t heal_minutes=minutes>wait_m?minutes-wait_m:0;
    if (c->quiet && minutes>=c->quiet) {
        QlcgDollCombat at=*c;
        int before=c->quiet-1;
        at.bleeding=(uint8_t)remaining(at.bleeding,before);
        at.unconscious=(uint8_t)remaining(at.unconscious,before);
        for (int i=0;i<4;i++) at.limb[i]=(uint16_t)remaining(at.limb[i],before);
        double loss=qlcg_doll_combat_trauma_loss(&at,quality);
        r->durability=loss>=r->durability?0:r->durability-loss;
        if (r->durability>0 && loss>=30.0) {
            int shock=qlcg_clampi((int)lround(30.0*log1p(loss/30.0)),30,450);
            r->will_shock=(uint16_t)qlcg_clampi(r->will_shock+shock,0,QLCG_LIFE_NEED_MAX);
        }
        c->bout_spent=c->trauma_flags=c->heal_accum=0;
    }
    c->quiet=(uint8_t)remaining(c->quiet,minutes);
    c->bleeding=(uint8_t)remaining(c->bleeding,minutes);
    c->unconscious=(uint8_t)remaining(c->unconscious,minutes);
    for (int i=0;i<4;i++) c->limb[i]=(uint16_t)remaining(c->limb[i],minutes);
    /* 脱战且止血后缓慢回血 */
    if (heal_minutes>0 && c->spent && r->durability>0 && r->satiety>0) {
        int gain=sheltered_rest?3:1;
        int64_t total=c->heal_accum+heal_minutes*gain;
        int64_t healed=total/6;
        if (healed>=c->spent) {
            c->spent=c->capacity=c->heal_accum=0;
        } else {
            c->spent=(uint8_t)(c->spent-(int)healed);
            c->heal_accum=(uint8_t)(total%6);
        }
    }
}

void qlcg_doll_combat_advance(QlcgDollLifeResident *r,int64_t minutes) {
    qlcg_doll_combat_advance_for(r,minutes,DOLL_QUALITY_NORMAL,false);
}

float qlcg_doll_leg_speed(const QlcgDollCombat *c) {
    if (c->unconscious) return 0;
    float speed=1;
    for (int i=2;i<4;i++) if (c->limb[i]) speed*=c->limb[i]>DOLL_WOUND_LIGHT?.65f:.85f;
    return speed;
}

float qlcg_doll_hand_strength(const QlcgDollCombat *c,bool left) {
    if (c->unconscious) return 0;
    int wound=c->limb[left?0:1];
    return wound>DOLL_WOUND_LIGHT?.55f:wound?.8f:1;
}

const char *qlcg_doll_ailment(const QlcgDollCombat *c,int slot) {
    static const char *const limbs[4][2]={
        {"doll.wound.leftHand","doll.wound.leftHandHeavy"},{"doll.wound.rightHand","doll.wound.rightHandHeavy"},
        {"doll.wound.leftLeg","doll.wound.leftLegHeavy"},{"doll.wound.rightLeg","doll.wound.rightLegHeavy"}
    };
    if ((unsigned)slot<4) return c->limb[slot]?limbs[slot][c->limb[slot]>DOLL_WOUND_LIGHT]:NULL;
    if (slot==4 && c->bleeding) return c->bleeding>DOLL_BLEED_LIGHT?"doll.wound.hemorrhage":"doll.wound.bleeding";
    return slot==5 && c->unconscious?"doll.wound.unconscious":NULL;
}
