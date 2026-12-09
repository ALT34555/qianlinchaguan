#include "civ_content.h"
#include "core/json_dom.h"
#include "core/config.h"
#include "platform/platform.h"
#include "core/binary.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const QlcgClimateZoneInfo ZONE_INFO[QLCG_ZONE_COUNT] = {
    { "climate.zone.tropical_rainforest",  0, 0, 3, { 46, 110,  52 } },
    { "climate.zone.tropical_monsoon",     0, 0, 4, { 64, 128,  54 } },
    { "climate.zone.tropical_savanna",     0, 0, 2, {154, 158,  66 } },
    { "climate.zone.tropical_desert",      0, 0, 0, {214, 178, 110 } },
    { "climate.zone.subtropical_evergreen",1, 0, 3, { 74, 132,  64 } },
    { "climate.zone.subtropical_monsoon",  1, 0, 4, { 86, 146,  70 } },
    { "climate.zone.subtropical_deciduous",1, 2, 3, {128, 142,  72 } },
    { "climate.zone.subtropical_steppe",   1, 2, 2, {176, 168,  88 } },
    { "climate.zone.subtropical_desert",   1, 1, 0, {206, 176, 116 } },
    { "climate.zone.temperate_rainforest", 2, 1, 3, { 58, 118,  82 } },
    { "climate.zone.temperate_deciduous",  2, 2, 3, {104, 138,  76 } },
    { "climate.zone.temperate_monsoon",    2, 2, 4, { 92, 136,  74 } },
    { "climate.zone.temperate_steppe",     2, 2, 2, {178, 160,  86 } },
    { "climate.zone.temperate_desert",     2, 2, 0, {196, 172, 124 } },
    { "climate.zone.boreal_mixed",         2, 3, 3, { 72, 112,  96 } },
    { "climate.zone.taiga",                3, 3, 3, { 56,  96,  88 } },
    { "climate.zone.boreal_steppe",        3, 3, 2, {150, 142, 100 } },
    { "climate.zone.tundra",               3, 4, 2, {128, 138, 124 } },
    { "climate.zone.cold_desert",          3, 3, 0, {160, 156, 144 } },
    { "climate.zone.ice_cap",              4, 4, 1, {226, 236, 244 } }
};

const char *qlcg_climate_zone_key(int zone) {
    if (zone < 0 || zone >= QLCG_ZONE_COUNT) return "climate.zone.unknown";
    return ZONE_INFO[zone].key;
}

const QlcgClimateZoneInfo *qlcg_climate_zone_info(int zone) {
    if (zone < 0 || zone >= QLCG_ZONE_COUNT) return NULL;
    return &ZONE_INFO[zone];
}

typedef struct {
    QlcgFarmlandType farms[QLCG_FARMLAND_TYPES];
    QlcgCropType crops[QLCG_CROP_TYPES];
    QlcgClimateType climates[QLCG_CLIMATE_TYPES];
    int nf,nc,nt;
} CivCatalog;
static CivCatalog *catalog;
static bool attempted;
static bool (*plant_exists_cb)(const char *id);
static const QlcgCivRange temp_range={-100,100},amp_range={0,100},wet_range={0,1},rain_range={0,20000};
void qlcg_civ_content_set_plant_exists(bool (*fn)(const char *id)) { plant_exists_cb=fn; }

