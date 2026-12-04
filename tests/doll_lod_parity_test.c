#include "systems/dolls/doll_tier.h"
#include "systems/dolls/doll_affordance.h"
#include "systems/dolls/doll_population.h"
#include "systems/dolls/doll_life_save.h"
#include "systems/dolls/doll_family.h"
#include "systems/world/world_polity.h"
#include "systems/world/world_chronicle.h"
#include "systems/world/world_claims.h"
#include "systems/world/world_lot.h"
#include "systems/world/surface_stream.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DAY=1440, MORNING=420, RUN_MINUTES=7*DAY };

static QlcgDollLifeResident body(uint32_t id,int slot) {
    QlcgDollLifeResident r={.id=id,.slot=(uint8_t)slot,.role=DOLL_ROLE_GATHER,
        .meal_day=INT_MIN,.tea_day=INT_MIN,.last_contact_day=INT_MIN,.temperature=37,
        .will=1000,.satiety=643,.energy=650,.social=540,.age_days=25*365.,
        .durability=9000,.max_days=18000,.seat_slot=-1,.home_slot=-1,
        .sim_ready=true,.last_sim_minute=MORNING,.home=QLCG_SETTLEMENT_PARTS};
    return r;
}

static MacroWorld *fixture(unsigned camps,unsigned residents) {
    MacroWorld *w=calloc(1,sizeof(*w));
    assert(w && camps<=MAX_FACTIONS && residents<=QLCG_LIFE_RESIDENTS);
    GameSettings settings=qlcg_default_settings();
    w->opt=qlcg_default_creator_options(PLAY_MODE_LEISURE,&settings);
    w->opt.artificial_enabled=true;w->opt.flag_independence=false;
    w->opt.doll_quality=DOLL_QUALITY_NORMAL;
    w->columns=8;w->rows=4;w->cell_count=32;
    w->circumference=8192;w->equator_chunks=8192/CHUNK_SIZE;
    w->faction_count=(int)camps;w->last_civ_day=INT_MIN;
    w->life_clock_ready=true;w->life_minute=MORNING;
    for (unsigned i=0;i<camps;i++) {
        TerritoryFaction *f=w->factions+i;
        f->active=true;f->id=(int)i;f->cx=(int)(i%16)+4;f->cz=(int)(i/16)+4;
        f->wx=f->cx*CHUNK_SIZE;f->wz=f->cz*CHUNK_SIZE;
        f->occupations[qlcg_doll_job(DOLL_ROLE_GATHER)]=(uint8_t)residents;
        f->leader_id=10000+32*i;
        snprintf(f->uid,sizeof(f->uid),"%016x",i+1);
        QlcgDollLifeCamp camp={.faction_id=(int)i,.tier=DOLL_LIFE_DORMANT,.last_minute=MORNING,
            .guard_day=INT_MIN};
        memcpy(camp.faction_uid,f->uid,sizeof(camp.faction_uid));
        for (unsigned j=0;j<residents;j++) {
            camp.active_slots|=1u<<j;
            camp.residents[j]=body(f->leader_id+j,(int)j);
            camp.residents[j].x=(float)(j%4)*2.f;
            camp.residents[j].z=(float)(j/4)*2.f;
        }
        strcpy(camp.residents[0].name,"leader");
        assert(qlcg_doll_life_attach(w,&camp));
    }
    return w;
}

static void destroy(MacroWorld *world) {
    free(world->polity_ties);
    qlcg_chronicle_free(world);
    qlcg_doll_life_free(world);
    free(world);
}

static QlcgDollLifeCamp *camp_at(MacroWorld *w,int i) {
    return (QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,i);
}

static long roundtrip(MacroWorld *w) {
    FILE *file=tmpfile();
    assert(file && qlcg_doll_life_write(file,w));
    long end=ftell(file);
    rewind(file);
    uint32_t version=0;
    long section_end;
    assert(qlcg_section_open_ver(file,"DLL4",end,QLCG_DOLL_SAVE_VERSION,&version,&section_end));
    assert(version==QLCG_DOLL_SAVE_VERSION && section_end<end);
    assert(fseek(file,section_end,SEEK_SET)==0 && qlcg_section_open(file,"DPER",end,&section_end) && section_end==end);
    rewind(file);
    assert(qlcg_doll_life_read(file,end,w,NULL));
    fclose(file);
    return end;
}

static void compact_resident_records(void) {
    MacroWorld *w=fixture(1,2);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    camp->residents[1].will=999;
    camp->residents[1].physiology_rest=true;
    camp->residents[1].last_sim_minute=MORNING-1;
    w->clan_serial=1;
    for (int i=0;i<2;i++) {
        camp->residents[i].clan.serial=1;
        strcpy(camp->residents[i].clan.name,"归舟");
        assert(inventory_add_count(&camp->residents[i].inventory,INV_ITEM_GRAIN,18)==18);
    }
    camp->crops[99]=(QlcgDollLifeHarvest){.day=97,.food=42,.pending=true};
    strcpy(camp->residents[0].name,"leader");
    camp->residents[0].personality=(QlcgDollPersonality){.temporal=0x87654321u,.tags=9,.assigned=true};
    camp->residents[0].self_meal_day=0;
    camp->residents[0].self_meals=DOLL_SELF_BREAKFAST|DOLL_SELF_LUNCH;
    camp->residents[0].self_meal=DOLL_SELF_LUNCH;
    camp->residents[0].task=DOLL_LIFE_MEAL;
    camp->residents[0].target=DOLL_LIFE_HOME;
    camp->residents[1].personality=(QlcgDollPersonality){.temporal=0,.tags=15,.assigned=true};
    QlcgDollLifeResident named=camp->residents[0],anonymous=camp->residents[1];
    w->doll_tiered=true;
    long compact=roundtrip(w);
    camp=camp_at(w,0);
    assert(w->doll_tiered);
    assert(camp->crops[99].day==97 && camp->crops[99].food==42 && camp->crops[99].pending);
    assert(camp->residents[0].id==named.id && !strcmp(camp->residents[0].name,named.name));
    assert(camp->residents[0].personality.assigned &&
        camp->residents[0].personality.temporal==named.personality.temporal &&
        camp->residents[0].personality.tags==named.personality.tags &&
        camp->residents[0].self_meal_day==0 && camp->residents[0].self_meals==3 &&
        camp->residents[0].self_meal==DOLL_SELF_LUNCH && camp->residents[0].target==DOLL_LIFE_HOME);
    const QlcgDollLifeResident *r=camp->residents+1;
    assert(!r->personality.assigned &&
        qlcg_doll_resident_personality(r).temporal==qlcg_doll_personality_from_id(r->id).temporal);
    assert(r->id==anonymous.id && !r->name[0] && r->age_days==anonymous.age_days &&
        r->max_days==anonymous.max_days && r->durability==anonymous.durability && r->satiety==anonymous.satiety &&
        r->physiology_rest && r->last_sim_minute==MORNING-1 && !strcmp(r->clan.name,anonymous.clan.name));
    assert(!memcmp(&r->inventory,&anonymous.inventory,sizeof(r->inventory)));
    assert(!memcmp(&camp->residents[0].inventory,&named.inventory,sizeof(named.inventory)));
    printf("PASS lossless named/unnamed save, current DLL4 %ld bytes\n",compact);
    destroy(w);
}

