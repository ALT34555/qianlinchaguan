#include "world_farm_work.h"
#include "world_farm_surface.h"
#include "world_lot.h"
#include "systems/model/plants/plant_material.h"
#include "systems/model/plants/plant_def.h"
#include <float.h>
#include <math.h>
#include <string.h>

typedef struct {
    char id[96];
    int stage,season;
    bool field;
    unsigned revision;
    float position[3],height;
} CropContact;

static _Thread_local CropContact contacts[64];
static _Thread_local unsigned next_contact;

static bool pick_contact(const LpGeometry *g,float point[3]) {
    if(!g->positions || !g->vertex_count || !(g->height>0)) return false;
    float want=(float)(g->min_y+g->height*.72);
    int best_kind=0;
    float best=FLT_MAX;
    for(int i=0;i<g->socket_count;i++) {
        const LpSocket *s=g->sockets+i;
        int kind=s->kind==LP_SOCKET_FRUIT_CROP?2:s->kind==LP_SOCKET_FRUIT?1:0;
        if(!kind || s->translation[1]<0) continue;
        float distance=fabsf((float)s->translation[1]-want);
        if(kind>best_kind || (kind==best_kind && distance<best)) {
            best_kind=kind;best=distance;
            for(int k=0;k<3;k++) point[k]=(float)s->translation[k];
        }
    }
    if(best_kind) return true;
    for(int i=0;i<g->vertex_count;i++) {
        const float *p=g->positions+3*i;
        if(p[1]<0) continue;
        int kind=g->wind_parts && g->wind_parts[i]==LP_WIND_LEAF ? 2:1;
        float distance=fabsf(p[1]-want);
        if(kind>best_kind || (kind==best_kind && distance<best)) {
            best_kind=kind;best=distance;
            memcpy(point,p,3*sizeof(*point));
        }
    }
    return best_kind!=0;
}

static const CropContact *crop_contact(const char *id,int stage,int season,bool field) {
    if(!id || strlen(id)>=sizeof(contacts[0].id)) return NULL;
    if(!qlcg_pd_species_count() && !qlcg_plant_material_init()) return NULL;
    unsigned revision=qlcg_pd_revision();
    for(unsigned i=0;i<sizeof(contacts)/sizeof(*contacts);i++) {
        const CropContact *entry=contacts+i;
        if(entry->revision==revision && entry->stage==stage && entry->season==season &&
           entry->field==field && !strcmp(entry->id,id)) return entry;
    }
    LpGeometry g={0};
    int built=field ? qlcg_plant_build_farm(id,stage,season,VEG_FORM_NORMAL,&g)
                    : qlcg_plant_build(id,season,VEG_FORM_NORMAL,&g);
    CropContact contact={.revision=revision,.stage=stage,.season=season,.field=field,.height=(float)g.height};
    bool ok=built && pick_contact(&g,contact.position);
    qlcg_lp_geometry_free(&g);
    if(!ok) return NULL;
    memcpy(contact.id,id,strlen(id)+1);
    unsigned slot=next_contact++%(sizeof(contacts)/sizeof(*contacts));
    contacts[slot]=contact;
    return contacts+slot;
}

bool qlcg_farm_plot_work(const QlcgFarmPlot *plot,unsigned station,QlcgFarmWorkPoint *out) {
    if(!plot || !out || station>=2 || !(plot->width>0 && plot->depth>0) || !plot->plant_id) return false;
    float c=cosf(plot->yaw),s=sinf(plot->yaw);
    float x=plot->work_x-plot->x,z=plot->work_z-plot->z;
    float u=x*c+z*s,v=z*c-x*s;
    bool side=fabsf(u)/plot->width>fabsf(v)/plot->depth;
    float sign=(side?u:v)>0?1.f:-1.f;
    int edge=sign>0 ? QLCG_FARM_CROP_ROWS-1:0;
    int middle=QLCG_FARM_CROP_ROWS/2-1+(int)station;
    float pos[2];
    qlcg_farm_crop_position(plot,c,s,side?edge:middle,side?middle:edge,pos);
    float px=0,py=0,pz=0;
    if(plot->stage!=PD_STATE_PLANTED) {
        int season=plot->stage==PD_STATE_NORMAL ? plot->season : PD_SEASON_NONE;
        const CropContact *contact=crop_contact(plot->plant_id,plot->stage,season,true);
        if(!contact) return false;
        px=contact->position[0];py=contact->position[1];pz=contact->position[2];
    }
    out->target[0]=pos[0]+px*c-pz*s;
    out->target[1]=py;
    out->target[2]=pos[1]+px*s+pz*c;
    out->foot[0]=out->target[0]+sign*.34f*(side?c:-s);
    out->foot[1]=0;
    out->foot[2]=out->target[2]+sign*.34f*(side?s:c);
    return true;
}

