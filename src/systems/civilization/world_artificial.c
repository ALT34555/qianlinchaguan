/* planet_artificial */
#include "systems/world/planet_macro.h"
#include "world_civ.h"
#include "systems/world/road/world_road.h"
#include "world_civ_growth.h"
#include "world_civ_economy.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/settlement/world_town.h"
#include "systems/civilization/world_polity.h"
#include "world_governance.h"
#include "world_culture.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/contract/world_doll_hooks.h"


#include "systems/world/world_infinite.h"
#include "systems/world/events/event_state.h"
#include <limits.h>
#include "systems/civilization/faction_naming.h"
#include "core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

enum { CIV_DAYS_PER_UPDATE=32 };

static void grow_tile(MacroWorld *w, int previous_day, int cur_day, int player_cx, int player_cz) {
    if (!w->neighbors || !w->claim_faction || !w->claim_type || !w->water || !w->chunk_type) return;
    if (qlcg_civ_growth_step(w,previous_day,cur_day)) w->territory_revision++;
    /* 新建社区中心 */
    int vacancy=0;
    while (vacancy<w->faction_count && w->factions[vacancy].active) vacancy++;
    if (w->opt.flag_independence && vacancy < MAX_FACTIONS && (int64_t)floor((double)cur_day/30)>(int64_t)floor((double)previous_day/30)) {
        if(w->chunk_claims) {
            for(int step=0;step<4;step++) {
                int direction=((unsigned)cur_day+step)%4;
                int cx=player_cx+qlcg_claim_directions[direction][0];
                int cz=player_cz+qlcg_claim_directions[direction][1];
                const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
                if(!qlcg_claims_canonical(w,&cx,cz) || qlcg_district_owner(w,cx,cz)>=0 ||
                   qlcg_lot_local(w,cx,cz) || (hooks && hooks->caravan_site && hooks->caravan_site(w,cx,cz)) ||
                   !qlcg_claims_land(w,cx,cz)) continue;
                float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
                int cell=qlcg_world_cell_at_wxz(w,x,z),id=vacancy;
                TerritoryFaction f={.active=true,.id=id,
                    .flag_cell=cell,.cx=cx,.cz=cz,.wx=x,.wz=z,.level=0,
                    .doll_birth_day=w->life_days};
                char salt[32];
                snprintf(salt,sizeof(salt),"day:%d",cur_day);
                qlcg_faction_init_identity(&f,w->opt.seed,salt,NULL);
                f.occupations[DOLL_ROLE_PROCESS]=0;f.occupations[DOLL_JOB_FORAGER]=1;
                qlcg_faction_generate_name(&f,w->chunk_type[cell],&w->opt);
                if(!qlcg_claims_add(w,cx,cz,id,QLCG_CENTER_CHUNK)) break;
                qlcg_culture_assign(w,&f);
                w->factions[id]=f;
                if (id==w->faction_count) w->faction_count++;
                if (qlcg_claims_refresh_center_cell(w,cell) && w->jurisdiction) qlcg_polity_jurisdictions(w);
                qlcg_world_seed_community_center(w,w->factions+id,true);
                w->territory_revision++;
                qlcg_civ_economy_found(w,w->factions+id,cur_day,450,24);
                qlcg_road_seed_town(w,w->factions+id);
                break;
            }
            return;
        }
        float pwx = (float)player_cx * (float)CHUNK_SIZE;
        float pwz = (float)player_cz * (float)CHUNK_SIZE;
        int pcell = qlcg_world_cell_at_wxz(w, pwx, pwz);
        if (pcell<0 || pcell>=w->cell_count) return;
        int target = w->neighbors[pcell * 8 + (unsigned)cur_day % 8];
        if (target>=0 && target<w->cell_count && !w->water[target] && w->claim_faction[target] < 0) {
            int fid=vacancy;
            if (fid==w->faction_count) w->faction_count++;
            TerritoryFaction *nf = &w->factions[fid];
            *nf=(TerritoryFaction){.active=true,.doll_birth_day=w->life_days};
            nf->id = fid;
            nf->is_player = false;
            nf->flag_cell  = target;
            qlcg_world_cell_center(w, target, &nf->wx, &nf->wz);
            nf->cx = (int)floorf(nf->wx / (float)CHUNK_SIZE);
            nf->cz = (int)floorf(nf->wz / (float)CHUNK_SIZE);
            char salt[32];
            snprintf(salt, sizeof(salt), "day:%d", cur_day);
            qlcg_faction_init_identity(nf, w->opt.seed, salt, NULL);
            qlcg_faction_generate_name(nf, w->chunk_type[target], &w->opt);
            qlcg_culture_assign(w,nf);
            nf->occupations[DOLL_ROLE_PROCESS]=0;nf->occupations[DOLL_JOB_FORAGER]=1;
            nf->level = 0;
            w->claim_faction[target] = (int16_t)fid;
            w->claim_type[target] = 2;
            w->territory_revision++;
            qlcg_civ_economy_found(w,nf,cur_day,450,24);
            qlcg_road_seed_town(w,nf);
        }
    }
}