typedef struct { int64_t minute; QlcgDollEvent event; uint32_t roll; } Event;
typedef struct { Event entries[128]; unsigned count; } Events;

static void log_event(QlcgDollLifeResident *r,int64_t minute,QlcgDollEvent type,uint32_t roll,void *context) {
    if (r->id!=10000) return;
    Events *events=context;
    assert(events->count<128);
    events->entries[events->count++]=(Event){minute,type,roll};
    if (type==DOLL_EVENT_INJURY) r->will_shock+=5;
}

static QlcgDollLifeResident run_week(QlcgDollTier tier,bool switch_and_save,bool managed,Events *events) {
    MacroWorld *w=fixture(1,1);
    qlcg_doll_life_prepare_frame(w);
    QlcgDollEventRules rules={{1.5,1.,.75},log_event,events};
    qlcg_doll_set_event_rules(w,&rules);
    QlcgDollLifeResident *r=camp_at(w,0)->residents;
    r->controlled=!managed;r->company=true;r->satiety=1000;r->energy=200;
    if (!managed) r->gestation_minutes=20000;
    assert(inventory_add_count(&r->inventory,INV_ITEM_GRAIN,18)==18);
    for (int i=0;i<INV_CELL_COUNT;i++) {
        int cols,rows;
        inventory_grid_dimensions(&r->inventory,INV_GRID_POCKET,&cols,&rows);
        if (i>=cols*rows) break;
        InventoryPosition p={i%cols,i/cols,INV_GRID_POCKET};
        if (inventory_at(&r->inventory,&p)==INV_ITEM_GRAIN) inventory_set_auto_eat(&r->inventory,p,true);
    }
    for (int elapsed=0;elapsed<RUN_MINUTES;) {
        if (switch_and_save && elapsed==3*DAY) {
            roundtrip(w);
            qlcg_doll_set_event_rules(w,&rules);
            tier=DOLL_TIER_T4;
            r=camp_at(w,0)->residents;
            r->controlled=!managed;r->company=true;
        }
        int stride=qlcg_doll_tier_cadence[tier].minutes;
        if (RUN_MINUTES-elapsed<stride) stride=RUN_MINUTES-elapsed;
        r->tier_ready=true;r->sim_tier=(uint8_t)tier;
        elapsed+=stride;
        qlcg_doll_life_clock(w,(MORNING+elapsed)*60000.);
    }
    QlcgDollLifeResident result=*r;
    destroy(w);
    return result;
}

static void parity(void) {
    const QlcgDollTier tiers[]={DOLL_TIER_T0,DOLL_TIER_T4,DOLL_TIER_T6,DOLL_TIER_T8,DOLL_TIER_T8};
    Events reference={0};
    QlcgDollLifeResident exact=run_week(tiers[0],false,false,&reference);
    assert(reference.count>0 && exact.gestation_minutes==20000-RUN_MINUTES);
    for (unsigned i=1;i<sizeof(tiers)/sizeof(*tiers);i++) {
        Events records={0};
        QlcgDollLifeResident other=run_week(tiers[i],i==4,false,&records);
        assert(abs((int)exact.satiety-other.satiety)<=1);
        assert(abs((int)exact.energy-other.energy)<=1);
        assert(abs((int)exact.will-other.will)<=1);
        assert(fabs(exact.durability-other.durability)<=1.e-6);
        assert(exact.gestation_minutes==other.gestation_minutes && exact.miscarried==other.miscarried);
        assert(reference.count==records.count);
        for (unsigned j=0;j<records.count;j++) {
            const Event *a=reference.entries+j,*b=records.entries+j;
            assert(a->minute==b->minute && a->event==b->event && a->roll==b->roll);
        }
    }
    printf("PASS seven-day fixed tier and save/reload parity, %u timed events\n",reference.count);
    Events managed_exact={0},managed_coarse={0};
    QlcgDollLifeResident a=run_week(DOLL_TIER_T0,false,true,&managed_exact);
    QlcgDollLifeResident b=run_week(DOLL_TIER_T8,true,true,&managed_coarse);
    assert(abs((int)a.satiety-b.satiety)<=1 && abs((int)a.energy-b.energy)<=1 &&
        abs((int)a.will-b.will)<=1 && fabs(a.durability-b.durability)<=1.e-6);
    assert(managed_exact.count==managed_coarse.count);
}

