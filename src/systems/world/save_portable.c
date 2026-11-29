#include "world_town.h"
#include "world_road.h"
#include "world_lot.h"
#include "world_internal.h"
#include "hydrology_river.h"
#include "save_portable.h"
#include "world_water_claims.h"
#include "world_polity.h"
#include "systems/inventory/inventory_save.h"
#include "cave_works.h"
#include "cave_sites.h"
#include "cave_deposits.h"
#include "cave_water.h"
#include "surface_internal.h"
#include "world_ice_save.h"
#include "world_precip_save.h"
#include "astronomy_events.h"
#include "hydrology_archive.h"
#include "world_infinite.h"
#include "hydrology_sources.h"
#include "world_civ_economy.h"
#include "world_claims.h"
#include "world_culture.h"
#include "faction_naming.h"
#include "world_delta.h"
#include "local_terrain_edits.h"
#include "event_state.h"
#include "../dolls/doll_life_save.h"
#include "../dolls/doll_family.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

static bool options_valid(const WorldCreatorOptions *o) {
    WorldCreatorOptions dims=*o;
    qlcg_sync_creator_dimensions(&dims);
    return o->columns==dims.columns && o->chunks_per_cell==dims.chunks_per_cell &&
        o->equator_chunks==dims.equator_chunks && o->map_mode>=WORLD_MAP_PLANET && o->map_mode<=WORLD_MAP_INFINITE &&
        o->macro_size_idx>=0 && o->macro_size_idx<=2 && o->macro_scale_idx>=0 && o->macro_scale_idx<=6 &&
        o->play_mode>=PLAY_MODE_LEISURE && o->play_mode<=PLAY_MODE_SURVIVAL &&
        (!o->astronomy_enabled || o->astronomy_version==1) && o->columns>=64 && o->columns<=1024 &&
        o->chunks_per_cell>0 && o->chunks_per_cell<=1250;
}
long qlcg_portable_header_size_ver(uint32_t version) {
    SaveSlotInfo s={0}; QlCodec io=qlcg_codec(NULL,false,QLCG_FILE_LIMIT);
    qlcg_creator_set_civilization(&s.opt, QLCG_CIV_NONE, 1);
    qlcg_fields_slot_ver(&io,&s,version);
    return (long)io.bytes+QLCG_SECTION_HEADER;
}
long qlcg_portable_header_size(void) {
    return qlcg_portable_header_size_ver(QLCG_SAVE_VERSION);
}
bool qlcg_portable_header_write(FILE *file, const SaveSlotInfo *slot) {
    uint32_t version=qlcg_save_version_supported(slot->disk_version)?slot->disk_version:QLCG_SAVE_VERSION;
    long body_sz=qlcg_portable_header_size_ver(version)-QLCG_SECTION_HEADER;
    if (body_sz<=0) return false;
    uint8_t *buf=malloc((size_t)body_sz);
    if (!buf) return false;
    SaveSlotInfo copy=*slot; QlCodec io=qlcg_codec_mem(buf,false,(uint64_t)body_sz);
    if (version>=35u) qlcg_creator_sync_civilization(&copy.opt);
    qlcg_fields_slot_ver(&io,&copy,version);
    bool ok=io.ok && io.bytes==(uint64_t)body_sz &&
        qlcg_section_write_buf(file,"QSV3",version-12u,buf,(size_t)body_sz);
    free(buf);
    return ok;
}
bool qlcg_portable_header_read(FILE *file, SaveSlotInfo *slot, long limit) {
    long end; uint32_t ver=0; uint8_t *buf=NULL; size_t sz=0;
    if (!qlcg_section_open_alloc(file,"QSV3",limit,QLCG_SAVE_VERSION-12u,&ver,&buf,&sz,&end)) return false;
    if (!qlcg_save_version_supported(12u+ver)) {free(buf);return false;}
    memset(slot,0,sizeof(*slot)); QlCodec io=qlcg_codec_mem(buf,true,(uint64_t)sz);
    qlcg_fields_slot_ver(&io,slot,12u+ver);
    bool ok=io.ok && io.bytes==(uint64_t)sz && options_valid(&slot->opt) && slot->delta_count>=0 && slot->delta_count<=MAX_MACRO_DELTAS;
    free(buf);
    if (!ok) return false;
    slot->valid=true; slot->save_version=QLCG_SAVE_VERSION;
    slot->disk_version=12u+ver;
    qlcg_normalize_atlas_display(&slot->atlas_display);
    return true;
}
static bool deltas_write(FILE *file, const MacroWorld *world) {
    uint32_t n=world?(uint32_t)world->delta_count:0;
    if (n>MAX_MACRO_DELTAS) return false;
    long start=qlcg_section_begin_ver(file,"DELT",3);
    if (start<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_io_uint(&io,n,4);
    for (uint32_t i=0;i<n && io.ok;i++) {
        SparseDeltaRecord d=world->deltas[i];
        qlcg_fields_delta(&io,&d);
        bool macro=world->delta_origin[i]!=QLCG_DELTA_LOCAL;
        qlcg_io_bool(&io,macro);
        if (!macro) qlcg_local_edit_write(&io,world,i);
    }
    return io.ok && qlcg_section_finish(file,start);
}
static bool deltas_read_mem(const uint8_t *buf,size_t sz,MacroWorld *world,const WorldCreatorOptions *opt,
                            int expected,uint32_t section_version) {
    QlCodec io=qlcg_codec_mem((void *)buf,true,(uint64_t)sz);
    uint32_t n=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || n>MAX_MACRO_DELTAS || (expected>=0 && n!=(uint32_t)expected)) return false;
    SparseDeltaRecord *records=world && n?malloc((size_t)n*sizeof(*records)):NULL;
    MacroWorld *dates=world && n && section_version>=3?calloc(1,sizeof(*dates)):NULL;
    uint8_t origins[MAX_MACRO_DELTAS];
    if (world && n && (!records || (section_version>=3 && !dates))) io.ok=false;
    for (uint32_t i=0;i<n && io.ok;i++) {
        SparseDeltaRecord d={0};
        qlcg_fields_delta(&io,&d);
        bool macro=section_version>=2?qlcg_io_bool(&io,false):qlcg_eng_legacy_delta_origin(&d);
        if (macro && (d.type<=ENG_TOOL_NONE || d.type>=ENG_TOOL_TUNNEL || d.radius<=0 ||
                      (d.type==ENG_TOOL_RIVER_DIVERT && d.width_m<=0))) io.ok=false;
        if (!macro && section_version>=3 && !qlcg_local_edit_read(&io,opt,dates,i)) io.ok=false;
        if (records) { records[i]=d; origins[i]=macro?QLCG_DELTA_MACRO:QLCG_DELTA_LOCAL; }
    }
    bool ok=io.ok && io.bytes==sz;
    if (world && ok) {
        ok=qlcg_eng_install_saved_deltas(world,records,origins,(int)n);
        if (ok && dates) qlcg_local_edits_install(world,dates);
    }
    if (dates) { qlcg_local_edits_free(dates); free(dates); }
    free(records);
    return ok;
}
static void faction_record(QlCodec *io,TerritoryFaction *f,uint32_t version) {
    qlcg_fields_faction(io,f);
    if (!f->active) return;
    qlcg_io_string(io,f->leader_name,sizeof(f->leader_name));
    if (version>=6) f->occupations[DOLL_JOB_FORAGER]=(uint8_t)qlcg_io_uint(io,f->occupations[DOLL_JOB_FORAGER],1);
    if (version>=7) f->occupations[DOLL_JOB_CARPENTER]=(uint8_t)qlcg_io_uint(io,f->occupations[DOLL_JOB_CARPENTER],1);
    if (version>=8) {
        f->occupations[DOLL_JOB_PRIEST]=(uint8_t)qlcg_io_uint(io,f->occupations[DOLL_JOB_PRIEST],1);
        f->temple_check_jdn=qlcg_io_i32(io,f->temple_check_jdn);
    }
    if (version>=9) f->occupations[DOLL_JOB_MASON]=(uint8_t)qlcg_io_uint(io,f->occupations[DOLL_JOB_MASON],1);
    if (version >= 10) {
        uint8_t era = f->era;
        if (!io->reading && era == QLCG_CIV_NONE && !f->parent_uid[0]) era = QLCG_CIV_PRIMITIVE;
        f->era = (uint8_t)qlcg_io_uint(io, era, 1);
        f->history_kind = (uint8_t)qlcg_io_uint(io, f->history_kind, 1);
        qlcg_io_string(io, f->parent_uid, sizeof(f->parent_uid));
        if (f->era < QLCG_CIV_PRIMITIVE || f->era > QLCG_CIV_ERA_UNLOCKED ||
            f->history_kind > QLCG_HISTORY_WRITTEN) io->ok = false;
    } else if (io->reading) {
        f->era = QLCG_CIV_PRIMITIVE;
        memcpy(f->polity_uid, f->uid, sizeof(f->polity_uid));
    }
    if (version>=12) {
        f->placeholder_population=qlcg_io_uint(io,f->placeholder_population,8);
        f->town_cx=qlcg_io_i32(io,f->town_cx);f->town_cz=qlcg_io_i32(io,f->town_cz);
        f->additional_residents=(uint8_t)qlcg_io_uint(io,f->additional_residents,1);
        if (f->additional_residents>QLCG_TOWN_RESIDENTS-QLCG_CORE_RESIDENTS ||
            f->placeholder_population>INT64_MAX-QLCG_TOWN_RESIDENTS) {io->ok=false;return;}
        for (int j=0;j<f->additional_residents;j++) {
            QlcgTownResident *r=f->residents+j;
            r->id=(uint32_t)qlcg_io_uint(io,r->id,4);
            if (!r->id) io->ok=false;
            r->dx=(int8_t)qlcg_io_uint(io,(uint8_t)r->dx,1);
            r->dz=(int8_t)qlcg_io_uint(io,(uint8_t)r->dz,1);
            r->job=(uint8_t)qlcg_io_uint(io,r->job,1);
            if (r->job>=DOLL_SETTLEMENT_JOBS) io->ok=false;
        }
    }
    if (version>=14) {
        f->policies_declared=(uint8_t)qlcg_io_uint(io,f->policies_declared,1);
        f->policies_enabled=(uint8_t)qlcg_io_uint(io,f->policies_enabled,1);
        if ((f->policies_declared&~QLCG_FACTION_POLICY_MASK) ||
            (f->policies_enabled&~f->policies_declared)) io->ok=false;
    } else if (io->reading) {
        f->policies_declared=f->policies_enabled=0;
    }
    if (qlcg_civ_npc_count(NULL,f)-f->additional_residents>QLCG_CORE_RESIDENTS ||
        qlcg_civ_npc_count(NULL,f)>(version>=12?QLCG_TOWN_RESIDENTS:version>=9?QLCG_CORE_RESIDENTS:12) || f->level<0 || f->level>QLCG_CIV_LEVEL_MAX) io->ok=false;
}
static bool factions_write(FILE *file, const MacroWorld *world) {
    uint32_t cells=world?(uint32_t)world->cell_count:0;
    uint32_t count=world?(uint32_t)world->faction_count:0;
    int day=world?world->last_civ_day:0;
    if (!world || count>MAX_FACTIONS || !cells || cells>1024u*1024u) return false;
    QlCodec measure=qlcg_codec(NULL,false,QLCG_FILE_LIMIT);
    qlcg_io_uint(&measure,cells,4); qlcg_io_uint(&measure,count,4); qlcg_io_i32(&measure,day);
    for (uint32_t i=0;i<count && measure.ok;i++) {
        TerritoryFaction f=world->factions[i];
        faction_record(&measure,&f,QLCG_FACTION_SAVE_VERSION);
        if (f.active && (f.id!=(int)i || f.flag_cell<0 || (uint32_t)f.flag_cell>=cells)) measure.ok=false;
    }
    qlcg_cultures_write(&measure,&world->cultures,&world->opt);
    qlcg_polity_ties_write(&measure,world);
    if (!measure.ok) return false;
    if(world->chunk_claims) {
        size_t size;
        const QlcgChunkClaim *claims=qlcg_claims_list(world,&size);
        size_t holes;
        const QlcgVacancy *vacant=qlcg_claims_vacancies(world,&holes);
        size_t bytes=(size_t)measure.bytes+5+(size+holes)*11;
        uint8_t *buffer=malloc(bytes);
        if(!buffer) return false;
        QlCodec io=qlcg_codec_mem(buffer,false,bytes);
        qlcg_io_uint(&io,cells,4);qlcg_io_uint(&io,count,4);qlcg_io_i32(&io,day);
        for(uint32_t i=0;i<count;i++) {
            TerritoryFaction f=world->factions[i];
            faction_record(&io,&f,QLCG_FACTION_SAVE_VERSION);
        }
        qlcg_cultures_write(&io,&world->cultures,&world->opt);
        qlcg_polity_ties_write(&io,world);
        qlcg_io_uint(&io,2,1);qlcg_io_uint(&io,size+holes,4);
        for(size_t i=0;i<size;i++) {
            const QlcgChunkClaim *claim=claims+i;
            qlcg_io_i32(&io,claim->cx);qlcg_io_i32(&io,claim->cz);
            qlcg_io_uint(&io,claim->faction,2);qlcg_io_uint(&io,claim->type,1);
        }
        for (size_t i=0;i<holes;i++) {
            qlcg_io_i32(&io,vacant[i].cx);qlcg_io_i32(&io,vacant[i].cz);
            qlcg_io_uint(&io,UINT16_MAX,2);qlcg_io_uint(&io,0,1);
        }
        bool ok=io.ok&&io.bytes==bytes&&qlcg_section_write_buf(file,"FACT",QLCG_FACTION_SAVE_VERSION,buffer,bytes);
        free(buffer);
        return ok;
    }
    size_t nondef=0;
    for (uint32_t i=0;i<cells;i++) if (world->claim_faction[i]!=-1 || world->claim_type[i]!=0) nondef++;
    uint8_t sparse=(nondef*7u < (size_t)cells*3u)?1u:0u;
    size_t body_sz=(size_t)measure.bytes+1u+(sparse?(4u+nondef*7u):((size_t)cells*3u));
    uint8_t *buf=malloc(body_sz); if (!buf) return false;
    QlCodec io=qlcg_codec_mem(buf,false,(uint64_t)body_sz);
    qlcg_io_uint(&io,cells,4); qlcg_io_uint(&io,count,4); qlcg_io_i32(&io,day);
    for (uint32_t i=0;i<count && io.ok;i++) {
        TerritoryFaction f=world->factions[i];
        faction_record(&io,&f,QLCG_FACTION_SAVE_VERSION);
    }
    qlcg_cultures_write(&io,&world->cultures,&world->opt);
    qlcg_polity_ties_write(&io,world);
    qlcg_io_uint(&io,sparse,1);
    if (sparse) {
        qlcg_io_uint(&io,(uint32_t)nondef,4);
        for (uint32_t i=0;i<cells && io.ok;i++) {
            if (world->claim_faction[i]==-1 && world->claim_type[i]==0) continue;
            qlcg_io_uint(&io,i,4);
            qlcg_io_uint(&io,(uint16_t)world->claim_faction[i],2);
            qlcg_io_uint(&io,world->claim_type[i],1);
        }
    } else {
        for (uint32_t i=0;i<cells && io.ok;i++) qlcg_io_uint(&io,(uint16_t)world->claim_faction[i],2);
        for (uint32_t i=0;i<cells && io.ok;i++) qlcg_io_uint(&io,world->claim_type[i],1);
    }
    bool ok=io.ok && io.bytes==body_sz && qlcg_section_write_buf(file,"FACT",QLCG_FACTION_SAVE_VERSION,buf,body_sz);
    free(buf);
    return ok;
}
static bool chunk_claims_read(QlCodec *io,size_t size,MacroWorld *world,const WorldCreatorOptions *dims,
                              const TerritoryFaction *factions,uint32_t count) {
    uint32_t entries=(uint32_t)qlcg_io_uint(io,0,4);
    if(!io->ok||entries>QLCG_MAX_CHUNK_CLAIMS||size-io->bytes!=(uint64_t)entries*11) return false;
    MacroWorld *target=world?world:calloc(1,sizeof(*target));
    if(!target) return false;
    if(!world) {target->opt=*dims;target->equator_chunks=dims->equator_chunks;}
    bool ok=qlcg_claims_reserve(target,entries);
    if(ok) qlcg_claims_clear(target);
    bool flags[MAX_FACTIONS]={0};
    for(uint32_t i=0;i<entries&&ok;i++) {
        int x=qlcg_io_i32(io,0),z=qlcg_io_i32(io,0);
        uint32_t id=(uint32_t)qlcg_io_uint(io,0,2),type=(uint32_t)qlcg_io_uint(io,0,1);
        bool vacant=dims->initial_civ_limit==QLCG_CIV_CONTINUOUS && !type && id==UINT16_MAX;
        if(!io->ok || (!vacant && (id>=count || !factions[id].active))) {ok=false;break;}
        int canonical=x;
        if(!qlcg_claims_canonical(target,&canonical,z)||canonical!=x) {ok=false;break;}
        if (qlcg_claims_vacant(target,x,z)) {ok=false;break;}
        if (vacant) {ok=!qlcg_claims_at(target,x,z) && qlcg_claims_set_vacant(target,x,z,true);continue;}
        if(type==QLCG_FLAG_CHUNK) {
            int fx=factions[id].cx;
            if(flags[id]||!qlcg_claims_canonical(target,&fx,factions[id].cz)||fx!=x||factions[id].cz!=z) {
                ok=false;break;
            }
            flags[id]=true;
        }
        ok=qlcg_claims_add(target,x,z,id,type);
    }
    for(uint32_t i=0;i<count&&ok;i++) if(factions[i].active&&!flags[i]) ok=false;
    if(!world) {qlcg_claims_free(target);free(target);}
    return ok&&io->ok&&io->bytes==size;
}