static int playing_faction(const MacroWorld *w,int cx,int cz,bool here,QlcgDollRef host) {
    if (host.camp_uid[0]) {
        int focus=-1;
        const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
        if (host.plane_x==w->opt.plane_x && host.plane_z==w->opt.plane_z &&
            hooks && hooks->resolve_host_faction)
            focus=hooks->resolve_host_faction(w,host);
        return focus;
    }
    if (!here) return -1;
    int owner=qlcg_district_owner(w,cx,cz);
    if (owner>=0) return owner;
    for (int i=0;i<w->faction_count;i++)
        if (w->factions[i].active && w->factions[i].is_player) return i;
    return -1;
}

static void update_tile(MacroWorld *w,int cur_day,int player_cx,int player_cz,bool jump,bool schedule,bool here,QlcgDollRef host) {
    int previous_day=w->last_civ_day;
    bool enabled=w->opt.artificial_enabled;
    if (cur_day<previous_day) return;
    if (previous_day==INT_MIN || cur_day==previous_day || jump || (!enabled && (!schedule || !w->auto_events))) {
        if (schedule) qlcg_schedule_natural_event(w,cur_day,!jump);
        if (cur_day==previous_day && enabled==w->last_civ_enabled && w->civ_economy) return;
        if (qlcg_civ_economy_update(w,previous_day,cur_day,false)) {
            w->last_civ_enabled=enabled;
            w->last_civ_day=cur_day;
        }
        return;
    }
    int batch=qlcg_governance_batch(w,player_cx,player_cz,here);
    if (batch>CIV_DAYS_PER_UPDATE) batch=CIV_DAYS_PER_UPDATE;
    int64_t stop=(int64_t)previous_day+batch;
    if (stop>cur_day) stop=cur_day;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    for (int day=previous_day+1;day<=stop;day++) {
        int64_t boundary=(int64_t)day*1440;
        if (enabled && (!w->life_clock_ready || w->life_minute<boundary ||
            w->life_minute==boundary) && hooks && hooks->life_clock) hooks->life_clock(w,boundary*60000.);
        if (schedule) qlcg_schedule_natural_event(w,day,true);
        if (!qlcg_civ_economy_update(w,day-1,day,enabled)) break;
        w->last_civ_enabled=enabled;
        w->last_civ_day=day;
        if (enabled) {
            grow_tile(w,day-1,day,player_cx,player_cz);
            qlcg_community_centers_advance(w,(double)day);
            if (hooks && hooks->caravans_day) hooks->caravans_day(w,day,playing_faction(w,player_cx,player_cz,here,host));
            qlcg_governance_borders(w,day);
            qlcg_governance_day(w,day,player_cx,player_cz,here);
            qlcg_governance_diplomacy_day(w,day);
            if (hooks && hooks->armies_day) hooks->armies_day(w,day);
        }
    }
}