static void contact_and_diplomacy(void) {
    MacroWorld *w=fixture(3,3);
    TerritoryFaction *f=w->factions,*subject=f+1,*foreign=f+2;
    strcpy(subject->parent_uid,f->uid);
    assert(qlcg_polity_derive(f,3));
    QlcgDollLifeCamp *camp=camp_at(w,0);
    QlcgDollRef leader=qlcg_doll_ref(w,0,camp->residents[0].id);
    QlcgDollRef other=qlcg_doll_ref(w,0,camp->residents[1].id);
    const QlcgDollViewScope empty={0};
    QlcgDollTierView view=qlcg_doll_tier_view(w,&empty,MORNING);
    assert(!qlcg_doll_tier_owned(&view,w,f));
    w->active_host=other;
    view=qlcg_doll_tier_view(w,&empty,MORNING);
    assert(qlcg_doll_tier_owned(&view,w,f) && !qlcg_doll_tier_owned(&view,w,subject));
    w->active_host=leader;
    view=qlcg_doll_tier_view(w,&empty,MORNING);
    assert(qlcg_doll_tier_owned(&view,w,subject) && !qlcg_doll_tier_owned(&view,w,foreign));
    QlcgDollRef a=qlcg_polity_faction_ref(w,f),b=qlcg_polity_faction_ref(w,foreign);
    assert(qlcg_polity_event(w,a,b,POLITY_DECLARE_WAR) && qlcg_polity_status(w,b,a)==POLITY_AT_WAR);
    assert(qlcg_polity_event(w,b,a,POLITY_PEACE) && qlcg_polity_status(w,a,b)==POLITY_NEUTRAL);
    assert(qlcg_polity_event(w,b,a,POLITY_FORM_ALLIANCE));
    unsigned char bytes[128];
    QlCodec io=qlcg_codec_mem(bytes,false,sizeof(bytes));
    qlcg_polity_ties_write(&io,w);
    assert(io.ok && io.bytes>4);
    io=qlcg_codec_mem(bytes,true,io.bytes);
    assert(qlcg_polity_ties_read(&io,w,&w->opt) && qlcg_polity_status(w,a,b)==POLITY_ALLIED);
    assert(qlcg_polity_event(w,b,a,POLITY_END_ALLIANCE) && qlcg_polity_status(w,b,a)==POLITY_NEUTRAL);

    assert(qlcg_doll_family_birth(w,0,camp->residents+2,0,camp->residents));
    uint32_t child=camp->residents[2].id;
    camp->residents[2].age_days=1;camp->residents[2].durability=1000;
    assert(qlcg_doll_heir(w,f,camp)==child);
    assert(qlcg_doll_record_contact(w,other,MORNING*60000.,DOLL_CONTACT_GIFT));
    uint64_t order=camp->residents[1].contact_order;
    assert(order && qlcg_doll_contact_age(camp->residents+1,7)==7);
    w->life_minute=MORNING+7*DAY;
    assert(qlcg_doll_life_resident_retained(w,f,camp->residents+1));
    roundtrip(w);
    camp=camp_at(w,0);
    assert(camp->residents[1].id==other.id && camp->residents[1].contact_order==order);
    w->life_minute=MORNING+8*DAY;
    assert(!qlcg_doll_life_resident_retained(w,f,camp->residents+1));
    assert(qlcg_doll_heir(w,f,camp)==child);
    qlcg_doll_retire_slot(w,f,camp,0);
    assert(f->leader_id==child);
    destroy(w);
    puts("PASS host allegiance, diplomacy, child succession and seven-day save protection");
}

static bool in_atlas(const void *context,const MacroWorld *world,double x,double z) {
    (void)context;(void)world;(void)x;(void)z;
    return true;
}

static QlcgDollViewScope distant_view(void) {
    return (QlcgDollViewScope){.tiered=true,.active=true,.cam_x=3000,.cam_z=3000,
        .view_radius_m=128,.standby_radius_m=288,.mid_radius_m=800};
}

static void buckets(void) {
    MacroWorld *w=fixture(1,5);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    QlcgDollRef protected=qlcg_doll_ref(w,0,camp->residents[4].id);
    assert(qlcg_doll_record_contact(w,protected,MORNING*60000.,DOLL_CONTACT_DIALOGUE));
    uint32_t anonymous=camp->residents[2].id;
    camp->residents[3].gestation_minutes=20*DAY;
    QlcgDollViewScope view=distant_view();
    qlcg_doll_life_update_view(w,MORNING*60000.,.01,0,0,&view);
    assert(camp->bucket_count && !qlcg_doll_member(w,0,anonymous) && qlcg_doll_resolve(w,protected,NULL,NULL));
    assert(qlcg_civ_npc_count(w,w->factions)==5);
    assert(camp->buckets[0].count==1);
    roundtrip(w);
    assert(camp_at(w,0)->bucket_count && !qlcg_doll_member(w,0,anonymous));
    RegionData region={0};
    view.region=&region;view.cam_x=w->factions[0].wx;view.cam_z=w->factions[0].wz;
    w->last_civ_day=0;
    qlcg_doll_life_update_view(w,MORNING*60000.,1,0,0,&view);
    camp=camp_at(w,0);
    assert(!camp->bucket_count && qlcg_civ_npc_count(w,w->factions)==5 && !qlcg_doll_member(w,0,anonymous));
    for (int i=0;i<5;i++) assert(camp->active_slots&(1u<<i));
    destroy(w);

    w=fixture(1,3);
    camp_at(w,0)->residents[0].name[0]=0;
    roundtrip(w);
    camp=camp_at(w,0);
    assert(camp->residents[0].last_sim_minute==MORNING && camp->residents[0].last_contact_day==INT_MIN);
    destroy(w);
    puts("PASS live collapse, DLL4 bucket persistence, expansion and unnamed-resident state");
}

