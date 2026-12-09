#include "cave_works_internal.h"
#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "core/math_util.h"
#include "systems/world/surface/surface_stream.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/settlement/world_settlement.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { PROBE_CHUNKS = 4 };
typedef struct {
    const MacroWorld *world;
    const RegionData *region;
    RegionData chunks[PROBE_CHUNKS];
    int count;
} CaveProbe;

static void probe_close(CaveProbe *probe) {
    for(int i=0;i<probe->count;i++) qlcg_chunk_caves_free(probe->chunks[i].caves);
}

static const RegionData *probe_chunk(CaveProbe *probe,int cx,int cz) {
    double x=(cx+.5)*CHUNK_SIZE,z=(cz+.5)*CHUNK_SIZE;
    if(probe->region) {
        const RegionData *loaded=qlcg_region_chunk_at(probe->region,
            (float)(x-probe->region->center_x),(float)(z-probe->region->center_z),NULL,NULL);
        if(loaded && loaded->center_cx==cx && loaded->center_cz==cz && loaded->heights) return loaded;
    }
    for(int i=0;i<probe->count;i++)
        if(probe->chunks[i].center_cx==cx && probe->chunks[i].center_cz==cz) return &probe->chunks[i];
    if(probe->count==PROBE_CHUNKS) return NULL;
    RegionData *chunk=&probe->chunks[probe->count++];
    *chunk=(RegionData){.center_x=x,.center_z=z,.center_cx=cx,.center_cz=cz};
    chunk->caves=qlcg_chunk_caves_build(probe->world,chunk,NULL);
    return chunk;
}

static float probe_ground(const CaveProbe *probe,const RegionData *chunk,float x,float z) {
    if(chunk->heights) return qlcg_region_height_at(chunk,x-chunk->center_x,z-chunk->center_z);
    double lx,lz;
    const MacroWorld *owner=qlcg_infinite_resolve(probe->world,x,z,&lx,&lz);
    if(!owner || !owner->height) return NAN;
    float h;
    qlcg_cave_sample_ground(probe->world,x,z,&h,NULL);
    return h;
}

static float probe_air(CaveProbe *probe,float x,float y,float z,bool *inside,float *sky) {
    if(inside) *inside=false;
    if(sky) *sky=1;
    const RegionData *chunk=probe_chunk(probe,(int)floorf(x/CHUNK_SIZE),(int)floorf(z/CHUNK_SIZE));
    if(!chunk) return NAN;
    float ground=probe_ground(probe,chunk,x,z);
    if(!isfinite(ground)) return NAN;
    float cavity=qlcg_cave_cavity_at(chunk,x-chunk->center_x,y,z-chunk->center_z,sky);
    if(inside) *inside=y<ground-.15f && cavity>-.25f;
    return fmaxf(y-ground,cavity);
}

static double torch_dx(const MacroWorld *w,double dx) {
    return qlcg_world_dx_d(w,dx);
}

bool qlcg_cave_torch_valid(const CaveTorch *torch) {
    int nx=torch->nx,ny=torch->ny,nz=torch->nz;
    int norm=nx*nx+ny*ny+nz*nz;
    return fabsf(torch->x)<=1e8f && fabsf(torch->z)<=1e8f &&
        torch->y>=QLCG_WORLD_MIN_Y && torch->y<=QLCG_WORLD_MAX_Y &&
        nx>=-127 && ny>=-127 && nz>=-127 && norm>=125*125 && norm<=129*129 && !torch->kind;
}

void qlcg_cave_torch_pose(const CaveTorch *torch,float x,float y,float z,CaveTorchPose *out) {
    float nx=torch->nx,ny=torch->ny,nz=torch->nz;
    qlcg_vec3_norm(&nx,&ny,&nz);
    float ax=nx,ay=.55f+.35f*ny,az=nz;
    if(ny>=.65f) {ax=0;ay=1;az=0;}
    if(ny<=-.65f) { ax=nx;ay=ny;az=nz; }
    qlcg_vec3_norm(&ax,&ay,&az);
    CavePoint base={x-.06f*nx,y-.06f*ny,z-.06f*nz};
    CavePoint tip={base.x+.88f*ax,base.y+.88f*ay,base.z+.88f*az};
    CavePoint flame={tip.x,tip.y-.035f,tip.z};
    float height=.48f;
    *out=(CaveTorchPose){.base=base,.tip=tip,.axis={ax,ay,az},.normal={nx,ny,nz},
        .flame_base=flame,.flame_center={flame.x,flame.y+.32f*height,flame.z},.flame_height=height};
}

