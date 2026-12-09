#include "cave_ore.h"
#include "cave_deposits.h"
#include "cave_water.h"
#include "cave_sites_internal.h"
#include "systems/world/planet_macro.h"
#include "systems/world/world_coords.h"
#include "world_caves_internal.h"
#include "systems/model/rocks/rock_material.h"
#include "systems/model/rocks/rock_def.h"
#include "core/mesh_ray.h"
#include "core/math_util.h"
#include <math.h>

static float ore_random(uint32_t seed) {
    return (float)(qlcg_hash_u32(seed) >> 8) * (1.0f / 16777216.0f);
}

static QlcgCaveOreKind grade(const MacroWorld *w,const QlcgCaveSegment *s,
                             float x,float y,float z,uint32_t seed) {
    float ground,wetness,uplift;
    if (!qlcg_cave_ore_geology(w,x,z,&ground,&wetness,&uplift)) return CAVE_ORE_NONE;
    float coal=.26f+.45f*wetness+.32f*qlcg_smoothf(8,20,y)*(1-qlcg_smoothf(58,80,y));
    float copper=.30f+.38f*(s->fissure_axis!=0)+.32f*qlcg_smoothf(14,35,y)*(1-qlcg_smoothf(95,125,y))+
        .25f*qlcg_smoothf(.05f,.35f,uplift)*(1-qlcg_smoothf(.45f,.75f,uplift));
    float iron=.18f+.28f*qlcg_smoothf(8,22,ground-y)+.28f*qlcg_smoothf(24,75,y)+.23f*qlcg_clampf(uplift,0,1);
    if (ore_random(seed^0x4f524521u)>=.22f+.24f*fmaxf(coal,fmaxf(copper,iron))) return CAVE_ORE_NONE;
    float pick=(coal+copper+iron)*ore_random(seed^0x4d455441u);
    return pick<coal?CAVE_ORE_COAL:pick<coal+copper?CAVE_ORE_COPPER:CAVE_ORE_IRON;
}

static bool ore_floor(const QlcgCave *c,float x,float z,float y,float *out) {
    if (qlcg_cave_shape_at(c,x,y,z)<.7f) return false;
    float floor=y-.6f;
    while (floor>c->min_y && qlcg_cave_shape_at(c,x,floor,z)>0) floor-=.6f;
    float ceil=floor+.6f;
    for (int i=0;i<5;i++) {
        float mid=.5f*(floor+ceil);
        if (qlcg_cave_shape_at(c,x,mid,z)>0) ceil=mid;
        else floor=mid;
    }
    *out=ceil-.07f;
    return true;
}

static bool ore_anchor(const MacroWorld *w,const QlcgCave *c,QlcgCaveSegment *s,
                       float x,float y,float z,QlcgCaveOreKind kind) {
    for (int i=0;i<c->portal_count;i++) {
        if (hypotf(x-c->portal_x[i],z-c->portal_z[i])<2.3f) return false;
    }
    float floor;
    if (!ore_floor(c,x,z,y,&floor)) return false;
    if ((c->kind==CAVE_KIND_SEA || c->kind==CAVE_KIND_CURTAIN || c->kind==CAVE_KIND_POND) &&
        floor<c->water_level+.1f) return false;
    static const float sides[5][2]={{0,0},{.66f,0},{-.66f,0},{0,.66f},{0,-.66f}};
    for (int side=0;side<5;side++) {
        float a=x+sides[side][0],b=z+sides[side][1],h;
        if (qlcg_cave_shape_at(c,a,floor+.47f,b)<.08f ||
            qlcg_cave_shape_at(c,a,floor+1.21f,b)<.08f) return false;
        qlcg_cave_sample_ground(w,a,b,&h,NULL);
        if (h<floor+1.36f) return false;
    }
    s->ore_dx=x-s->ax;
    s->ore_y=floor;
    s->ore_dz=z-s->az;
    s->ore_anchor_x=x;
    s->ore_anchor_z=z;
    s->ore_kind=(uint8_t)kind;
    s->ore_count=1;
    return true;
}

enum { ORE_GRID=32, ORE_ATTEMPTS=28, HINT_GRID=16 };

static uint32_t element_seed(const QlcgCave *c,unsigned segment,unsigned element) {
    return c->id^((segment+1)*0x9e3779b9u)^((element+1)*0x85ebca6bu);
}

static float element_scale(const QlcgCave *c,unsigned segment,unsigned element) {
    if(!element) return .65f;
    return .29f+.26f*ore_random(element_seed(c,segment,element));
}

static bool occupied(const QlcgCave *c,const QlcgCave *local,float x,float y,float z,float size) {
    for(unsigned i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *other=c->segs+i,*shape=local->segs+i;
        float ax=shape->ax+other->ore_dx,az=shape->az+other->ore_dz;
        if(hypotf(x-ax,z-az)>6 || fabsf(y-other->ore_y)>2) continue;
        for(unsigned j=0;j<other->ore_count;j++) {
            const QlcgOreOffset *o=other->ore_pieces+j;
            if(fabsf(y-other->ore_y-o->y/(float)ORE_GRID)>.8f) continue;
            float gap=hypotf(x-ax-o->x/(float)ORE_GRID,z-az-o->z/(float)ORE_GRID);
            if(gap<.86f*(size+element_scale(c,i,j))+.04f) return true;
        }
    }
    return false;
}

