#include "world_town.h"
#include "systems/civilization/world_civ_economy.h"
#include "world_claims.h"
#include "systems/world/surface/surface_sample.h"
#include "world_lot.h"
#include "systems/world/road/world_road.h"
#include "world_settlement.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/calendar/calendar.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct {int built,low,high,groups[4];} TownPlan;
static const TownPlan plans[]={
    {0},{3,3,6,{3}},{5,6,12,{5}},{8,12,20,{8}},{12,20,32,{12}},
    {20,32,56,{20}},{32,56,88,{20,12}},{48,88,128,{24,12,12}},
    {64,120,180,{28,18,18}},{80,160,240,{32,16,16,16}}
};
static const double population_curve[]={0,14e6,50e6,323e6,943e6,1643e6,8200e6,9000e6,9700e6,10300e6};
static const double population_density=1017.71;
typedef struct {int id;double score;const char *uid;} Rank;
typedef struct {int x,z;} Site;
enum { TOWN_GROUND_CACHE=1024, GROUND_UNKNOWN=0, GROUND_WATER, GROUND_DRY, GROUND_STEEP, GROUND_GENTLE };
typedef struct { Site site;uint8_t state; } TownGround;
typedef struct {
    Site homes[80],fields[QLCG_CIV_FARMS];
    int beds[80],home_count,beds_total,built,jobs,field_count;
    TownGround ground[TOWN_GROUND_CACHE];
} Town;
static int rank_order(const void *left,const void *right) {
    const Rank *a=left,*b=right;
    if (a->score!=b->score) return a->score<b->score?-1:1;
    return strcmp(a->uid,b->uid);
}
static int int_order(const void *left,const void *right) {
    int a=*(const int *)left,b=*(const int *)right;return (a>b)-(a<b);
}
static int area_order(const void *left,const void *right) {
    double a=*(const double *)left,b=*(const double *)right;return (a>b)-(a<b);
}
static void set_grades(MacroWorld *w,Rank *r,int n) {
    static const int low[]={0,1,1,1,1,2,3,4,5,6},high[]={0,1,2,3,4,5,6,7,8,9};
    static const int shares[4][4]={{100},{70,30},{55,30,15},{45,30,18,7}};
    int d=w->opt.civ_degree,span=high[d]-low[d],cut[4],cumulative=0;
    for (int i=0;i<=span;i++) {
        int part=shares[span][i],shift=w->opt.civ_fraction/1000;
        if (span && !i) part-=shift;
        if (span && i==span) part+=shift;
        cumulative+=part;cut[i]=(n*cumulative+50)/100;
    }
    qsort(r,n,sizeof(*r),rank_order);
    for (int i=0;i<n;i++) {
        int j=0;while (j<span && i>=cut[j]) j++;
        w->factions[r[i].id].level=low[d]+j;
    }
}
static double local_density(const MacroWorld *w,const TerritoryFaction *f) {
    static const int era_max[]={0,1,2,3,5,7,9};
    double d=qlcg_civ_progress(&w->opt);
    if (f->era!=w->opt.civ_era) d=fmin(d,era_max[qlcg_clampi(f->era,0,6)]);
    int lo=(int)d,hi=lo<9?lo+1:lo;
    return (population_curve[lo]+(population_curve[hi]-population_curve[lo])*(d-lo))/population_curve[9];
}
static Site ring_site(Site center,int ring,int j,int turn) {
    if (!ring) return center;
    int side=2*ring,edge=(j/side+turn)%4,t=j%side-ring;
    static const int a[]={1,0,-1,0},b[]={0,1,0,-1};
    return (Site){center.x+a[edge]*t-b[edge]*ring,center.z+b[edge]*t+a[edge]*ring};
}
static TownGround *ground_at(const MacroWorld *w,Town *town,Site p) {
    uint32_t hash=qlcg_hash_u32((uint32_t)p.x*73856093u^(uint32_t)p.z*19349663u);
    TownGround *g=town->ground+(hash&(TOWN_GROUND_CACHE-1));
    if (g->state==GROUND_UNKNOWN || g->site.x!=p.x || g->site.z!=p.z)
        *g=(TownGround){p,qlcg_claims_land(w,p.x,p.z)?GROUND_DRY:GROUND_WATER};
    return g;
}
static bool gentle_site(const MacroWorld *w,Site p) {
    if (!w->height) return true;
    float x=(p.x+.5f)*CHUNK_SIZE,z=(p.z+.5f)*CHUNK_SIZE,h[3];
    qlcg_sample_surface_map(w,x-10,z-10,h,NULL,NULL,NULL);
    qlcg_sample_surface_map(w,x+10,z-10,h+1,NULL,NULL,NULL);
    if (fabsf(h[1]-h[0])>8.f) return false;
    qlcg_sample_surface_map(w,x-10,z+10,h+2,NULL,NULL,NULL);
    return isfinite(h[0]+h[1]+h[2]) && hypotf(h[1]-h[0],h[2]-h[0])<=8;
}
static bool usable(const MacroWorld *w,const TerritoryFaction *f,Town *town,Site p) {
    if (qlcg_district_owner(w,p.x,p.z)!=f->id || qlcg_lot_local(w,p.x,p.z)) return false;
    if (w->decor_ready) return qlcg_claims_land(w,p.x,p.z) && gentle_site(w,p);
    TownGround *g=ground_at(w,town,p);
    if (g->state==GROUND_DRY) g->state=gentle_site(w,p)?GROUND_GENTLE:GROUND_STEEP;
    return g->state==GROUND_GENTLE;
}
static bool village_site(const MacroWorld *w,const TerritoryFaction *f,Town *town,Site site,
                         const Site *centers,int groups,int blocks) {
    for (int g=0;g<groups;g++) {
        int dx=site.x-centers[g].x,dz=site.z-centers[g].z;
        if (dx*dx+dz*dz<81) return false;
    }
    if (!usable(w,f,town,site)) return false;
    int available=1;
    for (int r=1;r<=3;r++) for (int i=0;i<8*r;i++)
        if (usable(w,f,town,ring_site(site,r,i,0)) && ++available>=blocks+2) return true;
    return false;
}
enum { HOUSE_TIERS=6, TOWN_HOUSE_STYLES=7 };
typedef struct {
    int houses[HOUSE_TIERS][TOWN_HOUSE_STYLES],house_counts[HOUSE_TIERS],tents[2],temples[2][3];
} TownStyles;
static void load_styles(TownStyles *styles) {
    char id[20];
    for (int tier=0;tier<HOUSE_TIERS;tier++) {
        int count=0;
        for (int suffix=1;suffix<=TOWN_HOUSE_STYLES;suffix++) {
            if (!tier && (suffix==4 || suffix==5)) continue;
            snprintf(id,sizeof(id),"house_%d00%d",tier,suffix);
            int style=qlcg_lot_style_find(id);
            if (style>=0) styles->houses[tier][count++]=style;
        }
        styles->house_counts[tier]=count;
    }
    for (int tier=0;tier<2;tier++) {
        snprintf(id,sizeof(id),"tent_%d003",tier);
        styles->tents[tier]=qlcg_lot_style_find(id);
        for (int i=0;i<3;i++) {
            snprintf(id,sizeof(id),"temple_%d00%d",tier,i+1);
            styles->temples[tier][i]=qlcg_lot_style_find(id);
        }
    }
}
static int building_style(const TownStyles *styles,int era,int level,int kind,uint32_t seed) {
    int tier=era<=1?0:era<=3?1:era==4?2:3;
    if (kind==0) {
        if (level>=4) tier=level>=5?5:4;
        int count=styles->house_counts[tier];
        return count?styles->houses[tier][seed%(unsigned)count]:-1;
    }
    if (kind==1) return styles->tents[tier>0];
    return styles->temples[tier>=2][seed%3];
}
static bool add_building(MacroWorld *w,const TerritoryFaction *f,Site p,int kind,uint32_t seed,Town *town,const TownStyles *styles) {
    QlcgLotEntry *entry=calloc(1,sizeof(*entry));
    if (!entry) return false;
    entry->faction=f->id;
    int style=building_style(styles,f->era,f->level,kind,seed);
    bool ok=style>=0 && qlcg_lot_preset(&entry->lot,style,seed,(int)(seed>>30));
    int rooms=0;
    for (int j=0;ok && kind==0 && j<entry->lot.count;j++) {
        const QlcgBuildingModel *m=qlcg_lot_model(entry->lot.parts[j].model);
        if (m && m->kind==QLCG_BUILDING_ROOM) rooms++;
    }
    if (ok && !qlcg_claims_at(w,p.x,p.z)) ok=qlcg_claims_add(w,p.x,p.z,f->id,QLCG_TERRITORY_CHUNK);
    if (ok) ok=qlcg_lot_swap_entry(w,p.x,p.z,&entry);
    if (entry) {free(entry->lot.parts);free(entry);}
    if (!ok) return false;
    town->built++;
    town->jobs+=kind==0?3:kind==1?12:5;
    if (kind==0 && town->home_count<80) {
        int n=town->home_count++,beds=(rooms>0?rooms:1)*5;
        town->homes[n]=p;town->beds[n]=beds;town->beds_total+=beds;
    }
    return true;
}
static bool reserved_field(const Town *town,Site p) {
    for (int i=0;i<town->field_count;i++) if (p.x==town->fields[i].x && p.z==town->fields[i].z) return true;
    return false;
}
static void reserve_fields(const MacroWorld *w,const TerritoryFaction *f,Site center,int built,int need,Town *town) {
    int edge=(int)sqrt(built)/2+2;
    int stop=qlcg_clampi(town->field_count+need,0,QLCG_CIV_FARMS);
    for (int i=0;i<edge+12 && town->field_count<stop;i++) {
        int r=i<edge?edge-i:i+1;
        for (int j=0;j<8*r && town->field_count<stop;j++) {
            Site p=ring_site(center,r,j,0);
            if (qlcg_district_owner(w,p.x,p.z)!=f->id || qlcg_lot_local(w,p.x,p.z) || reserved_field(town,p)) continue;
            bool dry=w->decor_ready?qlcg_claims_land(w,p.x,p.z):ground_at(w,town,p)->state!=GROUND_WATER;
            if (dry) town->fields[town->field_count++]=p;
        }
    }
}
static bool build_group(MacroWorld *w,const TerritoryFaction *f,Site center,int goal,bool main,uint32_t seed,Town *town,int *built,const TownStyles *styles) {
    *built=main?1:0;
    for (int r=0;r<=18 && *built<goal;r++) for (int j=0;j<(r?8*r:1) && *built<goal;j++) {
        Site p=ring_site(center,r,j,(int)(seed%4));
        if ((f->level>=3 && r>=2 && p.x==center.x && p.z>center.z) ||
            reserved_field(town,p) || !usable(w,f,town,p)) continue;
        int pos=*built,kind=0;
        if (pos==goal-1 || (pos>2 && pos%5==4) || (!main && goal>3 && pos==2)) kind=1;
        else if (main && f->level>=4 && pos==2) kind=2;
        if (!add_building(w,f,p,kind,qlcg_hash_u32(seed+(unsigned)pos),town,styles)) return false;
        (*built)++;
    }
    return true;
}
static void assign_people(TerritoryFaction *f,const Town *town,uint32_t seed,int target,int food_capacity) {
    int support=qlcg_clampi(town->beds_total,1,town->jobs);
    int count=qlcg_clampi(target,1,qlcg_clampi(support,1,food_capacity));
    memset(f->occupations,0,sizeof(f->occupations));f->additional_residents=0;
    f->town_cx=f->cx;f->town_cz=f->cz;
    int rooms[80];memcpy(rooms,town->beds,sizeof(rooms));
    for (int i=0;i<count;i++) {
        int job=i==0?0:i==1?DOLL_JOB_FORAGER:i%7==3?DOLL_JOB_CARPENTER:i%7==5?DOLL_JOB_MASON:
            i%5==1?DOLL_JOB_FORAGER:i%3==0?DOLL_ROLE_PROCESS:qlcg_doll_job(DOLL_ROLE_GATHER);
        int room=town->home_count?(int)((seed+i)%town->home_count):0;
        if (town->home_count) {
            while (!rooms[room]) room=(room+1)%town->home_count;
            rooms[room]--;
        }
        if (i<QLCG_CORE_RESIDENTS) f->occupations[job]++;
        else {
            Site p=town->homes[room];
            f->residents[f->additional_residents++]=(QlcgTownResident){qlcg_doll_resident_id(f,i),(int8_t)(p.x-f->cx),(int8_t)(p.z-f->cz),(uint8_t)job};
        }
    }
}
static bool make_town(MacroWorld *w,TerritoryFaction *f,double median,int day,int *built,const TownStyles *styles) {
    const TownPlan *plan=plans+f->level;
    Site centers[4]={{f->cx,f->cz}};
    Town town={.built=1,.jobs=3};int sizes[4]={0},groups=1;
    uint32_t seed=qlcg_hash_str(f->uid)^w->opt.seed;
    if (!qlcg_community_center_seed(w,f)) return false;
    if (f->level>=6 && qlcg_district_area(w,f->id)>=median) {
        for (int k=1;k<4 && plan->groups[k];k++) {
            for (int t=0;t<12;t++) {
                double angle=(seed%360)*.01745329252+k*2.0943951+t*.08726646;
                int gap=10+(int)((seed>>k)%5)+t/4;
                Site site={f->cx+(int)lround(cos(angle)*gap),f->cz+(int)lround(sin(angle)*gap)};
                if (village_site(w,f,&town,site,centers,groups,plan->groups[k])) {centers[groups++]=site;break;}
            }
        }
    }
    int primary=plan->built;
    for (int g=1;g<groups;g++) primary-=plan->groups[g];
    const QlcgCropType *crop=qlcg_town_food_crop(w,f->flag_cell);
    double supported=crop?crop->annual_food*.85/(3.*365):0;
    int target=plan->low+(int)(qlcg_hash_u32(seed)%(unsigned)(plan->high-plan->low+1));
    int required=supported>0?(int)ceil(target/supported):0;
    uint64_t land=qlcg_district_chunks(w,f->id);
    bool constrained=land<(uint64_t)(plan->built+required);
    int reserve=constrained?qlcg_clampi(required,1,(int)(land/3>1?land/3:1)):groups;
    for (int g=0;g<groups;g++) {
        int blocks=g?plan->groups[g]:primary;
        reserve_fields(w,f,centers[g],blocks,constrained?(reserve*blocks+plan->built-1)/plan->built:1,&town);
    }
    if (!build_group(w,f,centers[0],primary,true,seed,&town,sizes,styles)) return false;
    for (int g=1;g<groups;g++) {
        int limit=(sizes[0]*10-1)/3-town.built;
        int goal=qlcg_clampi(plan->groups[g],0,limit>0?limit:0);
        if (!build_group(w,f,centers[g],goal,false,seed+g,&town,sizes+g,styles)) return false;
    }
    if (town.built<plan->built) {
        int more=0;
        if (!build_group(w,f,centers[0],plan->built-town.built,false,seed+19,&town,&more,styles)) return false;
        sizes[0]+=more;
    }
    int food_capacity=constrained?(int)fmax(1,floor(town.field_count*supported)):QLCG_TOWN_RESIDENTS;
    assign_people(f,&town,seed,target,food_capacity);
    int people=qlcg_civ_npc_count(w,f);
    qlcg_civ_economy_found(w,f,day,people*3*365,72+town.built*8);
    if (!qlcg_civ_economy_has_household(w, f)) return false;
    if(f->era>=QLCG_CIV_MODERN) {
        unsigned units=(unsigned)(town.built+2);
        if(!qlcg_civ_warehouse_add_id(w,f,"core:steel",units*2,0,false) ||
           !qlcg_civ_warehouse_add_id(w,f,"core:oil",units,0,false) ||
           !qlcg_civ_warehouse_add_id(w,f,"core:stone",units*2,0,false) ||
           !qlcg_civ_warehouse_add_id(w,f,"core:coal",units,0,false)) return false;
    }
    if (!qlcg_civ_household_seed_town(w, f, town.built * 2)) return false;
    int fields=crop && crop->annual_food>0?(int)ceil(people*3.*365/(crop->annual_food*.85)):0;
    const QlcgFarmlandType *type=crop?qlcg_farmland_type_find(crop->farmland_id):NULL;
    int p=0;
    for (int i=0;type && i<town.field_count;i++) {
        Site site=town.fields[i];
        if (qlcg_town_seed_farm(w,f,p,site.x,site.z,day,crop,type)) p++;
    }
    int remaining=fields>p?fields-p:0;
    for (int g=0;type && g<groups && p<QLCG_CIV_FARMS;g++) {
        if (!sizes[g]) continue;
        int goal=qlcg_clampi((int)ceil(remaining*(double)sizes[g]/town.built),0,QLCG_CIV_FARMS-p);
        int stop=p+goal,first=(int)sqrt(sizes[g]) / 2+1;
        for (int r=first;r<=first+10 && p<stop;r++) for (int j=0;j<8*r && p<stop;j++) {
            Site site=ring_site(centers[g],r,j,(int)((seed+g)%4));
            if (qlcg_town_seed_farm(w,f,p,site.x,site.z,day,crop,type)) p++;
        }
    }
    for(int g=1;g<groups;g++) if(sizes[g] && qlcg_road_node(w,
        (RoadPoint){(double)centers[g].x*CHUNK_SIZE+1.5,(double)centers[g].z*CHUNK_SIZE+1.5},ROAD_VILLAGE,f->id)<0) return false;
    *built=town.built;
    return true;
}
bool qlcg_seed_towns(MacroWorld *w,const QlcgCivRegions *regions) {
    if (!w->faction_count) return true;
    Rank ranks[MAX_FACTIONS];double areas[MAX_FACTIONS];int buildings[MAX_FACTIONS]={0},sorted[MAX_FACTIONS],n=0;
    int biggest=1;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].subtree_size>biggest) biggest=w->factions[i].subtree_size;
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;if (!f->active) continue;
        QlcgCivRegion h=qlcg_civ_region_at(w,f->flag_cell,regions);
        double score=.5*(f->subtree_size-1.)/(biggest>1?biggest-1:1)+.3*f->era/6.+.2*fmax(0,fmin(1,h.score/100.));
        ranks[n]=(Rank){i,score,f->uid};areas[n++]=qlcg_district_area(w,i);
    }
    if (!n) return true;
    set_grades(w,ranks,n);qsort(areas,n,sizeof(*areas),area_order);
    double median_area=(areas[n/2]+areas[(n-1)/2])*.5;
    if (!qlcg_civ_economy_ensure(w)) return false;
    size_t planned=0,claims;
    for (int k=0;k<n;k++) planned+=(size_t)plans[w->factions[ranks[k].id].level].built;
    qlcg_claims_list(w,&claims);
    size_t claim_capacity=claims+planned;
    if (claim_capacity>QLCG_MAX_CHUNK_CLAIMS) claim_capacity=QLCG_MAX_CHUNK_CLAIMS;
    qlcg_claims_reserve(w,claim_capacity);
    qlcg_lot_reserve(w,w->lot_count+planned);
    CalendarClock clock;qlcg_calendar_init(&clock,w->opt.calendar_mode,w->opt.start_year,w->opt.start_month,w->opt.start_day,1);
    int day=(int)floor(clock.unix_ms/86400000.);
    TownStyles styles;
    load_styles(&styles);
    w->seeding_lots=true;
    for (int k=0;k<n;k++) {
        int i=ranks[k].id;
        if (!make_town(w,w->factions+i,median_area,day,buildings+i,&styles)) return false;
        sorted[k]=buildings[i];
    }
    qlcg_lot_finish_seeding(w);
    qsort(sorted,n,sizeof(*sorted),int_order);
    double median=(sorted[n/2]+sorted[(n-1)/2])*.5;
    for (int k=0;k<n;k++) {
        int i=ranks[k].id;TerritoryFaction *f=w->factions+i;
        double weight=1.+buildings[i]/(median+buildings[i]);
        double estimate=qlcg_district_habitable(w,i)*population_density*local_density(w,f)*weight;
        int64_t reserve=(int64_t)llround(estimate)-qlcg_civ_npc_count(w,f);
        f->placeholder_population=reserve>0?(uint64_t)reserve:0;
    }
    return true;
}
