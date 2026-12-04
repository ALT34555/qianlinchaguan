#include "doll_ai.h"
#include "systems/world/model/doll_standing_motion.h"
#include "doll_dialogue.h"
#include "doll_personality.h"
#include "../world/model/model_json.h"
#include "platform/platform.h"
#include "core/binary.h"
#include "core/math_util.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { AI_WINDOWS=8,AI_PHASES=8,AI_NATIVE=16 };
enum { POINT_HOME,POINT_SQUARE,POINT_VIA,POINT_WORK,POINT_MEETING,POINT_FIXED };
typedef struct {int kind;float x,z;} AiPoint;
typedef struct {AiPoint from,to;float duration;int state;uint8_t motion;} AiPhase;
typedef struct {int count;AiPhase phases[AI_PHASES];} AiProgram;
typedef struct {
    double start,end,cycle;
    int condition;
    AiProgram program;
    char action[QLCG_DOLL_ID_MAX];
    int action_index;
} AiWindow;
typedef struct {int count;AiWindow windows[AI_WINDOWS];} AiDay;
typedef struct {char id[QLCG_DOLL_ID_MAX];AiDay day;} AiBehavior;
typedef struct {char id[QLCG_DOLL_ID_MAX];AiProgram program;} AiAction;
typedef struct {
    char id[QLCG_DOLL_ID_MAX];
    AiDay days[DOLL_DAY_COUNT];
} AiSchedule;
typedef struct {
    int types,behaviors,actions,schedules;
    int role_count[DOLL_ROLE_COUNT],role_types[DOLL_ROLE_COUNT][QLCG_DOLL_TYPES_MAX];
    int profession_head[DOLL_PROFESSION_GROUPS][5],profession_next[QLCG_DOLL_TYPES_MAX];
    QlcgDollType type[QLCG_DOLL_TYPES_MAX];
    AiBehavior behavior[QLCG_DOLL_LOGIC_MAX];
    AiAction action[QLCG_DOLL_LOGIC_MAX];
    AiSchedule schedule[QLCG_DOLL_SCHEDULES_MAX];
    QlcgDollDialogues default_dialogues;
    QlcgDollDialogues *dialogues[QLCG_DOLL_TYPES_MAX];
} AiRegistry;
static AiRegistry *registry;
static bool ready;
static struct {char id[64];QlcgDollLogicFn fn;} native[AI_NATIVE];
static int native_count;
static const float square[2]={.8f,.8f};
static const QlcgDollBehaviorInfo behaviors[DOLL_STATE_COUNT]={
    [DOLL_STATE_WALK]={"walk","行走","act_walk_age_adult",true},
    [DOLL_STATE_WORK]={"work","劳作","act_daily_duty_work"},
    [DOLL_STATE_CAMPFIRE]={"campfire","营火休息","act_daily_rest_campfire"},
    [DOLL_STATE_SLEEP]={"sleep","睡眠","act_daily_rest_sleep"},
    [DOLL_STATE_WATCH]={"watch","守夜","act_idle_base_breathe"},
    [DOLL_STATE_APPROACH]={NULL,"守夜迎查"},
    [DOLL_STATE_RETURN]={NULL,"守夜回岗"},
    [DOLL_STATE_PROTECT]={NULL,"守夜护田"},
    [DOLL_STATE_PATROL]={"patrol","巡逻","act_walk_age_adult",true},
    [DOLL_STATE_IDLE]={"idle","站立待命","act_idle_base_breathe"},
    [DOLL_STATE_RUN]={"run","跑步","act_run_age_adult",true},
    [DOLL_STATE_SIGNAL]={"signal","手势指挥","act_daily_duty_signal"},
    [DOLL_STATE_SURVEY]={"survey","观察地形","act_daily_duty_survey"},
    [DOLL_STATE_GUARD]={"guard","警戒","act_daily_duty_guard"},
    [DOLL_STATE_CRAFT]={"craft","修整器具","act_daily_duty_craft"},
};

const QlcgDollBehaviorInfo *qlcg_doll_behavior_info(int state) {
    return (unsigned)state<DOLL_STATE_COUNT ? behaviors+state : NULL;
}

const char *qlcg_doll_role_name(int role) {
    static const char *const names[DOLL_ROLE_COUNT]={"农耕","加工晾晒","巡领","领队","勘察者","保卫者","工匠","采集者","木匠","祭师","石匠"};
    return (unsigned)role<DOLL_ROLE_COUNT ? names[role] : "村民";
}

