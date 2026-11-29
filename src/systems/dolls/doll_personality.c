#include "doll_personality.h"
#include "../world/model/model_json.h"
#include "core/math_util.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* 四项微调性格标签默认值 */
static const QlcgDollPersonalitySpec specs[DOLL_PERSONALITY_TAG_COUNT] = {
    {"leisurely", "闲适", {0.96f, 0.93f, 1.06f, 0.96f, 0.96f, 0.92f, 1.00f, 0, 0, 15, 35, 48, 0, 0, 0, 0}},
    {"gluttonous", "贪嘴", {1.08f, 1.00f, 1.00f, 1.00f, 1.00f, 1.04f, 1.00f, 0, 45, 0, 15, 0, 10, 920, 30, 0}},
    {"lively", "好动", {1.05f, 1.04f, 1.02f, 1.02f, 1.12f, 1.25f, 1.00f, 0, 15, -10, -35, 0, 0, 0, 145, 16}},
    {"homesick", "恋乡", {0.98f, 0.98f, 1.02f, 0.95f, 1.00f, 0.85f, 1.30f, 140, 0, 0, 30, 0, 0, 0, 0, 0}}
};

/* 八组性格混合轴极值参数 */
static const QlcgDollTemporalAxis temporal_axes[DOLL_TEMPORAL_COUNT] = {
    {"think", "T", "think", "谋定后动", "雷厉风行",
     {1.00f, 0.92f, 1.04f, 1.00f, 1.00f, 0.92f, 1.00f, 625, 240, 705, 530, 12, 20},
     {1.05f, 1.08f, 1.00f, 1.00f, 1.00f, 1.12f, 1.00f, 625, 190, 645, 530, -18, -35}},
    {"express", "E", "express", "沉默寡言", "乐于表达",
     {1.00f, 0.98f, 1.02f, 0.74f, 0.90f, 1.00f, 1.00f, 625, 220, 680, 440, 0, -15},
     {1.00f, 1.02f, 1.00f, 1.20f, 1.14f, 1.00f, 1.00f, 625, 220, 680, 610, 0, 35}},
    {"mind", "M", "mind", "谨小慎微", "不拘小节",
     {1.00f, 1.00f, 1.02f, 1.00f, 1.00f, 1.00f, 0.86f, 665, 245, 710, 530, 15, -15},
     {1.00f, 1.00f, 1.00f, 0.94f, 1.00f, 1.00f, 1.06f, 565, 200, 655, 530, -10, 20}},
    {"practice", "P", "practice", "脚踏实地", "期待冒险",
     {0.93f, 0.94f, 1.08f, 1.00f, 1.00f, 1.00f, 0.76f, 625, 225, 685, 530, 15, -20},
     {1.12f, 1.06f, 1.00f, 1.00f, 1.00f, 1.08f, 1.32f, 655, 210, 670, 530, -18, 15}},
    {"observe", "O", "Observe", "见微知著", "纵观全局",
     {1.00f, 1.04f, 1.06f, 1.00f, 1.00f, 1.00f, 0.90f, 650, 235, 695, 530, 0, -10},
     {1.00f, 0.96f, 1.00f, 1.00f, 1.00f, 1.05f, 1.18f, 595, 215, 675, 530, 0, 10}},
    {"relate", "R", "Relate", "独善其身", "八面玲珑",
     {0.95f, 0.98f, 1.05f, 0.76f, 1.00f, 1.00f, 1.00f, 625, 220, 680, 450, 6, -25},
     {1.06f, 1.03f, 1.00f, 1.18f, 1.16f, 1.00f, 1.00f, 625, 220, 680, 600, -10, 40}},
    {"adapt", "A", "Adapt", "循规蹈矩", "随机应变",
     {0.94f, 0.96f, 1.02f, 1.00f, 1.00f, 1.00f, 1.00f, 585, 210, 680, 500, 8, -30},
     {1.00f, 1.02f, 1.08f, 1.00f, 1.00f, 1.05f, 1.00f, 655, 235, 685, 565, -6, 25}},
    {"lead", "L", "Lead", "随遇而安", "掌控全局",
     {0.89f, 0.91f, 1.10f, 1.00f, 1.00f, 0.95f, 1.00f, 625, 245, 715, 530, 14, 25},
     {1.08f, 1.07f, 1.00f, 1.00f, 1.00f, 1.06f, 1.14f, 625, 190, 645, 530, -16, -25}}
};

