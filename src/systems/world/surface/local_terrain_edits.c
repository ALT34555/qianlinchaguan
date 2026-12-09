#include "local_terrain_edits.h"
#include "systems/world/settlement/world_claims.h"
#include "world_delta.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CLIPPED UINT32_MAX

typedef struct { int cx,cz; uint32_t expires; } EditChunk;
typedef struct { EditChunk *items; unsigned count,capacity; } EditChunks;
struct LocalEditChunks { EditChunks records[MAX_MACRO_DELTAS]; };

static void schedule(MacroWorld *w,uint32_t date) {
    if (date && date!=CLIPPED && (!w->next_delta_expiry || date<w->next_delta_expiry)) w->next_delta_expiry=date;
}

static unsigned find_chunk(const EditChunks *chunks,int cx,int cz) {
    unsigned low=0,high=chunks->count;
    while (low<high) {
        unsigned mid=low+(high-low)/2;
        const EditChunk *item=chunks->items+mid;
        if (item->cz<cz || (item->cz==cz && item->cx<cx)) low=mid+1;
        else high=mid;
    }
    return low;
}

static EditChunks *edit_chunks(MacroWorld *w,int index) {
    return w->local_edit_chunks?&w->local_edit_chunks->records[index]:NULL;
}

static const EditChunks *read_chunks(const MacroWorld *w,int index) {
    return w->local_edit_chunks?&w->local_edit_chunks->records[index]:NULL;
}

static EditChunk *find_existing(EditChunks *chunks,int cx,int cz) {
    if (!chunks) return NULL;
    unsigned at=find_chunk(chunks,cx,cz);
    if (at==chunks->count || chunks->items[at].cx!=cx || chunks->items[at].cz!=cz) return NULL;
    return chunks->items+at;
}

static bool store_chunk(MacroWorld *w,int index,int cx,int cz,uint32_t date) {
    if (!w->local_edit_chunks) {
        w->local_edit_chunks=calloc(1,sizeof(*w->local_edit_chunks));
        if (!w->local_edit_chunks) return false;
    }
    EditChunks *chunks=edit_chunks(w,index);
    unsigned at=find_chunk(chunks,cx,cz);
    if (at<chunks->count && chunks->items[at].cx==cx && chunks->items[at].cz==cz) {
        chunks->items[at].expires=date;
        return true;
    }
    if (chunks->count>=QLCG_MAX_CHUNK_CLAIMS) return false;
    if (chunks->count==chunks->capacity) {
        unsigned capacity=chunks->capacity?chunks->capacity*2:4;
        EditChunk *items=realloc(chunks->items,capacity*sizeof(*items));
        if (!items) return false;
        chunks->items=items;
        chunks->capacity=capacity;
    }
    memmove(chunks->items+at+1,chunks->items+at,(chunks->count-at)*sizeof(*chunks->items));
    chunks->items[at]=(EditChunk){cx,cz,date};
    chunks->count++;
    return true;
}

static QlcgSurfaceBounds edit_bounds(const SparseDeltaRecord *d) {
    bool river=d->type==ENG_TOOL_RIVER;
    double radius=river?d->width_m*1.4:d->radius;
    double ex=river?d->ex:d->wx,ez=river?d->ez:d->wz;
    return (QlcgSurfaceBounds){fmin(d->wx,ex)-radius,fmin(d->wz,ez)-radius,
                               fmax(d->wx,ex)+radius,fmax(d->wz,ez)+radius,false,false};
}

static double distance_to_chunk(double x,double z,double left,double top) {
    double dx=fmax(0,fmax(left-x,x-left-CHUNK_SIZE));
    double dz=fmax(0,fmax(top-z,z-top-CHUNK_SIZE));
    return hypot(dx,dz);
}

static bool stroke_hits_chunk(const SparseDeltaRecord *d,double x,double z) {
    if (d->type!=ENG_TOOL_RIVER) return distance_to_chunk(d->wx,d->wz,x,z)<d->radius;
    double radius=d->width_m*1.4;
    if (distance_to_chunk(d->wx,d->wz,x,z)<radius || distance_to_chunk(d->ex,d->ez,x,z)<radius) return true;
    double dx=(double)d->ex-d->wx,dz=(double)d->ez-d->wz;
    double length_sq=dx*dx+dz*dz;
    if (!length_sq) return false;
    double half=CHUNK_SIZE*.5;
    if (fmax(d->wx,d->ex)>=x && fmin(d->wx,d->ex)<=x+CHUNK_SIZE &&
        fmax(d->wz,d->ez)>=z && fmin(d->wz,d->ez)<=z+CHUNK_SIZE &&
        fabs(dx*(z+half-d->wz)-dz*(x+half-d->wx))<=half*(fabs(dx)+fabs(dz))) return true;
    for (int corner=0;corner<4;corner++) {
        double px=x+(corner&1)*CHUNK_SIZE-d->wx,pz=z+(corner>>1)*CHUNK_SIZE-d->wz;
        double t=fmax(0,fmin(1,(px*dx+pz*dz)/length_sq));
        if (hypot(px-t*dx,pz-t*dz)<radius) return true;
    }
    return false;
}

