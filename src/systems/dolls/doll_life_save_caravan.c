#include "doll_life_save_internal.h"
#include "doll_population.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/road/world_road.h"
#include <math.h>
#include <string.h>

static int32_t cargo_field(QlCodec *io,int32_t amount) {
    amount=qlcg_io_i32(io,amount);
    if (amount<0 || amount>QLCG_CIV_RESOURCE_MAX) io->ok=false;
    return amount;
}

static void caravan_cave_fields(QlCodec *io,QlcgCaravan *g) {
    g->energy=cargo_field(io,g->energy);
    g->copper_ore=cargo_field(io,g->copper_ore);
    g->iron_ore=cargo_field(io,g->iron_ore);
    g->energy_day=qlcg_io_i32(io,g->energy_day);
    g->heated=qlcg_io_bool(io,g->heated);
    g->mined=qlcg_io_bool(io,g->mined);
    g->cave_minute=qlcg_doll_save_minute_field(io,g->cave_minute);
    g->cave_search_minute=qlcg_doll_save_minute_field(io,g->cave_search_minute);
    g->cave_mode=(uint8_t)qlcg_io_uint(io,g->cave_mode,1);
    unsigned max_mode=DOLL_CAVE_EXIT_TO_MINE;
    if (g->cave_mode>max_mode || g->energy_day<0 || g->cave_minute<0 || g->cave_search_minute<0) io->ok=false;
    if (!g->cave_mode) return;
    g->cave_until=qlcg_doll_save_minute_field(io,g->cave_until);
    if (g->cave_mode==DOLL_CAVE_TRAVEL) {
        g->cave_cx=qlcg_io_i32(io,g->cave_cx);
        g->cave_cz=qlcg_io_i32(io,g->cave_cz);
    }
    qlcg_doll_save_visit_fields(io,&g->cave_visit);
    g->cave_distance=qlcg_io_f32(io,g->cave_distance);
    if (g->cave_distance<0 || g->cave_distance>g->cave_visit.length+96.01f ||
        ((g->cave_mode==DOLL_CAVE_MINE || g->cave_mode==DOLL_CAVE_TRAVEL) && !g->cave_visit.ore_mask) ||
        (g->cave_mode==DOLL_CAVE_EXIT_TO_MINE && (!g->mined || g->cave_visit.ore_kind!=CAVE_ORE_COAL))) io->ok=false;
}

static void tunnel_field(QlCodec *io,const MacroWorld *w,QlcgTunnelShortcut *tunnel) {
    tunnel->id=(uint32_t)qlcg_io_uint(io,tunnel->id,4);
    tunnel->cx=qlcg_io_i32(io,tunnel->cx);
    tunnel->cz=qlcg_io_i32(io,tunnel->cz);
    unsigned kind=(unsigned)qlcg_io_uint(io,tunnel->kind|(tunnel->road?0x80:0),1);
    tunnel->kind=(uint8_t)(kind&0x7f);tunnel->road=(kind&0x80)!=0;
    if(tunnel->road && tunnel->kind!=CAVE_KIND_CIV_TUNNEL) io->ok=false;
    tunnel->portal=(uint8_t)qlcg_io_uint(io,tunnel->portal,1);
    tunnel->length=qlcg_io_f32(io,tunnel->length);
    if (!tunnel->id || tunnel->portal>1 || tunnel->length<=0 || tunnel->length>8192 ||
        (tunnel->kind!=CAVE_KIND_NATURAL_TUNNEL && tunnel->kind!=CAVE_KIND_UNDERGROUND_TUNNEL &&
         tunnel->kind!=CAVE_KIND_CIV_TUNNEL)) io->ok=false;
    int cx=tunnel->cx;
    if (w && (!qlcg_claims_canonical(w,&cx,tunnel->cz) || cx!=tunnel->cx)) io->ok=false;
}

