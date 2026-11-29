#ifndef QLCG_DOLL_PERSONALITY_H
#define QLCG_DOLL_PERSONALITY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { DOLL_PERSONALITY_TAG_COUNT=4, DOLL_TEMPORAL_COUNT=8 };

typedef struct {
    float satiety_decay,energy_decay,sleep_recovery,social_decay,tea_social_gain,move_speed,roam_radius;
    int meal_threshold,rest_threshold,wake_threshold,tea_threshold,home_early_minutes,ration_dinner_bias;
} QlcgDollTemporalParams;

typedef struct {
    float satiety_decay,energy_decay,sleep_recovery,social_decay,move_speed,roam_radius,outside_decay_mult;
    int outside_will_shock,meal_threshold_delta,rest_threshold_delta,ration_dinner_bias;
    int night_extend_minutes,meal_extra_minutes,night_snack_threshold,wild_forage_bonus,camp_run_minutes;
} QlcgDollTagParams;

typedef struct {
    const char *id,*name;
    QlcgDollTagParams params;
} QlcgDollPersonalitySpec;

typedef struct {
    const char *id,*code,*label,*low_name,*high_name;
    QlcgDollTemporalParams low,high;
} QlcgDollTemporalAxis;

typedef struct {
    uint32_t temporal;
    uint8_t tags;
    bool assigned;
} QlcgDollPersonality;

typedef struct {
    QlcgDollTemporalParams base;
    float outside_decay_mult;
    int outside_will_shock,night_extend_minutes,meal_extra_minutes,night_snack_threshold,wild_forage_bonus,camp_run_minutes;
} QlcgDollPersonalityProfile;

typedef struct {
    uint32_t id,revision;
    QlcgDollPersonality identity;
    QlcgDollPersonalityProfile profile;
} QlcgDollPersonalityCache;

struct JsVal;
const QlcgDollPersonalitySpec *qlcg_doll_personality_defaults(void);
const QlcgDollTemporalAxis *qlcg_doll_temporal_defaults(void);
void qlcg_doll_personalities_reset(void);
bool qlcg_doll_personalities_load(const struct JsVal *json,bool commit,char *error,size_t cap);
QlcgDollPersonality qlcg_doll_personality_from_id(uint32_t id);
bool qlcg_doll_personality_valid(QlcgDollPersonality value);
bool qlcg_doll_temporal_unpack(uint32_t packed,uint8_t out[DOLL_TEMPORAL_COUNT]);
const QlcgDollPersonalityProfile *qlcg_doll_personality_profile(uint32_t id,QlcgDollPersonality value,
                                                               QlcgDollPersonalityCache *cache);
int qlcg_doll_personality_wake(const QlcgDollPersonalityProfile *p);
int qlcg_doll_personality_bed(const QlcgDollPersonalityProfile *p,bool wild);

#endif
