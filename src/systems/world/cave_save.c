#include "cave_works_internal.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool route_fields(QlCodec *io,CaveRoute *r) {
    unsigned version=(unsigned)qlcg_io_uint(io,1,1);
    r->count=(uint8_t)qlcg_io_uint(io,r->count,1);r->width_q=(uint8_t)qlcg_io_uint(io,r->width_q,1);
    r->height_q=(uint8_t)qlcg_io_uint(io,r->height_q,1);
    if(version!=1 || r->count<2 || r->count>CAVE_ROUTE_POINTS)return false;
    for(int i=0;i<r->count;i++) {
        CavePoint prev=i?r->points[i-1]:(CavePoint){0};
        float base[3]={prev.x,prev.y,prev.z};
        float *coords[3]={&r->points[i].x,&r->points[i].y,&r->points[i].z};
        for(int k=0;k<3;k++) {
            int32_t v=io->reading?0:(int32_t)lroundf((*coords[k]-base[k])*4);
            if(i)v=(int16_t)qlcg_io_uint(io,(uint16_t)v,2);else v=qlcg_io_i32(io,v);
            if(io->reading)*coords[k]=base[k]+v*.25f;
        }
    }
    return io->ok && qlcg_cave_route_valid(r);
}
static unsigned runs_in(const CaveTile *t) {
    unsigned count=0;int last=0;
    for(int n=0;n<512;n++){int v=qlcg_cave_tile_value(t->cells,n);if(v && v!=last)count++;last=v;}
    return count;
}
static void tile_write(QlCodec *io,const CaveTile *t) {
    qlcg_io_i32(io,t->key.x);qlcg_io_i32(io,t->key.z);qlcg_io_i32(io,t->key.y);
    unsigned runs=runs_in(t),mode=0,entries=t->used;
    if(4*runs<2*entries){mode=1;entries=runs;}
    if(128<entries*(mode?4u:2u)){mode=2;entries=0;}
    qlcg_io_uint(io,(mode<<10)|entries,2);
    if(mode==2){qlcg_io_bytes(io,(void*)t->cells,sizeof(t->cells));return;}
    for(int n=0;n<512;){
        int first=n,v=qlcg_cave_tile_value(t->cells,n++);
        if(!v)continue;
        qlcg_io_uint(io,((v-1)<<9)|first,2);
        if(mode){while(n<512 && qlcg_cave_tile_value(t->cells,n)==v)n++;qlcg_io_uint(io,n-first,2);}
    }
}
static bool tile_read(QlCodec *io,CaveTile *t) {
    t->key.x=qlcg_io_i32(io,0);t->key.z=qlcg_io_i32(io,0);t->key.y=qlcg_io_i32(io,0);
    if(t->key.x < -12500000 || t->key.x>12500000 || t->key.z < -12500000 || t->key.z>12500000 ||
       t->key.y<QLCG_WORLD_MIN_Y/8 || t->key.y>QLCG_WORLD_MAX_Y/8)return false;
    unsigned head=(unsigned)qlcg_io_uint(io,0,2),mode=head>>10,count=head&1023;
    if(mode==2){
        if(count)return false;
        qlcg_io_bytes(io,t->cells,sizeof(t->cells));
        for(int n=0;n<512;n++){int v=qlcg_cave_tile_value(t->cells,n);if(v==3)return false;t->used+=v!=0;}
    }else{
        if(mode>1 || !count || count>512)return false;
        unsigned previous=0;
        for(unsigned i=0;i<count;i++){
            unsigned cell=(unsigned)qlcg_io_uint(io,0,2),start=cell&511,length=mode?(unsigned)qlcg_io_uint(io,0,2):1;
            if(cell>1023 || start<previous || !length || start+length>512)return false;
            previous=start+length;
            for(unsigned n=start;n<previous;n++)qlcg_cave_tile_set(t,(int)n,1+(int)(cell>>9));
        }
    }
    return io->ok && t->used;
}
static bool effective_tile(const MacroWorld *w,CaveTile *t) {
    if(!t->filter)return true;
    float x=t->key.x*8.0f,z=t->key.z*8.0f;
    RegionData probe={.center_x=floor(x/32.0)*32+16,.center_z=floor(z/32.0)*32+16};
    QlcgChunkCaves *cc=qlcg_chunk_caves_build(w,&probe,NULL);
    if(!cc)return false;
    bool found=false;
    for(int i=0;i<cc->count;i++){
        QlcgCave *c=cc->caves+i;
        if(c->kind!=CAVE_KIND_HAND_EDIT || c->hand.x!=x-probe.center_x ||
           c->hand.z!=z-probe.center_z || c->hand.y!=t->key.y*8.0f)continue;
        memcpy(t->cells,c->hand.cells,sizeof(t->cells));t->used=0;
        for(int n=0;n<512;n++)t->used+=qlcg_cave_tile_value(t->cells,n)!=0;
        found=true;break;
    }
    qlcg_chunk_caves_free(cc);return found;
}

