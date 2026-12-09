#include "doll_life_save.h"
#include "doll_life_save_internal.h"
#include "doll_population.h"
#include "systems/inventory/inventory_save.h"
#include "doll_family.h"
#include "doll_ops_hooks.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/road/world_road.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_infinite.h"
#include "core/binary.h"
#include "core/i18n.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>


bool qlcg_doll_life_write(FILE *file,const MacroWorld *w) {
    unsigned count=0;
    uint32_t masks[MAX_FACTIONS]={0};
    uint32_t independents=0;
    for (const QlcgDollLifeResident *r=w->independent;r;r=r->next_independent) independents++;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=&w->factions[i];
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp) continue;
        ++count;
        masks[i]=qlcg_doll_save_saved_residents(w,f,camp);
    }
    long begin=qlcg_section_begin_ver(file,"DLL4",QLCG_DOLL_SAVE_VERSION);
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    qlcg_doll_save_clock_fields(&io,w,NULL);
    ResidentBlock *block=malloc(sizeof(*block));
    if (!block) return false;
    if (!qlcg_doll_save_write_independents(&io,w,independents,block)) {free(block);return false;}
    qlcg_io_uint(&io,count,2);
    QlcgDollLifeCamp *copy=count?malloc(sizeof(*copy)):NULL;
    if (count && !copy) {free(block);return false;}
    for (int i=0;i<w->faction_count && io.ok;i++) {
        const TerritoryFaction *f=&w->factions[i];
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp(w,f);
        if (!camp) continue;
        *copy=*camp;
        copy->nav=NULL;
        QlcgDollCampDemographics people={0};
        uint32_t mask=masks[i];
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if ((copy->active_slots&~mask)&(1u<<j)) {
            const QlcgDollLifeResident *r=copy->residents+j;
            people.count[qlcg_doll_age_band(r->age_days)][r->gestation_minutes!=0]++;
        }
        copy->active_slots=mask;
        qlcg_doll_repair_links(copy);
        qlcg_doll_save_camp_fields(&io,copy);
        qlcg_doll_save_resident_mask(&io,mask);
        qlcg_doll_save_demographics_fields(&io,&people);
        qlcg_doll_save_bucket_fields(&io,copy);
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident r=copy->residents[j];
            if (r.enclosure_target.id || r.prayer.place) {
                r.moving=false;r.routine_state=DOLL_STATE_IDLE;
            }
            if (!r.placed) {
                r.plane_x=w->opt.plane_x;r.plane_z=w->opt.plane_z;
                r.wx=f->wx+r.x;r.wz=f->wz+r.z;
            }
            qlcg_doll_save_resident_record(&io,&r,w->clan_serial,block);
        }
        qlcg_doll_save_caravan_fields(&io,copy,w);
        qlcg_doll_save_reclaim_fields(&io,copy);
    }
    free(block);
    free(copy);
    count=0;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active) count++;
    qlcg_io_uint(&io,count,2);
    for (int i=0;i<w->faction_count && io.ok;i++) if (w->factions[i].active) {
        qlcg_io_uint(&io,i,2);
        qlcg_io_f64(&io,w->factions[i].doll_birth_day);
        qlcg_io_f64(&io,w->factions[i].claim_progress);
        qlcg_io_f64(&io,w->factions[i].upgrade_progress);
        qlcg_io_bool(&io,w->factions[i].rebuilding_host);
    }
    qlcg_doll_family_write(&io,w);
    qlcg_doll_save_write_caves(&io,w);
    return io.ok && qlcg_section_finish(file,begin) && qlcg_doll_reputation_write(file,w,masks);
}


