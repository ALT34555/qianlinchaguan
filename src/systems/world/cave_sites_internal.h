#ifndef QLCG_CAVE_SITES_INTERNAL_H
#define QLCG_CAVE_SITES_INTERNAL_H
#include "cave_sites.h"
#include "planet_macro.h"
typedef struct CaveDiscoveries {
    int count,cap;
    CaveDiscovery records[];
} CaveDiscoveries;
void qlcg_cave_translate(QlcgCave *c,double dx,double dz);
void qlcg_cave_visit_works(const MacroWorld *w,double x0,double z0,double x1,double z1,
                           QlcgCaveVisitor visit,void *context);
void qlcg_cave_hand_portals(const MacroWorld *w,double x0,double z0,double x1,double z1,
                            QlcgCaveVisitor visit,void *context);
typedef struct {
    const MacroWorld *world;
    RegionData chunk;
    bool ready,ore_ready;
} CaveProbe;
float qlcg_cave_probe_air(CaveProbe *probe,CavePoint p,float *water);
void qlcg_cave_probe_close(CaveProbe *probe);
bool qlcg_cave_record(MacroWorld *w,const QlcgCave *c,unsigned flags);
void qlcg_cave_forget_route(MacroWorld *w,uint32_t id);
typedef struct { CaveDiscovery site; CavePoint mouth; uint8_t portal; } CaveEntrance;
int qlcg_cave_connections(const MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int max_out);
int qlcg_cave_known_connections(const MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int max_out);
bool qlcg_cave_entrance_known(const MacroWorld *w,CaveDiscovery key,int portal,CavePoint p);
CaveDiscovery qlcg_cave_site_key(const MacroWorld *w,const QlcgCave *c);
CaveDiscovery qlcg_cave_hand_key(const MacroWorld *w,int x,int y,int z);
unsigned qlcg_cave_known_key(const MacroWorld *w,CaveDiscovery key);
double qlcg_cave_lattice_width(const MacroWorld *w,int *wrap);
bool qlcg_cave_lattice_sample(const MacroWorld *w,int ix,int iz,QlcgCave *out);
#endif
