#include "systems/world/settlement/world_lot.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/model/buildings/items/item_geometry.h"
#include "systems/model/buildings/items/roofs/roof_mesh.h"
#include "systems/model/items/tools/torch.h"
#include <limits.h>
#include "terrain_settlement.h"
#include "terrain_render_passes.h"
#include "fire_shaders.h"
#include "core/math_util.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/surface/world_delta.h"
#include "systems/model/buildings/building_model.h"
#include "systems/model/plants/plant_forms.h"
#include "systems/world/climate/climate_season.h"
#include "systems/world/world_infinite.h"
#include "systems/world/caves/cave_works.h"
#include <math.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

enum { SURFACE_WORKBENCH=1, SURFACE_POLISHED_GLASS=2 };
/* 表面种类低两位，纹理深度高六位 */
enum { SURFACE_CUSTOM_FINISH=1, SURFACE_WINDOW_PANE=2, SURFACE_KIND_MASK=3, SURFACE_DEPTH_SHIFT=2 };
typedef struct {
    float p[3],origin[3];
    uint8_t color[3],surface_flags,response[4],material,opacity,surface_kind,texture;
} SettlementVertex;
typedef struct { size_t first; int count; float center[3],radius; } SettlementPane;
typedef struct { const SettlementVertex *vertices; int count; float depth; } SortedPane;
typedef struct { float x,y,z,flame_height,phase,lamp_strength; } SettlementLight;
typedef struct { SettlementLight light; float depth,visibility; } FireDraw;
typedef struct { uint32_t main,trim; bool owned; } SettlementColors;
typedef struct {
    GLuint vao,vbo;
    int count, building_count, season;
    SettlementLight *lights;
    SettlementPane *panes;
    SettlementVertex *pane_vertices;
    size_t pane_count,pane_capacity,pane_vertices_count,pane_vertices_capacity;
    int light_count,fire_count;
    bool has_plants,has_chair,has_translucent_surfaces,room_only,uses_faction_color;
    SettlementColors colors;
    float chair_pose[3];
    TerrainBounds building_bounds,plant_bounds,pane_bounds;
    uint64_t serial,lot_seed,shadow_hash;
    uint32_t mesh,territory,preview_revision,visibility_revision;
    uint32_t roof_revision;
    const QlcgBuildingAppearance *roof_palette;
    double anchor_x,anchor_z;
    const MacroWorld *world;
    const TerritoryFaction *faction;
} SettlementChunk;
typedef struct SettlementPlant {
    LpGeometry geometry[4];
    unsigned attempted;
    struct SettlementPlant *next;
    char id[];
} SettlementPlant;
struct TerrainSettlementCache {
    SettlementChunk chunks[QLCG_STREAM_CAP];
    int slots[QLCG_STREAM_CAP],count;
    uint32_t revision,shadow_revision;
    SettlementPlant *plants;
    LpGeometry chair,torch;
    QlcgBuildingMaterialSpan *chair_spans,*torch_spans;
    unsigned chair_span_count,torch_span_count;
    GLuint torch_vao,torch_vbo;
    SettlementVertex *torch_vertices;
    int torch_capacity;
    GLuint glass_vao,glass_vbo;
    GLuint glass_scene_fbo,glass_scene_tex;
    int glass_scene_width,glass_scene_height;
    SortedPane *sorted_panes;
    SettlementVertex *pane_stream;
    size_t pane_capacity;
    GLuint fire_programs[2];
    bool tried_fire_program[2];
    FireDraw *fires;
    int fire_capacity;
};

static void setup_settlement_vertex_array(GLuint *vao,GLuint *vbo) {
    glGenVertexArrays(1,vao);glGenBuffers(1,vbo);
    glBindVertexArray(*vao);glBindBuffer(GL_ARRAY_BUFFER,*vbo);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,p));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,origin));
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,3,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,color));
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,1,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,surface_flags));
    glEnableVertexAttribArray(7);glVertexAttribPointer(7,4,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,response));
    glEnableVertexAttribArray(8);glVertexAttribPointer(8,4,GL_UNSIGNED_BYTE,GL_FALSE,sizeof(SettlementVertex),(void *)offsetof(SettlementVertex,material));
}

static void compute_vertex_bounds_and_hash(const SettlementVertex *verts,int count,TerrainBounds *bounds,uint64_t *hash_out) {
    if(count<=0) {
        *bounds=(TerrainBounds){0};
        if(hash_out) *hash_out=0;
        return;
    }
    float lo[3]={INFINITY,INFINITY,INFINITY},hi[3]={-INFINITY,-INFINITY,-INFINITY};
    uint64_t h=14695981039346656037ull;
    if(hash_out) h=(h^(uint64_t)(unsigned)count)*1099511628211ull;
    for(int i=0;i<count;i++) {
        const SettlementVertex *v=verts+i;
        bool wb=(v->surface_flags&SURFACE_WORKBENCH)!=0;
        for(int a=0;a<3;a++) {
            float w=wb?v->p[a]+v->origin[a]:v->p[a];
            lo[a]=fminf(lo[a],w);hi[a]=fmaxf(hi[a],w);
            if(hash_out) {
                uint32_t bits;
                memcpy(&bits,&w,sizeof(bits));
                h=(h^bits)*1099511628211ull;
            }
        }
    }
    for(int a=0;a<3;a++) {bounds->min[a]=lo[a];bounds->max[a]=hi[a];}
    if(hash_out) *hash_out=h;
}

static void build_chair(LpGeometry *geometry,QlcgBuildingMaterialSpan **spans,unsigned *span_count) {
    QlcgItemBuilder b={0};
    qlcg_lp_init(&b.mesh);
    const LpRgb frame=qlcg_material_lp_rgb_shade(QLCG_BMAT_WOOD,.85);
    const LpRgb seat=qlcg_material_lp_rgb(QLCG_BMAT_WOOD);
    double height=QLCG_DOLL_CHAIR_HEIGHT;
    for(int x=-1;x<=1;x+=2) for(int z=-1;z<=1;z+=2) {
        double top=z<0?height+.40:height;
        qlcg_item_box(&b,x*.19,top*.5,z*.18,.0225,top*.5,.0225,QLCG_BMAT_WOOD,frame);
    }
    qlcg_item_box(&b,0,height-.022,0,.23,.022,.22,QLCG_BMAT_WOOD,seat);
    for(int i=0;i<2;i++)
        qlcg_item_box(&b,0,height+.19+i*.145,-.18,.19,.0325,.019,QLCG_BMAT_WOOD,frame);
    const double table=QLCG_LIFE_TEA_TABLE_M,table_height=.44;
    for(int x=-1;x<=1;x+=2) for(int z=-1;z<=1;z+=2)
        qlcg_item_box(&b,x*.235,table_height*.5,table+z*.15,.0225,table_height*.5,.0225,QLCG_BMAT_WOOD,frame);
    qlcg_item_box(&b,0,table_height,table,.27,.0225,.19,QLCG_BMAT_WOOD,seat);
    const LpRgb cup=qlcg_material_lp_rgb(QLCG_BMAT_CERAMIC);
    for(int i=-1;i<=1;i+=2)
        qlcg_item_prism(&b,(double[]){i*.14,0,table},.038,.038,table_height+.0225,table_height+.074,8,QLCG_BMAT_CERAMIC,cup);
    if(!b.failed) qlcg_lp_build(&b.mesh,geometry);
    qlcg_lp_free(&b.mesh);
    if(geometry->index_count) {*spans=b.spans;*span_count=b.count;}
    else {free(b.spans);*spans=NULL;*span_count=0;}
}

static bool chair_changed(const SettlementChunk *gpu,const QlcgSettlementChair *chair) {
    bool has_chair=chair && chair->valid;
    if(gpu->has_chair!=has_chair) return true;
    return has_chair&&(gpu->chair_pose[0]!=chair->x||gpu->chair_pose[1]!=chair->z||gpu->chair_pose[2]!=chair->yaw);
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
    size_t size=strlen(id)+1;
    SettlementPlant *plant=calloc(1,sizeof(*plant)+size);
    if(!plant) return NULL;
    memcpy(plant->id,id,size);
    plant->next=cache->plants;
    cache->plants=plant;
    return plant;
}

static bool house_lamp_pack(const char *id) {
    if(strncmp(id,"house_",6) || id[6]<'0' || id[6]>'9') return false;
#define QLCG_HOUSE_SERIES(suffix,family) if(!strcmp(id+7,suffix)) return true;
#include "systems/model/buildings/house_series.def"
#undef QLCG_HOUSE_SERIES
    return false;
}

