#ifndef QLCG_DOLL_LIFE_SAVE_H
#define QLCG_DOLL_LIFE_SAVE_H

#include "doll_life.h"
#include <stdio.h>

enum { QLCG_DOLL_SAVE_VERSION=29 };

bool qlcg_doll_life_write(FILE *file,const MacroWorld *world);
bool qlcg_doll_life_write_retained(FILE *file,const MacroWorld *world,const uint32_t *retained);
bool qlcg_doll_life_read(FILE *file,long limit,MacroWorld *world,const char owners[MAX_FACTIONS][17]);

unsigned qlcg_doll_age_band(double age_days);
double qlcg_doll_age_band_days(unsigned band);
bool qlcg_doll_refill_bucket(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                             const QlcgDollPopulationBucket *bucket,uint32_t seed);
#endif