typedef struct {
    const char *key;
    size_t offset;
    bool integer;
    double min,max,base,soft_cap;
} PersonalityField;

#define AXIS_FIELD(key,integer,lo,hi,base,cap) {#key,offsetof(QlcgDollTemporalParams,key),integer,lo,hi,base,cap}
static const PersonalityField axis_fields[]={
    AXIS_FIELD(satiety_decay,false,.4,2,1,.32),
    AXIS_FIELD(energy_decay,false,.4,2,1,.25),
    AXIS_FIELD(sleep_recovery,false,.5,2,1,.24),
    AXIS_FIELD(social_decay,false,.3,2,1,.45),
    AXIS_FIELD(tea_social_gain,false,.5,2,1,.32),
    AXIS_FIELD(move_speed,false,.7,1.5,1,.24),
    AXIS_FIELD(roam_radius,false,.5,1.8,1,.48),
    AXIS_FIELD(meal_threshold,true,250,850,625,125),
    AXIS_FIELD(rest_threshold,true,100,450,220,65),
    AXIS_FIELD(wake_threshold,true,500,950,680,85),
    AXIS_FIELD(tea_threshold,true,200,850,530,165),
    AXIS_FIELD(home_early_minutes,true,-90,90,0,42),
    AXIS_FIELD(ration_dinner_bias,true,-100,100,0,75)
};
#undef AXIS_FIELD
#define TAG_FIELD(key,integer,lo,hi) {#key,offsetof(QlcgDollTagParams,key),integer,lo,hi,0,0}
static const PersonalityField tag_fields[]={
    TAG_FIELD(satiety_decay,false,.5,1.8),
    TAG_FIELD(energy_decay,false,.5,1.8),
    TAG_FIELD(sleep_recovery,false,.6,1.8),
    TAG_FIELD(social_decay,false,.5,1.8),
    TAG_FIELD(move_speed,false,.7,1.5),
    TAG_FIELD(roam_radius,false,.5,1.8),
    TAG_FIELD(outside_decay_mult,false,1,2.5),
    TAG_FIELD(outside_will_shock,true,0,300),
    TAG_FIELD(meal_threshold_delta,true,-200,200),
    TAG_FIELD(rest_threshold_delta,true,-120,120),
    TAG_FIELD(ration_dinner_bias,true,-100,100),
    TAG_FIELD(night_extend_minutes,true,0,120),
    TAG_FIELD(meal_extra_minutes,true,0,40),
    TAG_FIELD(night_snack_threshold,true,0,950),
    TAG_FIELD(wild_forage_bonus,true,0,300),
    TAG_FIELD(camp_run_minutes,true,0,30)
};
#undef TAG_FIELD
enum { AXIS_FIELDS=sizeof(axis_fields)/sizeof(*axis_fields), TAG_FIELDS=sizeof(tag_fields)/sizeof(*tag_fields) };

typedef struct {
    QlcgDollPersonalitySpec tags[DOLL_PERSONALITY_TAG_COUNT];
    QlcgDollTemporalAxis axes[DOLL_TEMPORAL_COUNT];
} PersonalityConfig;
static PersonalityConfig config;
static unsigned config_revision=1, compiled_revision;
static double contributions[DOLL_TEMPORAL_COUNT][10][AXIS_FIELDS];
static void compile_contributions(void);

const QlcgDollPersonalitySpec *qlcg_doll_personality_defaults(void) {return specs;}
const QlcgDollTemporalAxis *qlcg_doll_temporal_defaults(void) {return temporal_axes;}

void qlcg_doll_personalities_reset(void) {
    memset(&config,0,sizeof(config));
    config_revision++;
    compile_contributions();
}

