#include "editor_buildings.h"
#include "systems/model/buildings/items/roofs/roof_mesh.h"
#include "building_pack.h"
#include "core/mesh_ray.h"
#include "flag_plot.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x,z; int kind,fixed; float scale; int room_level; } ExtraSlot;
typedef struct { int count; ExtraSlot slots[9]; } ExtraTemplate;
typedef struct {
    QlcgBuildingModel model;
    unsigned offset,vertices,indices;
} ExtraModel;
typedef struct {
    const char *id,*name;
    int first,count;
    const ExtraTemplate *templates;
    int template_count;
    float tent_half;
    const signed char *doors;
    bool distinct_yards;
    int manor;
    uint8_t special_unit;
    uint8_t manor_grid;
} ExtraPack;
typedef struct {int mesh,source,slot,parent;float x,y,z,yaw,scale;} ManorPart;
typedef struct {const ManorPart *parts;int count,rooms;} ManorPlan;
typedef struct {const ManorPlan *plans;int count;const char *id;} ManorSet;
typedef struct { float left,back,right,front; } FlagPlotRoom;
typedef struct {
    int level;
    const FlagPlotRoom *rooms;
    int count;
    float cloth_min[3],cloth_max[3];
} FlagPlotInfo;
#include "building_shared_templates.inc"
#include "editor_buildings.inc"
#include "altar_buildings.inc"
#include "systems/model/buildings/extended_buildings.inc"
#include "systems/model/buildings/construction_sites.inc"
#include "flag_plots.inc"
#include "systems/model/buildings/manor_buildings.inc"
#include "waterfront_buildings.inc"
#include "waterfront_sites.inc"
#include "waterfront_manors.inc"
#include "canal_buildings.inc"
#include "canal_sites.inc"
#include "canal_manors.inc"
#include "palace_buildings.inc"
#include "palace_sites.inc"
#include "palace_manors.inc"
#include "kiln_buildings.inc"
#include "kiln_sites.inc"
#include "kiln_manors.inc"
#include "systems/model/buildings/sylvan_buildings.inc"
#include "systems/model/buildings/sylvan_sites.inc"
#include "systems/model/buildings/sylvan_manors.inc"
#include "systems/model/buildings/aether_buildings.inc"
#include "systems/model/buildings/aether_sites.inc"
#include "systems/model/buildings/aether_manors.inc"
#include "systems/model/buildings/exchange_buildings.inc"
#include "systems/model/buildings/exchange_sites.inc"
#include "systems/model/buildings/exchange_manors.inc"
#include "systems/model/buildings/upland_buildings.inc"
#include "systems/model/buildings/upland_sites.inc"
#include "systems/model/buildings/upland_manors.inc"
#include "villa_buildings.inc"
#include "villa_sites.inc"
#include "villa_manors.inc"
#include "systems/model/buildings/fuqin_buildings.inc"
#include "systems/model/buildings/fuqin_sites.inc"
#include "systems/model/buildings/fuqin_manors.inc"
#include "systems/model/buildings/early_manors.inc"

#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
/* 旧合院与商埠编号步长 */
enum {
    MANOR_MAX_PLANS=16, MANOR_PLAN_STRIDE=64,
    MANOR_STYLE_STRIDE=MANOR_MAX_PLANS*MANOR_PLAN_STRIDE, EDITOR_STYLE_STRIDE=100,
    EXCHANGE_2_PLAN_STRIDE=24, EXCHANGE_3_PLAN_STRIDE=48,
    EXCHANGE_3_MANOR_BASE=LOT_EXCHANGE_MANOR_BASE+3*MANOR_MAX_PLANS*EXCHANGE_2_PLAN_STRIDE,
    EXCHANGE_4_MANOR_BASE=EXCHANGE_3_MANOR_BASE+2*MANOR_MAX_PLANS*EXCHANGE_3_PLAN_STRIDE,
    EARLY_NARROW_STYLES=14, EARLY_NARROW_STRIDE=12, EARLY_WIDE_STRIDE=28
};
_Static_assert(LOT_EARLY_MANOR_BASE+EARLY_NARROW_STYLES*MANOR_MAX_PLANS*EARLY_NARROW_STRIDE==LOT_EARLY_MANOR_WIDE &&
    LOT_EARLY_MANOR_WIDE+(COUNT(early_manor_sets)-EARLY_NARROW_STYLES)*MANOR_MAX_PLANS*EARLY_WIDE_STRIDE==LOT_EARLY_MANOR_END &&
    LOT_EARLY_MANOR_END<=(int)QLCG_BUILDING_FITTED_BASE,"early manor IDs");
_Static_assert(LOT_FUQIN_UNIT_BASE+COUNT(fuqin_packs)*LOT_FUQIN_UNIT_STRIDE==LOT_FUQIN_SITE_BASE &&
    LOT_FUQIN_SITE_BASE+COUNT(fuqin_site_models)<=LOT_FUQIN_MANOR_BASE,"fuqin unit IDs");
_Static_assert(LOT_FUQIN_MANOR_BASE+COUNT(fuqin_manor_sets)*MANOR_STYLE_STRIDE==LOT_FUQIN_MANOR_END &&
    LOT_FUQIN_MANOR_END<=(int)QLCG_BUILDING_FITTED_BASE &&
    LOT_FUQIN_MANOR_END-LOT_UPLAND_UNIT_BASE<=UINT16_MAX,"fuqin manor save IDs");
_Static_assert(LOT_VILLA_UNIT_BASE+COUNT(villa_packs)*LOT_VILLA_UNIT_STRIDE==LOT_VILLA_SITE_BASE &&
    LOT_VILLA_SITE_BASE+COUNT(villa_site_models)<=LOT_VILLA_MANOR_BASE,"villa unit IDs");
_Static_assert(LOT_VILLA_MANOR_BASE+COUNT(villa_manor_sets)*MANOR_STYLE_STRIDE==LOT_VILLA_MANOR_END &&
    LOT_VILLA_MANOR_END<=(int)QLCG_BUILDING_FITTED_BASE,"villa manor IDs");
_Static_assert(LOT_UPLAND_UNIT_BASE+COUNT(upland_packs)*LOT_UPLAND_UNIT_STRIDE==LOT_UPLAND_SITE_BASE &&
    LOT_UPLAND_SITE_BASE+COUNT(upland_site_models)<=LOT_UPLAND_MANOR_BASE,"upland unit IDs");
