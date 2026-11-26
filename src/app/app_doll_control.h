#ifndef QLCG_APP_DOLL_CONTROL_H
#define QLCG_APP_DOLL_CONTROL_H

#include "terrain3d/terrain_view.h"
#include "systems/dolls/doll_life.h"

bool app_doll_remote(TerrainDollRef ref);
bool app_doll_start(void);
bool app_doll_resume(void);
void app_doll_check_host(void);
QlcgDollLifeResident *app_doll_lookup(TerrainDollRef ref,MacroWorld **world,int *faction);
void app_doll_worked(void);
bool app_doll_possess(TerrainDollRef ref);
bool app_doll_release(void);
bool app_doll_give(TerrainDollRef ref, InventoryPosition item);
bool app_doll_rename(TerrainDollRef ref, const char *name);
bool app_doll_set_identity(TerrainDollRef ref,const char *clan_name,const char *name);
bool app_doll_can_reproduce(TerrainDollRef ref);
bool app_doll_reproduce(TerrainDollRef ref,TerrainDollRef *mother_ref);
bool app_doll_controlled(TerrainDollRef *out);
const QlcgDollLifeResident *app_doll_interact(TerrainDollRef ref);
const QlcgDollLifeResident *app_doll_controlled_resident(void);
const char *app_doll_controlled_name(void);
void app_doll_sync_pose(void);
void app_doll_bind_inventory(void);
bool app_doll_eat(InventoryPosition item);
bool app_doll_plant_flag(InventorySlot hand);
void app_doll_control_reset(void);
bool app_doll_restore_chunk(MacroWorld *world,int cx,int cz);
bool app_doll_save_begin(float *x, float *y, float *z, float *yaw, float *pitch, bool *flying);
MacroWorld *app_doll_save_world(void);
void app_doll_save_end(void);

#endif