static void tiered_save_compaction(void) {
    MacroWorld *w=fixture(1,QLCG_LIFE_RESIDENTS);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    uint32_t empty=camp->residents[2].id,carrying=camp->residents[3].id;
    assert(inventory_add(&camp->residents[3].inventory,INV_ITEM_HOE));
    camp->residents[4].gestation_minutes=7*DAY;camp->residents[4].can_gestate=true;
    uint32_t pregnant=camp->residents[4].id;
    qlcg_doll_life_prepare_frame(w);
    FILE *file=tmpfile();
    assert(file && qlcg_doll_life_write(file,w));
    long size=ftell(file);
    rewind(file);
    assert(qlcg_doll_life_read(file,size,w,NULL) && w->doll_tiered);
    camp=camp_at(w,0);
    uint32_t rebuilt=camp->residents[2].id;
    assert(rebuilt && rebuilt!=empty && !qlcg_doll_member(w,0,empty));
    assert(qlcg_civ_npc_count(w,w->factions)==QLCG_LIFE_RESIDENTS);
    const QlcgDollLifeResident *r=qlcg_doll_member(w,0,carrying);
    assert(r && inventory_grid_item(&r->inventory,INV_GRID_POCKET,0,0)==INV_ITEM_HOE);
    r=qlcg_doll_member(w,0,pregnant);
    assert(r && r->gestation_minutes==7*DAY && r->can_gestate);
    rewind(file);
    assert(qlcg_doll_life_read(file,size,w,NULL) && camp_at(w,0)->residents[2].id==rebuilt);
    fclose(file);
    camp=camp_at(w,0);
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) {
        QlcgDollRef ref=qlcg_doll_ref(w,0,camp->residents[i].id);
        assert(qlcg_doll_record_contact(w,ref,MORNING*60000.,DOLL_CONTACT_DIALOGUE));
    }
    long full=roundtrip(w);
    assert(size<full/2);
    printf("PASS tiered DLL4 compaction, %ld to %ld bytes\n",full,size);
    destroy(w);
}

static void nearby_buckets_and_succession(void) {
    MacroWorld *w=fixture(1,5);
    TerritoryFaction *f=w->factions;
    QlcgDollLifeCamp *camp=camp_at(w,0);
    for (int i=0;i<5;i++) camp->residents[i].indoor=true;
    QlcgDollViewScope view=distant_view();
    view.cam_x=f->wx+500;view.cam_z=f->wz;
    for (int i=0;i<5;i++) qlcg_doll_life_update_view(w,MORNING*60000.,.3,0,0,&view);
    assert(!camp->bucket_count && camp->active_slots==31 && !f->generations);

    view=distant_view();
    int64_t next_day=MORNING+DAY;
    qlcg_doll_life_update_view(w,next_day*60000.,.3,0,0,&view);
    assert(camp->bucket_count && qlcg_civ_npc_count(w,f)==5);
    unsigned survivors=0;
    for (unsigned i=0;i<camp->bucket_count;i++) survivors+=camp->buckets[i].count;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i))
        camp->residents[i].durability=.0004;
    uint32_t leader=f->leader_id;
    qlcg_doll_life_clock(w,(next_day+2)*60000.);
    assert(f->active && f->leader_id && f->leader_id!=leader);
    assert(qlcg_doll_member(w,0,f->leader_id) && qlcg_civ_npc_count(w,f)==survivors);
    assert(camp->active_slots && !camp->bucket_count);
    qlcg_doll_life_clock(w,(next_day+2)*60000.);
    assert(qlcg_civ_npc_count(w,f)==survivors);
    destroy(w);
}

static void independent_host_inventory(void) {
    MacroWorld *w=fixture(0,0);
    QlcgDollLifeResident *r=qlcg_doll_new_body(w,-1,"host",MORNING*60000.);
    assert(r && qlcg_doll_life_set_controlled(w,-1,r->id,true));
    Inventory bag={0};
    assert(inventory_add_count(&bag,INV_ITEM_GRAIN,2)==2);
    w->active_host=qlcg_doll_ref(w,-1,r->id);
    w->active_host_inventory=&bag;
    QlcgDollViewScope view=distant_view();
    qlcg_doll_life_update_view(w,(MORNING+1)*60000.,.3,0,0,&view);
    assert(r->last_sim_minute==MORNING+1 && inventory_has_items(&r->inventory));
    assert(!memcmp(&r->inventory,&bag,sizeof(bag)));
    destroy(w);
}

static void t4_route_and_explicit_flush(void) {
    MacroWorld *w=fixture(2,3);
    TerritoryFaction *f=w->factions;
    QlcgDollLifeResident *r=camp_at(w,0)->residents+2;
    r->x=12;r->z=12;r->task=DOLL_LIFE_MEAL;r->until_minute=MORNING+12;
    float ground[9]={2,2,2,2,2,2,2,2,2};
    float water[9]={0};
    RegionData region={.center_x=f->wx,.center_z=f->wz,.origin_x=-16,.origin_z=-16,
        .width=3,.height=3,.step=16,.heights=ground,.water_levels=water};
    QlcgDollViewScope view=distant_view();
    view.region=&region;view.cam_x=f->wx+125;view.cam_z=f->wz;
    for (int i=0;i<3;i++) qlcg_doll_life_update_view(w,(MORNING+1)*60000.,.1,0,0,&view);
    assert(r->movement_tier==DOLL_TIER_T4 && r->nav_count>0);
    assert(hypotf(r->x-12,r->z-12)>.01f);
    assert(w->life_minute==MORNING+1 && r->last_sim_minute==MORNING);
    qlcg_doll_life_clock(w,(MORNING+1)*60000.);
    assert(r->last_sim_minute==MORNING+1);
    destroy(w);
}

