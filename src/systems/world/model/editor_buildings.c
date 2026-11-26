#include "editor_buildings.h"
#include "flag_plot.h"
#include "platform/platform.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x,z; int kind,fixed; float scale; } ExtraSlot;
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
} ExtraPack;
typedef struct { float left,back,right,front; } FlagPlotRoom;
typedef struct {
    int level;
    const FlagPlotRoom *rooms;
    int count;
} FlagPlotInfo;
#include "editor_buildings.inc"
#include "altar_buildings.inc"
#include "extended_buildings.inc"
#include "construction_sites.inc"
#include "flag_plots.inc"

#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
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
        if(!strcmp(qlcg_building_model_at(i)->pack,pack) && ordinal--==0) return i;
    }
    return -1;
}
int qlcg_lot_default_door(int room) {
    if(room<LOT_EXT_BASE || room>=LOT_SITE_BASE) return -1;
    int slot=(room-LOT_EXT_BASE)%100;
    int style=qlcg_camp_pack_count()+(room-LOT_EXT_BASE)/100;
    const ExtraPack *p=extra_pack(style);
    if(!p || !p->doors || slot>=p->count) return -1;
    return qlcg_lot_style_unit(style,p->doors[slot]);
}
static const ExtraModel *entry(int id) {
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
    int flag_index=flag_plot_index(finished);
    if(flag_index>=0) {
        int level=flag_plot_info[flag_index].level;
        int start=flag_plot_level_offsets[level][0],site=flag_plot_level_offsets[level][1];
        if(site<0) return -1;
        return flag_index>=site?finished:QLCG_FLAG_PLOT_BASE+site+flag_index-start;
    }
    static uint16_t cache[LOT_MODEL_END];
    if ((unsigned)finished>=LOT_MODEL_END) return -1;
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
bool qlcg_extra_load(int id) {
    const ExtraModel *e=entry(id);
    if(!e) return id<LOT_EXT_BASE || (id>=LOT_TEA && id<LOT_MODEL_END);
    int pack=(id-LOT_EXT_BASE)/100;
    LpGeometry *g;
    const char *file_name;
    bool wide=id>=QLCG_FLAG_PLOT_BASE;
    if (wide) {g=flag_plot_meshes+(e-flag_plot_models);file_name="content/data/world/flag_plots.blm";}
    else if (id>=LOT_SITE_BASE) {g=site_meshes+(e-site_models);file_name="content/data/world/construction_sites.blm";}
    else if (pack<COUNT(packs)) {g=meshes+(e-models);file_name="content/data/world/editor_buildings.blm";}
    else if (pack<COUNT(packs)+COUNT(altar_packs)) {g=altar_meshes+(e-altar_models);file_name="content/data/world/altar_buildings.blm";}
    else {g=extended_meshes+(e-extended_models);file_name="content/data/world/extended_buildings.blm";}
    if(g->index_count) return true;
    FILE *file=qlcg_platform_fopen(file_name,"rb");
    if(!file) return false;
    unsigned width=wide?4:2;
    size_t size=12u*e->vertices+width*e->indices;
    unsigned char magic[4],*data=malloc(size);
    bool ok=data && fread(magic,1,4,file)==4 && !memcmp(magic,wide?"BLM2":"BLM1",4) &&
        !fseek(file,(long)e->offset,SEEK_SET) && fread(data,1,size,file)==size;
    fclose(file);
    if(!ok) {free(data);return false;}
    LpGeometry out={0};
    out.vertex_count=(int)e->vertices;out.triangle_count=(int)e->indices/3;out.index_count=(int)e->indices;
    out.positions=malloc(e->vertices*3*sizeof(float));out.normals=malloc(e->vertices*3*sizeof(float));
    out.colors=malloc(e->vertices*3);out.indices=malloc(e->indices*sizeof(*out.indices));
    ok=out.positions && out.normals && out.colors && out.indices;
    for(unsigned i=0;ok && i<e->vertices;i++) {
        const unsigned char *v=data+i*12;
        for(unsigned a=0;a<3;a++) {
            out.positions[3*i+a]=(int16_t)u16(v+2*a)*.001f;
            out.normals[3*i+a]=(int8_t)v[6+a]/127.f;out.colors[3*i+a]=v[9+a];
        }
    }
    for(unsigned i=0;ok && i<e->indices;i++) {
        const unsigned char *position=data+12*e->vertices+width*i;
        unsigned v=wide?u32(position):u16(position);
        if(v>=e->vertices) ok=false;else out.indices[i]=v;
    }
    free(data);
    if(!ok) {qlcg_lp_geometry_free(&out);return false;}
    out.min_y=e->model.bounds_min[1];out.height=e->model.bounds_max[1]-out.min_y;
    *g=out;return true;
}
void qlcg_extra_free(void) {
    for(int i=0;i<COUNT(flag_plot_meshes);i++) qlcg_lp_geometry_free(flag_plot_meshes+i);
    for(int i=0;i<COUNT(meshes);i++) qlcg_lp_geometry_free(meshes+i);
    for(int i=0;i<COUNT(site_meshes);i++) qlcg_lp_geometry_free(site_meshes+i);
    for(int i=0;i<COUNT(extended_meshes);i++) qlcg_lp_geometry_free(extended_meshes+i);
    for(int i=0;i<COUNT(altar_meshes);i++) qlcg_lp_geometry_free(altar_meshes+i);
}
static int pick_unit(const ExtraPack *pack,int first_id,int kind,bool merged,LpRng *rng,const QlcgLot *unique) {
    int ids[100],count=0;
    for(int i=0;i<pack->count;i++) {
        const QlcgBuildingModel *m=qlcg_extra_model(first_id+i);
        if(m->kind!=kind || (m->plot_size[0]>9 || m->plot_size[2]>9)!=merged) continue;
        int model=first_id+i;
        bool used=false;
        for(int j=0;unique && j<unique->count;j++) if(unique->parts[j].model==model) used=true;
        if(!used) ids[count++]=i;
    }
    return count?ids[(int)(qlcg_lp_rng_next(rng)*count)]:-1;
}
bool qlcg_extra_preset(QlcgLot *lot,int style,uint32_t seed,int turn) {
    const ExtraPack *pack=extra_pack(style);
    if(!pack) return false;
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
        int index=slot->fixed<0?pick_unit(pack,first_id,slot->kind,slot->fixed==-2,&rng,altar?&next:NULL):slot->fixed;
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
        int model=random_doors?first_id+pick_unit(pack,first_id,QLCG_BUILDING_DOOR,false,&rng,NULL):-1;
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