static bool identifier(const char *id) {
    if(!id||!*id||strlen(id)>=64)return false;
    for(const unsigned char *c=(const unsigned char*)id;*c;c++)
        if(!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')||*c=='_'||*c=='.'||*c==':'||*c=='-'))return false;
    return true;
}
static int behavior_index(const AiRegistry *r,const char *id) {
    for(int i=0;i<r->behaviors;i++)if(!strcmp(r->behavior[i].id,id))return i;
    return -1;
}
static int type_index(const AiRegistry *r,const char *id) {
    for(int i=0;i<r->types;i++)if(!strcmp(r->type[i].id,id))return i;
    return -1;
}
static int action_index(const AiRegistry *r,const char *id) {
    for(int i=0;i<r->actions;i++)if(!strcmp(r->action[i].id,id))return i;
    return -1;
}
static int schedule_index(const AiRegistry *r,const char *id) {
    for(int i=0;i<r->schedules;i++)if(!strcmp(r->schedule[i].id,id))return i;
    return -1;
}
static int native_index(const char *id) {
    for(int i=0;i<native_count;i++)if(!strcmp(native[i].id,id))return i;
    return -1;
}
static bool bind_logic(const AiRegistry *r,const char *id,int *out) {
    *out=behavior_index(r,id);
    if(*out>=0)return true;
    int external=native_index(id);
    if(external<0)return false;
    *out=-external-1;
    return true;
}
static bool bind_registry(AiRegistry *r) {
    for(int i=0;i<r->schedules;i++) {
        AiSchedule *s=r->schedule+i;
        for(int j=0;j<DOLL_DAY_COUNT;j++)for(int k=0;k<s->days[j].count;k++) {
            AiWindow *w=s->days[j].windows+k;
            w->action_index=action_index(r,w->action);
            if(w->action_index>=0)continue;
            int external=native_index(w->action);
            if(external<0)return false;
            w->action_index=-external-1;
        }
    }
    memset(r->role_count,0,sizeof(r->role_count));
    memset(r->profession_head,0xff,sizeof(r->profession_head));
    int priority[DOLL_ROLE_COUNT];
    for(int i=0;i<DOLL_ROLE_COUNT;i++) priority[i]=-1001;
    for(int i=0;i<r->types;i++) {
        QlcgDollType *t=r->type+i;
        t->schedule_index=schedule_index(r,t->schedule);
        if(t->schedule[0]&&t->schedule_index<0)return false;
        if(t->behavior[0]&&!bind_logic(r,t->behavior,&t->logic_index))return false;
        if (t->profession_group) {
            int *head=&r->profession_head[t->profession_group][t->degree];
            int *link=head;
            while (*link>=0 && (r->type[*link].grade<t->grade ||
                (r->type[*link].grade==t->grade && strcmp(r->type[*link].id,t->id)<0)))
                link=r->profession_next+*link;
            r->profession_next[i]=*link;
            *link=i;
            if (t->degree>1 || t->profession_group==DOLL_PROFESSION_ARMY ||
                t->profession_group==DOLL_PROFESSION_OFFICE) continue;
        }
        if(t->priority>priority[t->role]){priority[t->role]=t->priority;r->role_count[t->role]=0;}
        if(t->priority==priority[t->role])r->role_types[t->role][r->role_count[t->role]++]=i;
    }
    return true;
}
static void reset_default_schedule(AiRegistry *r,const AiBehavior *legacy) {
    const char *action_ids[]={"village_work","village_campfire","village_sleep","village_square","village_watch"};
    r->actions=5;
    for(int i=0;i<r->actions;i++)strcpy(r->action[i].id,action_ids[i]);
    for(int i=0;i<legacy->day.count;i++)r->action[i].program=legacy->day.windows[i].program;
    r->action[3].program=(AiProgram){3,{
        {{POINT_HOME,0,0},{POINT_MEETING,0,0},.03f,DOLL_AI_WALK},
        {{POINT_MEETING,0,0},{POINT_MEETING,0,0},.94f,DOLL_AI_CAMPFIRE},
        {{POINT_MEETING,0,0},{POINT_HOME,0,0},.03f,DOLL_AI_WALK}
    }};
    r->action[4].program=(AiProgram){1,{{{POINT_HOME,0,0},{POINT_HOME,0,0},1,DOLL_AI_WATCH}}};
    r->schedules=2;
    AiSchedule *s=r->schedule;
    strcpy(s->id,"village_calendar");
    AiDay *normal=s->days+DOLL_DAY_NORMAL;
    *normal=legacy->day;
    for(int i=0;i<normal->count;i++) {
        normal->windows[i].program.count=0;
        strcpy(normal->windows[i].action,action_ids[i]);
    }
    AiWindow visit={.start=8,.end=18,.cycle=10,.action="village_square"};
    s->days[DOLL_DAY_REST]=(AiDay){3,{visit,normal->windows[1],normal->windows[2]}};
    visit.start=10;visit.end=20;visit.cycle=10;
    s->days[DOLL_DAY_FESTIVAL]=(AiDay){2,{visit,normal->windows[2]}};
    AiSchedule *watch=s+1;
    strcpy(watch->id,"village_watch_calendar");
    for(int i=0;i<DOLL_DAY_COUNT;i++) {
        const AiDay *base=s->days+i;
        AiDay *day=watch->days+i;
        day->count=base->count+1;
        day->windows[0]=(AiWindow){.start=21,.end=6,.cycle=1,.action="village_watch"};
        memcpy(day->windows+1,base->windows,(size_t)base->count*sizeof(*base->windows));
    }
}
static void set_role_defaults(QlcgDollType *t) {
    const float homes[3][2]={{.8f,-1},{1.8f,.8f},{.8f,1.8f}};
    const float stations[3][2]={{26.4f,.8f},{.8f,3.3f},{.8f,-6}};
    const float meetings[3][2]={{.7f,-.4f},{2.4f,0},{.3f,2.6f}};
    int role=t->role;
    if(role==DOLL_ROLE_PRIEST) {
        t->home[0]=-3;t->work[0]=3;t->via[1]=3;t->facing[1]=1;
        return;
    }
    if(role==DOLL_ROLE_MASON) {
        t->home[0]=1.8f;t->work[0]=-24;t->work[1]=14;
        t->via[0]=-10;t->via[1]=5;t->meeting[0]=2.4f;t->facing[0]=1;
        return;
    }
    if(role==DOLL_ROLE_CARPENTER) {
        t->home[0]=1.8f;t->work[0]=24;t->work[1]=-14;
        t->via[0]=10;t->via[1]=-5;t->meeting[0]=2.4f;t->facing[0]=-1;
        return;
    }
    if(role==DOLL_ROLE_FORAGER) {
        t->home[0]=1.8f;t->work[0]=26;t->work[1]=8;
        t->via[0]=10;t->via[1]=4;t->meeting[0]=2.4f;t->facing[0]=-1;
        return;
    }
    if(role>=DOLL_ROLE_CARAVAN_LEAD) {
        t->work[0]=2.6f;
        t->via[0]=1.2f;
        t->meeting[0]=.8f;
        t->facing[1]=-1;
        return;
    }
    memcpy(t->home,homes[role],sizeof(t->home));
    memcpy(t->work,stations[role],sizeof(t->work));
    memcpy(t->meeting,meetings[role],sizeof(t->meeting));
    t->via[0]=role==0?8:(square[0]+t->work[0])*.5f;
    t->via[1]=role==0?square[1]:(square[1]+t->work[1])*.5f;
    t->facing[0]=role==2?0:-1;t->facing[1]=role==2?-1:0;
}

static QlcgDollDialogues *ensure_dialogue_slot(AiRegistry *r, int slot) {
    if (!r->dialogues[slot]) r->dialogues[slot] = calloc(1, sizeof(QlcgDollDialogues));
    return r->dialogues[slot];
}
static void free_registry(AiRegistry *r) {
    if (!r) return;
    for (int i = 0; i < QLCG_DOLL_TYPES_MAX; i++) free(r->dialogues[i]);
    free(r);
}
static AiRegistry *clone_registry(const AiRegistry *src) {
    AiRegistry *dst = malloc(sizeof(*dst));
    if (!dst) return NULL;
    *dst = *src;
    memset(dst->dialogues, 0, sizeof(dst->dialogues));
    for (int i = 0; i < QLCG_DOLL_TYPES_MAX; i++) {
        if (!src->dialogues[i]) continue;
        dst->dialogues[i] = malloc(sizeof(QlcgDollDialogues));
        if (!dst->dialogues[i]) { free_registry(dst); return NULL; }
        *dst->dialogues[i] = *src->dialogues[i];
    }
    return dst;
}
static void reset_caravan_types(AiRegistry *r) {
    static const char *const ids[]={
        "caravan_leader_type","caravan_scout_type","caravan_guard_type","caravan_craft_type"
    };
    static const char *const calendars[]={
        "caravan_leader_calendar","caravan_scout_calendar","caravan_guard_calendar","caravan_craft_calendar"
    };
    static const QlcgDollTrigger triggers[]={DOLL_TALK_SIGNAL,DOLL_TALK_SURVEY,DOLL_TALK_GUARD,DOLL_TALK_CRAFT};
    static const char *const dialogue[]={
        "出发前再清点一次，把后面的人也叫上。",
        "前面的地势看过了，沿缓坡走。",
        "我在这边守着，换班时叫我。",
        "这根绑绳松了，换一根就好。"
    };
    static const AiAction actions[]={
        {"caravan_signal",{1,{{{POINT_WORK},{POINT_WORK},1,DOLL_STATE_SIGNAL}}}},
        {"caravan_survey",{4,{
            {{POINT_HOME},{POINT_VIA},.10f,DOLL_STATE_WALK},
            {{POINT_VIA},{POINT_WORK},.08f,DOLL_STATE_RUN},
            {{POINT_WORK},{POINT_WORK},.59f,DOLL_STATE_SURVEY},
            {{POINT_WORK},{POINT_HOME},.23f,DOLL_STATE_WALK}
        }}},
        {"caravan_patrol",{3,{
            {{POINT_HOME},{POINT_WORK},.25f,DOLL_STATE_PATROL},
            {{POINT_WORK},{POINT_WORK},.50f,DOLL_STATE_GUARD},
            {{POINT_WORK},{POINT_HOME},.25f,DOLL_STATE_PATROL}
        }}},
        {"caravan_craft",{1,{{{POINT_WORK},{POINT_WORK},1,DOLL_STATE_CRAFT}}}}
    };
    for(int role=DOLL_ROLE_CARAVAN_LEAD;role<=DOLL_ROLE_CARAVAN_CRAFT;role++) {
        int index=role-DOLL_ROLE_CARAVAN_LEAD;
        bool guard=role==DOLL_ROLE_CARAVAN_GUARD;
        int slot=r->types++;
        QlcgDollType *type=r->type+slot;
        strcpy(type->id,ids[index]);
        strcpy(type->name,qlcg_doll_role_name(role));
        strcpy(type->schedule,calendars[index]);
        type->role=role;
        type->scale=1;
        type->dialogue_index=slot;
        QlcgDollDialogues *dlg=ensure_dialogue_slot(r,slot);
        if(dlg) {
            dlg->count=1;
            QlcgDollDialogueRule *rule=dlg->rules;
            *rule=(QlcgDollDialogueRule){.trigger=triggers[index],.day=DOLL_DAY_COUNT,.line_count=1,.radius=8,.interval=3};
            strcpy(rule->lines[0],dialogue[index]);
        }
        set_role_defaults(type);
        r->action[r->actions++]=actions[index];
        AiSchedule *schedule=r->schedule+r->schedules++;
        strcpy(schedule->id,calendars[index]);
        for(int day=0;day<DOLL_DAY_COUNT;day++) {
            AiDay *program=schedule->days+day;
            program->count=3;
            AiWindow *duty=program->windows;
            duty->start=guard?16:day==DOLL_DAY_NORMAL?6:8;
            duty->end=guard?6:day==DOLL_DAY_FESTIVAL?14:day==DOLL_DAY_REST?16:18;
            duty->cycle=guard?3:2;
            strcpy(duty->action,actions[index].id);
            program->windows[1]=(AiWindow){.start=guard?10:18,.end=guard?16:22,.cycle=1,.action="village_campfire"};
            program->windows[2]=(AiWindow){.start=0,.end=24,.cycle=1,.action="village_sleep"};
        }
    }
}
static void reset_registry(void) {
    if (!registry) registry = calloc(1, sizeof(*registry));
    else {
        for (int i = 0; i < QLCG_DOLL_TYPES_MAX; i++) free(registry->dialogues[i]);
        memset(registry, 0, sizeof(*registry));
    }
    if (!registry) return;
    ready=true;
    AiBehavior *b=registry->behavior;registry->behaviors=1;
    strcpy(b->id,"village_day");b->day.count=3;
    AiWindow *work=b->day.windows;work->start=6;work->end=18;work->cycle=2;work->condition=1;work->program.count=7;
    const int from[7]={POINT_HOME,POINT_SQUARE,POINT_VIA,POINT_WORK,POINT_WORK,POINT_VIA,POINT_SQUARE};
    const int to[7]={POINT_SQUARE,POINT_VIA,POINT_WORK,POINT_WORK,POINT_VIA,POINT_SQUARE,POINT_HOME};
    for(int i=0;i<7;i++)work->program.phases[i]=(AiPhase){{from[i],0,0},{to[i],0,0},i==3?2.f/3:1.f/18,i==3?DOLL_AI_WORK:DOLL_AI_WALK};
    b->day.windows[1]=(AiWindow){.start=18,.end=21,.cycle=1,.program={1,{{{POINT_HOME,0,0},{POINT_HOME,0,0},1,DOLL_AI_CAMPFIRE}}}};
    b->day.windows[2]=(AiWindow){.start=0,.end=24,.cycle=1,.program={1,{{{POINT_HOME,0,0},{POINT_HOME,0,0},1,DOLL_AI_SLEEP}}}};
    reset_default_schedule(registry,b);
    registry->default_dialogues.count=1;
    registry->default_dialogues.rules[0]=(QlcgDollDialogueRule){
        .trigger=DOLL_TALK_FIELD,.day=DOLL_DAY_COUNT,.radius=16,.interval=3,.line_count=1,
        .speaker="守夜人",.lines={"田里种着庄稼，请沿田边走。"}
    };
    registry->action[registry->actions++]=(AiAction){"priest_rounds",{4,{
        {{POINT_HOME},{POINT_VIA},.2f,DOLL_STATE_WALK},
        {{POINT_VIA},{POINT_WORK},.2f,DOLL_STATE_WALK},
        {{POINT_WORK},{POINT_WORK},.4f,DOLL_STATE_IDLE},
        {{POINT_WORK},{POINT_HOME},.2f,DOLL_STATE_WALK}
    }}};
    AiSchedule *priest=registry->schedule+registry->schedules++;
    strcpy(priest->id,"priest_calendar");
    for(int day=0;day<DOLL_DAY_COUNT;day++)
        priest->days[day]=(AiDay){1,{{.start=0,.end=24,.cycle=1,.action="priest_rounds"}}};
    const char *ids[]={"farmer_type","artisan_type","scout_type","forager_type","carpenter_type","priest_type","mason_type"};
    const char *names[]={"农耕村民","加工村民","巡领村民","采集者","木匠","祭师","石匠"};
    registry->types=DOLL_SETTLEMENT_JOBS;
    for(int i=0;i<DOLL_SETTLEMENT_JOBS;i++) {
        QlcgDollType *t=registry->type+i;strcpy(t->id,ids[i]);strcpy(t->name,names[i]);
        if (i==DOLL_JOB_FORAGER || i==DOLL_JOB_CARPENTER || i==DOLL_JOB_MASON) strcpy(t->behavior,"village_day");
        else strcpy(t->schedule,i==DOLL_JOB_PRIEST?priest->id:registry->schedule[i==2?1:0].id);
        t->role=qlcg_doll_job_role(i);t->scale=1;t->dialogue_index=-1;
        set_role_defaults(t);
    }
    reset_caravan_types(registry);
    bind_registry(registry);
}
void qlcg_doll_types_reset(void) {native_count=0;reset_registry();qlcg_doll_personalities_reset();}
static void ensure(void) {if(!ready)qlcg_doll_types_reset();}
static bool number(const JsVal *obj,const char *key,double low,double high,double fallback,double *out) {
    const JsVal *v=qlcg_js_get(obj,key);double n=v?qlcg_js_num(v,NAN):fallback;
    if((v&&v->type!=JS_NUM)||!isfinite(n)||n<low||n>high)return false;
    *out=n;return true;
}
static bool vector(const JsVal *v,float out[2]) {
    if(!v||v->type!=JS_ARR||v->count!=2)return false;
    for(int i=0;i<2;i++){const JsVal *a=qlcg_js_at(v,i);double n=qlcg_js_num(a,NAN);if(!a||a->type!=JS_NUM||!isfinite(n)||fabs(n)>32)return false;out[i]=(float)n;}
    return true;
}
static int dialogue_choice(const JsVal *value,const char *const *choices,int count) {
    const char *key=qlcg_js_str(value,"");
    for(int i=0;i<count;i++) if(!strcmp(key,choices[i])) return i;
    return -1;
}
static bool dialogue_text(const JsVal *v,char *dest,size_t capacity) {
    const char *s=qlcg_js_str(v,"");
    size_t size=strlen(s);
    if(!size||size>=capacity||!s[strspn(s," ")]||!qlcg_utf8_valid(s,size)) return false;
    for(size_t i=0;i<size;i++) if((unsigned char)s[i]<32) return false;
    memcpy(dest,s,size+1);
    return true;
}
static bool read_dialogues(const JsVal *list,QlcgDollDialogues *set,char *error,size_t cap) {
    static const char *const triggers[]={"player_near","walk","work","campfire","watch","watch_approach",
        "watch_return","watch_field","watch_patrol","idle","run","signal","survey","guard","craft"};
    static const char *const days[]={"normal","rest","festival","any"};
    if(!list||list->type!=JS_ARR||list->count>DOLL_DIALOGUE_RULES) {
        if(error&&cap) snprintf(error,cap,"自动对话应为列表，每个身份最多 %d 条规则。",DOLL_DIALOGUE_RULES);
        return false;
    }
    set->count=list->count;
    for(int i=0;i<list->count;i++) {
        const JsVal *item=list->items[i];
        QlcgDollDialogueRule *rule=set->rules+i;
        *rule=(QlcgDollDialogueRule){0};
        const JsVal *day=qlcg_js_get(item,"day"),*speaker=qlcg_js_get(item,"speaker"),*language=qlcg_js_get(item,"language");
        const JsVal *lines=qlcg_js_get(item,"lines");
        const char *problem=NULL;
        int trigger=dialogue_choice(qlcg_js_get(item,"trigger"),triggers,sizeof(triggers)/sizeof(triggers[0]));
        if(!strcmp(qlcg_js_str(qlcg_js_get(item,"trigger"),""),"patrol")) trigger=DOLL_TALK_PATROL;
        rule->day=day?dialogue_choice(day,days,sizeof(days)/sizeof(days[0])):DOLL_DAY_COUNT;
        double radius,interval;
        if(trigger<0||rule->day<0) problem="请选择有效的触发条件和日期。";
        else if(!number(item,"radius",1,64,8,&radius)) problem="触发距离须为 1 至 64 米。";
        else if(!number(item,"interval",0.5,30,3,&interval)) problem="台词间隔须为 0.5 至 30 秒。";
        else if(language&&!dialogue_text(language,rule->language,sizeof(rule->language)))
            problem="语言须为非空单行文本，最多 95 个 UTF-8 字节。";
        else if(speaker&&(!dialogue_text(speaker,rule->speaker,sizeof(rule->speaker))||
                          strstr(rule->speaker,"】"))) problem="请填写有效署名，或留空以使用身份名称。";
        else if(!lines||lines->type!=JS_ARR||lines->count<1||lines->count>DOLL_DIALOGUE_LINES)
            problem="请填写 1 至 4 句台词。";
        else {
            rule->trigger=(QlcgDollTrigger)trigger;rule->radius=(float)radius;rule->interval=(float)interval;
            rule->line_count=lines->count;
            for(int j=0;j<lines->count;j++)
                if(!dialogue_text(lines->items[j],rule->lines[j],sizeof(rule->lines[j]))) {
                    problem="台词须为非空单行文本，每句最多 255 个 UTF-8 字节。";break;
                }
        }
        if(problem) {
            if(error&&cap) snprintf(error,cap,"自动对话规则 %d：%s",i+1,problem);
            return false;
        }
    }
    return true;
}
static bool point(const JsVal *v,AiPoint *p) {
    if(v&&v->type==JS_ARR){float xy[2];if(!vector(v,xy))return false;*p=(AiPoint){POINT_FIXED,xy[0],xy[1]};return true;}
    const char *s=qlcg_js_str(v,"");const char *keys[]={"home","square","via","work","meeting"};
    for(int i=0;i<POINT_FIXED;i++)if(!strcmp(s,keys[i])){*p=(AiPoint){i,0,0};return true;}
    return false;
}
static int state(const char *s) {
    for(int i=0;i<DOLL_STATE_COUNT;i++)
        if(behaviors[i].id&&!strcmp(s,behaviors[i].id))return i;
    return -1;
}
static bool read_program(const JsVal *phases,AiProgram *program) {
    if(!phases||phases->type!=JS_ARR||phases->count<1||phases->count>AI_PHASES)return false;
    program->count=phases->count;
    double total=0;
    for(int i=0;i<program->count;i++) {
        const JsVal *s=phases->items[i];AiPhase *p=program->phases+i;double duration;
        if(!s||s->type!=JS_OBJ||!point(qlcg_js_get(s,"from"),&p->from)||!point(qlcg_js_get(s,"to"),&p->to)||
           !number(s,"duration",.001,1,1,&duration))return false;
        p->duration=(float)duration;total+=duration;
        p->state=state(qlcg_js_str(qlcg_js_get(s,"state"),""));if(p->state<0)return false;
        p->motion=(uint8_t)qlcg_doll_motion_find(qlcg_js_str(qlcg_js_get(s,"preview"),""));
        if(!behaviors[p->state].moves&&(p->from.kind!=p->to.kind||p->from.x!=p->to.x||p->from.z!=p->to.z))return false;
    }
    return fabs(total-1)<=.00001;
}
static bool read_day(const JsVal *windows,AiDay *day,bool legacy) {
    if(!windows||windows->type!=JS_ARR||windows->count<(legacy?1:0)||windows->count>AI_WINDOWS)return false;
    day->count=windows->count;
    for(int i=0;i<day->count;i++) {
        const JsVal *a=windows->items[i];AiWindow *w=day->windows+i;
        if(!a||a->type!=JS_OBJ||!number(a,"start",0,24,0,&w->start)||!number(a,"end",0,24,24,&w->end)||
           w->start==w->end||!number(a,"cycle_hours",.05,24,1,&w->cycle))return false;
        const JsVal *condition=qlcg_js_get(a,"when");if(condition&&condition->type!=JS_STR)return false;
        const char *when=qlcg_js_str(condition,"always");
        w->condition=!strcmp(when,"always")?0:!strcmp(when,"work_available")?1:!strcmp(when,"no_work")?2:-1;
        if(w->condition<0)return false;
        if(legacy) {
            if(!read_program(qlcg_js_get(a,"phases"),&w->program))return false;
        } else {
            const char *action=qlcg_js_str(qlcg_js_get(a,"action"),"");
            if(!identifier(action)||qlcg_js_get(a,"phases"))return false;
            strcpy(w->action,action);
        }
    }
    return true;
}
static bool read_behavior(const JsVal *v,AiBehavior *b) {
    if(!v||v->type!=JS_OBJ)return false;
    const char *id=qlcg_js_str(qlcg_js_get(v,"id"),"");
    if(!identifier(id)||!read_day(qlcg_js_get(v,"windows"),&b->day,true))return false;
    strcpy(b->id,id);
    return true;
}
static bool read_action(const JsVal *v,AiAction *a) {
    if(!v||v->type!=JS_OBJ)return false;
    const char *id=qlcg_js_str(qlcg_js_get(v,"id"),"");
    if(!identifier(id)||!read_program(qlcg_js_get(v,"phases"),&a->program))return false;
    strcpy(a->id,id);
    return true;
}
static bool read_schedule(const JsVal *v,AiSchedule *s) {
    if(!v||v->type!=JS_OBJ)return false;
    const char *id=qlcg_js_str(qlcg_js_get(v,"id"),"");
    if(!identifier(id))return false;
    strcpy(s->id,id);
    const char *keys[DOLL_DAY_COUNT]={"normal","rest","festival"};
    for(int i=0;i<DOLL_DAY_COUNT;i++) {
        if(!read_day(qlcg_js_get(v,keys[i]),s->days+i,false))return false;
    }
    return true;
}
/* 名称编码组别/时代/阶别 */
static void bind_profession(QlcgDollType *type) {
    static const char *const groups[DOLL_PROFESSION_GROUPS]={"","居民","公职","旅团","军队"};
    const char *name=type->name,*civilization=strchr(name,'_');
    if (!civilization || civilization[1]<'1' || civilization[1]>'4' || civilization[2]!='_') return;
    unsigned group=1;
    for (;group<DOLL_PROFESSION_GROUPS;group++) {
        size_t size=strlen(groups[group]);
        if (size==(size_t)(civilization-name) && !memcmp(name,groups[group],size)) break;
    }
    if (group==DOLL_PROFESSION_GROUPS) return;
    const char *grade=strchr(civilization+3,'_');
    if (!grade || grade[1]<'0' || grade[1]>'9' || grade[2]!='_' || !grade[3]) return;
    type->profession_group=(uint8_t)group;
    type->degree=(uint8_t)(civilization[1]-'0');
    type->grade=(uint8_t)(grade[1]-'0');
}

static bool read_type(const JsVal *v,QlcgDollType *t,int schema) {
    if(!v||v->type!=JS_OBJ)return false;
    const char *id=qlcg_js_str(qlcg_js_get(v,"id"),"");size_t n=strlen(id);
    const char *name=qlcg_js_str(qlcg_js_get(v,"name"),id);
    const JsVal *behavior=qlcg_js_get(v,"behavior"),*day_schedule=qlcg_js_get(v,"schedule");
    const char *logic=qlcg_js_str(behavior,""),*schedule=qlcg_js_str(day_schedule,"");
    const JsVal *label=qlcg_js_get(v,"name");if(label&&label->type!=JS_STR)return false;
    const JsVal *language=qlcg_js_get(v,"dialogue_language");
    if(language&&!dialogue_text(language,t->dialogue_language,sizeof(t->dialogue_language)))return false;
    if(!identifier(id)||n<6||strcmp(id+n-5,"_type")||!*name||strlen(name)>=sizeof(t->name)||
       !qlcg_utf8_valid(name,strlen(name))||(behavior&&!identifier(logic))||
       (day_schedule&&(schema!=2||!identifier(schedule)))||(!behavior&&!day_schedule))return false;
    double role,priority,scale;
    if(!number(v,"role",0,DOLL_ROLE_COUNT-1,0,&role)||floor(role)!=role||!number(v,"priority",-1000,1000,0,&priority)||floor(priority)!=priority||
       !number(v,"scale",.5,1.5,1,&scale))return false;
    strcpy(t->id,id);strcpy(t->name,name);strcpy(t->behavior,logic);t->role=(int)role;t->priority=(int)priority;t->scale=(float)scale;
    strcpy(t->schedule,schedule);
    bind_profession(t);
    set_role_defaults(t);
    const char *keys[]={"home","work","via","facing","meeting"};
    float *values[]={t->home,t->work,t->via,t->facing,t->meeting};
    for(int i=0;i<sizeof(values)/sizeof(*values);i++){const JsVal *a=qlcg_js_get(v,keys[i]);if(a&&!vector(a,values[i]))return false;}
    return fabsf(t->facing[0])+fabsf(t->facing[1])>0;
}
static JsVal *load_json(const char *path) {
    FILE *f=path?qlcg_platform_fopen(path,"rb"):NULL;if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long size=ftell(f);rewind(f);
    if(size<1||size>262144){fclose(f);return NULL;}
    char *text=malloc((size_t)size+1);if(!text){fclose(f);return NULL;}
    bool complete=fread(text,1,(size_t)size,f)==(size_t)size;fclose(f);text[size]=0;
    if(memchr(text,0,(size_t)size)||!qlcg_utf8_valid(text,(size_t)size))complete=false;
    const char *start=text,*error=NULL;
    if(size>=3&&(unsigned char)text[0]==239&&(unsigned char)text[1]==187&&(unsigned char)text[2]==191)start+=3;
    JsVal *json=complete?qlcg_js_parse(start,&error):NULL;free(text);return json;
}
static bool duplicate_id(const JsVal *items,int index,const char *id) {
    for(int i=0;i<index;i++)if(!strcmp(id,qlcg_js_str(qlcg_js_get(items->items[i],"id"),"")))return true;
    return false;
}
static void bind_legacy_defaults(AiRegistry *r) {
    for(int i=0;i<3;i++) {
        QlcgDollType *type=r->type+i;
        if(strcmp(type->schedule,"village_calendar")&&strcmp(type->schedule,"village_watch_calendar"))continue;
        type->schedule[0]=0;
        strcpy(type->behavior,"village_day");
    }
}
static bool load_definitions(const char *path,char *error,size_t cap,bool commit) {
    ensure();if(error&&cap)*error=0;
    JsVal *json=load_json(path);
    AiRegistry *next=registry?clone_registry(registry):NULL;
    bool ok=json&&next&&json->type==JS_OBJ&&qlcg_js_unique_keys(json);
    double schema=0;
    const char *section="schema";int index=-1;
    if(ok)ok=number(json,"schema",1,2,NAN,&schema)&&floor(schema)==schema;
    const JsVal *behaviors=qlcg_js_get(json,"behaviors"),*types=qlcg_js_get(json,"doll_types");
    const JsVal *actions=qlcg_js_get(json,"actions"),*schedules=qlcg_js_get(json,"schedules");
    const JsVal *defaults=qlcg_js_get(json,"default_dialogues");
    if(ok&&defaults) ok=read_dialogues(defaults,&next->default_dialogues,error,cap);
    if(ok&&schema==1&&(actions||schedules))ok=false;
    if(ok&&behaviors) {
        section="behaviors";
        ok=behaviors->type==JS_ARR&&behaviors->count<=QLCG_DOLL_LOGIC_MAX;
        for(int i=0;ok&&i<behaviors->count;i++) {
            index=i;AiBehavior b={0};
            if(!read_behavior(behaviors->items[i],&b)||native_index(b.id)>=0||duplicate_id(behaviors,i,b.id)){ok=false;break;}
            int slot=behavior_index(next,b.id);if(slot<0)slot=next->behaviors++;
            if(slot>=QLCG_DOLL_LOGIC_MAX)ok=false;else next->behavior[slot]=b;
            if(ok&&schema==1&&!strcmp(b.id,"village_day"))bind_legacy_defaults(next);
        }
    }
    if(ok&&actions) {
        section="actions";index=-1;
        ok=actions->type==JS_ARR&&actions->count<=QLCG_DOLL_LOGIC_MAX;
        for(int i=0;ok&&i<actions->count;i++) {
            index=i;AiAction a={0};
            if(!read_action(actions->items[i],&a)||native_index(a.id)>=0||duplicate_id(actions,i,a.id)){ok=false;break;}
            int slot=action_index(next,a.id);if(slot<0)slot=next->actions++;
            if(slot>=QLCG_DOLL_LOGIC_MAX)ok=false;else next->action[slot]=a;
        }
    }
    if(ok&&schedules) {
        section="schedules";index=-1;
        ok=schedules->type==JS_ARR&&schedules->count<=QLCG_DOLL_SCHEDULES_MAX;
        for(int i=0;ok&&i<schedules->count;i++) {
            index=i;AiSchedule s={0};
            if(!read_schedule(schedules->items[i],&s)||duplicate_id(schedules,i,s.id)){ok=false;break;}
            int slot=schedule_index(next,s.id);if(slot<0)slot=next->schedules++;
            if(slot>=QLCG_DOLL_SCHEDULES_MAX)ok=false;else next->schedule[slot]=s;
        }
    }
    if(ok&&types) {
        section="doll_types";index=-1;
        ok=types->type==JS_ARR&&types->count<=QLCG_DOLL_TYPES_MAX;
        for(int i=0;ok&&i<types->count;i++) {
            index=i;QlcgDollType t={0};
            if(!read_type(types->items[i],&t,(int)schema)||duplicate_id(types,i,t.id)){ok=false;break;}
            int slot=type_index(next,t.id);
            int dialogue_index=slot>=0?next->type[slot].dialogue_index:-1;
            if (slot<0) slot=next->types++;
            if(slot>=QLCG_DOLL_TYPES_MAX){ok=false;break;}
            const JsVal *dialogues=qlcg_js_get(types->items[i],"dialogues");
            t.dialogue_index=dialogues?slot:dialogue_index;
            if(dialogues) {
                QlcgDollDialogues *dlg=ensure_dialogue_slot(next,slot);
                if(!dlg||!read_dialogues(dialogues,dlg,error,cap)){ok=false;break;}
            }
            next->type[slot]=t;
        }
    }
    if(ok) {
        section="references";index=-1;
        bool personality=qlcg_js_has(json,"personalities") || qlcg_js_has(json,"temporal_axes");
        ok=(types||behaviors||actions||schedules||defaults||personality)&&bind_registry(next);
        if (ok && personality) {
            section="personality";
            ok=qlcg_doll_personalities_load(json,commit,error,cap);
        }
    }
    if(ok&&commit){
        for(int i=0;i<QLCG_DOLL_TYPES_MAX;i++) free(registry->dialogues[i]);
        *registry=*next;
        memset(next->dialogues,0,sizeof(next->dialogues));
    }
    if(!ok&&error&&cap&&!*error) {
        if(index>=0)snprintf(error,cap,"invalid %s[%d] in %s",section,index,path?path:"");
        else snprintf(error,cap,"invalid %s in %s",section,path?path:"");
    }
    free_registry(next);qlcg_js_free(json);return ok;
}
bool qlcg_doll_types_load(const char *path,char *error,size_t cap) {
    return load_definitions(path,error,cap,true);
}
bool qlcg_doll_types_validate(const char *path,char *error,size_t cap) {
    return load_definitions(path,error,cap,false);
}
static int compare_path(const void *a,const void *b) {return strcmp((const char*)a,(const char*)b);}
int qlcg_doll_types_load_dir(const char *path) {
    ensure();QlDirectory *dir=qlcg_platform_dir_open(path);if(!dir)return 0;
    char (*files)[1024]=calloc(64,sizeof(*files));if(!files){qlcg_platform_dir_close(dir);return 0;}
    int count=0,loaded=0;bool overflow=false;QlDirectoryEntry entry;
    while(qlcg_platform_dir_next(dir,&entry)) {
        size_t n=strlen(entry.name);
        if(entry.directory||n<5||strcmp(entry.name+n-5,".json")||entry.size>262144)continue;
        if(count>=64){fprintf(stderr,"[doll] file limit: %s\n",path);overflow=true;break;}
        snprintf(files[count++],1024,"%s",entry.name);
    }
    qlcg_platform_dir_close(dir);if(overflow){free(files);return 0;}
    qsort(files,(size_t)count,sizeof(*files),compare_path);
    for(int i=0;i<count;i++) {
        char file[2048],error[256];int n=snprintf(file,sizeof(file),"%s/%s",path,files[i]);
        if(n>0&&n<(int)sizeof(file)&&qlcg_doll_types_load(file,error,sizeof(error)))loaded++;
        else fprintf(stderr,"[doll] rejected %s/%s\n",path,files[i]);
    }
    free(files);return loaded;
}
void qlcg_doll_types_init(void) {
    reset_registry();qlcg_doll_personalities_reset();
    qlcg_doll_types_load_dir("content/data/dolls");qlcg_doll_types_load_dir("userdata/mods/dolls");
}
int qlcg_doll_type_count(void) {ensure();return registry->types;}
const QlcgDollDialogues *qlcg_doll_dialogues(const QlcgDollType *type) {
    ensure();
    return !type || type->dialogue_index<0 || type->dialogue_index>=QLCG_DOLL_TYPES_MAX ||
        !registry->dialogues[type->dialogue_index]
        ? &registry->default_dialogues : registry->dialogues[type->dialogue_index];
}
const QlcgDollType *qlcg_doll_type(const char *id) {
    ensure();int i=id?type_index(registry,id):-1;return i<0?NULL:registry->type+i;
}
const QlcgDollType *qlcg_doll_type_for(int role,uint32_t resident_id) {
    ensure();if((unsigned)role>=DOLL_ROLE_COUNT||!registry->role_count[role])return NULL;
    int pick=(int)(resident_id%(unsigned)registry->role_count[role]);
    return registry->type+registry->role_types[role][pick];
}
const QlcgDollType *qlcg_doll_profession(QlcgDollProfessionGroup group,unsigned degree,int role,int grade,uint32_t id) {
    ensure();
    if (!group || (unsigned)group>=DOLL_PROFESSION_GROUPS) return qlcg_doll_type_for(role,id);
    degree=(unsigned)qlcg_clampi((int)degree,1,4);
    for (;degree;degree--) {
        const QlcgDollType *best=NULL;
        uint32_t score=0;
        for (int i=registry->profession_head[group][degree];i>=0;i=registry->profession_next[i]) {
            const QlcgDollType *candidate=registry->type+i;
            if (role>=0 && candidate->role!=role) continue;
            uint32_t stable=qlcg_hash_u32(id^qlcg_hash_str(candidate->id));
            bool within=candidate->grade<=grade, best_within=best && best->grade<=grade;
            if (!best || (within && !best_within) ||
                (within==best_within && (within?candidate->grade>best->grade:candidate->grade<best->grade)) ||
                (candidate->grade==best->grade && (candidate->priority>best->priority ||
                 (candidate->priority==best->priority && stable>score)))) {
                best=candidate;score=stable;
            }
        }
        if (best) return best;
    }
    return group==DOLL_PROFESSION_OFFICE?NULL:qlcg_doll_type_for(role,id);
}

const QlcgDollType *qlcg_doll_commission(unsigned degree,unsigned rank,uint32_t resident) {
    ensure();
    degree=(unsigned)qlcg_clampi((int)degree,1,4);
    for (;degree;degree--) {
        int i=registry->profession_head[DOLL_PROFESSION_ARMY][degree];
        if (i<0) continue;
        const QlcgDollType *choice=registry->type+i;
        if (rank>=3) {
            while (registry->profession_next[i]>=0) i=registry->profession_next[i];
        } else while (rank && registry->profession_next[i]>=0) {
            i=registry->profession_next[i];
            if (registry->type[i].grade!=choice->grade) {rank--;choice=registry->type+i;}
        }
        return registry->type+i;
    }
    return qlcg_doll_type_for(rank>=3?DOLL_ROLE_CARAVAN_LEAD:DOLL_ROLE_CARAVAN_GUARD,resident);
}

const char *qlcg_doll_profession_name(const QlcgDollType *type) {
    if (!type) return NULL;
    const char *title=type->profession_group?strrchr(type->name,'_'):NULL;
    return title?title+1:type->name;
}

bool qlcg_doll_logic_register(const char *id,QlcgDollLogicFn sample) {
    ensure();if(!identifier(id)||!sample||behavior_index(registry,id)>=0||action_index(registry,id)>=0||native_index(id)>=0||native_count==AI_NATIVE)return false;
    strcpy(native[native_count].id,id);native[native_count++].fn=sample;return true;
}
static void resolve_point(const AiPoint *p,const QlcgDollAIContext *c,float out[2]) {
    const float fixed[2]={p->x,p->z};
    const float *points[]={c->home,square,c->via,c->work,c->meeting,fixed};
    out[0]=points[p->kind][0];out[1]=points[p->kind][1];
}
static bool sample_native(int index,const QlcgDollAIContext *c,QlcgDollAIResult *out) {
    if(index< -native_count||!native[-index-1].fn(c,out))return false;
    const QlcgDollBehaviorInfo *info=qlcg_doll_behavior_info(out->state);
    return info&&info->id&&isfinite(out->x)&&isfinite(out->z)&&isfinite(out->yaw)&&fabsf(out->x)<=48&&fabsf(out->z)<=48;
}
static const AiWindow *find_window(const AiDay *day,double hour,bool work_available) {
    for(int i=0;i<day->count;i++) {
        const AiWindow *w=day->windows+i;
        if(w->condition==1&&!work_available)continue;
        if(w->condition==2&&work_available)continue;
        bool within=w->start<w->end?hour>=w->start&&hour<w->end:hour>=w->start||hour<w->end;
        if(within)return w;
    }
    return NULL;
}
static void sample_program(const AiProgram *program,double phase,const QlcgDollAIContext *c,QlcgDollAIResult *out) {
    int segment=0;
    while(segment<program->count-1&&phase>=program->phases[segment].duration)phase-=program->phases[segment++].duration;
    const AiPhase *p=program->phases+segment;float a[2],z[2];resolve_point(&p->from,c,a);resolve_point(&p->to,c,z);
    float t=(float)(phase/p->duration);t=fmaxf(0,fminf(1,t));float vx=z[0]-a[0],vz=z[1]-a[1];
    out->x=a[0]+vx*t;out->z=a[1]+vz*t;
    out->moving=behaviors[p->state].moves&&fabsf(vx)+fabsf(vz)>.00001f;
    out->state=p->state;out->motion=p->motion;
    if(!out->moving) {
        bool face=p->state==DOLL_STATE_WORK||p->state==DOLL_STATE_WATCH||p->state>=DOLL_STATE_IDLE;
        vx=face?c->facing[0]:0;vz=face?c->facing[1]:1;
        if(p->state==DOLL_AI_CAMPFIRE) {
            const float *target=p->from.kind==POINT_MEETING?square:c->campfire;
            float dx=target[0]-out->x,dz=target[1]-out->z;
            if(fabsf(dx)+fabsf(dz)>.00001f){vx=dx;vz=dz;}
        }
    }
    out->yaw=atan2f(vx,vz);
}
bool qlcg_doll_ai_sample(const QlcgDollType *type,const QlcgDollAIContext *c,QlcgDollAIResult *out) {
    ensure();if(!type||!c||!out||!isfinite(c->local_hour))return false;
    memset(out,0,sizeof(*out));out->x=c->home[0];out->z=c->home[1];out->state=DOLL_AI_SLEEP;
    double hour=fmod(c->local_hour,24);if(hour<0)hour+=24;
    const AiWindow *window=NULL;
    const AiProgram *program=NULL;
    if(type->schedule[0]) {
        if(type->schedule_index<0||type->schedule_index>=registry->schedules)return false;
        QlcgDollDayKind day=c->day_kind;
        if((unsigned)day>=DOLL_DAY_COUNT)day=DOLL_DAY_NORMAL;
        window=find_window(&registry->schedule[type->schedule_index].days[day],hour,c->work_available);
        if(window) {
            int action=window->action_index;
            if(action<0)return sample_native(action,c,out);
            program=&registry->action[action].program;
        }
    }
    if(!window&&type->behavior[0]) {
        int index=type->logic_index;
        if(index<0)return sample_native(index,c,out);
        if(index>=registry->behaviors)return false;
        window=find_window(&registry->behavior[index].day,hour,c->work_available);
        if(window)program=&window->program;
    }
    if(window) {
        double elapsed=hour-window->start;if(elapsed<0)elapsed+=24;
        sample_program(program,fmod(elapsed/window->cycle,1),c,out);
    }
    return true;
}