static float building_lamp(const QlcgBuildingModel *model,const QlcgBuildingSocket *socket) {
    static const char prefix[]="socket_light_house_";
    bool item=model->kind==QLCG_BUILDING_ITEM;
    float strength=1.f;
    if(!strncmp(socket->name,prefix,sizeof(prefix)-1)) {
        bool allowed=item || (model->pack && (!strncmp(model->pack,"tent_",5) ||
            !strncmp(model->pack,"temple_",7) || !strncmp(model->pack,"flag_",5) || house_lamp_pack(model->pack)));
        if(!allowed) return 0;
        const char *level=socket->name+sizeof(prefix)-1;
        if((*level!='1' && *level!='2') || (level[1] && level[1]!='_')) return 0;
        strength=*level=='2'?1.f:.55f;
    } else if(!item || strncmp(socket->name,"socket_light",12) ||
              (socket->name[12] && socket->name[12]!='_')) return 0;
    /* 炉火用动态火光，名额留给营灯 */
    for(int j=0;j<model->socket_count;j++) {
        const QlcgBuildingSocket *fire=&model->sockets[j];
        if(qlcg_settlement_fire_socket(fire->name) && fabs(fire->position[0]-socket->position[0])<.02 &&
           fabs(fire->position[2]-socket->position[2])<.02 && fabs(fire->position[1]-socket->position[1])<.25) return 0;
    }
    return strength;
}

static void append_sockets(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                          const RegionData *chunk,const QlcgSettlementPart *part,
                          float base,float dx,float dz) {
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    if (!model) return;
    float c=cosf(part->yaw),s=sinf(part->yaw);
    float origin_x=(float)((double)chunk->center_x-tr->anchor_x)+part->x;
    float origin_z=(float)((double)chunk->center_z-tr->anchor_z)+part->z;
    for(int i=0;i<model->socket_count;i++) {
        const QlcgBuildingSocket *socket=&model->sockets[i];
        char plant_key[QLCG_LOT_PLANT_ID_BYTES];
        const char *plant_model=qlcg_lot_planting_model(part,socket,i,plant_key);
        bool fire=qlcg_settlement_fire_socket(socket->name);
        float lamp=building_lamp(model,socket);
        if(!fire && !lamp && !plant_model) continue;
        float local_x=(float)(socket->position[0]*c-socket->position[2]*s)*part->scale;
        float local_z=(float)(socket->position[0]*s+socket->position[2]*c)*part->scale;
        float x=origin_x+local_x,z=origin_z+local_z;
        float y=base+part->y+(float)socket->position[1]*part->scale+local_x*dx+local_z*dz;
        const QlcgGroundPose ground=qlcg_settlement_ground_pose(chunk,part,model,socket->ground);
        y=qlcg_settlement_ground_y(chunk,part,ground,local_x,socket->position[1],local_z,y);
        if(fire && gpu->lights) {
            uint32_t seed=(uint32_t)chunk->center_cx*374761393u+(uint32_t)chunk->center_cz;
            float phase=6.2831853f*qlcg_hash2((int)lroundf((part->x+local_x)*100),
                                               (int)lroundf((part->z+local_z)*100),seed);
            float wick=qlcg_settlement_wick_height(socket->name);
            float height=part->scale*(wick>0?wick:qlcg_settlement_flame_height(model->unit_id));
            float flame_base=wick>0?y:y-.25f*height;
            gpu->lights[gpu->light_count++]=(SettlementLight){x,flame_base,z,height,phase};
            gpu->fire_count++;
        }
        if(lamp && gpu->lights) gpu->lights[gpu->light_count++]=(SettlementLight){.x=x,.y=y,.z=z,.lamp_strength=lamp};
        if(!plant_model) continue;
        SettlementPlant *plant=settlement_plant(tr->settlements,plant_model);
        if(!plant) continue;
        const LpGeometry *summer=plant_geometry(plant,1);
        const LpGeometry *g=plant_geometry(plant,gpu->season);
        if(summer->height<=0 || !g->index_count || (socket->plant_model && socket->plant_height<=0)) continue;
        float height=socket->plant_height>0?socket->plant_height:(float)summer->height;
        float scale=part->scale*height/(float)summer->height;
        const float *q=socket->quaternion;
        float angle=part->yaw-(float)atan2(2*(q[3]*q[1]+q[0]*q[2]),1-2*(q[1]*q[1]+q[0]*q[0]));
        float pc=cosf(angle),ps=sinf(angle);
        const float *root=socket->plant_root;
        float root_x=root[0]*pc-root[2]*ps,root_z=root[0]*ps+root[2]*pc;
        x+=root_x*part->scale;
        z+=root_z*part->scale;
        const float root_slope=ground.mode?0:root_x*dx+root_z*dz;
        y+=(root[1]+root_slope)*part->scale;
        float lean_x=-root[0]/height,lean_z=-root[2]/height;
        float rise=1-root_slope/height;
        for(int j=0;j<g->index_count;j++) {
            unsigned k=g->indices[j]*3;
            const float *p=g->positions+k;
            float px=p[0]+lean_x*p[1],pz=p[2]+lean_z*p[1];
            SettlementVertex *v=vertices+gpu->count++;
            *v=(SettlementVertex){
                .p={x+(px*pc-pz*ps)*scale,y+p[1]*scale*rise,z+(px*ps+pz*pc)*scale},
                .color={g->colors[k],g->colors[k+1],g->colors[k+2]},
            };
        }
    }
}

static bool has_surface_dye(const SettlementChunk *gpu,QlcgSurfaceFinish finish) {
    return (finish&QLCG_DYE_SET) && (!(finish&QLCG_DYE_FACTION) || gpu->colors.owned);
}

static void finish_surfaces(SettlementChunk *gpu,SettlementVertex *front,const QlcgBuildingModel *model,
                            const QlcgBuildingAppearance *appearance,const QlcgBuildingAppearance *next,int tile) {
    const LpGeometry *g=model->geometry;
    unsigned reference[3][QLCG_BMAT_COUNT]={0},span=0,run=0;
    int start=0,span_end=0,original=QLCG_BMAT_OTHER;
    const QlcgBuildingAppearance *palette=gpu->roof_palette;
    while(start<g->index_count) {
        if(start==span_end) {
            bool authored=span<model->material_span_count;
            original=authored?qlcg_material_code(model->material_spans[span]):QLCG_BMAT_OTHER;
            span_end=authored?start+3*(int)qlcg_material_triangles(model->material_spans[span++]):g->index_count;
        }
        int end=qlcg_clampi(span_end,start,g->index_count),group=tile;
        if(palette && (palette->mask || appearance->mask) && run<g->roof_run_count) {
            const QlcgRoofRun *piece=g->roof_runs+run;
            int first=(int)piece->first*3,last=first+(int)qlcg_roof_run_count(piece)*3;
            if(start<first) end=qlcg_clampi(first,start,end);
            else {group=qlcg_roof_run_material(piece);end=qlcg_clampi(last,start,end);if(end==last) run++;}
        }
        bool shared=palette && group>=0;
        int source=shared && (palette->mask&(1u<<group))?group:original;
        const QlcgBuildingAppearance *finish_source=shared?palette:appearance;
        QlcgSurfaceFinish finishes[]={shared?palette->slots[group]:appearance->slots[source],next?next->slots[source]:0};
        gpu->uses_faction_color|=((finishes[0]|finishes[1])&QLCG_DYE_FACTION)!=0;
        bool dyed[]={has_surface_dye(gpu,finishes[0]),has_surface_dye(gpu,finishes[1])};
        uint32_t dyes[]={qlcg_surface_dye_rgb(finishes[0],gpu->colors.main,gpu->colors.trim),
                         qlcg_surface_dye_rgb(finishes[1],gpu->colors.main,gpu->colors.trim)};
        QlcgMaterialControls controls[]={
            qlcg_surface_controls(finishes[0],source,finish_source->texture_depths[shared?group:source]),
            qlcg_surface_controls(finishes[1],source,next?next->texture_depths[source]:0)
        };
        int materials[]={qlcg_surface_material(finishes[0],source),qlcg_surface_material(finishes[1],source)};
        int textures[]={qlcg_material_texture(controls[0],materials[0]),qlcg_material_texture(controls[1],materials[1])};
        for (int k=start;k<end;k+=3) {
            int arm=0;
            if(next) {
                float offset=0;
                for(int i=0;i<3;i++) {
                    const float *position=g->positions+3*g->indices[k+i];
                    offset+=position[0]-position[2];
                }
                /* +Z 墙沿局部 -X 臂延伸 */
                arm=offset>1e-6f;
            }
            QlcgSurfaceFinish finish=finishes[arm];
            const uint8_t *values=controls[arm].value;
            unsigned code=(unsigned)(finish>>24)&31u;
            bool custom=(finish&QLCG_FINISH_CUSTOM)!=0;
            unsigned opacity=255u-(values[QLCG_MCTL_TRANSPARENCY]*255u+QLCG_MATERIAL_CONTROL_MAX/2)/QLCG_MATERIAL_CONTROL_MAX;
            if(custom && opacity<255) gpu->has_translucent_surfaces=true;
            for(int i=k;i<k+3;i++) {
                SettlementVertex *v=front+i;
                v->material=(uint8_t)(materials[arm]+1);
                v->opacity=(uint8_t)opacity;
                v->surface_kind=(uint8_t)((custom?SURFACE_CUSTOM_FINISH:0)|(controls[arm].texture_depth<<SURFACE_DEPTH_SHIFT));
                v->texture=(uint8_t)textures[arm];
                v->response[0]=values[QLCG_MCTL_TEXTURE_STRENGTH];
                v->response[1]=values[QLCG_MCTL_REFLECTIVITY];
                v->response[2]=values[QLCG_MCTL_SMOOTHNESS];
                v->response[3]=values[QLCG_MCTL_EMISSION];
                if (code)
                    v->surface_flags=(unsigned char)((code<<2) | (code==QLCG_BMAT_GLASS+1?SURFACE_POLISHED_GLASS:0));
                if (dyed[arm]) {
                    unsigned light=32u+(54u*v->color[0]+183u*v->color[1]+19u*v->color[2])/256u;
                    unsigned *basis=&reference[shared?2:arm][source];
                    if (!*basis) *basis=light;
                    float shade=qlcg_clampf((float)light / *basis,.4f,1.6f);
                    for (int ch=0;ch<3;ch++) {
                        unsigned dye=(dyes[arm]>>(16-8*ch))&255u;
                        v->color[ch]=(unsigned char)fminf(255.f,dye*shade+.5f);
                    }
                }
            }
        }
        start=end;
    }
}

