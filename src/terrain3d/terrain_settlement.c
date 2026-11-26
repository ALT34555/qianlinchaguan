#include "systems/world/world_lot.h"
#include "systems/world/model/editor_buildings.h"
#include <limits.h>
#include "terrain_settlement.h"
#include "fire_shaders.h"
#include "core/math_util.h"
#include "../systems/world/world_settlement.h"
#include "../systems/world/world_delta.h"
#include "../systems/world/model/building_model.h"
#include "../systems/world/model/plant_forms.h"
#include "../systems/world/climate_season.h"
#include "../systems/world/world_infinite.h"
#include "../systems/world/cave_works.h"
#include "../systems/dolls/doll_life.h"
#include <math.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

typedef struct { float p[3],n[3],scale[3],origin_rot[4];unsigned char color[3],workbench; } SettlementVertex;
typedef struct { float x,y,z,flame_height,phase,lamp_strength; } SettlementLight;
typedef struct { SettlementLight light; float depth,visibility; } FireDraw;
typedef struct {
    GLuint vao,vbo;
    int count, building_count, season;
    SettlementLight *lights;
    int light_count,fire_count;
    bool has_plants,has_chair;
    float chair_pose[3];
    uint64_t serial,lot_seed;
    uint32_t mesh,territory;
    double anchor_x,anchor_z;
    const MacroWorld *world;
    const TerritoryFaction *faction;
} SettlementChunk;
typedef struct SettlementPlant {
    const char *id;
    LpGeometry geometry[4];
    unsigned attempted;
    struct SettlementPlant *next;
} SettlementPlant;
struct TerrainSettlementCache {
    SettlementChunk chunks[QLCG_STREAM_CAP];
    int slots[QLCG_STREAM_CAP],count;
    SettlementPlant *plants;
    LpGeometry chair,torch;
    GLuint torch_vao,torch_vbo;
    SettlementVertex *torch_vertices;
    int torch_capacity;
    GLuint fire_programs[2];
    bool tried_fire_program[2];
    FireDraw *fires;
    int fire_capacity;
};

void qlcg_terrain_torch_build_geometry(LpGeometry *geometry) {
    LpBuilder b;
    qlcg_lp_init(&b);
    const double center[]={0,0,0};
    LpRgb wood=qlcg_lp_rgb(130,80,42),bark=qlcg_lp_rgb(89,53,33);
    LpRgb burlap=qlcg_lp_rgb(148,116,72),winding=qlcg_lp_rgb(194,149,84);
    LpRgb charred=qlcg_lp_rgb(54,37,31);
    qlcg_lp_prism(&b,center,QLCG_TORCH_SHAFT_RADIUS,QLCG_TORCH_SHAFT_RADIUS,0,.82,6,wood,NULL);
    qlcg_lp_box(&b,(double[]){.031,.39,0},(double[]){.007,.27,.010},bark,NULL);
    qlcg_lp_prism(&b,center,.057,.057,QLCG_TORCH_BUNDLE_START,.9,7,burlap,NULL);
    qlcg_lp_prism(&b,center,QLCG_TORCH_BUNDLE_RADIUS,.065,.9,.99,7,charred,NULL);
    for(int i=0;i<3;i++) {
        double y=.71+.064*i;
        qlcg_lp_prism(&b,center,.064,.064,y,y+.026,7,winding,NULL);
    }
    qlcg_lp_build(&b,geometry);
    qlcg_lp_free(&b);
}

static void setup_settlement_vertex_array(GLuint *vao,GLuint *vbo) {
    glGenVertexArrays(1,vao);glGenBuffers(1,vbo);
    glBindVertexArray(*vao);glBindBuffer(GL_ARRAY_BUFFER,*vbo);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,p));
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,n));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,origin_rot));
    glEnableVertexAttribArray(4);glVertexAttribPointer(4,1,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)(offsetof(SettlementVertex,origin_rot)+3*sizeof(float)));
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,scale));
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,3,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,color));
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,1,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,workbench));
}

static void build_chair(LpGeometry *geometry) {
    LpBuilder b;qlcg_lp_init(&b);
    LpRgb frame=qlcg_lp_hex("89603B",137,96,59),seat=qlcg_lp_hex("AA7849",170,120,73);
    double height=QLCG_DOLL_CHAIR_HEIGHT;
    for(int x=-1;x<=1;x+=2) for(int z=-1;z<=1;z+=2) {
        double top=z<0?height+.40:height;
        qlcg_lp_box(&b,(double[]){x*.19,top*.5,z*.18},(double[]){.0225,top*.5,.0225},frame,NULL);
    }
    qlcg_lp_box(&b,(double[]){0,height-.022,0},(double[]){.23,.022,.22},seat,NULL);
    for(int i=0;i<2;i++)
        qlcg_lp_box(&b,(double[]){0,height+.19+i*.145,-.18},(double[]){.19,.0325,.019},frame,NULL);
    const double table=QLCG_LIFE_TEA_TABLE_M,table_height=.44;
    for(int x=-1;x<=1;x+=2) for(int z=-1;z<=1;z+=2)
        qlcg_lp_box(&b,(double[]){x*.235,table_height*.5,table+z*.15},(double[]){.0225,table_height*.5,.0225},frame,NULL);
    qlcg_lp_box(&b,(double[]){0,table_height,table},(double[]){.27,.0225,.19},seat,NULL);
    LpRgb cup=qlcg_lp_hex("CCD3B6",204,211,182);
    for(int i=-1;i<=1;i+=2)
        qlcg_lp_prism(&b,(double[]){i*.14,0,table},.038,.038,table_height+.0225,table_height+.074,8,cup,NULL);
    qlcg_lp_build(&b,geometry);qlcg_lp_free(&b);
}

