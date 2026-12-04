#ifndef QLCG_WORLD_DELTA_H
#define QLCG_WORLD_DELTA_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef struct MacroWorld MacroWorld;
enum { QLCG_TERRAIN_KEEP_DAYS=500 };
uint32_t qlcg_terrain_edit_day(double unix_ms);
void qlcg_terrain_edit_clock(MacroWorld *w,double unix_ms);
void qlcg_terrain_edit_clock_all(MacroWorld *w,double unix_ms);
bool qlcg_terrain_claimed(const MacroWorld *w,int cx,int cz);
void qlcg_terrain_edit_claim(MacroWorld *w,int cx,int cz,bool claimed,uint32_t day);
bool qlcg_chd_edit(MacroWorld *w,float x,float z,float radius,int height_cm,int substrate,int forest_pct);
bool qlcg_chd_set_prop(MacroWorld *w,float x,float z,int kind,int state);
bool qlcg_chd_harvest_prop(MacroWorld *w,float x,float z,int kind,int state);
int qlcg_chd_prop_state(const MacroWorld *w,float x,float z,int kind);
typedef struct { float width,height,yaw;unsigned char variant,state; } ChdPlantShape;
bool qlcg_chd_place_plant(MacroWorld *w,float x,float z,int kind,const ChdPlantShape *shape);
const ChdPlantShape *qlcg_chd_plant_shape(const MacroWorld *w,float x,float z,int kind);
bool qlcg_chd_plant(MacroWorld *w,float x,float z,int kind);
int qlcg_chd_planted_state(const MacroWorld *w,float x,float z,int kind);
typedef void (*ChdPropVisit)(float x,float z,int kind,int state,void *context);
void qlcg_chd_visit_planted(const MacroWorld *w,int cx,int cz,ChdPropVisit visit,void *context);
bool qlcg_chd_place_workbench(MacroWorld *w,float x,float z);
unsigned qlcg_chd_workbench_count(const MacroWorld *w,int cx,int cz);
void qlcg_chd_visit_workbenches(const MacroWorld *w,int cx,int cz,ChdPropVisit visit,void *context);
int qlcg_chd_material(const MacroWorld *w,float x,float z);
void qlcg_chd_sample(const MacroWorld *w,float x,float z,float *height,float *water,float *forest);
bool qlcg_chd_write(FILE *file,const MacroWorld *w);
bool qlcg_chd_read(FILE *file,long limit,MacroWorld *w);
typedef struct ChdLakeStroke ChdLakeStroke;
ChdLakeStroke *qlcg_chd_lake(MacroWorld *w,float x,float z,float radius);
ChdLakeStroke *qlcg_chd_channel(MacroWorld *w,float ax,float az,float bx,float bz,
                               float width,float depth,float meander);
void qlcg_chd_undo_lake(MacroWorld *w,const ChdLakeStroke *stroke);
typedef struct ChdLotSnapshot ChdLotSnapshot;
ChdLotSnapshot *qlcg_chd_lot_snapshot(const MacroWorld *w,int cx,int cz);
bool qlcg_chd_lot_swap(MacroWorld *w,int cx,int cz,ChdLotSnapshot *snapshot);
void qlcg_chd_lot_reset(MacroWorld *w,int cx,int cz);
void qlcg_chd_lot_clear_workbenches(MacroWorld *w,int cx,int cz);
void qlcg_chd_lot_dispose(ChdLotSnapshot *snapshot);
/* 坐标和位移以区块西北角为起点，单位为厘米。 */
bool qlcg_chd_lot_has_placed(const MacroWorld *w,int cx,int cz);
void qlcg_chd_lot_clear_placed(ChdLotSnapshot *tile,int x,int z,int width,int depth);
bool qlcg_chd_lot_translate_placed(ChdLotSnapshot *to,const ChdLotSnapshot *from,
                                  int x,int z,int width,int depth,int dx,int dz);
enum { LOT_RAISE,LOT_LOWER,LOT_SMOOTH,LOT_FLAT,LOT_RECT,LOT_POND,LOT_FILL,LOT_GRASS,LOT_PATH,LOT_PAINT };
typedef struct {
    int tool,material;
    float x,z,end_x,end_z,radius,strength;
    bool square,fixed_target;
    float target;
    bool clipped;
    float west,north,east,south;
    unsigned joined_edges; /* west, east, north, south */
} ChdLotBrush;
struct RegionData;
bool qlcg_chd_lot_apply(MacroWorld *w,const struct RegionData *chunk,const ChdLotBrush *brush,bool *changed);
bool qlcg_chd_lot_brush(MacroWorld *w,const struct RegionData *chunk,const ChdLotBrush *brush);
void qlcg_chd_clear(MacroWorld *w);
void qlcg_chd_free(MacroWorld *w);
#endif