static bool element_site(const MacroWorld *w,const QlcgCave *local,float ox,float oz,
                         float x,float y,float z,float size) {
    static const float offsets[][2]={{0,0},{1,0},{-1,0},{0,1},{0,-1}};
    for(unsigned i=0;i<sizeof(offsets)/sizeof(*offsets);i++) {
        float a=x+offsets[i][0]*size*.83f,b=z+offsets[i][1]*size*.83f;
        if(qlcg_cave_shape_at(local,a,y+size*.44f,b)<.05f ||
           qlcg_cave_shape_at(local,a,y+size*.94f,b)<.04f) return false;
    }
    float h;
    qlcg_cave_sample_ground(w,(float)((double)ox+x),(float)((double)oz+z),&h,NULL);
    return h>y+1.10f*size;
}

static void fill_cluster_mode(const MacroWorld *w,QlcgCave *c,const QlcgCave *local,unsigned segment,
                              float ox,float oz,bool check_only) {
    QlcgCaveSegment *s=c->segs+segment;
    if(!s->ore_count) return;
    const QlcgCaveSegment *shape=local->segs+segment;
    uint32_t seed=element_seed(c,segment,0);
    float ground,wetness,uplift;
    if(!qlcg_cave_ore_geology(w,s->ore_anchor_x,s->ore_anchor_z,&ground,&wetness,&uplift)) {
        s->ore_kind=s->ore_count=0;
        return;
    }
    float bedding=s->ore_kind==CAVE_ORE_COAL?wetness:s->ore_kind==CAVE_ORE_COPPER?
        qlcg_clampf(.52f+uplift*.5f,0,1):qlcg_smoothf(8,40,ground-s->ore_y);
    float richness=.62f*ore_random(seed^0x99u)+.23f*bedding+.15f*qlcg_smoothf(2,5,s->rx);
    unsigned target=2u+(unsigned)qlcg_clampi((int)(7.4f*richness),0,6);
    float azimuth=ore_random(seed)*QLCG_TAU;
    const float ax=shape->ax+s->ore_dx,az=shape->az+s->ore_dz;
    for(int i=0;i<ORE_ATTEMPTS && s->ore_count<target;i++) {
        float radius=.71f+.046f*i+.23f*ore_random(seed^((unsigned)(i+1)*0x27d4eb2du));
        float angle=azimuth+2.39996f*i;
        int ix=(int)lroundf(cosf(angle)*radius*ORE_GRID),iz=(int)lroundf(sinf(angle)*radius*ORE_GRID);
        float x=ax+ix/(float)ORE_GRID,z=az+iz/(float)ORE_GRID;
        float floor;
        if(!ore_floor(local,x,z,s->ore_y+s->ry*.67f,&floor)) continue;
        int iy=(int)lroundf((floor-s->ore_y)*ORE_GRID);
        if(iy < INT8_MIN || iy > INT8_MAX) continue;
        float y=s->ore_y+iy/(float)ORE_GRID;
        if((c->kind==CAVE_KIND_SEA || c->kind==CAVE_KIND_CURTAIN || c->kind==CAVE_KIND_POND) &&
           y<c->water_level+.1f) continue;
        float size=element_scale(c,segment,s->ore_count);
        if(occupied(c,local,x,y,z,size) || !element_site(w,local,ox,oz,x,y,z,size)) continue;
        s->ore_pieces[s->ore_count++]=(QlcgOreOffset){(int8_t)ix,(int8_t)iy,(int8_t)iz};
        if(check_only && s->ore_count>=2) return;
    }
    if(s->ore_count<2) s->ore_kind=s->ore_count=0;
}

static bool ore_clear(const QlcgCave *c,float ox,float oz,float x,float y,float z,float radius) {
    if(c->landform)for(int i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        if(s->feature==CAVE_SEG_SHELF || s->feature==CAVE_SEG_WINDOW)continue;
        float dx=s->bx-s->ax,dz=s->bz-s->az;
        float ax=(float)((double)s->ax-ox),az=(float)((double)s->az-oz);
        float len2=dx*dx+dz*dz;
        float t=len2>0?qlcg_clampf(((x-ax)*dx+(z-az)*dz)/len2,0,1):0;
        float floor=qlcg_lerpf(s->ay,s->by,t);
        if(y+2*radius<floor-.3f || y>floor+2.4f)continue;
        if(hypotf(x-ax-t*dx,z-az-t*dz)<radius+1.05f)return false;
    }
    for(unsigned i=0;i<c->seg_count;i++)for(unsigned j=0;j<QLCG_ORE_GROUPS;j++) {
        const QlcgOreBody *body=&c->segs[i].ores[j];
        if(!body->count && !body->hint_count)continue;
        float ax=(float)((double)body->anchor_x-ox)+body->x_offset;
        float az=(float)((double)body->anchor_z-oz)+body->z_offset;
        if(body->count && fabsf(y-body->y)<2 && hypotf(x-ax,z-az)<radius+body->diameter*.5f+.16f)return false;
        for(unsigned k=0;k<body->hint_count;k++) {
            const QlcgOreOffset *h=body->hints+k;
            if(fabsf(y-body->y-h->y/(float)HINT_GRID)<.8f &&
               hypotf(x-ax-h->x/(float)HINT_GRID,z-az-h->z/(float)HINT_GRID)<radius+.52f)return false;
        }
    }
    return true;
}

