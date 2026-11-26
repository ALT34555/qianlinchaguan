#include "cave_deposits.h"
#include "cave_works_internal.h"
#include "world_infinite.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {uint32_t id;int32_t cx,cz;uint8_t segment,mask;} Deposit;
typedef struct CaveDeposits {int count,cap;Deposit entries[];} CaveDeposits;
enum { DEPOSIT_LIMIT=1048576 };
static int compare(Deposit a,Deposit b) {
    if(a.id!=b.id)return a.id<b.id?-1:1;
    if(a.segment!=b.segment)return a.segment-b.segment;
    if(a.cx!=b.cx)return a.cx<b.cx?-1:1;
    return (a.cz>b.cz)-(a.cz<b.cz);
}
static MacroWorld *locate(const MacroWorld *w,Deposit *key,float x,float z,int *at) {
    double lx,lz;
    if(key->segment>=QLCG_ORE_KEYS || !isfinite(x) || !isfinite(z) || !w || !(w->circumference>0))return NULL;
    MacroWorld *plane=qlcg_infinite_resolve(w,x,z,&lx,&lz);
    if(!plane || fabs(lx)>1e8 || fabs(lz)>1e8)return NULL;
    key->cx=(int32_t)floor((qlcg_cave_wrap_x(plane,lx)+.125)/32);
    key->cz=(int32_t)floor((lz+.125)/32);
    const CaveDeposits *d=plane->cave_deposits;
    int lo=0,hi=d?d->count:0;
    while(lo<hi){int mid=lo+(hi-lo)/2;if(compare(d->entries[mid],*key)<0)lo=mid+1;else hi=mid;}
    *at=lo;return plane;
}
uint8_t qlcg_cave_deposit_mask(const MacroWorld *w,uint32_t id,uint8_t segment,float x,float z) {
    Deposit key={.id=id,.segment=segment};int at;
    MacroWorld *owner=locate(w,&key,x,z,&at);
    const CaveDeposits *d=owner?owner->cave_deposits:NULL;
    return d && at<d->count && !compare(d->entries[at],key)?d->entries[at].mask:0;
}
bool qlcg_cave_deposit_spent(const MacroWorld *w,uint32_t id,uint8_t segment,float x,float z) {
    return qlcg_cave_deposit_mask(w,id,segment,x,z)==UINT8_MAX;
}
static bool take_mask(MacroWorld *w,uint32_t id,uint8_t segment,float x,float z,uint8_t mask) {
    Deposit key={.id=id,.segment=segment,.mask=mask};int at;
    MacroWorld *owner=locate(w,&key,x,z,&at);
    if(!owner)return false;
    CaveDeposits *d=owner->cave_deposits;
    if(d && at<d->count && !compare(d->entries[at],key)) {
        if((d->entries[at].mask&mask)==mask)return false;
        d->entries[at].mask|=mask;
    } else {
        if(!d || d->count==d->cap) {
            bool empty=d==NULL;
            if(d && d->count>=DEPOSIT_LIMIT)return false;
            int cap=d?d->cap*2:8;
            if(cap>DEPOSIT_LIMIT)cap=DEPOSIT_LIMIT;
            CaveDeposits *grown=realloc(d,sizeof(*d)+(size_t)cap*sizeof(key));if(!grown)return false;
            if(empty)grown->count=0;
            d=owner->cave_deposits=grown;d->cap=cap;
        }
        memmove(d->entries+at+1,d->entries+at,(size_t)(d->count-at)*sizeof(key));
        d->entries[at]=key;d->count++;
    }
    if(owner->planes)for(size_t i=0;i<owner->planes->count;i++)owner->planes->items[i]->cave_deposit_revision++;
    else owner->cave_deposit_revision++;
    return true;
}
bool qlcg_cave_deposit_take_element(MacroWorld *w,uint32_t id,uint8_t segment,float x,float z,unsigned element) {
    return element<8 && take_mask(w,id,segment,x,z,(uint8_t)(1u<<element));
}
bool qlcg_cave_deposit_take(MacroWorld *w,uint32_t id,uint8_t segment,float x,float z) {
    return take_mask(w,id,segment,x,z,UINT8_MAX);
}
static void fields(QlCodec *io,Deposit *d,bool legacy) {
    d->id=(uint32_t)qlcg_io_uint(io,d->id,4);d->segment=(uint8_t)qlcg_io_uint(io,d->segment,1);
    d->cx=qlcg_io_i32(io,d->cx);d->cz=qlcg_io_i32(io,d->cz);
    d->mask=legacy?UINT8_MAX:(uint8_t)qlcg_io_uint(io,d->mask,1);
}
bool qlcg_cave_deposits_write(FILE *file,const MacroWorld *w) {
    const CaveDeposits *d=w?w->cave_deposits:NULL;
    if(!d || !d->count)return true;
    long start=qlcg_section_begin(file,"MIN3");if(start<0)return false;
    QlCodec io=qlcg_codec(file,false,UINT64_MAX);qlcg_io_uint(&io,d->count,4);
    for(int i=0;i<d->count;i++){Deposit v=d->entries[i];fields(&io,&v,false);}
    return io.ok && qlcg_section_finish(file,start);
}
bool qlcg_cave_deposits_read(FILE *file,long limit,MacroWorld *w) {
    long pos=ftell(file),end;char tag[4]={0};
    if(pos<0 || pos>limit)return false;
    if(pos!=limit && (limit-pos<4 || fread(tag,1,4,file)!=4 || fseek(file,pos,SEEK_SET)))return false;
    bool legacy=!memcmp(tag,"MIN1",4);
    bool expanded=!memcmp(tag,"MIN3",4);
    if(!expanded && !legacy && memcmp(tag,"MIN2",4)) {
        if(w && w->cave_deposits){free(w->cave_deposits);w->cave_deposits=NULL;w->cave_deposit_revision++;}
        return true;
    }
    if(!qlcg_section_open(file,tag,limit,&end))return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    unsigned count=(unsigned)qlcg_io_uint(&io,0,4);
    if(!io.ok || !count || count>DEPOSIT_LIMIT || io.limit!=4+(legacy?13ull:14ull)*count)return false;
    CaveDeposits *fresh=w?malloc(sizeof(*fresh)+(size_t)count*sizeof(Deposit)):NULL;
    if(w && !fresh)return false;
    Deposit prior={0};
    for(unsigned i=0;i<count;i++) {
        Deposit v={0};fields(&io,&v,legacy);
        if(!io.ok || !v.mask || v.segment>=(expanded?QLCG_ORE_KEYS:QLCG_CAVE_MAX_SEGS) || llabs((long long)v.cx)>3125001 ||
           llabs((long long)v.cz)>3125001 || (i && compare(prior,v)>=0)){free(fresh);return false;}
        prior=v;if(fresh)fresh->entries[i]=v;
    }
    if(fresh){fresh->count=fresh->cap=(int)count;free(w->cave_deposits);w->cave_deposits=fresh;w->cave_deposit_revision++;}
    return true;
}
