#ifndef QLCG_WORLD_LOT_H
#define QLCG_WORLD_LOT_H
#include "world_civ_economy.h"
#include "model/buildings/building_model.h"
#include "model/buildings/camp_layout.h"
#include "model/buildings/items/items.h"
#include "../civilization/civ_content.h"
#define QLCG_LOT_SECTION_MAGIC "LOT2"

enum { LOT_MAX_SIDE=16, QLCG_LOT_SECTION_VERSION=13, QLCG_SAVED_MATERIAL_LIMIT=UINT16_MAX };
enum { LOT_LAND=QLCG_CHUNK_OWNED, LOT_CUSTOM=9002, LOT_PRESET=9003, LOT_FLAG=QLCG_CHUNK_FLAG };
typedef enum { QLCG_FLAG_NONE, QLCG_FLAG_BARE, QLCG_FLAG_BUILDING, QLCG_FLAG_READY } QlcgFlagPhase;
typedef struct {
    QlcgFlagPhase phase;
    int level;
    float x,z;
    double complete_day;
    bool has_model;
} QlcgFlagSite;
enum { QLCG_PARCEL_MIN=8, QLCG_PARCEL_MAX=640, QLCG_PARCELS_PER_CELL=36 };
typedef enum { LAND_UNASSIGNED,LAND_HOUSING,LAND_FARM,LAND_TRADE,LAND_CRAFT,LAND_PUBLIC,LAND_PURPOSE_COUNT } LandPurpose;
typedef struct QlcgZone { int cx,cz,faction,purpose; } QlcgZone;
/* 局部坐标原点为区块中心 */
typedef struct { int x,z,width,depth,type;uint32_t seed;uint8_t pack,turn; } QlcgParcel;
typedef struct {
    int type,pack,turn,count;
    unsigned parcel_count;
    QlcgParcel parcels[QLCG_PARCELS_PER_CELL];
    uint32_t seed,revision,work_revision;
    /* 矩形尺寸减一与相对区块偏移。 */
    uint8_t extra_x,extra_z,offset_x,offset_z;
    bool flag_moved,farm_frozen,has_chair,natural_camp;
    float camp_yaw;
    float chair_x,chair_z,chair_yaw;
    uint8_t farm_stage,farm_season;
    float farm_yaw;
    bool farm_sown;
    int32_t farm_sown_day;
    float flag_x,flag_z;
    uint8_t flag_phase,flag_level;
    bool flag_underlay_land,flag_default_camp;
    double flag_complete_day;
    char crop[QLCG_CIV_TYPE_ID];
    QlcgSettlementPart *parts;
} QlcgLot;
typedef struct QlcgLotEntry {
    int cx,cz,faction;
    double expires;
    QlcgLot lot;
    struct QlcgLotEntry *next,*prev;
} QlcgLotEntry;

uint32_t qlcg_land_purpose_rgb(int purpose);
QlcgParcel qlcg_lot_footprint(const QlcgLot *lot);
int qlcg_land_purpose(const MacroWorld *owner,int cx,int cz,int faction);
bool qlcg_land_zone_group(const MacroWorld *owner,int cx,int cz,const TerritoryFaction *f,QlcgZone **cells,int *count);
bool qlcg_land_set_purpose(MacroWorld *owner,const TerritoryFaction *f,const QlcgZone *group,int count,int purpose);
bool qlcg_land_restore_purpose(MacroWorld *owner,int cx,int cz,int faction,int purpose);
bool qlcg_parcel_contains(QlcgParcel r,double x,double z);
bool qlcg_parcel_intersects(QlcgParcel a,QlcgParcel b);
bool qlcg_parcel_equal(QlcgParcel a,QlcgParcel b);
bool qlcg_parcel_valid(QlcgParcel r);
QlcgParcel qlcg_parcel_local(QlcgParcel r,int cx,int cz);
QlcgParcel qlcg_parcel_world(QlcgParcel r,int cx,int cz);
const QlcgParcel *qlcg_parcel_at(const QlcgLot *lot,float x,float z);
const QlcgParcel *qlcg_parcel_main(const QlcgLot *lot);
int qlcg_lot_farm_type(const QlcgLot *lot);
bool qlcg_lot_fits_rect(const QlcgLot *lot,const QlcgSettlementPart *part,QlcgParcel local);
bool qlcg_parcel_available(const MacroWorld *world,const TerritoryFaction *f,QlcgParcel rect,const QlcgParcel *previous);
const ChunkTypeDef *qlcg_lot_type_def(int type);
bool qlcg_flag_site_get(const MacroWorld *world,int cx,int cz,QlcgFlagSite *out);
const char *qlcg_flag_site_name(const MacroWorld *world,int cx,int cz);
bool qlcg_flag_site_seed(MacroWorld *owner,const TerritoryFaction *f);
bool qlcg_flag_site_can_claim(const MacroWorld *owner,float wx,float wz);
bool qlcg_flag_site_claim(MacroWorld *owner,int faction,float wx,float wz);
int qlcg_flag_site_build_cost(void);
bool qlcg_flag_site_build(MacroWorld *world,int cx,int cz);
bool qlcg_flag_site_can_move(const MacroWorld *world,int cx,int cz,int tx,int tz,float x,float z);
bool qlcg_flag_site_move(MacroWorld *world,int cx,int cz,int tx,int tz,float x,float z);
void qlcg_flag_sites_advance(MacroWorld *owner,double game_day);