_Static_assert(LOT_UPLAND_MANOR_BASE+COUNT(upland_manor_sets)*MANOR_STYLE_STRIDE==LOT_UPLAND_MANOR_END &&
    LOT_UPLAND_MANOR_END<=(int)QLCG_BUILDING_FITTED_BASE,"upland manor IDs");
_Static_assert(LOT_MANOR_BASE+COUNT(manor_sets)*MANOR_STYLE_STRIDE<=LOT_CANAL_MANOR_HIGH,"manor IDs overlap canal manors");
_Static_assert(LOT_WATERFRONT_MANOR_BASE+COUNT(waterfront_manor_sets)*MANOR_STYLE_STRIDE<=LOT_MANOR_BASE,
    "waterfront manor IDs overlap existing manors");
_Static_assert(QLCG_FLAG_PLOT_BASE+COUNT(flag_plot_models)<=LOT_WATERFRONT_MANOR_BASE,"flag IDs overlap manors");
_Static_assert(LOT_SITE_BASE+COUNT(site_models)+COUNT(waterfront_site_models)+
    COUNT(canal_site_models)+COUNT(palace_site_models)+COUNT(kiln_site_models)+
    COUNT(sylvan_site_models)+COUNT(aether_site_models)+COUNT(exchange_site_models)<=LOT_SYLVAN_UNIT_BASE,
    "construction IDs overlap sylvan units");
_Static_assert(LOT_EXT_BASE+EDITOR_STYLE_STRIDE*(COUNT(packs)+COUNT(altar_packs)+COUNT(extended_packs)+
    COUNT(waterfront_packs)+COUNT(canal_packs))<=LOT_CANAL_MANOR_LOW,"editor IDs overlap canal manors");
_Static_assert(LOT_PALACE_UNIT_BASE>=LOT_CANAL_MANOR_LOW_END &&
    LOT_PALACE_UNIT_BASE+EDITOR_STYLE_STRIDE*COUNT(palace_packs)<=LOT_KILN_UNIT_BASE,"palace editor ID range");
_Static_assert(LOT_KILN_UNIT_BASE+LOT_KILN_UNIT_STRIDE*COUNT(kiln_packs)<=LOT_SITE_BASE,"kiln editor ID range");
_Static_assert(LOT_SYLVAN_UNIT_BASE+LOT_SYLVAN_UNIT_STRIDE*COUNT(sylvan_packs)==LOT_SYLVAN_UNIT_END &&
    LOT_SYLVAN_UNIT_END<=LOT_AETHER_UNIT_BASE,"sylvan editor ID range");
_Static_assert(LOT_AETHER_UNIT_BASE+LOT_AETHER_UNIT_STRIDE*COUNT(aether_packs)==LOT_AETHER_UNIT_END &&
    LOT_AETHER_UNIT_END<=(int)QLCG_FLAG_PLOT_BASE,"aether editor ID range");
_Static_assert(LOT_EXCHANGE_UNIT_BASE+LOT_EXCHANGE_UNIT_STRIDE*COUNT(exchange_packs)==LOT_EXCHANGE_UNIT_END &&
    LOT_EXCHANGE_UNIT_END<=LOT_EXT_BASE,"exchange editor ID range");
_Static_assert(LOT_PALACE_MANOR_BASE+COUNT(palace_manor_sets)*MANOR_STYLE_STRIDE==LOT_PALACE_MANOR_END &&
    LOT_PALACE_MANOR_BASE>=0xa000 && LOT_PALACE_MANOR_END<=0xe000,"palace manor save IDs");
_Static_assert(LOT_KILN_MANOR_BASE+COUNT(kiln_manor_sets)*MANOR_STYLE_STRIDE==LOT_KILN_MANOR_END &&
    LOT_KILN_MANOR_END<=0xe000,"kiln manor save IDs");
_Static_assert(LOT_SYLVAN_MANOR_BASE+COUNT(sylvan_manor_sets)*MANOR_STYLE_STRIDE==LOT_SYLVAN_MANOR_END &&
    LOT_SYLVAN_MANOR_END<=0xe000,"sylvan manor save IDs");
_Static_assert(LOT_AETHER_MANOR_BASE+COUNT(aether_manor_sets)*MANOR_STYLE_STRIDE==LOT_AETHER_MANOR_END &&
    LOT_AETHER_MANOR_END<=0xe000,"aether manor save IDs");
_Static_assert(EXCHANGE_4_MANOR_BASE+(COUNT(exchange_manor_sets)-5)*MANOR_STYLE_STRIDE==LOT_EXCHANGE_MANOR_END &&
    LOT_EXCHANGE_MANOR_END<=UINT16_MAX,"exchange manor save IDs");
_Static_assert(LOT_CANAL_MANOR_LOW+2*MANOR_STYLE_STRIDE==LOT_CANAL_MANOR_LOW_END &&
    LOT_CANAL_MANOR_HIGH+2*MANOR_STYLE_STRIDE==QLCG_BUILDING_ITEM_BASE &&
    COUNT(canal_manor_sets)==4,"canal manor ID ranges");