static void factions_loaded(MacroWorld *world,int count,int day,const QlcgCultureSet *cultures) {
    world->faction_count=count;
    world->last_civ_day=day;
    qlcg_polity_summary(world);
    world->territory_revision++;
    if (cultures) {
        world->cultures=*cultures;
        for (int i=0;i<count;i++) qlcg_culture_assign(world,world->factions+i);
    } else qlcg_world_seed_cultures(world);
}



static bool unpack_factions(TerritoryFaction *decoded,QlcgCultureSet *cultures,const uint8_t *buf, size_t sz, MacroWorld *world, const WorldCreatorOptions *opt,
                              uint32_t save_ver,uint32_t section_version,bool *legacy,
                              char owners[MAX_FACTIONS][17]) {
    QlCodec io=qlcg_codec_mem((void *)buf,true,(uint64_t)sz);
    uint32_t cells=(uint32_t)qlcg_io_uint(&io,0,4);
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    int day=qlcg_io_i32(&io,0);
    WorldCreatorOptions dims=*opt; qlcg_sync_creator_dimensions(&dims);
    uint32_t expected=(uint32_t)dims.columns*dims.columns/(dims.map_mode==WORLD_MAP_INFINITE?1:2);
    if (!io.ok || count>MAX_FACTIONS || !cells || cells>1024u*1024u || cells!=expected ||
        (world && cells!=(uint32_t)world->cell_count)) return false;
    for (uint32_t i=0;i<count && io.ok;i++) {
        TerritoryFaction f={.id=(int)i};
        faction_record(&io,&f,section_version);
        if (f.active && (f.id!=(int)i || f.flag_cell<0 || (uint32_t)f.flag_cell>=cells)) io.ok=false;
        if (world && f.active && section_version < 10) qlcg_faction_migrate_colors(&f);
        if (section_version<10 && f.active) {f.polity_root=(uint16_t)i;f.subtree_size=1;}
        decoded[i]=f;
        if (f.active) memcpy(owners[i],f.uid,sizeof(f.uid));
    }
    if (!io.ok || (section_version >= 10 && !qlcg_polity_derive(decoded,(int)count))) return false;
    if (world) {
        qlcg_district_free(world);
        memset(world->factions, 0, sizeof(world->factions));
        memcpy(world->factions, decoded, count * sizeof(*decoded));
    }
    if (section_version>=5) qlcg_cultures_read(&io,cultures,&dims,section_version>=11);
    if (section_version>=13 && io.ok && !qlcg_polity_ties_read(&io,world,&dims)) return false;
    if (section_version<13 && world) {
        free(world->polity_ties);world->polity_ties=NULL;world->polity_tie_count=0;
    }
    if (!io.ok) return false;
    const QlcgCultureSet *loaded=section_version>=5?cultures:NULL;
    if (save_ver>=14u) {
        uint8_t mode=(uint8_t)qlcg_io_uint(&io,0,1);
        if (!io.ok || mode>2u || (section_version<3 && (mode==2u)!=(section_version==2u))) return false;
        if(mode==2u) {
            *legacy=false;
            if(!chunk_claims_read(&io,sz,world,&dims,decoded,count)) return false;
            if(world) {
                free(world->jurisdiction);world->jurisdiction=NULL;
                for(uint32_t i=0;i<cells;i++) {world->claim_faction[i]=-1;world->claim_type[i]=0;}
                factions_loaded(world,(int)count,day,loaded);
                for(uint32_t i=0;i<count;i++) if(decoded[i].active)
                    qlcg_claims_refresh_flag_cell(world,decoded[i].flag_cell);
            }
            return true;
        }
        if (mode==1u) {
            uint32_t nondef=(uint32_t)qlcg_io_uint(&io,0,4);
            if (!io.ok || nondef>cells || (uint64_t)sz-io.bytes!=(uint64_t)nondef*7u) return false;
            if (world) {
                for (uint32_t i=0;i<cells;i++) { world->claim_faction[i]=-1; world->claim_type[i]=0; }
            }
            uint32_t prev=0;
            for (uint32_t k=0;k<nondef && io.ok;k++) {
                uint32_t cell=(uint32_t)qlcg_io_uint(&io,0,4);
                uint16_t bits=(uint16_t)qlcg_io_uint(&io,0,2);
                uint8_t type=(uint8_t)qlcg_io_uint(&io,0,1);
                int faction=bits<=INT16_MAX?(int)bits:-1-(int)(UINT16_MAX-bits);
                if (cell>=cells || (k && cell<=prev) || faction< -1 || faction>=(int)count) { io.ok=false; break; }
                prev=cell;
                if (world) { world->claim_faction[cell]=(int16_t)faction; world->claim_type[cell]=type; }
            }
            if (world && io.ok) factions_loaded(world,(int)count,day,loaded);
            return io.ok && io.bytes==sz;
        }
    }
    for (uint32_t i=0;i<cells && io.ok;i++) {
        uint16_t bits=(uint16_t)qlcg_io_uint(&io,0,2);
        int faction=bits<=INT16_MAX?(int)bits:-1-(int)(UINT16_MAX-bits);
        if (faction< -1 || faction>=(int)count) io.ok=false;
        if (world && io.ok) world->claim_faction[i]=(int16_t)faction;
    }
    for (uint32_t i=0;i<cells && io.ok;i++) {
        uint8_t type=(uint8_t)qlcg_io_uint(&io,0,1);
        if (world && io.ok) world->claim_type[i]=type;
    }
    if (world && io.ok) factions_loaded(world,(int)count,day,loaded);
    return io.ok && io.bytes==sz;
}

