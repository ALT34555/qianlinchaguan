#include "roof_mesh.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>

static const double timber=.075, tile_top=.055;

static void bounds_point(double low[3],double high[3],const double p[3]) {
    for(int a=0;a<3;a++) {
        low[a]=fmin(low[a],p[a]);high[a]=fmax(high[a],p[a]);
    }
}

static int face_polygon(const QlcgRoofFace *f,QlcgRoofPoint p[ROOF_CLIP_MAX]) {
    p[0]=(QlcgRoofPoint){0,0};p[1]=(QlcgRoofPoint){f->width,0};
    p[2]=(QlcgRoofPoint){f->top_right,f->length};
    p[3]=(QlcgRoofPoint){f->top_left,f->length};
    return f->top_left==f->top_right?3:4;
}

static double wall_thickness(const QlcgBuildingModel *style) {
    return fmin(.32,fmin(style->bounds_max[0]-style->bounds_min[0],style->bounds_max[2]-style->bounds_min[2]));
}

bool qlcg_roof_bounds(const QlcgRoofSpec *s,int kind,QlcgBuildingModel *model,double anchor[3]) {
    double low[]={DBL_MAX,DBL_MAX,DBL_MAX},high[]={-DBL_MAX,-DBL_MAX,-DBL_MAX};
    anchor[0]=anchor[1]=anchor[2]=0;
    bool frame=kind==QLCG_ITEM_ROOF_FRAME,tile=kind==QLCG_ITEM_ROOF_TILE;
    for(int side=frame?0:s->face;side<(frame?ROOF_END:s->face+1);side++) {
        QlcgRoofFace f;
        if(!qlcg_roof_face(s,side,&f)) continue;
        QlcgRoofPoint p[ROOF_CLIP_MAX];
        int n=tile?qlcg_roof_cell(&f,s->column,s->row,p):face_polygon(&f,p);
        if(!n) return false;
        for(int i=0;i<n;i++) {
            double v[3];
            qlcg_roof_point(&f,p[i],v);
            if(!frame) for(int a=0;a<3;a++) anchor[a]+=v[a]/n;
            bounds_point(low,high,v);
            if(frame) v[1]-=timber;
            else if(tile) v[1]+=tile_top;
            else for(int a=0;a<3;a++) v[a]-=f.normal[a]*wall_thickness(model);
            bounds_point(low,high,v);
        }
    }
    if(high[0]<low[0]) return false;
    if(frame && s->shape==ROOF_FLAT) low[1]=0;
    for(int a=0;a<3;a++) {
        model->bounds_min[a]=(float)(low[a]-anchor[a]);model->bounds_max[a]=(float)(high[a]-anchor[a]);
        model->plot_size[a]=(float)(high[a]-low[a]);
    }
    return true;
}

static void relative_point(const QlcgRoofFace *f,QlcgRoofPoint p,const double center[3],double height,double out[3]) {
    qlcg_roof_point(f,p,out);
    for(int a=0;a<3;a++) out[a]-=center[a];
    out[1]+=height;
}

static void prism(QlcgItemBuilder *b,const QlcgRoofFace *f,QlcgRoofPoint *uv,int count,double thickness) {
    static const double center[3]={0};
    double p[ROOF_CLIP_MAX][3],q[ROOF_CLIP_MAX][3];
    LpRgb color=qlcg_material_lp_rgb(QLCG_BMAT_WOOD);
    int n=qlcg_roof_clip(f,uv,count);
    for(int i=0;i<n;i++) {
        relative_point(f,uv[i],center,0,p[i]);relative_point(f,uv[i],center,-thickness,q[i]);
        if(f->normal[1]==0) {
            for(int k=0;k<3;k++) {
                p[i][k]-=f->normal[k]*timber*.4;
                q[i][k]=p[i][k]-f->normal[k]*thickness;
            }
        }
    }
    for(int i=1;i+1<n;i++) {
        qlcg_item_triangle(b,p[0],p[i],p[i+1],QLCG_BMAT_WOOD,color);
        qlcg_item_triangle(b,q[0],q[i+1],q[i],QLCG_BMAT_WOOD,color);
    }
    for(int i=0;i<n;i++) {
        int j=(i+1)%n;
        qlcg_item_quad(b,p[i],q[i],q[j],p[j],QLCG_BMAT_WOOD,color);
    }
}