QlcgDollPersonality qlcg_doll_personality_from_id(uint32_t id) {
    QlcgDollPersonality p={.assigned=true};
    for (unsigned i=0;i<DOLL_TEMPORAL_COUNT;i++) {
        uint32_t hash=qlcg_hash_u32(id^(0x54454D50u+i*0x9E3779B9u));
        p.temporal|=(hash%10u)<<(4*i);
    }
    uint32_t hash=qlcg_hash_u32(id^0x50455253u),roll=hash%100u;
    unsigned first=(hash>>8)&3u,second=(first+1+(hash>>12)%3u)&3u;
    if (roll>=30) p.tags=(uint8_t)(1u<<first);
    if (roll>=80) p.tags|=(uint8_t)(1u<<second);
    return p;
}

bool qlcg_doll_temporal_unpack(uint32_t packed,uint8_t out[DOLL_TEMPORAL_COUNT]) {
    for (unsigned i=0;i<DOLL_TEMPORAL_COUNT;i++) {
        uint8_t digit=(uint8_t)((packed>>(4*i))&15u);
        if (digit>9) return false;
        if (out) out[i]=digit;
    }
    return true;
}

bool qlcg_doll_personality_valid(QlcgDollPersonality value) {
    return value.tags<(1u<<DOLL_PERSONALITY_TAG_COUNT) && qlcg_doll_temporal_unpack(value.temporal,NULL);
}

static double field_value(const void *params,const PersonalityField *field) {
    const char *address=(const char *)params+field->offset;
    return field->integer?(double)*(const int *)address:*(const float *)address;
}

static void set_field(void *params,const PersonalityField *field,double value) {
    char *address=(char *)params+field->offset;
    if (field->integer) *(int *)address=(int)value;
    else *(float *)address=(float)value;
}

static bool validate_and_apply_fields(const JsVal *object,void *params,const PersonalityField *fields,int count,
                                      const char *subject,bool tag,char *error,size_t cap) {
    for (int i=0;i<object->count;i++) {
        const char *key=object->keys[i];
        if (tag && (!strcmp(key,"id") || !strcmp(key,"name"))) continue;
        int j=0;
        while (j<count && strcmp(key,fields[j].key)) j++;
        if (j==count) {
            if (error && cap) snprintf(error,cap,"%s包含未知字段 %s。",subject,key);
            return false;
        }
        const PersonalityField *field=fields+j;
        const JsVal *value=object->items[i];
        if (value->type!=JS_NUM || !isfinite(value->num) || value->num<field->min || value->num>field->max ||
            (field->integer && floor(value->num)!=value->num)) {
            if (error && cap) snprintf(error,cap,"%s的字段 %s 超出允许范围 [%.6g, %.6g]。",
                                      subject,key,field->min,field->max);
            return false;
        }
        set_field(params,field,value->num);
    }
    return true;
}

static bool fixed_text(const JsVal *value,const char *expected) {
    return value->type==JS_STR && !strcmp(value->str,expected);
}

static bool apply_tag(const JsVal *item,QlcgDollPersonalitySpec *tags,unsigned *seen,char *error,size_t cap) {
    const char *id=qlcg_js_str(qlcg_js_get(item,"id"),"");
    int i=0;
    while (i<DOLL_PERSONALITY_TAG_COUNT && strcmp(id,tags[i].id)) i++;
    if (i==DOLL_PERSONALITY_TAG_COUNT || (*seen&(1u<<i))) {
        if (error && cap) snprintf(error,cap,"性格配置的 ID 无效或重复：%s。",id);
        return false;
    }
    *seen|=1u<<i;
    const JsVal *name=qlcg_js_get(item,"name");
    if (name && !fixed_text(name,tags[i].name)) {
        if (error && cap) snprintf(error,cap,"性格 %s 的名称须保持为 %s。",id,tags[i].name);
        return false;
    }
    return validate_and_apply_fields(item,&tags[i].params,tag_fields,TAG_FIELDS,tags[i].name,true,error,cap);
}