typedef void (*TorchPlaneVisitor)(const MacroWorld *owner,double off_x,double off_z,void *context);
static void visit_planes(const MacroWorld *w,float x,float z,float radius,TorchPlaneVisitor visit,void *context) {
    if(!qlcg_world_flat(w)) {
        visit(w,0,0,context);
        return;
    }
    if(w->columns<=0) return;
    double cell=(double)w->circumference/w->columns,period=w->circumference+cell;
    if(!(period>0)) return;
    double extent=radius+cell*.5;
    double x0=floor((x-extent)/period+.5),x1=floor((x+extent)/period+.5);
    double z0=floor((z-extent)/period+.5),z1=floor((z+extent)/period+.5);
    size_t count=w->planes?w->planes->count:1;
    if((x1-x0+1)*(z1-z0+1)>count) {
        for(size_t i=0;i<count;i++) {
            const MacroWorld *owner=w->planes?w->planes->items[i]:w;
            double ix=(double)owner->opt.plane_x-w->opt.plane_x;
            double iz=(double)owner->opt.plane_z-w->opt.plane_z;
            if(ix>=x0 && ix<=x1 && iz>=z0 && iz<=z1) visit(owner,ix*period,iz*period,context);
        }
        return;
    }
    for(double iz=z0;iz<=z1;iz++) for(double ix=x0;ix<=x1;ix++) {
        double px=ix+w->opt.plane_x,pz=iz+w->opt.plane_z;
        if(px<INT32_MIN || px>INT32_MAX || pz<INT32_MIN || pz>INT32_MAX) continue;
        const MacroWorld *owner=qlcg_infinite_find(w,(int32_t)px,(int32_t)pz);
        if(owner) visit(owner,ix*period,iz*period,context);
    }
}

typedef struct { float x,z,radius2; QlcgCaveTorchVisitor visit; void *context; } TorchVisit;
static void visit_plane_torches(const MacroWorld *owner,double off_x,double off_z,void *context) {
    const CaveWorks *works=owner->cave_works;
    if(!works) return;
    const TorchVisit *query=context;
    for(int i=0;i<works->torch_count;i++) {
        const CaveTorch *torch=&works->torches[i];
        float dx=(float)torch_dx(owner,torch->x+off_x-query->x);
        float dz=(float)(torch->z+off_z-query->z);
        if(dx*dx+dz*dz<=query->radius2)
            query->visit(torch,query->x+dx,torch->y,query->z+dz,query->context);
    }
}

void qlcg_cave_visit_torches(const MacroWorld *w,float x,float z,float radius,
                            QlcgCaveTorchVisitor visit,void *context) {
    if(!w || !visit || !isfinite(x) || !isfinite(z) || !(radius>=0) || !isfinite(radius)) return;
    TorchVisit query={x,z,radius*radius,visit,context};
    visit_planes(w,x,z,radius,visit_plane_torches,&query);
}

typedef struct { float x,y,z,best2; CaveTorch *torch; CaveWorks *works; } TorchNearest;
static void nearest_plane_torch(const MacroWorld *owner,double off_x,double off_z,void *context) {
    CaveWorks *works=owner->cave_works;
    if(!works) return;
    TorchNearest *query=context;
    for(int i=0;i<works->torch_count;i++) {
        CaveTorch *torch=&works->torches[i];
        float dx=(float)torch_dx(owner,torch->x+off_x-query->x),dy=torch->y-query->y;
        float dz=(float)(torch->z+off_z-query->z),d2=dx*dx+dy*dy+dz*dz;
        if(d2>=query->best2) continue;
        query->best2=d2;
        query->torch=torch;
        query->works=works;
    }
}

