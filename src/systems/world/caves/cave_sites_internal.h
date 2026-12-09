#ifndef QLCG_CAVE_SITES_INTERNAL_H
#define QLCG_CAVE_SITES_INTERNAL_H
#include "cave_sites.h"
#include "systems/world/planet_macro.h"
typedef struct CaveDiscoveries {
    int count,cap;
    CaveDiscovery records[];
} CaveDiscoveries;
void qlcg_cave_translate(QlcgCave *c,double dx,double dz);
typedef struct {
    const MacroWorld *world;
    RegionData chunk;
    bool ready,ore_ready;
} CaveProbe;
float qlcg_cave_probe_air(CaveProbe *probe,CavePoint p,float *water);
void qlcg_cave_probe_close(CaveProbe *probe);
bool qlcg_cave_record(MacroWorld *w,const QlcgCave *c,unsigned flags);
void qlcg_cave_forget_route(MacroWorld *w,uint32_t id);
CaveDiscovery qlcg_cave_hand_key(const MacroWorld *w,int x,int y,int z);
unsigned qlcg_cave_known_key(const MacroWorld *w,CaveDiscovery key);
#endif