static bool torch_fields(QlCodec *io,CaveTorch *torch) {
    torch->x=qlcg_io_f32(io,torch->x);
    torch->y=qlcg_io_f32(io,torch->y);
    torch->z=qlcg_io_f32(io,torch->z);
    uint8_t bytes[4]={(uint8_t)torch->nx,(uint8_t)torch->ny,(uint8_t)torch->nz,torch->kind};
    qlcg_io_bytes(io,bytes,sizeof(bytes));
    if(io->reading) {
        torch->nx=(int8_t)(bytes[0]<128?bytes[0]:bytes[0]-256);
        torch->ny=(int8_t)(bytes[1]<128?bytes[1]:bytes[1]-256);
        torch->nz=(int8_t)(bytes[2]<128?bytes[2]:bytes[2]-256);
        torch->kind=bytes[3];
    }
    return io->ok && qlcg_cave_torch_valid(torch);
}

bool qlcg_cave_works_write(FILE *file,const MacroWorld *w) {
    const CaveWorks *e=w->cave_works;
    if(!e || (!e->route_count && !e->tile_count && !e->torch_count))return true;
    long start=-1,counts=0;
    unsigned written=0;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    for(int i=-1;i<e->tile_count;i++){
        CaveTile tile;
        if(i>=0){
            tile=e->tiles[i];
            if(!effective_tile(w,&tile))return false;
            if(!tile.used)continue;
        }else if(!e->route_count && !e->torch_count)continue;
        if(start<0){
            start=qlcg_section_begin_ver(file,"CAV1",e->torch_count?2:1);if(start<0)return false;
            qlcg_io_uint(&io,e->route_count,4);counts=ftell(file);qlcg_io_uint(&io,0,4);
            for(int j=0;j<e->route_count;j++){
                CaveRoute r=e->routes[j];if(!route_fields(&io,&r))return false;
            }
        }
        if(i>=0){tile_write(&io,&tile);written++;}
        if(!io.ok)return false;
    }
    if(start<0)return true;
    if(e->torch_count) {
        qlcg_io_uint(&io,e->torch_count,4);
        for(int i=0;i<e->torch_count;i++) {
            CaveTorch torch=e->torches[i];
            if(!torch_fields(&io,&torch))return false;
        }
    }
    long end=ftell(file);
    if(counts<0 || end<0 || fseek(file,counts,SEEK_SET))return false;
    qlcg_io_uint(&io,written,4);
    return io.ok && !fseek(file,end,SEEK_SET) && qlcg_section_finish(file,start);
}
bool qlcg_cave_works_read(FILE *file,long limit,MacroWorld *w) {
    long pos=ftell(file);
    char tag[4];
    if(pos<0 || pos>limit)return false;
    if(pos<limit && (limit-pos<4 || fread(tag,1,4,file)!=4 || fseek(file,pos,SEEK_SET)))return false;
    if(pos==limit || memcmp(tag,"CAV1",4)){if(w)qlcg_cave_works_free(w);return true;}
    long end;
    uint32_t version;
    if(!qlcg_section_open_ver(file,"CAV1",limit,2,&version,&end))return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    unsigned routes=(unsigned)qlcg_io_uint(&io,0,4),tiles=(unsigned)qlcg_io_uint(&io,0,4);
    if((version==1&&!routes&&!tiles)||routes>CAVE_ROUTE_LIMIT||tiles>CAVE_TILE_LIMIT||
       routes*22ull+tiles*16ull>io.limit-io.bytes)return false;
    CaveWorks *e=w?calloc(1,sizeof(*e)):NULL;if(w && !e)return false;
    for(unsigned i=0;i<routes;i++){
        CaveRoute r={0};if(!route_fields(&io,&r) || (e && !qlcg_cave_append_route(e,&r)))goto failed;
    }
    if(e)qlcg_cave_index_routes(e);
    if(e && !qlcg_cave_reserve((void**)&e->tiles,&e->tile_cap,(int)tiles,sizeof(*e->tiles)))goto failed;
    CaveTileKey last={0};
    for(unsigned i=0;i<tiles;i++){
        CaveTile t={0};if(!tile_read(&io,&t) || (i && qlcg_cave_key_cmp(last,t.key)>=0))goto failed;
        last=t.key;if(e)e->tiles[e->tile_count++]=t;
    }
    if(version==2) {
        unsigned count=(unsigned)qlcg_io_uint(&io,0,4);
        if(!count || count>CAVE_TORCH_LIMIT || count*16ull!=io.limit-io.bytes)goto failed;
        if(e && !qlcg_cave_reserve((void**)&e->torches,&e->torch_cap,(int)count,sizeof(*e->torches)))goto failed;
        for(unsigned i=0;i<count;i++) {
            CaveTorch torch={0};
            if(!torch_fields(&io,&torch))goto failed;
            if(e)e->torches[e->torch_count++]=torch;
        }
    }
    if(!io.ok || io.bytes!=io.limit)goto failed;
    if(w){qlcg_cave_works_free(w);w->cave_works=e;}
    return true;
failed:
    qlcg_cave_work_dispose(e);return false;
}
