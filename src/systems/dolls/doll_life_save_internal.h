/* 人偶生命存档内部契约 */
#ifndef QLCG_DOLL_LIFE_SAVE_INTERNAL_H
#define QLCG_DOLL_LIFE_SAVE_INTERNAL_H

#include "doll_life_save.h"
#include "doll_population.h"
#include "core/binary.h"
#include <limits.h>

enum { RESIDENT_RECORD_MAX=266+2*QLCG_DOLL_NAME_BYTES+17+6+INV_CELL_COUNT*(INV_ID_BYTES+5) };
_Static_assert(RESIDENT_RECORD_MAX<=UINT16_MAX,"resident record length");

typedef struct {
    uint8_t raw[RESIDENT_RECORD_MAX];
    uint8_t packed[RESIDENT_RECORD_MAX+RESIDENT_RECORD_MAX/255+16];
} ResidentBlock;

typedef struct {
    uint32_t residents,members;
    uint8_t tunnels;
} CampCaveFields;

int64_t qlcg_doll_save_minute_field(QlCodec *io,int64_t value);
void qlcg_doll_save_resident_fields(QlCodec *io,QlcgDollLifeResident *r,uint64_t clan_serial);
uint32_t qlcg_doll_save_resident_mask(QlCodec *io,uint32_t mask);
void qlcg_doll_save_resident_record(QlCodec *io,QlcgDollLifeResident *r,uint64_t clan_serial,ResidentBlock *block);
uint32_t qlcg_doll_save_saved_residents(const MacroWorld *w,const TerritoryFaction *f,const QlcgDollLifeCamp *camp);
bool qlcg_doll_save_write_independents(QlCodec *io,const MacroWorld *w,uint32_t count,ResidentBlock *block);
void qlcg_doll_save_read_independents(QlCodec *io,MacroWorld *stage,const MacroWorld *w,ResidentBlock *block);

void qlcg_doll_save_caravan_fields(QlCodec *io,QlcgDollLifeCamp *camp,const MacroWorld *w);
void qlcg_doll_save_write_caves(QlCodec *io,const MacroWorld *w);
void qlcg_doll_save_read_caves(QlCodec *io,MacroWorld *stage,const MacroWorld *w,CampCaveFields fields[MAX_FACTIONS]);

void qlcg_doll_save_reclaim_fields(QlCodec *io,QlcgDollLifeCamp *camp);
void qlcg_doll_save_camp_fields(QlCodec *io,QlcgDollLifeCamp *c);
void qlcg_doll_save_clock_fields(QlCodec *io,const MacroWorld *source,MacroWorld *destination);
void qlcg_doll_save_restore_sim_clock(QlCodec *io,MacroWorld *stage,QlcgDollLifeResident *r);
bool qlcg_doll_save_refill(MacroWorld *world,QlcgDollLifeCamp *c,uint32_t retained,int64_t minute,
                           const TerritoryFaction *f,bool initial);

void qlcg_doll_save_visit_fields(QlCodec *io, QlcgCaveVisit *visit);
void qlcg_doll_save_resident_cave_fields(QlCodec *io, QlcgDollLifeResident *r);
bool qlcg_doll_save_clan_at_home(const MacroWorld *w, const QlcgDollLifeResident *r);
uint8_t qlcg_doll_save_tunnel_mask(const QlcgCaravan *g);
unsigned qlcg_doll_save_demographics_fields(QlCodec *io, QlcgDollCampDemographics *people);
unsigned qlcg_doll_save_bucket_fields(QlCodec *io, QlcgDollLifeCamp *c);
bool qlcg_doll_save_refill_demographics(MacroWorld *world, QlcgDollLifeCamp *c, uint32_t retained,
                                        int64_t minute, QlcgDollCampDemographics *people, unsigned fillers);

#endif
