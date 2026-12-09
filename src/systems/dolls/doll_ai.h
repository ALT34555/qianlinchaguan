#ifndef QLCG_DOLL_AI_H
#define QLCG_DOLL_AI_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "doll_roles.h"

enum { QLCG_DOLL_TYPES_MAX=256, QLCG_DOLL_LOGIC_MAX=96, QLCG_DOLL_SCHEDULES_MAX=96, QLCG_DOLL_ID_MAX=64 };
enum { QLCG_DOLL_LANGUAGE_BYTES=96 };
enum {
    DOLL_STATE_WALK, DOLL_STATE_WORK, DOLL_STATE_CAMPFIRE, DOLL_STATE_SLEEP, DOLL_STATE_WATCH,
    DOLL_STATE_APPROACH, DOLL_STATE_RETURN, DOLL_STATE_PROTECT, DOLL_STATE_PATROL,
    DOLL_STATE_IDLE, DOLL_STATE_RUN, DOLL_STATE_SIGNAL, DOLL_STATE_SURVEY, DOLL_STATE_GUARD, DOLL_STATE_CRAFT, DOLL_STATE_COUNT
};
enum {
    DOLL_AI_WALK=DOLL_STATE_WALK, DOLL_AI_WORK=DOLL_STATE_WORK, DOLL_AI_CAMPFIRE=DOLL_STATE_CAMPFIRE,
    DOLL_AI_SLEEP=DOLL_STATE_SLEEP, DOLL_AI_WATCH=DOLL_STATE_WATCH
};
typedef enum { DOLL_DAY_NORMAL,DOLL_DAY_REST,DOLL_DAY_FESTIVAL,DOLL_DAY_COUNT } QlcgDollDayKind;
typedef struct {
    const char *id,*name,*preview;
    bool moves;
} QlcgDollBehaviorInfo;
typedef enum {
    DOLL_PROFESSION_GENERIC,DOLL_PROFESSION_RESIDENT,DOLL_PROFESSION_OFFICE,
    DOLL_PROFESSION_CARAVAN,DOLL_PROFESSION_ARMY,DOLL_PROFESSION_GROUPS
} QlcgDollProfessionGroup;
typedef struct {
    char id[QLCG_DOLL_ID_MAX],name[96],behavior[QLCG_DOLL_ID_MAX],schedule[QLCG_DOLL_ID_MAX];
    char dialogue_language[QLCG_DOLL_LANGUAGE_BYTES];
    int role,priority,logic_index,schedule_index,dialogue_index;
    uint8_t profession_group,degree,grade;
    float scale,home[2],work[2],via[2],facing[2],meeting[2];
} QlcgDollType;
typedef struct {
    uint32_t resident_id;
    double local_hour;
    bool work_available;
    float home[2],work[2],via[2],facing[2];
    QlcgDollDayKind day_kind;
    float meeting[2],campfire[2];
} QlcgDollAIContext;
typedef struct {
    float x,z,yaw;
    int state;
    bool moving;
    uint8_t motion;
} QlcgDollAIResult;
typedef bool (*QlcgDollLogicFn)(const QlcgDollAIContext *,QlcgDollAIResult *);

void qlcg_doll_types_reset(void);
void qlcg_doll_types_init(void);
bool qlcg_doll_types_load(const char *path,char *error,size_t cap);
bool qlcg_doll_types_validate(const char *path,char *error,size_t cap);
int qlcg_doll_types_load_dir(const char *path);
int qlcg_doll_type_count(void);
uint64_t qlcg_doll_types_revision(void);
const QlcgDollType *qlcg_doll_type(const char *id);
const QlcgDollType *qlcg_doll_type_for(int role,uint32_t resident_id);
const QlcgDollType *qlcg_doll_profession(QlcgDollProfessionGroup group,unsigned degree,int role,int grade,uint32_t id);
const QlcgDollType *qlcg_doll_commission(unsigned degree,unsigned rank,uint32_t resident);
const char *qlcg_doll_profession_name(const QlcgDollType *type);
const char *qlcg_doll_role_name(int role);
const QlcgDollBehaviorInfo *qlcg_doll_behavior_info(int state);
bool qlcg_doll_logic_register(const char *id,QlcgDollLogicFn sample);
bool qlcg_doll_ai_sample(const QlcgDollType *type,const QlcgDollAIContext *context,QlcgDollAIResult *out);
#endif