bool qlcg_doll_life_read(FILE *file,long limit,MacroWorld *w,const char owners[MAX_FACTIONS][17]) {
    long end;
    uint32_t version;
    if (!qlcg_section_open_ver(file,"DLL4",limit,QLCG_DOLL_SAVE_VERSION,&version,&end) || version!=QLCG_DOLL_SAVE_VERSION) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    MacroWorld *stage=calloc(1,sizeof(*stage));
    ResidentBlock *block=malloc(sizeof(*block));
    if (!stage || (!block)) {free(block);free(stage);return false;}
    if (w) {
        stage->opt=w->opt;stage->faction_count=w->faction_count;
        memcpy(stage->factions,w->factions,(size_t)w->faction_count*sizeof(w->factions[0]));
    }
    qlcg_doll_save_clock_fields(&io,NULL,stage);
    qlcg_doll_save_read_independents(&io,stage,w,block);
    unsigned count=(unsigned)qlcg_io_uint(&io,0,2);
    CampCaveFields caves[MAX_FACTIONS]={0};
    if (count>MAX_FACTIONS) io.ok=false;
    QlcgDollLifeCamp *camp=count && io.ok?malloc(sizeof(*camp)):NULL;
    if (count && !camp) io.ok=false;
    int previous=-1;
    for (unsigned i=0;i<count && io.ok;i++) {
        memset(camp,0,sizeof(*camp));
        camp->last_move_ms=NAN;
        qlcg_doll_save_camp_fields(&io,camp);
        if (!io.ok || camp->faction_id<=previous || (owners && strcmp(owners[camp->faction_id],camp->faction_uid)) ||
            (w && (camp->faction_id>=w->faction_count || !w->factions[camp->faction_id].active))) {io.ok=false;break;}
        previous=camp->faction_id;
        unsigned mask=qlcg_doll_save_resident_mask(&io,0);
        QlcgDollCampDemographics people={0};
        unsigned fillers=qlcg_doll_save_demographics_fields(&io,&people);
        unsigned occupied=fillers;
        {
            occupied+=qlcg_doll_save_bucket_fields(&io,camp);
            if (camp->bucket_count && stage->life_clock_ready && camp->bucket_day>qlcg_doll_game_day(stage->life_minute)) io.ok=false;
        }
        for (unsigned bits=mask;bits;bits&=bits-1) occupied++;
        if (!io.ok || occupied>(unsigned)QLCG_LIFE_RESIDENTS) {io.ok=false;break;}
        if (w && fillers) qlcg_doll_life_seed_residents(w,w->factions+camp->faction_id,camp);
        for (int j=0;j<QLCG_LIFE_RESIDENTS && io.ok;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident *r=camp->residents+j;
            *r=(QlcgDollLifeResident){0};
            qlcg_doll_save_resident_record(&io,r,stage->clan_serial,block);
            qlcg_doll_save_restore_sim_clock(&io,stage,r);
            if (r->slot!=j || !qlcg_doll_save_clan_at_home(w,r)) io.ok=false;
            if (r->placed) stage->placed_count++;
            for (int k=0;k<j;k++) if ((mask&(1u<<k)) && camp->residents[k].id==r->id) io.ok=false;
        }
        camp->active_slots=mask;
        qlcg_doll_save_caravan_fields(&io,camp,w);
        if (io.ok) {
            qlcg_doll_save_reclaim_fields(&io,camp);
            for (uint32_t bits=camp->reclaim_slots;bits;bits&=bits-1) occupied++;
            if (occupied>QLCG_LIFE_RESIDENTS) io.ok=false;
        }
        if (camp->caravan.members)
            camp->caravan.cave_minute=(int64_t)llround(fmin(stage->life_days,INT32_MAX)*1440);
        if (io.ok) caves[camp->faction_id]=(CampCaveFields){mask,camp->caravan.members,qlcg_doll_save_tunnel_mask(&camp->caravan)};
        if (w && io.ok) {
            io.ok=qlcg_doll_save_refill_demographics(stage,camp,camp->active_slots,stage->life_minute,&people,fillers);
            if (io.ok) io.ok=qlcg_doll_life_attach(stage,camp);
            if (io.ok && qlcg_doll_ops_hooks()->caravan_restore_site)
                io.ok=qlcg_doll_ops_hooks()->caravan_restore_site(stage,camp);
        }
    }
    free(block);
    free(camp);
    {
        count=(unsigned)qlcg_io_uint(&io,0,2);
        if (count>MAX_FACTIONS) io.ok=false;
        previous=-1;
        for (unsigned i=0;i<count && io.ok;i++) {
            int id=(int)qlcg_io_uint(&io,0,2);
            double birth=qlcg_io_f64(&io,0),claim=qlcg_io_f64(&io,0),upgrade=qlcg_io_f64(&io,0);
            bool rebuilding=qlcg_io_bool(&io,false);
            if (id<=previous || id>=MAX_FACTIONS || birth<0 || birth>stage->life_days ||
                claim<0 || claim>=1 || upgrade<0 || upgrade>=1 ||
                (owners && !owners[id][0]) || (w && (id>=w->faction_count || !w->factions[id].active))) {
                io.ok=false;break;
            }
            previous=id;
            stage->factions[id].doll_birth_day=birth;
            stage->factions[id].claim_progress=claim;stage->factions[id].upgrade_progress=upgrade;
            stage->factions[id].rebuilding_host=rebuilding;
        }
    }
    if (io.ok) qlcg_doll_family_read(&io,stage);
    if (io.ok) qlcg_doll_save_read_caves(&io,stage,w,caves);
    if (w && io.ok) {
        for (const QlcgDollLifeResident *r=stage->independent;r && io.ok;r=r->next_independent)
            io.ok=qlcg_doll_family_member_valid(stage,-1,r);
        for (int i=0;i<stage->faction_count && io.ok;i++) {
            const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(stage,i);
            for (int j=0;camp && io.ok && j<QLCG_LIFE_RESIDENTS;j++) if (camp->active_slots&(1u<<j))
                io.ok=qlcg_doll_family_member_valid(stage,i,camp->residents+j);
        }
        if (io.ok) io.ok=qlcg_doll_family_reindex(stage,false);
    }
    uint32_t retained[MAX_FACTIONS];
    for (size_t i=0;i<MAX_FACTIONS;i++) retained[i]=caves[i].residents;
    bool ok=io.ok && ftell(file)==end && qlcg_doll_reputation_read(file,limit,stage,retained,w!=NULL);
    if (w && ok) {
        qlcg_doll_life_free(w);
        w->doll_life=stage->doll_life;stage->doll_life=NULL;
        w->caravan_sites=stage->caravan_sites;stage->caravan_sites=NULL;
        w->caravan_revision++;
        w->doll_family=stage->doll_family;stage->doll_family=NULL;
        w->doll_reputation=stage->doll_reputation;stage->doll_reputation=NULL;
        w->independent=stage->independent;stage->independent=NULL;
        w->placed_count=stage->placed_count;w->independent_serial=stage->independent_serial;
        w->clan_serial=stage->clan_serial;
        w->saved_host=stage->saved_host;w->life_clock_ready=stage->life_clock_ready;
        w->life_minute=stage->life_minute;w->life_days=stage->life_days;
        w->doll_contact_order=stage->doll_contact_order;
        for (int i=0;i<w->faction_count;i++) {
            w->factions[i].doll_birth_day=stage->factions[i].doll_birth_day;
            w->factions[i].claim_progress=stage->factions[i].claim_progress;
            w->factions[i].upgrade_progress=stage->factions[i].upgrade_progress;
            w->factions[i].rebuilding_host=stage->factions[i].rebuilding_host;
        }
    }
    qlcg_doll_life_free(stage);free(stage);
    return ok;
}
