#ifdef _WIN32
#include <windows.h>
static SRWLOCK fitted_lock=SRWLOCK_INIT;
static void lock_fitted(void) { AcquireSRWLockExclusive(&fitted_lock); }
static void unlock_fitted(void) { ReleaseSRWLockExclusive(&fitted_lock); }
#else
#include <pthread.h>
static pthread_mutex_t fitted_lock=PTHREAD_MUTEX_INITIALIZER;
static void lock_fitted(void) { pthread_mutex_lock(&fitted_lock); }
static void unlock_fitted(void) { pthread_mutex_unlock(&fitted_lock); }
#endif

enum { FITTED_HANDLE_BASE=UINT16_MAX+1 };
enum { FIT_STRETCH,FIT_LOW,FIT_HIGH };

typedef struct {
    double src_lo,src_hi,dst_lo,dst_hi;
    double lo_band,hi_band;
} FittedAxis;

typedef struct { float size[3]; uint16_t start,count; } FurnitureLayout;
typedef struct { const char *id; uint16_t first,count; } FurnitureFamily;

#include "furniture_layouts.inc"

static const FurnitureFamily *furniture_family(const QlcgBuildingItem *item) {
    if (item->category!=QLCG_ITEM_TABLE && item->category!=QLCG_ITEM_SEAT && item->category!=QLCG_ITEM_GARDEN) return NULL;
    size_t lo=0,hi=COUNT(furniture_families);
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        int order=strcmp(item->model.id,furniture_families[mid].id);
        if (!order) return &furniture_families[mid];
        if (order<0) hi=mid;
        else lo=mid+1;
    }
    return NULL;
}

typedef struct {
    QlcgBuildingItem item;
    const FurnitureLayout *layout;
    FittedAxis axis[3];
    LpGeometry mesh;
    const QlcgBuildingItem *base;
    unsigned cm[3];
    QlcgBuildingSocket *sockets;
    BuildingCollider *colliders;
    QlcgItemOpening *openings;
    QlcgBuildingMaterialSpan *owned_spans;
    QlcgWindowOpening window;
    QlcgBuildingDraw window_draws[2];
} FittedItem;

static FittedItem **fitted_items;
static size_t fitted_count,fitted_capacity;
static unsigned *fitted_index;
static size_t fitted_index_capacity;

static FittedItem *fitted_at(int handle) {
    if(handle<FITTED_HANDLE_BASE) return NULL;
    unsigned index=(unsigned)(handle-FITTED_HANDLE_BASE);
    lock_fitted();
    FittedItem *fit=index<fitted_count?fitted_items[index]:NULL;
    unlock_fitted();
    return fit;
}

bool qlcg_building_item_fit_info(int handle,int *base,unsigned *width_cm,unsigned *height_cm,unsigned *depth_cm) {
    const FittedItem *fit=fitted_at(handle);
    if(!fit) return false;
    if(base) *base=fit->base->handle;
    if(width_cm) *width_cm=fit->cm[0];
    if(height_cm) *height_cm=fit->cm[1];
    if(depth_cm) *depth_cm=fit->cm[2];
    return true;
}

static bool fitted_length(unsigned cm) { return cm>=100 && cm<=3200; }

static size_t fit_hash(int id,unsigned w,unsigned h,unsigned d) {
    uint64_t key=((uint64_t)(unsigned)id<<36)|((uint64_t)w<<24)|((uint64_t)h<<12)|d;
    key=(key^(key>>30))*UINT64_C(0xbf58476d1ce4e5b9);
    key=(key^(key>>27))*UINT64_C(0x94d049bb133111eb);
    return (size_t)(key^(key>>31));
}

static size_t find_fit_slot(const QlcgBuildingItem *base,unsigned w,unsigned h,unsigned d,
                            const unsigned *table,size_t capacity) {
    size_t slot=fit_hash(base->handle,w,h,d)&(capacity-1);
    while(table[slot]) {
        const FittedItem *entry=fitted_items[table[slot]-1];
        if(entry->base==base && entry->cm[0]==w && entry->cm[1]==h && entry->cm[2]==d) break;
        slot=(slot+1)&(capacity-1);
    }
    return slot;
}