static bool factions_read_mem(const uint8_t *buf,size_t size,MacroWorld *world,const WorldCreatorOptions *opt,
                              uint32_t save_ver,uint32_t section_version,bool *legacy,char owners[MAX_FACTIONS][17]) {
    QlcgCultureSet *cultures=calloc(1,sizeof(*cultures));
    TerritoryFaction *flags=calloc(MAX_FACTIONS,sizeof(*flags));
    bool ok=flags && cultures && unpack_factions(flags,cultures,buf,size,world,opt,save_ver,section_version,legacy,owners);
    free(flags);free(cultures);
    return ok;
}
static bool exploration_write(FILE *file, const MacroWorld *world) {
    uint64_t size=world?world->explored_count:0;
    if (size>UINT32_MAX || size>(uint64_t)QLCG_FILE_LIMIT/8u) return false;
    size_t sz=4u+(size_t)size*8u;
    uint8_t *buf=malloc(sz); if (!buf) return false;
    QlCodec io=qlcg_codec_mem(buf,false,(uint64_t)sz);
    qlcg_io_uint(&io,size,4);
    for (uint32_t i=0;i<(uint32_t)size && io.ok;i++) qlcg_io_uint(&io,world->explored_chunks[i],8);
    bool ok=io.ok && io.bytes==sz && qlcg_section_write_buf(file,"EXPL",1,buf,sz);
    free(buf);
    return ok;
}
static bool exploration_read_mem(const uint8_t *buf, size_t sz, MacroWorld *world, const WorldCreatorOptions *opt) {
    QlCodec io=qlcg_codec_mem((void *)buf,true,(uint64_t)sz);
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || (uint64_t)count>(uint64_t)(sz-4u)/8u) return false;
    uint64_t max=(uint64_t)opt->equator_chunks*(opt->equator_chunks/2), prev=0;
    uint64_t *keys=world && count?malloc((size_t)count*8u):NULL;
    if (world && count && !keys) return false;
    for (uint32_t i=0;i<count && io.ok;i++) {
        uint64_t key=qlcg_io_uint(&io,0,8);
        if ((i && key<=prev) || (opt->map_mode!=WORLD_MAP_INFINITE && key>=max)) io.ok=false;
        if (keys) keys[i]=key;
        prev=key;
    }
    if (!io.ok || io.bytes!=sz) { free(keys); return false; }
    if (world) {
        free(world->explored_chunks); world->explored_chunks=keys;
        world->explored_count=world->explored_capacity=count; keys=NULL;
    }
    free(keys);
    return true;
}
enum { INVENTORY_V18_SLOTS = 12 };
_Static_assert(INV_SLOT_TOOL_1 + 1 == INVENTORY_V18_SLOTS, "v18 inventory slots");