/* 窗背黑板按局部外法线内退防透穿 */
static void recess_window_void(SettlementVertex *verts,int count,const QlcgBuildingModel *model,
                               QlcgSettlementPart p,float dx,float dz) {
    if(!model || model->kind!=QLCG_BUILDING_ROOM) return;
    float c=cosf(p.yaw),s=sinf(p.yaw),shift=.025f*p.scale;
    for(int k=0;k+2<count;k+=3) {
        SettlementVertex *v=verts+k;
        bool dark=true;
        for(int i=0;i<3;i++) {
            if(v[i].material!=QLCG_BMAT_OTHER+1 || v[i].color[0]>34 || v[i].color[1]>32 || v[i].color[2]>32) {
                dark=false;break;
            }
        }
        if(!dark) continue;
        float ux=v[1].origin[0]-v[0].origin[0],uy=v[1].origin[1]-v[0].origin[1],uz=v[1].origin[2]-v[0].origin[2];
        float vx=v[2].origin[0]-v[0].origin[0],vy=v[2].origin[1]-v[0].origin[1],vz=v[2].origin[2]-v[0].origin[2];
        float lnx=uy*vz-uz*vy,lny=uz*vx-ux*vz,lnz=ux*vy-uy*vx;
        float len=sqrtf(lnx*lnx+lny*lny+lnz*lnz);
        if(len<1e-5f) continue;
        lnx/=len;lny/=len;lnz/=len;
        if(fabsf(lny)>=.25f) continue;
        float cx=(v[0].origin[0]+v[1].origin[0]+v[2].origin[0])/3.0f;
        float cz=(v[0].origin[2]+v[1].origin[2]+v[2].origin[2])/3.0f;
        float lx=0.0f,lz=0.0f;
        if(fabsf(lnx)>.9f && fabsf(cx)>.65f) lx=cx>0?-shift:shift;
        else if(fabsf(lnz)>.9f && fabsf(cz)>.65f) lz=cz>0?-shift:shift;
        else continue;
        float wx=lx*c-lz*s,wz=lx*s+lz*c,wy=wx*dx+wz*dz;
        for(int i=0;i<3;i++) {v[i].p[0]+=wx;v[i].p[1]+=wy;v[i].p[2]+=wz;}
    }
}

static void append_building(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                            const RegionData *chunk,const QlcgBuildingModel *model,QlcgSettlementPart p,
                            float base,float dx,float dz,float top_drop,const QlcgBuildingAppearance *next) {
    const LpGeometry *g=model->geometry;
    float c=cosf(p.yaw),s=sinf(p.yaw);
    int first=gpu->count;
    int draw=0,end=0;
    QlcgGroundPose ground={0};
    for(int j=0;j<g->index_count;j++) {
        while(model->grounding && j>=end && draw<model->draw_count) {
            const QlcgBuildingDraw *range=model->draws+draw++;
            end=range->start+range->count;
            ground=qlcg_settlement_ground_pose(chunk,&p,model,range->ground);
        }
        int k=(int)g->indices[j];SettlementVertex *v=vertices+gpu->count++;
        float x=g->positions[k*3]*c-g->positions[k*3+2]*s,z=g->positions[k*3]*s+g->positions[k*3+2]*c;
        x*=p.scale;z*=p.scale;
        v->p[0]=(float)((double)chunk->center_x-tr->anchor_x)+p.x+x;
        float y=g->positions[k*3+1];
        v->p[1]=base+p.y+y*p.scale+x*dx+z*dz;
        if(ground.mode) v->p[1]=qlcg_settlement_ground_y(chunk,&p,ground,x,y,z,v->p[1]);
        if(top_drop && fabsf(y-(float)model->bounds_max[1])<.0005f) v->p[1]-=top_drop;
        v->p[2]=(float)((double)chunk->center_z-tr->anchor_z)+p.z+z;
        for(int q=0;q<3;q++) v->color[q]=g->colors[k*3+q];
        memcpy(v->origin,g->positions+3*k,3*sizeof(float));
        v->surface_flags=0;
    }
    for(int j=0;j<model->draw_count;j++) {
        QlcgBuildingDraw draw=model->draws[j];
        if(draw.polished_glass) {
            for(int k=0;k<draw.count;k++) vertices[first+draw.start+k].surface_flags|=SURFACE_POLISHED_GLASS;
        }
        if(draw.paint && gpu->faction) {
            gpu->uses_faction_color=true;
            uint32_t color=draw.paint==1?gpu->faction->main_color:gpu->faction->trim_color;
            unsigned char rgb[]={(unsigned char)(color>>16),(unsigned char)(color>>8),(unsigned char)color};
            for(int k=0;k<draw.count;k++) memcpy(vertices[first+draw.start+k].color,rgb,sizeof(rgb));
        }
    }
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(p.model);
    int tile=item && item->subtype==QLCG_ITEM_ROOF_TILE?qlcg_roof_tile_material(p.model):-1;
    finish_surfaces(gpu,vertices+first,model,&p.appearance,next,tile);
    recess_window_void(vertices+first,gpu->count-first,model,p,dx,dz);
    QlcgSurfaceFinish pane_finish=p.appearance.slots[QLCG_BMAT_GLASS];
    QlcgWindowOpening opening;
    if(!has_surface_dye(gpu,pane_finish) && qlcg_surface_material(pane_finish,QLCG_BMAT_GLASS)==QLCG_BMAT_PAPER &&
       qlcg_building_window_opening(p.model,&opening)) {
        for(int i=0;i<model->draws[0].count;i++) for(int ch=0;ch<3;ch++)
            vertices[first+i].color[ch]=(unsigned char)(QLCG_WINDOW_PAPER_RGB>>(16-8*ch));
    }
    for(int j=0;j<model->draw_count;j++) {
        QlcgBuildingDraw draw=model->draws[j];
        if(draw.side==0)continue;
        for(int k=0;k<draw.count;k+=3) {
            SettlementVertex *front=vertices+first+draw.start+k;
            SettlementVertex back[]={front[2],front[1],front[0]};
            if(draw.side==2) {
                memcpy(vertices+gpu->count,back,sizeof(back));
                gpu->count+=3;
            } else memcpy(front,back,sizeof(back));
        }
    }
}

typedef struct { float x,z,offset; } SettlementCut;
typedef struct { unsigned count; SettlementCut plane[2]; } SettlementCuts;

static size_t building_vertices(const QlcgBuildingModel *model) {
    size_t count=model->geometry->index_count;
    for(int i=0;i<model->draw_count;i++) if(model->draws[i].side==2) count+=model->draws[i].count;
    return count;
}

