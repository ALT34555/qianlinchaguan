#ifndef QLCG_DOLL_POPULATION_H
#define QLCG_DOLL_POPULATION_H
#include "doll_life.h"

typedef struct { uint8_t count[DOLL_AGE_BANDS][2]; } QlcgDollCampDemographics;

unsigned qlcg_doll_age_band(double age_days);
double qlcg_doll_age_band_days(unsigned band);
uint32_t qlcg_doll_refill_identity(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,uint32_t seed);
bool qlcg_doll_sample_demographics(QlcgDollCampDemographics *people,unsigned total,uint32_t *rng,QlcgDollLifeResident *r);
bool qlcg_doll_refill_bucket(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                             const QlcgDollPopulationBucket *bucket,uint32_t seed);
#endif