static void frame_mesh(QlcgItemBuilder *b,const QlcgRoofSpec *s) {
    if(s->shape==ROOF_FLAT) {
        double half=s->height*.005;
        for(int x=-1;x<=1;x+=2) for(int z=-1;z<=1;z+=2)
            qlcg_item_box(b,x*(s->width*.005-timber),half,z*(s->depth*.005-timber),
                timber,half,timber,QLCG_BMAT_WOOD,qlcg_material_lp_rgb(QLCG_BMAT_WOOD));
    }
    for(int side=0;side<ROOF_END;side++) {
        QlcgRoofFace f;
        if(!qlcg_roof_face(s,side,&f)) continue;
        QlcgRoofPoint strip[ROOF_CLIP_MAX];
        double w=f.width,l=f.length;
        for(int band=0;band<3;band++) {
            double v=band==0?0:band==1?(l-timber)*.5:l-timber;
            strip[0]=(QlcgRoofPoint){0,v};strip[1]=(QlcgRoofPoint){w,v};
            strip[2]=(QlcgRoofPoint){w,v+timber};strip[3]=(QlcgRoofPoint){0,v+timber};
            prism(b,&f,strip,4,timber);
        }
        int intervals=(int)ceil(w/1.6);
        for(int i=0;i<=intervals;i++) {
            double t=(double)i/intervals,base=timber*.5+(w-timber)*t;
            double tip=f.top_left+(f.top_right-f.top_left)*t;
            if(f.top_right!=f.top_left) tip=base;
            strip[0]=(QlcgRoofPoint){base-timber*.5,0};strip[1]=(QlcgRoofPoint){base+timber*.5,0};
            strip[2]=(QlcgRoofPoint){tip+timber*.5,l};strip[3]=(QlcgRoofPoint){tip-timber*.5,l};
            prism(b,&f,strip,4,timber*.8);
        }
    }
    for(int side=ROOF_END;side<ROOF_FACE_COUNT;side++) {
        QlcgRoofFace f;
        if(!qlcg_roof_face(s,side,&f)) continue;
        int sign=side==ROOF_END?1:-1;
        qlcg_item_box(b,f.origin[0]-sign*timber*.5,-timber*.5,0,timber*.5,timber*.5,
                      f.width*.5,QLCG_BMAT_WOOD,qlcg_material_lp_rgb(QLCG_BMAT_WOOD));
        for(int k=0;k<(s->shape==ROOF_GABLE?3:2);k++) {
            double foot=k==0?0:k==1?f.width-timber:f.top_left-timber*.5;
            double tip=f.top_left-timber*.5;
            QlcgRoofPoint brace[ROOF_CLIP_MAX]={{foot,0},{foot+timber,0},
                {tip+timber,f.length},{tip,f.length}};
            prism(b,&f,brace,4,timber);
        }
    }
}

typedef struct { double height;LpRgb color;QlcgBuildingMaterial material; } RoofSample;
typedef struct {
    QlcgRoofPoint vertices[3];
    RoofSample finish;
} RoofTriangle;
typedef struct RoofSwatch {
    int handle,count,capacity;
    uint8_t finish;
    RoofSample base;
    RoofTriangle *triangles;
    struct RoofSwatch *next;
} RoofSwatch;
static RoofSwatch *swatches;

void qlcg_roof_swatches_free(void) {
    while(swatches) {RoofSwatch *p=swatches;swatches=p->next;free(p->triangles);free(p);}
}

typedef struct { unsigned index,end; } SpanCursor;

