enum { WALL_SECTION_MAX = 256 };
typedef struct { double y, depth; } WallSectionPoint;
typedef struct { WallSectionPoint a,b; LpRgb color; } WallSectionEdge;

static double section_turn(WallSectionPoint a,WallSectionPoint b,WallSectionPoint c) {
    return (b.y-a.y)*(c.depth-a.depth)-(b.depth-a.depth)*(c.y-a.y);
}

static int section_point_compare(const void *a,const void *b) {
    const WallSectionPoint *p=a,*q=b;
    if(p->y!=q->y) return p->y<q->y?-1:1;
    return (p->depth>q->depth)-(p->depth<q->depth);
}

static int section_hull(WallSectionPoint *points,int count,WallSectionPoint *hull) {
    if(count<3) return 0;
    qsort(points,(size_t)count,sizeof(*points),section_point_compare);
    int used=0;
    for(int i=0;i<count;i++) {
        while(used>=2 && section_turn(hull[used-2],hull[used-1],points[i])<=1e-10) used--;
        hull[used++]=points[i];
    }
    int lower=used;
    for(int i=count-2;i>=0;i--) {
        while(used>lower && section_turn(hull[used-2],hull[used-1],points[i])<=1e-10) used--;
        hull[used++]=points[i];
    }
    return used-1;
}

static bool section_overlaps(WallSectionPoint a,WallSectionPoint b,WallSectionEdge edge) {
    if(fabs(section_turn(a,b,edge.a))>1e-8 || fabs(section_turn(a,b,edge.b))>1e-8) return false;
    const double mid_y=(a.y+b.y)*.5,mid_depth=(a.depth+b.depth)*.5;
    return mid_y>=fmin(edge.a.y,edge.b.y)-1e-6 && mid_y<=fmax(edge.a.y,edge.b.y)+1e-6 &&
        mid_depth>=fmin(edge.a.depth,edge.b.depth)-1e-6 && mid_depth<=fmax(edge.a.depth,edge.b.depth)+1e-6;
}

static void section_color(QlcgItemBuilder *builder,int first,LpRgb color) {
    for(int i=first;i<builder->mesh.count;i++) {
        builder->mesh.faces[i].col[0]=(unsigned char)color.r;
        builder->mesh.faces[i].col[1]=(unsigned char)color.g;
        builder->mesh.faces[i].col[2]=(unsigned char)color.b;
    }
}

static void corner_sweep(QlcgItemBuilder *builder,const WallSectionPoint *hull,int count,
                         const WallSectionEdge *edges,int edge_count,double reach,QlcgBuildingMaterial material) {
    double along_x[WALL_SECTION_MAX][3],along_z[WALL_SECTION_MAX][3],miter[WALL_SECTION_MAX][3];
    for(int i=0;i<count;i++) {
        double d=hull[i].depth,y=hull[i].y;
        along_x[i][0]=-reach;along_x[i][1]=y;along_x[i][2]=d;
        along_z[i][0]=d;along_z[i][1]=y;along_z[i][2]=-reach;
        miter[i][0]=d;miter[i][1]=y;miter[i][2]=d;
    }
    for(int i=0;i<count;i++) {
        int j=(i+1)%count;
        LpRgb color=edges[0].color;
        for(int n=0;n<edge_count;n++) {
            if(section_overlaps(hull[i],hull[j],edges[n])) {
                color=edges[n].color;
                break;
            }
        }
        int first=builder->mesh.count;
        qlcg_item_quad(builder,along_x[i],along_x[j],miter[j],miter[i],material,color);
        qlcg_item_quad(builder,along_z[i],miter[i],miter[j],along_z[j],material,color);
        section_color(builder,first,color);
    }
    int first=builder->mesh.count;
    for(int i=1;i<count-1;i++) {
        qlcg_item_triangle(builder,along_x[0],along_x[i+1],along_x[i],material,edges[0].color);
        qlcg_item_triangle(builder,along_z[0],along_z[i],along_z[i+1],material,edges[0].color);
    }
    section_color(builder,first,edges[0].color);
}