void qlcg_doll_save_caravan_fields(QlCodec *io,QlcgDollLifeCamp *camp,const MacroWorld *w) {
    QlcgCaravan *g=&camp->caravan;
    g->members=qlcg_doll_save_resident_mask(io,g->members);
    if (!g->members) return;
    g->leader_id=(uint32_t)qlcg_io_uint(io,g->leader_id,4);
    g->seed=(uint32_t)qlcg_io_uint(io,g->seed,4);
    g->tent_style=(uint8_t)qlcg_io_uint(io,g->tent_style,1);
    g->food=qlcg_io_i32(io,g->food);
    if (g->food<0 || g->food>QLCG_CIV_RESOURCE_MAX) io->ok=false;
    {
        g->wagon=qlcg_io_bool(io,g->wagon);
        g->road_minutes=qlcg_io_i32(io,g->road_minutes);
        g->road_camp_step=qlcg_io_i32(io,g->road_camp_step);
        if(g->road_minutes<0 || g->road_camp_step<0 || g->road_camp_step>g->road_minutes) io->ok=false;
    }
    if (!qlcg_lot_tent_for(g->tent_style,false)) io->ok=false;
    g->phase=(uint8_t)qlcg_io_uint(io,g->phase,1);
    g->home_faction=camp->faction_id;
    g->resume_phase=(uint8_t)qlcg_io_uint(io,g->resume_phase,1);
    g->travel_steps=(uint8_t)qlcg_io_uint(io,g->travel_steps,1);
    g->packed_flag=qlcg_io_bool(io,g->packed_flag);
    g->flag_x=qlcg_io_f32(io,g->flag_x);g->flag_z=qlcg_io_f32(io,g->flag_z);
    g->center_paid=qlcg_io_i32(io,g->center_paid);
    g->center_complete_day=qlcg_io_f64(io,g->center_complete_day);
    if (g->resume_phase>CARAVAN_HOME || !isfinite(g->flag_x) || !isfinite(g->flag_z) ||
        fabsf(g->flag_x)>CHUNK_SIZE*.5f || fabsf(g->flag_z)>CHUNK_SIZE*.5f ||
        g->center_paid<0 || g->center_paid>QLCG_CIV_RESOURCE_MAX || !isfinite(g->center_complete_day) ||
        (g->phase!=CARAVAN_CAMPED && g->center_paid) || (g->phase==CARAVAN_CAMPED && g->packed_flag)) io->ok=false;
    g->cx=qlcg_io_i32(io,g->cx);g->cz=qlcg_io_i32(io,g->cz);
    g->goal_x=qlcg_io_i32(io,g->goal_x);g->goal_z=qlcg_io_i32(io,g->goal_z);
    g->next_minute=qlcg_doll_save_minute_field(io,g->next_minute);
    qlcg_io_string(io,g->destination,sizeof(g->destination));
    g->length=(uint8_t)qlcg_io_uint(io,g->length,1);
    g->cursor=(uint8_t)qlcg_io_uint(io,g->cursor,1);
    if (g->length>CARAVAN_ROUTE_MAX || g->cursor>g->length) {io->ok=false;return;}
    qlcg_io_bytes(io,g->directions,g->length);
    for (int i=0;i<g->length;i++) if (g->directions[i]>CARAVAN_ROAD) io->ok=false;
    for(int i=0;i<g->length && io->ok;i++) if(g->directions[i]==CARAVAN_ROAD) {
        RoadLeg *leg=g->roads+i;
        leg->edge=qlcg_io_i32(io,leg->edge);leg->start=qlcg_io_f32(io,leg->start);leg->end=qlcg_io_f32(io,leg->end);
        if((unsigned)leg->edge>=ROAD_RECORD_LIMIT || !isfinite(leg->start) || !isfinite(leg->end) || leg->start<0 || leg->end<0 ||
           (w && (!w->roads || leg->edge>=w->roads->edges_used || fmaxf(leg->start,leg->end)>w->roads->edges[leg->edge].length+1))) io->ok=false;
    }
    bool chief=false;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (g->members&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (!r->placed || !r->travelled || !qlcg_doll_adult(r) ||
            (w && (r->plane_x!=w->opt.plane_x || r->plane_z!=w->opt.plane_z))) io->ok=false;
        if (r->id==g->leader_id && qlcg_doll_named(r)) chief=true;
    }
    if (!chief || (g->members&~camp->active_slots) || g->phase>CARAVAN_HOME || g->next_minute<0 ||
        (g->phase==CARAVAN_CAMPED && (g->length || (g->resume_phase==CARAVAN_CAMPED &&
          (g->cx!=g->goal_x || g->cz!=g->goal_z)))) ||
        ((g->phase==CARAVAN_JOIN || (g->phase==CARAVAN_CAMPED && g->resume_phase==CARAVAN_JOIN)) && !g->destination[0]) ||
        ((g->phase==CARAVAN_HOME || (g->phase==CARAVAN_CAMPED && g->resume_phase==CARAVAN_HOME)) &&
         strcmp(g->destination,camp->faction_uid))) io->ok=false;
    if (w) {
        int x=g->cx,gx=g->goal_x;
        if (!qlcg_claims_canonical(w,&x,g->cz) || x!=g->cx ||
            !qlcg_claims_canonical(w,&gx,g->goal_z) || gx!=g->goal_x) io->ok=false;
    }
}

