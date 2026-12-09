#include "doll_population.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

static const double age_bounds[DOLL_AGE_BANDS+1]={
    0,1.05*QLCG_DOLL_YEAR_DAYS,2.3*QLCG_DOLL_YEAR_DAYS,6*QLCG_DOLL_YEAR_DAYS,
    QLCG_DOLL_ADULT_YEARS*QLCG_DOLL_YEAR_DAYS,55*QLCG_DOLL_YEAR_DAYS,95*QLCG_DOLL_YEAR_DAYS
};

unsigned qlcg_doll_age_band(double days) {
    unsigned band=0;
    while (band+1<DOLL_AGE_BANDS && days>=age_bounds[band+1]) band++;
    return band;
}

double qlcg_doll_age_band_days(unsigned band) {
    return age_bounds[band+1]-age_bounds[band];
}

bool qlcg_doll_sample_demographics(QlcgDollCampDemographics *people,unsigned total,uint32_t *rng,QlcgDollLifeResident *r) {
    if (!total) return false;
    unsigned pick=qlcg_hash_u32(++*rng)%total;
    for (unsigned band=0;band<DOLL_AGE_BANDS;band++) for (unsigned preg=0;preg<2;preg++) {
        uint8_t *count=&people->count[band][preg];
        if (pick>=*count) {pick-=*count;continue;}
        --*count;
        double from=age_bounds[band],to=age_bounds[band+1];
        if (preg) {
            double lo=fmax(from,QLCG_DOLL_CONCEPTION_MIN_DAYS);
            double hi=fmin(to,QLCG_DOLL_CONCEPTION_MAX_DAYS+QLCG_DOLL_GESTATION_DAYS);
            if (lo<hi) {from=lo;to=hi;}
            r->can_gestate=true;r->can_impregnate=false;
            r->gestation_minutes=1+(int32_t)(qlcg_hash_u32(++*rng)%QLCG_DOLL_GESTATION_MINUTES);
        }
        r->age_days=from+qlcg_rand01(rng)*(to-from);
        return true;
    }
    return false;
}

uint32_t qlcg_doll_refill_identity(QlcgDollLifeCamp *c,QlcgDollLifeResident *r,uint32_t seed) {
    bool collision;
    do {
        seed=qlcg_hash_u32(seed+1);
        r->id=seed;collision=!seed;
        for (uint32_t slots=c->active_slots;slots && !collision;slots&=slots-1)
            if (c->residents[qlcg_ctz32(slots)].id==seed) collision=true;
    } while (collision);
    r->max_days=qlcg_doll_lifespan(seed);
    qlcg_doll_init_adult(r);
    return seed;
}

bool qlcg_doll_refill_bucket(QlcgDollLifeCamp *camp,QlcgDollLifeResident *r,
                             const QlcgDollPopulationBucket *bucket,uint32_t seed) {
    seed=qlcg_doll_refill_identity(camp,r,seed);
    QlcgDollCampDemographics people={0};
    people.count[bucket->age][bucket->pregnant]=1;
    if (!qlcg_doll_sample_demographics(&people,1,&seed,r)) return false;
    r->role=(uint8_t)qlcg_doll_job_role(bucket->job);
    double lo=bucket->health/(double)DOLL_HEALTH_BANDS,hi=(bucket->health+1.)/DOLL_HEALTH_BANDS;
    double fraction=lo+qlcg_rand01(&seed)*(hi-lo);
    r->durability=fmax(1.,r->max_days*fraction);
    return true;
}