static bool dry_floor(const MacroWorld *w,const QlcgCave *c,float ox,float oz,float x,float y,float z,
                      float height) {
    if(c->kind>=CAVE_KIND_SEA && y<c->water_level+.15f)return false;
    float level;
    if(c->river_flow>0 && qlcg_cave_river_section(c,x,y+.2f,z,&level)>=0 && y<level+.15f)return false;
    float ground;
    qlcg_cave_sample_ground(w,(float)((double)ox+x),(float)((double)oz+z),&ground,NULL);
    return ground>y+height+.20f;
}

static bool boulder_site(const MacroWorld *w,const QlcgCave *c,float ox,float oz,
                         float x,float y,float z,float diameter) {
    for(int i=0;i<c->portal_count;i++)
        if(hypotf(x-c->portal_x[i],z-c->portal_z[i])<2.5f+diameter*.50f)return false;
    if(qlcg_cave_shape_at(c,x,y+diameter*.49f,z)<.12f)return false;
    for(int i=0;i<8;i++) {
        float angle=i*(QLCG_TAU/8),dx=cosf(angle)*diameter,dz=sinf(angle)*diameter;
        float rim_x=x+.46f*dx,rim_z=z+.46f*dz;
        if(qlcg_cave_shape_at(c,rim_x,y+diameter*.18f,rim_z)<.06f ||
           qlcg_cave_shape_at(c,x+.22f*dx,y+diameter*.43f,z+.22f*dz)<.09f)return false;
        if(qlcg_cave_shape_at(c,rim_x,y-.48f,rim_z)>.04f)return false;
    }
    return dry_floor(w,c,ox,oz,x,y,z,diameter*.49f);
}

static void place_hints(const MacroWorld *w,QlcgCave *c,const QlcgCave *local,QlcgOreBody *body,
                        unsigned key,float ox,float oz,float x,float z,float rise) {
    uint32_t seed=element_seed(c,key,0)^0x48494e54u;
    unsigned target=1u+(unsigned)(5*ore_random(seed));
    float azimuth=QLCG_TAU*ore_random(seed^0x41u);
    for(int i=0;i<32 && body->hint_count<target;i++) {
        float angle=azimuth+2.39996f*i;
        float radius=body->diameter*.5f+.52f+.023f*i+.48f*ore_random(seed^((unsigned)i*0x9e3779b9u));
        int dx=(int)lroundf(cosf(angle)*radius*HINT_GRID),dz=(int)lroundf(sinf(angle)*radius*HINT_GRID);
        float a=x+dx/(float)HINT_GRID,b=z+dz/(float)HINT_GRID;
        float floor;
        if(!ore_floor(local,a,b,body->y+rise,&floor))continue;
        int dy=(int)lroundf((floor-body->y)*HINT_GRID);
        if(dy<INT8_MIN || dy>INT8_MAX)continue;
        float y=body->y+dy/(float)HINT_GRID;
        if(!ore_clear(c,ox,oz,a,y,b,.35f) || !dry_floor(w,local,ox,oz,a,y,b,.56f) ||
           !element_site(w,local,ox,oz,a,y,b,.53f))continue;
        body->hints[body->hint_count++]=(QlcgOreOffset){(int8_t)dx,(int8_t)dy,(int8_t)dz};
    }
}