static QlcgBuildingMaterial section_material(const QlcgBuildingModel *model,unsigned triangle) {
    for(unsigned i=0;i<model->material_span_count;i++) {
        unsigned count=qlcg_material_triangles(model->material_spans[i]);
        if(triangle<count) return qlcg_material_code(model->material_spans[i]);
        triangle-=count;
    }
    return QLCG_BMAT_OTHER;
}

/* 墙板横截面沿两臂延伸收于角缝 */
static void corner_sweep_wall_run(QlcgItemBuilder *builder,const FittedItem *wall,
                                   unsigned first,unsigned end,double reach) {
    WallSectionPoint points[WALL_SECTION_MAX],hull[WALL_SECTION_MAX*2];
    WallSectionEdge edges[WALL_SECTION_MAX/2];
    int used=0;
    const LpGeometry *mesh=&wall->mesh;
    const double plane=wall->item.model.bounds_max[0]-reach;
    const double outer=wall->item.model.bounds_max[2],height=wall->item.model.bounds_max[1];
    for(unsigned i=first;i<end;i+=3) {
        WallSectionPoint pair[3];
        int count=0;
        for(unsigned v=0;v<3;v++) {
            const float *a=mesh->positions+3*(size_t)mesh->indices[i+v];
            const float *b=mesh->positions+3*(size_t)mesh->indices[i+(v+1)%3];
            if((a[0]<plane)==(b[0]<plane)) continue;
            double t=(plane-a[0])/(b[0]-a[0]);
            pair[count++]=(WallSectionPoint){fmin(height,fmax(0.,a[1]+(b[1]-a[1])*t)),
                fmin(0.,a[2]+(b[2]-a[2])*t-outer)};
        }
        if(count!=2 || (fabs(pair[0].y-pair[1].y)<1e-8 && fabs(pair[0].depth-pair[1].depth)<1e-8)) continue;
        if(used>=COUNT(edges)) {builder->failed=true;return;}
        const unsigned char *color=mesh->colors+3*(size_t)mesh->indices[i];
        edges[used]=(WallSectionEdge){pair[0],pair[1],{color[0],color[1],color[2]}};
        points[2*used]=pair[0];
        points[2*used+1]=pair[1];
        used++;
    }
    int count=section_hull(points,2*used,hull);
    if(count>=3 && count<=WALL_SECTION_MAX)
        corner_sweep(builder,hull,count,edges,used,reach,section_material(&wall->item.model,first/3));
}

static bool fitted_corner_mesh(FittedItem *fit) {
    FittedItem wall={.item=*fit->base,.base=fit->base,.layout=fit->layout,.cm={400,fit->cm[1],0}};
    if(wall.layout && wall.layout->colors) {
        wall.item.model.material_spans=wall.layout->materials;
        wall.item.model.material_span_count=wall.layout->material_count;
    }
    bool handmade=qlcg_building_item_handmade(wall.base);
    if(!fitted_axes(&wall)) return false;
    bool loaded=handmade?fitted_hand_mesh(&wall):
        qlcg_extra_load(wall.base->handle) && fitted_source_mesh(&wall,wall.base->model.geometry);
    if(!loaded) return false;
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    double reach=-fit->item.model.bounds_min[0];
    if(handmade) {
        /* 手工墙的连续三段按墙身、石脚、瓦顶排列。 */
        const unsigned count=3;
        for(unsigned box=0;box<count;box++) corner_sweep_wall_run(&builder,&wall,box*36,(box+1)*36,reach);
    } else {
        for(unsigned i=0;i<wall.base->wall_run_count;i++) {
            const QlcgAdaptiveWallRun *run=wall.base->wall_runs+i;
            if(run->role<=QLCG_WALL_FOOT) corner_sweep_wall_run(&builder,&wall,run->first,run->first+run->count,reach);
        }
    }
    qlcg_lp_geometry_free(&wall.mesh);
    free(wall.owned_spans);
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
