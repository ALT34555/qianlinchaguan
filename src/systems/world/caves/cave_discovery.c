#include "cave_sites_internal.h"
#include "cave_ore.h"
#include "world_caves_internal.h"
#include "systems/world/world_coords.h"
#include "systems/world/world_infinite.h"
#include "systems/world/surface/surface_stream.h"
#include "core/binary.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DISCOVERY_LIMIT=1048576 };

CaveDiscovery qlcg_cave_site_key(const MacroWorld *w,const QlcgCave *c) {
    double x=c->seg_count?c->segs[0].ax:c->portal_x[0];
    double z=c->seg_count?c->segs[0].az:c->portal_z[0];
    x=qlcg_world_wrap_x_d(w,x);
    return (CaveDiscovery){.id=c->id,.kind=c->kind,.x=(int32_t)floor((x+.125)/32),
                           .z=(int32_t)floor((z+.125)/32)};
}
CaveDiscovery qlcg_cave_hand_key(const MacroWorld *w,int x,int y,int z) {
    QlcgCave mouth={.kind=CAVE_KIND_HAND_EDIT,
        .id=qlcg_hash_u32((uint32_t)x*73856093u^(uint32_t)z*19349663u^(uint32_t)y*83492791u),
        .portal_x={(float)x},.portal_z={(float)z}};
    return qlcg_cave_site_key(w,&mouth);
}
static int compare(CaveDiscovery a,CaveDiscovery b) {
    if(a.id!=b.id)return a.id<b.id?-1:1;
    if(a.kind!=b.kind)return a.kind-b.kind;
    if(a.x!=b.x)return a.x<b.x?-1:1;
    return (a.z>b.z)-(a.z<b.z);
}
static int find_record(const CaveDiscoveries *d,CaveDiscovery key) {
    int lo=0,hi=d?d->count:0;
    while(lo<hi) {
        int m=lo+(hi-lo)/2;
        if(compare(d->records[m],key)<0)lo=m+1;else hi=m;
    }
    return lo;
}
const CaveDiscovery *qlcg_cave_discoveries(const MacroWorld *w,int *count) {
    const CaveDiscoveries *d=w?w->cave_discoveries:NULL;
    if(count)*count=d?d->count:0;
    return d && d->count?d->records:NULL;
}
unsigned qlcg_cave_known_key(const MacroWorld *w,CaveDiscovery key) {
    const CaveDiscoveries *d=w->cave_discoveries;
    int at=find_record(d,key);
    return d && at<d->count && !compare(d->records[at],key)?d->records[at].flags:0;
}
unsigned qlcg_cave_known(const MacroWorld *w,const QlcgCave *c) {
    return qlcg_cave_known_key(w,qlcg_cave_site_key(w,c));
}
bool qlcg_cave_entrance_known(const MacroWorld *w,CaveDiscovery key,int portal,CavePoint p) {
    return (qlcg_cave_known_key(w,key)&(1u<<portal)) &&
           qlcg_world_chunk_explored(w,(int)floorf(p.x/32),(int)floorf(p.z/32));
}
bool qlcg_cave_record(MacroWorld *w,const QlcgCave *c,unsigned flags) {
    if(!flags || w->opt.play_mode!=PLAY_MODE_SURVIVAL)return false;
    CaveDiscovery key=qlcg_cave_site_key(w,c);
    CaveDiscoveries *d=w->cave_discoveries;
    int at=find_record(d,key);
    if(d && at<d->count && !compare(d->records[at],key)) {
        uint8_t combined=d->records[at].flags|(uint8_t)flags;
        if(combined!=d->records[at].flags) {
            d->records[at].flags=combined;
            w->cave_discovery_revision++;
        }
        return true;
    }
    if(!d || d->count==d->cap) {
        bool empty=d==NULL;
        int cap=d?d->cap*2:8;
        if(cap>DISCOVERY_LIMIT)return false;
        CaveDiscoveries *grown=realloc(d,sizeof(*d)+(size_t)cap*sizeof(key));
        if(!grown)return false;
        if(empty)grown->count=0;
        d=w->cave_discoveries=grown;d->cap=cap;
    }
    key.flags=(uint8_t)flags;
    memmove(d->records+at+1,d->records+at,(size_t)(d->count-at)*sizeof(key));
    d->records[at]=key;d->count++;
    w->cave_discovery_revision++;
    return true;
}
void qlcg_cave_forget_route(MacroWorld *w,uint32_t id) {
    CaveDiscoveries *d=w->cave_discoveries;
    if(!d)return;
    for(int i=0;i<d->count;i++) {
        if(d->records[i].id!=id || d->records[i].kind!=CAVE_KIND_CIV_TUNNEL)continue;
        memmove(d->records+i,d->records+i+1,(size_t)(--d->count-i)*sizeof(*d->records));
        w->cave_discovery_revision++;
        break;
    }
}
static void fields(QlCodec *io,CaveDiscovery *r) {
    r->id=(uint32_t)qlcg_io_uint(io,r->id,4);
    r->x=qlcg_io_i32(io,r->x);r->z=qlcg_io_i32(io,r->z);
    r->kind=(uint8_t)qlcg_io_uint(io,r->kind,1);
    r->flags=(uint8_t)qlcg_io_uint(io,r->flags,1);
}
bool qlcg_cave_discovery_write(FILE *file,const MacroWorld *w) {
    const CaveDiscoveries *d=w?w->cave_discoveries:NULL;
    if(!d || !d->count)return true;
    long start=qlcg_section_begin(file,"CDV1");
    if(start<0)return false;
    QlCodec io=qlcg_codec(file,false,UINT64_MAX);
    qlcg_io_uint(&io,d->count,4);
    for(int i=0;i<d->count;i++){CaveDiscovery r=d->records[i];fields(&io,&r);}
    return io.ok && qlcg_section_finish(file,start);
}
bool qlcg_cave_discovery_read(FILE *file,long limit,MacroWorld *w) {
    long pos=ftell(file),end;char tag[4];
    if(pos<0 || pos>limit)return false;
    if(pos!=limit && (limit-pos<4 || fread(tag,1,4,file)!=4 || fseek(file,pos,SEEK_SET)))return false;
    if(pos==limit || memcmp(tag,"CDV1",4)) {
        if(w && w->cave_discoveries){
            free(w->cave_discoveries);w->cave_discoveries=NULL;w->cave_discovery_revision++;
        }
        return true;
    }
    if(!qlcg_section_open(file,"CDV1",limit,&end))return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if(!io.ok || !count || count>DISCOVERY_LIMIT || io.limit!=4+14ull*count)return false;
    CaveDiscoveries *fresh=w?malloc(sizeof(*fresh)+(size_t)count*sizeof(CaveDiscovery)):NULL;
    if(w && !fresh)return false;
    CaveDiscovery prior={0};
    for(unsigned i=0;i<count;i++){
        CaveDiscovery r={0};fields(&io,&r);
        if(!io.ok || r.kind>CAVE_KIND_POND || !r.flags || r.flags>7 ||
           llabs((long long)r.x)>3125001 || llabs((long long)r.z)>3125001 ||
           (i && compare(prior,r)>=0)){free(fresh);return false;}
        prior=r;if(fresh)fresh->records[i]=r;
    }
    if(fresh){
        fresh->cap=fresh->count=(int)count;
        free(w->cave_discoveries);w->cave_discoveries=fresh;w->cave_discovery_revision++;
    }
    return true;
}