static QlcgBuildingMaterial mesh_material(const QlcgBuildingModel *m,unsigned triangle,SpanCursor *span) {
    while(triangle>=span->end && span->index<m->material_span_count)
        span->end+=qlcg_material_triangles(m->material_spans[span->index++]);
    return triangle<span->end?qlcg_material_code(m->material_spans[span->index-1]):QLCG_BMAT_OTHER;
}

static RoofSample sample_roof(const QlcgBuildingModel *model,double x,double z) {
    const LpGeometry *g=model->geometry;
    RoofSample sample={.height=-DBL_MAX};
    SpanCursor span={0};
    for(int i=0;i<g->index_count;i+=3) {
        const uint32_t *idx=g->indices+i;
        const float *a=g->positions+idx[0]*3,*b=g->positions+idx[1]*3,*c=g->positions+idx[2]*3;
        double bx=b[0]-a[0],bz=b[2]-a[2],cx=c[0]-a[0],cz=c[2]-a[2],det=bx*cz-bz*cx;
        if(fabs(det)<1e-9) continue;
        double u=((x-a[0])*cz-(z-a[2])*cx)/det,v=(bx*(z-a[2])-bz*(x-a[0]))/det;
        if(u<-.00001 || v<-.00001 || u+v>1.00001) continue;
        double y=a[1]+u*(b[1]-a[1])+v*(c[1]-a[1]);
        if(y<=sample.height) continue;
        sample.height=y;sample.material=mesh_material(model,(unsigned)i/3,&span);
        unsigned char rgb[3];
        for(int k=0;k<3;k++) rgb[k]=(unsigned char)fmax(0,fmin(255,(1-u-v)*g->colors[idx[0]*3+k]+
            u*g->colors[idx[1]*3+k]+v*g->colors[idx[2]*3+k]));
        sample.color=(LpRgb){rgb[0],rgb[1],rgb[2]};
    }
    return sample;
}

static double roof_gradient(const QlcgBuildingModel *model,double x,double z,double dx,double dz) {
    RoofSample a=sample_roof(model,x-dx,z-dz),b=sample_roof(model,x+dx,z+dz);
    return a.height==-DBL_MAX || b.height==-DBL_MAX?0:(b.height-a.height)/(2*hypot(dx,dz));
}

static QlcgRoofPoint tile_relief(QlcgRoofPoint p) {
    double border=fmin(fmin(p.u,1-p.u),fmin(p.v,1-p.v));
    p.relief=.012+fmin(1,fmax(0,border)*16)*(.014+fmax(-.020,fmin(.025,p.relief)));
    return p;
}

static bool cut_roof_swatch(RoofSwatch *patch,const QlcgBuildingModel *m,double x,double z) {
    const LpGeometry *g=m->geometry;
    double gx=roof_gradient(m,x,z,.35,0),gz=roof_gradient(m,x,z,0,.35);
    double slope=hypot(gx,gz),hx=slope>.02?gx/slope:0,hz=slope>.02?gz/slope:-1;
    double stretch=hypot(1,slope),rise=slope/stretch;
    QlcgRoofFace square={.width=1,.length=1,.top_right=1};
    SpanCursor span={0};
    for(int i=0;i<g->index_count;i+=3) {
        QlcgRoofPoint polygon[ROOF_CLIP_MAX];
        for(int j=0;j<3;j++) {
            const float *p=g->positions+3*g->indices[i+j];
            double dx=p[0]-x,dz=p[2]-z,v=(dx*hx+dz*hz)*stretch;
            polygon[j]=(QlcgRoofPoint){.5-dx*hz+dz*hx,.5+v,p[1]-patch->base.height-v*rise};
        }
        int n=qlcg_roof_clip(&square,polygon,3);
        if(n<3) continue;
        QlcgRoofPoint center={0};
        for(int j=0;j<n;j++) {
            center.u+=polygon[j].u/n;center.v+=polygon[j].v/n;center.relief+=polygon[j].relief/n;
        }
        double u=center.u-.5,v=(center.v-.5)/stretch;
        RoofSample top=sample_roof(m,x-hz*u+hx*v,z+hx*u+hz*v);
        if(top.height>patch->base.height+(center.v-.5)*rise+center.relief+.045) continue;
        const uint8_t *rgb=g->colors+3*g->indices[i];
        RoofSample finish={.color={rgb[0],rgb[1],rgb[2]},.material=mesh_material(m,(unsigned)i/3,&span)};
        if(patch->count+n>patch->capacity) {
            int capacity=patch->capacity?patch->capacity*2:32;
            RoofTriangle *next=realloc(patch->triangles,(size_t)capacity*sizeof(*next));
            if(!next) return false;
            patch->triangles=next;patch->capacity=capacity;
        }
        center=tile_relief(center);
        for(int j=0;j<n;j++) {
            QlcgRoofPoint a=tile_relief(polygon[j]),b=tile_relief(polygon[(j+1)%n]);
            double cross=(a.u-center.u)*(b.v-center.v)-(b.u-center.u)*(a.v-center.v);
            if(fabs(cross)<1e-9) continue;
            RoofTriangle *tri=patch->triangles+patch->count++;
            *tri=(RoofTriangle){.vertices={center,cross>0?a:b,cross>0?b:a},.finish=finish};
        }
    }
    return patch->count>0;
}

