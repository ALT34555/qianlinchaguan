#include "world_culture.h"
#include "systems/civilization/faction_naming.h"
#include "core/json_dom.h"
#include "systems/world/world_infinite.h"
#include "systems/world/world_coords.h"
#include "systems/world/save_fields.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

enum { MAX_TEMPLATES = 16, MAX_NAMES = 4096 };
typedef struct {
    const char *language, *label;
    const JsVal *clans, *given;
    QlcgCulture templates[MAX_TEMPLATES];
    int count;
} CulturePool;

static CulturePool pools[QLCG_MAX_LOCALES];
static unsigned pool_count;
static unsigned builtin_count;
static JsVal *builtin_names[QLCG_BUILTIN_LOCALES];

static const char *read_text(const JsVal *value,size_t capacity) {
    const char *text=qlcg_js_str(value,"");
    size_t length=strlen(text);
    return length && length<capacity && qlcg_utf8_valid(text,length)?text:NULL;
}

static bool valid_names(const JsVal *values) {
    if (!values || values->type!=JS_ARR || !values->count || values->count>MAX_NAMES) return false;
    for (int i=0;i<values->count;i++)
        if (!read_text(qlcg_js_at(values,i),161)) return false;
    return true;
}

static int natural_number(const JsVal *object,const char *key,int max) {
    double value=qlcg_js_num(qlcg_js_get(object,key),-1);
    return value>=0 && value<=max && floor(value)==value?(int)value:-1;
}

static bool valid_date(int month,int day) {
    static const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return month>=1 && month<=12 && day>=1 && day<=lengths[month-1];
}

static bool read_template(QlcgCulture *out,const JsVal *item,const char *language) {
    const JsVal *feast=qlcg_js_get(item,"festival");
    const char *name=read_text(qlcg_js_get(item,"name"),sizeof(out->name));
    const char *ritual=read_text(qlcg_js_get(item,"ritual"),sizeof(out->observances.ritual));
    const char *label=read_text(qlcg_js_get(feast,"name"),sizeof(out->observances.festival));
    int willingness=natural_number(item,"expansion_willingness",100);
    int month=natural_number(feast,"month",12),day=natural_number(feast,"day",31);
    if (!name || !ritual || !label || willingness<0 || !valid_date(month,day)) return false;
    strcpy(out->language,language);
    strcpy(out->name,name);
    strcpy(out->observances.ritual,ritual);
    strcpy(out->observances.festival,label);
    out->expansion_willingness=(uint8_t)willingness;
    out->observances.month=(uint8_t)month;
    out->observances.day=(uint8_t)day;
    return true;
}

static QlcgCulture default_culture(const char *language,const char *label) {
    QlcgCulture culture={.expansion_willingness=50,
        .observances={"Firstfruits offering","Harvest Fair",9,21}};
    snprintf(culture.language,sizeof(culture.language),"%s",language);
    snprintf(culture.name,sizeof(culture.name),"%s",label);
    return culture;
}

static bool read_pool(CulturePool *out,const QlLocaleMeta *meta,const JsVal *item,const JsVal *templates) {
    out->language=meta->code;
    out->label=meta->label;
    out->clans=qlcg_js_get(item,"clans");
    out->given=qlcg_js_get(item,"given");
    if (!valid_names(out->clans) || !valid_names(out->given) || !qlcg_js_unique_keys(item)) return false;
    if (!templates) {
        out->templates[0]=default_culture(out->language,out->label);
        out->count=1;
        return true;
    }
    if (templates->type!=JS_ARR || !templates->count || templates->count>MAX_TEMPLATES) return false;
    out->count=templates->count;
    for (int i=0;i<out->count;i++)
        if (!read_template(out->templates+i,qlcg_js_at(templates,i),out->language)) return false;
    return true;
}

static void load_builtins(void) {
    static bool loaded;
    if (loaded) return;
    loaded=true;
    JsVal *catalog=qlcg_js_load("content/data/world/cultures.json",NULL);
    for (int i=0;i<QLCG_BUILTIN_LOCALES;i++) {
        const QlLocaleMeta *meta=qlcg_i18n_meta(i);
        char path[96];
        snprintf(path,sizeof(path),"content/data/world/names/%s.json",meta->code);
        builtin_names[i]=qlcg_js_load(path,NULL);
        if (read_pool(pools+builtin_count,meta,builtin_names[i],qlcg_js_get(catalog,meta->code))) {
            builtin_count++;
        } else {
            fprintf(stderr,"[culture] missing or invalid name pool: %s\n",path);
        }
    }
    qlcg_js_free(catalog);
}

