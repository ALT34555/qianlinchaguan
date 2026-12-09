#include "world_road_internal.h"
#include "core/binary.h"

static RoadPoint point_fields(QlCodec *io,RoadPoint p) {
    p.x=qlcg_io_f64(io,p.x);p.z=qlcg_io_f64(io,p.z);return p;
}
bool qlcg_road_write(FILE *file,const MacroWorld *w) {
    long start=qlcg_section_begin(file,"ROAD");
    if(start<0) return false;
    const RoadNetwork *n=w->roads;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_io_i32(&io,n?n->nodes_used:0);qlcg_io_i32(&io,n?n->edges_used:0);
    for(int i=0;n && i<n->nodes_used && io.ok;i++) {
        const RoadNode *node=n->nodes+i;
        point_fields(&io,node->p);qlcg_io_uint(&io,node->kind,1);qlcg_io_i32(&io,node->faction);
    }
    for(int i=0;n && i<n->edges_used && io.ok;i++) {
        const RoadEdge *e=n->edges+i;
        qlcg_io_i32(&io,e->a);qlcg_io_i32(&io,e->b);qlcg_io_i32(&io,e->faction);
        qlcg_io_uint(&io,e->tier,1);qlcg_io_uint(&io,e->style,1);qlcg_io_uint(&io,e->origin,1);
        qlcg_io_bool(&io,e->retired);qlcg_io_uint(&io,e->tunnel,4);
        qlcg_io_uint(&io,e->materials,4);qlcg_io_uint(&io,e->energy,4);
        qlcg_io_uint(&io,e->count,1);
        for(int j=0;j<e->count;j++) point_fields(&io,n->points[e->first+j]);
    }
    return io.ok && qlcg_section_finish(file,start);
}
bool qlcg_road_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt) {
    long end;
    if(!qlcg_section_open(file,"ROAD",limit,&end)) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    int nodes=qlcg_io_i32(&io,0),edges=qlcg_io_i32(&io,0);
    if(!io.ok || (unsigned)nodes>ROAD_RECORD_LIMIT || (unsigned)edges>ROAD_RECORD_LIMIT ||
       8ull+21ull*nodes+29ull*edges>io.limit) return false;
    MacroWorld *stage=calloc(1,sizeof(*stage));
    if(!stage) return false;
    stage->opt=*opt;
    stage->circumference=w && w->circumference?w->circumference:opt->equator_chunks*(float)CHUNK_SIZE;
    for(int i=0;i<nodes && io.ok;i++) {
        RoadPoint p=point_fields(&io,(RoadPoint){0});
        int kind=(int)qlcg_io_uint(&io,0,1),owner=qlcg_io_i32(&io,0);
        if(!qlcg_road_in_world(stage,p) || p.x*4!=round(p.x*4) || p.z*4!=round(p.z*4) ||
           qlcg_road_node(stage,p,kind,owner)!=i) io.ok=false;
    }
    RoadPoint via[ROAD_CONTROLS];
    for(int i=0;i<edges && io.ok;i++) {
        int a=qlcg_io_i32(&io,0),b=qlcg_io_i32(&io,0),owner=qlcg_io_i32(&io,0);
        int tier=(int)qlcg_io_uint(&io,0,1),style=(int)qlcg_io_uint(&io,0,1),origin=(int)qlcg_io_uint(&io,0,1);
        bool retired=qlcg_io_bool(&io,false);
        uint32_t tunnel=(uint32_t)qlcg_io_uint(&io,0,4),material=(uint32_t)qlcg_io_uint(&io,0,4),energy=(uint32_t)qlcg_io_uint(&io,0,4);
        int count=(int)qlcg_io_uint(&io,0,1);
        if(count>ROAD_CONTROLS-2 || (tunnel && !(tunnel&0x80000000u))) {io.ok=false;break;}
        for(int j=0;j<count;j++) via[j]=point_fields(&io,(RoadPoint){0});
        if(!io.ok || qlcg_road_link(stage,a,b,via,count,owner,tier,style,origin)!=i) {io.ok=false;break;}
        RoadEdge *e=stage->roads->edges+i;e->retired=retired;e->tunnel=tunnel;e->materials=material;e->energy=energy;
    }
    bool ok=io.ok && ftell(file)==end;
    if(w && ok) {qlcg_road_free(w);w->roads=stage->roads;stage->roads=NULL;}
    qlcg_road_free(stage);free(stage);return ok;
}
