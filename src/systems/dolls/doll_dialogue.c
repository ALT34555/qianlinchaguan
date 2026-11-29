#include "doll_dialogue.h"
#include "../../core/i18n.h"
#include <string.h>

static bool matches_state(QlcgDollTrigger trigger,int state,bool field_contact) {
    switch(trigger) {
        case DOLL_TALK_NEAR: return true;
        case DOLL_TALK_WALK: return state==DOLL_STATE_WALK;
        case DOLL_TALK_WORK: return state==DOLL_STATE_WORK;
        case DOLL_TALK_CAMPFIRE: return state==DOLL_STATE_CAMPFIRE;
        case DOLL_TALK_WATCH: return state==DOLL_STATE_WATCH;
        case DOLL_TALK_APPROACH: return state==DOLL_STATE_APPROACH;
        case DOLL_TALK_RETURN: return state==DOLL_STATE_RETURN;
        case DOLL_TALK_FIELD: return state==DOLL_STATE_PROTECT&&field_contact;
        case DOLL_TALK_PATROL: return state==DOLL_STATE_PATROL;
        case DOLL_TALK_IDLE: return state==DOLL_STATE_IDLE;
        case DOLL_TALK_RUN: return state==DOLL_STATE_RUN;
        case DOLL_TALK_SIGNAL: return state==DOLL_STATE_SIGNAL;
        case DOLL_TALK_SURVEY: return state==DOLL_STATE_SURVEY;
        case DOLL_TALK_GUARD: return state==DOLL_STATE_GUARD;
        case DOLL_TALK_CRAFT: return state==DOLL_STATE_CRAFT;
    }
    return false;
}

bool qlcg_doll_dialogue_step_mode(QlcgDollConversation *c,const QlcgDollType *type,const char *language,QlcgDollDayKind day,
                                 int state,bool field_contact,float distance_sq,float elapsed,bool ambient,QlcgDollSpeech *speech) {
    if (!type || distance_sq>65*65) {*c=(QlcgDollConversation){0};return false;}
    if (type->dialogue_language[0]) language=type->dialogue_language;
    language=qlcg_i18n_legacy_code(language);
    const QlcgDollDialogues *set=qlcg_doll_dialogues(type);
    uint32_t matches=0;
    int localized=-1,generic=-1;
    for(int i=0;i<set->count;i++) {
        const QlcgDollDialogueRule *rule=set->rules+i;
        if (ambient && rule->trigger!=DOLL_TALK_NEAR && rule->trigger!=DOLL_TALK_IDLE) continue;
        bool tagged=rule->language[0]!=0;
        if(tagged && (!language || strcmp(qlcg_i18n_legacy_code(rule->language),language))) continue;
        uint32_t bit=UINT32_C(1)<<i;
        float radius=rule->radius+((c->matches&bit)?1.0f:0.0f);
        if(distance_sq>radius*radius||(rule->day!=DOLL_DAY_COUNT&&rule->day!=(int)day)||
           !matches_state(rule->trigger,state,field_contact)) continue;
        matches|=bit;
        if(tagged) {if(localized<0) localized=i;}
        else if(generic<0) generic=i;
    }
    int first=localized>=0?localized:generic;
    uint32_t entered=matches&~c->matches;
    c->matches=matches;
    if(first<0) { c->next_line=0;return false; }
    if(entered&(UINT32_C(1)<<first)) {
        c->rule=first;c->next_line=0;c->remaining=0;
    } else {
        if(c->rule!=first) c->next_line=0;
        if(!c->next_line) return false;
        c->remaining-=elapsed;
        if(c->remaining>0) return false;
    }
    const QlcgDollDialogueRule *rule=set->rules+first;
    speech->speaker=rule->speaker[0]?rule->speaker:type->name;
    speech->text=rule->lines[c->next_line++];
    speech->language=qlcg_i18n_legacy_code(rule->language);
    if(c->next_line==rule->line_count) c->next_line=0;
    c->remaining=rule->interval;
    return true;
}

bool qlcg_doll_dialogue_step(QlcgDollConversation *c,const QlcgDollType *type,const char *language,QlcgDollDayKind day,
                            int state,bool field_contact,float distance_sq,float elapsed,QlcgDollSpeech *speech) {
    return qlcg_doll_dialogue_step_mode(c,type,language,day,state,field_contact,distance_sq,elapsed,false,speech);
}