static bool reserve_fitted(void) {
    if(fitted_count>(size_t)INT_MAX-FITTED_HANDLE_BASE) return false;
    if(fitted_count==fitted_capacity) {
        size_t next=fitted_capacity?fitted_capacity*2:64;
        if(next>SIZE_MAX/sizeof(*fitted_items)) return false;
        FittedItem **items=realloc(fitted_items,next*sizeof(*items));
        if(!items) return false;
        fitted_items=items;
        fitted_capacity=next;
    }
    if(fitted_count+1>fitted_index_capacity-fitted_index_capacity/4) {
        size_t next=fitted_index_capacity?fitted_index_capacity*2:128;
        unsigned *index=calloc(next,sizeof(*index));
        if(!index) return false;
        for(size_t i=0;i<fitted_count;i++) {
            const FittedItem *entry=fitted_items[i];
            const unsigned *cm=entry->cm;
            index[find_fit_slot(entry->base,cm[0],cm[1],cm[2],index,next)]=(unsigned)i+1;
        }
        free(fitted_index);
        fitted_index=index;
        fitted_index_capacity=next;
    }
    return true;
}

static double apply_axis(const FittedAxis *axis,double value,int mode,double *scale) {
    *scale=1;
    double low_delta=axis->dst_lo-axis->src_lo,high_delta=axis->dst_hi-axis->src_hi;
    if(!low_delta && !high_delta) return value;
    if(mode==FIT_LOW) return value+low_delta;
    if(mode==FIT_HIGH) return value+high_delta;
    if(axis->lo_band && value<=axis->src_lo+axis->lo_band) return value+low_delta;
    if(axis->hi_band && value>=axis->src_hi-axis->hi_band) return value+high_delta;
    double source=axis->src_hi-axis->src_lo-axis->lo_band-axis->hi_band;
    double destination=axis->dst_hi-axis->dst_lo-axis->lo_band-axis->hi_band;
    *scale=destination/source;
    return axis->dst_lo+axis->lo_band+(value-axis->src_lo-axis->lo_band)*(*scale);
}

static double fitted_coordinate(const FittedItem *fit,unsigned axis,double value) {
    double unused;
    return apply_axis(fit->axis+axis,value,FIT_STRETCH,&unused);
}

static double frame_edge_bands(const QlcgBuildingModel *model,unsigned axis,bool high) {
    const double edge=high?model->bounds_max[axis]:model->bounds_min[axis];
    double band=0;
    for(int i=0;i<model->collider_count;i++) {
        BuildingCollider box;
        if(!qlcg_building_stored_collider(model,i,&box)) continue;
        const double center=axis==0?box.x:axis==2?box.z:(box.bottom+box.top)*.5;
        const double radius=axis==0?box.half_x:axis==2?box.half_z:(box.top-box.bottom)*.5;
        if(radius<.009 || radius>.28 || fabs(center+(high?radius:-radius)-edge)>.08) continue;
        band=fmax(band,fabs(center+(high?-radius:radius)-edge));
    }
    return band?band:.16;
}

