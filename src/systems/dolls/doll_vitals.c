#include "doll_life.h"
#include "core/math_util.h"
#include <math.h>

void qlcg_doll_roll_fertility(QlcgDollLifeResident *r) {
    uint32_t draw=qlcg_hash_u32(r->id^0x18b3c657u)&1u;
    r->can_gestate=draw==0;
    r->can_impregnate=draw==1;
}

void qlcg_doll_init_adult(QlcgDollLifeResident *r) {
    r->age_days=22*QLCG_DOLL_YEAR_DAYS;
    qlcg_doll_roll_fertility(r);
}

bool qlcg_doll_adult(const QlcgDollLifeResident *r) {
    return r->age_days>=QLCG_DOLL_ADULT_YEARS*QLCG_DOLL_YEAR_DAYS;
}

bool qlcg_doll_in_danger(const QlcgDollLifeResident *r) {
    return !r->will || !r->satiety || !r->social;
}

QlcgDollBody qlcg_doll_body(const QlcgDollLifeResident *r,const QlcgDollType *type) {
    float adult_scale=r && r->height>.1f?r->height/qlcg_doll_model()->height:type?type->scale:1;
    if (!r || r->age_days>=22*QLCG_DOLL_YEAR_DAYS) return (QlcgDollBody){.scale=adult_scale};
    static const struct { float years,height,head,legs; } points[]={
        {0,49.8f,4,.345f},{.5f,66.7f,4.28f,.36f},{1,75,4.55f,.375f},{2,87.1f,5,.405f},
        {4,103,5.55f,.435f},{6,116,6,.455f},{10,138.7f,6.6f,.478f},{14,161.8f,7.16f,.492f},
        {18,169.8f,7.55f,.49f},{22,170.25f,7.62f,.488f}
    };
    float years=(float)(r->age_days/QLCG_DOLL_YEAR_DAYS);
    unsigned i=1;
    while (i+1<sizeof(points)/sizeof(*points) && years>points[i].years) i++;
    float t=qlcg_clampf((years-points[i-1].years)/(points[i].years-points[i-1].years),0,1);
    float height=points[i-1].height+t*(points[i].height-points[i-1].height);
    float head=points[i-1].head+t*(points[i].head-points[i-1].head);
    float legs=points[i-1].legs+t*(points[i].legs-points[i-1].legs);
    QlcgDollStride stride=years<1.05f?QLCG_DOLL_STRIDE_CRAWL:
        years<2.3f?QLCG_DOLL_STRIDE_TODDLE:QLCG_DOLL_STRIDE_NORMAL;
    return (QlcgDollBody){adult_scale*height/170.25f,7.62f/head,legs/.488f,stride};
}

double qlcg_doll_lifespan(uint32_t seed) {
    uint32_t rng=qlcg_hash_u32(seed^0xd8361f47u);
    for (;;) {
        double u=fmax(1.0/4294967296.0,qlcg_rand01(&rng));
        double normal=sqrt(-2*log(u))*cos(6.283185307179586*qlcg_rand01(&rng));
        double days=round(20000+4500*normal);
        if (days>=1) return days;
    }
}