bool qlcg_cave_torch_add_at(MacroWorld *w,const RegionData *reg,float x,float y,float z,
                           float nx,float ny,float nz) {
    float normal=hypotf(hypotf(nx,ny),nz);
    if(!w || !isfinite(normal) || normal<1e-4f || fabsf(x)>1e8f || fabsf(z)>1e8f) return false;
    double lx,lz;
    MacroWorld *owner=qlcg_infinite_resolve(w,x,z,&lx,&lz);
    if(!owner || !isfinite(y) || !(owner->circumference>0)) return false;
    nx/=normal;ny/=normal;nz/=normal;
    CaveTorch torch={(float)qlcg_cave_wrap_x(owner,lx),y,(float)lz,
        (int8_t)lroundf(nx*127),(int8_t)lroundf(ny*127),(int8_t)lroundf(nz*127),0};
    if(!qlcg_cave_torch_valid(&torch)) return false;
    TorchNearest nearest={.x=x,.y=y,.z=z,.best2=1.5f*1.5f};
    visit_planes(w,x,z,1.5f,nearest_plane_torch,&nearest);
    if(nearest.torch) return false;
    CaveProbe probe={.world=w,.region=reg};
    bool inside;
    float front=probe_air(&probe,x+.45f*nx,y+.45f*ny,z+.45f*nz,&inside,NULL);
    float back=probe_air(&probe,x-.45f*nx,y-.45f*ny,z-.45f*nz,NULL,NULL);
    probe_close(&probe);
    if(!inside || !(front>.05f) || !(back<-.05f)) return false;
    CaveWorks *works=owner->cave_works;
    if(!works) works=calloc(1,sizeof(*works));
    if(!works) return false;
    if(works->torch_count>=CAVE_TORCH_LIMIT ||
       !qlcg_cave_reserve((void **)&works->torches,&works->torch_cap,works->torch_count+1,sizeof(torch))) {
        if(!owner->cave_works) free(works);
        return false;
    }
    works->torches[works->torch_count++]=torch;
    owner->cave_works=works;
    return true;
}

bool qlcg_cave_torch_add(MacroWorld *w,float x,float y,float z,float nx,float ny,float nz) {
    return qlcg_cave_torch_add_at(w,NULL,x,y,z,nx,ny,nz);
}

bool qlcg_cave_torch_remove_near(MacroWorld *w,float x,float y,float z,float radius) {
    if(!w || fabsf(x)>1e8f || fabsf(z)>1e8f || !isfinite(x) || !isfinite(y) || !isfinite(z) ||
       !(radius>0) || !isfinite(radius)) return false;
    TorchNearest nearest={.x=x,.y=y,.z=z,.best2=radius*radius};
    visit_planes(w,x,z,radius,nearest_plane_torch,&nearest);
    if(!nearest.torch) return false;
    *nearest.torch=nearest.works->torches[--nearest.works->torch_count];
    return true;
}

bool qlcg_settlement_fire_socket(const char *name) {
    return !strncmp(name,"socket_fire",11) && (name[11]=='\0' || name[11]=='_');
}

float qlcg_settlement_wick_height(const char *name) {
    static const char prefix[]="socket_fire_wick_";
    if(strncmp(name,prefix,sizeof(prefix)-1)) return 0;
    const char *size=name+sizeof(prefix)-1;
    if(*size<'1' || *size>'9') return 0;
    char *end;
    long mm=strtol(size,&end,10);
    return (!*end || *end=='_') ? (float)mm*.001f : 0;
}

float qlcg_settlement_flame_height(const char *unit_id) {
    if(strstr(unit_id,"campfire")) return 1.02f;
    if(strstr(unit_id,"roadside_tea")) return .40f;
    if(strstr(unit_id,"hearth")) return .56f;
    return .54f;
}

typedef struct { CaveProbe *probe; float x,y,z,best2; } CaveWarmth;
static void consider_heat(CaveWarmth *heat,float x,float y,float z) {
    float dx=x-heat->x,dy=y-heat->y,dz=z-heat->z,d2=dx*dx+dy*dy+dz*dz;
    if(d2>=heat->best2) return;
    int steps=(int)ceilf(sqrtf(d2)*4.0f);
    for(int i=1;i<=steps;i++) {
        float t=(float)i/steps;
        if(!(probe_air(heat->probe,heat->x+t*dx,heat->y+t*dy,heat->z+t*dz,NULL,NULL)>-.03f))
            return;
    }
    heat->best2=d2;
}

static void torch_heat(const CaveTorch *torch,float x,float y,float z,void *context) {
    CaveTorchPose pose;
    qlcg_cave_torch_pose(torch,x,y,z,&pose);
    consider_heat(context,pose.flame_center.x,pose.flame_center.y,pose.flame_center.z);
}