static void visible_meal_and_host_seat(void) {
    MacroWorld *w=fixture(1,2);
    TerritoryFaction *f=w->factions;
    QlcgDollLifeCamp *camp=camp_at(w,0);
    QlcgDollLifeResident *host=camp->residents,*r=camp->residents+1;
    f->is_player=true;
    int home_cx=f->cx+1,home_cz=f->cz;
    assert(qlcg_claims_add(w,home_cx,home_cz,0,QLCG_TERRITORY_CHUNK));
    assert(qlcg_claims_add(w,home_cx+1,home_cz,0,QLCG_TERRITORY_CHUNK));
    int room=-1,door_grass=-1,door_wood=-1;
    for(int i=0;i<qlcg_building_model_count();i++) {
        const QlcgBuildingModel *model=qlcg_building_model_info(i);
        if(!strcmp(model->id,"house_0001_room_1_antler")) room=i;
        if(!strcmp(model->id,"house_0001_door_1_grass")) door_grass=i;
        if(!strcmp(model->id,"house_0001_door_1_woodplank")) door_wood=i;
    }
    assert(room>=0 && door_grass>=0 && door_wood>=0);
    QlcgSettlementPart parts[]={
        {.model=room,.scale=1,.parent=-1},
        {.model=room,.scale=1,.parent=-1,.x=8},
        {.model=door_grass,.scale=1,.parent=0,.primary_entrance=true},
        {.model=door_wood,.scale=1,.parent=1}
    };
    assert(qlcg_lot_socket(parts,parts+2) && qlcg_lot_socket(parts+1,parts+3));
    QlcgLot home={.type=LOT_CUSTOM,.count=4,.parts=parts,.extra_x=1};
    assert(qlcg_lot_commit(w,home_cx,home_cz,&home));
    QlcgSettlementPart side_parts[]={parts[0],parts[2]};
    QlcgLot side={.type=LOT_CUSTOM,.count=2,.parts=side_parts,.extra_x=1,.offset_x=1};
    assert(!qlcg_lot_commit(w,home_cx+1,home_cz,&side));
    side_parts[1].primary_entrance=false;
    assert(qlcg_lot_commit(w,home_cx+1,home_cz,&side));
    f->town_cx=home_cx;f->town_cz=home_cz;
    f->additional_residents=1;
    uint32_t newcomer=10999;
    f->residents[0]=(QlcgTownResident){.id=newcomer,.job=(uint8_t)qlcg_doll_job(DOLL_ROLE_GATHER)};
    const QlcgDollLifeResident *promoted=qlcg_doll_life_ensure_resident(w,f,newcomer,MORNING*60000.);
    QlcgDollLifeResident *resident=camp->residents+2;
    assert(promoted==resident && resident->home_bound && resident->home_part==QLCG_CUSTOM_HOME_PART);
    assert(qlcg_doll_life_set_name(w,f->id,newcomer,"resident"));
    resident->satiety=1000;
    assert(qlcg_civ_economy_update(w,0,0,false));
    assert(qlcg_civ_economy_ration(w,f,0));
    w->active_host=qlcg_doll_ref(w,0,host->id);
    host->controlled=true;host->placed=true;
    host->wx=f->wx+1.85f;host->wz=f->wz+1.45f;
    float ground[9]={2,2,2,2,2,2,2,2,2},water[9]={0};
    RegionData region={.center_x=f->wx,.center_z=f->wz,.origin_x=-16,.origin_z=-16,
        .width=3,.height=3,.step=16,.heights=ground,.water_levels=water};
    QlcgDollViewScope view=distant_view();
    view.region=&region;view.cam_x=f->wx;view.cam_z=f->wz;
    r->satiety=300;r->x=0;r->z=0;
    qlcg_doll_life_update_view(w,(MORNING+1)*60000.,.1,0,0,&view);
    assert(r->task==DOLL_LIFE_MEAL && r->satiety<=625 && !camp->meals);
    QlcgCampNavCache *nav=camp->nav;
    int seat=qlcg_camp_seat_at(nav,1.85f,1.45f,.35f);
    assert(seat>=0);
    assert(nav->slots[seat].usage_epoch==nav->usage_epoch && nav->slots[seat].owners[0]==host->id);
    assert(resident->home_slot>=0 && nav->slots[resident->home_slot].cx==home_cx);
    QlcgAffordance door=nav->slots[resident->home_slot];
    assert(door.sealed_entrance && door.part_idx==2 && door.home_part_idx==QLCG_CUSTOM_HOME_PART);
    int homes=0,work_entries=0;
    for (int i=0;i<nav->slot_count;i++) {
        const QlcgAffordance *entry=nav->slots+i;
        if (entry->cz!=home_cz || (entry->cx!=home_cx && entry->cx!=home_cx+1)) continue;
        homes+=entry->kind==AFF_RABBIT_HOLE;
        work_entries+=entry->kind==AFF_WORK_ENTRY;
    }
    assert(homes==1 && work_entries==3);
    resident->home_slot=-1;resident->indoor=true;resident->tier_ready=true;
    resident->sim_tier=DOLL_TIER_T6;resident->task=DOLL_LIFE_HARVEST;
    view.view_revision++;
    qlcg_doll_life_update_view(w,(MORNING+1)*60000.,0,0,0,&view);
    if (resident->indoor || hypotf(resident->x-door.entry_x,resident->z-door.entry_z)>=.02f)
        fprintf(stderr,"bound home exit: indoor=%d tier=%u position=%.2f,%.2f expected=%.2f,%.2f\n",
                resident->indoor,resident->sim_tier,resident->x,resident->z,door.entry_x,door.entry_z);
    assert(!resident->indoor && hypotf(resident->x-door.entry_x,resident->z-door.entry_z)<.02f);
    for (int i=2;i<=30 && !camp->meals;i++) for (int frame=0;frame<10;frame++)
        qlcg_doll_life_update_view(w,(MORNING+i)*60000.,.1,0,0,&view);
    assert(camp->meals==1 && r->satiety>=990 && r->meal_day!=INT_MIN);

    parts[0].yaw=QLCG_PI*.5f;
    parts[2].model=door_wood;
    assert(qlcg_lot_socket(parts,parts+2) && qlcg_lot_commit(w,home_cx,home_cz,&home));
    nav=qlcg_camp_nav_sync(w,f,camp);
    assert(nav && resident->home_bound && resident->home_part==QLCG_CUSTOM_HOME_PART && resident->home_slot>=0);
    QlcgAffordance replacement=nav->slots[resident->home_slot];
    assert(replacement.part_idx==2 && hypotf(replacement.entry_x-door.entry_x,replacement.entry_z-door.entry_z)>1);
    resident->indoor=true;resident->placed=false;
    parts[2].primary_entrance=false;
    assert(qlcg_lot_commit(w,home_cx,home_cz,&home));
    side_parts[1].primary_entrance=true;
    assert(qlcg_lot_commit(w,home_cx+1,home_cz,&side));
    nav=qlcg_camp_nav_sync(w,f,camp);
    QlcgCampHome address={home_cx,home_cz,QLCG_CUSTOM_HOME_PART};
    assert(resident->home_bound && resident->home_slot==qlcg_camp_home_at(nav,address) && resident->home_slot>=0);
    assert(nav->slots[resident->home_slot].cx==home_cx+1 && resident->indoor);
    replacement=nav->slots[resident->home_slot];
    int stock=-1;
    for (int i=0;i<nav->slot_count;i++)
        if (nav->slots[i].kind==AFF_RABBIT_HOLE && nav->slots[i].cx==f->cx && nav->slots[i].cz==f->cz) {stock=i;break;}
    assert(stock>=0);
    QlcgCampHome other=qlcg_camp_home_address(nav,stock);
    w->active_host=qlcg_doll_ref(w,f->id,r->id);
    assert(!qlcg_doll_assign_home(w,f,resident->id,other.cx,other.cz,other.part));
    w->active_host=qlcg_doll_ref(w,f->id,host->id);
    f->is_player=false;
    assert(!qlcg_doll_assign_home(w,f,r->id,other.cx,other.cz,other.part));
    assert(qlcg_doll_assign_home(w,f,resident->id,other.cx,other.cz,other.part));
    assert(!resident->indoor && resident->home_slot==stock &&
           hypotf(resident->x-replacement.entry_x,resident->z-replacement.entry_z)<.02f);
    assert(qlcg_doll_assign_home(w,f,resident->id,address.cx,address.cz,address.part));
    f->is_player=true;

    FILE *lots=tmpfile(),*dolls=tmpfile();
    assert(lots && dolls && qlcg_lot_write(lots,w) && qlcg_doll_life_write(dolls,w));
    long lot_end=ftell(lots),doll_end=ftell(dolls);
    rewind(lots);rewind(dolls);
    assert(qlcg_lot_read(lots,lot_end,w) && qlcg_doll_life_read(dolls,doll_end,w,NULL));
    fclose(lots);fclose(dolls);
    camp=camp_at(w,0);
    resident=qlcg_doll_member(w,0,newcomer);
    assert(resident && resident->home_bound && resident->home_cx==address.cx &&
           resident->home_cz==address.cz && resident->home_part==address.part);
    const QlcgLot *saved_side=qlcg_lot_local(w,home_cx+1,home_cz);
    assert(qlcg_lot_primary_entrance(saved_side)==1);
    nav=qlcg_camp_nav_sync(w,f,camp);
    int restored=qlcg_camp_home_at(nav,address);
    assert(restored>=0 && qlcg_camp_resolve_home(nav,camp,resident)==restored);

    resident->indoor=true;
    qlcg_lot_remove(&side,1);
    assert(qlcg_lot_commit(w,home_cx+1,home_cz,&side));
    nav=qlcg_camp_nav_sync(w,f,camp);
    assert(nav && resident->home_slot<0 && !resident->home_bound && !resident->indoor);
    assert(hypotf(resident->x-replacement.entry_x,resident->z-replacement.entry_z)<.02f);
    assert(qlcg_camp_home_at(nav,address)<0);
    puts("PASS named housing, multi-chunk entrance replacement, assignment permissions and removal");
    qlcg_lot_free(w);
    qlcg_civ_economy_free(w);
    qlcg_claims_free(w);
    destroy(w);
}