static SettlementVertex cut_vertex(const SettlementVertex *a,const SettlementVertex *b,float t) {
    SettlementVertex out=*a;
    for(int i=0;i<3;i++) {
        out.p[i]=qlcg_lerpf(a->p[i],b->p[i],t);
        out.origin[i]=qlcg_lerpf(a->origin[i],b->origin[i],t);
        out.color[i]=(unsigned char)(qlcg_lerpf(a->color[i],b->color[i],t)+.5f);
    }
    return out;
}

static int cut_polygon(SettlementVertex *out,const SettlementVertex *in,int count,SettlementCut cut) {
    int n=0;
    for(int i=0;i<count;i++) {
        const SettlementVertex *a=in+i,*b=in+(i+1)%count;
        float da=cut.offset-(cut.x*a->p[0]+cut.z*a->p[2]);
        float db=cut.offset-(cut.x*b->p[0]+cut.z*b->p[2]);
        if(da>=0) out[n++]=*a;
        if((da>0 && db<0) || (da<0 && db>0)) out[n++]=cut_vertex(a,b,da/(da-db));
    }
    return n;
}

static void append_cut_building(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                                const RegionData *chunk,const QlcgBuildingModel *model,QlcgSettlementPart part,
                                float base,float dx,float dz,const SettlementCuts *cuts,const QlcgBuildingAppearance *next) {
    if(!cuts->count) {
        append_building(gpu,vertices,tr,chunk,model,part,base,dx,dz,0,next);
        return;
    }
    SettlementCut world[2];
    float c=cosf(part.yaw),s=sinf(part.yaw);
    float x=(float)((double)chunk->center_x-tr->anchor_x)+part.x;
    float z=(float)((double)chunk->center_z-tr->anchor_z)+part.z;
    for(unsigned i=0;i<cuts->count;i++) {
        const SettlementCut plane=cuts->plane[i];
        world[i].x=c*plane.x-s*plane.z;
        world[i].z=s*plane.x+c*plane.z;
        world[i].offset=plane.offset*part.scale+world[i].x*x+world[i].z*z;
    }
    /* 从预留尾段读原面写前段 */
    SettlementVertex *source=vertices+gpu->count+2*building_vertices(model);
    SettlementChunk mesh={.faction=gpu->faction,.roof_palette=gpu->roof_palette,.colors=gpu->colors};
    append_building(&mesh,source,tr,chunk,model,part,base,dx,dz,0,next);
    gpu->has_translucent_surfaces|=mesh.has_translucent_surfaces;
    gpu->uses_faction_color|=mesh.uses_faction_color;
    for(int i=0;i<mesh.count;i+=3) {
        SettlementVertex a[5],b[5];
        int n=cut_polygon(a,source+i,3,world[0]);
        const SettlementVertex *polygon=a;
        if(n>=3 && cuts->count==2) {n=cut_polygon(b,a,n,world[1]);polygon=b;}
        for(int t=1;t+1<n;t++) {
            vertices[gpu->count++]=polygon[0];
            vertices[gpu->count++]=polygon[t];
            vertices[gpu->count++]=polygon[t+1];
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
    append_building(draw->gpu,draw->vertices,draw->renderer,chunk,draw->model,part,base,0,0,0,NULL);
    const float origin[]={(float)((double)wx-draw->renderer->anchor_x),base,
                          (float)((double)wz-draw->renderer->anchor_z)};
    for(int i=first;i<draw->gpu->count;i++) {
        SettlementVertex *vertex=draw->vertices+i;
        vertex->surface_flags|=SURFACE_WORKBENCH;
        for(int axis=0;axis<3;axis++) {
            vertex->p[axis]-=origin[axis];
            vertex->origin[axis]=origin[axis];
        }
    }
}

typedef struct {
    const QlcgBuildingModel *model;
    SettlementCuts cuts;
    float base,dx,dz,top_drop;
    int frame,first_window,next_wall_window,next_frame_window,window_index;
    struct WindowCut *window_cut;
} SettlementPartPlacement;

#include "settlement_window_mesh.inc"

static bool append_pane(SettlementChunk *gpu,const SettlementVertex *vertices,int count) {
    if(gpu->pane_count==gpu->pane_capacity) {
        size_t capacity=gpu->pane_capacity?gpu->pane_capacity*2:8;
        if(capacity>INT_MAX/6) return false;
        SettlementPane *panes=realloc(gpu->panes,capacity*sizeof(*panes));
        if(!panes) return false;
        gpu->panes=panes;gpu->pane_capacity=capacity;
    }
    size_t needed=gpu->pane_vertices_count+(size_t)count;
    if(needed>gpu->pane_vertices_capacity) {
        size_t capacity=gpu->pane_vertices_capacity?gpu->pane_vertices_capacity*2:48;
        if(capacity<needed) capacity=needed;
        if(capacity>INT_MAX || capacity>SIZE_MAX/sizeof(*vertices)) return false;
        SettlementVertex *space=realloc(gpu->pane_vertices,capacity*sizeof(*space));
        if(!space) return false;
        gpu->pane_vertices=space;gpu->pane_vertices_capacity=capacity;
    }
    SettlementPane *pane=&gpu->panes[gpu->pane_count++];
    *pane=(SettlementPane){.first=gpu->pane_vertices_count,.count=count};
    memcpy(gpu->pane_vertices+pane->first,vertices,(size_t)count*sizeof(*vertices));
    gpu->pane_vertices_count+=(size_t)count;
    for(int i=0;i<count;i++) for(int a=0;a<3;a++) pane->center[a]+=vertices[i].p[a]/count;
    float radius_squared=0;
    for(int i=0;i<count;i++) {
        float delta[3];
        for(int a=0;a<3;a++) delta[a]=vertices[i].p[a]-pane->center[a];
        radius_squared=fmaxf(radius_squared,qlcg_dot3(delta,delta));
    }
    pane->radius=sqrtf(radius_squared);
    return true;
}

/* 首组双面玻璃是窗芯 */
static void collect_window_pane(SettlementChunk *gpu,SettlementVertex *vertices,int first,
                                const QlcgBuildingModel *model,QlcgSurfaceFinish finish) {
    if((finish&QLCG_FINISH_CUSTOM) || qlcg_surface_material(finish,QLCG_BMAT_GLASS)!=QLCG_BMAT_GLASS) return;
    if(!model->draw_count || model->draws[0].start || model->draws[0].side!=2 ||
       !model->draws[0].polished_glass) return;
    int n=model->geometry->index_count,glass_count=model->draws[0].count;
    if(glass_count<=0 || glass_count>n || glass_count%3) return;
    SettlementVertex *front=vertices+first;
    size_t pane_start=gpu->pane_vertices_count;
    if(!append_pane(gpu,front,glass_count)) return;
    SettlementVertex *pane=gpu->pane_vertices+pane_start;
    uint8_t opacity=has_surface_dye(gpu,finish)?112:34;
    for(int i=0;i<glass_count;i++) {
        pane[i].surface_kind=SURFACE_WINDOW_PANE;
        pane[i].opacity=opacity;
    }
    memmove(front,front+glass_count,(size_t)(n-glass_count)*sizeof(*front));
    int write=n-glass_count,read=n;
    for(int i=0;i<model->draw_count;i++) {
        const QlcgBuildingDraw *draw=model->draws+i;
        if(draw->side!=2) continue;
        int skip=qlcg_clampi(glass_count-draw->start,0,draw->count);
        int keep=draw->count-skip;
        memmove(front+write,front+read+skip,(size_t)keep*sizeof(*front));
        write+=keep;read+=draw->count;
    }
    gpu->count=first+write;
}

static void split_translucent_surfaces(SettlementChunk *gpu,SettlementVertex *vertices) {
    if(!gpu->has_translucent_surfaces) return;
    int opaque=0;
    for(int i=0;i<gpu->count;i+=3) {
        SettlementVertex *triangle=vertices+i;
        if((triangle->surface_kind&SURFACE_KIND_MASK)==SURFACE_CUSTOM_FINISH && triangle->opacity<255 &&
           (!triangle->opacity || append_pane(gpu,triangle,3))) continue;
        if(opaque!=i) memcpy(vertices+opaque,triangle,3*sizeof(*vertices));
        opaque+=3;
    }
    gpu->count=opaque;
}

typedef struct {
    int part,wall[4],pillar[4];
    unsigned posts,replaced;
    QlcgSettlementPart corners[4];
    const QlcgBuildingModel *models[4];
} SettlementFrameMounts;

static const QlcgBuildingAppearance *part_finish(const QlcgSettlementPart *parts,int index,
                                                 const TerrainSettlementPreview *preview) {
    return preview && !preview->roof && preview->part==index?preview->appearance:&parts[index].appearance;
}

static float frame_span(const QlcgBuildingModel *frame,int axis) {
    return (float)(frame->bounds_max[axis]-frame->bounds_min[axis]);
}

static float corner_reach(const QlcgBuildingModel *corner,int axis) {
    return (float)-corner->bounds_min[axis];
}

static float wall_reach(const SettlementFrameMounts *mount,int side,int end) {
    int corner=(side+4-end)&3;
    const QlcgBuildingModel *model=mount->models[corner];
    return model?corner_reach(model,end?2:0):0.f;
}

static void prepare_frame_joins(SettlementFrameMounts *mount,const QlcgSettlementPart *parts,
                                SettlementPartPlacement *placements,size_t *capacity) {
    const QlcgSettlementPart *frame=parts+mount->part;
    const QlcgBuildingModel *frame_model=placements[mount->part].model;
    for(int i=0;i<4;i++) {
        int a=mount->wall[i],b=mount->wall[(i+1)&3];
        unsigned bit=1u<<i;
        if(mount->posts&bit) {
            if(a || b) placements[mount->pillar[i]-1].top_drop=.003f;
            continue;
        }
        if(!a || !b) continue;
        QlcgSettlementPart *corner=mount->corners+i;
        if(!qlcg_lot_wall_corner(frame,parts+a-1,parts+b-1,i,corner) || !qlcg_extra_load(corner->model)) continue;
        const QlcgBuildingModel *model=qlcg_lot_model(corner->model);
        if(!model || !model->geometry || !model->geometry->index_count) continue;
        mount->models[i]=model;
        mount->replaced|=bit;
        *capacity+=3*building_vertices(model);
    }
    mount->replaced|=mount->posts;
    for(int side=0;side<4;side++) {
        int index=mount->wall[side]-1;
        if(index<0) continue;
        SettlementPartPlacement *wall=placements+index;
        float span=frame_span(frame_model,(side&1)?2:0)*frame->scale;
        for(int end=0;end<2;end++) {
            int corner=(side+4-end)&3;
            float sign=end?-1.f:1.f;
            if(mount->models[corner]) {
                float reach=wall_reach(mount,side,end);
                if(wall_reach(mount,side,1-end)>0) reach=fminf(reach,span*.5f);
                wall->cuts.plane[wall->cuts.count++]=(SettlementCut){sign,0,(span*.5f-reach)/parts[index].scale};
            } else if((mount->posts&(1u<<corner)) && mount->wall[(side+(end?3:1))&3]) {
                /* 斜切保留双墙外侧面 */
                wall->cuts.plane[wall->cuts.count++]=(SettlementCut){sign,-1,
                    span*.5f/parts[index].scale-(float)wall->model->bounds_max[2]};
            }
        }
        if(wall->cuts.count) *capacity+=2*building_vertices(wall->model);
    }
}

enum { FRAME_BOX_VERTICES=36 };
static const float frame_face_clearance=.008f;
typedef struct { float low[3],high[3]; } SettlementFrameBox;

static bool frame_box(const LpGeometry *mesh,int first,SettlementFrameBox *box) {
    *box=(SettlementFrameBox){{INFINITY,INFINITY,INFINITY},{-INFINITY,-INFINITY,-INFINITY}};
    for(int i=first;i<first+FRAME_BOX_VERTICES;i++) {
        const float *p=mesh->positions+3*mesh->indices[i];
        for(int a=0;a<3;a++) {box->low[a]=fminf(box->low[a],p[a]);box->high[a]=fmaxf(box->high[a],p[a]);}
    }
    for(int i=first;i<first+FRAME_BOX_VERTICES;i++) {
        const float *p=mesh->positions+3*mesh->indices[i];
        for(int a=0;a<3;a++)
            if(fabsf(p[a]-box->low[a])>.0005f && fabsf(p[a]-box->high[a])>.0005f) return false;
    }
    return true;
}

static int frame_beam_side(const SettlementFrameBox *box,const QlcgBuildingModel *frame) {
    if(box->low[1]<frame->bounds_max[1]-frame_span(frame,1)*.25f) return -1;
    float x=box->high[0]-box->low[0],z=box->high[2]-box->low[2];
    if(x>3*z && x>frame_span(frame,0)*.5f) return box->low[2]>0?0:2;
    if(z>3*x && z>frame_span(frame,2)*.5f) return box->low[0]>0?1:3;
    return -1;
}

static bool replaced_frame_box(const SettlementFrameBox *box,const QlcgBuildingModel *frame,
                               const SettlementFrameMounts *mount,const float posts[4][2],float scale) {
    float width=box->high[0]-box->low[0],depth=box->high[2]-box->low[2];
    if(width>frame_span(frame,0)*.45f || depth>frame_span(frame,2)*.45f) return false;
    float x=(box->high[0]+box->low[0])*.5f,z=(box->high[2]+box->low[2])*.5f;
    if(fabsf(x)<frame_span(frame,0)*.25f || fabsf(z)<frame_span(frame,2)*.25f) return false;
    int corner=x>0?(z>0?0:1):(z>0?3:2);
    if(!(mount->replaced&(1u<<corner))) return false;
    if(mount->posts&(1u<<corner)) {
        /* 裁剪柱脚同时移除凉亭石墩 */
        return fabsf(x-posts[corner][0])<width*.5f+.18f && fabsf(z-posts[corner][1])<depth*.5f+.18f;
    }
    const QlcgBuildingModel *model=mount->models[corner];
    int axis=(corner&1)?2:0;
    float dx=x>0?(float)frame->bounds_max[0]-box->high[0]:box->low[0]-(float)frame->bounds_min[0];
    float dz=z>0?(float)frame->bounds_max[2]-box->high[2]:box->low[2]-(float)frame->bounds_min[2];
    return dx*scale<corner_reach(model,axis) && dz*scale<corner_reach(model,2-axis);
}

static void trim_frame(SettlementChunk *gpu,SettlementVertex *vertices,int first,const QlcgSettlementPart *parts,
                       const SettlementPartPlacement *at,const SettlementFrameMounts *mount) {
    const QlcgSettlementPart *frame=parts+mount->part;
    const QlcgBuildingModel *model=at->model;
    const LpGeometry *mesh=model->geometry;
    if(mesh->index_count%FRAME_BOX_VERTICES || mesh->index_count!=gpu->count-first) return;
    /* 屋架与棚顶均逐个输出盒体 */
    unsigned beams=0;
    for(int i=0;i<mesh->index_count;i+=FRAME_BOX_VERTICES) {
        SettlementFrameBox box;
        if(!frame_box(mesh,i,&box)) continue;
        int side=frame_beam_side(&box,model);
        if(side>=0) beams|=1u<<side;
    }
    float c=cosf(frame->yaw),s=sinf(frame->yaw),posts[4][2]={{0}};
    for(int i=0;i<4;i++) if(mount->pillar[i]) {
        const QlcgSettlementPart *post=parts+mount->pillar[i]-1;
        float x=(post->x-frame->x)/frame->scale,z=(post->z-frame->z)/frame->scale;
        posts[i][0]=c*x+s*z;posts[i][1]=c*z-s*x;
    }
    int out=first;
    for(int i=0;i<mesh->index_count;i+=FRAME_BOX_VERTICES) {
        SettlementFrameBox box;
        int side=-1;
        if(frame_box(mesh,i,&box)) {
            side=frame_beam_side(&box,model);
            if(side<0 && replaced_frame_box(&box,model,mount,posts,frame->scale)) continue;
        }
        if(side<0) {
            memmove(vertices+out,vertices+first+i,FRAME_BOX_VERTICES*sizeof(*vertices));
            out+=FRAME_BOX_VERTICES;
            continue;
        }
        int length=(side&1)?2:0,depth=2-length;
        float outside=side<2?1.f:-1.f;
        float edge=(float)(side<2?model->bounds_max[depth]:-model->bounds_min[depth]);
        if(mount->wall[side]) edge-=frame_face_clearance/frame->scale;
        for(int j=i;j<i+FRAME_BOX_VERTICES;j++) {
            const float *source=mesh->positions+3*mesh->indices[j];
            float point[]={source[0],source[1],source[2]};
            point[depth]=fminf(point[depth]*outside,edge)*outside;
            for(int end=0;end<2;end++) {
                int corner=(side+4-end)&3,adjacent=(side+(end?3:1))&3;
                bool positive=(side==0 || side==3)!=(end!=0);
                float direction=positive?1.f:-1.f;
                if(mount->posts&(1u<<corner)) {
                    point[length]=fminf(point[length]*direction,posts[corner][length/2]*direction)*direction;
                } else if(mount->models[corner] && (beams&(1u<<adjacent))) {
                    float tip=(float)(positive?model->bounds_max[length]:-model->bounds_min[length]);
                    tip-=frame_face_clearance/frame->scale;
                    /* 斜接两根横枋于转角留线 */
                    point[length]=fminf(point[length]*direction,tip-edge+point[depth]*outside)*direction;
                }
            }
            float x=(point[0]-source[0])*frame->scale,z=(point[2]-source[2])*frame->scale;
            float dx=c*x-s*z,dz=s*x+c*z;
            SettlementVertex v=vertices[first+j];
            v.p[0]+=dx;v.p[1]+=at->dx*dx+at->dz*dz;v.p[2]+=dz;
            vertices[out++]=v;
        }
    }
    gpu->count=out;
}

static void append_frame_corners(SettlementChunk *gpu,SettlementVertex *vertices,TerrainRenderer *tr,
                                 const RegionData *chunk,const QlcgSettlementPart *parts,
                                 const SettlementPartPlacement *at,const SettlementFrameMounts *mount,
                                 const TerrainSettlementPreview *preview) {
    const QlcgSettlementPart *frame=parts+mount->part;
    for(int i=0;i<4;i++) {
        const QlcgBuildingModel *model=mount->models[i];
        if(!model) continue;
        int next=(i+1)&3;
        QlcgSettlementPart corner=mount->corners[i];
        corner.appearance=*part_finish(parts,mount->wall[i]-1,preview);
        const QlcgBuildingAppearance *finish=part_finish(parts,mount->wall[next]-1,preview);
        float base=at->base+(corner.x-frame->x)*at->dx+(corner.z-frame->z)*at->dz;
        SettlementCuts cuts={0};
        for(int arm=0;arm<2;arm++) {
            int side=(i+arm)&3,axis=2*arm;
            float half=frame_span(at->model,(side&1)?2:0)*frame->scale*.5f;
            if(wall_reach(mount,side,1-arm)>0 && corner_reach(model,axis)>half)
                cuts.plane[cuts.count++]=(SettlementCut){arm?0.f:-1.f,arm?-1.f:0.f,half};
        }
        append_cut_building(gpu,vertices,tr,chunk,model,corner,base,at->dx,at->dz,&cuts,finish);
    }
}

static void build_chunk(SettlementChunk *gpu,const RegionData *chunk,const MacroWorld *world,const TerritoryFaction *f,
                        const QlcgSettlementChair *auto_chair,const QlcgLot *lot,TerrainRenderer *tr,
                        const TerrainSettlementPreview *preview,const uint8_t *hidden) {
    gpu->count=0;
    gpu->building_count=0;
    free(gpu->lights);gpu->lights=NULL;
    gpu->pane_count=gpu->pane_vertices_count=0;
    gpu->light_count=gpu->fire_count=0;
    gpu->has_plants=gpu->has_translucent_surfaces=false;
    gpu->shadow_hash=0;
    gpu->building_bounds=(TerrainBounds){0};
    gpu->plant_bounds=(TerrainBounds){0};
    gpu->pane_bounds=(TerrainBounds){0};
    gpu->faction=f;
    unsigned benches=gpu->room_only?0:qlcg_chd_workbench_count(world,chunk->center_cx,chunk->center_cz);
    if(!f && !lot && !benches) return;
    qlcg_lot_models_init();
    const QlcgBuildingModel *bench=benches?qlcg_building_model_find(QLCG_WORKBENCH_MODEL):NULL;
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    const QlcgSettlementPart *parts=lot?lot->parts:generated;
    int count=lot?lot->count:qlcg_settlement_layout(f,generated);
    size_t capacity=bench?(size_t)benches*building_vertices(bench):0;
    LpGeometry *chair=&tr->settlements->chair;
    bool has_auto_chair=auto_chair && auto_chair->valid;
    bool has_chair=!gpu->room_only && (has_auto_chair || (lot && lot->has_chair));
    if(has_chair) {
        if(!chair->index_count) build_chair(chair,&tr->settlements->chair_spans,&tr->settlements->chair_span_count);
        capacity+=chair->index_count;
    }
    int frame_capacity=0,frame_count=0,light_capacity=0,window_count=0;
    WindowCut *window_cuts=NULL;
    bool custom=lot && lot->type==LOT_CUSTOM;
    if(custom) for(int i=0;i<count;i++) {
        if(!parts[i].work_left && qlcg_lot_is_room_frame(parts[i].model)) frame_capacity++;
    }
    SettlementFrameMounts *frames=frame_capacity?calloc((size_t)frame_capacity,sizeof(*frames)):NULL;
    SettlementPartPlacement *placement=count?calloc((size_t)count,sizeof(*placement)):NULL;
    if((count && !placement) || (frame_capacity && !frames)) goto finish;
    for(int i=0;i<count;i++) {
        SettlementPartPlacement *at=placement+i;
        at->base=NAN;
        QlcgSettlementPart p;
        if (!qlcg_lot_scene_part(parts,i,&p) || !qlcg_extra_load(p.model)) continue;
        const QlcgBuildingModel *m=qlcg_lot_model(p.model);
        if(!m || !m->geometry || !m->geometry->index_count) continue;
        if(p.parent<0) {
            if(!qlcg_settlement_part_base(chunk,parts+i,&at->base,&at->dx,&at->dz) || !isfinite(at->base)) continue;
        } else {
            const QlcgSettlementPart *host=parts+p.parent;
            const SettlementPartPlacement *parent=placement+p.parent;
            if(!parent->model) continue;
            at->dx=parent->dx;at->dz=parent->dz;
            at->base=parent->base+(p.x-host->x)*at->dx+(p.z-host->z)*at->dz;
            if(!isfinite(at->base)) continue;
            QlcgWindowOpening opening;
            if(custom && (!hidden || !hidden[i]) && (p.flags&QLCG_PART_SURFACE) && qlcg_building_window_opening(p.model,&opening)) {
                at->next_wall_window=parent->first_window;
                placement[p.parent].first_window=i+1;
                if(host->parent>=0 && placement[host->parent].frame) {
                    SettlementPartPlacement *frame=placement+host->parent;
                    at->next_frame_window=frame->first_window;
                    frame->first_window=i+1;
                }
                at->window_index=++window_count;
            }
            if(parent->frame && (!hidden || !hidden[i]) && (unsigned)p.slot<4) {
                SettlementFrameMounts *mount=frames+parent->frame-1;
                const QlcgBuildingItem *item=qlcg_building_item_from_handle(p.model);
                if(item && item->category==QLCG_ITEM_WALL && !(p.flags&QLCG_PART_SURFACE)) mount->wall[p.slot]=i+1;
                if(qlcg_lot_is_pillar(p.model)) {
                    mount->posts|=1u<<p.slot;
                    mount->pillar[p.slot]=i+1;
                }
            }
        }
        if(frame_count<frame_capacity && p.model==parts[i].model && qlcg_lot_is_room_frame(p.model)) {
            frames[frame_count].part=i;
            at->frame=++frame_count;
        }
        at->model=m;
        if(hidden && hidden[i]) continue;
        capacity+=building_vertices(m);
        for(int j=0;j<m->socket_count;j++) {
            if(qlcg_settlement_fire_socket(m->sockets[j].name) || building_lamp(m,&m->sockets[j])) light_capacity++;
            char plant_key[QLCG_LOT_PLANT_ID_BYTES];
            const char *id=qlcg_lot_planting_model(&p,m->sockets+j,j,plant_key);
            if(!id) continue;
            SettlementPlant *plant=settlement_plant(tr->settlements,id);
            if(!plant) goto finish;
            gpu->has_plants=true;
            capacity+=plant_geometry(plant,gpu->season)->index_count;
        }
    }
    if(window_count) {
        window_cuts=calloc((size_t)window_count,sizeof(*window_cuts));
        if(!window_cuts) goto finish;
        for(int i=0;i<count;i++) {
            QlcgWindowOpening opening;
            if(!placement[i].window_index || !qlcg_building_window_opening(parts[i].model,&opening)) continue;
            placement[i].window_cut=window_cuts+placement[i].window_index-1;
            window_cut_planes(placement[i].window_cut,&opening,parts+i,placement+i,tr,chunk);
        }
    }
    for(int i=0;i<frame_count;i++) prepare_frame_joins(frames+i,parts,placement,&capacity);
    if(!capacity || capacity>INT_MAX || capacity>SIZE_MAX/sizeof(SettlementVertex)) goto finish;
    SettlementVertex *vertices=malloc(capacity*sizeof(*vertices));
    if(!vertices) goto finish;
    for(int i=0;i<count;i++) {
        const SettlementPartPlacement *at=placement+i;
        QlcgSettlementPart p;
        if((hidden && hidden[i]) || !at->model || !qlcg_lot_scene_part(parts,i,&p)) continue;
        if(p.model==parts[i].model) p.appearance=*part_finish(parts,i,preview);
        int first=gpu->count;
        if(at->frame) {
            const SettlementFrameMounts *mount=frames+at->frame-1;
            bool walls=mount->wall[0] || mount->wall[1] || mount->wall[2] || mount->wall[3];
            float top_drop=mount->posts && walls?.010f:mount->posts || walls?.006f:0;
            append_building(gpu,vertices,tr,chunk,at->model,p,at->base,at->dx,at->dz,top_drop,NULL);
            if(walls || mount->replaced) {
                trim_frame(gpu,vertices,first,parts,at,mount);
            }
            if(mount->replaced) {
                append_frame_corners(gpu,vertices,tr,chunk,parts,at,mount,preview);
            }
        } else if(at->cuts.count) {
            append_cut_building(gpu,vertices,tr,chunk,at->model,p,at->base,at->dx,at->dz,&at->cuts,NULL);
        } else {
            append_building(gpu,vertices,tr,chunk,at->model,p,at->base,at->dx,at->dz,at->top_drop,NULL);
        }
        if(at->first_window && !cut_mounted_windows(&vertices,&capacity,first,&gpu->count,placement,at->first_window,at->frame!=0)) {
            free(vertices);gpu->count=0;gpu->pane_count=gpu->pane_vertices_count=0;goto finish;
        }
        if(at->window_cut) collect_window_pane(gpu,vertices,first,at->model,p.appearance.slots[QLCG_BMAT_GLASS]);
    }
    if(bench) {
        WorkbenchMeshes meshes={gpu,vertices,tr,chunk,bench};
        qlcg_chd_visit_workbenches(world,chunk->center_cx,chunk->center_cz,append_workbench,&meshes);
    }
    if(has_chair && chair->index_count) {
        QlcgBuildingModel chair_model={.geometry=chair,.material_spans=tr->settlements->chair_spans,
                                       .material_span_count=tr->settlements->chair_span_count};
        QlcgSettlementPart part={.x=has_auto_chair?auto_chair->x:lot->chair_x,.z=has_auto_chair?auto_chair->z:lot->chair_z,
                                 .yaw=-(has_auto_chair?auto_chair->yaw:lot->chair_yaw),.scale=1};
        float base=qlcg_region_height_at(chunk,part.x,part.z);
        if(isfinite(base)) append_building(gpu,vertices,tr,chunk,&chair_model,part,base,0,0,0,NULL);
    }
    split_translucent_surfaces(gpu,vertices);
    gpu->building_count=gpu->count;
    if(light_capacity) gpu->lights=malloc((size_t)light_capacity*sizeof(*gpu->lights));
    for(int i=0;i<count;i++) {
        QlcgSettlementPart p;
        const SettlementPartPlacement at=placement[i];
        if((!hidden || !hidden[i]) && at.model && qlcg_lot_scene_part(parts,i,&p))
            append_sockets(gpu,vertices,tr,chunk,&p,at.base,at.dx,at.dz);
    }
    compute_vertex_bounds_and_hash(vertices,gpu->building_count,&gpu->building_bounds,&gpu->shadow_hash);
    compute_vertex_bounds_and_hash(vertices+gpu->building_count,gpu->count-gpu->building_count,&gpu->plant_bounds,NULL);
    compute_vertex_bounds_and_hash(gpu->pane_vertices,(int)gpu->pane_vertices_count,&gpu->pane_bounds,NULL);
    if(!gpu->vao) {
        setup_settlement_vertex_array(&gpu->vao,&gpu->vbo);
    }
    glBindBuffer(GL_ARRAY_BUFFER,gpu->vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)gpu->count*sizeof(*vertices)),vertices,GL_STATIC_DRAW);
    free(vertices);
finish:
    free(window_cuts);
    free(frames);
    free(placement);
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

static uint64_t settlement_lot_seed(const QlcgLot *lot) {
    if(!lot) return 0;
    uint64_t stamp=1ull+lot->seed+((uint64_t)lot->revision<<32);
    if(lot->type==LOT_PRESET) stamp+=(uint64_t)(unsigned)lot->pack<<32;
    return stamp;
}

static SettlementColors settlement_colors(const MacroWorld *world,const RegionData *chunk,const TerritoryFaction *center) {
    QlcgCivTerritory land;
    const TerritoryFaction *owner=center;
    if(!owner && qlcg_civ_territory_at(world,chunk->center_cx,chunk->center_cz,&land)) owner=land.faction;
    return owner?(SettlementColors){owner->main_color,owner->trim_color,true}:(SettlementColors){0};
}

static bool colors_changed(SettlementColors previous,SettlementColors current) {
    return previous.main!=current.main || previous.trim!=current.trim || previous.owned!=current.owned;
}

bool qlcg_terrain_settlement_needs_refresh(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w) {
    if(!w||!w->opt.artificial_enabled||!reg->stream||!tr->settlements) return false;
    for(int i=0;i<tr->settlements->count;i++) {
        int slot=tr->settlements->slots[i];
        const SettlementChunk *gpu=&tr->settlements->chunks[slot];
        const RegionData *chunk=reg->stream->slots[slot].data;
        if(gpu->world!=w||!chunk||gpu->serial!=reg->stream->slots[slot].serial) continue;
        const QlcgLot *lot=qlcg_lot_scene_at(w,chunk->center_cx,chunk->center_cz);
        QlcgSettlementChair auto_chair={0};
        qlcg_settlement_auto_tea(w,chunk,gpu->faction,&auto_chair);
        if(gpu->lot_seed!=settlement_lot_seed(lot) || gpu->roof_revision!=qlcg_lot_material_world((MacroWorld *)w)->roof_finish_revision ||
            (gpu->uses_faction_color && colors_changed(gpu->colors,settlement_colors(w,chunk,gpu->faction))) ||
            (!tr->build_camera && (gpu->preview_revision || gpu->visibility_revision || gpu->room_only)) ||
            (gpu->has_plants&&gpu->season!=settlement_season(w,chunk,tr))||chair_changed(gpu,&auto_chair))
            return true;
    }
    return false;
}

void qlcg_terrain_settlement_begin(TerrainRenderer *tr) {
    if(!tr->settlements) tr->settlements=calloc(1,sizeof(*tr->settlements));
    if(tr->settlements) tr->settlements->count=0;
}

static void settlement_add(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int slot,
                           const TerrainSettlementPreview *preview) {
    if(!tr->settlements || tr->settlements->count>=QLCG_STREAM_CAP) return;
    RegionStream *st=reg->stream;
    const RegionData *chunk=st->slots[slot].data;
    bool room_only=tr->build_room_cell!=NULL;
    if(room_only && !tr->build_room_cell(chunk->center_cx,chunk->center_cz)) return;
    SettlementChunk *gpu=tr->settlements->chunks+slot;
    int season=settlement_season(w,chunk,tr);
    const TerritoryFaction *f=qlcg_settlement_chunk(w,chunk->center_cx,chunk->center_cz);
    QlcgSettlementChair auto_chair={0};
    if (!room_only) qlcg_settlement_auto_tea(w,chunk,f,&auto_chair);
    const QlcgLot *lot=qlcg_lot_scene_at(w,chunk->center_cx,chunk->center_cz);
    if(preview && !preview->roof && (!lot || preview->cx!=chunk->center_cx || preview->cz!=chunk->center_cz)) preview=NULL;
    const MacroWorld *home=qlcg_lot_material_world((MacroWorld *)w);
    uint32_t version=preview?preview->revision:0;
    uint32_t visibility=0;
    const uint8_t *hidden=lot && tr->build_hidden_parts?
        tr->build_hidden_parts(chunk->center_cx,chunk->center_cz,lot->count,&visibility):NULL;
    uint64_t lot_seed=settlement_lot_seed(lot);
    bool refresh=gpu->world!=w || gpu->serial!=st->slots[slot].serial || gpu->mesh!=chunk->mesh_revision ||
        gpu->territory!=w->territory_revision || gpu->anchor_x!=tr->anchor_x || gpu->anchor_z!=tr->anchor_z ||
        (gpu->has_plants && gpu->season!=season) || chair_changed(gpu,&auto_chair) || gpu->lot_seed!=lot_seed ||
        gpu->preview_revision!=version || gpu->roof_revision!=home->roof_finish_revision ||
        gpu->visibility_revision!=visibility || gpu->room_only!=room_only;
    if(refresh || gpu->uses_faction_color) {
        SettlementColors colors=settlement_colors(w,chunk,f);
        refresh|=colors_changed(gpu->colors,colors);
        gpu->colors=colors;
    }
    if(refresh) {
        int old_building_count=gpu->building_count;
        uint64_t old_shadow_hash=gpu->shadow_hash;
        gpu->season=season;
        gpu->lot_seed=lot_seed;
        gpu->preview_revision=version;
        gpu->visibility_revision=visibility;
        gpu->room_only=room_only;
        gpu->uses_faction_color=false;
        gpu->roof_revision=home->roof_finish_revision;
        gpu->roof_palette=preview && preview->roof?preview->appearance:&home->roof_finishes;
        build_chunk(gpu,chunk,w,f,&auto_chair,lot,tr,preview,hidden);
        gpu->roof_palette=NULL;
        tr->settlements->revision++;
        if(gpu->building_count!=old_building_count || gpu->shadow_hash!=old_shadow_hash)
            tr->settlements->shadow_revision++;
        gpu->has_chair=auto_chair.valid;
        if(auto_chair.valid) {
            gpu->chair_pose[0]=auto_chair.x;gpu->chair_pose[1]=auto_chair.z;gpu->chair_pose[2]=auto_chair.yaw;
        }
        gpu->world=w;gpu->serial=st->slots[slot].serial;gpu->mesh=chunk->mesh_revision;gpu->territory=w->territory_revision;
        gpu->anchor_x=tr->anchor_x;gpu->anchor_z=tr->anchor_z;
    }
    if(gpu->count || gpu->pane_count || f) {
        tr->settlements->slots[tr->settlements->count++]=slot;
    }
}

void qlcg_terrain_settlement_add(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,int slot) {
    settlement_add(tr,reg,w,slot,NULL);
}

void qlcg_terrain_settlement_prepare_editor(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                                           const TerrainSettlementPreview *preview) {
    RegionStream *stream=reg->stream;
    if(!stream || !tr->chunks) return;
    qlcg_terrain_settlement_begin(tr);
    for(int i=0;i<stream->count;i++) {
        int slot=stream->active[i];
        const RegionData *chunk=stream->slots[slot].data;
        if(!chunk || !tr->chunks[slot].terrain_ready) continue;
        if(chunk->flag_count || qlcg_lot_scene_at(world,chunk->center_cx,chunk->center_cz) ||
           qlcg_chd_workbench_count(world,chunk->center_cx,chunk->center_cz))
            settlement_add(tr,reg,world,slot,preview);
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

#include "settlement_glass.inc"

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
    if(!cache->torch.index_count) qlcg_item_torch_build(&cache->torch,&cache->torch_spans,&cache->torch_span_count);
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
    const float base[]={pose.base.x,pose.base.y,pose.base.z};
    const float span[]={pose.tip.x-pose.base.x,pose.tip.y-pose.base.y,pose.tip.z-pose.base.z};
    unsigned span_idx=0;
    int span_end=cache->torch_span_count?(int)qlcg_material_triangles(cache->torch_spans[0])*3:mesh->index_count;
    int mat=cache->torch_span_count?(int)qlcg_material_code(cache->torch_spans[0]):QLCG_BMAT_OTHER;
    QlcgMaterialControls ctrl=qlcg_surface_controls(0,mat,0);
    int tex=qlcg_material_texture(ctrl,mat);
    for(int i=0;i<mesh->index_count;i++) {
        if(i>=span_end && span_idx+1<cache->torch_span_count) {
            span_idx++;
            span_end+=(int)qlcg_material_triangles(cache->torch_spans[span_idx])*3;
            mat=(int)qlcg_material_code(cache->torch_spans[span_idx]);
            ctrl=qlcg_surface_controls(0,mat,0);
            tex=qlcg_material_texture(ctrl,mat);
        }
        unsigned at=mesh->indices[i]*3;
        const float *p=mesh->positions+at;
        SettlementVertex *v=cache->torch_vertices+draw->count++;
        *v=(SettlementVertex){
            .origin={p[0],p[1],p[2]},
            .color={mesh->colors[at],mesh->colors[at+1],mesh->colors[at+2]},
            .response={ctrl.value[QLCG_MCTL_TEXTURE_STRENGTH],ctrl.value[QLCG_MCTL_REFLECTIVITY],
                       ctrl.value[QLCG_MCTL_SMOOTHNESS],ctrl.value[QLCG_MCTL_EMISSION]},
            .material=(uint8_t)(mat+1),
            .opacity=255,
            .surface_kind=(uint8_t)(ctrl.texture_depth<<SURFACE_DEPTH_SHIFT),
            .texture=(uint8_t)tex,
        };
        for(int dim=0;dim<3;dim++) {
            v->p[dim]=base[dim]+p[0]*side[dim]+p[1]*span[dim]+p[2]*cross[dim];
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
    glUniform1i(qlcg_gl_uniform(program,"uBuildingSurfaces"),1);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),0);
    glDrawArrays(GL_TRIANGLES,0,draw.count);
    glUniform1i(qlcg_gl_uniform(program,"uBuildingSurfaces"),0);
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
    if(tr->build_room_cell) return;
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
    if(size<=0 || !qlcg_visual_build_full_color(search->tr,light->x,light->z) || !qlcg_frustum_sphere(search->frustum,light->x,mid,light->z,.64f*size)) return;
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
    if(!tr->build_room_cell) qlcg_cave_visit_torches(world,(float)(tr->anchor_x+frame->camera[0]),(float)(tr->anchor_z+frame->camera[2]),
                                                    120,select_torch_fire,&search);
    if(!tr->build_room_cell && tr->held_torch.active && !tr->held_torch.foreground) {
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

uint32_t qlcg_terrain_settlement_revision(const TerrainRenderer *tr) {
    return tr->settlements?tr->settlements->shadow_revision:0;
}

void qlcg_terrain_settlement_draw(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,const TerrainFrustum *frustum,GLuint program,bool shadows) {
    if(!reg->stream||!tr->settlements||!tr->settlements->count) return;
    GLboolean culling=glIsEnabled(GL_CULL_FACE);
    glEnable(GL_CULL_FACE);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),0);
    glUniform1i(qlcg_gl_uniform(program,"uBuildingSurfaces"),1);
    for(int i=0;i<tr->settlements->count;i++) {
        int slot=tr->settlements->slots[i];
        const SettlementChunk *gpu=current_chunk(tr,reg,w,slot);
        if(!gpu || !gpu->count) continue;
        bool draw_buildings=gpu->building_count>0 && (!frustum || qlcg_frustum_bounds(frustum,&gpu->building_bounds));
        bool draw_plants=!shadows && gpu->count>gpu->building_count && (!frustum || qlcg_frustum_bounds(frustum,&gpu->plant_bounds));
        if(!draw_buildings && !draw_plants) continue;
        glBindVertexArray(gpu->vao);
        if(draw_buildings) glDrawArrays(GL_TRIANGLES,0,gpu->building_count);
        if(draw_plants) {
            glDisable(GL_CULL_FACE);
            glDrawArrays(GL_TRIANGLES,gpu->building_count,gpu->count-gpu->building_count);
            glEnable(GL_CULL_FACE);
        }
    }
    glUniform1i(qlcg_gl_uniform(program,"uBuildingSurfaces"),0);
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
        free(g->lights);free(g->panes);free(g->pane_vertices);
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
    free(tr->settlements->chair_spans);
    qlcg_lp_geometry_free(&tr->settlements->torch);
    free(tr->settlements->torch_spans);
    qlcg_gl_delete_vertex_arrays(1,&tr->settlements->torch_vao);
    qlcg_gl_delete_buffers(1,&tr->settlements->torch_vbo);
    free(tr->settlements->torch_vertices);
    free(tr->settlements->sorted_panes);free(tr->settlements->pane_stream);
    qlcg_gl_delete_vertex_arrays(1,&tr->settlements->glass_vao);
    qlcg_gl_delete_framebuffers(1,&tr->settlements->glass_scene_fbo);
    qlcg_gl_delete_textures(1,&tr->settlements->glass_scene_tex);
    qlcg_gl_delete_buffers(1,&tr->settlements->glass_vbo);
    for(int i=0;i<2;i++) qlcg_gl_delete_program(tr->settlements->fire_programs[i]);
    free(tr->settlements->fires);
    qlcg_lot_models_free();
    free(tr->settlements);tr->settlements=NULL;
}