static void inventory_rules_fields(QlCodec *io, InventoryRules *rules) {
    if ((unsigned)rules->unlimited_weight>=INV_SCOPE_COUNT || (unsigned)rules->no_wear>=INV_SCOPE_COUNT) {
        io->ok=false;
        return;
    }
    unsigned value=(unsigned)rules->unlimited_weight | ((unsigned)rules->no_wear<<2);
    value=(unsigned)qlcg_io_uint(io,value,1);
    if (value>=16) {io->ok=false;return;}
    rules->unlimited_weight=(InventoryScope)(value&3u);
    rules->no_wear=(InventoryScope)(value>>2);
}

static bool inventory_read(FILE *file, long limit, uint32_t version, MacroWorld *world) {
    Inventory inv = {0};
    InventoryRules rules={0};
    long end;
    if (version >= 19u) {
        uint32_t section_version;
        if (!qlcg_section_open_ver(file, "INV2", limit, INV_SAVE_AUTO_EAT, &section_version, &end)) return false;
        QlCodec io = qlcg_codec(file, true, (uint64_t)(end-ftell(file)));
        if (section_version == INV_SAVE_LEGACY) inventory_legacy_fields(&io, &inv);
        else inventory_save_fields_version(&io, &inv, section_version);
        if (section_version>=INV_SAVE_WEAR) inventory_rules_fields(&io,&rules);
        if (!io.ok || ftell(file) != end) return false;
    } else {
        uint8_t grid[INV_MAX_H][INV_MAX_W];
        if (!qlcg_section_open(file, "INV1", limit, &end) ||
            end - ftell(file) != (long)(INVENTORY_V18_SLOTS + sizeof(grid)) ||
            fread(inv.equipped, INVENTORY_V18_SLOTS, 1, file) != 1 ||
            fread(grid, sizeof(grid), 1, file) != 1) return false;
        if (inv.equipped[INV_SLOT_TOOL_1] && inv.equipped[INV_SLOT_LEGS] != INV_ITEM_TOOL_BELT)
            return false;
        if (inv.equipped[INV_SLOT_PACK]) {
            memcpy(inv.pack, grid, sizeof(grid));
        } else {
            for (int y = 0; y < INV_MAX_H; y++) {
                for (int x = 0; x < INV_MAX_W; x++) {
                    if (y < INV_POCKET_H && x < INV_POCKET_W) inv.pocket[y][x] = grid[y][x];
                    else if (grid[y][x]) return false;
                }
            }
        }
        if (!inventory_legacy_valid(&inv)) return false;
    }
    if (world) {
        inventory_recover_legacy_hook(&inv);
        world->inventory = inv;
        qlcg_world_set_inventory_rules(world,rules);
    }
    return true;
}