static void thresholds(void) {
    MacroWorld *w=fixture(1,1);
    QlcgDollLifeResident *r=camp_at(w,0)->residents;
    QlcgDollViewScope scope=distant_view();
    scope.cam_x=0;scope.cam_z=0;
    TerritoryFaction *f=w->factions;
    f->wx=0;f->wz=0;
    QlcgDollTierView view=qlcg_doll_tier_view(w,&scope,MORNING);
    const float distances[]={32,96,128,288,800,801};
    const unsigned tiers[]={DOLL_TIER_T0,DOLL_TIER_T1,DOLL_TIER_T3,DOLL_TIER_T5,DOLL_TIER_T6,DOLL_TIER_T6};
    for (unsigned i=0;i<6;i++) {
        r->x=distances[i];
        QlcgDollTierCandidate e=qlcg_doll_tier_candidate(&view,w,f,camp_at(w,0),r,0,false,false,-1);
        assert(e.ring==i && e.base==tiers[i]);
    }
    r->x=100;
    scope.has_frustum=true;scope.frustum[0][0]=-1;
    QlcgDollTierCandidate e=qlcg_doll_tier_candidate(&view,w,f,camp_at(w,0),r,0,false,false,-1);
    assert(e.ring==DOLL_S3 && !e.visible);
    r->x=300;scope.velocity_x=24;
    e=qlcg_doll_tier_candidate(&view,w,f,camp_at(w,0),r,0,false,false,-1);
    assert(e.ring==DOLL_S3);
    r->indoor=true;
    e=qlcg_doll_tier_candidate(&view,w,f,camp_at(w,0),r,0,false,false,-1);
    assert(e.ring==DOLL_S5);
    r->indoor=false;r->x=0;r->combat.bleeding=3;
    e=qlcg_doll_tier_candidate(&view,w,f,camp_at(w,0),r,0,false,false,-1);
    assert(e.floor==DOLL_TIER_T1);
    qlcg_doll_tier_rank(&e,1,0,false);
    assert(r->sim_tier==DOLL_TIER_T0 && r->movement_tier==DOLL_TIER_T5);
    destroy(w);

    QlcgDollLifeResident list[60]={0};
    QlcgDollTierCandidate candidates[60]={0};
    for (int i=0;i<60;i++) {
        list[i].last_contact_day=0;list[i].contact_order=(uint64_t)i+1;list[i].id=(uint32_t)i+1;
        candidates[i]=(QlcgDollTierCandidate){.resident=list+i,.base=DOLL_TIER_T7,
            .floor=DOLL_TIER_T8,.contact_floor=DOLL_TIER_T2,.ring=DOLL_S5,.loaded=true};
    }
    qlcg_doll_tier_rank(candidates,60,.01,false);
    for (int i=0;i<60;i++) assert(list[i].sim_tier==(i>=52?DOLL_TIER_T2:i>=36?DOLL_TIER_T3:i>=4?DOLL_TIER_T4:DOLL_TIER_T5));
    puts("PASS space rings, forward circle, unloaded movement and contact quotas");
}