static bool fitted_axes(FittedItem *fit) {
    const QlcgBuildingItem *base=fit->base;
    QlcgBuildingModel *model=&fit->item.model;
    bool wall=base->category==QLCG_ITEM_WALL,roof=base->category==QLCG_ITEM_ROOF;
    bool pillar=base->category==QLCG_ITEM_PILLAR;
    if(wall && base->model.bounds_max[0]-base->model.bounds_min[0]<
       base->model.bounds_max[2]-base->model.bounds_min[2]) return false;
    for(unsigned i=0;i<3;i++) {
        FittedAxis *axis=fit->axis+i;
        const double lo=model->bounds_min[i],hi=model->bounds_max[i],wanted=fit->layout?fit->layout->size[i]:fit->cm[i]*.01;
        double low_band=0,high_band=0;
        axis->src_lo=axis->dst_lo=lo;
        axis->src_hi=axis->dst_hi=hi;
        if(wanted>0) {
            if(hi-lo<.005) return false;
            if(roof) {
                const double mount=i==0?base->mount_width:base->mount_depth;
                if(!(mount>0) || hi-lo+wanted-mount<.005) return false;
                axis->dst_lo=lo-(wanted-mount)*.5;
                axis->dst_hi=hi+(wanted-mount)*.5;
            } else {
                axis->dst_lo=i==1?0:-wanted*.5;
                axis->dst_hi=i==1?wanted:wanted*.5;
                if(wall) {
                    low_band=i==1?.26:.16;
                    high_band=i==1?.18:.16;
                } else if(!pillar && !fit->layout) {
                    low_band=i==1?0:frame_edge_bands(model,i,false);
                    high_band=frame_edge_bands(model,i,true);
                }
            }
        }
        const double band_limit=fmin(hi-lo,axis->dst_hi-axis->dst_lo)*.25;
        axis->lo_band=fmin(low_band,band_limit);
        axis->hi_band=fmin(high_band,band_limit);
        fit->item.model.bounds_min[i]=axis->dst_lo;
        fit->item.model.bounds_max[i]=axis->dst_hi;
        fit->item.model.plot_size[i]=axis->dst_hi-axis->dst_lo;
    }
    if(!wall && !fit->layout) {
        fit->item.mount_width=(float)fit->cm[0]*.01f;
        fit->item.mount_depth=(float)fit->cm[2]*.01f;
    }
    return true;
}

static BuildingCollider fitted_box(double x0,double x1,double y0,double y1,double z0,double z1,bool rounded) {
    return (BuildingCollider){(float)((x0+x1)*.5),(float)((z0+z1)*.5),(float)((x1-x0)*.5),
        (float)((z1-z0)*.5),(float)y0,(float)y1,rounded};
}

static void fitted_colliders(FittedItem *fit,const QlcgBuildingModel *original) {
    int count=0;
    for(int i=0;i<original->collider_count;i++) {
        BuildingCollider box;
        if(!qlcg_building_stored_collider(original,i,&box)) continue;
        double lo[]={box.x-box.half_x,box.bottom,box.z-box.half_z};
        double hi[]={box.x+box.half_x,box.top,box.z+box.half_z};
        for(unsigned a=0;a<3;a++) {
            lo[a]=fitted_coordinate(fit,a,fmax(lo[a],original->bounds_min[a]));
            hi[a]=fitted_coordinate(fit,a,fmin(hi[a],original->bounds_max[a]));
        }
        if(lo[0]>=hi[0] || lo[1]>=hi[1] || lo[2]>=hi[2]) continue;
        fit->colliders[count++]=fitted_box(lo[0],hi[0],lo[1],hi[1],lo[2],hi[2],box.rounded);
    }
    fit->item.model.collider_count=count;
}

