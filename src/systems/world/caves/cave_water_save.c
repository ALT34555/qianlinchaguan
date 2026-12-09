#include "cave_water_internal.h"
#include "core/binary.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { RECORD_LIMIT=1048576, REACH_LIMIT=65536 };
static bool record_fields(QlCodec *io,WaterRecord *r) {
    r->p.x=qlcg_io_i32(io,r->p.x);r->p.y=qlcg_io_i32(io,r->p.y);r->p.z=qlcg_io_i32(io,r->p.z);
    r->volume=qlcg_io_f64(io,r->volume);
    r->pocket=qlcg_io_bool(io,r->pocket);
    return io->ok && llabs((long long)r->p.x)<=100000000 && llabs((long long)r->p.z)<=100000000 &&
        r->p.y>=QLCG_WORLD_MIN_Y-2 && r->p.y<=QLCG_WORLD_MAX_Y+2 && isfinite(r->volume) &&
        r->volume>=0 && r->volume<=1e12;
}
static bool reach_fields(QlCodec *io,WaterReach *r) {
    r->station.cell=qlcg_io_i32(io,r->station.cell);r->station.source=qlcg_io_i32(io,r->station.source);
    r->station.arc=qlcg_io_f32(io,r->station.arc);r->supply=qlcg_io_f32(io,r->supply);
    r->capacity=qlcg_io_f32(io,r->capacity);r->stored=qlcg_io_f32(io,r->stored);
    r->taken=qlcg_io_f32(io,r->taken);r->x=qlcg_io_f32(io,r->x);r->z=qlcg_io_f32(io,r->z);
    return io->ok && r->station.cell>=0 && r->station.source>=QLCG_RIVER_STATION_MACRO && r->station.source!=0 && r->station.source<=12 &&
        isfinite(r->station.arc) && r->station.arc>=0 && r->station.arc<1e8 &&
        isfinite(r->supply) && r->supply>=0 && r->supply<1e9 && isfinite(r->capacity) &&
        r->capacity>0 && r->capacity<=1e10 && isfinite(r->stored) && r->stored>=0 && r->stored<=r->capacity &&
        isfinite(r->taken) && fabs(r->taken)<1e10 && isfinite(r->x) && fabs(r->x)<=1e8 && isfinite(r->z) && fabs(r->z)<=1e8;
}
static int cmp_record(const void *left,const void *right) {
    const WaterRecord *a=left,*b=right;
    if(a->p.x!=b->p.x)return a->p.x<b->p.x?-1:1;
    if(a->p.y!=b->p.y)return a->p.y<b->p.y?-1:1;
    if(a->p.z!=b->p.z)return a->p.z<b->p.z?-1:1;
    return (int)a->pocket-(int)b->pocket;
}
static int cmp_reach(const void *left,const void *right) {
    const WaterReach *a=left,*b=right;
    if(a->station.cell!=b->station.cell)return a->station.cell<b->station.cell?-1:1;
    if(a->station.source!=b->station.source)return a->station.source<b->station.source?-1:1;
    return (a->station.arc>b->station.arc)-(a->station.arc<b->station.arc);
}
static bool changed_reach(const WaterReach *r){
    return fabs(r->stored-r->capacity)>.00001 || fabs(r->taken)>.00001;
}
bool qlcg_cave_water_write(FILE *file,const MacroWorld *w) {
    CaveWaterWorld *s=w?w->cave_water:NULL;
    if(!s)return true;
    if(s->dirty && !qlcg_water_graph_rebuild((MacroWorld *)w,s))return false;
    if(s->dirty){
        s->settled=false;s->dirty=false;s->revision++;s->topology++;
        s->surface=qlcg_world_terrain_revision(w);s->delta=w->delta_version;
    }
    const WaterGraph *g=&s->graph;
    int records=s->saved_count,reaches=0;
    for(int i=0;i<g->basin_count;i++)if(fabs(g->basins[i].baseline-g->basins[i].volume)>.00001)records++;
    for(int i=0;i<s->reach_count;i++)if(changed_reach(s->reaches+i))reaches++;
    if(!records && !reaches)return true;
    if(records>RECORD_LIMIT || reaches>REACH_LIMIT)return false;
    WaterRecord *rs=records?calloc(records,sizeof(*rs)):NULL;
    WaterReach *rv=reaches?calloc(reaches,sizeof(*rv)):NULL;
    if((records&&!rs)||(reaches&&!rv)){free(rs);free(rv);return false;}
    int n=0,k=0;
    for(int i=0;i<g->basin_count;i++){
        const WaterBasin *b=g->basins+i;
        if(fabs(b->baseline-b->volume)>.00001)rs[n++]=(WaterRecord){b->anchor,b->volume,false};
    }
    for(int i=0;i<s->saved_count;i++)rs[n++]=s->saved[i];
    for(int i=0;i<s->reach_count;i++)if(changed_reach(s->reaches+i))rv[k++]=s->reaches[i];
    if(n>1)qsort(rs,n,sizeof(*rs),cmp_record);
    if(k>1)qsort(rv,k,sizeof(*rv),cmp_reach);
    records=0;
    for(int i=0;i<n;i++){
        if(records && !cmp_record(rs+records-1,rs+i))rs[records-1].volume+=rs[i].volume;
        else rs[records++]=rs[i];
    }
    long start=qlcg_section_begin(file,"CWT1");bool ok=start>=0;
    if(ok){
        QlCodec io=qlcg_codec(file,false,UINT64_MAX);
        qlcg_io_f64(&io,s->clock);qlcg_io_uint(&io,records,4);qlcg_io_uint(&io,reaches,4);
        for(int i=0;i<records && ok;i++)ok=record_fields(&io,rs+i);
        for(int i=0;i<reaches && ok;i++)ok=reach_fields(&io,rv+i);
        ok=ok && io.ok && qlcg_section_finish(file,start);
    }
    free(rs);free(rv);return ok;
}
bool qlcg_cave_water_read(FILE *file,long limit,MacroWorld *w) {
    long pos=ftell(file);char tag[4];
    if(pos<0 || pos>limit)return false;
    if(pos<limit && (limit-pos<4 || fread(tag,1,4,file)!=4 || fseek(file,pos,SEEK_SET)))return false;
    if(pos==limit || memcmp(tag,"CWT1",4)){if(w)qlcg_cave_water_free(w);return true;}
    long end;
    if(!qlcg_section_open(file,"CWT1",limit,&end))return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    double ms=qlcg_io_f64(&io,0);
    unsigned records=(unsigned)qlcg_io_uint(&io,0,4),reaches=(unsigned)qlcg_io_uint(&io,0,4);
    if(!isfinite(ms) || !io.ok || records>RECORD_LIMIT || reaches>REACH_LIMIT || (!records && !reaches) ||
        21ull*records+36ull*reaches!=io.limit-io.bytes)return false;
    CaveWaterWorld *state=w?calloc(1,sizeof(*state)):NULL;
    if(w && !state)return false;
    if(state){
        state->clock=ms;state->clock_set=true;state->dirty=state->restoring=true;
        if(records && !qlcg_cave_reserve((void**)&state->saved,&state->saved_cap,records,sizeof(*state->saved)))goto fail;
        if(reaches && !qlcg_cave_reserve((void**)&state->reaches,&state->reach_cap,reaches,sizeof(*state->reaches)))goto fail;
    }
    WaterRecord last={0};WaterReach prior={0};
    for(unsigned i=0;i<records;i++){
        WaterRecord r={0};if(!record_fields(&io,&r) || (i && cmp_record(&last,&r)>=0))goto fail;
        last=r;
        if(state)state->saved[state->saved_count++]=r;
    }
    for(unsigned i=0;i<reaches;i++){
        WaterReach r={0};if(!reach_fields(&io,&r) || (i && cmp_reach(&prior,&r)>=0) || (w && r.station.cell>=w->cell_count))goto fail;
        prior=r;
        if(state){qlcg_water_route(state,w,&r);state->reaches[state->reach_count++]=r;}
    }
    if(!io.ok || ftell(file)!=end)goto fail;
    if(w){qlcg_cave_water_free(w);w->cave_water=state;}
    return true;
fail:
    if(state){free(state->inputs);free(state->saved);free(state->reaches);free(state);}
    return false;
}
