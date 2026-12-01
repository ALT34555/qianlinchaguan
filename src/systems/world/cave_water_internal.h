#ifndef QLCG_CAVE_WATER_INTERNAL_H
#define QLCG_CAVE_WATER_INTERNAL_H
#include "cave_water.h"
#include "cave_works_internal.h"
typedef struct {int x,y,z;} WaterPoint;
typedef struct {
    WaterPoint p;
    int basin,flat,river,section;
    float baseline,bed;
    bool mouth;
} WaterCell;
typedef struct {
    WaterPoint anchor;
    int first,count,component;
    double volume,baseline,previous,level;
    float spring,reference;
    int minx,maxx,minz,maxz;
    unsigned walk;
} WaterBasin;
typedef struct { int a,b; float sill,area; } WaterSill;
typedef struct {
    int basin,reach;
    float level,bed,area;
    float x,z;
    double request,transferred;
    float surface;
    int river;
    bool outlet;
    float limit;
} WaterPort;
typedef struct {
    uint32_t id;
    QlcgCaveRiverPort ports[2];
    float x[2],z[2],radius[2],area[2];
    float supply,intake,outlet;
    bool spring,seeded;
    int feed_basin,reach;
    float feed_x,feed_y,feed_z,head,half_width,dx,dz,feed_distance;
} WaterRiver;
typedef struct {
    RiverStation station;
    float supply,capacity,stored,taken,x,z;
    float natural_diversion;
    int path_count,source_path[13];
    float join_arc[13];
    int main_cell;
    float main_arc;
    bool joins_main;
    int spring;
    float demand,returned,previous;
} WaterReach;
typedef struct { WaterPoint p; double volume; bool pocket; } WaterRecord;
typedef struct {
    WaterCell *cells;
    WaterBasin *basins;
    WaterSill *sills;
    WaterPort *ports;
    WaterRiver *rivers;
    struct HandMouth { WaterPoint p; int component; } *mouths;
    int mouth_count,mouth_cap;
    int river_count,river_cap;
    int *hash,*order,*passage;
    unsigned walk;
    int hash_cap,count,cell_cap,basin_count,basin_cap,sill_count,sill_cap,port_count,port_cap;
} WaterGraph;
typedef struct CaveWaterWorld {
    WaterGraph graph;
    WaterReach *reaches;
    WaterRecord *saved;
    struct CaveRiverInputs *inputs;
    int input_count,input_cap;
    int reach_count,reach_cap,saved_count,saved_cap;
    double clock;
    unsigned revision,topology,surface,delta;
    bool dirty,restoring,clock_set,settled;
} CaveWaterWorld;
bool qlcg_water_graph_rebuild(MacroWorld *w,CaveWaterWorld *state);
void qlcg_water_graph_free(WaterGraph *g);
int qlcg_water_cell(const WaterGraph *g,WaterPoint p);
double qlcg_water_capacity(const WaterGraph *g,int basin,double level);
void qlcg_water_set_level(const WaterGraph *g,WaterBasin *b);
int qlcg_water_reach(CaveWaterWorld *s,const MacroWorld *w,const SurfaceWater *wet,int x,int z);
void qlcg_water_route(CaveWaterWorld *s,const MacroWorld *w,WaterReach *r);
void qlcg_water_refresh_natural_diversions(CaveWaterWorld *s,const MacroWorld *w);
void qlcg_water_solve(CaveWaterWorld *s,const MacroWorld *w,double seconds);
int qlcg_water_wrap_node(const MacroWorld *w,int x);
int qlcg_water_river_index(const WaterGraph *g,uint32_t id);
#endif