static bool bundle_write(FILE *file, const MacroWorld *world, bool planes, QlcgSaveShares *shares);
static bool bundle_read(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, int deltas, long limit, bool planes, uint32_t save_ver);

static bool planes_write(FILE *file, const MacroWorld *world) {
    uint32_t count=world->planes?(uint32_t)(world->planes->count-1):0;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    if (count>4096) return false;
    qlcg_io_uint(&io,count,4);
    if (world->planes) for (size_t i=0;i<world->planes->count;i++) {
        const MacroWorld *part=world->planes->items[i]; if (part==world) continue;
        long begin=qlcg_section_begin_ver(file,"PLNE",5);
        WorldCreatorOptions copy=part->opt;
        qlcg_creator_sync_civilization(&copy);
        QlCodec fields=qlcg_codec(file,false,QLCG_FILE_LIMIT);
        qlcg_fields_options(&fields,&copy);
        qlcg_io_bool(&fields,copy.initial_doll);
        qlcg_fields_civilization(&fields,&copy,3);
        if (begin<0 || !fields.ok || !bundle_write(file,part,false,NULL) || !qlcg_section_finish(file,begin)) return false;
    }
    return io.ok;
}
static bool planes_read(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, long limit, uint32_t save_ver) {
    QlCodec io=qlcg_codec(file,true,(uint64_t)(limit-ftell(file)));
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>4096 || (count && opt->map_mode!=WORLD_MAP_INFINITE)) return false;
    int32_t coords[4096][2];
    for (uint32_t i=0;i<count;i++) {
        long end;
        uint32_t version;
        if (!qlcg_section_open_ver(file,"PLNE",limit,5,&version,&end)) return false;
        WorldCreatorOptions part={0}; QlCodec fields=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
        qlcg_fields_options(&fields,&part);
        part.initial_doll=qlcg_io_bool(&fields,false);
        qlcg_fields_civilization(&fields,&part,version>=4?3:version-1);
        part.cave_generation=opt->cave_generation;
        part.doll_quality=opt->doll_quality;
        if (!fields.ok || !options_valid(&part) || part.map_mode!=WORLD_MAP_INFINITE || part.world_seed!=opt->world_seed ||
            part.macro_scale_idx!=opt->macro_scale_idx || part.seed!=qlcg_infinite_seed(part.world_seed,part.plane_x,part.plane_z) ||
            (part.plane_x==opt->plane_x && part.plane_z==opt->plane_z)) return false;
        for (uint32_t j=0;j<i;j++) if (coords[j][0]==part.plane_x && coords[j][1]==part.plane_z) return false;
        coords[i][0]=part.plane_x; coords[i][1]=part.plane_z;
        long body=ftell(file);
        if (!world) { if (!bundle_read(file,NULL,&part,-1,end,false,save_ver)) return false; continue; }
        MacroWorld *archive=calloc(1,sizeof(*archive));
        if (!archive) return false;
        archive->opt=part;archive->columns=part.columns;
        if (!qlcg_portable_rivers(file,archive,end) || fseek(file,body,SEEK_SET)) { qlcg_river_archive_free(archive);free(archive);return false; }
        part.play_mode=world->opt.play_mode;
        memcpy(part.world_name,world->opt.world_name,sizeof(part.world_name));
        MacroWorld *made=version==5?
            qlcg_world_generate_for_load(&part,archive->river_archive,save_ver):
            qlcg_world_generate_with_rivers(&part,archive->river_archive);
        free(archive);
        if (!made) return false;
        bool ok=bundle_read(file,made,&part,-1,end,false,save_ver);
        if (ok) { qlcg_world_rebuild_atlas_fields(made); ok=qlcg_infinite_attach(world,made); }
        if (!ok) { qlcg_world_free(made); return false; }
    }
    return true;
}
static const char tags[8][5]={"DELT","FACT","EXPL","ICED","ASTR","RIVR","PLAN","RAIN"};
enum { SHARED_REF_BYTES=12 };