static void simulate_tile(MacroWorld *w,double ms,int day,int cx,int cz,bool here,bool jump,bool schedule,QlcgDollRef host) {
    bool tick=!w->life_clock_ready || floor(ms/60000.)!=w->life_minute;
    bool new_day=day!=w->last_civ_day;
    bool daily=!jump && w->opt.artificial_enabled && w->last_civ_day!=INT_MIN && day>w->last_civ_day;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (jump && w->armies && hooks) {
        if (hooks->armies_move_clock) hooks->armies_move_clock(w,(int64_t)floor(ms/60000.));
        if (hooks->life_step) hooks->life_step(w,ms,false);
    } else if (!daily && hooks && hooks->life_calendar) hooks->life_calendar(w,ms);
    qlcg_terrain_edit_clock(w,ms);
    if (daily) qlcg_community_centers_advance(w,(double)w->last_civ_day);
    update_tile(w,day,cx,cz,jump,schedule,here,host);
    if (daily && w->last_civ_day==day && hooks && hooks->life_calendar) hooks->life_calendar(w,ms);
    if ((tick || new_day || jump) && (!daily || w->last_civ_day==day)) qlcg_community_centers_advance(w,ms/86400000.);
    if ((tick || new_day) && !jump && w->last_civ_day==day) qlcg_civ_temple_observances(w,ms);
    if (tick && !jump && w->opt.artificial_enabled && w->last_civ_day==day) {
        for (int i=0;i<w->faction_count && i<MAX_FACTIONS;i++) {
            const TerritoryFaction *tf=w->factions+i;
            if (tf->active && !qlcg_civ_player_is_leader(w,tf) &&
                qlcg_civ_faction_attention(w,tf,cx,cz,here)==CIV_ATTN_CONCERNED)
                qlcg_civ_leader_logistics(w,tf,0,0);
        }
    }
    if (tick && !jump && w->opt.artificial_enabled && w->last_civ_day==day &&
        (!new_day || w->life_minute%1440) && hooks && hooks->caravan_follow)
        hooks->caravan_follow(w,playing_faction(w,cx,cz,here,host),cx,cz,here);
}

