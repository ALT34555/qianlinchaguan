#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "building_pack.h"
#include "items/items.h"
#include "core/binary.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

enum { HEADER_SIZE=12, ROW_SIZE=24, MAX_ROWS=65536, MAX_MESH=32*1024*1024 };

static uint32_t read_u32(const uint8_t *bytes) {
    return bytes[0]|((uint32_t)bytes[1]<<8)|((uint32_t)bytes[2]<<16)|((uint32_t)bytes[3]<<24);
}

static void restore_mesh(uint8_t *raw, const uint8_t *planes, unsigned vertices,
                         unsigned indices, unsigned width,unsigned stride) {
    for(unsigned i=0;i<vertices;i++) {
        for(unsigned lane=0;lane<stride;lane++) raw[i*stride+lane]=planes[lane*vertices+i];
    }
    raw+=vertices*stride;
    planes+=vertices*stride;
    uint32_t index=0;
    for(unsigned i=0;i<indices;i++) {
        uint32_t delta=0;
        for(unsigned lane=0;lane<width;lane++) delta|=(uint32_t)planes[lane*indices+i]<<(8*lane);
        index+=delta;
        for(unsigned lane=0;lane<width;lane++) raw[i*width+lane]=(uint8_t)(index>>(8*lane));
    }
}

static bool read_at(FILE *file, long offset, void *buffer, size_t size) {
    return !fseek(file,offset,SEEK_SET) && fread(buffer,1,size,file)==size;
}

static void clear_recipe_index(void);
static bool read_packed(FILE *file,long file_size,unsigned offset,unsigned vertices,
                        unsigned indices,unsigned width,unsigned stride,unsigned size,uint8_t *raw);

#include "building_vertex_pack.inc"
#include "building_instance_pack.inc"

static bool read_packed(FILE *file, long file_size, unsigned offset, unsigned vertices,
                        unsigned indices, unsigned width,unsigned stride,unsigned size,uint8_t *raw) {
    uint8_t header[HEADER_SIZE], row[ROW_SIZE];
    if(file_size<HEADER_SIZE || !read_at(file,0,header,sizeof(header))) return false;
    unsigned count=read_u32(header+4), raw_size=read_u32(header+8);
    if(!count || count>MAX_ROWS) return false;
    unsigned index_end=HEADER_SIZE+ROW_SIZE*count;
    if(index_end>(unsigned)file_size ||
       raw_size>QLCG_FILE_LIMIT || offset>raw_size || size>raw_size-offset) return false;
    unsigned lo=0, hi=count;
    while(lo<hi) {
        unsigned mid=lo+(hi-lo)/2;
        if(!read_at(file,HEADER_SIZE+ROW_SIZE*mid,row,sizeof(row))) return false;
        unsigned model_offset=read_u32(row);
        if(model_offset<offset) {lo=mid+1;continue;}
        if(model_offset>offset) {hi=mid;continue;}
        unsigned payload=read_u32(row+12), encoded=read_u32(row+16), crc=read_u32(row+20);
        if(read_u32(row+4)!=vertices || read_u32(row+8)!=indices || !encoded || encoded>size ||
           payload<index_end || payload>(unsigned)file_size || encoded>(unsigned)file_size-payload) return false;
        bool ok;
        if(encoded==size) {
            ok=read_at(file,payload,raw,size);
        } else {
            uint8_t *compressed=malloc(encoded), *planes=malloc(size);
            ok=compressed && planes && read_at(file,payload,compressed,encoded) &&
                qlcg_inflate_raw(compressed,encoded,planes,size);
            if(ok) restore_mesh(raw,planes,vertices,indices,width,stride);
            free(planes);
            free(compressed);
        }
        return ok && qlcg_crc32(0,raw,size)==crc;
    }
    return false;
}

static unsigned char *read_building_pack(const char *name,unsigned offset,unsigned vertices,
                                         unsigned indices,bool wide,unsigned stride) {
    unsigned width=wide?4:2;
    uint64_t size=(uint64_t)stride*vertices+(uint64_t)width*indices;
    if(!name || offset<4 || offset>QLCG_FILE_LIMIT || !vertices || (!wide && vertices>65536) ||
       !indices || indices%3 || size>MAX_MESH)
        return NULL;
    FILE *file=qlcg_platform_fopen(name,"rb");
    if(!file) return NULL;
    uint8_t magic[4], *raw=NULL;
    long file_size=qlcg_file_size(file);
    if(file_size>=4 && file_size<=QLCG_FILE_LIMIT && fread(magic,1,4,file)==4) {
        bool instanced=!memcmp(magic,stride==27?"BCI1":wide?"BVI2":"BVI1",4);
        RecipeLocation recipe={0};
        if(instanced && !find_recipe(file,(unsigned)file_size,offset,&recipe)) {
            fclose(file);
            return NULL;
        }
        if(instanced) file_size=recipe.dict_start;
        if(stride==12 && !memcmp(magic,wide?"BLM2":"BLM1",4) && (uint64_t)offset+size<=(uint64_t)file_size) {
            raw=malloc((size_t)size);
            if(raw && !read_at(file,offset,raw,(size_t)size)) {free(raw);raw=NULL;}
        } else if((instanced && stride==27) || !memcmp(magic,stride==27?"BCF1":wide?"BLZ2":"BLZ1",4)) {
            raw=malloc((size_t)size);
            if(raw && !read_packed(file,file_size,offset,vertices,indices,width,stride,(unsigned)size,raw)) {
                free(raw);
                raw=NULL;
            }
        } else if(stride==12 && (instanced || !memcmp(magic,wide?"BVP2":"BVP1",4))) {
            raw=read_vertex_pack(file,name,file_size,offset,vertices,indices,width,(unsigned)size);
        }
        if(raw && recipe.row.stored && !restore_recipe(file,&recipe,raw,vertices,indices,width,stride,(unsigned)size)) {
            free(raw);
            raw=NULL;
        }
    }
    fclose(file);
    return raw;
}

unsigned char *qlcg_building_pack_read(const char *name,unsigned offset,unsigned vertices,unsigned indices,bool wide) {
    return read_building_pack(name,offset,vertices,indices,wide,12);
}

unsigned char *qlcg_building_float_pack_read(const char *name,unsigned offset,unsigned vertices,unsigned indices) {
    return read_building_pack(name,offset,vertices,indices,true,27);
}