static bool fitted_model_metadata(FittedItem *fit) {
    QlcgBuildingModel *model=&fit->item.model;
    const QlcgBuildingModel *original=&fit->base->model;
    bool roof_socket=false;
    for(int i=0;i<original->socket_count;i++) if(!strcmp(original->sockets[i].name,"socket_roof")) roof_socket=true;
    int count=original->socket_count+(fit->item.category==QLCG_ITEM_FRAME && !roof_socket);
    if(fit->layout) {
        model->sockets=fit->layout->count?furniture_sockets+fit->layout->start:NULL;
        model->socket_count=fit->layout->count;
    } else if(count) {
        fit->sockets=calloc((size_t)count,sizeof(*fit->sockets));
        if(!fit->sockets) return false;
        for(int i=0;i<original->socket_count;i++) {
            fit->sockets[i]=original->sockets[i];
            for(unsigned a=0;a<3;a++)
                fit->sockets[i].position[a]=fitted_coordinate(fit,a,original->sockets[i].position[a]);
        }
        if(count>original->socket_count) fit->sockets[count-1]=(QlcgBuildingSocket){
            .name="socket_roof",.position={0,model->bounds_max[1],0},.quaternion={0,0,0,1}};
        model->sockets=fit->sockets;
        model->socket_count=count;
    }
    if(fit->item.opening_count) {
        count=fit->item.opening_count;
        fit->openings=malloc((size_t)count*sizeof(*fit->openings));
        if(!fit->openings) return false;
        for(int i=0;i<count;i++) {
            QlcgItemOpening opening=fit->item.openings[i];
            if(opening.socket_index<0 || opening.socket_index>=original->socket_count) return false;
            const float *point=original->sockets[opening.socket_index].position;
            const double w=opening.width*.5,h=opening.height*.5;
            opening.width=(float)(fitted_coordinate(fit,0,point[0]+w)-fitted_coordinate(fit,0,point[0]-w));
            opening.height=(float)(fitted_coordinate(fit,1,point[1]+h)-fitted_coordinate(fit,1,point[1]-h));
            fit->openings[i]=opening;
        }
        fit->item.openings=fit->openings;
    }
    bool plaster=fit->base->handle==HAND_PLASTER;
    count=plaster?5:original->collider_count;
    if(!count) return true;
    fit->colliders=calloc((size_t)count,sizeof(*fit->colliders));
    if(!fit->colliders) return false;
    if(plaster) {
        const double w=model->bounds_max[0],h=model->bounds_max[1];
        fit->colliders[0]=fitted_box(-w,w,0,h-.17,-.17,.17,false);
        fit->colliders[1]=fitted_box(-w,w,0,.26,-.20,.20,false);
        fit->colliders[2]=fitted_box(-w,w,h-.17,h,-.26,.26,false);
        fit->colliders[3]=fitted_box(-w+.008,-w+.172,0,h,-.21,.21,false);
        fit->colliders[4]=fitted_box(w-.172,w-.008,0,h,-.21,.21,false);
    } else fitted_colliders(fit,original);
    model->collider_data=fit->colliders;
    if(plaster) model->collider_count=count;
    model->packed_collider_offset=0;
    return true;
}

static bool is_wall_corner(const FittedItem *fit) {
    return fit->base->category==QLCG_ITEM_WALL && !fit->cm[0];
}

static bool fitted_corner_metadata(FittedItem *fit) {
    const QlcgBuildingModel *wall=&fit->base->model;
    double reach=fmax(.30,wall->bounds_max[2]-wall->bounds_min[2]+.02),height=fit->cm[1]*.01;
    fit->item=(QlcgBuildingItem){.category=QLCG_ITEM_PILLAR,.model={
        .id=wall->id,.name=wall->name,.unit_id=wall->unit_id,.kind=QLCG_BUILDING_ITEM,
        .geometry=&fit->mesh,.plot_size={reach,height,reach},.bounds_min={-reach,0,-reach},
        .bounds_max={0,height,0},.pack=wall->pack}};
    return true;
}

#include "windows/fitted_windows.inc"

static int fitted_handle(const QlcgBuildingItem *item,unsigned width_cm,unsigned height_cm,unsigned depth_cm,const FurnitureLayout *layout) {
    lock_fitted();
    if(fitted_index_capacity) {
        size_t slot=find_fit_slot(item,width_cm,height_cm,depth_cm,fitted_index,fitted_index_capacity);
        if(fitted_index[slot]) {
            int handle=fitted_items[fitted_index[slot]-1]->item.handle;
            unlock_fitted();
            return handle;
        }
    }
    int handle=-1;
    FittedItem *fit=reserve_fitted()?calloc(1,sizeof(*fit)):NULL;
    if(fit) {
        fit->base=item;
        fit->layout=layout;
        fit->item=*item;
        fit->item.model.geometry=&fit->mesh;
        fit->cm[0]=width_cm;fit->cm[1]=height_cm;fit->cm[2]=depth_cm;
        if(!layout && qlcg_building_item_handmade(item)) {
            fit->item.model.material_spans=NULL;
            fit->item.model.material_span_count=0;
        }
        bool valid=item->category==QLCG_ITEM_WINDOW?fitted_window_metadata(fit):
            is_wall_corner(fit)?fitted_corner_metadata(fit):fitted_axes(fit) && fitted_model_metadata(fit);
        if(valid) {
            handle=fit->item.handle=FITTED_HANDLE_BASE+(int)fitted_count;
            fitted_items[fitted_count++]=fit;
            size_t slot=find_fit_slot(item,width_cm,height_cm,depth_cm,fitted_index,fitted_index_capacity);
            fitted_index[slot]=(unsigned)fitted_count;
        } else {
            free(fit->openings);
            free(fit->colliders);
            free(fit->sockets);
            free(fit);
        }
    }
    unlock_fitted();
    return handle;
}

