#ifndef QLCG_WORLD_ROAD_H
#define QLCG_WORLD_ROAD_H
#include "systems/world/planet_macro.h"
#include "systems/world/contract/world_route_types.h"
#include <stdio.h>

typedef enum { ROAD_JUNCTION, ROAD_FLAG, ROAD_VILLAGE, ROAD_LOT, ROAD_PORT, ROAD_MINE, ROAD_PASS } RoadNodeKind;
typedef enum { ROAD_NATURAL, ROAD_BUILT, ROAD_TEST } RoadOrigin;
typedef struct {
    RoadPoint p;
    int faction,first,next_owned;
    uint8_t kind;
} RoadNode;
typedef struct {
    int a,b,next[2],first,count,faction;
    uint32_t tunnel,materials,energy,draft_price;
    float length;
    uint8_t tier,style,origin;
    bool retired;
} RoadEdge;
typedef struct RoadNetwork {
    RoadNode *nodes;
    RoadEdge *edges;
    RoadPoint *points;
    int nodes_used,edges_used,points_used,node_cap,edge_cap,point_cap;
    int *node_table,node_slots,owned[MAX_FACTIONS];
    struct RoadIndex *index;
    struct RoadSearch *route_search;
    uint32_t revision;
} RoadNetwork;

enum { ROAD_CONTROLS=128, ROAD_RECORD_LIMIT=1500000 };
typedef struct {
    RoadPoint a,b;
    float offset,length;
    int edge,piece;
} RoadSegment;
typedef void (*RoadVisitor)(const RoadSegment *,void *);
typedef struct {
    float u,v,clearance,cap;
    int edge;
} RoadSurface;

double qlcg_road_dx(const MacroWorld *w,double from,double to);
RoadPoint qlcg_road_canonical(const MacroWorld *w,RoadPoint p);
bool qlcg_road_in_world(const MacroWorld *w,RoadPoint p);
float qlcg_road_width(int tier);
float qlcg_road_speed(int tier);
float qlcg_road_speed_at(const MacroWorld *w,double x,double z);
int qlcg_road_node(MacroWorld *w,RoadPoint p,int kind,int faction);
int qlcg_road_link(MacroWorld *w,int a,int b,const RoadPoint *via,int count,int faction,int tier,int style,int origin);
RoadPoint qlcg_road_point(const RoadNetwork *net,const RoadEdge *e,int i);
bool qlcg_road_pose(const MacroWorld *w,const RoadLeg *leg,float t,RoadPoint *p,float *yaw);
void qlcg_road_visit_rect(const MacroWorld *w,double x0,double z0,double x1,double z1,RoadVisitor visit,void *context);
void qlcg_road_visit_chunk(const MacroWorld *w,int cx,int cz,RoadVisitor visit,void *context);
bool qlcg_road_chunk_used(const MacroWorld *w,int cx,int cz);
RoadSurface qlcg_road_surface(const MacroWorld *w,int cx,int cz,double x,double z);
int qlcg_road_nearest_tier(const MacroWorld *w,RoadPoint p,float range,int min_tier,RoadLeg *hit);
int qlcg_road_nearest(const MacroWorld *w,RoadPoint p,float range,RoadLeg *hit);
typedef bool (*RoadGoalFilter)(const MacroWorld *w,RoadPoint goal,void *context);
typedef float (*RoadSpeedFilter)(int tier,void *context);
typedef struct {
    RoadPoint start,goal;
    float entry_radius,exit_radius;
    int prefer_min_tier;
    bool require_goal;
    RoadSpeedFilter speed;
    RoadGoalFilter accept_goal;
    void *context;
} RoadRouteRequest;
bool qlcg_road_route(const MacroWorld *w,const RoadRouteRequest *req,RoadLeg *legs,int max_legs,int *leg_count);
void qlcg_road_transfer_faction(MacroWorld *w,int from_faction,int to_faction);
void qlcg_road_invalidate(MacroWorld *w);
void qlcg_road_changed(MacroWorld *w,int edge);
void qlcg_road_free(MacroWorld *w);

bool qlcg_road_seed(MacroWorld *w);
bool qlcg_road_seed_town(MacroWorld *w,const TerritoryFaction *f);
struct CaveRouteData;
void qlcg_road_attach_tunnel(MacroWorld *w,unsigned id,const struct CaveRouteData *route);
void qlcg_road_detach_tunnel(MacroWorld *w,unsigned id);
bool qlcg_road_upgrade(MacroWorld *w,int edge,const TerritoryFaction *f,int tier,int style);
bool qlcg_road_ai_build(MacroWorld *w,const TerritoryFaction *f,int day);
bool qlcg_road_build(MacroWorld *w,const RoadPoint *points,int count,const TerritoryFaction *f,int style);
typedef struct {
    const RoadPoint *points;
    int count,tier,style;
    int remove_id; /* 用于拆路与改形 */
    bool reshape;
} RoadPlanOp;
bool qlcg_road_built_parcel_clear(const MacroWorld *w,int x,int z,int width,int depth);
bool qlcg_road_plan_line(const MacroWorld *w,const TerritoryFaction *f,RoadPoint a,RoadPoint b,int tier);
bool qlcg_road_plan_prepare(MacroWorld *w,const TerritoryFaction *f,const RoadPlanOp *ops,int count,RoadNetwork **result,int *materials);
void qlcg_road_plan_install(MacroWorld *w,RoadNetwork *prepared);
void qlcg_road_dispose(RoadNetwork *graph);
bool qlcg_road_edit(MacroWorld *w,const RoadPoint *points,int count,int tier,int style);
bool qlcg_road_remove(MacroWorld *w,int edge);
bool qlcg_road_write(FILE *file,const MacroWorld *w);
bool qlcg_road_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt);
#endif