double qlcg_doll_wear(const QlcgDollLifeResident *r) {
    if (qlcg_doll_in_danger(r)) return 20;
    int needs[]={r->will,r->satiety,r->social};
    if (r->will<=300 || r->satiety<=300 || r->social<=300) {
        double product=1;
        for (int i=0;i<3;i++) product*=fmin(1,needs[i]/300.0);
        return .1+19.9*(1-product);
    }
    if (r->will==1000 && r->social>=700) return -(.1+4.9*(r->social-700)/300.0);
    return 0;
}
static int wear_grade(double p) {
    if (p>=20) return 0;
    if (p>=5) return 1;
    if (p>=1) return 2;
    if (p>=.5) return 3;
    if (p<=-5) return 6;
    return p<=-.5?5:4;
}
const char *qlcg_doll_grade_name(int grade) {
    static const char *const keys[]={"doll.condition.danger","doll.condition.veryPoor","doll.condition.low",
        "doll.condition.poor","doll.condition.normal","doll.condition.good","doll.condition.excellent"};
    return keys[qlcg_clampi(grade,0,6)];
}
const char *qlcg_doll_condition(double p) {
    return qlcg_doll_grade_name(wear_grade(p));
}
int qlcg_doll_condition_grade(const QlcgDollLifeResident *r) {
    const QlcgDollCombat *c=&r->combat;
    int grade=wear_grade(qlcg_doll_wear(r));
    if (grade<=DOLL_GRADE_GOOD)
        grade=qlcg_clampi(grade+r->altar_minutes/DOLL_ALTAR_GRADE_MINUTES,grade,DOLL_GRADE_GOOD);
    else if (r->altar_full_will) grade=DOLL_GRADE_GOOD;
    if (!c->struck) return grade;
    if (c->unconscious || r->durability<=0) return 0;
    int ceiling=c->bleeding>DOLL_BLEED_LIGHT?1:c->bleeding?2:6;
    if ((c->quiet || c->spent) && c->capacity && c->spent*3>=c->capacity)
        ceiling=qlcg_clampi(ceiling,0,c->spent*3>=c->capacity*2?1:3);
    for (int i=0;i<4;i++) if (c->limb[i])
        ceiling=qlcg_clampi(ceiling,0,c->limb[i]>DOLL_WOUND_LIGHT?2:3);
    return qlcg_clampi(grade,0,ceiling);
}
bool qlcg_doll_work_blocked(const QlcgDollLifeResident *r) {
    if (r->task==DOLL_LIFE_RECOVER && r->target==DOLL_LIFE_ALTAR)
        return r->will<=800 || qlcg_doll_condition_grade(r)<=DOLL_GRADE_NORMAL;
    return r->will<300 && qlcg_doll_condition_grade(r)<DOLL_GRADE_LOW;
}
const char *qlcg_doll_temperature(float t) {
    if (t<35) return "doll.temp.cold";
    if (t<36) return "doll.temp.cool";
    if (t<38) return "doll.temp.normal";
    if (t<39) return "doll.temp.warm";
    return "doll.temp.hot";
}

float qlcg_doll_clothing_warmth(const Inventory *inv) {
    if (!inv) return 0;
    float total=0;
    static const InventorySlot armor_slots[]={
        INV_SLOT_HEAD,INV_SLOT_BODY,INV_SLOT_HANDS,INV_SLOT_LEGS,INV_SLOT_FEET
    };
    for (size_t i=0;i<sizeof(armor_slots)/sizeof(*armor_slots);i++) {
        InventorySlot slot=armor_slots[i];
        if (!inventory_equipment_works(inv,slot)) continue;
        const InventoryItemInfo *info=inventory_item_info(inventory_equipped(inv,slot));
        if (info) total+=info->warmth;
    }
    return total;
}

uint16_t qlcg_doll_food_satiety(InventoryItem item) {
    const InventoryItemInfo *info=inventory_item_info(item);
    if (!info || !info->food) return 0;
    if (info->food_satiety) return info->food_satiety;
    return (uint16_t)qlcg_clampi((int)info->food*80,80,400);
}

int qlcg_doll_will_target(const QlcgDollLifeResident *r) {
    if (!r) return 720;
    int target=720;
    if (r->satiety>=650) target+=50;
    else if (r->satiety<200) target-=180;
    else if (r->satiety<400) target-=70;
    if (r->energy>=650) target+=40;
    else if (r->energy==0) target-=140;
    else if (r->energy<200) target-=60;
    if (r->social>=650) target+=40;
    else if (r->social<150) target-=120;
    else if (r->social<350) target-=50;
    if (r->temperature<35.f || r->temperature>39.f) target-=140;
    else if (r->temperature<35.5f || r->temperature>38.5f) target-=60;
    if (r->combat.capacity && r->combat.spent*2>=r->combat.capacity) target-=100;
    else if (r->combat.bleeding) target-=50;
    target-=r->will_shock;
    return qlcg_clampi(target,0,QLCG_LIFE_NEED_MAX);
}