int qlcg_building_item_fitted(int base,unsigned width_cm,unsigned height_cm,unsigned depth_cm) {
    qlcg_building_item_fit_info(base,&base,NULL,NULL,NULL);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(base);
    if(!item) return -1;
    switch(item->category) {
    case QLCG_ITEM_TABLE:
    case QLCG_ITEM_SEAT:
    case QLCG_ITEM_GARDEN: {
        const FurnitureFamily *family=furniture_family(item);
        if (!family || !width_cm || width_cm>family->count || height_cm || depth_cm) return -1;
        if (qlcg_building_item_handmade(item) && !item->model.geometry) qlcg_building_items_init();
        return fitted_handle(item,width_cm,0,0,&furniture_layouts[family->first+width_cm-1]);
    }
    case QLCG_ITEM_WALL:
        if(!fitted_length(width_cm) || depth_cm || !fitted_length(height_cm) ||
           (!item->wall_run_count && base!=HAND_PLASTER)) return -1;
        break;
    case QLCG_ITEM_FRAME:
        if(!fitted_length(width_cm) || !fitted_length(depth_cm) || !fitted_length(height_cm)) return -1;
        break;
    case QLCG_ITEM_ROOF:
        if(!fitted_length(width_cm) || height_cm || !fitted_length(depth_cm) ||
           !(item->mount_width>0 && item->mount_depth>0)) return -1;
        break;
    case QLCG_ITEM_PILLAR:
        if(width_cm || depth_cm || !fitted_length(height_cm)) return -1;
        break;
    case QLCG_ITEM_WINDOW:
        if(width_cm || height_cm || !depth_cm || depth_cm>3200) return -1;
        break;
    default:return -1;
    }
    return fitted_handle(item,width_cm,height_cm,depth_cm,NULL);
}

int qlcg_building_item_next_spec(int handle) {
    const FittedItem *fit=fitted_at(handle);
    const QlcgBuildingItem *item=fit?fit->base:qlcg_building_item_from_handle(handle);
    const FurnitureFamily *family=item?furniture_family(item):NULL;
    if (!family) return -1;
    unsigned option=fit?fit->cm[0]+1:1;
    if (option>family->count) return item->handle;
    if (qlcg_building_item_handmade(item) && !item->model.geometry) qlcg_building_items_init();
    return fitted_handle(item,option,0,0,&furniture_layouts[family->first+option-1]);
}

int qlcg_building_item_wall_corner(int wall_handle,unsigned height_cm) {
    if(!fitted_length(height_cm) || qlcg_building_item_wall_pillar(wall_handle)<0) return -1;
    qlcg_building_item_fit_info(wall_handle,&wall_handle,NULL,NULL,NULL);
    return fitted_handle(qlcg_building_item_from_handle(wall_handle),0,height_cm,0,NULL);
}

static bool fitted_wall_runs(const QlcgBuildingItem *base,int indices) {
    unsigned end=0;
    if(base->wall_run_count && !base->wall_runs) return false;
    for(unsigned i=0;i<base->wall_run_count;i++) {
        const QlcgAdaptiveWallRun *run=base->wall_runs+i;
        if(run->role>=QLCG_WALL_ROLE_COUNT || run->first<end || run->first>(unsigned)indices ||
           !run->count || run->count>(unsigned)indices-run->first || run->first%3 || run->count%3) return false;
        end=run->first+run->count;
    }
    return true;
}