static bool shared_write(FILE *file, int index, const uint8_t *data, size_t size, QlcgSaveShares *shares) {
    const char *tag=tags[index];
    if (!shares || size<=SHARED_REF_BYTES) return qlcg_section_write_buf(file,tag,1,data,size);
    long start=ftell(file);
    if (start<0 || size>QLCG_FILE_LIMIT) return false;
    QlcgSaveSection *entries=shares->sections[index==5?0:1];
    uint32_t crc=qlcg_crc32(0,data,size);
    int entry=0;
    for (;entry<QLCG_SAVE_SLOT_COUNT && entries[entry].offset;entry++) {
        const QlcgSaveSection *previous=&entries[entry];
        if (previous->size!=size || previous->crc!=crc) continue;
        if (fseek(file,previous->offset+QLCG_SECTION_HEADER,SEEK_SET)) return false;
        uint8_t buffer[8192];
        size_t pos=0;
        while (pos<size) {
            size_t count=size-pos<sizeof(buffer)?size-pos:sizeof(buffer);
            if (fread(buffer,1,count,file)!=count) return false;
            if (memcmp(buffer,data+pos,count)) break;
            pos+=count;
        }
        if (fseek(file,start,SEEK_SET)) return false;
        if (pos==size) {
            uint8_t ref[SHARED_REF_BYTES];
            QlCodec io=qlcg_codec_mem(ref,false,sizeof(ref));
            qlcg_io_uint(&io,previous->offset,4);
            qlcg_io_uint(&io,size,4);
            qlcg_io_uint(&io,crc,4);
            return io.ok && qlcg_section_write_buf(file,tag,2,ref,sizeof(ref));
        }
    }
    if (!qlcg_section_write_buf(file,tag,1,data,size)) return false;
    if (entry<QLCG_SAVE_SLOT_COUNT) entries[entry]=(QlcgSaveSection){start,size,crc};
    return true;
}