static bool apply_axis(const JsVal *item,QlcgDollTemporalAxis *axes,unsigned *seen,char *error,size_t cap) {
    const char *id=qlcg_js_str(qlcg_js_get(item,"id"),"");
    int i=0;
    while (i<DOLL_TEMPORAL_COUNT && strcmp(id,axes[i].id)) i++;
    if (i==DOLL_TEMPORAL_COUNT || (*seen&(1u<<i))) {
        if (error && cap) snprintf(error,cap,"性格混合轴的 ID 无效或重复：%s。",id);
        return false;
    }
    *seen|=1u<<i;
    QlcgDollTemporalAxis *axis=axes+i;
    const char *keys[]={"code","label","low_name","high_name"};
    const char *fixed[]={axis->code,axis->label,axis->low_name,axis->high_name};
    for (int k=0;k<item->count;k++) {
        const char *key=item->keys[k];
        const JsVal *value=item->items[k];
        if (!strcmp(key,"id")) continue;
        QlcgDollTemporalParams *pole=!strcmp(key,"low")?&axis->low:!strcmp(key,"high")?&axis->high:NULL;
        if (pole && value->type==JS_OBJ) {
            if (!validate_and_apply_fields(value,pole,axis_fields,AXIS_FIELDS,id,false,error,cap)) return false;
            if (pole->wake_threshold>=pole->rest_threshold+120) continue;
            if (error && cap) snprintf(error,cap,"%s的停止补觉阈值须比开始补觉阈值至少高 120。",id);
            return false;
        }
        int index=0;
        while (index<4 && strcmp(key,keys[index])) index++;
        if (index<4 && fixed_text(value,fixed[index])) continue;
        if (error && cap) snprintf(error,cap,"性格混合轴 %s 的字段 %s 无效。",id,key);
        return false;
    }
    return true;
}

bool qlcg_doll_personalities_load(const JsVal *json,bool commit,char *error,size_t cap) {
    const JsVal *tags=qlcg_js_get(json,"personalities"),*axes=qlcg_js_get(json,"temporal_axes");
    if (!tags && !axes) return true;
    if ((tags && (tags->type!=JS_ARR || tags->count>DOLL_PERSONALITY_TAG_COUNT)) ||
        (axes && (axes->type!=JS_ARR || axes->count>DOLL_TEMPORAL_COUNT))) {
        if (error && cap) snprintf(error,cap,"personalities 或 temporal_axes 的数组格式无效。");
        return false;
    }
    PersonalityConfig next=config;
    if (!next.axes[0].id) {
        memcpy(next.tags,specs,sizeof(specs));
        memcpy(next.axes,temporal_axes,sizeof(temporal_axes));
    }
    unsigned seen=0;
    for (int i=0;i<qlcg_js_count(tags);i++)
        if (!apply_tag(tags->items[i],next.tags,&seen,error,cap)) return false;
    seen=0;
    for (int i=0;i<qlcg_js_count(axes);i++)
        if (!apply_axis(axes->items[i],next.axes,&seen,error,cap)) return false;
    if (commit) {config=next;config_revision++;compile_contributions();}
    return true;
}

static void compile_contributions(void) {
    const QlcgDollTemporalAxis *axes=config.axes[0].id?config.axes:temporal_axes;
    for (int i=0;i<DOLL_TEMPORAL_COUNT;i++) for (int v=0;v<10;v++) {
        const QlcgDollTemporalParams *pole=v<5?&axes[i].low:&axes[i].high;
        double weight=fabs((v-4.5)/4.5);
        for (int j=0;j<AXIS_FIELDS;j++) {
            const PersonalityField *field=axis_fields+j;
            double value=field_value(pole,field);
            contributions[i][v][j]=weight*(field->integer?value-field->base:log(value));
        }
    }
    compiled_revision=config_revision;
}

static void finish_params(QlcgDollTemporalParams *p) {
    for (int i=0;i<AXIS_FIELDS;i++) {
        const PersonalityField *field=axis_fields+i;
        set_field(p,field,qlcg_clampd(field_value(p,field),field->min,field->max));
    }
    if (p->wake_threshold<p->rest_threshold+120) p->wake_threshold=p->rest_threshold+120;
}