static void load_catalog(void) {
    static uint32_t loaded_revision;
    uint32_t revision=qlcg_i18n_name_pool_revision();
    if (revision==loaded_revision) return;
    loaded_revision=revision;
    load_builtins();
    pool_count=builtin_count;
    for (int i=QLCG_BUILTIN_LOCALES;i<qlcg_i18n_count();i++) {
        const JsVal *templates;
        const JsVal *item=qlcg_i18n_name_pool(i,&templates);
        if (!item) continue;
        if (read_pool(pools+pool_count,qlcg_i18n_meta(i),item,templates)) pool_count++;
        else fprintf(stderr,"[culture] invalid names/people.json: %s\n",qlcg_i18n_meta(i)->code);
    }
}

static uint32_t world_seed(const MacroWorld *w) {
    return qlcg_infinite_seed(w->opt.seed,w->opt.plane_x,w->opt.plane_z);
}

static unsigned automatic_culture_languages(const WorldCreatorOptions *opt,unsigned choices[QLCG_MAX_LOCALES]) {
    const char *locale=qlcg_i18n_get_locale();
    unsigned count=0,fallback=0;
    for (unsigned i=0;i<pool_count;i++) {
        if (qlcg_culture_checked(opt,pools[i].language)) choices[count++]=i;
        if (!strcmp(locale,pools[i].language)) fallback=i;
    }
    if (!count && pool_count) choices[count++]=fallback;
    return count;
}

void qlcg_culture_assign(const MacroWorld *w,TerritoryFaction *f) {
    f->culture_id=0;
    double shortest=INFINITY;
    for (unsigned i=0;i<w->cultures.count;i++) {
        const QlcgCulture *culture=w->cultures.entries+i;
        double dx=(double)qlcg_chunk_delta_x(w,(int64_t)f->cx-culture->origin_cx);
        double dz=(double)f->cz-culture->origin_cz;
        double distance=dx*dx+dz*dz;
        if (distance>=shortest) continue;
        shortest=distance;
        f->culture_id=(uint16_t)(i+1);
    }
}

void qlcg_world_seed_cultures(MacroWorld *w) {
    int flags[MAX_FACTIONS],count=0;
    for (int i=0;i<w->faction_count;i++) {
        w->factions[i].culture_id=0;
        if (w->factions[i].active) flags[count++]=i;
    }
    w->cultures.count=(uint16_t)(count/3);
    if (!w->cultures.count) return;
    load_catalog();
    unsigned languages[QLCG_MAX_LOCALES],selected[QLCG_MAX_LOCALES]={0};
    unsigned language_count=automatic_culture_languages(&w->opt,languages);
    uint32_t seed=world_seed(w),rng=seed^0xe180733du,language_rng=seed^0x0c8abdb1u;
    for (unsigned i=language_count;i>1;i--) {
        unsigned pick=qlcg_hash_u32(++language_rng)%i,tail=languages[i-1];
        languages[i-1]=languages[pick];
        languages[pick]=tail;
    }
    for (unsigned i=0;i<w->cultures.count;i++) {
        unsigned pick=i+qlcg_hash_u32(++rng)%(count-i);
        int flag=flags[pick];
        flags[pick]=flags[i];
        QlcgCulture *culture=w->cultures.entries+i;
        if (language_count) {
            unsigned language=languages[i%language_count];
            const CulturePool *pool=pools+language;
            unsigned offset=qlcg_hash_u32(seed^language)%pool->count;
            *culture=pool->templates[(offset+selected[language]++)%pool->count];
        } else {
            *culture=default_culture("en","Riverfolk");
        }
        culture->origin_cx=w->factions[flag].cx;
        culture->origin_cz=w->factions[flag].cz;
    }
    for (int i=0;i<w->faction_count;i++) qlcg_culture_assign(w,w->factions+i);
}

const QlcgCulture *qlcg_culture_for_faction(const MacroWorld *w,const TerritoryFaction *f) {
    return w && f && f->culture_id && f->culture_id<=w->cultures.count?
        w->cultures.entries+f->culture_id-1:NULL;
}

static const CulturePool *pool_for_language(const char *language) {
    language=qlcg_i18n_legacy_code(language);
    for (unsigned i=0;i<pool_count;i++)
        if (!strcmp(pools[i].language,language)) return pools+i;
    return NULL;
}

const char *qlcg_culture_language_label(const char *language) {
    load_catalog();
    const CulturePool *pool=pool_for_language(language);
    return pool?pool->label:language;
}