static RoofSwatch *roof_swatch(const QlcgBuildingItem *style,uint8_t finish) {
    for(RoofSwatch *p=swatches;p;p=p->next) if(p->handle==style->handle && p->finish==finish) return p;
    const QlcgBuildingModel *m=&style->model;
    RoofSwatch *p=calloc(1,sizeof(*p));
    if(!p) return NULL;
    double x=m->bounds_min[0]+.57*(m->bounds_max[0]-m->bounds_min[0]);
    double z=m->bounds_min[2]+.69*(m->bounds_max[2]-m->bounds_min[2]);
    p->base=sample_roof(m,x,z);
    if(p->base.height==-DBL_MAX || !cut_roof_swatch(p,m,x,z)) {
        free(p->triangles);free(p);return NULL;
    }
    p->handle=style->handle;p->finish=finish;p->next=swatches;swatches=p;
    return p;
}

static void patch_triangle(QlcgItemBuilder *b,const QlcgRoofFace *f,const double anchor[3],
                           QlcgRoofPoint p[ROOF_CLIP_MAX],RoofSample sample,bool tile) {
    int n=qlcg_roof_clip(f,p,3);
    double xyz[ROOF_CLIP_MAX][3];
    for(int i=0;i<n;i++) {
        double elevation=0;
        if(tile) {
            double fraction=p[i].v/f->length;
            double margin=fmin(p[i].u-fraction*f->top_left,f->width+(f->top_right-f->width)*fraction-p[i].u);
            margin=fmin(margin,fmin(p[i].v,f->length-p[i].v));
            elevation=.012+(p[i].relief-.012)*fmax(0,fmin(1,margin*16));
        }
        if(tile) p[i].relief=0;
        relative_point(f,p[i],anchor,elevation,xyz[i]);
    }
    for(int i=1;i+1<n;i++) {
        if(tile && fabs((p[i].u-p[0].u)*(p[i+1].v-p[0].v)-(p[i+1].u-p[0].u)*(p[i].v-p[0].v))<1e-10) continue;
        int first=b->mesh.count;
        qlcg_item_triangle(b,xyz[0],xyz[i],xyz[i+1],sample.material,sample.color);
        if(b->mesh.count>first) {
            LpFace *face=b->mesh.faces+first;
            face->col[0]=(uint8_t)sample.color.r;face->col[1]=(uint8_t)sample.color.g;face->col[2]=(uint8_t)sample.color.b;
        }
    }
}