static void update_artificial(MacroWorld *w,double unix_ms,int player_cx,int player_cz,bool jump,QlcgDollRef host) {
    if (!w || !isfinite(unix_ms)) return;
    double day=floor(unix_ms/86400000.0);
    if (day<=INT_MIN || day>INT_MAX-2440588) return;
    int cur_day=(int)day;
    double x=((double)player_cx+.5)*CHUNK_SIZE,z=((double)player_cz+.5)*CHUNK_SIZE;
    const MacroWorld *player_tile=qlcg_world_flat(w)?qlcg_infinite_resolve(w,x,z,&x,&z):w;
    if (!w->planes || w->planes->count<2) {
        simulate_tile(w,unix_ms,cur_day,player_cx,player_cz,true,jump,true,host);
        return;
    }
    static const MacroWorld *last_root;
    static size_t cursor;
    if (last_root!=w) {last_root=w;cursor=0;}
    size_t count=w->planes->count;
    if (jump) {
        for (size_t i=0;i<count;i++) {
            MacroWorld *tile=w->planes->items[i];
            bool here=player_tile==tile;
            uint32_t surface=tile->surface_revision,farms=qlcg_civ_farms_revision(tile);
            uint32_t territory=tile->territory_revision,caravans=tile->caravan_revision;
            tile->plant_calendar=w->plant_calendar;
            simulate_tile(tile,unix_ms,cur_day,here?(int)floor(x/CHUNK_SIZE):tile->civ_spawn_cx,
                          here?(int)floor(z/CHUNK_SIZE):tile->civ_spawn_cz,here,true,tile==w,host);
            if (tile==w) continue;
            if (tile->surface_revision!=surface || qlcg_civ_farms_revision(tile)!=farms)
                qlcg_civ_economy_invalidate_farms(w,tile->surface_revision!=surface);
            if (tile->territory_revision!=territory) w->territory_revision++;
            if (tile->caravan_revision!=caravans) w->caravan_revision++;
        }
        return;
    }
    struct {
        MacroWorld *tile;
        int cx,cz,stop;
        uint32_t surface,farms,territory,caravans;
        bool here;
    } selected[9];
    selected[0].tile=w;
    size_t used=1;
    if (player_tile && player_tile!=w) selected[used++].tile=(MacroWorld *)player_tile;
    for (size_t scanned=0;scanned<count && used<9;scanned++) {
        MacroWorld *tile=w->planes->items[(cursor++)%count];
        if (tile!=w && tile!=player_tile) selected[used++].tile=tile;
    }
    for (size_t i=0;i<used;i++) {
        MacroWorld *tile=selected[i].tile;
        bool here=selected[i].here=tile==player_tile;
        selected[i].cx=here?(int)floor(x/CHUNK_SIZE):tile->civ_spawn_cx;
        selected[i].cz=here?(int)floor(z/CHUNK_SIZE):tile->civ_spawn_cz;
        selected[i].surface=tile->surface_revision;
        selected[i].farms=qlcg_civ_farms_revision(tile);
        selected[i].territory=tile->territory_revision;
        selected[i].caravans=tile->caravan_revision;
        tile->plant_calendar=w->plant_calendar;
        if (tile->last_civ_day==INT_MIN)
            simulate_tile(tile,unix_ms,cur_day,selected[i].cx,selected[i].cz,here,false,i==0,host);
        int budget=qlcg_governance_batch(tile,selected[i].cx,selected[i].cz,here);
        int64_t end=(int64_t)tile->last_civ_day+budget;
        selected[i].stop=end<cur_day?(int)end:cur_day;
    }
    for (;;) {
        int day=INT_MAX;
        for (size_t i=0;i<used;i++) {
            int settled=selected[i].tile->last_civ_day;
            if (settled!=INT_MIN && settled<selected[i].stop && settled+1<day) day=settled+1;
        }
        if (day==INT_MAX) break;
        double time=day==cur_day?unix_ms:(double)day*86400000.;
        for (size_t i=0;i<used;i++) {
            MacroWorld *tile=selected[i].tile;
            if (tile->last_civ_day>=day || day>selected[i].stop) continue;
            simulate_tile(tile,time,day,selected[i].cx,selected[i].cz,selected[i].here,false,i==0,host);
            if (tile->last_civ_day<day) selected[i].stop=tile->last_civ_day;
        }
        for (size_t i=0;i<used;i++) if (selected[i].tile->last_civ_day==day)
            qlcg_governance_diplomacy_day(selected[i].tile,day);
    }
    for (size_t i=0;i<used;i++) {
        MacroWorld *tile=selected[i].tile;
        if (tile->last_civ_day==cur_day && (tile->last_civ_enabled!=tile->opt.artificial_enabled ||
            !tile->life_clock_ready || tile->life_minute!=(int64_t)floor(unix_ms/60000.)))
            simulate_tile(tile,unix_ms,cur_day,selected[i].cx,selected[i].cz,selected[i].here,false,i==0,host);
        if (!i) continue;
        if (tile->surface_revision!=selected[i].surface || qlcg_civ_farms_revision(tile)!=selected[i].farms)
            qlcg_civ_economy_invalidate_farms(w,tile->surface_revision!=selected[i].surface);
        if (tile->territory_revision!=selected[i].territory) w->territory_revision++;
        if (tile->caravan_revision!=selected[i].caravans) w->caravan_revision++;
    }
}

void qlcg_world_update_artificial(MacroWorld *w,double unix_ms,int player_cx,int player_cz) {
    update_artificial(w,unix_ms,player_cx,player_cz,false,(QlcgDollRef){0});
}

void qlcg_world_update_artificial_for(MacroWorld *w,double unix_ms,int cx,int cz,QlcgDollRef host) {
    qlcg_world_set_active_host(w,host);
    update_artificial(w,unix_ms,cx,cz,false,host);
}

void qlcg_world_jump_artificial_date(MacroWorld *w,double unix_ms,int player_cx,int player_cz) {
    update_artificial(w,unix_ms,player_cx,player_cz,true,(QlcgDollRef){0});
    if (!w || !isfinite(unix_ms)) return;
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (!hooks || !hooks->life_jump) return;
    if (!w->planes) hooks->life_jump(w,unix_ms);
    else for (size_t i=0;i<w->planes->count;i++) hooks->life_jump(w->planes->items[i],unix_ms);
}