static int order(const void *a,const void *b) { return strcmp(a,b); }
static bool identifier(const char *s) {
    if (!s || !*s || strlen(s)>=QLCG_CIV_TYPE_ID) return false;
    for (;*s;s++) if (!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||strchr("._:-",*s))) return false;
    return true;
}
static bool text(const JsVal *o,const char *key,char *out,size_t size,bool id) {
    const char *s=qlcg_js_str(qlcg_js_get(o,key),NULL);
    if (!s || !*s || strlen(s)>=size || !qlcg_utf8_valid(s,strlen(s)) || (id&&!identifier(s))) return false;
    memcpy(out,s,strlen(s)+1);return true;
}
static bool number(const JsVal *o,const char *key,double fallback,double min,double max,double *out) {
    const JsVal *v=qlcg_js_get(o,key);double n=v?qlcg_js_num(v,NAN):fallback;
    if ((v&&v->type!=JS_NUM)||!isfinite(n)||n<min||n>max) return false;
    *out=n;return true;
}
static bool integer(const JsVal *o,const char *key,int fallback,int min,int max,int *out) {
    double n;if (!number(o,key,fallback,min,max,&n)||floor(n)!=n)return false;*out=(int)n;return true;
}
static bool real(const JsVal *o,const char *key,float fallback,float min,float max,float *out) {
    double n;if(!number(o,key,fallback,min,max,&n))return false;*out=(float)n;return true;
}
static bool range(const JsVal *o,const char *key,QlcgCivRange bounds,QlcgCivRange *out) {
    const JsVal *v=qlcg_js_get(o,key);*out=bounds;if(!v)return true;
    if(v->type!=JS_ARR||v->count!=2||v->items[0]->type!=JS_NUM||v->items[1]->type!=JS_NUM)return false;
    double a=qlcg_js_num(v->items[0],NAN),b=qlcg_js_num(v->items[1],NAN);
    if(!isfinite(a)||!isfinite(b)||a>b||a<bounds.min||b>bounds.max)return false;
    out->min=(float)a;out->max=(float)b;return true;
}
static bool rgb(const JsVal *o,const char *key,uint32_t fallback,uint32_t *out) {
    const JsVal *v=qlcg_js_get(o,key);if(!v){*out=fallback;return true;}
    const char *s=qlcg_js_str(v,NULL);if(!s||strlen(s)!=7||s[0]!='#')return false;
    for(int i=1;i<7;i++)if(!strchr("0123456789abcdefABCDEF",s[i]))return false;
    *out=(uint32_t)strtoul(s+1,NULL,16);return true;
}
static const QlcgFarmlandType *farm_in(const CivCatalog *c,const char *id) {
    for(int i=0;i<c->nf;i++)if(!strcmp(c->farms[i].id,id))return c->farms+i;return NULL;
}
static int climate_in(const CivCatalog *c,const char *id) {
    for(int i=0;i<c->nt;i++)if(!strcmp(c->climates[i].id,id))return i;return -1;
}
static bool farmland(CivCatalog *c,const JsVal *o) {
    if(c->nf>=QLCG_FARMLAND_TYPES||o->type!=JS_OBJ)return false;
    QlcgFarmlandType t={0};
    if(!text(o,"id",t.id,sizeof(t.id),true)||!text(o,"name",t.name,sizeof(t.name),false)||
       farm_in(c,t.id))return false;
    if(!rgb(o,"soil_rgb",0x705135,&t.soil_rgb)||!real(o,"width",QLCG_FARMLAND_SIDE,4,QLCG_FARMLAND_SIDE,&t.width)||
       !real(o,"depth",QLCG_FARMLAND_SIDE,4,QLCG_FARMLAND_SIDE,&t.depth)||!real(o,"ridge_period",4,4,24,&t.ridge_period)||
       !real(o,"ridge_strength",.25f,0,1,&t.ridge_strength)||!integer(o,"priority",0,-9999,9999,&t.priority)||
       !integer(o,"chunk_type",QLCG_CHUNK_DRY_FIELD,QLCG_CHUNK_FARM_FIRST,QLCG_CHUNK_FARM_LAST,&t.chunk_type))return false;
    c->farms[c->nf++]=t;return true;
}
static bool crop_plant_exists(const char *id,JsVal **nong_cache) {
    if(plant_exists_cb && plant_exists_cb(id))return true;
    if(!*nong_cache)*nong_cache=qlcg_js_load("content/data/world/plants/nong.json",NULL);
    const JsVal *list=qlcg_js_get(*nong_cache,"plants");
    if(!list||list->type!=JS_ARR)return false;
    for(int i=0;i<list->count;i++){
        const JsVal *p=list->items[i];
        if(!p||p->type!=JS_OBJ||qlcg_js_str(qlcg_js_get(p,"state"),NULL))continue;
        const char *pid=qlcg_js_str(qlcg_js_get(p,"id"),NULL);
        if(pid&&!strcmp(pid,id))return true;
    }
    return false;
}
static bool crop(CivCatalog *c,const JsVal *o,JsVal **nong_cache) {
    if(c->nc>=QLCG_CROP_TYPES||o->type!=JS_OBJ)return false;
    QlcgCropType t={0};t.selectable=true;
    if(!text(o,"id",t.id,sizeof(t.id),true)||!text(o,"name",t.name,sizeof(t.name),false)||
       !text(o,"plant_id",t.plant_id,sizeof(t.plant_id),true)||!text(o,"farmland_id",t.farmland_id,sizeof(t.farmland_id),true)||
       !text(o,"role",t.role,sizeof(t.role),true)||strncmp(t.plant_id,"nong.",5))return false;
    if(!crop_plant_exists(t.plant_id,nong_cache))return false;
    for(int i=0;i<c->nc;i++)if(!strcmp(c->crops[i].id,t.id))return false;
    if(!integer(o,"annual_food",0,0,100000,&t.annual_food)||!integer(o,"annual_wood",0,0,100000,&t.annual_wood)||
       !integer(o,"annual_fiber",0,0,100000,&t.annual_fiber)||!integer(o,"maturity_days",30,1,3650,&t.maturity_days)||
       !integer(o,"continuous_days",90,1,3650,&t.continuous_days)||!integer(o,"priority",0,-9999,9999,&t.priority)||
       !range(o,"mean_temp",temp_range,&t.mean_temp)||!range(o,"amplitude",amp_range,&t.amplitude)||
       !range(o,"temperature",temp_range,&t.temperature)||!range(o,"moisture",wet_range,&t.moisture))return false;
    const JsVal *sel=qlcg_js_get(o,"selectable");if(sel&&sel->type!=JS_BOOL)return false;
    if(sel)t.selectable=sel->bval!=0;
    int mask;if(!integer(o,"base_zone_mask",0,0,0xfffff,&mask))return false;t.base_zone_mask=(uint32_t)mask;
    const JsVal *ids=qlcg_js_get(o,"climate_ids");
    if(ids){if(ids->type!=JS_ARR||ids->count>QLCG_CROP_CLIMATES)return false;
        for(int i=0;i<ids->count;i++){const char *id=qlcg_js_str(ids->items[i],NULL);if(!identifier(id))return false;strcpy(t.climate_ids[t.climate_count++],id);}}
    c->crops[c->nc++]=t;return true;
}
static bool climate(CivCatalog *c,const JsVal *o) {
    if(c->nt>=QLCG_CLIMATE_TYPES||o->type!=JS_OBJ)return false;
    QlcgClimateType t={0};
    if(!text(o,"id",t.id,sizeof(t.id),true)||!text(o,"name",t.name,sizeof(t.name),false)||climate_in(c,t.id)>=0||
       !integer(o,"base_zone",-1,0,19,&t.base_zone)||!integer(o,"priority",0,-9999,9999,&t.priority)||
       !rgb(o,"color_rgb",0x808080,&t.color_rgb)||!range(o,"mean_temp",temp_range,&t.mean_temp)||
       !range(o,"amplitude",amp_range,&t.amplitude)||!range(o,"moisture",wet_range,&t.moisture)||
       !range(o,"rainfall",rain_range,&t.rainfall)||!range(o,"monsoon",wet_range,&t.monsoon))return false;
    int mask;if(!integer(o,"match_zone_mask",0,0,0xfffff,&mask))return false;t.match_zone_mask=(uint32_t)mask;
    c->climates[c->nt++]=t;return true;
}
static bool definitions(CivCatalog *c,const JsVal *root,JsVal **nong_cache) {
    int schema;if(!root||root->type!=JS_OBJ||!qlcg_js_unique_keys(root)||!integer(root,"schema",0,1,1,&schema))return false;
    const char *names[]={"farmland_types","climate_types","crop_types"};
    for(int k=0;k<3;k++){
        const JsVal *a=qlcg_js_get(root,names[k]);if(!a)continue;if(a->type!=JS_ARR)return false;
        for(int i=0;i<a->count;i++)if(!(k==0?farmland(c,a->items[i]):k==1?climate(c,a->items[i]):crop(c,a->items[i],nong_cache)))return false;
    }
    for(int i=0;i<c->nc;i++){
        const QlcgCropType *t=c->crops+i;if(!farm_in(c,t->farmland_id))return false;
        for(int j=0;j<t->climate_count;j++)if(climate_in(c,t->climate_ids[j])<0)return false;
    }
    return true;
}
static void default_climates(CivCatalog *c) {
    for(int i=0;i<QLCG_ZONE_COUNT;i++){
        QlcgClimateType t={0};const QlcgClimateZoneInfo *z=qlcg_climate_zone_info(i);
        snprintf(t.id,sizeof(t.id),"%s",z->key);strcpy(t.name,t.id);t.base_zone=i;t.priority=-100000;
        t.color_rgb=((uint32_t)z->rgb[0]<<16)|((uint32_t)z->rgb[1]<<8)|z->rgb[2];t.match_zone_mask=1u<<i;
        t.mean_temp=temp_range;t.amplitude=amp_range;t.moisture=wet_range;t.rainfall=rain_range;t.monsoon=wet_range;c->climates[c->nt++]=t;
    }
}
static bool load_file(CivCatalog *c,const char *path,JsVal **nong_cache) {
    FILE *file=qlcg_platform_fopen(path,"rb");if(!file)return false;
    if(fseek(file,0,SEEK_END)){fclose(file);return false;}long n=ftell(file);rewind(file);
    if(n<=0||n>256*1024){fclose(file);return false;}char *buf=malloc((size_t)n+1);if(!buf){fclose(file);return false;}
    bool read=fread(buf,1,(size_t)n,file)==(size_t)n;fclose(file);buf[n]=0;
    if(memchr(buf,0,(size_t)n)||!qlcg_utf8_valid(buf,(size_t)n))read=false;
    const char *error=NULL;const char *json=buf;
    if(n>=3&&(unsigned char)buf[0]==239&&(unsigned char)buf[1]==187&&(unsigned char)buf[2]==191)json+=3;
    JsVal *root=read?qlcg_js_parse(json,&error):NULL;free(buf);
    CivCatalog *staged=malloc(sizeof(*staged));if(!staged){qlcg_js_free(root);return false;}*staged=*c;
    bool ok=definitions(staged,root,nong_cache);if(ok)*c=*staged;free(staged);qlcg_js_free(root);return ok;
}
static bool directory(CivCatalog *c,const char *path,bool required,char *error,size_t capacity,JsVal **nong_cache) {
    QlDirectory *dir=qlcg_platform_dir_open(path);if(!dir){if(required&&error&&capacity)snprintf(error,capacity,"Cannot open definitions directory: %s",path);return !required;}
    char names[64][256];int count=0;QlDirectoryEntry e;bool ok=true;
    while(qlcg_platform_dir_next(dir,&e)){
        size_t n=strlen(e.name);if(e.directory||n<6||strcmp(e.name+n-5,".json"))continue;
        if(count==64||n>=sizeof(names[0])||e.size>256*1024){if(error&&capacity)snprintf(error,capacity,"Definition directory limit: %s/%s",path,e.name);ok=false;break;}
        strcpy(names[count++],e.name);
    }
    qlcg_platform_dir_close(dir);if(!ok)return false;qsort(names,count,sizeof(names[0]),order);
    for(int i=0;i<count;i++){
        char full[1024];int n=snprintf(full,sizeof(full),"%s/%s",path,names[i]);
        if(n<0||n>=(int)sizeof(full)||!load_file(c,full,nong_cache)){
            if(error&&capacity)snprintf(error,capacity,"Invalid civilization definitions: %s/%s",path,names[i]);
            fprintf(stderr,"[civilization] skipped invalid definitions: %s/%s\n",path,names[i]);if(required)return false;
        }
    }
    if(required&&!count&&error&&capacity)snprintf(error,capacity,"No JSON definitions in %s",path);
    return !required||count>0;
}
bool qlcg_civ_content_load(const char *builtins,const char *mods,char *error,size_t capacity) {
    if(error&&capacity)*error=0;if(catalog)return true;attempted=true;
    CivCatalog *made=calloc(1,sizeof(*made));if(!made){if(error&&capacity)snprintf(error,capacity,"Cannot allocate civilization registry");return false;}default_climates(made);
    if(!builtins&&error&&capacity)snprintf(error,capacity,"Missing builtin definitions path");
    JsVal *nong_cache=NULL;
    bool ok=builtins&&directory(made,builtins,true,error,capacity,&nong_cache);
    if(!ok){
        memset(made,0,sizeof(*made));default_climates(made);
        QlcgFarmlandType f={0};strcpy(f.id,"qlcg.dry_field");strcpy(f.name,"旱田");
        f.width=f.depth=QLCG_FARMLAND_SIDE;f.ridge_period=4;f.ridge_strength=.25f;
        f.soil_rgb=0x705135;f.chunk_type=QLCG_CHUNK_DRY_FIELD;made->farms[made->nf++]=f;
        for(int i=0;i<2;i++){
            QlcgCropType t={0};strcpy(t.id,i?"nong.ma":"nong.su");strcpy(t.farmland_id,f.id);
            strcpy(t.plant_id,t.id);strcpy(t.role,i?"fiber":"food");
            t.annual_fiber=i?120:0;t.maturity_days=30;t.continuous_days=90;
            t.mean_temp=temp_range;t.amplitude=amp_range;
            t.temperature=(QlcgCivRange){8,100};t.moisture=(QlcgCivRange){.12f,1};
            strcpy(t.name,i?"麻":"粟");t.annual_food=i?0:6480;t.selectable=true;made->crops[made->nc++]=t;
        }
        fprintf(stderr,"[civilization] builtin definitions unavailable; safe defaults retained\n");
    } else if(mods&&!directory(made,mods,false,error,capacity,&nong_cache)) {
        fprintf(stderr,"[civilization] mod directory limits exceeded; mods ignored\n");
    }
    qlcg_js_free(nong_cache);
    qsort(made->farms,made->nf,sizeof(made->farms[0]),order);qsort(made->crops,made->nc,sizeof(made->crops[0]),order);
    catalog=made;return ok;
}
static void ensure(void) {
    if(catalog||attempted)return;
    char error[512];if(!qlcg_civ_content_load("content/data/civilization","userdata/mods/civilization",error,sizeof(error))){
        if(!catalog){catalog=calloc(1,sizeof(*catalog));if(catalog){default_climates(catalog);qsort(catalog->crops,catalog->nc,sizeof(catalog->crops[0]),order);}}
        fprintf(stderr,"[civilization] builtin load failed; safe fallback active\n");
    }
}
bool qlcg_civ_content_ready(void){ensure();return catalog!=NULL;}
void qlcg_civ_content_free(void){free(catalog);catalog=NULL;attempted=false;}
int qlcg_farmland_type_count(void){ensure();return catalog?catalog->nf:0;}
int qlcg_crop_type_count(void){ensure();return catalog?catalog->nc:0;}
int qlcg_climate_type_count(void){ensure();return catalog?catalog->nt:0;}
const QlcgFarmlandType *qlcg_farmland_type_at(int i){ensure();return catalog&&i>=0&&i<catalog->nf?catalog->farms+i:NULL;}
const QlcgCropType *qlcg_crop_type_at(int i){ensure();return catalog&&i>=0&&i<catalog->nc?catalog->crops+i:NULL;}
const QlcgClimateType *qlcg_climate_type_at(int i){ensure();return catalog&&i>=0&&i<catalog->nt?catalog->climates+i:NULL;}
const QlcgFarmlandType *qlcg_farmland_type_find(const char *id){ensure();return catalog&&id?bsearch(id,catalog->farms,catalog->nf,sizeof(catalog->farms[0]),order):NULL;}
const QlcgCropType *qlcg_crop_type_find(const char *id){ensure();return catalog&&id?bsearch(id,catalog->crops,catalog->nc,sizeof(catalog->crops[0]),order):NULL;}
const QlcgClimateType *qlcg_climate_type_find(const char *id){ensure();int i=catalog&&id?climate_in(catalog,id):-1;return i>=0?catalog->climates+i:NULL;}
static bool contains(QlcgCivRange r,float n){return isfinite(n)&&n>=r.min&&n<=r.max;}
int qlcg_climate_type_match(float mean,float amp,float wet,float rain,float monsoon,int base){
    ensure();if(!catalog||base<0||base>=QLCG_ZONE_COUNT)return QLCG_ZONE_UNKNOWN;
    int best=base;
    for(int i=QLCG_ZONE_COUNT;i<catalog->nt;i++){
        const QlcgClimateType *t=catalog->climates+i,*b=catalog->climates+best;
        if((t->match_zone_mask&&!(t->match_zone_mask&(1u<<base)))||!contains(t->mean_temp,mean)||!contains(t->amplitude,amp)||
           !contains(t->moisture,wet)||!contains(t->rainfall,rain)||!contains(t->monsoon,monsoon))continue;
        if(t->priority>b->priority||(t->priority==b->priority&&strcmp(t->id,b->id)<0))best=i;
    }
    return best;
}
const QlcgCropType *qlcg_crop_type_select_for(const QlcgClimateType *climate,float mean,float amp,float wet,const char *role){
    ensure();if(!catalog||!climate||!role)return NULL;
    const QlcgCropType *best=NULL;
    for(int i=0;i<catalog->nc;i++){
        const QlcgCropType *t=catalog->crops+i;
        if(!t->selectable||strcmp(t->role,role)||!contains(t->mean_temp,mean)||!contains(t->amplitude,amp)||!contains(t->moisture,wet)||
           (t->base_zone_mask&&!(t->base_zone_mask&(1u<<climate->base_zone))))continue;
        if(t->climate_count){bool found=false;for(int j=0;j<t->climate_count;j++)if(!strcmp(t->climate_ids[j],climate->id))found=true;if(!found)continue;}
        if(!best||t->priority>best->priority||(t->priority==best->priority&&strcmp(t->id,best->id)<0))best=t;
    }
    return best;
}