typedef struct {
    int first,count,plan_stride;
    const ManorSet *sets;
    const ExtraModel *models;
} ManorRange;
static const ManorRange manor_ranges[]={
    {LOT_MANOR_BASE,COUNT(manor_sets),MANOR_PLAN_STRIDE,manor_sets,manor_models},
    {LOT_WATERFRONT_MANOR_BASE,COUNT(waterfront_manor_sets),MANOR_PLAN_STRIDE,waterfront_manor_sets,waterfront_manor_models},
    {LOT_CANAL_MANOR_LOW,2,MANOR_PLAN_STRIDE,canal_manor_sets,canal_manor_models},
    {LOT_CANAL_MANOR_HIGH,2,MANOR_PLAN_STRIDE,canal_manor_sets+2,canal_manor_models},
    {LOT_PALACE_MANOR_BASE,COUNT(palace_manor_sets),MANOR_PLAN_STRIDE,palace_manor_sets,palace_manor_models},
    {LOT_KILN_MANOR_BASE,COUNT(kiln_manor_sets),MANOR_PLAN_STRIDE,kiln_manor_sets,kiln_manor_models},
    {LOT_SYLVAN_MANOR_BASE,COUNT(sylvan_manor_sets),MANOR_PLAN_STRIDE,sylvan_manor_sets,sylvan_manor_models},
    {LOT_AETHER_MANOR_BASE,COUNT(aether_manor_sets),MANOR_PLAN_STRIDE,aether_manor_sets,aether_manor_models},
    {LOT_EXCHANGE_MANOR_BASE,3,EXCHANGE_2_PLAN_STRIDE,exchange_manor_sets,exchange_manor_models},
    {EXCHANGE_3_MANOR_BASE,2,EXCHANGE_3_PLAN_STRIDE,exchange_manor_sets+3,exchange_manor_models},
    {EXCHANGE_4_MANOR_BASE,5,MANOR_PLAN_STRIDE,exchange_manor_sets+5,exchange_manor_models},
    {LOT_UPLAND_MANOR_BASE,COUNT(upland_manor_sets),MANOR_PLAN_STRIDE,upland_manor_sets,upland_manor_models},
    {LOT_VILLA_MANOR_BASE,COUNT(villa_manor_sets),MANOR_PLAN_STRIDE,villa_manor_sets,villa_manor_models},
    {LOT_FUQIN_MANOR_BASE,COUNT(fuqin_manor_sets),MANOR_PLAN_STRIDE,fuqin_manor_sets,fuqin_manor_models},
    {LOT_EARLY_MANOR_BASE,EARLY_NARROW_STYLES,EARLY_NARROW_STRIDE,early_manor_sets,early_manor_models},
    {LOT_EARLY_MANOR_WIDE,COUNT(early_manor_sets)-EARLY_NARROW_STYLES,EARLY_WIDE_STRIDE,
        early_manor_sets+EARLY_NARROW_STYLES,early_manor_models}
};
typedef struct {
    int first,count,stride;
    const ExtraPack *packs;
    const ExtraModel *models;
    const char *file;
} EditorRange;
enum {
    ALTAR_UNIT_BASE=LOT_EXT_BASE+COUNT(packs)*EDITOR_STYLE_STRIDE,
    EXTENDED_UNIT_BASE=ALTAR_UNIT_BASE+COUNT(altar_packs)*EDITOR_STYLE_STRIDE,
    WATERFRONT_UNIT_BASE=EXTENDED_UNIT_BASE+COUNT(extended_packs)*EDITOR_STYLE_STRIDE,
    CANAL_UNIT_BASE=WATERFRONT_UNIT_BASE+COUNT(waterfront_packs)*EDITOR_STYLE_STRIDE
};
static const EditorRange editor_ranges[]={
    {LOT_EXT_BASE,COUNT(packs),EDITOR_STYLE_STRIDE,packs,models,"content/data/world/editor_buildings.blm"},
    {ALTAR_UNIT_BASE,COUNT(altar_packs),EDITOR_STYLE_STRIDE,altar_packs,altar_models,"content/data/world/altar_buildings.blm"},
    {EXTENDED_UNIT_BASE,COUNT(extended_packs),EDITOR_STYLE_STRIDE,extended_packs,extended_models,"content/data/world/extended_buildings.blm"},
    {WATERFRONT_UNIT_BASE,COUNT(waterfront_packs),EDITOR_STYLE_STRIDE,waterfront_packs,waterfront_models,"content/data/world/waterfront_buildings.blm"},
    {CANAL_UNIT_BASE,COUNT(canal_packs),EDITOR_STYLE_STRIDE,canal_packs,canal_models,"content/data/world/canal_buildings.blm"},
    {LOT_PALACE_UNIT_BASE,COUNT(palace_packs),EDITOR_STYLE_STRIDE,palace_packs,palace_models,"content/data/world/palace_buildings.blm"},
    {LOT_KILN_UNIT_BASE,COUNT(kiln_packs),LOT_KILN_UNIT_STRIDE,kiln_packs,kiln_models,"content/data/world/kiln_buildings.blm"},
    {LOT_SYLVAN_UNIT_BASE,COUNT(sylvan_packs),LOT_SYLVAN_UNIT_STRIDE,sylvan_packs,sylvan_models,"content/data/world/sylvan_buildings.blm"},
    {LOT_AETHER_UNIT_BASE,COUNT(aether_packs),LOT_AETHER_UNIT_STRIDE,aether_packs,aether_models,"content/data/world/aether_buildings.blm"},
    {LOT_EXCHANGE_UNIT_BASE,COUNT(exchange_packs),LOT_EXCHANGE_UNIT_STRIDE,exchange_packs,exchange_models,"content/data/world/exchange_buildings.blm"},
    {LOT_UPLAND_UNIT_BASE,COUNT(upland_packs),LOT_UPLAND_UNIT_STRIDE,upland_packs,upland_models,"content/data/world/upland_buildings.blm"},
    {LOT_VILLA_UNIT_BASE,COUNT(villa_packs),LOT_VILLA_UNIT_STRIDE,villa_packs,villa_models,"content/data/world/villa_buildings.blm"},
    {LOT_FUQIN_UNIT_BASE,COUNT(fuqin_packs),LOT_FUQIN_UNIT_STRIDE,fuqin_packs,fuqin_models,"content/data/world/fuqin_buildings.blm"}
};
typedef struct {
    int count;
    const ExtraModel *models;
    const char *file;
} SiteRange;
static uint16_t *construction_cache;
static const SiteRange fuqin_sites={COUNT(fuqin_site_models),fuqin_site_models,"content/data/world/fuqin_sites.blm"};
static const SiteRange villa_sites={COUNT(villa_site_models),villa_site_models,"content/data/world/villa_sites.blm"};
static const SiteRange upland_sites={COUNT(upland_site_models),upland_site_models,"content/data/world/upland_sites.blm"};
static const SiteRange site_ranges[]={
    {COUNT(site_models),site_models,"content/data/world/construction_sites.blm"},
    {COUNT(waterfront_site_models),waterfront_site_models,"content/data/world/waterfront_sites.blm"},
    {COUNT(canal_site_models),canal_site_models,"content/data/world/canal_sites.blm"},
    {COUNT(palace_site_models),palace_site_models,"content/data/world/palace_sites.blm"},
    {COUNT(kiln_site_models),kiln_site_models,"content/data/world/kiln_sites.blm"},
    {COUNT(sylvan_site_models),sylvan_site_models,"content/data/world/sylvan_sites.blm"},
    {COUNT(aether_site_models),aether_site_models,"content/data/world/aether_sites.blm"},
    {COUNT(exchange_site_models),exchange_site_models,"content/data/world/exchange_sites.blm"}
};