static bool chair_changed(const SettlementChunk *gpu,const QlcgDollLifeCamp *life) {
    if(gpu->has_chair!=(life!=NULL)) return true;
    return life&&(gpu->chair_pose[0]!=life->chair_x||gpu->chair_pose[1]!=life->chair_z||gpu->chair_pose[2]!=life->chair_yaw);
}

static int settlement_season(const MacroWorld *world,const RegionData *chunk,
                             const TerrainRenderer *tr) {
    if(world->plant_season_forced || !world->plant_calendar) return tr->plant_season;
    return qlcg_climate_season_index(world,chunk->site_cell,world->plant_calendar);
}

static const LpGeometry *plant_geometry(SettlementPlant *plant,int season) {
    if(!(plant->attempted & (1u << season))) {
        plant->attempted |= 1u << season;
        qlcg_plant_build(plant->id,season,VEG_FORM_NORMAL,&plant->geometry[season]);
    }
    return &plant->geometry[season];
}

static SettlementPlant *settlement_plant(struct TerrainSettlementCache *cache,const char *id) {
    for(SettlementPlant *p=cache->plants;p;p=p->next) {
        if(!strcmp(p->id,id)) return p;
    }
    SettlementPlant *plant=calloc(1,sizeof(*plant));
    if(!plant) return NULL;
    plant->id=id;
    plant->next=cache->plants;
    cache->plants=plant;
    return plant;
}

static float building_lamp(const QlcgBuildingModel *model,const QlcgBuildingSocket *socket) {
    static const char prefix[]="socket_light_house_";
    if(!model->pack || (strncmp(model->pack,"tent_",5) && strncmp(model->pack,"temple_",7) && strncmp(model->pack,"flag_",5)) ||
       strncmp(socket->name,prefix,sizeof(prefix)-1)) return 0;
    const char *level=socket->name+sizeof(prefix)-1;
    if((*level!='1' && *level!='2') || (level[1] && level[1]!='_')) return 0;
    /* 炉火用动态火光，名额留给营灯 */
    for(int j=0;j<model->socket_count;j++) {
        const QlcgBuildingSocket *fire=&model->sockets[j];
        if(qlcg_settlement_fire_socket(fire->name) && fabs(fire->position[0]-socket->position[0])<.02 &&
           fabs(fire->position[2]-socket->position[2])<.02 && fabs(fire->position[1]-socket->position[1])<.25) return 0;
    }
    return *level=='2'?1.f:.55f;
}