static void overload(void) {
    MacroWorld *w=fixture(24,12);
    QlcgDollViewScope view=distant_view();
    for (int i=0;i<4;i++) {
        QlcgDollLifeCamp *camp=camp_at(w,i);
        for (int j=0;j<12;j++) camp->residents[j].combat.bleeding=4;
    }
    qlcg_doll_life_update_view(w,MORNING*60000.,.1,0,0,&view);
    QlcgDollLifeStats stats=qlcg_doll_life_stats(w);
    assert(stats.tiers[DOLL_TIER_T1]==48);
    for (int i=0;i<4;i++) for (int j=0;j<12;j++) {
        QlcgDollLifeResident *r=camp_at(w,i)->residents+j;
        assert(r->last_sim_minute==MORNING && r->movement_tier==DOLL_TIER_T5);
        r->combat.bleeding=0;
    }
    view.atlas=true;view.atlas_detail=true;view.active=false;view.atlas_contains=in_atlas;
    qlcg_doll_life_update_view(w,(MORNING+1)*60000.,.1,0,0,&view);
    for (int i=0;i<3;i++) qlcg_doll_life_update_view(w,(MORNING+1)*60000.,1,0,0,&view);
    stats=qlcg_doll_life_stats(w);
    assert(stats.tiers[DOLL_TIER_T5]==288);
    destroy(w);
    puts("PASS forced precision for 48 bleeding dolls and 288 atlas residents");
}

static void lifecycle_and_encounter(void) {
    MacroWorld *w=fixture(1,3);
    qlcg_doll_life_prepare_frame(w);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    QlcgDollRef a=qlcg_doll_ref(w,0,camp->residents[0].id);
    QlcgDollRef b=qlcg_doll_ref(w,0,camp->residents[1].id);
    camp->residents[0].durability=camp->residents[1].durability=.0004;
    qlcg_doll_life_clock(w,(MORNING+2)*60000.);
    assert(!qlcg_doll_resolve(w,a,NULL,NULL) && !qlcg_doll_resolve(w,b,NULL,NULL));
    assert(w->factions[0].leader_id==camp->residents[2].id && qlcg_civ_npc_count(w,w->factions)==1);
    camp->residents[2].gestation_minutes=2;
    camp->residents[2].can_gestate=true;
    qlcg_doll_life_clock(w,(MORNING+4)*60000.);
    assert(qlcg_civ_npc_count(w,w->factions)==2);
    qlcg_doll_life_clock(w,(MORNING+4)*60000.);
    assert(qlcg_civ_npc_count(w,w->factions)==2);
    destroy(w);

    w=fixture(1,2);
    camp=camp_at(w,0);
    a=qlcg_doll_ref(w,0,camp->residents[0].id);
    b=qlcg_doll_ref(w,0,camp->residents[1].id);
    assert(qlcg_doll_battle_begin(w,a,b,MORNING*60000.));
    camp->residents[0].tier_ready=camp->residents[1].tier_ready=true;
    camp->residents[0].movement_tier=camp->residents[1].movement_tier=DOLL_TIER_T8;
    qlcg_doll_life_clock(w,(MORNING+3)*60000.);
    assert(camp->residents[0].combat.spent && camp->residents[1].combat.spent);
    uint8_t damage=camp->residents[0].combat.spent;
    roundtrip(w);
    camp=camp_at(w,0);
    assert(qlcg_doll_ref_equal(&camp->residents[0].battle_opponent,&b));
    assert(camp->residents[0].combat.spent==damage);
    camp->residents[1].x=camp->residents[0].x+.5f;
    for (unsigned i=0;i<2;i++) {
        camp->residents[i].tier_ready=true;
        camp->residents[i].sim_tier=camp->residents[i].movement_tier=DOLL_TIER_T1;
    }
    qlcg_doll_life_clock(w,(MORNING+5)*60000.);
    assert(camp->residents[0].combat.spent>damage);
    destroy(w);
    puts("PASS same-minute losses, remote birth, and combat state across save and elevation");
}

static void released_wild(void) {
    MacroWorld *w=fixture(0,0);
    QlcgDollLifeResident *r=qlcg_doll_new_body(w,-1,"wild",MORNING*60000.);
    assert(r);
    QlcgDollRef ref=qlcg_doll_ref(w,-1,r->id);
    assert(qlcg_doll_index(w,ref,true));
    r->wx=100;r->wz=100;r->placed=true;r->eye_y=10;
    assert(qlcg_doll_life_set_controlled(w,-1,r->id,true));
    assert(qlcg_doll_life_set_controlled(w,-1,r->id,false));
    r->wild_mode=DOLL_WILD_ROAM;r->wild_goal_x=108;r->wild_goal_z=100;r->moving=true;
    float ground[9]={2,2,2,2,2,2,2,2,2};
    RegionData region={.center_x=100,.center_z=100,.origin_x=-16,.origin_z=-16,
        .width=3,.height=3,.step=16,.heights=ground};
    QlcgDollViewScope view=distant_view();
    view.region=&region;view.cam_x=100;view.cam_z=100;
    for (int i=0;i<12;i++) qlcg_doll_life_update_view(w,MORNING*60000.,1./60.,3,3,&view);
    assert(r->wx>100.15f && r->wild_walk_m>.15f && r->eye_y<4.0f);
    assert(r->sim_tier==DOLL_TIER_T0 && r->movement_tier==DOLL_TIER_T0);
    destroy(w);
    puts("PASS released wild doll keeps walking and snaps to the local ground");
}

