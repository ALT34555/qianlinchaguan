#include "world_water_claims_internal.h"
#include "systems/world/hydrology/hydrology_types.h"
#include "systems/world/hydrology/hydrology_sources.h"
#include "systems/world/settlement/world_claims.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void sea_fields(QlCodec *io,QlcgSeaRun *run) {
    run->x=qlcg_io_i32(io,run->x);
    run->z=qlcg_io_i32(io,run->z);
    run->length=qlcg_io_i32(io,run->length);
    run->faction=(uint16_t)qlcg_io_uint(io,run->faction,2);
}

static void entry_fields(QlCodec *io,QlcgWaterEntry *entry) {
    QlcgWaterKey *key=&entry->target.key;
    key->x=qlcg_io_i32(io,key->x);
    key->z=qlcg_io_i32(io,key->z);
    key->body=qlcg_io_i32(io,key->body);
    key->piece=qlcg_io_i32(io,key->piece);
    key->shape=(uint32_t)qlcg_io_uint(io,key->shape,4);
    key->kind=(uint8_t)qlcg_io_uint(io,key->kind,1);
    entry->target.x=qlcg_io_f64(io,entry->target.x);
    entry->target.z=qlcg_io_f64(io,entry->target.z);
    uint16_t faction=(uint16_t)qlcg_io_uint(io,entry->faction<0?UINT16_MAX:(uint16_t)entry->faction,2);
    entry->faction=faction==UINT16_MAX?QLCG_WATER_UNOWNED:faction;
}

bool qlcg_water_claims_write(FILE *file,const MacroWorld *w) {
    size_t seas,count;
    const QlcgSeaRun *runs=qlcg_water_sea_runs(w,&seas);
    const QlcgWaterEntry *entries=qlcg_water_entries(w,&count);
    uint64_t size=8u+(uint64_t)seas*14u+(uint64_t)count*39u;
    if (size>QLCG_FILE_LIMIT || count>QLCG_MAX_CHUNK_CLAIMS) return false;
    long start=qlcg_section_begin_ver(file,"SEAR",1);
    if (start<0) return false;
    QlCodec io=qlcg_codec(file,false,size);
    qlcg_io_uint(&io,seas,4);
    qlcg_io_uint(&io,count,4);
    for (size_t i=0;i<seas && io.ok;i++) {
        QlcgSeaRun run=runs[i];
        sea_fields(&io,&run);
    }
    for (size_t i=0;i<count && io.ok;i++) {
        QlcgWaterEntry entry=entries[i];
        entry_fields(&io,&entry);
    }
    return io.ok && io.bytes==size && qlcg_section_finish(file,start);
}

static bool chunk_inside(int x,int z,int width,bool flat) {
    int half=width/2,depth=flat?half:width/4;
    return width>0 && x>=-half && x<half && z>=-depth && z<depth;
}

static bool entry_valid(const QlcgWaterEntry *entry,int width,int cells,bool flat,char owners[MAX_FACTIONS][17]) {
    const QlcgWaterTarget *target=&entry->target;
    const QlcgWaterKey *key=&target->key;
    int faction=entry->faction;
    double extent=(double)width*CHUNK_SIZE*.5,depth=flat?extent:extent*.5;
    if ((faction!=QLCG_WATER_UNOWNED && ((unsigned)faction>=MAX_FACTIONS || !owners[faction][0])) ||
        !isfinite(target->x) || !isfinite(target->z) || target->x < -extent || target->x>extent ||
        target->z < -depth || target->z>depth) return false;
    if (key->kind==WATER_KIND_RIVER)
        return (unsigned)key->x<(unsigned)cells && (key->z==QLCG_RIVER_STATION_MACRO ||
            (key->z>=1 && key->z<=SOURCE_RIVER_LIMIT)) && key->body==0 && key->piece>=0 && key->piece<width*4;
    return (key->kind==WATER_KIND_SEA || key->kind==WATER_KIND_LAKE || key->kind==WATER_KIND_STATIC) &&
        chunk_inside(key->x,key->z,width,flat) && (int)floor(target->x/CHUNK_SIZE)==key->x &&
        (int)floor(target->z/CHUNK_SIZE)==key->z && key->body>=0 &&
        (key->kind!=WATER_KIND_SEA || !key->body) && !key->piece && !key->shape;
}

bool qlcg_water_claims_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt,
                            char owners[MAX_FACTIONS][17]) {
    long end;
    if (!qlcg_section_open_ver(file,"SEAR",limit,1,NULL,&end)) return false;
    long pos=ftell(file);
    if (pos<0 || end-pos<8) return false;
    uint64_t size=(uint64_t)(end-pos);
    QlCodec io=qlcg_codec(file,true,size);
    uint32_t seas=(uint32_t)qlcg_io_uint(&io,0,4),count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>QLCG_MAX_CHUNK_CLAIMS || size!=8u+(uint64_t)seas*14u+(uint64_t)count*39u) return false;
    WorldCreatorOptions dims=*opt;
    qlcg_sync_creator_dimensions(&dims);
    bool flat=dims.map_mode==WORLD_MAP_INFINITE;
    int width=w && w->equator_chunks>0?w->equator_chunks:dims.equator_chunks;
    int cells=w?w->cell_count:dims.columns*(flat?dims.columns:dims.columns/2);
    QlcgSeaRun *runs=w && seas?malloc((size_t)seas*sizeof(*runs)):NULL;
    QlcgWaterEntry *entries=w && count?malloc((size_t)count*sizeof(*entries)):NULL;
    bool ok=!w || ((!seas || runs) && (!count || entries));
    QlcgSeaRun prev={0};
    for (uint32_t i=0;i<seas && ok;i++) {
        QlcgSeaRun run={0};
        sea_fields(&io,&run);
        ok=io.ok && chunk_inside(run.x,run.z,width,flat) && run.length>0 &&
            run.length<=width/2-run.x && run.faction<MAX_FACTIONS && owners[run.faction][0] &&
            (!i || run.z>prev.z || (run.z==prev.z && run.x>=prev.x+prev.length));
        if (ok && runs) runs[i]=run;
        prev=run;
    }
    QlcgWaterEntry previous={0};
    for (uint32_t i=0;i<count && ok;i++) {
        QlcgWaterEntry entry={0};
        entry_fields(&io,&entry);
        ok=io.ok && entry_valid(&entry,width,cells,flat,owners) &&
            (!i || qlcg_water_compare_keys(&previous.target.key,&entry.target.key)<0);
        if (ok && entries) entries[i]=entry;
        previous=entry;
    }
    if (ok && w) {
        struct QlcgWaterClaims *claims=qlcg_water_claims_ensure(w);
        ok=claims!=NULL;
        if (ok) {
            free(claims->sea); free(claims->entries);
            claims->sea=runs; claims->sea_count=seas; claims->sea_seeded=true;
            claims->entries=entries; claims->count=claims->capacity=count;
            qlcg_water_sea_index(claims);
            memset(claims->explicit_count,0,sizeof(claims->explicit_count));
            for (size_t i=0;i<count;i++) if (entries[i].faction>=0) claims->explicit_count[entries[i].faction]++;
            runs=NULL; entries=NULL;
            qlcg_water_district_changed(w);
        }
    }
    free(runs); free(entries);
    return ok && io.bytes==size;
}