static float planter_floor(const QlcgBuildingModel *model,float x,float z) {
    if(model->bounds_max[1]<=.26) {
        float dx=fmaxf(0,fmaxf((float)model->bounds_min[0]-x,x-(float)model->bounds_max[0]));
        float dz=fmaxf(0,fmaxf((float)model->bounds_min[2]-z,z-(float)model->bounds_max[2]));
        if(dx*dx+dz*dz>=.22f*.22f) return 0;
    }
    float floor=0;
    for(int i=0;i<model->collider_count;i++) {
        BuildingCollider b;
        if(!qlcg_building_collider_at(model,i,&b)) continue;
        if(b.top<=0 || b.bottom>=1.75f) continue;
        float dx=fmaxf(0,fabsf(x-b.x)-b.half_x),dz=fmaxf(0,fabsf(z-b.z)-b.half_z);
        if(dx*dx+dz*dz>=.22f*.22f) continue;
        if(b.top>.26f || b.bottom>.07f || dx>0 || dz>0) return FLT_MAX;
        floor=fmaxf(floor,b.top);
    }
    return floor;
}

bool qlcg_farm_planter_part_work(const QlcgSettlementPart *part,const QlcgBuildingModel *model,int socket_index,
                                 int season,QlcgFarmWorkPoint *out) {
    if(!model || !out || (unsigned)socket_index>=(unsigned)model->socket_count) return false;
    const QlcgBuildingSocket *sk=model->sockets+socket_index;
    char plant_key[QLCG_LOT_PLANT_ID_BYTES];
    const char *id=qlcg_lot_planting_model(part,sk,socket_index,plant_key);
    if(!id || strncmp(id,"nong.",5) || (sk->plant_model && !(sk->plant_height>0))) return false;
    const CropContact *summer=crop_contact(id,PD_STATE_NORMAL,PD_SEASON_SUMMER,false);
    if(!summer) return false;
    float height=sk->plant_height>0?sk->plant_height:summer->height;
    float scale=height/summer->height;
    const CropContact *contact=crop_contact(id,PD_STATE_NORMAL,season,false);
    if(!contact) return false;
    const float *p=contact->position,*root=sk->plant_root;
    const float *q=sk->quaternion;
    float yaw=-(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
    float c=cosf(yaw),s=sinf(yaw),t=p[1]/height;
    float x=root[0]+scale*(p[0]-t*root[0]),z=root[2]+scale*(p[2]-t*root[2]);
    out->target[0]=(float)sk->position[0]+x*c-z*s;
    out->target[1]=(float)sk->position[1]+root[1]+scale*p[1];
    out->target[2]=(float)sk->position[2]+x*s+z*c;
    static const float dir[][2]={{0,-1},{0,1},{-1,0},{1,0},{-.7071f,-.7071f},{.7071f,-.7071f},{-.7071f,.7071f},{.7071f,.7071f}};
    static const float reach[]={.32f,.41f,.5f,.6f};
    float best=FLT_MAX;
    for(unsigned r=0;r<sizeof(reach)/sizeof(*reach);r++) {
        for(unsigned i=0;i<sizeof(dir)/sizeof(*dir);i++) {
            float fx=out->target[0]+dir[i][0]*reach[r],fz=out->target[2]+dir[i][1]*reach[r];
            float floor=planter_floor(model,fx,fz);
            if(floor==FLT_MAX || floor>out->target[1]+.02f) continue;
            float cost=reach[r]+floor*2;
            if(cost<best) {
                best=cost;
                out->foot[0]=fx;out->foot[1]=floor;out->foot[2]=fz;
            }
        }
        if(best<=reach[r]) break;
    }
    return best<FLT_MAX;
}

bool qlcg_farm_planter_work(const QlcgBuildingModel *model,int socket_index,int season,QlcgFarmWorkPoint *out) {
    return qlcg_farm_planter_part_work(NULL,model,socket_index,season,out);
}
