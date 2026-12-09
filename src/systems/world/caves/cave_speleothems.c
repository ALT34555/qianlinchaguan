#include "cave_speleothems.h"
#include "world_caves.h"
#include "cave_works.h"
#include "cave_water.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/contract/world_prop_edit.h"
#include "systems/world/surface/surface_sample.h"
#include "systems/model/rocks/rock_material.h"
#include "systems/model/rocks/rock_def.h"
#include "core/math_util.h"
#include <math.h>

static float variation(uint32_t seed) {
    return (float)(qlcg_hash_u32(seed)>>8)*(1.0f/16777216.0f);
}

static bool rooted(const RegionData *reg, float x, float y, float z, float rockward, float size,float *sky) {
    float rock=y+.15f*rockward, air=y-(.30f+.47f*size)*rockward;
    return qlcg_cave_cavity_at(reg,x,rock,z,NULL)<0 &&
           qlcg_cave_cavity_at(reg,x,air,z,sky)>.035f &&
           qlcg_cave_base_at(reg,x,y+.52f*rockward,z)<0 &&
           qlcg_cave_base_at(reg,x,y-.52f*rockward,z)>0;
}

static bool blocks_walkway(const QlcgCave *c,float x,float floor,float z,float size) {
    float reserve=.97f+.42f*size;
    for(unsigned i=0;i<c->seg_count;i++) {
        const QlcgCaveSegment *s=c->segs+i;
        float dx=s->bx-s->ax,dz=s->bz-s->az;
        float along=((x-s->ax)*dx+(z-s->az)*dz)/fmaxf(.01f,dx*dx+dz*dz);
        float t=qlcg_clampf(along,0,1);
        if(fabsf(floor-qlcg_lerpf(s->ay,s->by,t))>1.8f) continue;
        float ox=x-(s->ax+t*dx),oz=z-(s->az+t*dz);
        if(ox*ox+oz*oz<reserve*reserve) return true;
    }
    return false;
}

static bool place(RegionData *reg, const QlcgCave *c, float x, float z, float mid, float yaw,
                  SpeleothemKind kind, float size, uint32_t seed) {
    float edge=.5f*CHUNK_SIZE;
    if(x<-edge || x>=edge || z<-edge || z>=edge || qlcg_cave_portal_overlap(reg,x,z,.7f)) return true;

    float floor,ceiling;
    if(!qlcg_cave_column(reg,x,z,mid,0,&floor,&ceiling) || !isfinite(ceiling)) return true;
    float span=ceiling-floor;
    if(span<3 || ceiling>qlcg_region_height_at(reg,x,z)-.55f) return true;
    bool hanging=kind!=SPELEOTHEM_STALAGMITE;
    size=fminf(size,hanging?fminf(span*.43f,span-2.2f):span*.28f);
    if(size<.48f || (!hanging && blocks_walkway(c,x,floor,z,size))) return true;

    float direction=hanging?1.f:-1.f, rim=hanging?ceiling:floor;
    float root=rim+direction*(hanging?.23f:.16f);
    float sky;
    if(!rooted(reg,x,rim,z,direction,size,&sky)) return true;
    if(kind==SPELEOTHEM_CURTAIN) {
        float ox=cosf(yaw)*size*.40f, oz=sinf(yaw)*size*.40f;
        if(!rooted(reg,x+ox,rim,z+oz,1,size,NULL) && !rooted(reg,x-ox,rim,z-oz,1,size,NULL)) return true;
    }

    PropInstance *p=qlcg_region_append_rock(reg);
    if(!p) return false;
    unsigned variant=qlcg_hash_u32(seed)%ROCK_SPELEOTHEM_VARIANTS;
    *p=(PropInstance){.x=x,.y=root,.z=z,.scale_x=size,.scale_y=size,.scale_z=size,.rot_y=yaw,
        .archetype=(uint16_t)(ROCK_SPELEOTHEM_BASE+kind*ROCK_SPELEOTHEM_VARIANTS+variant),
        .cave_sky=(uint8_t)lroundf(qlcg_clampf(sky,0,1)*255),
        .r=.67f,.g=.54f,.b=.40f};
    return true;
}