static uint8_t tunnel_mask(const QlcgCaravan *g) {
    uint8_t mask=0;
    for (int i=0;i<g->length;i++) if (g->directions[i]==CARAVAN_TUNNEL) mask|=(uint8_t)(1u<<i);
    return mask;
}

uint8_t qlcg_doll_save_tunnel_mask(const QlcgCaravan *g) {
    return tunnel_mask(g);
}

static bool caravan_cave_data(const QlcgCaravan *g) {
    return g->members && (g->energy || g->copper_ore || g->iron_ore || g->mined || g->heated ||
        g->energy_day || g->cave_mode || tunnel_mask(g));
}

static uint32_t cave_resident_mask(const QlcgDollLifeCamp *camp) {
    uint32_t mask=0;
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        const QlcgDollLifeResident *r=camp->residents+i;
        if (r->mined || r->cave_mode || r->cave_feet) mask|=1u<<i;
    }
    return mask;
}

void qlcg_doll_save_write_caves(QlCodec *io,const MacroWorld *w) {
    unsigned count=0;
    for (int i=0;i<w->faction_count;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (camp && (caravan_cave_data(&camp->caravan) || cave_resident_mask(camp))) count++;
    }
    qlcg_io_uint(io,count,2);
    for (int i=0;i<w->faction_count && io->ok;i++) {
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(w,i);
        if (!camp) continue;
        uint32_t mask=cave_resident_mask(camp);
        bool caravan=caravan_cave_data(&camp->caravan);
        if (!mask && !caravan) continue;
        qlcg_io_uint(io,i,2);
        qlcg_io_uint(io,mask,4);
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident r=camp->residents[j];
            qlcg_doll_save_resident_cave_fields(io,&r);
        }
        if (qlcg_io_bool(io,caravan)) {
            QlcgCaravan g=camp->caravan;
            caravan_cave_fields(io,&g);
            for (int j=0;j<g.length;j++) if (g.directions[j]==CARAVAN_TUNNEL) tunnel_field(io,w,g.tunnels+j);
        }
    }
}

void qlcg_doll_save_read_caves(QlCodec *io,MacroWorld *stage,const MacroWorld *w,CampCaveFields fields[MAX_FACTIONS]) {
    unsigned count=(unsigned)qlcg_io_uint(io,0,2);
    if (count>MAX_FACTIONS) io->ok=false;
    int previous=-1;
    for (unsigned i=0;i<count && io->ok;i++) {
        int id=(int)qlcg_io_uint(io,0,2);
        uint32_t mask=(uint32_t)qlcg_io_uint(io,0,4);
        if (id<=previous || id>=MAX_FACTIONS || (mask&~fields[id].residents)) {io->ok=false;break;}
        previous=id;
        QlcgDollLifeCamp *camp=w?qlcg_doll_roster(stage,id,stage->life_minute*60000.):NULL;
        if (w && !camp) {io->ok=false;break;}
        for (int j=0;j<QLCG_LIFE_RESIDENTS;j++) if (mask&(1u<<j)) {
            QlcgDollLifeResident spare={0};
            QlcgDollLifeResident *r=camp?camp->residents+j:&spare;
            qlcg_doll_save_resident_cave_fields(io,r);
            if ((!r->cave_mode && !r->mined && !r->cave_feet) ||
                (r->cave_mode && (fields[id].members&(1u<<j)))) io->ok=false;
        }
        bool caravan=qlcg_io_bool(io,false);
        if ((caravan && !fields[id].members) || (!caravan && (fields[id].tunnels || !mask))) {io->ok=false;break;}
        if (caravan) {
            QlcgCaravan spare={0};
            QlcgCaravan *g=camp?&camp->caravan:&spare;
            caravan_cave_fields(io,g);
            uint8_t tunnels=fields[id].tunnels;
            for (int j=0;j<CARAVAN_ROUTE_MAX;j++) if (tunnels&(1u<<j)) tunnel_field(io,w,g->tunnels+j);
            if (g->cave_mode==DOLL_CAVE_TRAVEL &&
                (tunnels!=1 || g->cave_cx!=g->tunnels[0].cx || g->cave_cz!=g->tunnels[0].cz ||
                 (camp && (g->phase==CARAVAN_CAMPED || g->length!=1 || g->cursor)))) io->ok=false;
            fields[id].tunnels=0;
        }
    }
    for (int i=0;i<MAX_FACTIONS;i++) if (fields[i].tunnels) io->ok=false;
}