const QlcgLot *qlcg_lot_local(const MacroWorld *owner,int cx,int cz);
const QlcgLot *qlcg_lot_at(const MacroWorld *world,int cx,int cz);
const QlcgLot *qlcg_lot_scene_at(const MacroWorld *world,int cx,int cz);
const QlcgLot *qlcg_lot_neighbor(const MacroWorld *world,const QlcgLot *lot,int cx,int cz,int dx,int dz);
bool qlcg_lot_is_private_residence(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot);
bool qlcg_lot_copy(QlcgLot *out,const QlcgLot *source);
const QlcgLotEntry *qlcg_lot_entry(const MacroWorld *owner,int cx,int cz);
bool qlcg_lot_swap_entry(MacroWorld *owner,int cx,int cz,QlcgLotEntry **snapshot);
void qlcg_lot_accept_plan(MacroWorld *owner,int cx,int cz,bool instant);
bool qlcg_lot_exchange(MacroWorld *world,int cx,int cz,QlcgLotEntry **entry);
bool qlcg_lot_commit(MacroWorld *world,int cx,int cz,const QlcgLot *replacement);
bool qlcg_lot_preset(QlcgLot *lot,int pack,uint32_t seed,int turn);
/* 网格由调用方按需加载 */
const QlcgBuildingModel *qlcg_lot_model(int id);
void qlcg_lot_start_part(QlcgSettlementPart *part);
void qlcg_lot_start_project(QlcgLot *lot);
bool qlcg_lot_scene_part(const QlcgSettlementPart *parts,int index,QlcgSettlementPart *out);
int qlcg_lot_crew_limit(int level);
void qlcg_lot_work_amount(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot,int *total,int *left);
void qlcg_lot_assign_crew(const MacroWorld *owner,const TerritoryFaction *f,uint32_t carpenters,uint32_t masons,QlcgConstructionCrew *crew);
void qlcg_lot_work_day(MacroWorld *owner,const QlcgConstructionCrew *crew);
int qlcg_lot_part_price(int model,float scale);
int qlcg_lot_price(const QlcgLot *lot);
int qlcg_lot_energy_level(int sockets);
/* 矩形以区块中心为局部原点 */
int qlcg_lot_parcel_energy(const MacroWorld *owner,int cx,int cz,QlcgParcel rect,int *sockets);
int qlcg_lot_daily_energy(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot);
int qlcg_lot_energy(const MacroWorld *owner,int cx,int cz,const QlcgLot *lot,int *sockets);
bool qlcg_lot_is_seat(int model);
bool qlcg_lot_is_chair(int model);
bool qlcg_lot_mounted_item(const QlcgSettlementPart *part);
bool qlcg_lot_is_wall(int model);
bool qlcg_lot_is_pillar(int model);
bool qlcg_lot_entrance_candidate(int model);
int qlcg_lot_primary_entrance(const QlcgLot *lot);
bool qlcg_lot_entrance_ready(const QlcgLot *lot,int door);
void qlcg_lot_models_init(void);
void qlcg_lot_models_free(void);
bool qlcg_lot_fits(const QlcgLot *lot,const QlcgSettlementPart *part);
bool qlcg_lot_overlaps(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore);
bool qlcg_lot_placeable(const QlcgLot *lot,const QlcgSettlementPart *part,int ignore);
int qlcg_lot_pick(const QlcgLot *lot,float x,float z,float pad);
bool qlcg_lot_socket(const QlcgSettlementPart *room,QlcgSettlementPart *door);
bool qlcg_lot_frame_dimensions(int handle,float scale,unsigned cm[3]);
float qlcg_lot_frame_edge_distance(const QlcgSettlementPart *frame,int side,float x,float z);
/* 角位起于 +X/+Z 顺次连接 */
bool qlcg_lot_frame_corner_post(const QlcgSettlementPart *frame,int corner,BuildingCollider *post);
float qlcg_lot_frame_corner_distance(const QlcgSettlementPart *frame,int corner,float x,float z);
bool qlcg_lot_wall_corner(const QlcgSettlementPart *frame,const QlcgSettlementPart *side,
                          const QlcgSettlementPart *next,int corner,QlcgSettlementPart *out);
