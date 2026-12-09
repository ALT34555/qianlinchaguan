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

enum { FITTED_HANDLE_BASE=QLCG_BUILDING_FITTED_BASE };
enum { FIT_STRETCH,FIT_LOW,FIT_HIGH };
#define FITTED_ROOF_FLAG UINT32_C(0x80000000)
#define FITTED_FOUNDATION_FLAG UINT32_C(0x40000000)

typedef struct {
    double src_lo,src_hi,dst_lo,dst_hi;
    double lo_band,hi_band;
} FittedAxis;

typedef struct {
    float size[3];
    uint16_t start,count;
    const QlcgBuildingSocket *socket_data;
    float mount[3];
    const char *window_profile;
    const uint32_t (*colors)[2];
    unsigned color_count;
    const QlcgBuildingMaterialSpan *materials;
    unsigned material_count;
    const QlcgBuildingItem *variant;
    int roof_material;
} FurnitureLayout;
typedef struct { const char *id; uint16_t first,count; } FurnitureFamily;

#include "systems/model/buildings/items/furniture_layouts.inc"
#include "systems/model/buildings/items/laboratory_layouts.inc"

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

static const FurnitureLayout *item_layout(const QlcgBuildingItem *item,unsigned option) {
    if (!option) return NULL;
    const FurnitureFamily *family=furniture_family(item);
    if (family && option<=family->count) return &furniture_layouts[family->first+option-1];
    if (family) option-=family->count;
    for (int i=0;i<COUNT(lab_layout_families);i++)
        if (lab_layout_families[i].handle==item->handle && option<=lab_layout_families[i].count)
            return lab_layouts+lab_layout_families[i].first+option-1;
    return NULL;
}

static unsigned item_layout_option(const QlcgBuildingItem *item,const FurnitureLayout *layout) {
    if(!layout) return 0;
    for(unsigned option=1;item_layout(item,option);option++)
        if(item_layout(item,option)==layout) return option;
    return 0;
}

typedef struct FittedItem {
    QlcgBuildingItem item;
    const FurnitureLayout *layout;
    FittedAxis axis[3];
    LpGeometry mesh;
    const QlcgBuildingItem *base;
    unsigned cm[3];
    uint64_t variant;
    QlcgRoofSpec roof;
    struct FittedItem *mesh_source;
    QlcgBuildingSocket *sockets;
    BuildingCollider *colliders;
    QlcgItemOpening *openings;
    QlcgBuildingMaterialSpan *owned_spans;
    QlcgRoofRun *owned_roof_runs;
    QlcgWindowOpening window;
    QlcgBuildingDraw window_draws[2];
} FittedItem;

static bool fitted_structure(const FittedItem *fit) {
    return fit->cm[1] && (fit->base->category==QLCG_ITEM_WALL || fit->base->category==QLCG_ITEM_PILLAR);
}

static bool fitted_palette_only(const FittedItem *fit) {
    const QlcgBuildingItemKind kind=fit->base->category;
    return fit->layout && fit->layout->colors && !(fit->variant&FITTED_ROOF_FLAG) && !fitted_structure(fit) &&
           !((kind==QLCG_ITEM_ROOF || kind==QLCG_ITEM_WINDOW) && fit->cm[2]);
}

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

static size_t fit_hash(int id,unsigned w,unsigned h,unsigned d,uint64_t variant) {
    uint64_t key=((uint64_t)(unsigned)id<<36)|((uint64_t)w<<24)|((uint64_t)h<<12)|d;
    key^=(uint64_t)variant*UINT64_C(0x9e3779b97f4a7c15);
    key=(key^(key>>30))*UINT64_C(0xbf58476d1ce4e5b9);
    key=(key^(key>>27))*UINT64_C(0x94d049bb133111eb);
    return (size_t)(key^(key>>31));
}

static size_t find_fit_slot(const QlcgBuildingItem *base,unsigned w,unsigned h,unsigned d,uint64_t variant,
                            const unsigned *table,size_t capacity) {
    size_t slot=fit_hash(base->handle,w,h,d,variant)&(capacity-1);
    while(table[slot]) {
        const FittedItem *entry=fitted_items[table[slot]-1];
        if(entry->base==base && entry->cm[0]==w && entry->cm[1]==h && entry->cm[2]==d && entry->variant==variant) break;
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
            index[find_fit_slot(entry->base,cm[0],cm[1],cm[2],entry->variant,index,next)]=(unsigned)i+1;
        }
        free(fitted_index);
        fitted_index=index;
        fitted_index_capacity=next;
    }
    return true;
}

