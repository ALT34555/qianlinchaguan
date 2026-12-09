#ifndef QLCG_CIV_CONTENT_H
#define QLCG_CIV_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define QLCG_ZONE_UNKNOWN 0xFFu

/* 20 个气候区，顺序固定，可入表 */
enum {
    QLCG_ZONE_TROPICAL_RAINFOREST = 0,  /* 热带雨林 */
    QLCG_ZONE_TROPICAL_MONSOON,         /* 热带季雨林 */
    QLCG_ZONE_TROPICAL_SAVANNA,         /* 热带草原 */
    QLCG_ZONE_TROPICAL_DESERT,          /* 热带荒漠 */
    QLCG_ZONE_SUBTROPICAL_EVERGREEN,    /* 亚热常绿阔叶林 */
    QLCG_ZONE_SUBTROPICAL_MONSOON,      /* 亚热季风林 */
    QLCG_ZONE_SUBTROPICAL_DECIDUOUS,    /* 亚热落叶混交林 */
    QLCG_ZONE_SUBTROPICAL_STEPPE,       /* 亚热草原 */
    QLCG_ZONE_SUBTROPICAL_DESERT,       /* 亚热荒漠 */
    QLCG_ZONE_TEMPERATE_RAINFOREST,     /* 温带雨林 */
    QLCG_ZONE_TEMPERATE_DECIDUOUS,      /* 温带落叶林 */
    QLCG_ZONE_TEMPERATE_MONSOON,        /* 温带季风林 */
    QLCG_ZONE_TEMPERATE_STEPPE,         /* 温带草原 */
    QLCG_ZONE_TEMPERATE_DESERT,         /* 温带荒漠 */
    QLCG_ZONE_BOREAL_MIXED,             /* 寒温带混交林 */
    QLCG_ZONE_TAIGA,                    /* 北方针叶林 */
    QLCG_ZONE_BOREAL_STEPPE,            /* 寒温带草原 */
    QLCG_ZONE_TUNDRA,                   /* 苔原 */
    QLCG_ZONE_COLD_DESERT,              /* 寒漠 */
    QLCG_ZONE_ICE_CAP,                  /* 冰盖 */
    QLCG_ZONE_COUNT
};

typedef struct {
    const char *key;      /* i18n 键 climate.zone.* */
    uint8_t heat;         /* 0热 1亚热 2温 3寒 4冰封 */
    uint8_t winter;       /* 0无冬 1暖冬 2冷冬 3严冬 4极冬 */
    uint8_t wet;          /* 0荒漠 1半干 2半湿 3湿润 4季风 */
    uint8_t rgb[3];       /* 舆图气候层颜色 */
} QlcgClimateZoneInfo;

const char *qlcg_climate_zone_key(int zone);
const QlcgClimateZoneInfo *qlcg_climate_zone_info(int zone);

enum { QLCG_CIV_TYPE_ID=64, QLCG_CIV_TYPE_NAME=96, QLCG_CIV_ROLE=16,
       QLCG_FARMLAND_TYPES=64, QLCG_CROP_TYPES=128, QLCG_CLIMATE_TYPES=128,
       QLCG_CROP_CLIMATES=8, QLCG_FARMLAND_SIDE=30 };

typedef struct { float min,max; } QlcgCivRange;

typedef struct {
    char id[QLCG_CIV_TYPE_ID];
    char name[QLCG_CIV_TYPE_NAME];
    uint32_t soil_rgb;
    float width,depth,ridge_period,ridge_strength;
    int priority,chunk_type;
} QlcgFarmlandType;

typedef struct {
    char id[QLCG_CIV_TYPE_ID];
    char name[QLCG_CIV_TYPE_NAME];
    char plant_id[QLCG_CIV_TYPE_ID];
    char farmland_id[QLCG_CIV_TYPE_ID];
    char role[QLCG_CIV_ROLE];
    int annual_food,annual_wood,annual_fiber;
    int maturity_days,continuous_days,priority;
    bool selectable;
    QlcgCivRange mean_temp,amplitude,temperature,moisture;
    uint32_t base_zone_mask;
    char climate_ids[QLCG_CROP_CLIMATES][QLCG_CIV_TYPE_ID];
    int climate_count;
} QlcgCropType;

typedef struct {
    char id[QLCG_CIV_TYPE_ID];
    char name[QLCG_CIV_TYPE_NAME];
    int base_zone,priority;
    uint32_t color_rgb;
    QlcgCivRange mean_temp,amplitude,moisture,rainfall,monsoon;
    uint32_t match_zone_mask;
} QlcgClimateType;

bool qlcg_civ_content_load(const char *builtin_dir,const char *mod_dir,char *error,size_t capacity);
bool qlcg_civ_content_ready(void);
void qlcg_civ_content_free(void);
int qlcg_farmland_type_count(void);
int qlcg_crop_type_count(void);
int qlcg_climate_type_count(void);
const QlcgFarmlandType *qlcg_farmland_type_at(int index);
const QlcgCropType *qlcg_crop_type_at(int index);
const QlcgClimateType *qlcg_climate_type_at(int index);
const QlcgFarmlandType *qlcg_farmland_type_find(const char *id);
const QlcgCropType *qlcg_crop_type_find(const char *id);
const QlcgClimateType *qlcg_climate_type_find(const char *id);
const QlcgCropType *qlcg_crop_type_select_for(const QlcgClimateType *climate,float mean,float amp,float wet,const char *role);
int qlcg_climate_type_match(float mean,float amplitude,float moisture,float rainfall,float monsoon,int base_zone);
void qlcg_civ_content_set_plant_exists(bool (*fn)(const char *id));

#endif
