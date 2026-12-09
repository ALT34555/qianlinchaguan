#include "world_caves_internal.h"
#include "cave_works.h"
#include "systems/world/planet_macro.h"
#include "core/math_util.h"
#include <float.h>
#include <math.h>

typedef struct {
    CavePoint base;
    float dx,dz,side,scale,sky;
} CaveFrame;

static CavePoint end_of(const QlcgCaveSegment *s) {
    return (CavePoint){s->bx,s->by,s->bz};
}
static CavePoint location(const CaveFrame *f,float along,float side,float dy) {
    along*=f->scale;side*=f->side*f->scale;
    return (CavePoint){f->base.x+along*f->dx-side*f->dz,f->base.y+dy,
                       f->base.z+along*f->dz+side*f->dx};
}
static float span(CavePoint a,CavePoint b) {
    return hypotf(a.x-b.x,a.z-b.z);
}
static bool arch(QlcgCave *c,CavePoint a,CavePoint b,float width,float height,int feature,float sky) {
    if(c->seg_count>=QLCG_CAVE_MAX_SEGS || span(a,b)<.5f)return false;
    c->segs[c->seg_count++]=(QlcgCaveSegment){.ax=a.x,.ay=a.y,.az=a.z,.bx=b.x,.by=b.y,.bz=b.z,
        .rx=width,.ry=height*.5f,.floor_flat=.82f,.noise_amp=.23f,.feature=(uint8_t)feature,
        .sky_a=sky,.sky_b=sky};
    return true;
}
static bool shaft(QlcgCave *c,CavePoint bottom,CavePoint top,float radius,int feature,float sky) {
    if(c->seg_count>=QLCG_CAVE_MAX_SEGS || top.y<bottom.y+2)return false;
    c->segs[c->seg_count++]=(QlcgCaveSegment){.ax=bottom.x,.ay=bottom.y,.az=bottom.z,
        .bx=top.x,.by=top.y,.bz=top.z,.rx=radius*1.2f,.ry=radius,.noise_amp=.12f,
        .fissure_axis=(uint8_t)(1+(c->id&7u)),.feature=(uint8_t)feature,.sky_a=sky,.sky_b=sky};
    return true;
}
static bool covered(const MacroWorld *w,const QlcgCaveSegment *s,float cover) {
    float dx=s->bx-s->ax,dz=s->bz-s->az,len=hypotf(dx,dz);
    float side_x=-dz/fmaxf(1,len)*s->rx,side_z=dx/fmaxf(1,len)*s->rx;
    int n=(int)ceilf(fmaxf(1,len)/5);
    for(int i=0;i<=n;i++) {
        float t=(float)i/n,x=qlcg_lerpf(s->ax,s->bx,t),z=qlcg_lerpf(s->az,s->bz,t);
        float roof=qlcg_lerpf(s->ay,s->by,t)+(s->fissure_axis?s->ry:2*s->ry);
        for(int j=-1;j<=1;j++) {
            float h;
            qlcg_cave_sample_ground(w,x+j*side_x,z+j*side_z,&h,NULL);
            if(!isfinite(h) || h<roof+cover)return false;
        }
    }
    return true;
}
static bool bedding(QlcgCave *c,const CaveFrame *f) {
    CavePoint high=location(f,22,0,0),turn=location(f,27,10,-2),low=location(f,7,13,-5);
    CavePoint shelf=location(f,0,12,-5),look=location(f,11,1,0),window=location(f,11,11,-.8f);
    return arch(c,f->base,high,4.8f,3.6f,CAVE_SEG_WALK,f->sky) &&
        arch(c,high,turn,3.3f,3.5f,CAVE_SEG_WALK,.035f) &&
        arch(c,turn,low,3.8f,4.5f,CAVE_SEG_WALK,.025f) &&
        arch(c,low,shelf,4.7f,4.5f,CAVE_SEG_SHELF,.02f) &&
        arch(c,look,window,1.7f,1.9f,CAVE_SEG_WINDOW,.035f);
}
static bool keyhole(QlcgCave *c,const CaveFrame *f) {
    CavePoint lip=location(f,23,0,-.3f),bend=location(f,29,9,-2.2f);
    CavePoint lower=location(f,10,6,-4.8f),toe=location(f,0,5,-4.8f);
    return arch(c,f->base,lip,6.4f,4.9f,CAVE_SEG_BANK,f->sky) &&
        arch(c,lip,bend,3.8f,4.1f,CAVE_SEG_WALK,.035f) &&
        arch(c,bend,lower,2.3f,6.8f,CAVE_SEG_WALK,.025f) &&
        arch(c,lower,toe,2.0f,6.3f,CAVE_SEG_WALK,.025f) &&
        arch(c,lower,location(f,7,13,-4.6f),4.1f,4.5f,CAVE_SEG_SHELF,.02f);
}
static bool hall(QlcgCave *c,const CaveFrame *f) {
    CavePoint end=location(f,31,0,-1);
    for(int side=-1;side<=1;side+=2) {
        CavePoint a=location(f,8,side*7.8f,-.4f),b=location(f,23,side*8.2f,-.9f);
        if(!arch(c,f->base,a,4.2f,6.5f,CAVE_SEG_HALL,f->sky) ||
           !arch(c,a,b,4.5f,7.6f,CAVE_SEG_HALL,.03f) ||
           !arch(c,b,end,4.3f,6.6f,CAVE_SEG_HALL,.02f))return false;
    }
    return true;
}
static bool fault(QlcgCave *c,const CaveFrame *f) {
    float drop=14+(float)((c->id>>8)%10);
    CavePoint lip=location(f,11,0,0),upper=lip;upper.y+=1.25f;
    CavePoint ledge=location(f,12,1,-drop*.48f),lower=location(f,14,10,ledge.y-f->base.y);
    CavePoint sill=lower;sill.y+=1.25f;
    CavePoint bottom=location(f,15,11,-drop),room=location(f,28,13,-drop-.35f);
    return arch(c,f->base,lip,3.4f,4.0f,CAVE_SEG_WALK,f->sky) &&
        shaft(c,ledge,upper,2.45f,CAVE_SEG_SHAFT,.035f) &&
        arch(c,ledge,lower,3.8f,4.5f,CAVE_SEG_BANK,.024f) &&
        shaft(c,bottom,sill,2.15f,CAVE_SEG_SHAFT,.014f) &&
        arch(c,bottom,room,4.4f,5.3f,CAVE_SEG_SHELF,.012f);
}
static bool bridge(const MacroWorld *w,QlcgCave *c,const CaveFrame *f) {
    if(c->portal_count!=1 || c->segs[0].fissure_axis)return false;
    CavePoint top=location(f,21,0,0),turn=location(f,25,13,-2.9f);
    CavePoint corner=location(f,8,16,-6.4f),under=location(f,8,-8,-10.8f);
    CavePoint bottom=location(f,8,8,-6.8f),open=bottom;
    float h,wl;
    qlcg_cave_sample_ground(w,open.x,open.z,&h,&wl);
    if(h<wl+.8f || h-bottom.y<8 || h-bottom.y>30 || qlcg_cave_portal_reserved(w,open.x,open.z))return false;
    open.y=h+2;
    if(!arch(c,f->base,top,3.15f,4.0f,CAVE_SEG_WALK,.16f) ||
       !arch(c,top,turn,3.4f,4.0f,CAVE_SEG_WALK,.12f) ||
       !arch(c,turn,corner,3.3f,4.3f,CAVE_SEG_WALK,.16f) ||
       !arch(c,corner,under,3.5f,4.4f,CAVE_SEG_WALK,.13f) ||
       !shaft(c,bottom,open,4.1f,CAVE_SEG_WINDOW,1))return false;
    c->segs[c->seg_count-1].portal_mask=2;
    c->portal_x[1]=open.x;c->portal_y[1]=h;c->portal_z[1]=open.z;c->portal_r[1]=6.5f;
    c->portal_count=2;return true;
}
static bool sea_window(const MacroWorld *w,QlcgCave *c) {
    const QlcgCaveSegment *s=&c->segs[0];CavePoint in=end_of(c->segs+1);
    float dx=s->bx-s->ax,dz=s->bz-s->az,len=hypotf(dx,dz);
    if(len<1)return false;
    dx/=len;dz/=len;
    for(int side=-1;side<=1;side+=2) {
        CavePoint elbow={in.x-side*dz*14,in.y+1.3f,in.z+side*dx*14};
        float roof;
        qlcg_cave_sample_ground(w,elbow.x,elbow.z,&roof,NULL);
        if(roof<elbow.y+5)continue;
        for(int i=4;i<=42;i+=2) {
            CavePoint mouth={elbow.x-i*dx,elbow.y,elbow.z-i*dz};
            float h,wl;qlcg_cave_sample_ground(w,mouth.x,mouth.z,&h,&wl);
            if(h>mouth.y+.4f)continue;
            if(h<mouth.y-1.1f || h<fmaxf(wl,c->water_level)+.35f ||
               qlcg_cave_portal_reserved(w,mouth.x,mouth.z))break;
            mouth.y=h-.1f;
            if(!arch(c,in,elbow,3.2f,4,CAVE_SEG_BANK,.09f) ||
               !arch(c,elbow,mouth,3.5f,4,CAVE_SEG_BANK,.4f))return false;
            c->segs[c->seg_count-1].portal_mask=2;c->segs[c->seg_count-1].sky_b=1;
            c->portal_count=2;c->portal_r[1]=5;
            c->portal_x[1]=mouth.x;c->portal_y[1]=h;c->portal_z[1]=mouth.z;
            c->landform=CAVE_FORM_SEA_WINDOW;
            return true;
        }
    }
    return false;
}
static int prepare(QlcgCave *c,float *length) {
    int at=0;*length=0;
    if(c->kind==CAVE_KIND_CLIFF_CAVE) {
        int count=1;
        for(int i=1;i<c->seg_count;i++) {
            QlcgCaveSegment *prev=&c->segs[count-1],*s=c->segs+i;
            if(s->fissure_axis || s->ax!=prev->bx || s->ay!=prev->by || s->az!=prev->bz)continue;
            if(i+1<c->seg_count && c->segs[i+1].ax==s->ax && c->segs[i+1].az==s->az)continue;
            c->segs[count++]=*s;
        }
        for(int i=0;i<count;i++)*length+=hypotf(c->segs[i].bx-c->segs[i].ax,c->segs[i].bz-c->segs[i].az);
        c->seg_count=(uint8_t)(count>4?4:count);c->portal_count=1;at=c->seg_count-1;
    } else {
        c->main_count=c->kind==CAVE_KIND_NATURAL_TUNNEL?c->seg_count:0;
        for(int i=0;i<c->seg_count;i++)if(!c->segs[i].fissure_axis) {
            *length+=hypotf(c->segs[i].bx-c->segs[i].ax,c->segs[i].bz-c->segs[i].az);
            if(i<c->seg_count/2)at=i;
        }
    }
    return at;
}
void qlcg_cave_landform(const MacroWorld *w,const QlcgCaveConfig *cfg,QlcgCave *c) {
    if(c->landform || c->shelter || !c->seg_count)return;
    if(c->kind==CAVE_KIND_SEA){sea_window(w,c);return;}
    if(c->kind!=CAVE_KIND_CLIFF_CAVE && c->kind!=CAVE_KIND_NATURAL_TUNNEL &&
       c->kind!=CAVE_KIND_UNDERGROUND_TUNNEL)return;
    if(c->kind==CAVE_KIND_UNDERGROUND_TUNNEL && c->portal_count)return;
    QlcgCave base=*c;float length;
    int at=prepare(&base,&length);
    const QlcgCaveSegment *s=base.segs+at;
    float dx=s->bx-s->ax,dz=s->bz-s->az,len=hypotf(dx,dz);
    if(len<1)return;
    uint32_t roll=qlcg_hash_u32(c->id^0x4b415253u);
    float ground,wet=0,uplift=0;
    qlcg_cave_ore_geology(w,s->bx,s->bz,&ground,&wet,&uplift);
    unsigned pick=(roll>>4)%100;
    int form=pick<25+12*wet?CAVE_FORM_PILLAR_HALL:pick<52?CAVE_FORM_KEYHOLE:
        pick<73 && c->portal_count?CAVE_FORM_ROCK_BRIDGE:CAVE_FORM_BEDDING;
    if((roll&7u)==0 && (roll>>8)%5u!=4 && c->kind==CAVE_KIND_CLIFF_CAVE)form=CAVE_FORM_FAULT;
    bool spur=base.kind!=CAVE_KIND_CLIFF_CAVE;
    CaveFrame frame={end_of(s),spur?-dz/len:dx/len,spur?dx/len:dz/len,
        (roll&128u)?-1.f:1.f,.91f+.18f*((roll>>12)&255)/255.f,s->sky_b};
    for(int attempt=0;attempt<3;attempt++) {
        QlcgCave shape=base;
        for(int i=0;i<shape.seg_count;i++)shape.segs[i].feature=CAVE_SEG_WALK;
        bool ok=false;
        switch(form) {
        case CAVE_FORM_PILLAR_HALL:ok=hall(&shape,&frame);break;
        case CAVE_FORM_KEYHOLE:ok=keyhole(&shape,&frame);break;
        case CAVE_FORM_ROCK_BRIDGE:ok=bridge(w,&shape,&frame);break;
        case CAVE_FORM_FAULT:ok=fault(&shape,&frame);break;
        default:ok=bedding(&shape,&frame);break;
        }
        for(int i=base.seg_count;ok && i<shape.seg_count;i++)
            if(!shape.segs[i].portal_mask)ok=covered(w,&shape.segs[i],cfg->min_cover_m);
        if(ok) {
            shape.landform=(uint8_t)form;
            if(length>=55 && ((roll>>19)&3u)==0 && shape.seg_count<=QLCG_CAVE_MAX_SEGS-3) {
                CaveFrame branch=frame;
                branch.base=end_of(&shape.segs[base.seg_count+1]);branch.dx=-frame.dz;branch.dz=frame.dx;
                CavePoint turn=location(&branch,8,6,-2),shelf=location(&branch,20,8,-4.5f);
                int keep=shape.seg_count;
                arch(&shape,branch.base,turn,3,3.7f,CAVE_SEG_WALK,.025f);
                arch(&shape,turn,shelf,4.2f,4.8f,CAVE_SEG_SHELF,.018f);
                /* 下穿岩台保留钥匙孔截面 */
                arch(&shape,turn,location(&branch,18,10,-7),2,4.4f,CAVE_SEG_WALK,.015f);
                bool fits=true;
                for(int i=keep;i<shape.seg_count;i++)fits&=covered(w,&shape.segs[i],cfg->min_cover_m);
                if(fits)shape.secondary_form=form==CAVE_FORM_KEYHOLE?CAVE_FORM_BEDDING:CAVE_FORM_KEYHOLE;
                else shape.seg_count=(uint8_t)keep;
            }
            *c=shape;return;
        }
        frame.side=-frame.side;
        if(attempt==1)form=CAVE_FORM_BEDDING;
    }
}

