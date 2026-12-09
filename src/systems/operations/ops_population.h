#ifndef QLCG_OPS_POPULATION_H
#define QLCG_OPS_POPULATION_H

#include "systems/dolls/doll_life.h"

/* 宏观分段人口桶聚合与日结算规则 */
void qlcg_doll_buckets_jobs(QlcgDollLifeCamp *camp,uint8_t remaining[DOLL_SETTLEMENT_JOBS]);
bool qlcg_doll_bucket_add(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeCamp *camp,
                          QlcgDollLifeResident *r,int32_t day,uint32_t heir);
void qlcg_doll_buckets_expand(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int64_t minute);
void qlcg_doll_buckets_day(MacroWorld *w,TerritoryFaction *f,QlcgDollLifeCamp *camp,int32_t day);
bool qlcg_doll_bucket_starve(MacroWorld *w,TerritoryFaction *f);

#endif