/* 仅掩码对应槽位返回转角 */
unsigned qlcg_lot_frame_corners(const QlcgLot *lot,int frame,bool scene,QlcgSettlementPart out[4]);
bool qlcg_lot_wall_aperture_at(const QlcgLot *lot,int wall,float x,float y,float z);
bool qlcg_lot_wall_surface(const QlcgSettlementPart *wall,QlcgSettlementPart *fixture);
QlcgBuildingItemKind qlcg_lot_decoration_surface(const QlcgBuildingItem *item);
bool qlcg_lot_horizontal_surface(const QlcgBuildingItem *host,float low[3],float high[3]);
bool qlcg_lot_hanging_surface(const QlcgBuildingItem *host,int slot,float low[3],float high[3]);
bool qlcg_lot_follow(const QlcgSettlementPart *previous,const QlcgSettlementPart *host,QlcgSettlementPart *fixture);
bool qlcg_lot_door(const QlcgLot *lot,QlcgSettlementPart *door);
bool qlcg_lot_attach(const QlcgLot *lot,QlcgSettlementPart *part,int ignore);
bool qlcg_lot_attach_decoration(const QlcgLot *lot,QlcgSettlementPart *part,int ignore,int host);
bool qlcg_lot_branch_contains(const QlcgLot *lot,int root,int index);
bool qlcg_lot_branch_part(const QlcgLot *lot,int root,const QlcgSettlementPart *target,int index,
                          QlcgSettlementPart *out);
bool qlcg_lot_copy_children(const QlcgLot *source,int root,QlcgLot *target,int new_root);
bool qlcg_lot_put(QlcgLot *lot,QlcgSettlementPart part,int index);
enum { QLCG_LOT_PLANT_ID_BYTES=96 };
bool qlcg_lot_planting_same_place(const QlcgBuildingSocket *a,const QlcgBuildingSocket *b);
bool qlcg_lot_planting_accepts(const QlcgSettlementPart *part,int socket,int species);
int qlcg_lot_planting_species(const QlcgSettlementPart *part,int socket);
bool qlcg_lot_planting_set(QlcgSettlementPart *part,int socket,int species);
const char *qlcg_lot_planting_model(const QlcgSettlementPart *part,const QlcgBuildingSocket *socket,
                                   int socket_index,char id[QLCG_LOT_PLANT_ID_BYTES]);
void qlcg_lot_remove(QlcgLot *lot,int index);
/* 以阵营为中心返回设施（含跨缝地块） */
bool qlcg_lot_facility(const MacroWorld *w,const TerritoryFaction *f,bool tea,QlcgSettlementPart *out);
bool qlcg_lot_altar(const MacroWorld *w,const TerritoryFaction *f,float *x,float *z);
bool qlcg_lot_on_altar(const MacroWorld *w,const TerritoryFaction *f,float x,float z);
bool qlcg_lot_altar_site(const MacroWorld *w,const TerritoryFaction *f,int *cx,int *cz);
bool qlcg_lot_build_altar(MacroWorld *w,const TerritoryFaction *f,int cx,int cz,uint32_t seed);
bool qlcg_lot_build_manor(MacroWorld *w,const TerritoryFaction *f,uint32_t seed);
int qlcg_lot_homes(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementPart *out,int cap);
bool qlcg_lot_farm(const QlcgLot *lot,const QlcgCivTerritory *territory,QlcgFarmPlot *out);
bool qlcg_lot_reap(MacroWorld *owner,const QlcgCivTerritory *t,const QlcgLot *lot,const QlcgFarmPlot *plot,bool commit);
bool qlcg_lot_abandon(MacroWorld *world,TerritoryFaction *f,double life_day,double unix_ms);
void qlcg_lot_claimed(MacroWorld *world,int cx,int cz,int faction);
void qlcg_lot_expire(MacroWorld *world,double day);
void qlcg_lot_finish_seeding(MacroWorld *w);
void qlcg_lot_free(MacroWorld *world);
MacroWorld *qlcg_lot_material_world(MacroWorld *world);
bool qlcg_lot_save_material(MacroWorld *world,QlcgSavedMaterial material);
bool qlcg_lot_write(FILE *file,const MacroWorld *world);
bool qlcg_lot_read(FILE *file,long limit,MacroWorld *world);
bool qlcg_lot_read_payload(FILE *file,long end,MacroWorld *world);
#endif