static void distant_tea_and_birth(void) {
    enum { RESIDENTS=14 };
    MacroWorld *w=fixture(1,RESIDENTS);
    w->opt.map_mode=WORLD_MAP_INFINITE;
    const int64_t tea=840;
    w->life_minute=tea-1;
    qlcg_doll_life_prepare_frame(w);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    for (int i=0;i<RESIDENTS;i++) {
        QlcgDollLifeResident *r=camp->residents+i;
        r->sim_tier=i==1?DOLL_TIER_T8:DOLL_TIER_T6;
        r->tier_ready=true;
        r->last_sim_minute=tea-1;
        r->social=350;
        r->closeness=500;
        r->tea_day=INT_MIN;
    }
    QlcgDollLifeResident *r=camp->residents;
    r[0].partner_id=r[1].id;
    r[1].partner_id=r[0].id;
    r[0].can_gestate=true;
    r[1].can_impregnate=true;
    r[2].partner_id=r[3].id;
    for (int i=4;i<RESIDENTS;i+=2) {r[i].partner_id=r[i+1].id;r[i+1].partner_id=r[i].id;}
    r[5].age_days=12*QLCG_DOLL_YEAR_DAYS;
    r[6].role=DOLL_ROLE_PRIEST;
    w->factions[0].occupations[DOLL_ROLE_GATHER]--;
    w->factions[0].occupations[DOLL_JOB_PRIEST]++;
    r[8].combat.struck=true;r[8].combat.unconscious=10;
    r[10].controlled=true;
    camp->guard_owner=r[12].id;
    qlcg_doll_life_clock(w,tea*60000.);
    assert(camp->teas==1 && r[0].closeness==630 && r[1].closeness==630);
    assert(r[0].gestation_minutes==QLCG_DOLL_GESTATION_MINUTES &&
        qlcg_doll_family_same(r[0].gestation_parent,qlcg_doll_family_ref(w,r+1)));
    for (int i=2;i<RESIDENTS;i++) assert(r[i].closeness==500 && r[i].tea_day==INT_MIN);
    qlcg_doll_life_clock(w,tea*60000.);
    assert(camp->teas==1);
    r[0].gestation_minutes=1;
    qlcg_doll_life_clock(w,(tea+1)*60000.);
    assert(!r[0].gestation_minutes && qlcg_civ_npc_count(w,w->factions)==RESIDENTS+1);
    const QlcgDollFamilyNode *child=qlcg_doll_family_node(w,qlcg_doll_family_ref(w,r+RESIDENTS));
    assert(child && qlcg_doll_family_same(child->parents[0],qlcg_doll_family_ref(w,r)) &&
        qlcg_doll_family_same(child->parents[1],qlcg_doll_family_ref(w,r+1)));
    destroy(w);
    puts("PASS distant reciprocal adult tea, one event and both parents of the newborn");
}

static bool care_view_contains(const void *context,const MacroWorld *w,double x,double z) {
    (void)context;(void)z;
    return x<w->factions[0].wx-300;
}

static void mixed_tier_priest_care(void) {
    MacroWorld *w=fixture(1,3);
    QlcgDollLifeCamp *camp=camp_at(w,0);
    QlcgDollLifeResident *priest=camp->residents+1,*patient=camp->residents+2;
    strcpy(priest->name,"priest");
    strcpy(patient->name,"patient");
    priest->role=DOLL_ROLE_PRIEST;
    w->factions[0].occupations[DOLL_ROLE_GATHER]--;
    w->factions[0].occupations[DOLL_JOB_PRIEST]++;
    priest->x=patient->x=600;
    priest->z=patient->z=0;
    camp->residents[0].x=-600;
    patient->will=250;
    patient->task=DOLL_LIFE_RECOVER;
    QlcgDollViewScope view=distant_view();
    view.atlas=true;view.atlas_detail=true;view.atlas_contains=care_view_contains;
    view.cam_x=w->factions[0].wx-600;
    view.cam_z=w->factions[0].wz;
    /* Distant tiers may be deferred when the frame exhausts its time budget. */
    for (int frame=0;frame<60;frame++) {
        qlcg_doll_life_update_view(w,MORNING*60000.,.1,0,0,&view);
        QlcgDollLifeStats stats=qlcg_doll_life_stats(w);
        if (priest->aid_target==patient->id && priest->until_minute==MORNING &&
            !stats.deferred_tiers[DOLL_TIER_T6] && !stats.deferred_tiers[DOLL_TIER_T7]) break;
    }
    assert(camp->residents[0].sim_tier<DOLL_TIER_T6 && priest->sim_tier>=DOLL_TIER_T6);
    assert(priest->aid_target==patient->id && priest->until_minute==MORNING);
    unsigned cadence=qlcg_doll_tier_cadence[priest->sim_tier].minutes;
    int64_t next=MORNING+cadence;
    for (int frame=0;frame<60;frame++) {
        qlcg_doll_life_update_view(w,next*60000.,.1,0,0,&view);
        QlcgDollLifeStats stats=qlcg_doll_life_stats(w);
        if (patient->will>250 && priest->until_minute==next && patient->last_sim_minute>=next &&
            !stats.deferred_tiers[DOLL_TIER_T6] && !stats.deferred_tiers[DOLL_TIER_T7]) break;
    }
    assert(patient->will>250 && priest->until_minute==next && patient->last_sim_minute>=next);
    uint16_t will=patient->will;
    qlcg_doll_life_update_view(w,next*60000.,.1,0,0,&view);
    assert(patient->will==will);
    qlcg_doll_life_clock(w,next*60000.);
    will=patient->will;
    view.atlas=false;view.cam_x=w->factions[0].wx+600;
    qlcg_doll_life_update_view(w,next*60000.,.1,0,0,&view);
    assert(priest->sim_tier<DOLL_TIER_T6 && patient->will==will);
    destroy(w);
    puts("PASS distant priest helps in a mixed camp without repeating care in one minute");
}

int main(void) {
    setvbuf(stdout,NULL,_IONBF,0);
    distant_tea_and_birth();
    mixed_tier_priest_care();
    compact_resident_records();
    parity();
    contact_and_diplomacy();
    thresholds();
    buckets();
    tiered_save_compaction();
    nearby_buckets_and_succession();
    independent_host_inventory();
    t4_route_and_explicit_flush();
    visible_meal_and_host_seat();
    overload();
    lifecycle_and_encounter();
    released_wild();
    return 0;
}