static const EditorRange *editor_range_for_model(int model) {
    if(model<LOT_EXCHANGE_UNIT_BASE || (model>=LOT_AETHER_UNIT_END &&
        (model<LOT_UPLAND_UNIT_BASE || model>=LOT_UPLAND_SITE_BASE) &&
        (model<LOT_VILLA_UNIT_BASE || model>=LOT_VILLA_SITE_BASE) &&
        (model<LOT_FUQIN_UNIT_BASE || model>=LOT_FUQIN_SITE_BASE))) return NULL;
    for(int i=0;i<COUNT(editor_ranges);i++) {
        const EditorRange *range=editor_ranges+i;
        if((unsigned)(model-range->first)<(unsigned)(range->count*range->stride)) {
            int index=(model-range->first)/range->stride;
            return range->packs[index].id?range:NULL;
        }
    }
    return NULL;
}
static const SiteRange *site_range_for_model(int model,int *index) {
    if(model>=LOT_FUQIN_SITE_BASE){
        *index=model-LOT_FUQIN_SITE_BASE;return *index<fuqin_sites.count?&fuqin_sites:NULL;
    }
    if(model>=LOT_VILLA_SITE_BASE){
        *index=model-LOT_VILLA_SITE_BASE;return *index<villa_sites.count?&villa_sites:NULL;
    }
    if(model>=LOT_UPLAND_SITE_BASE){
        *index=model-LOT_UPLAND_SITE_BASE;return *index<upland_sites.count?&upland_sites:NULL;
    }
    *index=model-LOT_SITE_BASE;
    if(*index<0) return NULL;
    for(int i=0;i<COUNT(site_ranges);i++) {
        const SiteRange *range=site_ranges+i;
        if(*index<range->count) return range;
        *index-=range->count;
    }
    return NULL;
}

static const ManorRange *manor_range(int model) {
    if(!qlcg_lot_manor_id(model)) return NULL;
    for(int i=0;i<COUNT(manor_ranges);i++) {
        const ManorRange *range=manor_ranges+i;
        if((unsigned)(model-range->first)<(unsigned)(range->count*MANOR_MAX_PLANS*range->plan_stride)) return range;
    }
    return NULL;
}
static const ManorPart *manor_part(const ManorRange *range,int model,const ManorSet **source) {
    if(!range) return NULL;
    int offset=model-range->first,stride=MANOR_MAX_PLANS*range->plan_stride,key=offset%stride;
    const ManorSet *set=range->sets+offset/stride;
    int plan=key/range->plan_stride,part=key%range->plan_stride;
    if(plan>=set->count || !set->id) return NULL;
    if(source) *source=set;
    const ManorPlan *layout=set->plans+plan;
    return part<layout->count?layout->parts+part:NULL;
}
int qlcg_manor_source_model(int model) {
    const ManorSet *set;
    const ManorPart *part=manor_part(manor_range(model),model,&set);
    if(!part) return -1;
    return qlcg_lot_style_unit(qlcg_lot_style_find(set->id),part->source);
}
bool qlcg_compound_manor_offset(const QlcgSettlementPart *part,float *x,float *z) {
    if(part->flags || part->parent>=0 || !qlcg_compound_manor_id(part->model)) return false;
    const ManorPart *slot=manor_part(manor_range(part->model),part->model,NULL);
    if(!slot || slot->parent>=0) return false;
    float yaw=part->yaw-slot->yaw,c=cosf(yaw),s=sinf(yaw);
    *x=(c*slot->x-s*slot->z)*part->scale;
    *z=(s*slot->x+c*slot->z)*part->scale;
    return true;
}
static int flag_plot_index(int id) {
    return id>=QLCG_FLAG_PLOT_BASE && id-QLCG_FLAG_PLOT_BASE<COUNT(flag_plot_models)
        ? id-QLCG_FLAG_PLOT_BASE : -1;
}
int qlcg_flag_plot_level(int model) {
    int index=flag_plot_index(model);
    return index>=0 ? flag_plot_info[index].level : -1;
}
bool qlcg_flag_plot_part(int level,uint32_t seed,bool construction,int turn,QlcgSettlementPart *out) {
    if(!out || (unsigned)level>=COUNT(flag_plot_level_offsets)) return false;
    int first=flag_plot_level_offsets[level][construction];
    if(first<0) return false;
    seed^=seed>>16;
    seed*=0x7feb352du;
    seed^=seed>>15;
    seed*=0x846ca68bu;
    seed^=seed>>16;
    *out=(QlcgSettlementPart){.model=QLCG_FLAG_PLOT_BASE+first+(int)(seed%FLAG_PLOT_VARIANTS),
        .parent=-1,.yaw=(turn%4)*1.57079632679f,.scale=1,.flags=QLCG_PART_FLAT};
    return true;
}
bool qlcg_flag_plot_room_hit(const QlcgSettlementPart *part,float x,float z) {
    int index=part?flag_plot_index(part->model):-1;
    if(index<0 || !(part->scale>0)) return false;
    float c=cosf(part->yaw),s=sinf(part->yaw);
    float dx=(x-part->x)/part->scale,dz=(z-part->z)/part->scale;
    float rx=c*dx+s*dz,rz=c*dz-s*dx;
    const FlagPlotInfo *info=flag_plot_info+index;
    for(int i=0;i<info->count;i++) {
        const FlagPlotRoom *room=info->rooms+i;
        if(rx>=room->left && rx<=room->right && rz>=room->back && rz<=room->front) return true;
    }
    return false;
}
float qlcg_flag_plot_cloth_distance(int model,const float origin[3],const float ray[3]) {
    int index=flag_plot_index(model);
    if(index<0) return INFINITY;
    const FlagPlotInfo *info=flag_plot_info+index;
    return qlcg_ray_box_distance(origin,ray,info->cloth_min,info->cloth_max);
}
static const EditorRange *editor_range_for_style(int style,int *index) {
    int pi=style-qlcg_camp_pack_count();
    if(pi<0) return NULL;
    for(int i=0;i<COUNT(editor_ranges);i++) {
        const EditorRange *range=editor_ranges+i;
        if(pi<range->count) { *index=pi;return range->packs[pi].id?range:NULL; }
        pi-=range->count;
    }
    return NULL;
}
static const ExtraPack *extra_pack(int style) {
    int index;
    const EditorRange *range=editor_range_for_style(style,&index);
    return range?range->packs+index:NULL;
}
static int early_manor_index(const ExtraPack *pack) {
    if(!pack || strncmp(pack->id,"house_",6) || strlen(pack->id)!=10) return -1;
    int tier=pack->id[6]-'1',family=pack->id[9]-'1';
    if((unsigned)tier>=3 || (unsigned)family>=7) return -1;
    int index=tier*7+family;
    return !strcmp(early_manor_sets[index].id,pack->id)?index:-1;
}
int qlcg_lot_style_count(void) {
    int count=qlcg_camp_pack_count();
    for(int i=0;i<COUNT(editor_ranges);i++) count+=editor_ranges[i].count;
    return count;
}
bool qlcg_lot_style_available(int style,int territory_level) {
    const ExtraPack *pack=extra_pack(style);
    return pack ? !pack->manor || territory_level>=qlcg_lot_style_level(style) : qlcg_camp_pack_id(style)!=NULL;
}
int qlcg_lot_manor_grid(int style) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack) return 0;
    if(!pack->manor) {
        int index=early_manor_index(pack);
        if(index<0) return 0;
        return index<EARLY_NARROW_STYLES?2:3;
    }
    if(pack->manor_grid) return pack->manor_grid;
    return qlcg_lot_style_level(style)==4?3:4;
}
bool qlcg_lot_tent_for(int style,bool military) {
    if (qlcg_lot_tent_half(style)<=0) return false;
    const char *id=qlcg_lot_style_id(style);
    bool army=!strcmp(id,"tent_1001") || !strcmp(id,"tent_1002") || !strcmp(id,"tent_1003") ||
        !strcmp(id,"tent_1004") || !strcmp(id,"tent_1005");
    return army==military;
}