typedef struct {
    MacroWorld *w;
    const RegionData *reg;
    CaveProbe probe;
    CavePoint eye;
    double offset_x,offset_z;
} Observer;
static float air(Observer *v,CavePoint p) {
    if(!v->reg)return qlcg_cave_probe_air(&v->probe,p,NULL);
    return qlcg_cave_air_at(v->reg,(float)(p.x-v->offset_x),p.y,(float)(p.z-v->offset_z));
}
static bool in_sight(Observer *v,CavePoint p,float radius) {
    CavePoint a=v->eye;
    float dx=p.x-a.x,dy=p.y-a.y,dz=p.z-a.z,dist=sqrtf(dx*dx+dy*dy+dz*dz);
    if(dist>radius || !isfinite(dist))return false;
    int steps=(int)ceilf(dist/.65f);
    for(int i=0;i<=steps;i++) {
        float t=steps?(float)i/steps:0;
        if(!(air(v,(CavePoint){a.x+dx*t,a.y+dy*t,a.z+dz*t})>-.08f))return false;
    }
    return true;
}
static void observe_site(const QlcgCave *c,void *context) {
    Observer *v=context;
    unsigned known=qlcg_cave_known(v->w,c);
    for(int i=0;i<c->portal_count;i++) {
        unsigned flag=1u<<i;
        CavePoint p={c->portal_x[i],c->portal_y[i]+1,c->portal_z[i]};
        if(!(known&flag) && in_sight(v,p,c->portal_r[i]+12) && qlcg_cave_record(v->w,c,flag))
            qlcg_world_reveal_chunk(v->w,(int)floorf(p.x/32),(int)floorf(p.z/32));
    }
    if(known&CAVE_DISC_ORE_NODE || !c->seg_count)return;
    float cover;
    if(v->reg)cover=qlcg_region_height_at(v->reg,(float)(v->eye.x-v->offset_x),(float)(v->eye.z-v->offset_z));
    else qlcg_cave_sample_ground(v->w,v->eye.x,v->eye.z,&cover,NULL);
    if(!isfinite(cover) || v->eye.y>=cover-.15f || !(air(v,v->eye)>0))return;
    for(unsigned key=0;key<QLCG_ORE_KEYS;key++) {
        QlcgCaveOreInfo ore;
        if(!qlcg_cave_ore_node(v->w,c,key,&ore))continue;
        unsigned count=ore.count,first=ore.element;
        for(unsigned j=first;j<count;j++) {
            if(j!=first && !qlcg_cave_ore_element(v->w,c,key,j,&ore))continue;
            if(in_sight(v,(CavePoint){ore.wx,ore.wy+.3f,ore.wz},14)) {
                qlcg_cave_record(v->w,c,CAVE_DISC_ORE_NODE);return;
            }
        }
    }
}
void qlcg_cave_discover_at(MacroWorld *w,float wx,float eye_y,float wz) {
    if(!w || w->opt.play_mode!=PLAY_MODE_SURVIVAL || (!w->cave_geology && !w->cave_works))return;
    Observer v={.w=w,.eye={wx,eye_y,wz},.probe={.world=w}};
    qlcg_cave_visit(w,wx-24,wz-24,wx+24,wz+24,true,observe_site,&v);
    qlcg_cave_probe_close(&v.probe);
}
void qlcg_cave_observe(const MacroWorld *w,const RegionData *reg,float x,float y,float z) {
    if(!w || !reg || w->opt.play_mode!=PLAY_MODE_SURVIVAL)return;
    double wx=reg->center_x+(double)x,wz=reg->center_z+(double)z;
    MacroWorld *owner=qlcg_infinite_resolve(w,wx,wz,&wx,&wz);
    if(!owner)return;
    Observer v={.w=owner,.reg=reg,.eye={(float)wx,y,(float)wz},.offset_x=wx-x,.offset_z=wz-z};
    qlcg_cave_visit(owner,wx-24,wz-24,wx+24,wz+24,true,observe_site,&v);
}
void qlcg_cave_discover_ore(MacroWorld *w,const RegionData *reg,uint32_t id,float wx,float wz) {
    if(!w || !reg || w->opt.play_mode!=PLAY_MODE_SURVIVAL)return;
    float cx,cz;
    const RegionData *chunk=qlcg_region_chunk_at(reg,(float)(wx-reg->center_x),(float)(wz-reg->center_z),&cx,&cz);
    if(!chunk || !chunk->caves)return;
    double ox,oz;
    MacroWorld *owner=qlcg_infinite_resolve(w,chunk->center_x,chunk->center_z,&ox,&oz);
    if(!owner)return;
    for(int i=0;i<chunk->caves->count;i++) {
        QlcgCave c=chunk->caves->caves[i];
        if(c.id==id && c.seg_count){qlcg_cave_translate(&c,ox,oz);qlcg_cave_record(owner,&c,CAVE_DISC_ORE_NODE);break;}
    }
}