static bool shared_read(FILE *file, int index, long limit, bool allow_ref, uint8_t **data, size_t *size, long *end) {
    long start=ftell(file);
    uint32_t version;
    const char *tag=tags[index];
    if (!qlcg_section_open_alloc(file,tag,limit,allow_ref?2:1,&version,data,size,end)) return false;
    if (version==1) return true;
    QlCodec io=qlcg_codec_mem(*data,true,*size);
    long offset=(long)qlcg_io_uint(&io,0,4);
    size_t expected=(size_t)qlcg_io_uint(&io,0,4);
    uint32_t crc=(uint32_t)qlcg_io_uint(&io,0,4);
    free(*data);
    *data=NULL;
    if (!io.ok || io.limit!=SHARED_REF_BYTES || offset<=0 || offset>=start ||
        expected<=SHARED_REF_BYTES || expected>(size_t)(start-offset) || fseek(file,offset,SEEK_SET)) return false;
    long source_end;
    if (!qlcg_section_open_alloc(file,tag,start,1,NULL,data,size,&source_end)) return false;
    if (*size==expected && qlcg_crc32(0,*data,*size)==crc && !fseek(file,*end,SEEK_SET)) return true;
    free(*data);
    *data=NULL;
    return false;
}

static bool bundle_write(FILE *file, const MacroWorld *world, bool planes, QlcgSaveShares *shares) {
    for (int k=0;k<8;k++) {
        if (k==6 && !planes) continue;
        bool ok=false;
        if (k==0) ok=deltas_write(file,world);
        else if (k==1) ok=factions_write(file,world);
        else if (k==2) ok=exploration_write(file,world) && qlcg_cave_discovery_write(file,world);
        else if (k==5) {
            uint8_t *buf=NULL; size_t sz=0;
            ok=qlcg_river_archive_encode_compact(world,&buf,&sz) && shared_write(file,k,buf,sz,shares);
            free(buf);
        } else if (k==7) {
            uint8_t *buf=NULL; size_t sz=0;
            ok=qlcg_precip_encode_compact(world,&buf,&sz) && shared_write(file,k,buf,sz,shares);
            free(buf);
        } else {
            long start=qlcg_section_begin(file,tags[k]);
            if (k==3) ok=qlcg_ice_write(file,world);
            else if (k==4) ok=qlcg_astra_events_write(file,world);
            else ok=planes_write(file,world);
            ok=start>=0 && ok && qlcg_section_finish(file,start);
        }
        if (!ok) return false;
    }
    uint32_t retained[MAX_FACTIONS];
    if(!qlcg_road_write(file,world) || !qlcg_cave_works_write(file,world) || !qlcg_cave_water_write(file,world) || !qlcg_cave_deposits_write(file,world) ||
       !qlcg_civ_economy_write_retained(file,world,retained) || !qlcg_chd_write(file,world)) return false;
    if(planes) {
        InventoryRules rules=world->inventory_rules;
        unsigned version=inventory_save_version(&world->inventory);
        if ((rules.unlimited_weight || rules.no_wear) && version < INV_SAVE_WEAR) version = INV_SAVE_WEAR;
        if (version<INV_SAVE_STACKS) version=INV_SAVE_STACKS;
        long start=qlcg_section_begin_ver(file,"INV2",version);
        if (start<0) return false;
        Inventory inv=world->inventory;
        QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
        inventory_save_fields_version(&io,&inv,version);
        if (version>=INV_SAVE_WEAR) inventory_rules_fields(&io,&rules);
        if (!io.ok || !qlcg_section_finish(file,start)) return false;
    }
    return qlcg_doll_life_write_retained(file,world,retained) && qlcg_lot_write(file,world) &&
        qlcg_water_claims_write(file,world) && qlcg_event_state_write(file,world);
}
static bool bundle_read(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, int deltas, long limit, bool planes, uint32_t save_ver) {
    bool legacy_claims=true;
    char owners[MAX_FACTIONS][17]={{0}};
    for (int k=0;k<8;k++) {
        if (k==6 && !planes) continue;
        long end=0; bool ok=false;
        if (k==0 || k==1 || k==2 || k==5 || k==7) {
            uint8_t *buf=NULL; size_t sz=0;uint32_t version=0;
            if (k==5 || k==7) {
                if (!shared_read(file,k,limit,planes && save_ver>=25u,&buf,&sz,&end)) return false;
            } else if (!qlcg_section_open_alloc(file,tags[k],limit,k==1?QLCG_FACTION_SAVE_VERSION:k==0?3:1,&version,&buf,&sz,&end)) return false;
            if (k==0) ok=(version==2 || (save_ver>=25u && version==3)) && deltas_read_mem(buf,sz,world,opt,deltas,version);
            else if (k==1) ok=version>=4 && factions_read_mem(buf,sz,world,opt,save_ver,version,&legacy_claims,owners);
            else if (k==2) ok=exploration_read_mem(buf,sz,world,opt);
            else if (k==5) {
                if (world && !world->river_archive_preloaded) { qlcg_source_rivers_free(world); qlcg_river_surface_free(world); }
                ok=qlcg_river_archive_read_mem(buf,sz,world && !world->river_archive_preloaded?world:NULL,opt);
                if (world) world->river_archive_preloaded=false;
            } else {
                ok=qlcg_precip_read_strict_mem(buf,sz,world,opt);
            }
            free(buf);
            if (!ok || ftell(file)!=end) return false;
            if(k==2 && save_ver>=30u && !qlcg_cave_discovery_read(file,limit,world))return false;
        } else {
            if (!qlcg_section_open(file,tags[k],limit,&end)) return false;
            if (k==3) ok=world?qlcg_ice_read_optional_lim(file,world,end):qlcg_ice_tail_valid_lim(file,end);
            else if (k==4) ok=qlcg_astra_events_read(file,world,end);
            else ok=planes_read(file,world,opt,end,save_ver);
            if (!ok || ftell(file)!=end) return false;
        }
    }
    if(save_ver>=40u && !qlcg_road_read(file,limit,world,opt)) return false;
    if(save_ver>=28u && !qlcg_cave_works_read(file,limit,world)) return false;
    if(save_ver>=29u && !qlcg_cave_water_read(file,limit,world)) return false;
    if(save_ver>=30u && !qlcg_cave_deposits_read(file,limit,world))return false;
    if (save_ver>=16u) {
        if (!qlcg_civ_economy_read(file,limit,world,save_ver>=17u?QLCG_CIV_ECON_SAVE_VERSION:1)) return false;
    } else if (world) {
        qlcg_civ_economy_free(world);
    }
    if(save_ver>=18u) {
        if(!qlcg_chd_read(file,limit,world)) return false;
        if(planes && !inventory_read(file,limit,save_ver,world)) return false;
    }
    if (save_ver>=21u) {
        if (!qlcg_doll_life_read(file,limit,world,owners)) return false;
    } else if (world) qlcg_doll_life_free(world);
    long lot_start,lot_end;
    uint32_t lot_version;
    if (world) {
        if (!qlcg_section_open_ver(file,"LOT1",limit,QLCG_LOT_SECTION_VERSION,&lot_version,&lot_end)) return false;
        lot_start=ftell(file);
        if (lot_start<0 || fseek(file,lot_end,SEEK_SET)) return false;
        qlcg_eng_restore_macro_deltas(world);
    } else if (!qlcg_lot_read(file,limit,NULL)) return false;
    if (save_ver>=39u && !qlcg_water_claims_read(file,limit,world,opt,owners)) return false;
    if (world && save_ver<39u) qlcg_water_claims_free(world);
    if(save_ver>=20u) {
        int cells=opt->columns*(opt->map_mode==WORLD_MAP_INFINITE?opt->columns:opt->columns/2);
        if(!qlcg_event_state_read(file,limit,world,cells)) return false;
    }
    if(ftell(file)!=limit) return false;
    if (world) {
        if (!legacy_claims && !qlcg_polity_jurisdictions(world)) return false;
        if (fseek(file,lot_start,SEEK_SET) || !qlcg_lot_read_payload(file,lot_end,lot_version,world) ||
            fseek(file,limit,SEEK_SET)) return false;
    }
    if(world && save_ver<18u) qlcg_chd_clear(world);
    if(world&&legacy_claims&&!qlcg_claims_migrate(world)) return false;
    if (world && world->opt.artificial_enabled) {
        for (int i=0;i<world->faction_count;i++) {
            const TerritoryFaction *f=world->factions+i;
            if (f->active && !qlcg_lot_local(world,f->cx,f->cz))
                qlcg_world_seed_flag_settlement(world,f,false);
        }
        if (world->life_clock_ready) qlcg_flag_sites_advance(world,world->life_minute/1440.);
    }
    if(world&&save_ver<16u) qlcg_civ_economy_update(world,world->last_civ_day,world->last_civ_day,false);
    return !world || !planes || qlcg_doll_family_reindex(world,true);
}
bool qlcg_portable_body_write_shared(FILE *file, const MacroWorld *world, QlcgSaveShares *shares) {
    return bundle_write(file,world,true,shares);
}
bool qlcg_portable_body_write(FILE *file, const MacroWorld *world) {
    return qlcg_portable_body_write_shared(file,world,NULL);
}
bool qlcg_portable_body_copy(FILE *in, long limit, FILE *out, QlcgSaveShares *shares) {
    return qlcg_portable_body_copy_version(in,limit,out,shares,QLCG_SAVE_VERSION);
}
bool qlcg_portable_body_copy_version(FILE *in, long limit, FILE *out, QlcgSaveShares *shares, uint32_t save_version) {
    long start=ftell(in);
    for (int k=0;k<8;k++) {
        long end;
        if (k!=5 && k!=7) {
            if (!qlcg_section_open_ver(in,tags[k],limit,k==1?QLCG_FACTION_SAVE_VERSION:k==0?3:1,NULL,&end) ||
                fseek(in,end,SEEK_SET)) return false;
            if(k==2 && save_version>=30u && !qlcg_cave_discovery_read(in,limit,NULL))return false;
            continue;
        }
        long pos=ftell(in);
        uint8_t *data=NULL;
        size_t size=0;
        if (!shared_read(in,k,limit,save_version>=25u,&data,&size,&end)) return false;
        QlcgSaveShares *compatible_shares=save_version>=25u?shares:NULL;
        bool ok=qlcg_file_copy_range(in,start,pos-start,out) && shared_write(out,k,data,size,compatible_shares);
        free(data);
        if (!ok || fseek(in,end,SEEK_SET)) return false;
        start=end;
    }
    return qlcg_file_copy_range(in,start,limit-start,out);
}
bool qlcg_portable_body_read_ver(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, int deltas, long limit, uint32_t save_version) {
    if (!qlcg_save_version_supported(save_version)) return false;
    return bundle_read(file,world,opt,deltas,limit,true,save_version);
}
bool qlcg_portable_body_read(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, int deltas, long limit) {
    return bundle_read(file,world,opt,deltas,limit,true,QLCG_SAVE_VERSION);
}
bool qlcg_portable_rivers(FILE *file, MacroWorld *world, long limit) {
    for (int k=0;k<=5;k++) {
        long end;
        if (k<5) {
            if (!qlcg_section_open_ver(file,tags[k],limit,k==1?QLCG_FACTION_SAVE_VERSION:k==0?3:1,NULL,&end) || fseek(file,end,SEEK_SET)) return false;
            if(k==2 && !qlcg_cave_discovery_read(file,limit,NULL))return false;
        } else {
            uint8_t *buf=NULL; size_t sz=0;
            if (!shared_read(file,k,limit,true,&buf,&sz,&end)) return false;
            bool ok=qlcg_river_archive_read_mem(buf,sz,world,world?&world->opt:NULL) && ftell(file)==end;
            free(buf);
            return ok;
        }
    }
    return false;
}
