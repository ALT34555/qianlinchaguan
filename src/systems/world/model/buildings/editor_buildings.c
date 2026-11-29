#include "editor_buildings.h"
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
} ExtraPack;
typedef struct {int mesh,source,slot,parent;float x,y,z,yaw;} ManorPart;
typedef struct {const ManorPart *parts;int count,rooms;} ManorPlan;
typedef struct {const ManorPlan *plans;int count;const char *id;} ManorSet;
typedef struct { float left,back,right,front; } FlagPlotRoom;
typedef struct {
    int level;
    const FlagPlotRoom *rooms;
    int count;
    float cloth_min[3],cloth_max[3];
} FlagPlotInfo;
#include "editor_buildings.inc"
#include "altar_buildings.inc"
#include "extended_buildings.inc"
#include "construction_sites.inc"
#include "flag_plots.inc"
#include "manor_buildings.inc"

#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
/* 每套预留 16 种拼法与 64 单元 */
enum { MANOR_PLAN_STRIDE=64, MANOR_STYLE_STRIDE=16*MANOR_PLAN_STRIDE };
static const ManorPart *manor_part(int model) {
    if(model<LOT_MANOR_BASE) return NULL;
    unsigned key=(unsigned)(model-LOT_MANOR_BASE),set=key/MANOR_STYLE_STRIDE;
    if(set>=COUNT(manor_sets)) return NULL;
    int plan=(key%MANOR_STYLE_STRIDE)/MANOR_PLAN_STRIDE,part=key%MANOR_PLAN_STRIDE;
    if(plan>=manor_sets[set].count) return NULL;
    const ManorPlan *layout=&manor_sets[set].plans[plan];
    return part<layout->count?layout->parts+part:NULL;
}
int qlcg_manor_source_model(int model) {
    const ManorPart *part=manor_part(model);
    if(!part) return -1;
    const ManorSet *set=manor_sets+(model-LOT_MANOR_BASE)/MANOR_STYLE_STRIDE;
    return qlcg_lot_style_unit(qlcg_lot_style_find(set->id),part->source);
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
static const ExtraPack *extra_pack(int style) {
    int pi=style-qlcg_camp_pack_count();
    if(pi<0) return NULL;
    if(pi<COUNT(packs)) return packs+pi;
    pi-=COUNT(packs);
    if(pi<COUNT(altar_packs)) return altar_packs+pi;
    pi-=COUNT(altar_packs);
    return pi<COUNT(extended_packs)?extended_packs+pi:NULL;
}
int qlcg_lot_style_count(void) {return qlcg_camp_pack_count()+COUNT(packs)+COUNT(altar_packs)+COUNT(extended_packs);}
bool qlcg_lot_style_available(int style,int territory_level) {
    const ExtraPack *pack=extra_pack(style);
    return !pack || !pack->manor || territory_level>=qlcg_lot_style_level(style);
}
int qlcg_lot_manor_grid(int style) {
    const ExtraPack *pack=extra_pack(style);
    return pack && pack->manor?(qlcg_lot_style_level(style)==4?3:4):0;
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
    for(int i=0;id && i<qlcg_lot_style_count();i++)
        if(!strcmp(qlcg_lot_style_id(i),id)) return i;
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
int qlcg_lot_legacy_style(int style) {
    return style==LOT_REASSIGNED_TENT_STYLE?qlcg_lot_style_find("tent_1005"):style;
}
int qlcg_lot_legacy_model(int model) {
    int ordinal=model-(LOT_EXT_BASE+(LOT_REASSIGNED_TENT_STYLE-qlcg_camp_pack_count())*100);
    if((unsigned)ordinal>=100) return model;
    return qlcg_lot_style_unit(qlcg_lot_style_find("tent_0005"),ordinal);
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
    const ExtraPack *p=extra_pack(style);
    if(p) return ordinal<p->count?LOT_EXT_BASE+(style-qlcg_camp_pack_count())*100+ordinal:-1;
    const char *pack=qlcg_camp_pack_id(style);
    if(pack) for(int i=0;i<qlcg_building_model_count();i++) {
        if(!strcmp(qlcg_building_model_info(i)->pack,pack) && ordinal--==0) return i;
    }
    return -1;
}
int qlcg_lot_default_door(int room) {
    if(qlcg_lot_manor_id(room)) room=qlcg_manor_source_model(room);
    if(room<LOT_EXT_BASE || room>=LOT_SITE_BASE) return -1;
    int slot=(room-LOT_EXT_BASE)%100;
    int style=qlcg_camp_pack_count()+(room-LOT_EXT_BASE)/100;
    const ExtraPack *p=extra_pack(style);
    if(!p || !p->doors || slot>=p->count) return -1;
    return qlcg_lot_style_unit(style,p->doors[slot]);
}
static const ExtraModel *entry(int id) {
    if(id>=LOT_MANOR_BASE) {
        const ManorPart *part=manor_part(id);
        return part?manor_models+part->mesh:NULL;
    }
    if(id>=QLCG_FLAG_PLOT_BASE) {
        int index=flag_plot_index(id);
        return index>=0 ? flag_plot_models+index : NULL;
    }
    if(id>=LOT_SITE_BASE) return id-LOT_SITE_BASE<COUNT(site_models)?site_models+(id-LOT_SITE_BASE):NULL;
    if(id<LOT_EXT_BASE) return NULL;
    int pi=(id-LOT_EXT_BASE)/100,index=(id-LOT_EXT_BASE)%100;
    const ExtraPack *p=extra_pack(qlcg_camp_pack_count()+pi);
    const ExtraModel *table=pi<COUNT(packs)?models:pi<COUNT(packs)+COUNT(altar_packs)?altar_models:extended_models;
    return p && index<p->count?table+p->first+index:NULL;
}
const QlcgBuildingModel *qlcg_extra_model(int id) {
    const ExtraModel *e=entry(id);return e?&e->model:NULL;
}
static int site_compare(const void *key,const void *value) {
    const ExtraModel *entry=value;
    return strcmp((const char *)key,entry->model.id);
}
int qlcg_construction_model(int finished) {
    if(finished>=QLCG_BUILDING_ITEM_BASE)
        return qlcg_building_item_from_handle(finished)?LOT_SITE_BASE+1:-1;
    if(qlcg_lot_manor_id(finished)) finished=qlcg_manor_source_model(finished);
    int flag_index=flag_plot_index(finished);
    if(flag_index>=0) {
        int level=flag_plot_info[flag_index].level;
        int start=flag_plot_level_offsets[level][0],site=flag_plot_level_offsets[level][1];
        if(site<0) return -1;
        return flag_index>=site?finished:QLCG_FLAG_PLOT_BASE+site+flag_index-start;
    }
    static uint16_t cache[LOT_SITE_BASE];
    if ((unsigned)finished>=LOT_SITE_BASE) return -1;
    if (cache[finished]) return cache[finished];
    const QlcgBuildingModel *m=qlcg_lot_model(finished);
    if (!m) return -1;
    char key[96];
    const char *suffix=m->id;
    for (int i=0;suffix && i<4;i++) {
        suffix=strchr(suffix,'_');
        if (suffix) suffix++;
    }
    const ExtraModel *site=NULL;
    if (suffix && suffix-m->id<(int)sizeof(key)-6) {
        snprintf(key,sizeof(key),"%.*sconst",(int)(suffix-m->id),m->id);
        site=bsearch(key,site_models,COUNT(site_models),sizeof(*site_models),site_compare);
    }
    if (!site) site=site_models+(m->kind==QLCG_BUILDING_ROOM?0:1);
    cache[finished]=(uint16_t)(LOT_SITE_BASE+(site-site_models));
    return cache[finished];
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
    if(!ok) {qlcg_lp_geometry_free(&out);return false;}
    out.min_y=model->bounds_min[1];out.height=model->bounds_max[1]-out.min_y;
    *g=out;return true;
}
bool qlcg_extra_load(int id) {
    if(id<LOT_EXT_BASE) {
        const QlcgBuildingModel *model=qlcg_building_model_at(id);
        return model && model->geometry->index_count>0;
    }
    if (id>=QLCG_BUILDING_ITEM_BASE) {
        if(qlcg_building_item_fit_info(id,NULL,NULL,NULL,NULL)) return qlcg_building_item_load_fitted(id);
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(id);
        if(qlcg_building_item_handmade(item)) {
            qlcg_building_items_init();
            return item->model.geometry && item->model.geometry->index_count>0;
        }
        if (qlcg_building_item_card_handle(id)!=id) return qlcg_building_item_load_frame(id);
        return item && load_geometry("content/data/world/building_items.blm",(LpGeometry *)item->model.geometry,
            &item->model,item->offset,item->vertices,item->indices,false);
    }
    const ExtraModel *e=entry(id);
    if(!e) return false;
    int pack=(id-LOT_EXT_BASE)/100;
    const char *file_name;
    char manor_file[80];
    bool wide=id>=QLCG_FLAG_PLOT_BASE && id<LOT_MANOR_BASE;
    if (qlcg_lot_manor_id(id)) {
        snprintf(manor_file,sizeof(manor_file),"content/data/world/manors/%s.blm",e->model.pack);
        file_name=manor_file;
    }
    else if (wide) file_name="content/data/world/flag_plots.blm";
    else if (id>=LOT_SITE_BASE) file_name="content/data/world/construction_sites.blm";
    else if (pack<COUNT(packs)) file_name="content/data/world/editor_buildings.blm";
    else if (pack<COUNT(packs)+COUNT(altar_packs)) file_name="content/data/world/altar_buildings.blm";
    else file_name="content/data/world/extended_buildings.blm";
    return load_geometry(file_name,(LpGeometry *)e->model.geometry,&e->model,
        e->offset,e->vertices,e->indices,wide);
}
void qlcg_extra_free(void) {
    qlcg_building_camps_free();
    for(int i=0;i<COUNT(manor_meshes);i++) qlcg_lp_geometry_free(manor_meshes+i);
    for(int i=0;i<COUNT(flag_plot_meshes);i++) qlcg_lp_geometry_free(flag_plot_meshes+i);
    for(int i=0;i<COUNT(meshes);i++) qlcg_lp_geometry_free(meshes+i);
    for(int i=0;i<COUNT(site_meshes);i++) qlcg_lp_geometry_free(site_meshes+i);
    for(int i=0;i<COUNT(extended_meshes);i++) qlcg_lp_geometry_free(extended_meshes+i);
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
bool qlcg_manor_preset(QlcgLot *lot,int style,uint32_t seed,int turn,int rooms) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack || !pack->manor) return false;
    int series=pack->manor-1;
    const ManorSet *set=manor_sets+series;
    int choices[16],n=0;
    for(int i=0;i<set->count;i++) if(!rooms || set->plans[i].rooms==rooms) choices[n++]=i;
    if(!n) return false;
    LpRng rng;qlcg_lp_rng_seed(&rng,seed);
    int index=choices[seed?(int)(qlcg_lp_rng_next(&rng)*n):0];
    const ManorPlan *plan=set->plans+index;
    QlcgLot next={.pack=style,.type=LOT_PRESET,.seed=seed,.turn=turn,.count=plan->count};
    next.parts=calloc(next.count,sizeof(*next.parts));
    if(!next.parts) return false;
    float yaw=turn*1.57079632679f,c=cosf(yaw),s=sinf(yaw);
    int first=LOT_MANOR_BASE+series*MANOR_STYLE_STRIDE+index*MANOR_PLAN_STRIDE;
    for(int i=0;i<next.count;i++) {
        const ManorPart *p=plan->parts+i;
        next.parts[i]=(QlcgSettlementPart){.model=first+i,.parent=p->parent,.slot=p->slot,.scale=1,
            .x=c*p->x-s*p->z,.y=p->y,.z=s*p->x+c*p->z,.yaw=yaw+p->yaw};
    }
    *lot=next;return true;
}
bool qlcg_extra_preset(QlcgLot *lot,int style,uint32_t seed,int turn) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack) return false;
    if(pack->manor) return qlcg_manor_preset(lot,style,seed,turn,0);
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
        int index=slot->fixed<0?pick_unit(pack,first_id,slot->kind,slot->fixed==-2,slot->room_level,&rng,unique?&next:NULL):slot->fixed;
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
