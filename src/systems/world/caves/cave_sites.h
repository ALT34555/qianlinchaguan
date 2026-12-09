#ifndef QLCG_CAVE_SITES_H
#define QLCG_CAVE_SITES_H

#include "cave_works.h"
#include "cave_visit_types.h"

typedef void (*QlcgCaveVisitor)(const QlcgCave *c,void *context);
void qlcg_cave_visit(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                     bool works,QlcgCaveVisitor visit,void *context);
void qlcg_cave_visit_works(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                           QlcgCaveVisitor visit,void *context);
void qlcg_cave_hand_portals(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                            QlcgCaveVisitor visit,void *context);
typedef struct {
    float min_x,min_z,max_x,max_z;
    uint8_t portal_count;
    float portal_x[2],portal_z[2];
} QlcgCaveOreSummary;

void qlcg_cave_visit_ore(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                         QlcgCaveVisitor visit,void *context);
bool qlcg_cave_lattice_ore_summary(const struct MacroWorld *w,int ix,int iz,QlcgCaveOreSummary *out);
void qlcg_cave_lattice_range(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                             int *wrap,double *cell,int *first,int *last,int *top,int *bottom);
double qlcg_cave_lattice_width(const struct MacroWorld *w,int *wrap);
bool qlcg_cave_lattice_sample(const struct MacroWorld *w,int ix,int iz,QlcgCave *out);
void qlcg_cave_lattice_prewarm(const struct MacroWorld *w,int ix,int iz);
int qlcg_cave_tunnel_shortcuts(const struct MacroWorld *w,int cx,int cz,QlcgTunnelShortcut *out,int max_out);
bool qlcg_cave_tunnel_path(const struct MacroWorld *w,int cx,int cz,const QlcgTunnelShortcut *edge,QlcgCaveVisit *path);
bool qlcg_cave_tunnel_pose(const struct MacroWorld *w,int cx,int cz,const QlcgTunnelShortcut *edge,
                           float progress,CavePoint *feet);
bool qlcg_cave_find_visit(const struct MacroWorld *w,float wx,float wz,float radius,bool mine,
                          bool discovered_only,bool prefer_coal,QlcgCaveVisit *out);
bool qlcg_cave_find_secondary_visit(const struct MacroWorld *w,float wx,float wz,float radius,
                                    uint32_t cave_id,QlcgCaveVisit *out);
bool qlcg_cave_visit_pose(const struct MacroWorld *w,const QlcgCaveVisit *visit,float progress,CavePoint *feet);
bool qlcg_cave_visit_valid(const struct MacroWorld *w,const QlcgCaveVisit *visit);

enum { CAVE_DISC_ENTRANCE_0=1,CAVE_DISC_ENTRANCE_1=2,CAVE_DISC_ORE_NODE=4 };
typedef struct {
    uint32_t id;
    int32_t x,z;
    uint8_t kind,flags;
} CaveDiscovery;
typedef struct { CaveDiscovery site; CavePoint mouth; uint8_t portal; } CaveEntrance;
const CaveDiscovery *qlcg_cave_discoveries(const struct MacroWorld *w,int *count);
CaveDiscovery qlcg_cave_site_key(const struct MacroWorld *w,const QlcgCave *c);
bool qlcg_cave_entrance_known(const struct MacroWorld *w,CaveDiscovery key,int portal,CavePoint p);
int qlcg_cave_connections(const struct MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int max_out);
int qlcg_cave_known_connections(const struct MacroWorld *w,const QlcgCave *c,CaveEntrance *out,int max_out);
unsigned qlcg_cave_known(const struct MacroWorld *w,const QlcgCave *c);
void qlcg_cave_discover_at(struct MacroWorld *w,float wx,float eye_y,float wz);
void qlcg_cave_discover_ore(struct MacroWorld *w,const struct RegionData *reg,uint32_t cave_id,float wx,float wz);
void qlcg_cave_observe(const struct MacroWorld *w,const struct RegionData *reg,float lx,float eye_y,float lz);
bool qlcg_cave_discovery_write(FILE *file,const struct MacroWorld *w);
bool qlcg_cave_discovery_read(FILE *file,long limit,struct MacroWorld *w);
#endif