float qlcg_lot_tent_half(int style) {
    const ExtraPack *p=extra_pack(style);
    return p?p->tent_half:0;
}
bool qlcg_lot_style_is_altar(int style) {
    const ExtraPack *p=extra_pack(style);
    return p && !strncmp(p->id,"temple_",7);
}
int qlcg_lot_style_find(const char *id) {
    for(int i=0,count=qlcg_lot_style_count();id && i<count;i++) {
        const char *candidate=qlcg_lot_style_id(i);
        if(candidate && !strcmp(candidate,id)) return i;
    }
    return -1;
}
int qlcg_lot_tent_upgrade(int style) {
    static const char *const upgrades[][2]={
        {"tent_0003","tent_1003"},
        {"tent_0005","tent_1005"},{"tent_1005","tent_2005"},
        {"tent_0006","tent_1006"},{"tent_1006","tent_2006"},
        {"tent_0007","tent_1007"},{"tent_1007","tent_2007"}
    };
    const char *id=qlcg_lot_style_id(style);
    for(int i=0;id && i<COUNT(upgrades);i++)
        if(!strcmp(id,upgrades[i][0])) return qlcg_lot_style_find(upgrades[i][1]);
    return -1;
}
const char *qlcg_lot_style_id(int style) {
    const ExtraPack *p=extra_pack(style);
    return p?p->id:qlcg_camp_pack_id(style);
}
const char *qlcg_lot_style_name(int style) {
    static const char *names[]={"原始营地","蛮族营地","耕作者营地","渔人营地"};
    const ExtraPack *p=extra_pack(style);
    return p?p->name:style>=0 && style<COUNT(names)?names[style]:"";
}
int qlcg_lot_style_unit(int style,int ordinal) {
    if(ordinal<0) return -1;
    int index;
    const EditorRange *range=editor_range_for_style(style,&index);
    if(range) return ordinal<range->packs[index].count?range->first+index*range->stride+ordinal:-1;
    const char *pack=qlcg_camp_pack_id(style);
    if(pack) for(int i=0;i<qlcg_building_model_count();i++) {
        if(!strcmp(qlcg_building_model_info(i)->pack,pack) && ordinal--==0) return i;
    }
    return -1;
}
int qlcg_lot_default_door(int room) {
    if(qlcg_lot_manor_id(room)) room=qlcg_manor_source_model(room);
    const EditorRange *range=editor_range_for_model(room);
    if(!range) return -1;
    int pack=(room-range->first)/range->stride,slot=(room-range->first)%range->stride;
    const ExtraPack *p=range->packs+pack;
    if(!p->doors || slot>=p->count || p->doors[slot]<0 || p->doors[slot]>=p->count) return -1;
    return range->first+pack*range->stride+p->doors[slot];
}
static const ExtraModel *entry(int id) {
    if(qlcg_lot_manor_id(id)) {
        const ManorRange *range=manor_range(id);
        const ManorPart *part=manor_part(range,id,NULL);
        return part?range->models+part->mesh:NULL;
    }
    if(id>=QLCG_FLAG_PLOT_BASE && id<LOT_WATERFRONT_MANOR_BASE) {
        int index=flag_plot_index(id);
        return index>=0 ? flag_plot_models+index : NULL;
    }
    if(qlcg_lot_reserved_editor_id(id)) {
        int index;
        const SiteRange *range=site_range_for_model(id,&index);
        return range && range->models[index].model.pack?range->models+index:NULL;
    }
    const EditorRange *range=editor_range_for_model(id);
    if(!range) return NULL;
    int pack=(id-range->first)/range->stride,index=(id-range->first)%range->stride;
    const ExtraPack *p=range->packs+pack;
    return index<p->count?range->models+p->first+index:NULL;
}
const QlcgBuildingModel *qlcg_extra_model(int id) {
    const ExtraModel *e=entry(id);return e?&e->model:NULL;
}
static const ExtraModel *find_site(const SiteRange *range,const char *id) {
    for(int i=0;i<range->count;i++) {
        const ExtraModel *site=range->models+i;
        if(site->model.id && !strcmp(site->model.id,id)) return site;
    }
    return NULL;
}
int qlcg_construction_model(int finished) {
    if(qlcg_lot_manor_id(finished)) finished=qlcg_manor_source_model(finished);
    static int regional_cache[LOT_FUQIN_SITE_BASE-LOT_UPLAND_UNIT_BASE];
    int site_base=0;
    if(finished>=LOT_UPLAND_UNIT_BASE && finished<LOT_UPLAND_SITE_BASE) site_base=LOT_UPLAND_SITE_BASE;
    if(finished>=LOT_VILLA_UNIT_BASE && finished<LOT_VILLA_SITE_BASE) site_base=LOT_VILLA_SITE_BASE;
    if(finished>=LOT_FUQIN_UNIT_BASE && finished<LOT_FUQIN_SITE_BASE) site_base=LOT_FUQIN_SITE_BASE;
    if(site_base) {
        const SiteRange *range=site_base==LOT_FUQIN_SITE_BASE?&fuqin_sites:site_base==LOT_VILLA_SITE_BASE?&villa_sites:&upland_sites;
        int *result=regional_cache+(finished-LOT_UPLAND_UNIT_BASE);
        if(*result) return *result;
        const QlcgBuildingModel *model=qlcg_extra_model(finished);
        if(!model) return -1;
        const char *last=model->id;
        for(int i=0;i<4;i++) {
            last=strchr(i?last+1:last,'_');
            if(!last) return -1;
        }
        char key[96];
        snprintf(key,sizeof(key),"%.*s_const",(int)(last-model->id),model->id);
        const ExtraModel *site=find_site(range,key);
        *result=site?site_base+(int)(site-range->models):LOT_SITE_BASE+1;
        return *result;
    }
    if(finished>=QLCG_BUILDING_ITEM_BASE)
        return qlcg_building_item_from_handle(finished)?LOT_SITE_BASE+1:-1;
    int flag_index=flag_plot_index(finished);
    if(flag_index>=0) {
        int level=flag_plot_info[flag_index].level;
        int start=flag_plot_level_offsets[level][0],site=flag_plot_level_offsets[level][1];
        if(site<0) return -1;
        return flag_index>=site?finished:QLCG_FLAG_PLOT_BASE+site+flag_index-start;
    }
    if ((unsigned)finished>=LOT_AETHER_UNIT_END || qlcg_lot_reserved_editor_id(finished)) return -1;
    if (construction_cache && construction_cache[finished]) return construction_cache[finished];
    const QlcgBuildingModel *m=qlcg_lot_model(finished);
    if (!m) return -1;
    if (!construction_cache) construction_cache=calloc(LOT_AETHER_UNIT_END,sizeof(*construction_cache));
    char key[96];
    const char *suffix=m->id;
    for (int i=0;suffix && i<4;i++) {
        suffix=strchr(suffix,'_');
        if (suffix) suffix++;
    }
    if (suffix && suffix-m->id<(int)sizeof(key)-6) {
        snprintf(key,sizeof(key),"%.*sconst",(int)(suffix-m->id),m->id);
        int first=LOT_SITE_BASE;
        for(int i=0;i<COUNT(site_ranges);i++) {
            const SiteRange *range=site_ranges+i;
            const ExtraModel *site=find_site(range,key);
            if(site) {
                uint16_t found=(uint16_t)(first+(site-range->models));
                if(construction_cache) construction_cache[finished]=found;
                return found;
            }
            first+=range->count;
        }
    }
    uint16_t fallback=(uint16_t)(LOT_SITE_BASE+(m->kind==QLCG_BUILDING_ROOM?0:1));
    if(construction_cache) construction_cache[finished]=fallback;
    return fallback;
}
static uint16_t u16(const unsigned char *bytes) {return (uint16_t)(bytes[0]|((uint16_t)bytes[1]<<8));}
static uint32_t u32(const unsigned char *bytes) {return u16(bytes)|((uint32_t)u16(bytes+2)<<16);}
static bool load_geometry(const char *file_name,LpGeometry *g,const QlcgBuildingModel *model,
                          unsigned offset,unsigned vertices,unsigned indices,bool wide) {
    if(!g) return false;
    if(g->index_count) return true;
    unsigned width=wide?4:2;
    unsigned char *data=qlcg_building_pack_read(file_name,offset,vertices,indices,wide);
    if(!data) return false;
    LpGeometry out={0};
    out.vertex_count=(int)vertices;out.triangle_count=(int)indices/3;out.index_count=(int)indices;
    size_t attributes=3u*(size_t)vertices;
    out.positions=malloc(attributes*sizeof(float));out.normals=malloc(attributes*sizeof(float));
    out.colors=malloc(attributes);out.indices=malloc(indices*sizeof(*out.indices));
    bool ok=out.positions && out.normals && out.colors && out.indices;
    for(unsigned i=0;ok && i<vertices;i++) {
        const unsigned char *v=data+12u*(size_t)i;
        for(unsigned a=0;a<3;a++) {
            out.positions[3*i+a]=(int16_t)u16(v+2*a)*.001f;
            out.normals[3*i+a]=(int8_t)v[6+a]/127.f;out.colors[3*i+a]=v[9+a];
        }
    }
    for(unsigned i=0;ok && i<indices;i++) {
        const unsigned char *position=data+12u*(size_t)vertices+width*(size_t)i;
        unsigned v=wide?u32(position):u16(position);
        if(v>=vertices) ok=false;else out.indices[i]=v;
    }
    free(data);
    if(!ok || !qlcg_building_pack_face_normals(&out)) {qlcg_lp_geometry_free(&out);return false;}
    out.min_y=model->bounds_min[1];out.height=model->bounds_max[1]-out.min_y;
    qlcg_roof_prefab_geometry(file_name,offset,&out);
    *g=out;return true;
}
bool qlcg_building_item_variant_load(const QlcgBuildingItem *item) {
    return load_geometry("content/data/world/building_item_variants.blm",(LpGeometry *)item->model.geometry,
        &item->model,item->offset,item->vertices,item->indices,false);
}