static bool joint_end(const QlcgCaveSegment *s) {
    return !s->fissure_axis && !s->portal_mask && !s->water_kind &&
           s->feature!=CAVE_SEG_WINDOW && s->feature!=CAVE_SEG_CHANNEL;
}
bool qlcg_cave_join_neighbor(const MacroWorld *w,QlcgCave *a,QlcgCave *b,uint32_t key) {
    if(!a->landform || !b->landform || a->seg_count>=QLCG_CAVE_MAX_SEGS || b->seg_count>=QLCG_CAVE_MAX_SEGS ||
       a->landform==CAVE_FORM_FAULT || b->landform==CAVE_FORM_FAULT || (!a->portal_count && !b->portal_count))return false;
    float best=FLT_MAX,light=0;CavePoint first={0},last={0};
    for(int i=0;i<a->seg_count;i++)if(joint_end(a->segs+i)) {
        CavePoint p=end_of(a->segs+i);
        for(int j=0;j<b->seg_count;j++)if(joint_end(b->segs+j)) {
            CavePoint q=end_of(b->segs+j);
            float run=span(p,q),rise=fabsf(p.y-q.y);
            if(run<7 || run>154 || rise<3 || rise>24 || rise>run*.29f)continue;
            if(run>=best)continue;
            best=run;first=p;last=q;light=fmaxf(a->segs[i].sky_b,b->segs[j].sky_b);
        }
    }
    if(best==FLT_MAX)return false;
    CavePoint joint={(float)(((double)first.x+last.x)*.5),(first.y+last.y)*.5f,
                     (float)(((double)first.z+last.z)*.5)};
    int na=a->seg_count,nb=b->seg_count;
    float width=2.95f+(key&15u)/32.f,sky=fminf(light,qlcg_cave_portal_light(best*.5f));
    arch(a,first,joint,width,4.2f,CAVE_SEG_JOINT,sky);
    arch(b,last,joint,width,4.2f,CAVE_SEG_JOINT,sky);
    if(!covered(w,a->segs+na,3) || !covered(w,b->segs+nb,3)) {
        a->seg_count=(uint8_t)na;b->seg_count=(uint8_t)nb;return false;
    }
    a->joint_id=b->joint_id=key?key:1;
    return true;
}