static QlcgDollPersonalityProfile combine(QlcgDollPersonality identity) {
    if (compiled_revision!=config_revision) compile_contributions();
    QlcgDollPersonalityProfile result={.outside_decay_mult=1};
    QlcgDollTemporalParams *p=&result.base;
    for (int j=0;j<AXIS_FIELDS;j++) {
        double sum=0;
        for (unsigned i=0;i<DOLL_TEMPORAL_COUNT;i++) {
            unsigned digit=(identity.temporal>>(4*i))&15u;
            sum+=contributions[i][digit][j];
        }
        const PersonalityField *field=axis_fields+j;
        double softened=field->soft_cap*tanh(sum/field->soft_cap);
        double value=field->integer?floor(field->base+softened+.5):exp(softened);
        set_field(p,field,value);
    }
    finish_params(p);
    const QlcgDollPersonalitySpec *tags=config.tags[0].id?config.tags:specs;
    for (int i=0;i<DOLL_PERSONALITY_TAG_COUNT;i++) if (identity.tags&(1u<<i)) {
        const QlcgDollTagParams *tag=&tags[i].params;
        p->satiety_decay*=tag->satiety_decay;
        p->energy_decay*=tag->energy_decay;
        p->sleep_recovery*=tag->sleep_recovery;
        p->social_decay*=tag->social_decay;
        p->move_speed*=tag->move_speed;
        p->roam_radius*=tag->roam_radius;
        p->meal_threshold+=tag->meal_threshold_delta;
        p->rest_threshold+=tag->rest_threshold_delta;
        p->wake_threshold+=(int)floor(.8*tag->rest_threshold_delta+.5);
        p->ration_dinner_bias+=tag->ration_dinner_bias;
        result.outside_decay_mult*=tag->outside_decay_mult;
        result.outside_will_shock+=tag->outside_will_shock;
        result.night_extend_minutes+=tag->night_extend_minutes;
        result.meal_extra_minutes+=tag->meal_extra_minutes;
        if (result.night_snack_threshold<tag->night_snack_threshold)
            result.night_snack_threshold=tag->night_snack_threshold;
        result.wild_forage_bonus+=tag->wild_forage_bonus;
        result.camp_run_minutes+=tag->camp_run_minutes;
    }
    finish_params(p);
    result.outside_decay_mult=qlcg_clampf(result.outside_decay_mult,1,2.5f);
    result.outside_will_shock=qlcg_clampi(result.outside_will_shock,0,300);
    result.night_extend_minutes=qlcg_clampi(result.night_extend_minutes,0,120);
    result.meal_extra_minutes=qlcg_clampi(result.meal_extra_minutes,0,40);
    result.wild_forage_bonus=qlcg_clampi(result.wild_forage_bonus,0,300);
    result.camp_run_minutes=qlcg_clampi(result.camp_run_minutes,0,30);
    return result;
}

const QlcgDollPersonalityProfile *qlcg_doll_personality_profile(uint32_t id,QlcgDollPersonality value,
                                                               QlcgDollPersonalityCache *cache) {
    if (cache->id!=id || cache->revision!=config_revision || cache->identity.assigned!=value.assigned ||
        (value.assigned && (cache->identity.temporal!=value.temporal || cache->identity.tags!=value.tags))) {
        cache->id=id;
        cache->revision=config_revision;
        cache->identity=value;
        QlcgDollPersonality resolved=value.assigned && qlcg_doll_personality_valid(value)?
            value:qlcg_doll_personality_from_id(id);
        cache->profile=combine(resolved);
    }
    return &cache->profile;
}

int qlcg_doll_personality_wake(const QlcgDollPersonalityProfile *p) {
    int shift=qlcg_clampi(p->base.home_early_minutes,-45,45);
    return qlcg_clampi(360+shift+(p->night_extend_minutes+1)/2,300,465);
}

int qlcg_doll_personality_bed(const QlcgDollPersonalityProfile *p,bool wild) {
    int shift=qlcg_clampi(p->base.home_early_minutes,-45,45);
    return qlcg_clampi((wild?1320:1260)-shift-p->night_extend_minutes/2,1170,wild?1380:1350);
}
