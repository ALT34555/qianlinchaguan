#include "roof_shape.h"
#include <math.h>

bool qlcg_roof_face(const QlcgRoofSpec *s,int side,QlcgRoofFace *f) {
    if(!s || !f || (unsigned)side>=ROOF_FACE_COUNT) return false;
    double w=s->width*.01,d=s->depth*.01,h=s->height*.01,e=s->eave*.01;
    double x=w*.5+e,z=d*.5+e;
    if(s->shape==ROOF_FLAT) {
        if(side) return false;
        *f=(QlcgRoofFace){.origin={-x,h,z},.across={1,0,0},.up={0,0,-1},
            .normal={0,1,0},.width=2*x,.length=2*z,.top_right=2*x};
        return true;
    }
    if(!s->shape) {
        if(side || w!=1 || d!=1 || h || e) return false;
        *f=(QlcgRoofFace){.origin={-.5,0,.5},.across={1,0,0},.up={0,0,-1},
            .normal={0,1,0},.width=1,.length=1,.top_right=1};
        return true;
    }
    bool shed=s->shape==ROOF_SHED,hip=s->shape==ROOF_PYRAMID;
    double run=shed?2*z:hip?fmin(x,z):z;
    double low=-e*h/run;
    if(side>=ROOF_END) {
        if(hip) return false;
        int sign=side==ROOF_END?1:-1;
        double peak=shed?h*d/(2*z):h+low;
        double apex=shed?(sign>0?d:0):d*.5;
        *f=(QlcgRoofFace){.origin={sign*w*.5,0,sign*d*.5},.across={0,0,-sign},
            .up={0,1,0},.normal={sign,0,0},.width=d,.length=peak,.top_left=apex,.top_right=apex};
        return true;
    }
    if((shed && side!=0) || (!hip && side>1)) return false;
    bool end=side>=2;
    int sign=(side&1)?-1:1;
    double span=end?2*z:2*x;
    run=end?x:shed?2*z:z;
    double length=hypot(run,h),v=run/length,rise=h/length;
    if(end)
        *f=(QlcgRoofFace){.origin={sign*x,low,sign*z},.across={0,0,-sign},
            .up={-sign*v,rise,0},.normal={sign*rise,v,0}};
    else
        *f=(QlcgRoofFace){.origin={-sign*x,low,sign*z},.across={sign,0,0},
            .up={0,rise,-sign*v},.normal={0,v,sign*rise}};
    f->width=span;f->length=length;
    f->top_left=hip?span*.5:0;f->top_right=hip?span*.5:span;
    return true;
}

void qlcg_roof_point(const QlcgRoofFace *f,QlcgRoofPoint p,double out[3]) {
    for(int i=0;i<3;i++)
        out[i]=f->origin[i]+f->across[i]*p.u+f->up[i]*p.v+f->normal[i]*p.relief;
}

static double edge(const QlcgRoofFace *f,int plane,QlcgRoofPoint p) {
    if(plane==0) return p.v;
    if(plane==1) return f->length-p.v;
    double t=p.v/f->length;
    return plane==2?p.u-t*f->top_left:f->width+(f->top_right-f->width)*t-p.u;
}

int qlcg_roof_clip(const QlcgRoofFace *f,QlcgRoofPoint p[ROOF_CLIP_MAX],int count) {
    QlcgRoofPoint next[ROOF_CLIP_MAX];
    for(int plane=0;plane<4 && count>=3;plane++) {
        int n=0;
        QlcgRoofPoint a=p[count-1];
        double da=edge(f,plane,a);
        for(int i=0;i<count;i++) {
            QlcgRoofPoint b=p[i];
            double db=edge(f,plane,b);
            if((da<0 && db>0) || (da>0 && db<0)) {
                double t=da/(da-db);
                next[n++]=(QlcgRoofPoint){a.u+t*(b.u-a.u),a.v+t*(b.v-a.v),a.relief+t*(b.relief-a.relief)};
            }
            if(db>=0) next[n++]=b;
            a=b;da=db;
        }
        for(int i=0;i<n;i++) p[i]=next[i];
        count=n;
    }
    return count>=3?count:0;
}

int qlcg_roof_cell(const QlcgRoofFace *f,int col,int row,QlcgRoofPoint p[ROOF_CLIP_MAX]) {
    if(col<0 || row<0 || col>=f->width || row>=f->length) return 0;
    p[0]=(QlcgRoofPoint){col,row};p[1]=(QlcgRoofPoint){col+1,row};
    p[2]=(QlcgRoofPoint){col+1,row+1};p[3]=(QlcgRoofPoint){col,row+1};
    int n=qlcg_roof_clip(f,p,4);
    double area=0;
    for(int i=1;i+1<n;i++)
        area+=(p[i].u-p[0].u)*(p[i+1].v-p[0].v)-(p[i+1].u-p[0].u)*(p[i].v-p[0].v);
    return area>1e-9?n:0;
}

bool qlcg_roof_hit(const QlcgRoofFace *f,const double o[3],const double ray[3],
                   double *distance,int *column,int *row) {
    double dot=0,height=0;
    for(int i=0;i<3;i++) {
        dot+=f->normal[i]*ray[i];height+=f->normal[i]*(f->origin[i]-o[i]);
    }
    if(fabs(dot)<1e-8) return false;
    double t=height/dot;
    if(t<0 || t>=*distance) return false;
    QlcgRoofPoint uv={0};
    for(int i=0;i<3;i++) {
        double d=o[i]+t*ray[i]-f->origin[i];
        uv.u+=d*f->across[i];uv.v+=d*f->up[i];
    }
    for(int i=0;i<4;i++) if(edge(f,i,uv)<-1e-6) return false;
    if(column) *column=(int)floor(fmax(0,fmin(f->width-1e-7,uv.u)));
    if(row) *row=(int)floor(fmax(0,fmin(f->length-1e-7,uv.v)));
    *distance=t;
    return true;
}