static void append_sockets(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                          const RegionData *chunk,const QlcgSettlementPart *part,
                          float base,float dx,float dz) {
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if (!model) return;
    float c=cosf(part->yaw),s=sinf(part->yaw);
    float origin_x=(float)((double)chunk->center_x-tr->anchor_x)+part->x;
    float origin_z=(float)((double)chunk->center_z-tr->anchor_z)+part->z;
    if(part->model==LOT_LAMP && gpu->lights)
        gpu->lights[gpu->light_count++]=(SettlementLight){origin_x,base+part->y+1.2f*part->scale,origin_z};
    for(int i=0;i<model->socket_count;i++) {
        const QlcgBuildingSocket *socket=&model->sockets[i];
        bool fire=qlcg_settlement_fire_socket(socket->name);
        float lamp=building_lamp(model,socket);
        if(!fire && !lamp && !socket->plant_model) continue;
        float local_x=(float)(socket->position[0]*c-socket->position[2]*s)*part->scale;
        float local_z=(float)(socket->position[0]*s+socket->position[2]*c)*part->scale;
        float x=origin_x+local_x,z=origin_z+local_z;
        float y=base+part->y+(float)socket->position[1]*part->scale+local_x*dx+local_z*dz;
        if(fire && gpu->lights) {
            uint32_t seed=(uint32_t)chunk->center_cx*374761393u+(uint32_t)chunk->center_cz;
            float phase=6.2831853f*qlcg_hash2((int)lroundf((part->x+local_x)*100),
                                               (int)lroundf((part->z+local_z)*100),seed);
            float height=part->scale*qlcg_settlement_flame_height(model->unit_id);
            gpu->lights[gpu->light_count++]=(SettlementLight){x,y-.25f*height,z,height,phase};
            gpu->fire_count++;
        }
        if(lamp && gpu->lights) gpu->lights[gpu->light_count++]=(SettlementLight){.x=x,.y=y,.z=z,.lamp_strength=lamp};
        if(!socket->plant_model) continue;
        SettlementPlant *plant=settlement_plant(tr->settlements,socket->plant_model);
        if(!plant) continue;
        const LpGeometry *summer=plant_geometry(plant,1);
        const LpGeometry *g=plant_geometry(plant,gpu->season);
        if(summer->height<=0 || socket->plant_height<=0 || !g->index_count) continue;
        float scale=part->scale*socket->plant_height/summer->height;
        const double *q=socket->quaternion;
        float angle=part->yaw-(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
        float pc=cosf(angle),ps=sinf(angle);
        const float *root=socket->plant_root;
        float root_x=root[0]*pc-root[2]*ps,root_z=root[0]*ps+root[2]*pc;
        x+=root_x*part->scale;
        z+=root_z*part->scale;
        y+=(root[1]+root_x*dx+root_z*dz)*part->scale;
        float lean_x=-root[0]/socket->plant_height,lean_z=-root[2]/socket->plant_height;
        float rise=1-(root_x*dx+root_z*dz)/socket->plant_height;
        for(int j=0;j<g->index_count;j++) {
            unsigned k=g->indices[j]*3;
            const float *p=g->positions+k,*n=g->normals+k;
            float px=p[0]+lean_x*p[1],pz=p[2]+lean_z*p[1];
            SettlementVertex *v=vertices+gpu->count++;
            *v=(SettlementVertex){
                .p={x+(px*pc-pz*ps)*scale,y+p[1]*scale*rise,z+(px*ps+pz*pc)*scale},
                .n={(n[0]*pc-n[2]*ps)*rise,n[1]-lean_x*n[0]-lean_z*n[2],(n[0]*ps+n[2]*pc)*rise},
                .scale={1,1,1},
                .color={g->colors[k],g->colors[k+1],g->colors[k+2]},
            };
        }
    }
}

static void append_building(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                            const RegionData *chunk,const QlcgBuildingModel *model,QlcgSettlementPart p,
                            float base,float dx,float dz) {
    const LpGeometry *g=model->geometry;
    float c=cosf(p.yaw),s=sinf(p.yaw);
    int first=gpu->count;
    for(int j=0;j<g->index_count;j++) {
        int k=(int)g->indices[j];SettlementVertex *v=vertices+gpu->count++;
        float x=g->positions[k*3]*c-g->positions[k*3+2]*s,z=g->positions[k*3]*s+g->positions[k*3+2]*c;
        x*=p.scale;z*=p.scale;
        v->p[0]=(float)((double)chunk->center_x-tr->anchor_x)+p.x+x;
        v->p[1]=base+p.y+g->positions[k*3+1]*p.scale+x*dx+z*dz;
        v->p[2]=(float)((double)chunk->center_z-tr->anchor_z)+p.z+z;
        float nx=g->normals[k*3]*c-g->normals[k*3+2]*s,ny=g->normals[k*3+1],nz=g->normals[k*3]*s+g->normals[k*3+2]*c;
        v->n[0]=nx-dx*ny;v->n[1]=ny;v->n[2]=nz-dz*ny;
        for(int q=0;q<3;q++) {v->color[q]=g->colors[k*3+q];v->scale[q]=1;}
        for(int q=0;q<4;q++) v->origin_rot[q]=0;
        v->workbench=0;
    }
    for(int j=0;j<model->draw_count;j++) {
        QlcgBuildingDraw draw=model->draws[j];
        if(draw.paint && gpu->faction) {
            uint32_t color=draw.paint==1?gpu->faction->main_color:gpu->faction->trim_color;
            unsigned char rgb[]={(unsigned char)(color>>16),(unsigned char)(color>>8),(unsigned char)color};
            for(int k=0;k<draw.count;k++) memcpy(vertices[first+draw.start+k].color,rgb,sizeof(rgb));
        }
        if(draw.side==0)continue;
        for(int k=0;k<draw.count;k+=3) {
            SettlementVertex *front=vertices+first+draw.start+k;
            SettlementVertex back[]={front[2],front[1],front[0]};
            for(int t=0;t<3;t++)for(int a=0;a<3;a++)back[t].n[a]=-back[t].n[a];
            if(draw.side==2) {
                memcpy(vertices+gpu->count,back,sizeof(back));
                gpu->count+=3;
            } else memcpy(front,back,sizeof(back));
        }
    }
}

typedef struct {
    SettlementChunk *gpu;
    SettlementVertex *vertices;
    TerrainRenderer *renderer;
    const RegionData *chunk;
    const QlcgBuildingModel *model;
} WorkbenchMeshes;

static void append_workbench(float wx,float wz,int kind,int state,void *context) {
    (void)kind; (void)state;
    WorkbenchMeshes *draw=context;
    const RegionData *chunk=draw->chunk;
    QlcgSettlementPart part={.x=wx-chunk->center_x,.z=wz-chunk->center_z,.scale=QLCG_WORKBENCH_SCALE};
    float base=qlcg_region_height_at(chunk,part.x,part.z);
    if(!isfinite(base)) return;
    int first=draw->gpu->count;
    append_building(draw->gpu,draw->vertices,draw->renderer,chunk,draw->model,part,base,0,0);
    const float origin[]={(float)((double)wx-draw->renderer->anchor_x),base,
                          (float)((double)wz-draw->renderer->anchor_z)};
    for(int i=first;i<draw->gpu->count;i++) {
        SettlementVertex *vertex=draw->vertices+i;
        vertex->workbench=1;
        for(int axis=0;axis<3;axis++) {
            vertex->p[axis]-=origin[axis];
            vertex->origin_rot[axis]=origin[axis];
        }
    }
}

static void build_chunk(SettlementChunk *gpu,const RegionData *chunk,const MacroWorld *world,const TerritoryFaction *f,
                        const QlcgDollLifeCamp *life,const QlcgLot *lot,TerrainRenderer *tr) {
    gpu->count=0;
    gpu->building_count=0;
    free(gpu->lights);gpu->lights=NULL;
    gpu->light_count=gpu->fire_count=0;
    gpu->has_plants=false;
    gpu->faction=f;
    unsigned benches=qlcg_chd_workbench_count(world,chunk->center_cx,chunk->center_cz);
    if(!f && !lot && !benches) return;
    qlcg_lot_models_init();
    const QlcgBuildingModel *bench=benches?qlcg_building_model_find(QLCG_WORKBENCH_MODEL):NULL;
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    const QlcgSettlementPart *parts=lot?lot->parts:generated;
    int count=lot?lot->count:qlcg_settlement_layout(f,generated);
    size_t capacity=bench?(size_t)benches*bench->geometry->index_count:0;
    LpGeometry *chair=&tr->settlements->chair;
    bool has_chair=life || (lot && lot->has_chair);
    if(has_chair) {
        if(!chair->index_count) build_chair(chair);
        capacity+=chair->index_count;
    }
    if(bench) for(int j=0;j<bench->draw_count;j++) if(bench->draws[j].side==2)
        capacity+=(size_t)benches*bench->draws[j].count;
    int light_capacity=0;
    for(int i=0;i<count;i++) {
        QlcgSettlementPart p;
        if (!qlcg_lot_scene_part(parts,i,&p) || !qlcg_extra_load(p.model)) continue;
        const QlcgBuildingModel *m=qlcg_lot_model(p.model);
        if (!m || !m->geometry) continue;
        capacity+=m->geometry->index_count;
        if(p.model==LOT_LAMP) light_capacity++;
        for(int j=0;j<m->draw_count;j++)if(m->draws[j].side==2)capacity+=m->draws[j].count;
        for(int j=0;j<m->socket_count;j++) {
            if(qlcg_settlement_fire_socket(m->sockets[j].name) || building_lamp(m,&m->sockets[j])) light_capacity++;
            const char *id=m->sockets[j].plant_model;
            if(!id) continue;
            SettlementPlant *plant=settlement_plant(tr->settlements,id);
            if(!plant) return;
            gpu->has_plants=true;
            capacity+=plant_geometry(plant,gpu->season)->index_count;
        }
    }
    if(capacity>INT_MAX || capacity>SIZE_MAX/sizeof(SettlementVertex)) return;
    SettlementVertex *vertices=malloc((size_t)capacity*sizeof(*vertices));
    if(!vertices) return;
    float *bases=count?malloc((size_t)count*3*sizeof(float)):NULL;
    if(count && !bases) {free(vertices);return;}
    float *baseY=bases,*slopeX=count?bases+count:NULL,*slopeZ=count?bases+2*count:NULL;
    for(int i=0;i<count;i++) {
        QlcgSettlementPart p;
        const QlcgBuildingModel *model=qlcg_lot_scene_part(parts,i,&p)?qlcg_lot_model(p.model):NULL;
        float base=NAN,dx=0,dz=0;
        if (!model || !model->geometry || !model->geometry->index_count) {
            baseY[i]=base;slopeX[i]=dx;slopeZ[i]=dz;
            continue;
        }
        if(p.parent<0) {
            if(!qlcg_settlement_part_base(chunk,&p,&base,&dx,&dz)) base=NAN;
        } else {
            int parent=p.parent;
            dx=slopeX[parent];dz=slopeZ[parent];
            base=baseY[parent]+(p.x-parts[parent].x)*dx+(p.z-parts[parent].z)*dz;
        }
        baseY[i]=base;slopeX[i]=dx;slopeZ[i]=dz;
        if(!isfinite(base))continue;
        append_building(gpu,vertices,tr,chunk,model,p,base,dx,dz);
    }
    if(bench) {
        WorkbenchMeshes meshes={gpu,vertices,tr,chunk,bench};
        qlcg_chd_visit_workbenches(world,chunk->center_cx,chunk->center_cz,append_workbench,&meshes);
    }
    if(has_chair && chair->index_count) {
        QlcgBuildingModel chair_model={.geometry=chair};
        QlcgSettlementPart part={.x=life?life->chair_x:lot->chair_x,.z=life?life->chair_z:lot->chair_z,
                                 .yaw=-(life?life->chair_yaw:lot->chair_yaw),.scale=1};
        float base=qlcg_region_height_at(chunk,part.x,part.z);
        if(isfinite(base)) append_building(gpu,vertices,tr,chunk,&chair_model,part,base,0,0);
    }
    gpu->building_count=gpu->count;
    if(light_capacity) gpu->lights=malloc((size_t)light_capacity*sizeof(*gpu->lights));
    for(int i=0;i<count;i++) {
        QlcgSettlementPart p;
        if(isfinite(baseY[i]) && qlcg_lot_scene_part(parts,i,&p)) append_sockets(gpu,vertices,tr,chunk,&p,baseY[i],slopeX[i],slopeZ[i]);
    }
    free(bases);
    if(!gpu->vao) {
        setup_settlement_vertex_array(&gpu->vao,&gpu->vbo);
    }
    glBindBuffer(GL_ARRAY_BUFFER,gpu->vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)gpu->count*sizeof(*vertices)),vertices,GL_STATIC_DRAW);
    free(vertices);
}

