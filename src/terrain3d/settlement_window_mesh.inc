/* 窗孔随地块重算并保留框面 */
typedef struct { float point[3],normal[3]; } WindowPlane;
typedef struct WindowCut { WindowPlane planes[6]; } WindowCut;
typedef struct { SettlementVertex *data; size_t count,capacity; } WindowMesh;

static void window_cut_planes(WindowCut *cut,const QlcgWindowOpening *opening,const QlcgSettlementPart *part,
                              const SettlementPartPlacement *at,const TerrainRenderer *tr,const RegionData *chunk) {
    float xy[4][2];
    qlcg_window_outline(opening,xy);
    float c=cosf(part->yaw),s=sinf(part->yaw);
    float ox=(float)((double)chunk->center_x-tr->anchor_x)+part->x;
    float oz=(float)((double)chunk->center_z-tr->anchor_z)+part->z;
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        float u=xy[i][0]*part->scale;
        float nu=xy[j][1]-xy[i][1],nv=xy[i][0]-xy[j][0];
        cut->planes[i]=(WindowPlane){
            {ox+c*u,at->base+part->y+xy[i][1]*part->scale+u*(c*at->dx+s*at->dz),oz+s*u},
            {nu*c-nv*at->dx,nv,nu*s-nv*at->dz}};
    }
    float half_depth=(float)fmax(fabs(at->model->bounds_min[2]),fabs(at->model->bounds_max[2]))*part->scale;
    /* 窗框立柱可超出墙板与线脚 */
    half_depth+=.35f*part->scale;
    for(int i=0;i<2;i++) {
        float sign=i?1.f:-1.f,nx=-s*sign,nz=c*sign;
        cut->planes[4+i]=(WindowPlane){{ox+nx*half_depth,0,oz+nz*half_depth},{nx,0,nz}};
    }
}

static float plane_distance(const WindowPlane *plane,const SettlementVertex *v) {
    return (v->p[0]-plane->point[0])*plane->normal[0]+(v->p[1]-plane->point[1])*plane->normal[1]+
           (v->p[2]-plane->point[2])*plane->normal[2];
}

static bool window_polygon(WindowMesh *mesh,const SettlementVertex *points,int count) {
    if(count<3) return true;
    size_t needed=mesh->count+3u*(count-2);
    if(needed>INT_MAX || needed>SIZE_MAX/sizeof(*points)) return false;
    if(needed>mesh->capacity) {
        size_t cap=mesh->capacity<=INT_MAX/2?(mesh->capacity?2*mesh->capacity:96):needed;
        if(cap<needed || cap>SIZE_MAX/sizeof(*points)) cap=needed;
        SettlementVertex *next=realloc(mesh->data,cap*sizeof(*next));
        if(!next) return false;
        mesh->data=next;mesh->capacity=cap;
    }
    for(int i=1;i+1<count;i++) {
        mesh->data[mesh->count++]=points[0];
        mesh->data[mesh->count++]=points[i];
        mesh->data[mesh->count++]=points[i+1];
    }
    return true;
}

/* 输出棱柱外碎面并舍弃内部 */
static bool subtract_window(WindowMesh *mesh,const SettlementVertex tri[3],const WindowCut *cut,int planes) {
    for(int k=0;k<planes;k++) {
        const WindowPlane *p=cut->planes+k;
        if(plane_distance(p,tri)>=0 && plane_distance(p,tri+1)>=0 && plane_distance(p,tri+2)>=0)
            return window_polygon(mesh,tri,3);
    }
    SettlementVertex inside[10],outside[10],next[10];
    int count=3;
    memcpy(inside,tri,3*sizeof(*tri));
    for(int k=0;k<planes && count>=3;k++) {
        int nin=0,nout=0;
        for(int i=0;i<count;i++) {
            const SettlementVertex *a=inside+i,*b=inside+(i+1)%count;
            float da=plane_distance(cut->planes+k,a),db=plane_distance(cut->planes+k,b);
            if(da<=0) next[nin++]=*a;
            if(da>=0) outside[nout++]=*a;
            if((da>0 && db<0) || (da<0 && db>0)) {
                next[nin++]=outside[nout++]=cut_vertex(a,b,da/(da-db));
            }
        }
        if(!window_polygon(mesh,outside,nout)) return false;
        memcpy(inside,next,nin*sizeof(*inside));
        count=nin;
    }
    return true;
}

static bool cut_mounted_windows(SettlementVertex **vertices,size_t *capacity,int first,int *end,
                                const SettlementPartPlacement *placement,int head,bool frame) {
    WindowMesh scratch[2]={0};
    int pass=0;
    const SettlementVertex *source=*vertices+first;
    size_t count=(size_t)(*end-first),original=count;
    bool ok=true;
    for(int n=head;n && count;) {
        const SettlementPartPlacement *at=placement+n-1;
        WindowMesh *out=&scratch[pass];
        out->count=0;
        for(size_t i=0;i<count;i+=3) if(!subtract_window(out,source+i,at->window_cut,frame?6:4)) {
            ok=false;goto finish;
        }
        source=out->data;count=out->count;pass^=1;
        n=frame?at->next_frame_window:at->next_wall_window;
    }
    if(count>original) {
        size_t extra=count-original;
        if(extra>INT_MAX-*capacity || *capacity+extra>SIZE_MAX/sizeof(**vertices)) {ok=false;goto finish;}
        SettlementVertex *next=realloc(*vertices,(*capacity+extra)*sizeof(*next));
        if(!next) {ok=false;goto finish;}
        *vertices=next;*capacity+=extra;
    }
    if(count) memcpy(*vertices+first,source,count*sizeof(**vertices));
    *end=first+(int)count;
finish:
    free(scratch[0].data);free(scratch[1].data);
    return ok;
}
