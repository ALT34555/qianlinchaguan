#ifndef QLCG_CAVE_SITES_H
#define QLCG_CAVE_SITES_H

#include "cave_works.h"

typedef void (*QlcgCaveVisitor)(const QlcgCave *c,void *context);
void qlcg_cave_visit(const struct MacroWorld *w,double x0,double z0,double x1,double z1,
                     bool works,QlcgCaveVisitor visit,void *context);
typedef struct {
    uint32_t id;
    int cx,cz;
    uint8_t kind,portal;
    float length;
    bool road;
} QlcgTunnelShortcut;
typedef struct {
    uint32_t id;
    uint8_t kind,ore_mask,ore_kind,count,ore_segment;
    bool surface_start,surface_end;
    CavePoint ore_point;
    CavePoint points[32];
    float length;
} QlcgCaveVisit;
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
unsigned qlcg_cave_known(const struct MacroWorld *w,const QlcgCave *c);
void qlcg_cave_discover_at(struct MacroWorld *w,float wx,float eye_y,float wz);
void qlcg_cave_discover_ore(struct MacroWorld *w,const struct RegionData *reg,uint32_t cave_id,float wx,float wz);
void qlcg_cave_observe(const struct MacroWorld *w,const struct RegionData *reg,float lx,float eye_y,float lz);
bool qlcg_cave_discovery_write(FILE *file,const struct MacroWorld *w);
bool qlcg_cave_discovery_read(FILE *file,long limit,struct MacroWorld *w);
#endif