static bool covers_chunk(const MacroWorld *w,const SparseDeltaRecord *d,QlcgSurfaceBounds bounds,int cx,int cz) {
    double x=(double)cx*CHUNK_SIZE,z=(double)cz*CHUNK_SIZE;
    bounds.wrap_x=true;
    if (!qlcg_surface_bounds_overlap(w,&bounds,x,z,x+CHUNK_SIZE,z+CHUNK_SIZE)) return false;
    if (qlcg_world_flat(w) || w->circumference<=0) return stroke_hits_chunk(d,x,z);
    double period=w->circumference;
    x+=round(((bounds.x0+bounds.x1-CHUNK_SIZE)*.5-x)/period)*period;
    return stroke_hits_chunk(d,x,z) || stroke_hits_chunk(d,x-period,z) || stroke_hits_chunk(d,x+period,z);
}

void qlcg_local_edits_appended(MacroWorld *w,int index) {
    uint32_t date=w->terrain_edit_day;
    w->delta_expires[index]=date?date+QLCG_TERRAIN_KEEP_DAYS:0;
    w->delta_dates_pending|=!date;
    schedule(w,w->delta_expires[index]);
}

void qlcg_local_edits_remove(MacroWorld *w,int first,int end) {
    size_t tail=(size_t)(w->delta_count-end);
    memmove(w->delta_expires+first,w->delta_expires+end,tail*sizeof(*w->delta_expires));
    if (!w->local_edit_chunks) return;
    EditChunks *records=w->local_edit_chunks->records;
    for (int i=first;i<end;i++) free(records[i].items);
    memmove(records+first,records+end,tail*sizeof(*records));
    memset(records+first+tail,0,(size_t)(end-first)*sizeof(*records));
}

void qlcg_local_edits_claim(MacroWorld *w,int cx,int cz,bool claimed,uint32_t day) {
    if (!w->next_delta_expiry && !w->local_edit_chunks) return;
    uint32_t date=day?day+QLCG_TERRAIN_KEEP_DAYS:0;
    for (int i=0;i<w->delta_count;i++) {
        if (w->delta_origin[i]!=QLCG_DELTA_LOCAL) continue;
        EditChunk *part=find_existing(edit_chunks(w,i),cx,cz);
        if (part) part->expires=claimed?0:date;
        else if (!claimed && date && w->delta_expires[i]<date && covers_chunk(w,w->deltas+i,edit_bounds(w->deltas+i),cx,cz) &&
                 !store_chunk(w,i,cx,cz,date)) w->delta_expires[i]=date;
    }
    if (!claimed) schedule(w,date);
}

bool qlcg_local_edit_visible(const MacroWorld *w,int index,float x,float z) {
    if (w->delta_expires[index]!=CLIPPED) return true;
    const EditChunks *chunks=read_chunks(w,index);
    if (!chunks || !(fabsf(x)<1e9f && fabsf(z)<1e9f)) return false;
    int cx=(int)floor(x/CHUNK_SIZE),cz=(int)floor(z/CHUNK_SIZE);
    if (!qlcg_claims_canonical(w,&cx,cz)) return false;
    unsigned at=find_chunk(chunks,cx,cz);
    return at<chunks->count && chunks->items[at].cx==cx && chunks->items[at].cz==cz;
}

static bool clip_to_claims(MacroWorld *w,int index,QlcgSurfaceBounds bounds) {
    size_t count;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&count);
    for (size_t i=0;i<count;i++) {
        const QlcgChunkClaim *claim=claims+i;
        if (covers_chunk(w,w->deltas+index,bounds,claim->cx,claim->cz) && !store_chunk(w,index,claim->cx,claim->cz,0)) return false;
    }
    return true;
}