static bool place_body(const MacroWorld *w,QlcgCave *c,const QlcgCave *local,unsigned segment,
                       unsigned group,float ox,float oz) {
    QlcgCaveSegment *s=c->segs+segment;
    const QlcgCaveSegment *seg=local->segs+segment;
    unsigned key=segment+group*QLCG_CAVE_MAX_SEGS;
    uint32_t seed=element_seed(c,key,0);
    float dx=seg->bx-seg->ax,dz=seg->bz-seg->az,length=hypotf(dx,dz);
    if(length<1.5f || s->ore_count<2)return false;
    float old_x=(float)((double)s->ore_anchor_x-ox),old_z=(float)((double)s->ore_anchor_z-oz);
    float old_t=((old_x-seg->ax)*dx+(old_z-seg->az)*dz)/(length*length);
    float max_size=3+.5f*floorf(5*ore_random(seed^0x424f4459u));
    int pieces=s->ore_count;
    if(group) {
        int local_grade=(pieces-5)/2;
        pieces=qlcg_clampi(2+(int)(7*ore_random(seed^0x91u))+local_grade,2,QLCG_ORE_MAX_ELEMENTS);
    }
    const float along[]={0,-.15f,.15f,-.30f,.30f,-.44f,.44f};
    const float aside[]={0,.22f,-.22f};
    for(unsigned i=0;i<sizeof(along)/sizeof(*along);i++) for(unsigned j=0;j<sizeof(aside)/sizeof(*aside);j++) {
        float target=group==1?.18f:group==2?.82f:old_t;
        float t=qlcg_clampf(target+along[i],.08f,.92f);
        float x=seg->ax+t*dx-dz/length*seg->rx*aside[j];
        float z=seg->az+t*dz+dx/length*seg->rx*aside[j];
        if(!group && !i && !j){x=old_x;z=old_z;}
        float y,sample=qlcg_lerpf(seg->ay,seg->by,t)+(seg->fissure_axis?.05f:.75f)*seg->ry;
        if(!ore_floor(local,x,z,sample,&y))continue;
        for(float diameter=max_size;diameter>=3;diameter-=.5f) {
            if(!ore_clear(c,ox,oz,x,y,z,diameter*.50f) ||
               !boulder_site(w,local,ox,oz,x,y,z,diameter))continue;
            float ax=group?(float)((double)ox+x):s->ore_anchor_x;
            float az=group?(float)((double)oz+z):s->ore_anchor_z;
            QlcgOreBody *body=s->ores+group;
            *body=(QlcgOreBody){.anchor_x=ax,.anchor_y=group?y:s->ore_y,.anchor_z=az,
                .x_offset=(float)((double)ox+x-ax),.y=y,.z_offset=(float)((double)oz+z-az),
                .diameter=diameter,.yaw=QLCG_TAU*ore_random(seed^0x594157u),.kind=s->ore_kind,
                .count=(uint8_t)pieces};
            place_hints(w,c,local,body,key,ox,oz,x,z,seg->ry*.67f);
            if(body->hint_count)return true;
            *body=(QlcgOreBody){0};
        }
    }
    return false;
}

static void place_lone_ore(const MacroWorld *w,QlcgCave *c,const QlcgCave *local,unsigned segment,
                           float ox,float oz) {
    QlcgCaveSegment *s=c->segs+segment;
    QlcgOreBody *body=s->ores;
    if(body->count || !s->ore_count || ore_random(element_seed(c,segment,0)^0x4c4f4e45u)>.26f)return;
    float x=(float)((double)s->ore_anchor_x-ox),z=(float)((double)s->ore_anchor_z-oz),y=s->ore_y;
    if(!ore_clear(c,ox,oz,x,y,z,.48f) || !dry_floor(w,local,ox,oz,x,y,z,.56f) ||
       !element_site(w,local,ox,oz,x,y,z,.53f))return;
    *body=(QlcgOreBody){.anchor_x=s->ore_anchor_x,.anchor_y=y,.anchor_z=s->ore_anchor_z,
                       .y=y,.kind=s->ore_kind,.hint_count=1};
}

static bool anchor_cave_ores(const MacroWorld *w,QlcgCave *c) {
    if(!w->cave_geology || c->kind==CAVE_KIND_CIV_TUNNEL || c->kind==CAVE_KIND_HAND_EDIT) return false;
    bool anchored=false;
    for(int i=0;i<c->seg_count;i++) {
        QlcgCaveSegment *s=c->segs+i;
        if(c->landform && (s->water_kind || s->fissure_axis || s->feature==CAVE_SEG_WINDOW ||
           s->feature==CAVE_SEG_JOINT || (s->feature!=CAVE_SEG_SHELF && s->rx<3.7f)))continue;
        float dx=s->bx-s->ax,dz=s->bz-s->az,length=hypotf(dx,dz);
        if(length<1.5f) continue;
        uint32_t seed=c->id^((uint32_t)(i+1)*0x9e3779b9u);
        float t=.32f+.36f*ore_random(seed);
        float x=qlcg_lerpf(s->ax,s->bx,t),z=qlcg_lerpf(s->az,s->bz,t);
        float y=qlcg_lerpf(s->ay,s->by,t)+(s->fissure_axis?.05f:.74f)*s->ry;
        QlcgCaveOreKind kind=grade(w,s,x,y,z,seed);
        if(!kind) continue;
        float direction=seed&1u?1.0f:-1.0f;
        const float offsets[]={.57f,-.57f,.3f,-.3f};
        for(int side=0;side<4;side++) {
            float lateral=direction*offsets[side]*s->rx/length;
            float nx=x-dz*lateral,nz=z+dx*lateral;
            bool overlaps=false;
            for(int j=0;j<i;j++) {
                const QlcgCaveSegment *prior=c->segs+j;
                if(prior->ore_kind && hypotf(nx-prior->ax-prior->ore_dx,nz-prior->az-prior->ore_dz)<1.65f &&
                    fabsf(y-prior->ore_y)<3) overlaps=true;
            }
            if(!overlaps && ore_anchor(w,c,s,nx,y,nz,kind)) { anchored=true; break; }
        }
    }
    return anchored && c->seg_count>0;
}