int qlcg_culture_languages(const char *codes[QLCG_MAX_LOCALES],const char *labels[QLCG_MAX_LOCALES]) {
    load_catalog();
    int count=0;
    for (int row=0;row<qlcg_i18n_count();row++) {
        const QlLocaleMeta *meta=qlcg_i18n_meta(qlcg_i18n_display_index(row));
        const CulturePool *pool=pool_for_language(meta->code);
        if (!pool) continue;
        codes[count]=pool->language;
        labels[count++]=pool->label;
    }
    return count;
}

static const CulturePool *site_pool(const MacroWorld *w,const TerritoryFaction *f,uint32_t site) {
    load_catalog();
    if (!pool_count) return NULL;
    const QlcgCulture *culture=qlcg_culture_for_faction(w,f);
    if (culture) return pool_for_language(culture->language);
    if (!w) return pools+qlcg_hash_u32(site)%pool_count;
    unsigned choices[QLCG_MAX_LOCALES];
    unsigned count=automatic_culture_languages(&w->opt,choices);
    return pools+choices[qlcg_hash_u32(site)%count];
}

static const char *name_from_pool(const CulturePool *pool,uint32_t site,uint32_t draw,bool clan) {
    if (!pool) return NULL;
    const JsVal *names=clan?pool->clans:pool->given;
    uint32_t key=qlcg_hash_u32(draw^site^(clan?0x8af34629u:0x53b90cb9u));
    return qlcg_js_str(qlcg_js_at(names,key%(unsigned)names->count),NULL);
}

const char *qlcg_culture_pick_name(const MacroWorld *w,const TerritoryFaction *f,uint32_t draw,bool clan) {
    uint32_t site=f?qlcg_hash_str(f->uid):w?world_seed(w):0;
    return name_from_pool(site_pool(w,f,site),site,draw,clan);
}

void qlcg_culture_pick_leader_names(const MacroWorld *w,const char *names[MAX_FACTIONS]) {
    load_catalog();
    const CulturePool *by_culture[QLCG_CULTURE_LIMIT];
    for (unsigned i=0;i<w->cultures.count;i++)
        by_culture[i]=pool_for_language(w->cultures.entries[i].language);
    unsigned choices[QLCG_MAX_LOCALES];
    unsigned count=automatic_culture_languages(&w->opt,choices);
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        names[i]=NULL;
        if (!f->active || !f->leader_id) continue;
        if (f->is_player && w->opt.ren_ming[0]) {names[i]=w->opt.ren_ming;continue;}
        uint32_t site=qlcg_hash_str(f->uid);
        const CulturePool *pool=NULL;
        if (f->culture_id && f->culture_id<=w->cultures.count) pool=by_culture[f->culture_id-1];
        else if (count) pool=pools+choices[qlcg_hash_u32(site)%count];
        names[i]=name_from_pool(pool,site,f->leader_id,false);
    }
}

QlcgCulture qlcg_culture_draft(const MacroWorld *w,const TerritoryFaction *f) {
    const QlcgCulture *local=qlcg_culture_for_faction(w,f);
    if (local) return *local;
    uint32_t site=qlcg_hash_str(f->uid);
    const CulturePool *pool=site_pool(w,f,site);
    return pool?pool->templates[qlcg_hash_u32(site^0x2bd0718du)%pool->count]:default_culture("en","Riverfolk");
}

static bool write_local(MacroWorld *w,TerritoryFaction *f,QlcgCulture culture) {
    const QlcgCulture *prior=qlcg_culture_for_faction(w,f);
    culture.origin_cx=f->cx;culture.origin_cz=f->cz;
    if (prior && prior->origin_cx==f->cx && prior->origin_cz==f->cz) {
        w->cultures.entries[f->culture_id-1]=culture;
        return true;
    }
    if (w->cultures.count>=QLCG_CULTURE_LIMIT) return false;
    w->cultures.entries[w->cultures.count++]=culture;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active) qlcg_culture_assign(w,w->factions+i);
    return true;
}

static bool culture_fields_valid(const QlcgCulture *c) {
    return c->name[0] && c->language[0] && c->observances.ritual[0] && c->observances.festival[0] &&
        c->expansion_willingness<=100 && valid_date(c->observances.month,c->observances.day);
}

