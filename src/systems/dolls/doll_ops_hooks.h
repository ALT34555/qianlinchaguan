#ifndef QLCG_DOLL_OPS_HOOKS_H
#define QLCG_DOLL_OPS_HOOKS_H

#include "doll_life.h"

/* 人偶域向远征与宏观人口域发起结算与同步的回调接口 */
typedef struct {
    void (*armies_remove_members)(MacroWorld *w,int faction,uint32_t removed);
    void (*buckets_expand)(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t minute);
    void (*buckets_jobs)(QlcgDollLifeCamp *camp,uint8_t remaining[DOLL_SETTLEMENT_JOBS]);
    void (*buckets_day)(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int32_t day);
    bool (*bucket_add)(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                       QlcgDollLifeResident *r,int32_t day,uint32_t heir);
    bool (*bucket_starve)(MacroWorld *w,TerritoryFaction *f);
    void (*caravan_remove)(MacroWorld *w,QlcgDollLifeCamp *camp,uint32_t slots,bool broken);
    void (*armies_free)(MacroWorld *w);
    void (*caravan_free_sites)(MacroWorld *w);
    const QlcgDollType *(*army_member_type)(const MacroWorld *w,int faction,const QlcgDollLifeResident *r);
    int (*caravan_role)(const QlcgDollLifeCamp *camp,const QlcgDollLifeResident *r);
    void (*caravan_recall)(MacroWorld *w,QlcgDollLifeCamp *camp);
    void (*army_end_exile)(MacroWorld *w,uint32_t resident);
    void (*armies_clock)(MacroWorld *w,double unix_ms,bool flush);
    bool (*caravan_restore_site)(MacroWorld *w,const QlcgDollLifeCamp *camp);
    bool (*army_travelling_independent)(const MacroWorld *w,uint32_t resident);
} QlcgDollOpsHooks;

void qlcg_doll_set_ops_hooks(const QlcgDollOpsHooks *hooks);
const QlcgDollOpsHooks *qlcg_doll_ops_hooks(void);

#endif