typedef struct {FittedAxis shell[2],foot[2];} FittedWallJoin;

static bool fitted_wall_join(const FittedItem *fit,const LpGeometry *source,FittedWallJoin *join) {
    const FittedAxis *width=fit->axis;
    const FittedAxis *height=fit->axis+1;
    const QlcgBuildingItem *base=fit->base;
    double shell_lo=INFINITY,shell_hi=-INFINITY;
    double shell_left=INFINITY,shell_right=-INFINITY;
    double foot_left=INFINITY,foot_right=-INFINITY;
    double post_left=width->src_lo,post_right=width->src_hi;
    double foot_hi=height->src_lo,foot_cap=height->src_lo,top_lo=height->src_hi;
    for(unsigned i=0;i<base->wall_run_count;i++) {
        const QlcgAdaptiveWallRun *run=base->wall_runs+i;
        if(run->role>QLCG_WALL_RIGHT) continue;
        double lo[]={INFINITY,INFINITY,INFINITY},hi[]={-INFINITY,-INFINITY,-INFINITY};
        for(unsigned j=run->first;j<run->first+run->count;j++) {
            unsigned vertex=source->indices[j];
            if(vertex>=(unsigned)source->vertex_count) return false;
            const float *p=source->positions+3*(size_t)vertex;
            for(unsigned a=0;a<3;a++) {lo[a]=fmin(lo[a],p[a]);hi[a]=fmax(hi[a],p[a]);}
        }
        if(lo[2]>=0 || hi[2]<=0) continue;
        if(run->role==QLCG_WALL_LEFT) {post_left=fmax(post_left,hi[0]);continue;}
        if(run->role==QLCG_WALL_RIGHT) {post_right=fmin(post_right,lo[0]);continue;}
        if(lo[0]>=0 || hi[0]<=0) continue;
        if(run->role==QLCG_WALL_SHELL) {
            shell_lo=fmin(shell_lo,lo[1]);shell_hi=fmax(shell_hi,hi[1]);
            shell_left=fmin(shell_left,lo[0]);shell_right=fmax(shell_right,hi[0]);
        } else if(run->role==QLCG_WALL_TOP) {
            top_lo=fmin(top_lo,lo[1]);
        } else {
            foot_left=fmin(foot_left,lo[0]);foot_right=fmax(foot_right,hi[0]);
            if(hi[1]>foot_hi) {foot_hi=hi[1];foot_cap=lo[1];}
        }
    }
    if(shell_hi-shell_lo<.005) return true;
    const double left_delta=width->dst_lo-width->src_lo,right_delta=width->dst_hi-width->src_hi;
    join->shell[0]=(FittedAxis){.src_lo=shell_left,.src_hi=shell_right,
        .dst_lo=fmax(width->dst_lo,fmin(shell_left,post_left)+left_delta),
        .dst_hi=fmin(width->dst_hi,fmax(shell_right,post_right)+right_delta)};
    if(foot_right-foot_left>.005) {
        join->foot[0]=(FittedAxis){.src_lo=foot_left,.src_hi=foot_right,
            .dst_lo=fmax(width->dst_lo,fmin(foot_left,post_left)+left_delta),
            .dst_hi=fmin(width->dst_hi,fmax(foot_right,post_right)+right_delta)};
    }
    const double top_drop=height->src_hi-top_lo;
    const double foot_rise=foot_hi-height->src_lo;
    const double available=height->dst_hi-height->dst_lo;
    const double foot_limit=fmax(available-top_drop-.15,available*.5);
    double foot_height=fmin(foot_rise,foot_limit);
    if(foot_height<foot_rise) {
        join->foot[1]=(FittedAxis){.src_lo=height->src_lo,.src_hi=foot_hi,
            .dst_lo=height->dst_lo,.dst_hi=height->dst_lo+foot_height,
            .hi_band=fmin(foot_hi-foot_cap,foot_height*.25)};
    }
    // 芯面贴合实际饰边
    const double bottom_gap=fmin(0.,shell_lo-foot_hi);
    const double top_overlap=fmax(0.,shell_hi-top_lo);
    join->shell[1]=(FittedAxis){.src_lo=shell_lo,.src_hi=shell_hi,
        .dst_lo=fmax(height->dst_lo,height->dst_lo+foot_height+bottom_gap-
                     (shell_lo>foot_hi?.002:0)),
        .dst_hi=fmin(height->dst_hi,height->dst_hi-top_drop+top_overlap+
                     (shell_hi<top_lo?.002:0))};
    return true;
}