bool qlcg_culture_customize(MacroWorld *w,TerritoryFaction *f,const QlcgCulture *draft) {
    if (!w || !f || !f->active || !draft || !culture_fields_valid(draft)) return false;
    const char *fields[]={draft->name,draft->language,draft->observances.ritual,draft->observances.festival};
    size_t caps[]={sizeof(draft->name),sizeof(draft->language),sizeof(draft->observances.ritual),sizeof(draft->observances.festival)};
    for (size_t i=0;i<sizeof(fields)/sizeof(*fields);i++) {
        const char *end=memchr(fields[i],0,caps[i]);
        if (!end || !qlcg_utf8_valid(fields[i],(size_t)(end-fields[i]))) return false;
    }
    const QlcgCulture *prior=qlcg_culture_for_faction(w,f);
    load_catalog();
    if (!pool_for_language(draft->language) && (!prior || strcmp(prior->language,draft->language))) return false;
    if (!write_local(w,f,*draft)) return false;
    w->territory_revision++;
    return true;
}

void qlcg_culture_evolve(MacroWorld *w,TerritoryFaction *f) {
    QlcgCulture evolved=qlcg_culture_draft(w,f);
    load_catalog();
    const CulturePool *pool=pool_for_language(evolved.language);
    uint32_t draw=qlcg_hash_u32(qlcg_hash_str(f->uid)^(unsigned)f->level);
    int step=evolved.expansion_willingness<75?8:-8;
    evolved.expansion_willingness=(uint8_t)(evolved.expansion_willingness+step);
    for (int i=0;pool && i<pool->count;i++) {
        const QlcgCulture *candidate=pool->templates+(draw+i)%pool->count;
        if (!strcmp(candidate->observances.festival,evolved.observances.festival)) continue;
        evolved.observances=candidate->observances;
        break;
    }
    const QlcgCulture *before=qlcg_culture_for_faction(w,f);
    if (before && (before->origin_cx!=f->cx || before->origin_cz!=f->cz)) {
        const char *place=f->name[0]?f->name:f->auto_name;
        if (*place) {
            size_t length=strlen(place);
            if (length>=sizeof(evolved.name)) {
                length=sizeof(evolved.name)-1;
                while (((unsigned char)place[length]&0xc0)==0x80) length--;
            }
            memcpy(evolved.name,place,length);
            evolved.name[length]=0;
        }
    }
    write_local(w,f,evolved);
}

static void culture_fields(QlCodec *io,QlcgCulture *c,const WorldCreatorOptions *opt) {
    c->origin_cx=qlcg_io_i32(io,c->origin_cx);
    c->origin_cz=qlcg_io_i32(io,c->origin_cz);
    qlcg_io_string(io,c->name,sizeof(c->name));
    qlcg_io_string(io,c->language,sizeof(c->language));
    c->expansion_willingness=(uint8_t)qlcg_io_uint(io,c->expansion_willingness,1);
    qlcg_io_string(io,c->observances.ritual,sizeof(c->observances.ritual));
    qlcg_io_string(io,c->observances.festival,sizeof(c->observances.festival));
    c->observances.month=(uint8_t)qlcg_io_uint(io,c->observances.month,1);
    c->observances.day=(uint8_t)qlcg_io_uint(io,c->observances.day,1);
    int x=opt->equator_chunks/2,z=opt->equator_chunks/(opt->map_mode==WORLD_MAP_INFINITE?2:4);
    if (!culture_fields_valid(c) || c->origin_cx< -x || c->origin_cx>=x ||
        c->origin_cz< -z || c->origin_cz>=z) io->ok=false;
}

void qlcg_cultures_write(QlCodec *io,const QlcgCultureSet *cultures,const WorldCreatorOptions *opt) {
    if (cultures->count>QLCG_CULTURE_LIMIT) io->ok=false;
    qlcg_io_uint(io,cultures->count,2);
    for (unsigned i=0;i<cultures->count && io->ok;i++) {
        QlcgCulture c=cultures->entries[i];
        culture_fields(io,&c,opt);
    }
}

void qlcg_cultures_read(QlCodec *io,QlcgCultureSet *cultures,const WorldCreatorOptions *opt) {
    cultures->count=(uint16_t)qlcg_io_uint(io,0,2);
    if (cultures->count>QLCG_CULTURE_LIMIT) io->ok=false;
    for (unsigned i=0;i<cultures->count && io->ok;i++) {
        QlcgCulture *c=cultures->entries+i;
        culture_fields(io,c,opt);
        for (unsigned j=0;j<i;j++) {
            const QlcgCulture *other=cultures->entries+j;
            if (c->origin_cx==other->origin_cx && c->origin_cz==other->origin_cz) io->ok=false;
        }
    }
}
