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

typedef struct {
    const uint8_t *next, *end;
    uint32_t bits;
    unsigned used;
    bool failed;
} Bits;

typedef struct {
    uint16_t count[16], symbol[288];
    uint16_t fast[512];
} Huffman;

static unsigned read_bits(Bits *io, unsigned size) {
    while(io->used<size) {
        if(io->next==io->end) {io->failed=true;return 0;}
        io->bits|=(uint32_t)*io->next++<<io->used;
        io->used+=8;
    }
    unsigned value=io->bits&((1u<<size)-1);
    io->bits>>=size;
    io->used-=size;
    return value;
}

static bool huffman_build(Huffman *tree, const uint8_t *lengths, unsigned total, bool complete) {
    memset(tree->count,0,sizeof(tree->count));
    for(unsigned i=0;i<total;i++) tree->count[lengths[i]]++;
    uint16_t first[16]={0};
    int remaining=1;
    for(unsigned size=1;size<=15;size++) {
        remaining=remaining*2-tree->count[size];
        if(remaining<0) return false;
        if(size<15) first[size+1]=first[size]+tree->count[size];
    }
    if(remaining && (complete || total-tree->count[0]>1 ||
        (total!=tree->count[0] && tree->count[1]!=1))) return false;
    memset(tree->fast,0,sizeof(tree->fast));
    unsigned codes[10]={0};
    for(unsigned size=2;size<=9;size++) codes[size]=(codes[size-1]+tree->count[size-1])*2;
    for(unsigned i=0;i<total;i++) {
        unsigned size=lengths[i];
        if(size) tree->symbol[first[size]++]=(uint16_t)i;
        if(size && size<=9) {
            unsigned code=codes[size]++, reverse=0;
            for(unsigned bit=0;bit<size;bit++,code>>=1) reverse=(reverse<<1)|(code&1);
            for(unsigned key=reverse;key<512;key+=1u<<size) tree->fast[key]=(uint16_t)((i<<4)|size);
        }
    }
    return true;
}

static int huffman_read(Bits *io, const Huffman *tree) {
    while(io->used<9 && io->next!=io->end) {
        io->bits|=(uint32_t)*io->next++<<io->used;
        io->used+=8;
    }
    if(io->used>=9) {
        unsigned entry=tree->fast[io->bits&511];
        if(entry) {
            unsigned size=entry&15;
            io->bits>>=size;
            io->used-=size;
            return (int)(entry>>4);
        }
    }
    unsigned code=0, first=0, base=0;
    for(unsigned size=1;size<=15;size++) {
        code=code*2+read_bits(io,1);
        if(io->failed) break;
        unsigned count=tree->count[size];
        if(code-first<count) return tree->symbol[base+code-first];
        first=(first+count)*2;
        base+=count;
    }
    return -1;
}

static bool dynamic_trees(Bits *io, Huffman *letters, Huffman *distances) {
    static const uint8_t order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    unsigned literal_count=257+read_bits(io,5);
    unsigned distance_count=1+read_bits(io,5);
    unsigned codes=4+read_bits(io,4);
    if(literal_count>286) return false;
    uint8_t code_lengths[19]={0}, lengths[318];
    for(unsigned i=0;i<codes;i++) code_lengths[order[i]]=(uint8_t)read_bits(io,3);
    Huffman alphabet;
    if(io->failed || !huffman_build(&alphabet,code_lengths,19,true)) return false;
    unsigned total=literal_count+distance_count;
    for(unsigned i=0;i<total;) {
        int code=huffman_read(io,&alphabet);
        if(code<0) return false;
        if(code<16) {
            lengths[i++]=(uint8_t)code;
            continue;
        }
        if(code==16 && !i) return false;
        unsigned repeat=(code==18?11:3)+read_bits(io,code==16?2:code==17?3:7);
        if(io->failed || repeat>total-i) return false;
        memset(lengths+i,code==16?lengths[i-1]:0,repeat);
        i+=repeat;
    }
    return lengths[256] && huffman_build(letters,lengths,literal_count,false) &&
        huffman_build(distances,lengths+literal_count,distance_count,false);
}

static bool fixed_trees(Huffman *letters, Huffman *distances) {
    uint8_t lengths[288], distance_lengths[32];
    memset(lengths,8,144);
    memset(lengths+144,9,112);
    memset(lengths+256,7,24);
    memset(lengths+280,8,8);
    memset(distance_lengths,5,sizeof(distance_lengths));
    return huffman_build(letters,lengths,288,true) && huffman_build(distances,distance_lengths,32,true);
}

static bool inflate_mesh(const uint8_t *input, size_t input_size, uint8_t *output, size_t output_size) {
    static const uint16_t length_base[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const uint16_t distance_base[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    Bits io={.next=input,.end=input+input_size};
    size_t at=0;
    unsigned last;
    do {
        last=read_bits(&io,1);
        unsigned type=read_bits(&io,2);
        if(io.failed) return false;
        if(!type) {
            read_bits(&io,io.used%8);
            unsigned size=read_bits(&io,16), complement=read_bits(&io,16);
            if(io.failed || (size^complement)!=65535 || size>output_size-at ||
               size>(size_t)(io.end-io.next)) return false;
            memcpy(output+at,io.next,size);
            io.next+=size;
            at+=size;
            continue;
        }
        Huffman letters, distances;
        if(type==3 || !(type==1?fixed_trees(&letters,&distances):dynamic_trees(&io,&letters,&distances)))
            return false;
        for(;;) {
            int letter=huffman_read(&io,&letters);
            if(letter<0 || letter>285) return false;
            if(letter==256) break;
            if(letter<256) {
                if(at==output_size) return false;
                output[at++]=(uint8_t)letter;
                continue;
            }
            unsigned key=(unsigned)letter-257;
            unsigned extra=key>=8 && key<28?(key-4)/4:0;
            unsigned length=length_base[key]+read_bits(&io,extra);
            int distance_code=huffman_read(&io,&distances);
            if(distance_code<0 || distance_code>=30) return false;
            extra=distance_code<4?0:(unsigned)distance_code/2-1;
            unsigned distance=distance_base[distance_code]+read_bits(&io,extra);
            if(io.failed || distance>at || length>output_size-at) return false;
            if(distance==1) {
                memset(output+at,output[at-1],length);
            } else {
                unsigned copied=0;
                while(copied<length) {
                    unsigned count=length-copied, available=distance+copied;
                    if(count>available) count=available;
                    memcpy(output+at+copied,output+at-distance,count);
                    copied+=count;
                }
            }
            at+=length;
        }
    } while(!last);
    return io.next==io.end && io.used<8 && at==output_size;
}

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
                inflate_mesh(compressed,encoded,planes,size);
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