int qlcg_terrain_settlement_visible(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int *slots,const TerritoryFaction **factions,int capacity) {
    if(!w||!w->opt.artificial_enabled||!reg||!reg->stream||!tr->settlements) return 0;
    int count=0;
    for(int i=0;i<tr->settlements->count&&count<capacity;i++) {
        int slot=tr->settlements->slots[i];const SettlementChunk *g=tr->settlements->chunks+slot;
        const RegionData *chunk=reg->stream->slots[slot].data;
        if(!chunk||!tr->chunks[slot].terrain_ready||g->world!=w||g->serial!=reg->stream->slots[slot].serial) continue;
        if(g->mesh!=chunk->mesh_revision||g->territory!=w->territory_revision||!g->faction||!g->faction->active) continue;
        slots[count]=slot;factions[count++]=g->faction;
    }
    return count;
}

bool qlcg_terrain_settlement_needs_refresh(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w) {
    if(!w||!w->opt.artificial_enabled||!reg->stream||!tr->settlements) return false;
    for(int i=0;i<tr->settlements->count;i++) {
        int slot=tr->settlements->slots[i];
        const SettlementChunk *gpu=&tr->settlements->chunks[slot];
        const RegionData *chunk=reg->stream->slots[slot].data;
        if(gpu->world!=w||!chunk||gpu->serial!=reg->stream->slots[slot].serial) continue;
        if((gpu->has_plants&&gpu->season!=settlement_season(w,chunk,tr))||chair_changed(gpu,qlcg_settlement_auto_tea(w,chunk,gpu->faction)))
            return true;
    }
    return false;
}

