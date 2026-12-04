#ifndef QLCG_CAVE_WORKS_INTERNAL_H
#define QLCG_CAVE_WORKS_INTERNAL_H
#include "planet_macro.h"
#include "cave_works.h"

enum { CAVE_ROUTE_LIMIT=8192, CAVE_TILE_LIMIT=131072, CAVE_ROUTE_SPAN=512 };
enum { CAVE_TORCH_LIMIT=8192 };
#define CAVE_SURFACE_TOLERANCE .04f
typedef struct { int x,z,y; } CaveTileKey;
typedef struct { CaveTileKey key; uint16_t used; bool filter; uint8_t cells[CAVE_TILE_BYTES]; } CaveTile;
typedef struct { int x,z,id; } CaveRouteRef;
typedef struct CaveWorks {
    CaveRoute *routes;
    CaveRouteRef *refs;
    CaveTile *tiles;
    CaveTorch *torches;
    int torch_count,torch_cap;
    int route_count,route_cap,ref_count,ref_cap,tile_count,tile_cap;
} CaveWorks;
bool qlcg_cave_torch_valid(const CaveTorch *torch);
bool qlcg_cave_reserve(void **data,int *cap,int need,size_t stride);
bool qlcg_cave_append_route(CaveWorks *works,const CaveRoute *route);
void qlcg_cave_index_routes(CaveWorks *works);
bool qlcg_cave_route_valid(const CaveRoute *r);
int qlcg_cave_key_cmp(CaveTileKey a,CaveTileKey b);
int qlcg_cave_tile_index(const CaveWorks *works,CaveTileKey key);
int qlcg_cave_tile_value(const uint8_t *cells,int n);
void qlcg_cave_tile_set(CaveTile *tile,int n,int value);
double qlcg_cave_wrap_x(const MacroWorld *w,double x);
void qlcg_cave_work_dirty(MacroWorld *w,float x0,float z0,float x1,float z1);
void qlcg_cave_work_dispose(CaveWorks *works);
#endif