bool qlcg_cave_ore_has_any(const MacroWorld *w,const QlcgCave *c) {
    if(!w || !c || !c->portal_count || !c->seg_count) return false;
    QlcgCave tmp=*c;
    if(!anchor_cave_ores(w,&tmp)) return false;
    float ox=tmp.segs[0].ax,oz=tmp.segs[0].az;
    QlcgCave local=tmp;
    qlcg_cave_translate(&local,-(double)ox,-(double)oz);
    for(unsigned i=0;i<tmp.seg_count;i++) {
        fill_cluster_mode(w,&tmp,&local,i,ox,oz,true);
        if(tmp.segs[i].ore_count>=2) return true;
    }
    return false;
}

void qlcg_cave_ore_place(const MacroWorld *w,QlcgCave *c) {
    if(!anchor_cave_ores(w,c)) return;
    float ox=c->segs[0].ax,oz=c->segs[0].az;
    QlcgCave local=*c;
    qlcg_cave_translate(&local,-(double)ox,-(double)oz);
    /* 主簇沿用旧锚点和片数 */
    for(unsigned i=0;i<c->seg_count;i++) fill_cluster_mode(w,c,&local,i,ox,oz,false);
    if(c->landform)for(unsigned i=0;i<c->seg_count;i++) {
        if(c->segs[i].feature==CAVE_SEG_SHELF)place_body(w,c,&local,i,0,ox,oz);
    }
    for(unsigned i=0;i<c->seg_count;i++) {
        if(c->segs[i].feature!=CAVE_SEG_SHELF)place_body(w,c,&local,i,0,ox,oz);
    }
    for(unsigned i=0;i<c->seg_count;i++) {
        QlcgCaveSegment *s=c->segs+i;
        if(!s->ores[0].count || hypotf(s->bx-s->ax,s->bz-s->az)<11 ||
           (s->ore_count<4 && ore_random(element_seed(c,i,0)^0x52494348u)>.50f))continue;
        for(unsigned group=1;group<QLCG_ORE_GROUPS;group++)place_body(w,c,&local,i,group,ox,oz);
    }
    for(unsigned i=0;i<c->seg_count;i++)place_lone_ore(w,c,&local,i,ox,oz);
}

typedef struct {
    double anchor_x,anchor_z,x,z;
    QlcgOreBody body;
    unsigned live,count;
    bool hints;
} OreCluster;

static bool read_cluster(const MacroWorld *w,const QlcgCave *c,unsigned key,
                          double ox,double oz,OreCluster *out) {
    unsigned segment=key%QLCG_CAVE_MAX_SEGS;
    if(!w || !c || key>=QLCG_ORE_KEYS || segment>=c->seg_count) return false;
    const QlcgCaveSegment *s=c->segs+segment;
    const QlcgOreBody *site=&s->ores[(key%QLCG_ORE_BODY_KEYS)/QLCG_CAVE_MAX_SEGS];
    bool hints=key>=QLCG_ORE_BODY_KEYS;
    unsigned count=hints?site->hint_count:site->count;
    if(!count || !site->kind) return false;
    double x=site->anchor_x,z=site->anchor_z,period=w->circumference;
    if(qlcg_world_flat(w) && w->columns>0 && period>0) {
        period+=period/w->columns;
        z+=round((oz+s->az-z)/period)*period;
    }
    if(period>0) x+=round((ox+s->ax-x)/period)*period;
    unsigned spent=qlcg_cave_deposit_mask(w,c->id,(uint8_t)key,(float)x,(float)z);
    unsigned live=((1u<<count)-1u)&~spent;
    *out=(OreCluster){.anchor_x=x,.anchor_z=z,.x=x+site->x_offset,.z=z+site->z_offset,
                     .body=*site,.live=live,.count=count,.hints=hints};
    return live!=0;
}

static void piece_offset(const OreCluster *cluster,unsigned element,double *x,double *z) {
    const QlcgOreBody *body=&cluster->body;
    if(cluster->hints) {
        const QlcgOreOffset *p=body->hints+element;
        *x=p->x/(double)HINT_GRID;*z=p->z/(double)HINT_GRID;
    } else {
        float a,b;
        qlcg_ore_boulder_center(body->count,element,&a,&b);
        double c=cosf(body->yaw),s=sinf(body->yaw);
        *x=(c*a-s*b)*body->diameter;*z=(s*a+c*b)*body->diameter;
    }
}

static QlcgCaveOreInfo cluster_piece(const QlcgCave *c,unsigned key,unsigned element,const OreCluster *cluster) {
    const QlcgOreBody *body=&cluster->body;
    double x,z;
    piece_offset(cluster,element,&x,&z);
    float scale=body->diameter,y=body->y,yaw=body->yaw;
    int model;
    if(cluster->hints) {
        uint32_t seed=element_seed(c,key,element);
        scale=.29f+.24f*ore_random(seed);
        yaw=QLCG_TAU*ore_random(seed^0x59u);
        y+=body->hints[element].y/(float)HINT_GRID;
        model=ROCK_ORE_CLUSTER_BASE+(seed&1u)*ROCK_ORE_KINDS+body->kind-1;
    } else model=qlcg_ore_boulder_model(body->kind-1,body->count,element);
    return (QlcgCaveOreInfo){
        .wx=(float)(cluster->x+x),.wy=y,.wz=(float)(cluster->z+z),
        .anchor_x=(float)cluster->anchor_x,.anchor_y=body->anchor_y,.anchor_z=(float)cluster->anchor_z,
        .model_x=(float)cluster->x,.model_y=body->y,.model_z=(float)cluster->z,.diameter=body->diameter,
        .scale=scale,.yaw=yaw,.segment=(uint8_t)key,.element=(uint8_t)element,
        .count=(uint8_t)cluster->count,.kind=(QlcgCaveOreKind)body->kind,.mask=(uint8_t)CAVE_ORE_MASK(body->kind),
        .archetype=(uint16_t)model
    };
}