static bool fitted_source_mesh(FittedItem *fit,const LpGeometry *source) {
    static const uint8_t hor[QLCG_WALL_ROLE_COUNT]={
        [QLCG_WALL_LEFT]=FIT_LOW,[QLCG_WALL_TOP_LEFT]=FIT_LOW,[QLCG_WALL_FOOT_LEFT]=FIT_LOW,
        [QLCG_WALL_RIGHT]=FIT_HIGH,[QLCG_WALL_TOP_RIGHT]=FIT_HIGH,[QLCG_WALL_FOOT_RIGHT]=FIT_HIGH};
    static const uint8_t ver[QLCG_WALL_ROLE_COUNT]={
        [QLCG_WALL_FOOT]=FIT_LOW,[QLCG_WALL_FOOT_LEFT]=FIT_LOW,[QLCG_WALL_FOOT_RIGHT]=FIT_LOW,
        [QLCG_WALL_TOP]=FIT_HIGH,[QLCG_WALL_TOP_LEFT]=FIT_HIGH,[QLCG_WALL_TOP_RIGHT]=FIT_HIGH};
    const QlcgBuildingItem *base=fit->base;
    bool roles=base->wall_run_count!=0;
    if(!fitted_wall_runs(base,source->index_count)) return false;
    FittedWallJoin join={0};
    if(roles && !fitted_wall_join(fit,source,&join)) return false;
    size_t keys=(size_t)source->vertex_count*(roles?QLCG_WALL_ROLE_COUNT:1);
    size_t max_vertices=keys<(size_t)source->index_count?keys:(size_t)source->index_count;
    uint32_t *mapped=calloc(keys,sizeof(*mapped));
    LpGeometry mesh={.index_count=source->index_count,.triangle_count=source->triangle_count,
        .group_count=source->group_count,.height=fit->item.model.bounds_max[1]};
    memcpy(mesh.groups,source->groups,sizeof(mesh.groups));
    mesh.min_y=fit->item.model.bounds_min[1];
    mesh.positions=malloc(3*max_vertices*sizeof(*mesh.positions));
    mesh.normals=malloc(3*max_vertices*sizeof(*mesh.normals));
    mesh.colors=malloc(3*max_vertices);
    mesh.indices=malloc((size_t)source->index_count*sizeof(*mesh.indices));
    if(!mapped || !mesh.positions || !mesh.normals || !mesh.colors || !mesh.indices) {
        free(mapped);
        qlcg_lp_geometry_free(&mesh);
        return false;
    }
    unsigned segment=0;
    for(int i=0;i<source->index_count;i++) {
        while(segment<base->wall_run_count &&
              (unsigned)i>=base->wall_runs[segment].first+base->wall_runs[segment].count) segment++;
        unsigned role=segment<base->wall_run_count && (unsigned)i>=base->wall_runs[segment].first
            ? base->wall_runs[segment].role : QLCG_WALL_SHELL;
        const unsigned old=source->indices[i];
        if(old>=(unsigned)source->vertex_count) {
            free(mapped);
            qlcg_lp_geometry_free(&mesh);
            return false;
        }
        const size_t key=(size_t)role*source->vertex_count+old;
        if(mapped[key]) {mesh.indices[i]=mapped[key]-1;continue;}
        const size_t out=(size_t)mesh.vertex_count++,in=(size_t)old;
        mapped[key]=(uint32_t)out+1;
        mesh.indices[i]=(uint32_t)out;
        int modes[]={hor[role],ver[role],FIT_STRETCH};
        const FittedAxis *axes[]={fit->axis,fit->axis+1,fit->axis+2};
        const FittedAxis *junction=role==QLCG_WALL_SHELL?join.shell:role==QLCG_WALL_FOOT?join.foot:NULL;
        for(unsigned a=0;junction && a<2;a++) {
            if(junction[a].src_hi<=junction[a].src_lo || junction[a].dst_hi<=junction[a].dst_lo) continue;
            axes[a]=junction+a;modes[a]=FIT_STRETCH;
        }
        double normal[3];
        for(unsigned a=0;a<3;a++) {
            double scale;
            mesh.positions[out*3+a]=(float)apply_axis(axes[a],source->positions[in*3+a],modes[a],&scale);
            normal[a]=source->normals[in*3+a]/scale;
            mesh.colors[out*3+a]=source->colors[in*3+a];
        }
        double length=hypot(hypot(normal[0],normal[1]),normal[2]);
        if(length<1e-9) length=1;
        for(unsigned a=0;a<3;a++) mesh.normals[out*3+a]=(float)(normal[a]/length);
        mesh.radius=fmax(mesh.radius,hypot(mesh.positions[out*3],mesh.positions[out*3+2]));
    }
    free(mapped);
    fit->mesh=mesh;
    return true;
}