void qlcg_local_edits_expire(MacroWorld *w) {
    uint32_t day=w->terrain_edit_day;
    if (!w->delta_dates_pending && (!w->next_delta_expiry || w->next_delta_expiry>day)) return;
    QlcgSurfaceBounds dirty={DBL_MAX,DBL_MAX,-DBL_MAX,-DBL_MAX,false,false};
    w->delta_dates_pending=false;
    w->next_delta_expiry=0;
    int kept=0;
    bool changed=false;
    for (int i=0;i<w->delta_count;i++) {
        uint32_t date=w->delta_expires[i];
        EditChunks *chunks=edit_chunks(w,i);
        if (w->delta_origin[i]==QLCG_DELTA_LOCAL) {
            QlcgSurfaceBounds bounds=edit_bounds(w->deltas+i);
            bool expired=false;
            if (!date) date=day+QLCG_TERRAIN_KEEP_DAYS;
            if (date<=day) {
                if (clip_to_claims(w,i,bounds)) { date=CLIPPED; expired=true; }
                chunks=edit_chunks(w,i);
            }
            schedule(w,date);
            if (chunks) {
                unsigned count=0;
                for (unsigned j=0;j<chunks->count;j++) {
                    EditChunk part=chunks->items[j];
                    if (qlcg_terrain_claimed(w,part.cx,part.cz)) part.expires=0;
                    else if (!part.expires) part.expires=day+QLCG_TERRAIN_KEEP_DAYS;
                    if (part.expires && part.expires<=day) { expired|=date==CLIPPED; continue; }
                    chunks->items[count++]=part;
                    schedule(w,part.expires);
                }
                chunks->count=count;
            }
            if (expired) {
                changed=true;
                dirty.x0=fmin(dirty.x0,bounds.x0); dirty.z0=fmin(dirty.z0,bounds.z0);
                dirty.x1=fmax(dirty.x1,bounds.x1); dirty.z1=fmax(dirty.z1,bounds.z1);
            }
            if (date==CLIPPED && (!chunks || !chunks->count)) {
                if (chunks) { free(chunks->items); *chunks=(EditChunks){0}; }
                continue;
            }
        }
        if (kept!=i) {
            w->deltas[kept]=w->deltas[i];
            w->delta_origin[kept]=w->delta_origin[i];
            if (chunks) { *edit_chunks(w,kept)=*chunks; *chunks=(EditChunks){0}; }
        }
        w->delta_expires[kept++]=date;
    }
    if (kept!=w->delta_count) w->delta_reclaim_revision++;
    w->delta_count=kept;
    if (changed) {
        uint32_t delta=w->delta_version++,surface=w->surface_revision++;
        qlcg_world_surface_dirty(w,delta,surface,dirty.x0,dirty.z0,dirty.x1,dirty.z1,false);
    }
}

void qlcg_local_edit_write(QlCodec *io,const MacroWorld *w,int index) {
    const EditChunks *chunks=read_chunks(w,index);
    unsigned count=chunks?chunks->count:0;
    qlcg_io_uint(io,w->delta_expires[index],4);
    qlcg_io_uint(io,count,4);
    for (unsigned i=0;i<count && io->ok;i++) {
        const EditChunk *item=chunks->items+i;
        qlcg_io_i32(io,item->cx); qlcg_io_i32(io,item->cz);
        qlcg_io_uint(io,item->expires,4);
    }
}

bool qlcg_local_edit_read(QlCodec *io,const WorldCreatorOptions *opt,MacroWorld *staging,int index) {
    uint32_t date=(uint32_t)qlcg_io_uint(io,0,4), count=(uint32_t)qlcg_io_uint(io,0,4);
    if (!io->ok || (date==CLIPPED && !count) || count>QLCG_MAX_CHUNK_CLAIMS || count>(io->limit-io->bytes)/12) return false;
    int half=opt->equator_chunks/2,depth=opt->map_mode==WORLD_MAP_INFINITE?half:half/2;
    int prev_x=0,prev_z=0;
    if (staging) staging->delta_expires[index]=date;
    for (uint32_t i=0;i<count;i++) {
        int x=qlcg_io_i32(io,0),z=qlcg_io_i32(io,0);
        uint32_t expires=(uint32_t)qlcg_io_uint(io,0,4);
        if (!io->ok || expires==CLIPPED || x< -half || x>=half || z< -depth || z>=depth ||
            (i && (z<prev_z || (z==prev_z && x<=prev_x)))) return false;
        if (staging && !store_chunk(staging,index,x,z,expires)) return false;
        prev_x=x; prev_z=z;
    }
    return true;
}

void qlcg_local_edits_install(MacroWorld *w,MacroWorld *staging) {
    qlcg_local_edits_free(w);
    memcpy(w->delta_expires,staging->delta_expires,sizeof(w->delta_expires));
    w->local_edit_chunks=staging->local_edit_chunks;
    staging->local_edit_chunks=NULL;
    w->delta_dates_pending=true;
}

void qlcg_local_edits_free(MacroWorld *w) {
    if (w->local_edit_chunks) {
        for (int i=0;i<MAX_MACRO_DELTAS;i++) free(w->local_edit_chunks->records[i].items);
        free(w->local_edit_chunks);
        w->local_edit_chunks=NULL;
    }
    memset(w->delta_expires,0,sizeof(w->delta_expires));
    w->next_delta_expiry=0;
    w->delta_dates_pending=false;
}