bool qlcg_extra_load(int id) {
    if(id<LOT_EXCHANGE_UNIT_BASE) {
        const QlcgBuildingModel *model=qlcg_building_model_at(id);
        return model && model->geometry->index_count>0;
    }
    if (id>=QLCG_BUILDING_ITEM_BASE && !qlcg_high_manor_id(id) && !qlcg_extended_model_id(id)) {
        if(qlcg_building_item_fit_info(id,NULL,NULL,NULL,NULL)) return qlcg_building_item_load_fitted(id);
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
        if(qlcg_building_item_handmade(item)) {
            qlcg_building_items_init();
            return item->model.geometry && item->model.geometry->index_count>0;
        }
        const char *file=qlcg_building_item_in_ornament_pack(id)?
            "content/data/world/roof_ornaments.blm":"content/data/world/building_items.blm";
        return item && load_geometry(file,(LpGeometry *)item->model.geometry,
            &item->model,item->offset,item->vertices,item->indices,false);
    }
    const ExtraModel *e=entry(id);
    if(!e) return false;
    const char *file_name;
    char manor_file[80];
    bool wide=flag_plot_index(id)>=0;
    if (qlcg_lot_manor_id(id)) {
        snprintf(manor_file,sizeof(manor_file),"content/data/world/manors/%s.blm",e->model.pack);
        file_name=manor_file;
    }
    else if (wide) file_name="content/data/world/flag_plots.blm";
    else if (qlcg_lot_reserved_editor_id(id)) {
        int index;
        file_name=site_range_for_model(id,&index)->file;
    }
    else file_name=editor_range_for_model(id)->file;
    return load_geometry(file_name,(LpGeometry *)e->model.geometry,&e->model,
        e->offset,e->vertices,e->indices,wide);
}
void qlcg_extra_free(void) {
    free(construction_cache);
    construction_cache=NULL;
    qlcg_building_camps_free();
    for(int i=0;i<COUNT(early_manor_meshes);i++) qlcg_lp_geometry_free(early_manor_meshes+i);
    for(int i=0;i<COUNT(fuqin_meshes);i++) qlcg_lp_geometry_free(fuqin_meshes+i);
    for(int i=0;i<COUNT(fuqin_site_meshes);i++) qlcg_lp_geometry_free(fuqin_site_meshes+i);
    for(int i=0;i<COUNT(fuqin_manor_meshes);i++) qlcg_lp_geometry_free(fuqin_manor_meshes+i);
    for(int i=0;i<COUNT(villa_meshes);i++) qlcg_lp_geometry_free(villa_meshes+i);
    for(int i=0;i<COUNT(villa_site_meshes);i++) qlcg_lp_geometry_free(villa_site_meshes+i);
    for(int i=0;i<COUNT(villa_manor_meshes);i++) qlcg_lp_geometry_free(villa_manor_meshes+i);
    for(int i=0;i<COUNT(upland_meshes);i++) qlcg_lp_geometry_free(upland_meshes+i);
    for(int i=0;i<COUNT(upland_site_meshes);i++) qlcg_lp_geometry_free(upland_site_meshes+i);
    for(int i=0;i<COUNT(upland_manor_meshes);i++) qlcg_lp_geometry_free(upland_manor_meshes+i);
    for(int i=0;i<COUNT(manor_meshes);i++) qlcg_lp_geometry_free(manor_meshes+i);
    for(int i=0;i<COUNT(waterfront_manor_meshes);i++) qlcg_lp_geometry_free(waterfront_manor_meshes+i);
    for(int i=0;i<COUNT(canal_manor_meshes);i++) qlcg_lp_geometry_free(canal_manor_meshes+i);
    for(int i=0;i<COUNT(palace_manor_meshes);i++) qlcg_lp_geometry_free(palace_manor_meshes+i);
    for(int i=0;i<COUNT(kiln_manor_meshes);i++) qlcg_lp_geometry_free(kiln_manor_meshes+i);
    for(int i=0;i<COUNT(sylvan_manor_meshes);i++) qlcg_lp_geometry_free(sylvan_manor_meshes+i);
    for(int i=0;i<COUNT(aether_manor_meshes);i++) qlcg_lp_geometry_free(aether_manor_meshes+i);
    for(int i=0;i<COUNT(exchange_manor_meshes);i++) qlcg_lp_geometry_free(exchange_manor_meshes+i);
    for(int i=0;i<COUNT(flag_plot_meshes);i++) qlcg_lp_geometry_free(flag_plot_meshes+i);
    for(int i=0;i<COUNT(meshes);i++) qlcg_lp_geometry_free(meshes+i);
    for(int i=0;i<COUNT(site_meshes);i++) qlcg_lp_geometry_free(site_meshes+i);
    for(int i=0;i<COUNT(waterfront_site_meshes);i++) qlcg_lp_geometry_free(waterfront_site_meshes+i);
    for(int i=0;i<COUNT(canal_site_meshes);i++) qlcg_lp_geometry_free(canal_site_meshes+i);
    for(int i=0;i<COUNT(palace_site_meshes);i++) qlcg_lp_geometry_free(palace_site_meshes+i);
    for(int i=0;i<COUNT(kiln_site_meshes);i++) qlcg_lp_geometry_free(kiln_site_meshes+i);
    for(int i=0;i<COUNT(sylvan_site_meshes);i++) qlcg_lp_geometry_free(sylvan_site_meshes+i);
    for(int i=0;i<COUNT(aether_site_meshes);i++) qlcg_lp_geometry_free(aether_site_meshes+i);
    for(int i=0;i<COUNT(exchange_site_meshes);i++) qlcg_lp_geometry_free(exchange_site_meshes+i);
    for(int i=0;i<COUNT(extended_meshes);i++) qlcg_lp_geometry_free(extended_meshes+i);
    for(int i=0;i<COUNT(waterfront_meshes);i++) qlcg_lp_geometry_free(waterfront_meshes+i);
    for(int i=0;i<COUNT(canal_meshes);i++) qlcg_lp_geometry_free(canal_meshes+i);
    for(int i=0;i<COUNT(palace_meshes);i++) qlcg_lp_geometry_free(palace_meshes+i);
    for(int i=0;i<COUNT(kiln_meshes);i++) qlcg_lp_geometry_free(kiln_meshes+i);
    for(int i=0;i<COUNT(sylvan_meshes);i++) qlcg_lp_geometry_free(sylvan_meshes+i);
    for(int i=0;i<COUNT(aether_meshes);i++) qlcg_lp_geometry_free(aether_meshes+i);
    for(int i=0;i<COUNT(exchange_meshes);i++) qlcg_lp_geometry_free(exchange_meshes+i);
    for(int i=0;i<COUNT(altar_meshes);i++) qlcg_lp_geometry_free(altar_meshes+i);
}
static int pick_unit(const ExtraPack *pack,int first_id,int kind,bool merged,int room_level,LpRng *rng,const QlcgLot *unique) {
    int ids[100],count=0;
    for(int i=0;i<pack->count;i++) {
        const QlcgBuildingModel *m=qlcg_extra_model(first_id+i);
        if(m->kind!=kind || (m->plot_size[0]>9 || m->plot_size[2]>9)!=merged) continue;
        if(room_level) {
            const char *marker=strstr(m->id,"_room_");
            if(!marker || marker[6]!='0'+room_level) continue;
        }
        int model=first_id+i;
        bool used=false;
        for(int j=0;unique && j<unique->count;j++) if(unique->parts[j].model==model) used=true;
        if(!used) ids[count++]=i;
    }
    return count?ids[(int)(qlcg_lp_rng_next(rng)*count)]:-1;
}
static const ManorSet *manor_set(int style,int *first,int *plan_stride) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack) return NULL;
    if(!pack->manor) {
        int i=early_manor_index(pack);
        if(i<0) return NULL;
        bool narrow=i<EARLY_NARROW_STYLES;
        int index=narrow?i:i-EARLY_NARROW_STYLES;
        *plan_stride=narrow?EARLY_NARROW_STRIDE:EARLY_WIDE_STRIDE;
        *first=(narrow?LOT_EARLY_MANOR_BASE:LOT_EARLY_MANOR_WIDE)+index*MANOR_MAX_PLANS*(*plan_stride);
        return early_manor_sets+i;
    }
    int series=pack->manor-1;
    for(int i=0;i<COUNT(manor_ranges);i++) {
        const ManorRange *range=manor_ranges+i;
        if(series<range->count) {
            *plan_stride=range->plan_stride;
            *first=range->first+series*MANOR_MAX_PLANS*range->plan_stride;
            return range->sets+series;
        }
        series-=range->count;
    }
    return NULL;
}
bool qlcg_lot_manor_has_rooms(int style,int rooms) {
    int first,plan_stride;
    const ManorSet *set=manor_set(style,&first,&plan_stride);
    for(int i=0;set && i<set->count;i++) if(!rooms || set->plans[i].rooms==rooms) return true;
    return false;
}
bool qlcg_manor_preset(QlcgLot *lot,int style,uint32_t seed,int turn,int rooms) {
    int first,plan_stride;
    const ManorSet *set=manor_set(style,&first,&plan_stride);
    if(!set) return false;
    int choices[MANOR_MAX_PLANS],n=0;
    for(int i=0;i<set->count;i++) if(!rooms || set->plans[i].rooms==rooms) choices[n++]=i;
    if(!n) return false;
    LpRng rng;qlcg_lp_rng_seed(&rng,seed);
    int index=choices[seed?(int)(qlcg_lp_rng_next(&rng)*n):0];
    const ManorPlan *plan=set->plans+index;
    QlcgLot next={.pack=style,.type=LOT_PRESET,.seed=seed,.turn=turn,.count=plan->count};
    next.parts=calloc(next.count,sizeof(*next.parts));
    if(!next.parts) return false;
    float yaw=turn*1.57079632679f,c=cosf(yaw),s=sinf(yaw);
    first+=index*plan_stride;
    for(int i=0;i<next.count;i++) {
        const ManorPart *p=plan->parts+i;
        next.parts[i]=(QlcgSettlementPart){.model=first+i,.parent=p->parent,.slot=p->slot,.scale=p->scale?p->scale:1,
            .x=c*p->x-s*p->z,.y=p->y,.z=s*p->x+c*p->z,.yaw=yaw+p->yaw};
    }
    *lot=next;return true;
}
bool qlcg_extra_preset(QlcgLot *lot,int style,uint32_t seed,int turn) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack) return false;
    if(pack->manor || early_manor_index(pack)>=0) return qlcg_manor_preset(lot,style,seed,turn,0);
    LpRng rng;qlcg_lp_rng_seed(&rng,seed);
    const ExtraTemplate *layout=&pack->templates[(int)(qlcg_lp_rng_next(&rng)*pack->template_count)];
    QlcgLot next={.pack=style,.type=LOT_PRESET,.seed=seed,.turn=turn};
    next.parts=calloc(layout->count*2,sizeof(*next.parts));
    if(!next.parts) return false;
    float yaw=turn*1.57079632679f,c=cosf(yaw),s=sinf(yaw);
    bool altar=qlcg_lot_style_is_altar(style);
    int first_id=qlcg_lot_style_unit(style,0);
    for(int i=0;i<layout->count;i++) {
        const ExtraSlot *slot=layout->slots+i;
        bool unique=altar || (pack->distinct_yards && slot->kind==QLCG_BUILDING_YARD);
        int fixed=slot->fixed==-3?(pack->special_unit?(int)pack->special_unit-1:-2):slot->fixed;
        int index=fixed<0?pick_unit(pack,first_id,slot->kind,fixed==-2,slot->room_level,&rng,unique?&next:NULL):fixed;
        if(index<0) {free(next.parts);return false;}
        float facing=0,nearest=INFINITY,best_z=-INFINITY;
        if(slot->kind==QLCG_BUILDING_ROOM) for(int j=0;j<layout->count;j++) {
            const ExtraSlot *yard=layout->slots+j;
            if(yard->kind!=QLCG_BUILDING_YARD) continue;
            float dx=yard->x-slot->x,dz=yard->z-slot->z;
            float d=(float)(dx*dx+dz*dz);
            if(d<nearest || (d==nearest && (altar || pack->tent_half>0) && dz>best_z)) {
                nearest=d;best_z=dz;
                /* 帐口朝最近的院落；唯一院落在对角时沿南北向。 */
                if(pack->tent_half>0 && dx && dz) facing=dz>0?0:3.14159265f;
                else facing=roundf(atan2f(-dx,dz)/1.5707963f)*1.5707963f;
            }
        }
        int model=first_id+index;
        next.parts[next.count++]=(QlcgSettlementPart){.model=model,.slot=i,.parent=-1,.scale=slot->scale,
            .yaw=yaw+facing,.x=c*slot->x-s*slot->z,.z=s*slot->x+c*slot->z};
    }
    int count=next.count;
    bool random_doors=!pack->doors || !strcmp(pack->id,"tent_1004");
    for(int i=0;i<count;i++) {
        int model=random_doors?first_id+pick_unit(pack,first_id,QLCG_BUILDING_DOOR,false,0,&rng,NULL):-1;
        if(layout->slots[i].kind!=QLCG_BUILDING_ROOM) continue;
        QlcgSettlementPart door={.model=model,.parent=i,.scale=1};
        if(model<first_id || !qlcg_lot_socket(next.parts+i,&door)) {
            door.model=qlcg_lot_default_door(next.parts[i].model);
            if(door.model<0 || !qlcg_lot_socket(next.parts+i,&door)) continue;
        }
        next.parts[next.count++]=door;
    }
    *lot=next;return true;
}