bool qlcg_cave_ore_element(const MacroWorld *w,const QlcgCave *c,unsigned segment,unsigned element,
                           QlcgCaveOreInfo *out) {
    OreCluster cluster;
    if(element>=QLCG_ORE_MAX_ELEMENTS || !read_cluster(w,c,segment,0,0,&cluster) || !(cluster.live&(1u<<element)))
        return false;
    if(out) *out=cluster_piece(c,segment,element,&cluster);
    return true;
}

bool qlcg_cave_ore_node(const MacroWorld *w,const QlcgCave *c,unsigned segment,QlcgCaveOreInfo *out) {
    OreCluster cluster;
    if(!read_cluster(w,c,segment,0,0,&cluster)) return false;
    unsigned element=0;
    while(!(cluster.live&(1u<<element))) element++;
    if(out) *out=cluster_piece(c,segment,element,&cluster);
    return true;
}

bool qlcg_cave_mine_summary(const MacroWorld *w,const QlcgCave *c,QlcgCaveOreInfo *out) {
    QlcgCaveOreInfo result={0};
    unsigned mask=0;
    float best=0;
    for (unsigned i=0;c && i<QLCG_ORE_KEYS;i++) {
        QlcgCaveOreInfo node;
        if (!qlcg_cave_ore_node(w,c,i,&node)) continue;
        mask|=node.mask;
        float score=ore_random(c->id^((i+1)*0x9e3779b9u)^0x5645494eu)+(i<QLCG_ORE_BODY_KEYS?2:0);
        if (!result.kind || score>best) { result=node;best=score; }
    }
    result.mask=(uint8_t)mask;
    if (out) *out=result;
    return result.kind!=CAVE_ORE_NONE;
}

InventoryItem qlcg_cave_ore_item(QlcgCaveOreKind ore) {
    static const InventoryItem items[]={INV_ITEM_NONE,INV_ITEM_COAL,INV_ITEM_COPPER_ORE,INV_ITEM_IRON_ORE};
    return (unsigned)ore<sizeof(items)/sizeof(*items)?items[ore]:INV_ITEM_NONE;
}

static bool exposed(const RegionData *reg,float x,float y,float z,float scale,float ground) {
    return ground>=y+scale &&
        qlcg_cave_cavity_at(reg,x,y+scale*.58f,z,NULL)>=.05f &&
        qlcg_cave_cavity_at(reg,x,y-.14f,z,NULL)<.04f;
}
static bool body_visible(const RegionData *reg,float x,float y,float z,float scale,float ground) {
    return ground>=y+scale*.5f && qlcg_cave_cavity_at(reg,x,y+scale*.20f,z,NULL)>.05f;
}

static bool find_cluster(const MacroWorld *w,uint32_t id,unsigned segment,CavePoint anchor,
                         const RegionData *reg,QlcgCave *cave,OreCluster *cluster) {
    for(int i=0;reg->caves && i<reg->caves->count;i++) {
        const QlcgCave *c=reg->caves->caves+i;
        if(c->id!=id || !read_cluster(w,c,segment,reg->center_x,reg->center_z,cluster)) continue;
        float dx=(float)(cluster->anchor_x-anchor.x),dz=(float)(cluster->anchor_z-anchor.z);
        dx=qlcg_world_dx_f(w,dx);
        if(fabsf(dx)>.55f || fabsf(dz)>.55f || fabsf(cluster->body.anchor_y-anchor.y)>.08f) continue;
        *cave=*c;
        return true;
    }
    return false;
}

static bool probe_cluster(const MacroWorld *w,uint32_t id,unsigned segment,CavePoint anchor,
                          QlcgCave *cave,OreCluster *cluster) {
    if(!w || !w->height || segment>=QLCG_ORE_KEYS ||
       !isfinite(anchor.x) || !isfinite(anchor.y) || !isfinite(anchor.z) ||
       fabsf(anchor.x)>1e8f || fabsf(anchor.z)>1e8f) return false;
    RegionData reg={.center_x=(floor(anchor.x/CHUNK_SIZE)+.5)*CHUNK_SIZE,
                    .center_z=(floor(anchor.z/CHUNK_SIZE)+.5)*CHUNK_SIZE};
    reg.caves=qlcg_chunk_caves_build(w,&reg,NULL);
    bool found=find_cluster(w,id,segment,anchor,&reg,cave,cluster);
    qlcg_chunk_caves_free(reg.caves);
    return found;
}