static double apply_axis(const FittedAxis *axis,double value,int mode) {
    double low_delta=axis->dst_lo-axis->src_lo,high_delta=axis->dst_hi-axis->src_hi;
    if(!low_delta && !high_delta) return value;
    if(mode==FIT_LOW) return value+low_delta;
    if(mode==FIT_HIGH) return value+high_delta;
    if(axis->lo_band && value<=axis->src_lo+axis->lo_band) return value+low_delta;
    if(axis->hi_band && value>=axis->src_hi-axis->hi_band) return value+high_delta;
    double source=axis->src_hi-axis->src_lo-axis->lo_band-axis->hi_band;
    double destination=axis->dst_hi-axis->dst_lo-axis->lo_band-axis->hi_band;
    return axis->dst_lo+axis->lo_band+(value-axis->src_lo-axis->lo_band)*(destination/source);
}

static double fitted_coordinate(const FittedItem *fit,unsigned axis,double value) {
    return apply_axis(fit->axis+axis,value,FIT_STRETCH);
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
    const bool raised_bed=base->category==QLCG_ITEM_GARDEN && fit->layout && fit->layout->socket_data;
    if(wall && base->model.bounds_max[0]-base->model.bounds_min[0]<
       base->model.bounds_max[2]-base->model.bounds_min[2]) return false;
    for(unsigned i=0;i<3;i++) {
        FittedAxis *axis=fit->axis+i;
        const double lo=model->bounds_min[i],hi=model->bounds_max[i];
        const double wanted=roof?(i==1?0:fit->cm[i]*.01):fitted_structure(fit)?(i==2?0:fit->cm[i]*.01):
            fit->layout?fit->layout->size[i]:fit->cm[i]*.01;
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
                } else if(raised_bed && i==1) {
                    high_band=.09;
                } else if(!pillar && !fit->layout) {
                    low_band=i==1?0:frame_edge_bands(model,i,false);
                    high_band=frame_edge_bands(model,i,true);
                }
            }
        }
        const double band_limit=fmin(hi-lo,axis->dst_hi-axis->dst_lo)*(raised_bed && i==1?.45:.25);
        axis->lo_band=fmin(low_band,band_limit);
        axis->hi_band=fmin(high_band,band_limit);
        fit->item.model.bounds_min[i]=axis->dst_lo;
        fit->item.model.bounds_max[i]=axis->dst_hi;
        fit->item.model.plot_size[i]=axis->dst_hi-axis->dst_lo;
    }
    if(roof && fit->cm[2]) {
        fit->item.mount_width=(float)fit->cm[0]*.01f;
        fit->item.mount_depth=(float)fit->cm[2]*.01f;
    } else if(fit->layout && fit->layout->mount[0]>0) {
        fit->item.mount_width=fit->layout->mount[0];
        fit->item.mount_height=fit->layout->mount[1];
        fit->item.mount_depth=fit->layout->mount[2];
    } else if(!wall && !fit->layout) {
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
        const QlcgBuildingSocket *sockets=fit->layout->socket_data?fit->layout->socket_data:furniture_sockets;
        model->sockets=fit->layout->count?sockets+fit->layout->start:NULL;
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

static bool roof_metadata(FittedItem *fit) {
    QlcgBuildingItem *item=&fit->item;
    QlcgBuildingModel *m=&item->model;
    item->subtype=item->category==QLCG_ITEM_FRAME?QLCG_ITEM_ROOF_FRAME:
        item->category==QLCG_ITEM_WALL?QLCG_ITEM_GABLE_WALL:QLCG_ITEM_ROOF_TILE;
    m->draws=NULL;m->draw_count=0;m->sockets=NULL;m->socket_count=0;
    m->collider_data=NULL;m->collider_count=0;m->packed_collider_offset=0;
    m->material_spans=NULL;m->material_span_count=0;
    if(item->subtype==QLCG_ITEM_ROOF_TILE) m->material_price=1;
    item->mount_width=item->mount_height=item->mount_depth=0;
    item->openings=NULL;item->opening_count=0;item->wall_runs=NULL;item->wall_run_count=0;
    double anchor[3];
    return qlcg_roof_bounds(&fit->roof,item->subtype,m,anchor);
}

static QlcgFoundationSpec fitted_foundation_spec(const FittedItem *fit) {
    return (QlcgFoundationSpec){(uint16_t)fit->cm[0],(uint16_t)fit->cm[2],(uint16_t)fit->cm[1],(uint16_t)fit->variant};
}

static bool foundation_metadata(FittedItem *fit) {
    QlcgFoundationSpec spec=fitted_foundation_spec(fit);
    QlcgBuildingModel *model=&fit->item.model;
    float hx=spec.width*.005f,hz=spec.depth*.005f,drop=spec.drop*.01f;
    model->bounds_min[0]=-hx;model->bounds_max[0]=hx;
    model->bounds_min[1]=-drop;
    model->bounds_min[2]=-hz;model->bounds_max[2]=hz;
    model->plot_size[0]=2*hx;model->plot_size[1]=drop;model->plot_size[2]=2*hz;
    BuildingCollider boxes[FOUNDATION_BOXES_MAX];
    int count=foundation_boxes(spec,fit->base->handle-FOUNDATION_BASE,boxes);
    size_t bytes=(size_t)count*sizeof(*boxes);
    fit->colliders=malloc(bytes);
    if(!fit->colliders) return false;
    memcpy(fit->colliders,boxes,bytes);
    model->collider_data=fit->colliders;
    model->collider_count=count;
    return true;
}

static int fitted_variant(const QlcgBuildingItem *item,unsigned width_cm,unsigned height_cm,unsigned depth_cm,
                          const FurnitureLayout *layout,const QlcgRoofSpec *roof,FittedItem *mesh_source,unsigned drop) {
    uint64_t variant=roof?FITTED_ROOF_FLAG|roof->eave|((unsigned)roof->shape<<9)|
        ((unsigned)roof->face<<12)|((unsigned)roof->column<<15)|((unsigned)roof->row<<21)|((unsigned)roof->manual<<27):
        drop?FITTED_FOUNDATION_FLAG|drop:0;
    unsigned finish=roof?roof->finish:0;
    if(!roof && layout && item->category==QLCG_ITEM_ROOF) {
        for(unsigned option=1;item_layout(item,option);option++) if(item_layout(item,option)==layout) {
            finish=option;break;
        }
        if(!finish) return -1;
    }
    variant|=(uint64_t)finish<<32;
    lock_fitted();
    if(fitted_index_capacity) {
        size_t slot=find_fit_slot(item,width_cm,height_cm,depth_cm,variant,fitted_index,fitted_index_capacity);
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
        fit->variant=variant;
        fit->mesh_source=mesh_source;
        if(roof) fit->roof=*roof;
        fit->item=layout && layout->variant && !roof?*layout->variant:*item;
        fit->item.model.id=item->model.id;
        fit->item.model.name=item->model.name;
        fit->item.model.geometry=mesh_source?&mesh_source->mesh:&fit->mesh;
        fit->cm[0]=width_cm;fit->cm[1]=height_cm;fit->cm[2]=depth_cm;
        if(!layout && qlcg_building_item_handmade(item)) {
            fit->item.model.material_spans=NULL;
            fit->item.model.material_span_count=0;
        }
        bool valid=true;
        if(layout && layout->variant && !roof) {
            valid=true;
        } else if(!fitted_palette_only(fit)) valid=roof?roof_metadata(fit):drop?foundation_metadata(fit):
            item->category==QLCG_ITEM_WINDOW && depth_cm?fitted_window_metadata(fit):
            is_wall_corner(fit)?fitted_corner_metadata(fit):fitted_axes(fit) && fitted_model_metadata(fit);
        if(valid && layout && layout->colors && !roof && !(item->category==QLCG_ITEM_WINDOW && depth_cm) &&
           !(fitted_structure(fit) && is_wall_corner(fit))) {
            fit->item.model.material_spans=layout->materials;
            fit->item.model.material_span_count=layout->material_count;
        }
        if(valid) {
            handle=fit->item.handle=FITTED_HANDLE_BASE+(int)fitted_count;
            fitted_items[fitted_count++]=fit;
            size_t slot=find_fit_slot(item,width_cm,height_cm,depth_cm,variant,fitted_index,fitted_index_capacity);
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

static int fitted_handle(const QlcgBuildingItem *item,unsigned w,unsigned h,unsigned d,const FurnitureLayout *layout) {
    return fitted_variant(item,w,h,d,layout,NULL,NULL,0);
}

bool qlcg_building_foundation_info(int handle,QlcgFoundationSpec *spec) {
    if((unsigned)(handle-FOUNDATION_BASE)<COUNT(foundations)) {
        if(spec) *spec=default_foundation;
        return true;
    }
    const FittedItem *fit=fitted_at(handle);
    if(!fit || !(fit->variant&FITTED_FOUNDATION_FLAG)) return false;
    if(spec) *spec=fitted_foundation_spec(fit);
    return true;
}

int qlcg_building_foundation_fitted(int handle,QlcgFoundationSpec spec) {
    qlcg_building_item_fit_info(handle,&handle,NULL,NULL,NULL);
    if((unsigned)(handle-FOUNDATION_BASE)>=COUNT(foundations) || !fitted_length(spec.width) ||
       !fitted_length(spec.depth) || spec.width%100 || spec.depth%100 || spec.lift>QLCG_FOUNDATION_MAX_LIFT_CM ||
       spec.drop<10 || spec.drop<spec.lift || spec.drop>12000) return -1;
    return fitted_variant(foundations+(handle-FOUNDATION_BASE),spec.width,spec.lift,spec.depth,NULL,NULL,NULL,spec.drop);
}

bool qlcg_building_roof_info(int handle,QlcgRoofSpec *spec) {
    if((unsigned)(handle-HAND_PILLAR_END)<COUNT(roof_frames)) {
        if(spec) *spec=default_roof(handle);
        return true;
    }
    const FittedItem *fit=fitted_at(handle);
    if(!fit || !(fit->variant&FITTED_ROOF_FLAG)) return false;
    if(spec) *spec=fit->roof;
    return true;
}

static bool complete_tile(const QlcgRoofFace *face,int col,int row) {
    double top=row+1,t=top/face->length;
    return top<=face->length && col>=t*face->top_left &&
        col+1<=face->width+t*(face->top_right-face->width);
}

int qlcg_building_roof_fitted(int style,QlcgRoofSpec s) {
    unsigned finish=qlcg_building_item_roof_finish(style);
    qlcg_building_item_fit_info(style,&style,NULL,NULL,NULL);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(style);
    if(item && item->category==QLCG_ITEM_ROOF) {
        if(!s.finish) s.finish=(uint8_t)finish;
        if(s.finish && !item_layout(item,s.finish)) return -1;
    } else if(s.finish) return -1;
    if(item && item->category==QLCG_ITEM_ROOF && !qlcg_roof_uses_source_mesh(style)) {
        style=qlcg_roof_tile_style(qlcg_roof_tile_material(style));
        item=qlcg_building_item_from_handle(style);
    }
    if(!item || s.shape>ROOF_FLAT || s.face>=ROOF_FACE_COUNT || s.column>=64 || s.row>=64) return -1;
    if(!s.shape) {
        if(item->category!=QLCG_ITEM_ROOF || s.width!=100 || s.depth!=100 ||
           s.height || s.eave || s.face || s.column || s.row || s.manual) return -1;
    } else {
        if(!fitted_length(s.width) || !fitted_length(s.depth) || s.height>(unsigned)3200 || s.height<(s.shape==ROOF_FLAT?10:100) ||
           s.eave>ROOF_EAVE_MAX_CM) return -1;
        if(item->subtype==QLCG_ITEM_ROOF_FRAME) {
            if(default_roof(style).shape!=s.shape || s.manual>3 || s.face || s.column || s.row) return -1;
        } else if(s.manual || (item->category==QLCG_ITEM_WALL?
            s.face<ROOF_END || s.column || s.row:item->category!=QLCG_ITEM_ROOF || s.face>=ROOF_END)) return -1;
    }
    FittedItem *source=NULL;
    if(item->category==QLCG_ITEM_ROOF && s.shape) {
        QlcgRoofFace face;
        if(!qlcg_roof_face(&s,s.face,&face)) return -1;
        int center=(int)floor((face.width-1)*.5);
        if((s.column!=center || s.row) && complete_tile(&face,s.column,s.row) && complete_tile(&face,center,0)) {
            QlcgRoofSpec canonical=s;
            canonical.column=(uint8_t)center;canonical.row=0;
            source=fitted_at(fitted_variant(item,s.width,s.height,s.depth,item_layout(item,s.finish),&canonical,NULL,0));
            if(!source) return -1;
        }
    }
    return fitted_variant(item,s.width,s.height,s.depth,item_layout(item,s.finish),&s,source,0);
}

int qlcg_building_roof_sample(int style) {
    return qlcg_building_roof_fitted(style,(QlcgRoofSpec){.width=100,.depth=100});
}

int qlcg_building_item_fitted(int base,unsigned width_cm,unsigned height_cm,unsigned depth_cm) {
    const FittedItem *previous=fitted_at(base);
    unsigned roof_finish=qlcg_building_item_roof_finish(base);
    if(previous) base=previous->base->handle;
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(base);
    if(!item) return -1;
    switch(item->category) {
    case QLCG_ITEM_TABLE:
    case QLCG_ITEM_SEAT:
    case QLCG_ITEM_GARDEN:
    case QLCG_ITEM_LIGHT:
    case QLCG_ITEM_DECORATING:
    case QLCG_ITEM_RESTING:
    case QLCG_ITEM_PLATFORM:
    case QLCG_ITEM_WORKBENCH:
    case QLCG_ITEM_DOOR: {
        const FurnitureLayout *layout=item_layout(item,width_cm);
        if (!layout || height_cm || depth_cm) return -1;
        if (qlcg_building_item_handmade(item) && !item->model.geometry) qlcg_building_items_init();
        return fitted_handle(item,width_cm,0,0,layout);
    }
    case QLCG_ITEM_WALL:
    case QLCG_ITEM_PILLAR: {
        if(!height_cm && !depth_cm) {
            const FurnitureLayout *layout=item_layout(item,width_cm);
            return layout?fitted_handle(item,width_cm,0,0,layout):-1;
        }
        const bool wall=item->category==QLCG_ITEM_WALL;
        const FurnitureLayout *layout=depth_cm?item_layout(item,depth_cm):previous?previous->layout:NULL;
        if((depth_cm && !layout) || !fitted_length(height_cm) || (wall?
            !fitted_length(width_cm) || (!item->wall_run_count && base!=HAND_PLASTER):width_cm!=0)) return -1;
        return fitted_handle(item,width_cm,height_cm,item_layout_option(item,layout),layout);
    }
    case QLCG_ITEM_FRAME:
        if(item->subtype==QLCG_ITEM_ROOF_FRAME) return -1;
        if(!fitted_length(width_cm) || !fitted_length(depth_cm) || !fitted_length(height_cm)) return -1;
        break;
    case QLCG_ITEM_ROOF:
        if(!height_cm && !depth_cm) {
            const FurnitureLayout *layout=item_layout(item,width_cm);
            return layout?fitted_handle(item,width_cm,0,0,layout):-1;
        }
        if(!fitted_length(width_cm) || height_cm || !fitted_length(depth_cm) ||
           !(item->mount_width>0 && item->mount_depth>0)) return -1;
        return fitted_handle(item,width_cm,0,depth_cm,item_layout(item,roof_finish));
    case QLCG_ITEM_WINDOW: {
        if (!width_cm && previous) width_cm=previous->cm[0];
        const FurnitureLayout *layout=item_layout(item,width_cm);
        if(height_cm || depth_cm>3200 || (width_cm && !layout) || (!depth_cm && !layout)) return -1;
        return fitted_handle(item,width_cm,0,depth_cm,layout);
    }
    default:return -1;
    }
    return fitted_handle(item,width_cm,height_cm,depth_cm,NULL);
}

int qlcg_building_item_next_spec(int handle) {
    const FittedItem *fit=fitted_at(handle);
    const QlcgBuildingItem *item=fit?fit->base:qlcg_building_item_from_handle(handle);
    if (!item || !item_layout(item,1)) return -1;
    if(item->category==QLCG_ITEM_ROOF) {
        unsigned option=qlcg_building_item_roof_finish(handle)+1;
        const FurnitureLayout *layout=item_layout(item,option);
        if(!layout) option=0;
        if(fit && (fit->variant&FITTED_ROOF_FLAG)) {
            QlcgRoofSpec roof=fit->roof;roof.finish=(uint8_t)option;
            return qlcg_building_roof_fitted(item->handle,roof);
        }
        int next=option?fitted_handle(item,option,0,0,layout):item->handle;
        return fit && fit->cm[2]?qlcg_building_item_fitted(next,fit->cm[0],0,fit->cm[2]):next;
    }
    unsigned option=(fit?item_layout_option(item,fit->layout):0)+1;
    const FurnitureLayout *layout=item_layout(item,option);
    if(fit && fitted_structure(fit)) return fitted_handle(item,fit->cm[0],fit->cm[1],layout?option:0,layout);
    if (!layout) return item->handle;
    if (qlcg_building_item_handmade(item) && !item->model.geometry) qlcg_building_items_init();
    return fitted_handle(item,option,0,0,layout);
}

unsigned qlcg_building_item_roof_finish(int handle) {
    const FittedItem *fit=fitted_at(handle);
    return fit && fit->base->category==QLCG_ITEM_ROOF?(unsigned)(fit->variant>>32):0;
}

int qlcg_building_item_wall_corner(int wall_handle,unsigned height_cm) {
    if(!fitted_length(height_cm) || qlcg_building_item_wall_pillar(wall_handle)<0) return -1;
    const FittedItem *fit=fitted_at(wall_handle);
    const QlcgBuildingItem *wall=fit?fit->base:qlcg_building_item_from_handle(wall_handle);
    const FurnitureLayout *layout=fit?fit->layout:NULL;
    return fitted_handle(wall,0,height_cm,item_layout_option(wall,layout),layout);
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
        if((lo[2]>=0 || hi[2]<=0) && run->role!=QLCG_WALL_FOOT && run->role!=QLCG_WALL_TOP) continue;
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
    FittedAxis *body=join->shell+1;
    double lower=fmin(-bottom_gap,height->dst_lo+foot_height-body->dst_lo);
    double upper=fmin(top_overlap,body->dst_hi-(height->dst_hi-top_drop));
    if (fmin(body->src_hi-body->src_lo,body->dst_hi-body->dst_lo)>lower+upper) {
        body->lo_band=fmax(0.,lower);
        body->hi_band=fmax(0.,upper);
    }
    return true;
}

static bool layout_corner_colors(const FurnitureLayout *layout) {
    return layout->color_count && layout->colors[0][0]>=UINT32_C(0x02000000);
}

static void layout_color(const FurnitureLayout *layout,const unsigned char *rgb,unsigned index,unsigned corner,unsigned char *out) {
    uint32_t color=rgb[0]|((uint32_t)rgb[1]<<8)|((uint32_t)rgb[2]<<16);
    const uint32_t vertex=UINT32_C(0x01000000)+index;
    const uint32_t face=UINT32_C(0x02000000)+corner;
    for(unsigned j=0;j<layout->color_count;j++) {
        const uint32_t from=layout->colors[j][0];
        if(color!=from && vertex!=from && face!=from) continue;
        color=layout->colors[j][1];
        break;
    }
    for(unsigned j=0;j<3;j++) out[j]=(unsigned char)(color>>(8*j));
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
    if(source->index_count%3 || !fitted_wall_runs(base,source->index_count)) return false;
    FittedWallJoin join={0};
    if(roles && !fitted_wall_join(fit,source,&join)) return false;
    size_t vertex_count=(size_t)source->index_count;
    LpGeometry mesh={.index_count=source->index_count,.vertex_count=source->index_count,
        .triangle_count=source->index_count/3,
        .group_count=source->group_count,.height=fit->item.model.bounds_max[1]};
    memcpy(mesh.groups,source->groups,sizeof(mesh.groups));
    mesh.min_y=fit->item.model.bounds_min[1];
    mesh.positions=malloc(3*vertex_count*sizeof(*mesh.positions));
    mesh.normals=malloc(3*vertex_count*sizeof(*mesh.normals));
    mesh.colors=malloc(3*vertex_count);
    mesh.indices=malloc(vertex_count*sizeof(*mesh.indices));
    if(!mesh.positions || !mesh.normals || !mesh.colors || !mesh.indices) {
        qlcg_lp_geometry_free(&mesh);
        return false;
    }
    unsigned segment=0;
    const FurnitureLayout *paint=fitted_structure(fit)?fit->layout:NULL;
    for(int i=0;i<source->index_count;i++) {
        while(segment<base->wall_run_count &&
              (unsigned)i>=base->wall_runs[segment].first+base->wall_runs[segment].count) segment++;
        unsigned role=segment<base->wall_run_count && (unsigned)i>=base->wall_runs[segment].first
            ? base->wall_runs[segment].role : QLCG_WALL_SHELL;
        const unsigned old=source->indices[i];
        if(old>=(unsigned)source->vertex_count) {
            qlcg_lp_geometry_free(&mesh);
            return false;
        }
        const size_t out=(size_t)i,in=(size_t)old;
        mesh.indices[i]=(uint32_t)i;
        int modes[]={hor[role],ver[role],FIT_STRETCH};
        const FittedAxis *axes[]={fit->axis,fit->axis+1,fit->axis+2};
        const FittedAxis *junction=role==QLCG_WALL_SHELL?join.shell:role==QLCG_WALL_FOOT?join.foot:NULL;
        for(unsigned a=0;junction && a<2;a++) {
            if(junction[a].src_hi<=junction[a].src_lo || junction[a].dst_hi<=junction[a].dst_lo) continue;
            axes[a]=junction+a;modes[a]=FIT_STRETCH;
        }
        for(unsigned a=0;a<3;a++) {
            mesh.positions[out*3+a]=(float)apply_axis(axes[a],source->positions[in*3+a],modes[a]);
        }
        if(paint && paint->colors) layout_color(paint,source->colors+in*3,old,(unsigned)i,mesh.colors+out*3);
        else memcpy(mesh.colors+out*3,source->colors+in*3,3);
        mesh.radius=fmax(mesh.radius,hypot(mesh.positions[out*3],mesh.positions[out*3+2]));
    }
    for(size_t i=0;i<vertex_count;i+=3) {
        double p[3][3],normal[3];
        for(unsigned corner=0;corner<3;corner++)
            for(unsigned axis=0;axis<3;axis++) p[corner][axis]=mesh.positions[(i+corner)*3+axis];
        qlcg_lp_face_normal(p[0],p[1],p[2],normal);
        for(unsigned corner=0;corner<3;corner++)
            for(unsigned axis=0;axis<3;axis++) mesh.normals[(i+corner)*3+axis]=(float)normal[axis];
    }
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

static void roof_paint(const FurnitureLayout *layout,unsigned char *colors,int count) {
    for(int i=0;i<count;i++) {
        unsigned char *rgb=colors+i*3;
        uint32_t color=rgb[0]|((uint32_t)rgb[1]<<8)|((uint32_t)rgb[2]<<16);
        for(unsigned j=0;j<layout->color_count;j++) if(color==layout->colors[j][0]) {
            color=layout->colors[j][1];break;
        }
        for(unsigned j=0;j<3;j++) rgb[j]=(unsigned char)(color>>(8*j));
    }
}

static bool fitted_roof_mesh(FittedItem *fit) {
    const QlcgBuildingItem *style=fit->base;
    if(fit->item.subtype!=QLCG_ITEM_ROOF_FRAME && !qlcg_extra_load(style->handle)) return false;
    QlcgBuildingItem painted=*style;
    LpGeometry source={0};
    unsigned char *colors=NULL;
    int material=qlcg_roof_tile_material(style->handle);
    if(fit->layout && fit->layout->colors) {
        source=*style->model.geometry;
        size_t size=(size_t)source.vertex_count*3;
        colors=malloc(size);
        if(!colors) return false;
        memcpy(colors,source.colors,size);roof_paint(fit->layout,colors,source.vertex_count);
        source.colors=colors;painted.model.geometry=&source;
        painted.model.material_spans=fit->layout->materials;
        painted.model.material_span_count=fit->layout->material_count;
        if(fit->layout->roof_material) material=fit->layout->roof_material;
        style=&painted;
    }
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    if(qlcg_roof_mesh(&fit->roof,fit->item.subtype,style,&builder,material,
        qlcg_roof_uses_source_mesh(fit->base->handle)) && !builder.failed)
        qlcg_lp_build(&builder.mesh,&fit->mesh);
    qlcg_lp_free(&builder.mesh);
    free(colors);
    if(!fit->mesh.index_count) {free(builder.spans);return false;}
    if(fit->owned_spans) free(builder.spans);
    else {
        fit->owned_spans=builder.spans;
        fit->item.model.material_spans=builder.spans;fit->item.model.material_span_count=builder.count;
    }
    return true;
}

static bool fitted_painted_mesh(FittedItem *fit) {
    if(!qlcg_extra_load(fit->base->handle)) return false;
    const LpGeometry *source=fit->base->model.geometry;
    LpGeometry mesh=*source;
    const bool corners=layout_corner_colors(fit->layout);
    if(corners) mesh.vertex_count=source->index_count;
    const size_t attributes=(size_t)mesh.vertex_count*3;
    mesh.colors=malloc(attributes);
    if(!mesh.colors) return false;
    if(corners) {
        mesh.positions=malloc(attributes*sizeof(*mesh.positions));
        mesh.normals=malloc(attributes*sizeof(*mesh.normals));
        mesh.indices=malloc((size_t)mesh.index_count*sizeof(*mesh.indices));
        mesh.sockets=NULL;mesh.wind_parts=NULL;
        if(!mesh.positions || !mesh.normals || !mesh.indices) {qlcg_lp_geometry_free(&mesh);return false;}
    }
    for(unsigned i=0;i<(unsigned)mesh.vertex_count;i++) {
        const unsigned vertex=corners?source->indices[i]:i;
        if(corners) {
            memcpy(mesh.positions+3*i,source->positions+3*vertex,3*sizeof(float));
            memcpy(mesh.normals+3*i,source->normals+3*vertex,3*sizeof(float));
            mesh.indices[i]=i;
        }
        layout_color(fit->layout,source->colors+3*vertex,vertex,i,mesh.colors+3*i);
    }
    fit->mesh=mesh;
    return true;
}

static bool fitted_roof_finish_runs(FittedItem *fit) {
    unsigned count=fit->mesh.roof_run_count;
    if(!count || !fit->layout || !fit->layout->roof_material || (fit->variant&FITTED_ROOF_FLAG)) return true;
    QlcgRoofRun *runs=realloc(fit->owned_roof_runs,(size_t)count*sizeof(*runs));
    if(!runs) return false;
    const QlcgRoofRun *source=fit->base->model.geometry->roof_runs;
    for(unsigned i=0;i<count;i++)
        runs[i]=QLCG_ROOF_RUN(source[i].first,qlcg_roof_run_count(source+i),fit->layout->roof_material);
    fit->owned_roof_runs=runs;fit->mesh.roof_runs=runs;
    return true;
}

bool qlcg_building_item_load_fitted(int handle) {
    FittedItem *fit=fitted_at(handle);
    if(!fit) return false;
    lock_fitted();
    bool ready=fit->mesh.index_count!=0;
    if(!ready) {
        if(fit->mesh_source) {
            FittedItem *source=fit->mesh_source;
            ready=source->mesh.index_count || fitted_roof_mesh(source);
            if(ready) {
                fit->item.model.material_spans=source->item.model.material_spans;
                fit->item.model.material_span_count=source->item.model.material_span_count;
            }
        } else if(fit->variant&FITTED_ROOF_FLAG) ready=fitted_roof_mesh(fit);
        else if(fit->variant&FITTED_FOUNDATION_FLAG) {
            QlcgFoundationSpec spec=fitted_foundation_spec(fit);
            ready=build_ground_mesh(&fit->item,&fit->mesh,fit->base->handle-FOUNDATION_BASE,&spec);
            fit->owned_spans=(QlcgBuildingMaterialSpan *)fit->item.model.material_spans;
        }
        else if(fit->base->category==QLCG_ITEM_ROOF && fit->cm[2] && fit->layout && fit->layout->colors) {
            ready=qlcg_extra_load(fit->base->handle) && fitted_source_mesh(fit,fit->base->model.geometry);
            if(ready) roof_paint(fit->layout,fit->mesh.colors,fit->mesh.vertex_count);
        }
        else if(fitted_palette_only(fit)) ready=fitted_painted_mesh(fit);
        else if(fit->layout && fit->layout->variant) ready=qlcg_building_item_variant_load(&fit->item);
        else if(fit->base->category==QLCG_ITEM_WINDOW && fit->cm[2]) ready=fitted_window_mesh(fit);
        else if(is_wall_corner(fit)) ready=fitted_corner_mesh(fit);
        else ready=!fit->layout && qlcg_building_item_handmade(fit->base)?fitted_hand_mesh(fit):
            qlcg_extra_load(fit->base->handle) && fitted_source_mesh(fit,fit->base->model.geometry);
    }
    if(ready && fit->base->category==QLCG_ITEM_ROOF) ready=fitted_roof_finish_runs(fit);
    unlock_fitted();
    return ready;
}

static void release_fitted_meshes(void) {
    qlcg_roof_swatches_free();
    for(size_t i=0;i<fitted_count;i++) {
        FittedItem *fit=fitted_items[i];
        if(fitted_palette_only(fit) && !layout_corner_colors(fit->layout)) {
            free(fit->mesh.colors);
            fit->mesh=(LpGeometry){0};
        } else qlcg_lp_geometry_free(&fit->mesh);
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
        free(fit->owned_roof_runs);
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