void qlcg_terrain_settlement_begin(TerrainRenderer *tr) {
    if(!tr->settlements) tr->settlements=calloc(1,sizeof(*tr->settlements));
    if(tr->settlements) tr->settlements->count=0;
}

void qlcg_terrain_settlement_add(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int slot) {
    if(!tr->settlements || tr->settlements->count>=QLCG_STREAM_CAP) return;
    RegionStream *st=reg->stream;
    const RegionData *chunk=st->slots[slot].data;
    SettlementChunk *gpu=tr->settlements->chunks+slot;
    int season=settlement_season(w,chunk,tr);
    const TerritoryFaction *f=qlcg_settlement_chunk(w,chunk->center_cx,chunk->center_cz);
    const QlcgDollLifeCamp *life=qlcg_settlement_auto_tea(w,chunk,f);
    const QlcgLot *lot=qlcg_lot_scene_at(w,chunk->center_cx,chunk->center_cz);
    uint64_t lot_seed=lot?1ull+lot->seed+((uint64_t)lot->revision<<32):0;
    if(lot && lot->type==LOT_PRESET) lot_seed+=(uint64_t)(unsigned)lot->pack<<32;
    if(gpu->world!=w||gpu->serial!=st->slots[slot].serial||gpu->mesh!=chunk->mesh_revision||gpu->territory!=w->territory_revision||gpu->anchor_x!=tr->anchor_x||gpu->anchor_z!=tr->anchor_z||(gpu->has_plants&&gpu->season!=season)||chair_changed(gpu,life)||gpu->lot_seed!=lot_seed) {
        gpu->season=season;
        gpu->lot_seed=lot_seed;
        build_chunk(gpu,chunk,w,f,life,lot,tr);
        gpu->has_chair=life!=NULL;
        if(life) {
            gpu->chair_pose[0]=life->chair_x;gpu->chair_pose[1]=life->chair_z;gpu->chair_pose[2]=life->chair_yaw;
        }
        gpu->world=w;gpu->serial=st->slots[slot].serial;gpu->mesh=chunk->mesh_revision;gpu->territory=w->territory_revision;
        gpu->anchor_x=tr->anchor_x;gpu->anchor_z=tr->anchor_z;
    }
    if(gpu->count || f) {
        tr->settlements->slots[tr->settlements->count++]=slot;
    }
}

void qlcg_terrain_settlement_prepare_editor(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world) {
    RegionStream *stream=reg->stream;
    if(!stream || !tr->chunks) return;
    qlcg_terrain_settlement_begin(tr);
    for(int i=0;i<stream->count;i++) {
        int slot=stream->active[i];
        const RegionData *chunk=stream->slots[slot].data;
        if(!chunk || !tr->chunks[slot].terrain_ready) continue;
        if(chunk->flag_count || qlcg_lot_scene_at(world,chunk->center_cx,chunk->center_cz) ||
           qlcg_chd_workbench_count(world,chunk->center_cx,chunk->center_cz))
            qlcg_terrain_settlement_add(tr,reg,world,slot);
    }
}

static SettlementChunk *current_chunk(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,int slot) {
    SettlementChunk *gpu=tr->settlements->chunks+slot;
    const RegionChunkSlot *entry=&reg->stream->slots[slot];
    if(!entry->data || !tr->chunks[slot].terrain_ready || gpu->world!=world || gpu->serial!=entry->serial ||
       gpu->mesh!=entry->data->mesh_revision || gpu->territory!=world->territory_revision ||
       gpu->anchor_x!=tr->anchor_x || gpu->anchor_z!=tr->anchor_z) return NULL;
    return gpu;
}

typedef struct {
    TerrainRenderer *tr;
    const RegionData *reg;
    const MacroWorld *world;
    float eye[3],dist2[4],night;
} LightSearch;

static SettlementLight torch_light(const TerrainRenderer *tr,const CaveTorch *torch,float x,float y,float z) {
    CaveTorchPose pose;
    qlcg_cave_torch_pose(torch,(float)(x-tr->anchor_x),y,(float)(z-tr->anchor_z),&pose);
    return (SettlementLight){
        pose.flame_base.x,pose.flame_base.y,pose.flame_base.z,
        pose.flame_height,
        6.2831853f*qlcg_hash2((int)torch->x,(int)torch->z,(uint32_t)(int)torch->y),
        0
    };
}

typedef struct {
    TerrainRenderer *tr;
    const RegionData *reg;
    const TerrainFrustum *frustum;
    int count;
} TorchMeshes;

static bool torch_chunk_loaded(const TerrainRenderer *tr,const RegionData *reg,float x,float z) {
    const RegionData *chunk=qlcg_region_chunk_at(reg,x-reg->center_x,z-reg->center_z,NULL,NULL);
    if(!chunk) return false;
    if(!reg->stream) return true;
    return tr->chunks && tr->chunks[qlcg_stream_slot(chunk->center_cx,chunk->center_cz)].terrain_ready;
}

