#ifndef QLCG_CAVE_WORKS_H
#define QLCG_CAVE_WORKS_H
#include "world_caves.h"
#include "cave_visit_types.h"
#include <stdio.h>

enum { CAVE_ROUTE_POINTS=12, CAVE_TILE_SIDE=8, CAVE_TILE_BYTES=128 };
typedef struct { float x,y,z; int8_t nx,ny,nz; uint8_t kind; } CaveTorch;
#define QLCG_TORCH_SHAFT_RADIUS .037f
#define QLCG_TORCH_BUNDLE_RADIUS .068f
#define QLCG_TORCH_BUNDLE_START .68f
typedef struct {
    CavePoint base,tip,axis,normal,flame_base,flame_center;
    float flame_height;
} CaveTorchPose;
typedef struct { float x,z,feet,head; } CaveOccupant;
typedef struct CaveRouteData {
    uint8_t count,width_q,height_q;
    CavePoint points[CAVE_ROUTE_POINTS];
} CaveRoute;
typedef enum {
    CAVE_WORK_OK, CAVE_WORK_POINTS, CAVE_WORK_LENGTH, CAVE_WORK_GRADE, CAVE_WORK_COVER,
    CAVE_WORK_WATER, CAVE_WORK_LAND, CAVE_WORK_LIMIT
} CaveWorkResult;
void qlcg_cave_works_free(struct MacroWorld *w);
CaveWorkResult qlcg_cave_route_plan(const struct MacroWorld *w,const CavePoint *points,int count,CaveRoute *route);
CaveWorkResult qlcg_cave_route_commit(struct MacroWorld *w,const CaveRoute *route);
bool qlcg_cave_route_undo(struct MacroWorld *w,unsigned count);
unsigned qlcg_cave_route_count(const struct MacroWorld *w);
bool qlcg_cave_hand_edit(struct MacroWorld *w,struct RegionData *reg,CavePoint center,bool fill,const CaveOccupant *occupant);
bool qlcg_cave_torch_add(struct MacroWorld *w,float x,float y,float z,float nx,float ny,float nz);
bool qlcg_cave_torch_add_at(struct MacroWorld *w,const struct RegionData *reg,
                           float x,float y,float z,float nx,float ny,float nz);
bool qlcg_cave_torch_remove_near(struct MacroWorld *w,float x,float y,float z,float radius);
void qlcg_cave_torch_pose(const CaveTorch *torch,float x,float y,float z,CaveTorchPose *out);
typedef void (*QlcgCaveTorchVisitor)(const CaveTorch *torch,float x,float y,float z,void *context);
void qlcg_cave_visit_torches(const struct MacroWorld *w,float x,float z,float radius,
                            QlcgCaveTorchVisitor visit,void *context);
bool qlcg_cave_work_near(const struct RegionData *reg,float x,float y,float z);
bool qlcg_cave_work_protected(const struct MacroWorld *w,float x,float z,float radius);
QlcgChunkCaves *qlcg_cave_work_chunk(const struct MacroWorld *w,double x,double z,const QlcgCave *natural,int count);
void qlcg_cave_hand_weights(const QlcgCave *c,float x,float y,float z,float *air,float *rock);
float qlcg_cave_base_at(const struct RegionData *chunk,float x,float y,float z);
int qlcg_cave_tile_value(const uint8_t *cells,int n);
bool qlcg_cave_works_write(FILE *file,const struct MacroWorld *w);
bool qlcg_cave_works_read(FILE *file,long limit,struct MacroWorld *w);
#endif