bool qlcg_cave_ore_cluster_available(const MacroWorld *w,uint32_t id,unsigned segment,CavePoint anchor) {
    QlcgCave cave;
    OreCluster cluster;
    return probe_cluster(w,id,segment,anchor,&cave,&cluster);
}

static void piece_from_eye(const MacroWorld *w,const OreCluster *cluster,unsigned element,
                           CavePoint eye,float relative[3]) {
    double dx,dz;
    piece_offset(cluster,element,&dx,&dz);
    dx=(eye.x-cluster->x)-dx;
    dx=qlcg_world_dx_d(w,dx);
    relative[0]=(float)dx;
    relative[2]=(float)((eye.z-cluster->z)-dz);
}

static float ore_ray_distance(const QlcgCaveOreInfo *node,const float relative[3],const float ray[3],float limit) {
    float x=relative[0],y=relative[1],z=relative[2];
    if(hypotf(x,z)>limit+2*node->scale)return limit;
    const RockGeometry *g=qlcg_rock_geometry(node->archetype,ROCK_FORM_OUTCROP,1,1);
    if(!g) return limit;
    float scale=qlcg_outcrop_instance_scale(node->archetype,node->scale,g->radius);
    float t=qlcg_clampf(-(x*ray[0]+z*ray[2])/fmaxf(.0001f,ray[0]*ray[0]+ray[2]*ray[2]),0,limit);
    if(hypotf(x+t*ray[0],z+t*ray[2])>g->radius*scale ||
       fminf(y,y+ray[1]*limit)>g->height*scale || fmaxf(y,y+ray[1]*limit)<g->bottom*scale)return limit;
    float c=cosf(node->yaw),s=sinf(node->yaw);
    const float o[]={(x*c+z*s)/scale,y/scale,(z*c-x*s)/scale};
    const float d[]={(ray[0]*c+ray[2]*s)/scale,ray[1]/scale,(ray[2]*c-ray[0]*s)/scale};
    return qlcg_ray_mesh_hit(g->positions,g->indices,g->index_count,o,d,limit);
}

typedef struct {
    CaveProbe *probe;
    CavePoint from;
    const float *ray;
    float limit;
    uint32_t id;
    QlcgCaveOreInfo target;
    bool blocked;
} OreSight;

static void sight_rocks(const QlcgCave *c,void *context) {
    OreSight *s=context;
    if(s->blocked || !c->seg_count || c->min_y>s->from.y+s->limit || c->max_y<s->from.y-s->limit)return;
    const MacroWorld *w=s->probe->world;
    for(unsigned key=0;key<QLCG_ORE_KEYS;key++) {
        OreCluster cluster;
        if(!read_cluster(w,c,key,0,0,&cluster))continue;
        for(unsigned j=0;j<cluster.count;j++) {
            if(!(cluster.live&(1u<<j)))continue;
            QlcgCaveOreInfo node=cluster_piece(c,key,j,&cluster);
            if(c->id==s->id && key==s->target.segment && j==s->target.element &&
               fabsf(node.anchor_x-s->target.anchor_x)<.55f && fabsf(node.anchor_z-s->target.anchor_z)<.55f)continue;
            float relative[3];
            piece_from_eye(w,&cluster,j,s->from,relative);relative[1]=s->from.y-node.wy;
            if(ore_ray_distance(&node,relative,s->ray,s->limit)>=s->limit)continue;
            CavePoint p={node.wx,node.wy,node.wz};
            (void)qlcg_cave_probe_air(s->probe,p,NULL);
            const RegionData *reg=&s->probe->chunk;
            float x=(float)(p.x-reg->center_x),z=(float)(p.z-reg->center_z),ground;
            qlcg_cave_sample_ground(w,p.x,p.z,&ground,NULL);
            bool visible=cluster.hints?exposed(reg,x,p.y,z,node.scale,ground):body_visible(reg,x,p.y,z,node.scale,ground);
            if(visible){s->blocked=true;return;}
        }
    }
}

static bool visible_ore_ray(CaveProbe *probe,uint32_t id,QlcgCaveOreInfo node,CavePoint from,
                            const float relative[3],const float displacement[3],float reach) {
    float length=sqrtf(qlcg_dot3(displacement,displacement));
    if(length<.001f || !isfinite(length))return false;
    float ray[]={displacement[0]/length,displacement[1]/length,displacement[2]/length};
    float limit=fminf(reach,length+.01f);
    float hit=ore_ray_distance(&node,relative,ray,limit);
    if(hit>=limit)return false;
    int steps=(int)ceilf(hit/.15f);
    for(int i=0;i<steps;i++) {
        float t=hit*(float)i/steps;
        CavePoint p={from.x+ray[0]*t,from.y+ray[1]*t,from.z+ray[2]*t};
        if(!(qlcg_cave_probe_air(probe,p,NULL)>0))return false;
    }
    OreSight sight={.probe=probe,.from=from,.ray=ray,.limit=hit,.id=id,.target=node};
    double r=hit+3;
    qlcg_cave_visit(probe->world,from.x-r,from.z-r,from.x+r,from.z+r,true,sight_rocks,&sight);
    return !sight.blocked;
}