static void settlement_heat(CaveWarmth *heat,int cx,int cz) {
    const MacroWorld *w=heat->probe->world;
    const QlcgLot *lot=qlcg_lot_scene_at(w,cx,cz);
    const TerritoryFaction *f=qlcg_settlement_chunk(w,cx,cz);
    if(!lot && !f) return;
    const RegionData *chunk=probe_chunk(heat->probe,cx,cz);
    if(!chunk) return;
    QlcgSettlementPart generated[QLCG_SETTLEMENT_PARTS];
    const QlcgSettlementPart *parts=lot?lot->parts:generated;
    int count=lot?lot->count:qlcg_settlement_layout(f,generated);
    qlcg_lot_models_init();
    for(int i=0;i<count;i++) {
        QlcgSettlementPart part;
        if(!qlcg_lot_scene_part(parts,i,&part)) continue;
        const QlcgBuildingModel *model=qlcg_lot_model(part.model);
        if(!model || !model->socket_count) continue;
        QlcgSettlementPart root=part;
        for(int j=i;root.parent>=0 && root.parent<j;) {
            j=root.parent;
            if(!qlcg_lot_scene_part(parts,j,&root)) break;
        }
        if(root.parent>=0) continue;
        float base,dx=0,dz=0;
        if(chunk->heights || (root.flags&QLCG_PART_ANCHOR)) {
            if(!qlcg_settlement_part_base(chunk,&root,&base,&dx,&dz)) continue;
        } else {
            float x=chunk->center_x+root.x,z=chunk->center_z+root.z;
            base=probe_ground(heat->probe,chunk,x,z);
            if(!(root.flags&QLCG_PART_FLAT)) {
                dx=(probe_ground(heat->probe,chunk,x+3,z)-probe_ground(heat->probe,chunk,x-3,z))/6;
                dz=(probe_ground(heat->probe,chunk,x,z+3)-probe_ground(heat->probe,chunk,x,z-3))/6;
            }
        }
        if(!isfinite(base) || !isfinite(dx) || !isfinite(dz)) continue;
        base+=(part.x-root.x)*dx+(part.z-root.z)*dz;
        float c=cosf(part.yaw),s=sinf(part.yaw);
        for(int j=0;j<model->socket_count;j++) {
            const QlcgBuildingSocket *socket=&model->sockets[j];
            if(!qlcg_settlement_fire_socket(socket->name)) continue;
            float x=(socket->position[0]*c-socket->position[2]*s)*part.scale;
            float z=(socket->position[0]*s+socket->position[2]*c)*part.scale;
            float y=base+part.y+socket->position[1]*part.scale+x*dx+z*dz;
            float wick=qlcg_settlement_wick_height(socket->name);
            y+=part.scale*(wick>0?.32f*wick:.07f*qlcg_settlement_flame_height(model->unit_id));
            consider_heat(heat,chunk->center_x+part.x+x,y,chunk->center_z+part.z+z);
        }
    }
}

float qlcg_cave_ambient_temperature(const RegionData *reg,const MacroWorld *w,
                                    float x,float y,float z,float surface_temp,bool *sheltered) {
    if(sheltered) *sheltered=false;
    if(!w || !isfinite(x) || !isfinite(y) || !isfinite(z)) return surface_temp;
    float sky=1;
    bool inside=false;
    if(reg) {
        inside=qlcg_cave_environment(reg,x,y,z,&sky);
        x+=reg->center_x;
        z+=reg->center_z;
        if(!inside) return surface_temp;
    }
    double lx,lz;
    const MacroWorld *owner=qlcg_infinite_resolve(w,x,z,&lx,&lz);
    if(!owner || (!reg && (!owner->height ||
       (!(owner->opt.cave_generation && owner->cave_geology) && !owner->cave_works)))) return surface_temp;
    CaveProbe probe={.world=w,.region=reg};
    if(!reg) {
        float ground;
        qlcg_cave_sample_ground(w,x,z,&ground,NULL);
        if(!(y<ground-.15f)) return surface_temp;
        probe_air(&probe,x,y,z,&inside,&sky);
    }
    if(!inside) {
        probe_close(&probe);
        return surface_temp;
    }
    if(sheltered) *sheltered=sky<.35f;
    int cell=qlcg_world_cell_at_wxz(owner,(float)lx,(float)lz);
    float mean=owner->temperature && cell>=0 && cell<owner->cell_count?owner->temperature[cell]:15;
    if(!isfinite(mean)) mean=15;
    float deep=qlcg_clampf(mean*.45f+8.5f,8,18);
    float ambient=qlcg_lerpf(deep,surface_temp,qlcg_smoothf(.05f,.85f,sky));
    CaveWarmth heat={&probe,x,y,z,36};
    qlcg_cave_visit_torches(w,x,z,7,torch_heat,&heat);
    if(w->opt.artificial_enabled)
        for(int cz=(int)floorf((z-6)/CHUNK_SIZE);cz<=(int)floorf((z+6)/CHUNK_SIZE);cz++)
            for(int cx=(int)floorf((x-6)/CHUNK_SIZE);cx<=(int)floorf((x+6)/CHUNK_SIZE);cx++)
                settlement_heat(&heat,cx,cz);
    probe_close(&probe);
    return ambient+10*(1-heat.best2/36);
}