static bool fitted_hand_mesh(FittedItem *fit) {
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    if(fit->base->category==QLCG_ITEM_PILLAR)
        pillar_mesh(&builder,fit->base->handle-HAND_PILLAR_DARK_TIMBER,fit->cm[1]*.01);
    else qlcg_item_fitted_wall(&builder,fit->cm[0]*.01,fit->cm[1]*.01);
    if(!builder.failed) qlcg_lp_build(&builder.mesh,&fit->mesh);
    qlcg_lp_free(&builder.mesh);
    if(!fit->mesh.index_count) {free(builder.spans);return false;}
    if(fit->owned_spans) free(builder.spans);
    else {
        fit->owned_spans=builder.spans;
        fit->item.model.material_spans=builder.spans;
        fit->item.model.material_span_count=builder.count;
    }
    return true;
}

#include "pillars/wall_corners.inc"

bool qlcg_building_item_load_fitted(int handle) {
    FittedItem *fit=fitted_at(handle);
    if(!fit) return false;
    lock_fitted();
    bool ready=fit->mesh.index_count!=0;
    if(!ready) {
        if(fit->base->category==QLCG_ITEM_WINDOW) ready=fitted_window_mesh(fit);
        else if(is_wall_corner(fit)) ready=fitted_corner_mesh(fit);
        else ready=!fit->layout && qlcg_building_item_handmade(fit->base)?fitted_hand_mesh(fit):
            qlcg_extra_load(fit->base->handle) && fitted_source_mesh(fit,fit->base->model.geometry);
    }
    unlock_fitted();
    return ready;
}

static void release_fitted_meshes(void) {
    for(size_t i=0;i<fitted_count;i++) {
        FittedItem *fit=fitted_items[i];
        qlcg_lp_geometry_free(&fit->mesh);
    }
}

static void fitted_meshes_free(void) {
    lock_fitted();
    release_fitted_meshes();
    unlock_fitted();
}

void qlcg_building_item_fit_clear(void) {
    lock_fitted();
    release_fitted_meshes();
    for(size_t i=0;i<fitted_count;i++) {
        FittedItem *fit=fitted_items[i];
        free(fit->owned_spans);
        free(fit->colliders);
        free(fit->openings);
        free(fit->sockets);
        free(fit);
    }
    free(fitted_items);
    free(fitted_index);
    fitted_items=NULL;fitted_index=NULL;
    fitted_count=fitted_capacity=fitted_index_capacity=0;
    unlock_fitted();
}