int qlcg_cave_ore_reachable_element(const MacroWorld *w,uint32_t id,unsigned segment,QlcgCaveOreKind kind,
                                   CavePoint anchor,CavePoint from,float reach) {
    QlcgCave cave;
    OreCluster cluster;
    if(!kind || !isfinite(reach) || reach<=0 || !probe_cluster(w,id,segment,anchor,&cave,&cluster) ||
       cluster.body.kind!=kind) return -1;
    reach=fminf(reach,8);
    CaveProbe probe={.world=w};
    int best=-1;
    for(unsigned element=0;element<cluster.count;element++) {
        if(!(cluster.live&(1u<<element))) continue;
        QlcgCaveOreInfo node=cluster_piece(&cave,segment,element,&cluster);
        float relative[3];
        piece_from_eye(w,&cluster,element,from,relative);relative[1]=from.y-node.wy;
        float dx=-relative[0],dz=-relative[2],dy=node.scale*(cluster.hints?.58f:.24f)-relative[1];
        float length=hypotf(hypotf(dx,dz),dy);
        if(!isfinite(length) || length>reach) continue;
        CavePoint target={from.x+dx,from.y+dy,node.wz};
        node.anchor_x+=target.x-node.wx;
        node.wx=target.x;
        float water;
        qlcg_cave_probe_air(&probe,target,&water);
        if(water>node.wy+.22f) continue;
        float ground;
        qlcg_cave_sample_ground(w,target.x,target.z,&ground,NULL);
        float lx=(float)(target.x-probe.chunk.center_x),lz=(float)(target.z-probe.chunk.center_z);
        bool clear=cluster.hints?exposed(&probe.chunk,lx,node.wy,lz,node.scale,ground):
                                body_visible(&probe.chunk,lx,node.wy,lz,node.scale,ground);
        if(!clear)continue;
        static const float offsets[][3]={{0,0,0},{0,.14f,0},{0,-.12f,0},
            {-.13f,0,0},{.13f,0,0},{0,0,-.13f},{0,0,.13f}};
        for(unsigned i=0;i<sizeof(offsets)/sizeof(*offsets);i++) {
            float aim[]={dx+offsets[i][0]*node.scale,dy+offsets[i][1]*node.scale,dz+offsets[i][2]*node.scale};
            if(!visible_ore_ray(&probe,id,node,from,relative,aim,reach))continue;
            best=(int)element;reach=length;break;
        }
    }
    qlcg_cave_probe_close(&probe);
    return best;
}

static void ore_props(RegionData *reg,const MacroWorld *w,bool route) {
    if(!reg->caves) return;
    double extent=.5*CHUNK_SIZE+(route?3:0);
    for(int i=0;i<reg->caves->count;i++) {
        const QlcgCave *c=reg->caves->caves+i;
        for(unsigned j=0;j<QLCG_ORE_KEYS;j++) {
            OreCluster cluster;
            if(!read_cluster(w,c,j,reg->center_x,reg->center_z,&cluster)) continue;
            double cx=cluster.x-reg->center_x,cz=cluster.z-reg->center_z;
            /* 整簇归中心区块，散矿各自归块 */
            if(!cluster.hints && (cx<-extent || cx>=extent ||
                                     cz<-extent || cz>=extent))continue;
            for(unsigned element=0;element<cluster.count;element++) {
                if(!(cluster.live&(1u<<element))) continue;
                QlcgCaveOreInfo node=cluster_piece(c,j,element,&cluster);
                double dx,dz;
                piece_offset(&cluster,element,&dx,&dz);
                float x=(float)(cx+dx),z=(float)(cz+dz);
                if(cluster.hints && (x<-extent || x>=extent || z<-extent || z>=extent))continue;
                float ground;
                if(reg->heights) ground=qlcg_region_height_at(reg,x,z);
                else qlcg_cave_sample_ground(w,reg->center_x+x,reg->center_z+z,&ground,NULL);
                if(cluster.hints?!exposed(reg,x,node.wy,z,node.scale,ground):
                                 !body_visible(reg,x,node.wy,z,node.scale,ground))continue;
                PropInstance *p=qlcg_region_append_rock(reg);
                if(!p) return;
                *p=(PropInstance){.x=x,.y=node.wy,.z=z,.ore_anchor_x=node.anchor_x,.ore_anchor_z=node.anchor_z,
                    .scale_x=node.scale,.scale_y=node.scale,.scale_z=node.scale,
                    .rot_y=node.yaw,.archetype=node.archetype,
                    .ore_cave=c->id,.ore_segment=(uint8_t)j,.ore_element=(uint8_t)element};
            }
        }
    }
}

void qlcg_cave_ore_props(RegionData *reg,const MacroWorld *w) {
    ore_props(reg,w,false);
}

void qlcg_cave_ore_route_props(RegionData *reg,const MacroWorld *w) {
    ore_props(reg,w,true);
}