static bool decorate_hall(RegionData *reg,const QlcgCave *c,unsigned segment) {
    const QlcgCaveSegment *s=c->segs+segment;
    float dx=s->bx-s->ax,dz=s->bz-s->az,length=hypotf(dx,dz);
    if(length<2 || s->rx<2.8f || s->ry<1.7f) return true;
    float ux=dx/length,uz=dz/length,bearing=atan2f(dz,dx);
    unsigned stations=length<13?2:3;
    for(unsigned i=0;i<stations;i++) for(unsigned bank=0;bank<2;bank++) {
        uint32_t seed=c->id^(segment+1)*0x85ebca6bu^(i+1)*0xc2b2ae35u^(bank+1)*0x27d4eb2du;
        float t=.22f+.56f*(i+(variation(seed)-.5f)*.33f)/(stations-1);
        float x=s->ax+dx*t,z=s->az+dz*t;
        float mid=qlcg_lerpf(s->ay,s->by,t)+.75f*s->ry;
        float side=fmaxf(1.82f,s->rx*(.56f+.09f*variation(seed^0x741u)))*(bank?-1:1);
        x-=uz*side;
        z+=ux*side;

        for(unsigned j=0;j<3;j++) {
            uint32_t salt=seed^(j+1)*0x9e3779b9u;
            float along=j==0?0:(.69f+.55f*variation(salt))*(j==1?-1:1);
            float spread=(variation(salt^0x273u)-.45f)*.73f;
            float px=x+ux*along-uz*spread,pz=z+uz*along+ux*spread;
            float spin=variation(salt^0x180u)*QLCG_TAU;
            float rise=j==0?1.23f+.78f*variation(salt^0x827u):.64f+.53f*variation(salt^0x538u);
            if(!place(reg,c,px,pz,mid,spin,SPELEOTHEM_STALAGMITE,rise,salt)) return false;

            bool drape=j==0 && (i+bank)%2==0;
            float drop=j==0?1.85f+1.15f*variation(salt^0x910u):.85f+.81f*variation(salt^0x243u);
            float yaw=drape?bearing+(variation(salt^0xb113u)-.5f)*.38f:spin;
            if(!place(reg,c,px+.23f*ux,pz+.23f*uz,mid,yaw,
                      drape?SPELEOTHEM_CURTAIN:SPELEOTHEM_STALACTITE,drop,salt^0x314u)) return false;
        }
    }
    return true;
}

void qlcg_cave_speleothem_props(RegionData *reg) {
    if(!reg || !reg->caves || !reg->heights) return;
    for(int i=0;i<reg->caves->count;i++) {
        const QlcgCave *c=reg->caves->caves+i;
        if(c->landform!=CAVE_FORM_PILLAR_HALL && c->secondary_form!=CAVE_FORM_PILLAR_HALL) continue;
        for(unsigned j=0;j<c->seg_count;j++)
            if(c->segs[j].feature==CAVE_SEG_HALL && !decorate_hall(reg,c,j)) return;
    }
}

void qlcg_cave_gravel_props(RegionData *reg,const MacroWorld *w,int season) {
    if(!reg->caves || !reg->caves->has_river)return;
    for(int i=0;i<reg->caves->count;i++) {
        const QlcgCave *c=reg->caves->caves+i;
        if(c->landform!=CAVE_FORM_RIVER)continue;
        int stone[]={qlcg_rock_pick(ROCK_SIZE_SMALL,c->id),qlcg_rock_pick(ROCK_SIZE_SMALL,qlcg_hash_u32(c->id))};
        for(int j=0;j<c->seg_count;j++) {
            const QlcgCaveSegment *s=c->segs+j;
            if(s->feature!=CAVE_SEG_BANK)continue;
            float dx=s->bx-s->ax,dz=s->bz-s->az,len=hypotf(dx,dz);
            if(len<2)continue;
            for(unsigned k=0;k<24;k++) {
                uint32_t seed=qlcg_hash_u32(c->id^(j+1)*0x9e3779b9u^k*0x85ebca6bu);
                float t=(k<12?.28f:.76f)+(variation(seed)-.5f)*.28f;
                float side=(.60f+.32f*variation(seed^0x72696du))*s->rx*(k<12?-1.f:1.f);
                float x=s->ax+t*dx-dz/len*side,z=s->az+t*dz+dx/len*side;
                if(x<-.5f*CHUNK_SIZE || x>=.5f*CHUNK_SIZE || z<-.5f*CHUNK_SIZE || z>=.5f*CHUNK_SIZE)continue;
                float ref=qlcg_lerpf(s->ay,s->by,t),floor,ceiling,sky,water;
                if(!qlcg_cave_column(reg,x,z,ref+.25f,1.3f,&floor,&ceiling) || fabsf(floor-ref)>1.10f ||
                   !isfinite(ceiling) || ceiling-floor<1.6f || !rooted(reg,x,floor,z,-1,.22f,&sky))continue;
                if(blocks_walkway(c,x,floor,z,.26f) ||
                   (qlcg_cave_river_section(c,x,floor+.12f,z,&water)>=0 && water>floor+.12f))continue;
                int model=stone[k%2];
                if(model<0 || (w->chunk_deltas && qlcg_chd_prop_state(w,reg->center_x+x,reg->center_z+z,
                    CHD_PROP_ROCK_BASE+model)==CHD_PROP_REMOVED))continue;
                PropInstance *p=qlcg_region_add_rock(reg,model,x,z,floor,seed,season);
                if(!p)return;
                float width=.11f+.26f*variation(seed^0x73697au);
                p->scale_y*=width/fmaxf(.01f,p->scale_x);
                p->scale_x=p->scale_z=width;
                p->cave_gravel=1;p->cave_sky=(uint8_t)lroundf(255*qlcg_clampf(sky,0,1));
            }
        }
    }
}