static void append_torch_mesh(const CaveTorch *torch,float x,float y,float z,void *context) {
    TorchMeshes *draw=context;
    TerrainRenderer *tr=draw->tr;
    if(!torch_chunk_loaded(tr,draw->reg,x,z)) return;
    CaveTorchPose pose;
    qlcg_cave_torch_pose(torch,(float)(x-tr->anchor_x),y,(float)(z-tr->anchor_z),&pose);
    if(!qlcg_frustum_sphere(draw->frustum,pose.base.x,pose.base.y,pose.base.z,1.0f)) return;

    struct TerrainSettlementCache *cache=tr->settlements;
    if(!cache->torch.index_count) qlcg_terrain_torch_build_geometry(&cache->torch);
    const LpGeometry *mesh=&cache->torch;
    if(!mesh->index_count || draw->count>INT_MAX/2-mesh->index_count) return;
    int count=draw->count+mesh->index_count;
    if(count>cache->torch_capacity) {
        int cap=cache->torch_capacity?cache->torch_capacity*2:mesh->index_count*8;
        if(cap<count) cap=count;
        SettlementVertex *vertices=realloc(cache->torch_vertices,(size_t)cap*sizeof(*vertices));
        if(!vertices) return;
        cache->torch_vertices=vertices;
        cache->torch_capacity=cap;
    }
    float axis[3]={pose.axis.x,pose.axis.y,pose.axis.z};
    float side[3]={axis[2],0,-axis[0]};
    if(fabsf(axis[1])>.999f) {side[0]=1;side[2]=0;}
    qlcg_vec3_norm(side,side+1,side+2);
    float cross[3];
    qlcg_cross3(side,axis,cross);
    const float span[]={pose.tip.x-pose.base.x,pose.tip.y-pose.base.y,pose.tip.z-pose.base.z};
    for(int i=0;i<mesh->index_count;i++) {
        unsigned at=mesh->indices[i]*3;
        const float *p=mesh->positions+at,*n=mesh->normals+at;
        SettlementVertex *v=cache->torch_vertices+draw->count++;
        *v=(SettlementVertex){.scale={1,1,1},.origin_rot={pose.base.x,pose.base.y,pose.base.z,0},
            .color={mesh->colors[at],mesh->colors[at+1],mesh->colors[at+2]}};
        for(int dim=0;dim<3;dim++) {
            v->p[dim]=p[0]*side[dim]+p[1]*span[dim]+p[2]*cross[dim];
            v->n[dim]=n[0]*side[dim]+n[1]*axis[dim]+n[2]*cross[dim];
        }
    }
}

void qlcg_terrain_torch_mesh_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                 const TerrainVisualFrame *frame,const TerrainFrustum *frustum,GLuint program) {
    if(!tr->settlements) return;
    TorchMeshes draw={.tr=tr,.reg=reg,.frustum=frustum};
    qlcg_cave_visit_torches(w,(float)(tr->anchor_x+frame->camera[0]),(float)(tr->anchor_z+frame->camera[2]),
                           120,append_torch_mesh,&draw);
    if(!draw.count) return;
    struct TerrainSettlementCache *cache=tr->settlements;
    if(!cache->torch_vao) setup_settlement_vertex_array(&cache->torch_vao,&cache->torch_vbo);
    glBindVertexArray(cache->torch_vao);
    glBindBuffer(GL_ARRAY_BUFFER,cache->torch_vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)draw.count*sizeof(SettlementVertex)),
                 cache->torch_vertices,GL_STREAM_DRAW);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),0);
    glDrawArrays(GL_TRIANGLES,0,draw.count);
}

static bool cave_light_path(const LightSearch *search,float x,float y,float z) {
    const float *camera=search->tr->frame_camera;
    int steps=(int)ceilf(sqrtf(x*x+y*y+z*z)*4.0f);
    for(int i=1;i<steps;i++) {
        float t=(float)i/steps;
        if(!(qlcg_cave_air_at(search->reg,camera[0]+x*t,camera[1]+y*t,camera[2]+z*t)>-.03f))
            return false;
    }
    return true;
}
static void select_light(LightSearch *search,const SettlementLight *light,bool torch) {
    TerrainRenderer *tr=search->tr;
    const RegionData *reg=search->reg;
    float x=light->x-search->eye[0],z=light->z-search->eye[2];
    float y=light->y+.32f*light->flame_height-search->eye[1],d=x*x+y*y+z*z;
    int n=tr->lot_light_count;
    if(d>120*120 || (n==4 && d>=search->dist2[3])) return;
    float weight=search->night;
    if(weight<1 || torch) {
        float lx=(float)(light->x+tr->anchor_x-reg->center_x);
        float lz=(float)(light->z+tr->anchor_z-reg->center_z);
        float height=light->y+.32f*light->flame_height;
        float sky=1;
        bool cave=qlcg_cave_environment(reg,lx,height,lz,&sky);
        if(torch || (cave && sky<.75f))
            weight=1-.65f*qlcg_smoothf(.15f,.85f,sky);
        else if(tr->camera_cave_darkness>.15f && light->flame_height>0)
            weight=fmaxf(weight,.65f*tr->camera_cave_darkness*(1-qlcg_smoothf(8*8,24*24,d)));
    }
    if(weight<=0) return;
    if(tr->camera_cave_darkness>.15f && d<24*24 && !cave_light_path(search,x,y,z)) return;
    int at=n<4?n:3;
    while(at && d<search->dist2[at-1]) {
        search->dist2[at]=search->dist2[at-1];
        memcpy(tr->lot_lights[at],tr->lot_lights[at-1],sizeof(tr->lot_lights[at]));
        at--;
    }
    float strength=weight*(light->lamp_strength?light->lamp_strength:1.f);
    if(light->flame_height>0) {
        float t=search->world->sim_time+light->phase;
        strength*=-fminf(1.3f,.45f+.75f*light->flame_height)*(.95f+.08f*sinf(t*4)+.035f*sinf(t*7));
    }
    search->dist2[at]=d;
    memcpy(tr->lot_lights[at],(float[]){x,y,z,strength},sizeof(tr->lot_lights[at]));
    if(n<4) tr->lot_light_count++;
}

