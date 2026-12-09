#ifndef QLCG_WORLD_DOLL_HOOKS_H
#define QLCG_WORLD_DOLL_HOOKS_H

#include "systems/world/planet_macro.h"
#include <stdio.h>

struct QlcgLot;
struct QlcgLotEntry;

/* 聚落自动茶席位置快照 */
typedef struct {
    bool valid;
    float x,z,yaw;
    bool has_owner;
} QlcgSettlementChair;

/* 每日营地与分段劳动力统计 */
typedef struct {
    int food,away,foragers,adults,carpenters,masons,helpers,blocked,blocked_farmers,farmers;
    bool idle_helper;
} QlcgDollDailyLabor;

/* 吞并回收外部仓储与随身物品的回调汇入表 */
typedef struct {
    bool (*credit_item)(void *ctx,const char *item_id,unsigned amount,uint16_t wear);
    bool (*credit_ore)(void *ctx,const char *ore_key,int delta);
    bool (*add_resources)(void *ctx,int food,int energy,int materials);
} QlcgWarehouseSink;

/* 世界模块反向查询人偶与远征状态的窄接口挂钩表 */
typedef struct {
    bool (*family_node_exists)(const MacroWorld *root,QlcgDollFamilyRef ref);
    int (*governance_patrol_slot)(const MacroWorld *w,const TerritoryFaction *f);
    bool (*crop_harvest_pending)(const MacroWorld *w,const TerritoryFaction *f,int plot);
    bool (*camp_chair)(const MacroWorld *w,const TerritoryFaction *f,QlcgSettlementChair *out);
    bool (*camp_seat_occupied)(const MacroWorld *w,const TerritoryFaction *f,float rx,float rz);
    bool (*annex_merge_detached)(const MacroWorld *w,int faction_id,void *ctx,const QlcgWarehouseSink *sink);
    bool (*faction_needs_attention)(const MacroWorld *w,const TerritoryFaction *f);
    bool (*construction_crew_masks)(const MacroWorld *w,const TerritoryFaction *f,
                                    uint32_t *carpenters,uint32_t *masons);
    bool (*daily_labor)(const MacroWorld *w,const TerritoryFaction *f,int watch_slot,QlcgDollDailyLabor *out);
    bool (*offer_harvest)(MacroWorld *w,const TerritoryFaction *f,int plot,int day,int food,int wood,int fiber);
    void (*mine_forecast)(const MacroWorld *w,const TerritoryFaction *f,int ore[3]);
    bool (*is_festival_day)(const MacroWorld *w,const TerritoryFaction *f,double unix_ms,int utc_offset);
    bool (*appoint_priest)(MacroWorld *w,TerritoryFaction *f,double unix_ms);
    void (*spend_away_food)(MacroWorld *w,int faction,int food);
    int (*starve_resident)(MacroWorld *w,int faction,int32_t day);
    int (*reclaim_count)(const MacroWorld *w,const TerritoryFaction *f);
    void (*sync_population)(MacroWorld *w,int faction);
    const struct QlcgLot *(*caravan_site)(const MacroWorld *w,int cx,int cz);
    const struct QlcgLotEntry *(*temporary_site_at)(const MacroWorld *w,int cx,int cz,const MacroWorld **home);
    const struct QlcgLotEntry *(*caravan_flag_at)(const MacroWorld *w,int cx,int cz,const MacroWorld **home);
    void (*caravan_centers_advance)(MacroWorld *w,double game_day);
    const char *(*expedition_site_key)(const MacroWorld *home,uint64_t expedition_id);
    void (*life_free)(MacroWorld *w);
    void (*armies_revalidate)(MacroWorld *w);
    int (*resolve_host_faction)(const MacroWorld *w,QlcgDollRef host);
    void (*life_clock)(MacroWorld *w,double unix_ms);
    void (*caravans_day)(MacroWorld *w,int day,int focus);
    void (*armies_day)(MacroWorld *w,int day);
    void (*armies_move_clock)(MacroWorld *w,int64_t minute);
    void (*life_step)(MacroWorld *w,double unix_ms,bool flush);
    void (*life_calendar)(MacroWorld *w,double unix_ms);
    void (*caravan_follow)(MacroWorld *w,int focus,int cx,int cz,bool here);
    void (*life_jump)(MacroWorld *w,double unix_ms);
    bool (*life_write)(FILE *file,const MacroWorld *w);
    bool (*armies_write)(FILE *file,const MacroWorld *w);
    bool (*life_read)(FILE *file,long limit,MacroWorld *w,const char owners[MAX_FACTIONS][17]);
    bool (*armies_read)(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt,
                        const char owners[MAX_FACTIONS][17]);
    bool (*armies_restore)(MacroWorld *w);
    bool (*family_reindex)(MacroWorld *root,bool all_planes);
} QlcgWorldDollHooks;

void qlcg_world_set_doll_hooks(const QlcgWorldDollHooks *hooks);
const QlcgWorldDollHooks *qlcg_world_doll_hooks(void);

#endif