static bool tile_mesh(QlcgItemBuilder *b,const QlcgBuildingItem *style,const QlcgRoofSpec *s,
                      const QlcgRoofFace *f,const double anchor[3],int material,bool keep_finishes) {
    RoofSwatch *patch=roof_swatch(style,s->finish);
    if(!patch) return false;
    for(int i=0;i<patch->count;i++) {
        const RoofTriangle *tri=patch->triangles+i;
        QlcgRoofPoint polygon[ROOF_CLIP_MAX];
        for(int j=0;j<3;j++) {
            polygon[j]=tri->vertices[j];polygon[j].u+=s->column;polygon[j].v+=s->row;
        }
        RoofSample finish=tri->finish;
        if(!keep_finishes || finish.material==patch->base.material) finish.material=material;
        patch_triangle(b,f,anchor,polygon,finish,true);
    }
    QlcgRoofPoint uv[ROOF_CLIP_MAX];
    int n=qlcg_roof_cell(f,s->column,s->row,uv);
    double base[ROOF_CLIP_MAX][3],top[ROOF_CLIP_MAX][3],backing[ROOF_CLIP_MAX][3];
    RoofSample edge=patch->base;
    edge.material=material;
    for(int i=0;i<n;i++) {
        relative_point(f,uv[i],anchor,0,base[i]);
        relative_point(f,uv[i],anchor,.012,top[i]);
        relative_point(f,uv[i],anchor,.002,backing[i]);
    }
    for(int i=0;i<n;i++) {
        int j=(i+1)%n;
        qlcg_item_quad(b,top[i],base[i],base[j],top[j],edge.material,edge.color);
    }
    for(int i=1;i+1<n;i++) {
        qlcg_item_triangle(b,base[0],base[i+1],base[i],edge.material,edge.color);
        qlcg_item_triangle(b,backing[0],backing[i],backing[i+1],edge.material,edge.color);
    }
    return true;
}

static bool gable_mesh(QlcgItemBuilder *b,const QlcgBuildingModel *m,const QlcgRoofFace *f,const double anchor[3]) {
    const LpGeometry *g=m->geometry;
    const float *lo=m->bounds_min,*hi=m->bounds_max;
    int axis=hi[0]-lo[0]>=hi[2]-lo[2]?0:2,normal=2-axis;
    double width=hi[axis]-lo[axis],height=hi[1]-lo[1],depth=hi[normal]-lo[normal];
    if(width<=0 || height<=0 || depth<=0) return false;
    SpanCursor span={0};
    for(int i=0;i<g->index_count;i+=3) {
        QlcgRoofPoint p[ROOF_CLIP_MAX];
        for(int j=0;j<3;j++) {
            const float *v=g->positions+g->indices[i+j]*3;
            p[j]=(QlcgRoofPoint){(axis==0?v[axis]-lo[axis]:hi[axis]-v[axis])*f->width/width,
                (v[1]-lo[1])*f->length/height,(v[normal]-hi[normal])*wall_thickness(m)/depth};
        }
        const unsigned char *rgb=g->colors+g->indices[i]*3;
        RoofSample color={.material=mesh_material(m,(unsigned)i/3,&span),.color={rgb[0],rgb[1],rgb[2]}};
        patch_triangle(b,f,anchor,p,color,false);
    }
    return true;
}

bool qlcg_roof_mesh(const QlcgRoofSpec *spec,int kind,const QlcgBuildingItem *style,QlcgItemBuilder *b,
                    int material,bool keep_finishes) {
    if(kind==QLCG_ITEM_ROOF_FRAME) {frame_mesh(b,spec);return !b->failed;}
    QlcgRoofFace f;
    double anchor[3];
    QlcgBuildingModel bounds=style->model;
    if(!qlcg_roof_bounds(spec,kind,&bounds,anchor) || !qlcg_roof_face(spec,spec->face,&f)) return false;
    return kind==QLCG_ITEM_ROOF_TILE?tile_mesh(b,style,spec,&f,anchor,material,keep_finishes):gable_mesh(b,&style->model,&f,anchor);
}