static void select_torch(const CaveTorch *torch,float x,float y,float z,void *context) {
    LightSearch *search=context;
    if(!torch_chunk_loaded(search->tr,search->reg,x,z)) return;
    SettlementLight light=torch_light(search->tr,torch,x,y,z);
    select_light(search,&light,true);
}

static SettlementLight held_torch_light(const TerrainHeldTorch *torch,bool foreground) {
    const float *o=foreground?torch->view_origin:torch->origin;
    return (SettlementLight){o[0],o[1],o[2],torch->height,1.8f,0};
}

void qlcg_terrain_settlement_lights(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,float night) {
    tr->lot_light_count=0;
    LightSearch search={
        .tr=tr,.reg=reg,.world=world,.night=night,
        .eye={(float)(reg->center_x-tr->anchor_x)+tr->frame_camera[0],tr->frame_camera[1],
              (float)(reg->center_z-tr->anchor_z)+tr->frame_camera[2]}
    };
    if(tr->settlements && reg->stream) for(int i=0;i<tr->settlements->count;i++) {
        const SettlementChunk *gpu=current_chunk(tr,reg,world,tr->settlements->slots[i]);
        if(!gpu) continue;
        for(int j=0;j<gpu->light_count;j++) select_light(&search,&gpu->lights[j],false);
    }
    qlcg_cave_visit_torches(world,reg->center_x+tr->frame_camera[0],reg->center_z+tr->frame_camera[2],
                           120,select_torch,&search);
    if(tr->held_torch.active) {
        SettlementLight light=held_torch_light(&tr->held_torch,false);
        select_light(&search,&light,true);
    }
}

static int fire_back_to_front(const void *a,const void *b) {
    float first=((const FireDraw *)a)->depth,second=((const FireDraw *)b)->depth;
    return (first<second)-(first>second);
}

static GLuint fire_program(struct TerrainSettlementCache *cache,bool volume) {
    if(!cache->tried_fire_program[volume]) {
        cache->tried_fire_program[volume]=true;
        cache->fire_programs[volume]=qlcg_gl_compile_program(volume?FIRE_VOLUME_VS:FIRE_SIMPLE_VS,
                                                            volume?FIRE_VOLUME_FS:FIRE_SIMPLE_FS);
    }
    return cache->fire_programs[volume];
}

typedef struct {
    TerrainRenderer *tr;
    const RegionData *reg;
    const TerrainVisualFrame *frame;
    const TerrainFrustum *frustum;
    float forward[3];
    int count;
} FireSearch;

static void select_fire(FireSearch *search,const SettlementLight *light) {
    struct TerrainSettlementCache *cache=search->tr->settlements;
    const TerrainVisualFrame *frame=search->frame;
    float size=light->flame_height,mid=light->y+.48f*size;
    if(size<=0 || !qlcg_frustum_sphere(search->frustum,light->x,mid,light->z,.64f*size)) return;
    float x=light->x-frame->camera[0],y=mid-frame->camera[1],z=light->z-frame->camera[2];
    float visibility=1-qlcg_smoothf(frame->fog[0],frame->fog[1],sqrtf(x*x+y*y+z*z));
    if(visibility<=0) return;
    if(search->count==cache->fire_capacity) {
        int capacity=cache->fire_capacity?2*cache->fire_capacity:16;
        FireDraw *fires=realloc(cache->fires,(size_t)capacity*sizeof(*fires));
        if(!fires) return;
        cache->fires=fires;cache->fire_capacity=capacity;
    }
    const float *forward=search->forward;
    cache->fires[search->count++]=(FireDraw){*light,x*forward[0]+y*forward[1]+z*forward[2],visibility};
}

static void select_torch_fire(const CaveTorch *torch,float x,float y,float z,void *context) {
    FireSearch *search=context;
    if(!torch_chunk_loaded(search->tr,search->reg,x,z)) return;
    SettlementLight light=torch_light(search->tr,torch,x,y,z);
    select_fire(search,&light);
}

static void draw_fires(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float matrix[16],
    const float right[3],const float up[3],const FireDraw *fires,int count,bool foreground) {
    struct TerrainSettlementCache *cache=tr->settlements;
    if(!count) return;
    bool volume=frame->settings->enhanced_lighting;
    GLuint program=fire_program(cache,volume);
    if(!program && volume) {volume=false;program=fire_program(cache,false);}
    if(!program) return;

    glUseProgram(program);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uVP"),1,GL_FALSE,matrix);
    glUniform1i(qlcg_gl_uniform(program,"uForeground"),foreground);
    int instances=4*4*5;
    GLint step=-1;
    float pixel_scale=0;
    if(volume) {
        glUniform3fv(qlcg_gl_uniform(program,"uRight"),1,right);
        glUniform3fv(qlcg_gl_uniform(program,"uUp"),1,up);
        step=qlcg_gl_uniform(program,"uStep");
        pixel_scale=0.5f*frame->height/tanf(frame->settings->fov*(QLCG_PI/360.0f));
    }
    GLint origin=qlcg_gl_uniform(program,"uFire"),anim=qlcg_gl_uniform(program,"uAnim");
    glBindVertexArray(tr->sky_vao);
    glEnable(GL_DEPTH_TEST);glDepthMask(volume?GL_FALSE:GL_TRUE);
    glDisable(GL_CULL_FACE);glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    for(int i=0;i<count;i++) {
        const FireDraw *draw=fires+i;
        const SettlementLight *light=&draw->light;
        if(volume) {
            float depth=tr->build_ortho>0?tr->build_ortho:fmaxf(0.15f,draw->depth);
            float pixels=pixel_scale*light->flame_height/depth;
            instances=(int)qlcg_clampf(0.5f*pixels+0.5f,12,64);
            glUniform1f(step,1.28f/instances);
        }
        glUniform4f(origin,light->x,light->y,light->z,light->flame_height);
        glUniform3f(anim,frame->time+light->phase,light->phase,draw->visibility);
        glDrawArraysInstanced(GL_TRIANGLES,0,6,instances);
    }
    glDepthMask(GL_TRUE);
    if(!frame->paint) glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}

void qlcg_terrain_settlement_fire(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
    const TerrainVisualFrame *frame,const TerrainFrustum *frustum,const float right[3],const float up[3]) {
    struct TerrainSettlementCache *cache=tr->settlements;
    if(!cache) return;
    FireSearch search={.tr=tr,.reg=reg,.frame=frame,.frustum=frustum};
    qlcg_cross3(up,right,search.forward);
    if(reg->stream) for(int i=0;i<cache->count;i++) {
        const SettlementChunk *gpu=current_chunk(tr,reg,world,cache->slots[i]);
        if(!gpu || !gpu->fire_count) continue;
        for(int j=0;j<gpu->light_count;j++) select_fire(&search,&gpu->lights[j]);
    }
    qlcg_cave_visit_torches(world,(float)(tr->anchor_x+frame->camera[0]),(float)(tr->anchor_z+frame->camera[2]),
                           120,select_torch_fire,&search);
    if(tr->held_torch.active && !tr->held_torch.foreground) {
        SettlementLight light=held_torch_light(&tr->held_torch,false);
        select_fire(&search,&light);
    }
    if(search.count>1) qsort(cache->fires,search.count,sizeof(*cache->fires),fire_back_to_front);
    draw_fires(tr,frame,frame->vp,right,up,cache->fires,search.count,false);
}

void qlcg_terrain_held_torch_fire(TerrainRenderer *tr,const TerrainVisualFrame *frame,const float proj[16]) {
    const TerrainHeldTorch *torch=&tr->held_torch;
    if(!torch->active || !torch->foreground || !tr->settlements) return;
    const float right[]={1,0,0},up[]={0,1,0};
    FireDraw fire={held_torch_light(torch,true),-torch->view_origin[2],1};
    draw_fires(tr,frame,proj,right,up,&fire,1,true);
}

void qlcg_terrain_settlement_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,GLuint program) {
    if(!reg->stream||!tr->settlements||!tr->settlements->count) return;
    GLboolean culling=glIsEnabled(GL_CULL_FACE);
    glEnable(GL_CULL_FACE);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),0);
    for(int i=0;i<tr->settlements->count;i++) {
        int slot=tr->settlements->slots[i];
        const SettlementChunk *gpu=current_chunk(tr,reg,w,slot);
        if(!gpu) continue;
        glBindVertexArray(gpu->vao);
        glDrawArrays(GL_TRIANGLES,0,gpu->building_count);
        if(gpu->count>gpu->building_count) {
            glDisable(GL_CULL_FACE);
            glDrawArrays(GL_TRIANGLES,gpu->building_count,gpu->count-gpu->building_count);
            glEnable(GL_CULL_FACE);
        }
    }
    if(!culling)glDisable(GL_CULL_FACE);
}

void qlcg_terrain_workbench_outline(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                   const TerrainToolHit *aim,GLuint *vao,GLsizei *vertices) {
    if (!tr->settlements || !tr->chunks || !reg->stream) return;
    const RegionData *chunk=qlcg_region_chunk_at(reg,aim->wx-reg->center_x,aim->wz-reg->center_z,NULL,NULL);
    if (!chunk) return;
    const SettlementChunk *gpu=current_chunk(tr,reg,w,qlcg_stream_slot(chunk->center_cx,chunk->center_cz));
    if (!gpu || !gpu->building_count) return;
    *vao=gpu->vao;
    *vertices=gpu->building_count;
}

void qlcg_terrain_settlement_free(TerrainRenderer *tr) {
    if(!tr->settlements) return;
    for(int i=0;i<QLCG_STREAM_CAP;i++) {
        SettlementChunk *g=tr->settlements->chunks+i;
        free(g->lights);
        qlcg_gl_delete_vertex_arrays(1,&g->vao);qlcg_gl_delete_buffers(1,&g->vbo);
    }
    SettlementPlant *plant=tr->settlements->plants;
    while(plant) {
        SettlementPlant *next=plant->next;
        for(int season=0;season<4;season++) qlcg_lp_geometry_free(&plant->geometry[season]);
        free(plant);
        plant=next;
    }
    qlcg_lp_geometry_free(&tr->settlements->chair);
    qlcg_lp_geometry_free(&tr->settlements->torch);
    qlcg_gl_delete_vertex_arrays(1,&tr->settlements->torch_vao);
    qlcg_gl_delete_buffers(1,&tr->settlements->torch_vbo);
    free(tr->settlements->torch_vertices);
    for(int i=0;i<2;i++) qlcg_gl_delete_program(tr->settlements->fire_programs[i]);
    free(tr->settlements->fires);
    qlcg_lot_models_free();
    free(tr->settlements);tr->settlements=NULL;
}
