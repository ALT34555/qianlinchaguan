#include "doll_wild.h"
#include "doll_social.h"
#include "doll_tier.h"
#include "systems/world/surface/surface_stream.h"
#include "platform/platform.h"
#include "doll_affordance.h"
#include "doll_cave.h"
#include "doll_ops_hooks.h"
#include "doll_family.h"
#include "doll_combat.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/world/world_coords.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/world_civ_warehouse.h"
#include "systems/civilization/world_culture.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/road/world_road.h"
#include "systems/world/world_infinite.h"
#include "systems/civilization/faction_naming.h"
#include "systems/world/events/event_state.h"

#include "systems/calendar/calendar.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

QlcgWildView qlcg_wild_view(const MacroWorld *world,const QlcgDollViewScope *scope,int cx,int cz) {
    QlcgWildView view={.world=world,.x=(cx+.5f)*CHUNK_SIZE,.z=(cz+.5f)*CHUNK_SIZE};
    float visible=256.f,standby=416.f,mid=768.f;
    if (scope && (scope->active || scope->tiered)) {
        view.scope=scope;view.x=scope->cam_x;view.z=scope->cam_z;
        visible=fmaxf(64.f,scope->view_radius_m);
        standby=fmaxf(visible+160.f,scope->standby_radius_m);
        mid=fmaxf(standby+512.f,scope->mid_radius_m);
    }
    view.view_sq=visible*visible;view.standby_sq=standby*standby;view.mid_sq=mid*mid;
    return view;
}

static QlcgDollPipeTier wild_tier(const QlcgWildView *view,const MacroWorld *place,const QlcgDollLifeResident *r) {
    if (!place) return DOLL_PIPE_T3;
    const MacroWorld *world=view->world;
    float x=r->wx,z=r->wz;
    if (place!=world) {
        if (!qlcg_world_flat(world) || world->columns<=0) return DOLL_PIPE_T3;
        double stride=world->circumference+(double)world->circumference/world->columns;
        x+=(float)(((int64_t)place->opt.plane_x-world->opt.plane_x)*stride);
        z+=(float)(((int64_t)place->opt.plane_z-world->opt.plane_z)*stride);
    }
    float dx=qlcg_camp_wrap_dx(world,x-view->x),dz=z-view->z;
    float distance_sq=dx*dx+dz*dz;
    if (view->scope && distance_sq<=view->view_sq &&
        (distance_sq<=32.f*32.f || qlcg_doll_in_frustum(view->scope,view->x+dx,z))) return DOLL_PIPE_T0;
    if (distance_sq<=view->standby_sq) return DOLL_PIPE_T1;
    return distance_sq<=view->mid_sq?DOLL_PIPE_T2:DOLL_PIPE_T3;
}

static bool land_passable(const MacroWorld *w, float wx, float wz, float *out_forest) {
    if (!w) return false;
    int cell = qlcg_world_cell_at_wxz(w, wx, wz);
    if (cell < 0 || cell >= w->cell_count || (w->water && w->water[cell])) return false;
    if (!w->height || !w->level) {
        if (out_forest) *out_forest = 0.5f;
        return true;
    }
    float h = 0, wl = 0, forest = 0, wet = 0;
    qlcg_sample_surface_point(w, wx, wz, &h, &wl, NULL, out_forest?&wet:NULL, NULL,
        out_forest?&forest:NULL, NULL, NULL);
    if (out_forest) *out_forest = fmaxf(forest, wet * 0.5f);
    if (h <= wl + 0.15f) return false;
    float h1 = 0, h2 = 0;
    qlcg_sample_surface_point(w, wx + 4.f, wz, &h1, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    qlcg_sample_surface_point(w, wx, wz + 4.f, &h2, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    return qlcg_dist_within(h1-h,h2-h,4.8f,false);
}

static void pick_roam_goal(const MacroWorld *w, QlcgDollLifeResident *r, int64_t minute, bool want_food) {
    uint32_t seed = qlcg_hash_u32(r->id ^ (uint32_t)(minute / 15));
    float radius=qlcg_doll_resident_profile(r)->base.roam_radius;
    float best_x = r->wx, best_z = r->wz, best_sc = -1e9f;
    for (int k = 0; k < 8; k++) {
        seed = qlcg_hash_u32(seed + 1);
        float ang = ((float)k + (float)(seed & 255u) / 256.f) * 0.785398f;
        float dist = (16.f + (float)((seed >> 8) % 36u))*radius;
        float cx = r->wx + cosf(ang) * dist, cz = r->wz + sinf(ang) * dist;
        if (!qlcg_world_flat(w) && w->circumference > 0) {
            if (cx < 0) cx += w->circumference;
            if (cx >= w->circumference) cx -= w->circumference;
        }
        float veg = 0;
        if (!land_passable(w, cx, cz, &veg)) continue;
        float sc = want_food ? veg * 4.f : (float)((seed >> 16) & 63u) * 0.02f;
        if (sc > best_sc) {
            best_sc = sc;
            best_x = cx;
            best_z = cz;
        }
    }
    r->wild_goal_x = best_x;
    r->wild_goal_z = best_z;
}

static void step_wild_move(const MacroWorld *w, QlcgDollLifeResident *r,
                           float gx, float gz, float dt_sec, float speed_scale) {
    float dx = qlcg_camp_wrap_dx(w, gx - r->wx), dz = gz - r->wz;
    float d2 = dx * dx + dz * dz;
    if (d2 < 0.25f * 0.25f) {
        r->moving = false;
        r->active_motion = false;
        return;
    }
    float d = sqrtf(d2);
    float spd = 1.65f * qlcg_doll_trait_dexterity(r->id) * speed_scale *
                qlcg_doll_resident_profile(r)->base.move_speed;
    spd *= qlcg_road_speed_at(w,r->wx,r->wz);
    float step = fminf(d, spd * dt_sec);
    float nx = dx / d, nz = dz / d;
    float tx = r->wx + nx * step, tz = r->wz + nz * step;
    bool wrapped = false, detoured = false;
    if (!qlcg_world_flat(w) && w->circumference > 0) {
        if (tx < 0) { tx += w->circumference; wrapped = true; }
        if (tx >= w->circumference) { tx -= w->circumference; wrapped = true; }
    }
    if (!land_passable(w, tx, tz, NULL)) {
        detoured = true;
        float px = r->wx - nz * step, pz = r->wz + nx * step;
        if (land_passable(w, px, pz, NULL)) {
            tx = px;
            tz = pz;
        } else {
            px = r->wx + nz * step;
            pz = r->wz - nx * step;
            if (!land_passable(w, px, pz, NULL)) {
                r->moving = false;
                r->active_motion = false;
                return;
            }
            tx = px;
            tz = pz;
        }
    }
    dx=qlcg_camp_wrap_dx(w,tx-r->wx);dz=tz-r->wz;
    r->wild_walk_m+=(!detoured && !wrapped)?step:hypotf(dx,dz);
    r->wx = tx;
    r->wz = tz;
    r->yaw = atan2f(dx, dz);
    r->moving = true;
    r->active_motion = true;
}

static void tally_resources(const Inventory *inv, int *out_mat, int *out_food,
                            bool *has_wood, bool *has_fiber) {
    int mat = 0, food = 0;
    bool wood = false, fiber = false;
    for (int s = 0; s < INV_SLOT_COUNT; s++) {
        InventoryItem it = inventory_equipped(inv, (InventorySlot)s);
        const InventoryItemInfo *info = inventory_item_info(it);
        if (!info || info->stock_id || inv->wear[s]) continue;
        mat += info->materials;
        food += info->food;
        if (it == INV_ITEM_WOOD && info->materials > 0) wood = true;
        if (it == INV_ITEM_FIBER && info->materials > 0) fiber = true;
    }
    for (int g = INV_GRID_PACK; g <= INV_GRID_POCKET; g++) {
        int cols, rows;
        inventory_grid_dimensions(inv, g, &cols, &rows);
        for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
            InventoryItem it = inventory_grid_item(inv, g, x, y);
            if (!it) continue;
            InventoryPosition pos = {x, y, g};
            uint32_t qty = inventory_quantity(inv, pos);
            if (!qty || inventory_anchor_wear(inv, pos)) continue;
            const InventoryItemInfo *info = inventory_item_info(it);
            if (!info || info->stock_id) continue;
            mat += (int)qty * info->materials;
            food += (int)qty * info->food;
            if (it == INV_ITEM_WOOD && info->materials > 0) wood = true;
            if (it == INV_ITEM_FIBER && info->materials > 0) fiber = true;
        }
    }
    *out_mat = mat;
    *out_food = food;
    *has_wood = wood;
    *has_fiber = fiber;
}

static bool deduct_resource(Inventory *inv,InventoryPosition pos,InventoryItem item,
                            InventoryItem target,int *need_mat,int *need_food,int *taken_mat) {
    if (!item || (target!=INV_ITEM_NONE && item!=target) || inventory_anchor_wear(inv,pos)) return false;
    const InventoryItemInfo *info=inventory_item_info(item);
    if (!info || info->stock_id) return false;
    unsigned want=0;
    if (target!=INV_ITEM_NONE) want=1;
    else if (*need_mat>0 && info->materials>0) want=1u+(unsigned)(*need_mat-1)/info->materials;
    else if (*need_food>0 && info->food>0) want=1u+(unsigned)(*need_food-1)/info->food;
    if (!want) return false;
    unsigned took=inventory_take_stack(inv,pos,want,NULL,NULL);
    int mat=(int)took*info->materials,food=(int)took*info->food;
    *taken_mat+=mat;
    *need_mat=mat>=*need_mat?0:*need_mat-mat;
    *need_food=food>=*need_food?0:*need_food-food;
    return took!=0;
}

static bool deduct_item_kind(Inventory *inv,InventoryItem target,int *need_mat,int *need_food,int *taken_mat) {
    for (int g=INV_GRID_POCKET;g>=INV_GRID_PACK;g--) {
        int cols,rows;
        inventory_grid_dimensions(inv,g,&cols,&rows);
        for (int y=0;y<rows;y++) for (int x=0;x<cols;x++) {
            InventoryItem item=inventory_grid_item(inv,g,x,y);
            if (deduct_resource(inv,(InventoryPosition){x,y,g},item,target,need_mat,need_food,taken_mat) &&
                (target!=INV_ITEM_NONE || (!*need_mat && !*need_food))) return true;
        }
    }
    for (int s=0;s<INV_SLOT_COUNT;s++) {
        InventoryItem item=inventory_equipped(inv,(InventorySlot)s);
        if (deduct_resource(inv,(InventoryPosition){.slot=s},item,target,need_mat,need_food,taken_mat) &&
            (target!=INV_ITEM_NONE || (!*need_mat && !*need_food))) return true;
    }
    return target==INV_ITEM_NONE && !*need_mat && !*need_food;
}

bool qlcg_wild_can_found(const MacroWorld *w, const QlcgDollLifeResident *r,
                         int64_t minute, int *out_mat, int *out_food) {
    if (!w || !r || !w->opt.artificial_enabled || !w->opt.flag_independence) return false;
    if (w->faction_count >= MAX_FACTIONS || !qlcg_doll_named(r) || !qlcg_doll_adult(r)) return false;
    if (r->controlled || r->combat.unconscious || qlcg_doll_in_danger(r)) return false;
    if (r->plane_x != w->opt.plane_x || r->plane_z != w->opt.plane_z) return false;
    int mat = 0, food = 0;
    bool has_wood = false, has_fiber = false;
    tally_resources(&r->inventory, &mat, &food, &has_wood, &has_fiber);
    if (out_mat) *out_mat = mat;
    if (out_food) *out_food = food;
    if (mat <= 30 || !has_wood || !has_fiber || food <= 12) return false;
    int cell = qlcg_world_cell_at_wxz(w, r->wx, r->wz);
    if (cell < 0 || cell >= w->cell_count || (w->water && w->water[cell])) return false;
    if (w->event_cells && (w->event_cells[cell] & EVENT_CELL_FLOODED)) return false;
    for (int i = 0; i < MAX_ACTIVE_EVENTS; i++) {
        const ActiveNaturalEvent *ev = w->events + i;
        if (!ev->active) continue;
        float dx = qlcg_camp_wrap_dx(w, r->wx - ev->wx), dz = r->wz - ev->wz;
        if (qlcg_dist_within(dx, dz, ev->radius + 96.f, true)) return false;
    }
    int cx = (int)floorf(r->wx / CHUNK_SIZE), cz = (int)floorf(r->wz / CHUNK_SIZE);
    qlcg_claims_canonical(w, &cx, cz);
    float temp = 18.f;
    if (w->cave_geology && qlcg_doll_cave_weather(w, cx, cz, minute, &temp)) return false;
    if (w->height && w->level && w->temperature && w->moisture && w->desert_factor) {
        float h = 0, wl = 0, wet = 0, desert = 0;
        qlcg_sample_surface_point(w, r->wx, r->wz, &h, &wl, &temp, &wet, &desert, NULL, NULL, NULL);
        if (h <= wl + 0.5f || temp < -5.f || temp > 38.f || wet < 0.15f || desert > 0.60f)
            return false;
    } else {
        if (w->temperature && (w->temperature[cell] < -5.f || w->temperature[cell] > 38.f)) return false;
        if (w->moisture && w->moisture[cell] < 0.15f) return false;
        if (w->desert_factor && w->desert_factor[cell] > 0.60f) return false;
    }
    for (int i = 0; i < w->faction_count; i++) {
        const TerritoryFaction *f = w->factions + i;
        if (!f->active) continue;
        int dcx = (int)llabs(qlcg_world_chunk_dx(w, (int64_t)cx - f->cx));
        (void)0;
            (void)0;
        int dcz = abs(cz - f->cz);
        if (dcx < 4 && dcz < 4) return false;
    }
    return qlcg_main_flag_can_place(w, r->wx, r->wz);
}

bool qlcg_wild_try_found(MacroWorld *w, QlcgDollLifeResident **prev_next, int64_t minute) {
    if (!w || !prev_next || !*prev_next) return false;
    QlcgDollLifeResident *r = *prev_next;
    if (!qlcg_wild_can_found(w, r, minute, NULL, NULL)) return false;
    Inventory next = r->inventory;
    int need_mat=31,need_food=13,taken_mat=0;
    if (!deduct_item_kind(&next,INV_ITEM_WOOD,&need_mat,&need_food,&taken_mat) ||
        !deduct_item_kind(&next,INV_ITEM_FIBER,&need_mat,&need_food,&taken_mat) ||
        !deduct_item_kind(&next,INV_ITEM_NONE,&need_mat,&need_food,&taken_mat)) return false;
    int cx = (int)floorf(r->wx / CHUNK_SIZE), cz = (int)floorf(r->wz / CHUNK_SIZE);
    if (!qlcg_claims_canonical(w, &cx, cz)) {
        return false;
    }
    int fid = 0;
    while (fid < w->faction_count && w->factions[fid].active) fid++;
    if (fid >= MAX_FACTIONS) {
        return false;
    }
    int cell = qlcg_world_cell_at_wxz(w, r->wx, r->wz);
    if (cell < 0 || cell >= w->cell_count) {
        return false;
    }
    TerritoryFaction nf = {
        .id = fid, .active = true, .level = 0, .cx = cx, .cz = cz,
        .doll_birth_day = w->life_days, .wx = r->wx, .wz = r->wz,
        .flag_cell = cell, .leader_id = r->id
    };
    char salt[32];
    snprintf(salt, sizeof(salt), "wild_%u", r->id);
    qlcg_faction_init_identity(&nf, w->opt.seed, salt, NULL);
    int nat = w->chunk_type ? w->chunk_type[cell] : qlcg_world_base_chunk_material(w, cx, cz);
    qlcg_faction_generate_name(&nf, nat, &w->opt);
    qlcg_culture_assign(w,&nf);
    nf.leader_id = r->id;
    snprintf(nf.leader_name, sizeof(nf.leader_name), "%s", r->name);
    memset(nf.occupations, 0, sizeof(nf.occupations));
    TerritoryFaction prior = w->factions[fid];
    int prev_count = w->faction_count;
    w->factions[fid] = nf;
    if (fid == prev_count) w->faction_count++;
    QlcgDollLifeCamp *camp = qlcg_doll_roster(w, fid, w->life_minute * 60000.0);
    if (!camp || camp->active_slots || !qlcg_main_flag_place(w, fid, r->wx, r->wz)) {
        if (camp) qlcg_doll_life_drop_camp(w, fid);
        w->factions[fid] = prior;
        w->faction_count = prev_count;
        return false;
    }
    r->inventory=next;
    TerritoryFaction *tf = w->factions + fid;
    int day = w->last_civ_day != INT_MIN ? w->last_civ_day : (int)(minute / 1440);
    int init_mat = taken_mat > 30 ? taken_mat - 20 : 10;
    qlcg_civ_economy_found(w, tf, day, 12, init_mat);
    qlcg_doll_unplace(w,NULL,r);
    *prev_next = r->next_independent;
    r->next_independent = NULL;
    int old_job = qlcg_doll_job(r->role);
    if (old_job < 0) old_job = DOLL_JOB_FORAGER;
    camp->active_slots |= 1u;
    r->slot = 0;
    r->moving = false;
    r->cave_mode=DOLL_CAVE_NONE;r->cave_entered=false;r->cave_feet=false;
    r->wild_mode = DOLL_WILD_NONE;
    r->wild_unseen_minutes = 0;
    r->home_bound = false;
    r->seat_slot = -1;
    r->home_slot = -1;
    r->x = qlcg_camp_wrap_dx(w, r->wx - tf->wx);
    r->z = r->wz - tf->wz;
    camp->residents[0] = *r;
    free(r);
    tf->occupations[old_job]++;
    qlcg_civ_population_changed(w, tf);
    qlcg_doll_family_move(w, fid, camp->residents);
    qlcg_doll_repair_links(camp);
    qlcg_doll_life_sync_population(w, fid);
    w->territory_revision++;
    qlcg_civ_economy_update(w, day, day, false);
    return true;
}

static void wild_set_feet(QlcgDollLifeResident *r,CavePoint feet) {
    r->wx=feet.x;r->wz=feet.z;r->cave_y=feet.y;
    r->eye_y=feet.y+.94f*qlcg_doll_body_height(qlcg_doll_body(r,qlcg_doll_settlement_type(NULL,r->role,r->id)));
}

static void wild_leave_shelter(MacroWorld *w,QlcgDollLifeResident *r) {
    CavePoint feet=r->cave_visit.count?r->cave_visit.points[0]:(CavePoint){r->wx,r->cave_y,r->wz};
    qlcg_cave_sample_ground(w,feet.x,feet.z,&feet.y,NULL);
    if (isfinite(feet.y)) wild_set_feet(r,feet);
    r->cave_mode=DOLL_CAVE_NONE;r->cave_feet=false;r->cave_entered=false;
    r->cave_visit=(QlcgCaveVisit){0};
}

static void plan_wild(MacroWorld *w,QlcgDollLifeResident *r,int64_t minute) {
    if (r->combat.unconscious) {
        r->moving=false;r->active_motion=false;
        return;
    }
    const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
    int cx = (int)floorf(r->wx / CHUNK_SIZE), cz = (int)floorf(r->wz / CHUNK_SIZE);
    qlcg_claims_canonical(w, &cx, cz);
    bool storm = w->cave_geology && qlcg_doll_cave_weather(w, cx, cz, minute, NULL);
    bool site_changed=r->cave_surface!=w->surface_revision || r->cave_delta!=w->delta_version;
    if (r->cave_mode==DOLL_CAVE_SHELTER && (!storm || (site_changed && !qlcg_cave_visit_valid(w,&r->cave_visit)))) {
        wild_leave_shelter(w,r);
    }
    if (storm) {
        if (r->cave_mode!=DOLL_CAVE_SHELTER &&
            (r->wild_mode!=DOLL_WILD_SHELTER || site_changed || minute>=r->cave_until)) {
            r->cave_until=minute+30;
            CavePoint pt;
            if (qlcg_cave_find_visit(w,r->wx,r->wz,96.f,false,false,false,&r->cave_visit) &&
                qlcg_cave_visit_pose(w,&r->cave_visit,.35f,&pt)) {
                wild_set_feet(r,pt);
                r->cave_mode = DOLL_CAVE_SHELTER;
                r->cave_feet=true;r->cave_entered=true;
            }
        }
        r->cave_surface=w->surface_revision;r->cave_delta=w->delta_version;
        r->wild_mode=DOLL_WILD_SHELTER;r->moving=false;r->active_motion=false;
        return;
    }
    int offset=qlcg_world_flat(w) || w->circumference<=0?0:qlcg_timezone_offset_min(r->wx,w->circumference);
    int mod = (int)((minute+offset) % 1440);
    if (mod < 0) mod += 1440;
    if (r->task==DOLL_LIFE_MEAL && r->self_meal && minute<r->until_minute) {
        r->wild_mode=DOLL_WILD_NONE;r->moving=false;r->active_motion=false;
        return;
    }
    if (mod<qlcg_doll_personality_wake(p) || mod>=qlcg_doll_personality_bed(p,true) || r->physiology_rest ||
        r->energy<p->base.rest_threshold) {
        r->wild_mode=DOLL_WILD_REST;r->moving=false;r->active_motion=false;
        return;
    }
    int forage=qlcg_clampi(p->base.meal_threshold+p->wild_forage_bonus,250,880);
    if (r->wild_mode==DOLL_WILD_FORAGE && p->wild_forage_bonus)
        forage=qlcg_clampi(forage+110,400,p->night_snack_threshold?910:960);
    bool hungry=r->satiety<forage;
    if (hungry) {
        if (r->wild_mode==DOLL_WILD_FORAGE) return;
        float veg = 0;
        if (land_passable(w, r->wx, r->wz, &veg) && veg > 0.05f) {
            r->wild_mode=DOLL_WILD_FORAGE;r->moving=false;r->active_motion=false;
            return;
        }
    }
    if (r->wild_mode!=DOLL_WILD_ROAM || !r->moving ||
        qlcg_dist_within(qlcg_camp_wrap_dx(w,r->wild_goal_x-r->wx),r->wild_goal_z-r->wz,1.5f,false))
        pick_roam_goal(w,r,minute,hungry);
    r->wild_mode=DOLL_WILD_ROAM;
}

static void step_wild_action(const MacroWorld *place,QlcgDollLifeResident *r,float dt,QlcgDollPipeTier tier) {
    if (dt<=0 || r->combat.unconscious) return;
    if (r->wild_mode==DOLL_WILD_ROAM || r->wild_mode==DOLL_WILD_RETURN) {
        step_wild_move(place,r,r->wild_goal_x,r->wild_goal_z,dt,tier==DOLL_PIPE_T2?.5f:1.f);
    } else if (r->wild_mode==DOLL_WILD_FORAGE) {
        const QlcgDollPersonalityProfile *p=qlcg_doll_resident_profile(r);
        float seconds=p->wild_forage_bonus?8.f:10.f+.4f*p->meal_extra_minutes;
        r->forage_progress+=dt/seconds;
        if (r->forage_progress>=1.f) {
            r->forage_progress=0;
            if (!inventory_add_count(&r->inventory,INV_ITEM_PRODUCE,1))
                r->satiety=(uint16_t)qlcg_clampi(r->satiety+140,0,QLCG_LIFE_NEED_MAX);
        }
    }
}

static bool join_nearest_camp(MacroWorld *w, QlcgDollLifeResident **prev_next) {
    QlcgDollLifeResident *r = *prev_next;
    int best_f = -1;
    float best_d2 = 1e18f;
    for (int i = 0; i < w->faction_count; i++) {
        const TerritoryFaction *f = w->factions + i;
        QlcgCivEconomySnapshot eco;
        if (!f->active || !qlcg_civ_economy_snapshot(w, f, &eco) || eco.population >= eco.capacity)
            continue;
        const QlcgDollLifeCamp *camp = qlcg_doll_life_camp(w, f);
        if (!camp || (camp->active_slots | camp->reclaim_slots) == 0xffffffffu) continue;
        float dx = qlcg_camp_wrap_dx(w, r->wx - f->wx), dz = r->wz - f->wz, d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_f = i;
        }
    }
    if (best_f < 0) return false;
    TerritoryFaction *tf = w->factions + best_f;
    QlcgDollLifeCamp *camp = qlcg_doll_roster(w, best_f, 0);
    if (!camp) return false;
    uint32_t free_slots=~(camp->active_slots|camp->reclaim_slots);
    if (!free_slots) return false;
    unsigned slot=qlcg_ctz32(free_slots);
    qlcg_doll_unplace(w,NULL,r);
    *prev_next = r->next_independent;
    r->next_independent = NULL;
    int job = qlcg_doll_job(r->role);
    if (job < 0) job = DOLL_JOB_FORAGER;
    camp->active_slots |= 1u << slot;
    r->slot = (uint8_t)slot;
    r->moving = false;
    r->cave_mode=DOLL_CAVE_NONE;r->cave_entered=false;r->cave_feet=false;
    r->wild_unseen_minutes = 0;
    r->wild_mode = DOLL_WILD_NONE;
    r->seat_slot = -1;
    r->home_slot = -1;
    r->x = 4.f;
    r->z = 4.f;
    r->wx = tf->wx + 4.f;
    r->wz = tf->wz + 4.f;
    camp->residents[slot] = *r;
    free(r);
    tf->occupations[job]++;
    qlcg_civ_population_changed(w,tf);
    qlcg_doll_family_move(w, best_f, camp->residents + slot);
    qlcg_doll_repair_links(camp);
    qlcg_doll_life_sync_population(w, best_f);
    camp->revision++;
    return true;
}

static int64_t game_day(int64_t minute) {
    return minute/1440-(minute%1440<0);
}

static bool retirement_due(QlcgDollLifeResident *r,int64_t minute,int64_t elapsed,int grace) {
    if (r->pipe_tier<=DOLL_PIPE_T1 || qlcg_doll_named(r) || qlcg_doll_contact_age(r,qlcg_doll_game_day(minute))<=7) {
        r->wild_unseen_minutes=0;
        return false;
    }
    if (elapsed<=0 || r->gestation_minutes) return false;
    if (r->wild_unseen_minutes>=grace) return game_day(minute)!=game_day(minute-elapsed);
    int64_t unseen=r->wild_unseen_minutes+elapsed;
    r->wild_unseen_minutes=unseen>=grace?grace:(int32_t)unseen;
    return r->wild_unseen_minutes==grace;
}

static bool reclaim_independent(MacroWorld *place,QlcgDollLifeResident *r) {
    if (!inventory_has_items(&r->inventory)) return true;
    if (!place) return false;
    const TerritoryFaction *nearest=NULL;
    float best=INFINITY;
    for (int i=0;i<place->faction_count;i++) {
        const TerritoryFaction *f=place->factions+i;
        if (!f->active) continue;
        float dx=qlcg_camp_wrap_dx(place,r->wx-f->wx),dz=r->wz-f->wz;
        float score=dx*dx+dz*dz;
        if (score<best) {best=score;nearest=f;}
    }
    return nearest && qlcg_civ_warehouse_reclaim_inventory(place,nearest,&r->inventory);
}

static void remember_active(QlcgWildActive *active,QlcgDollRef ref) {
    if (active->count==active->capacity) {
        if (active->capacity>SIZE_MAX/(2*sizeof(*active->refs))) return;
        size_t cap=active->capacity?active->capacity*2:16;
        QlcgDollRef *next=realloc(active->refs,cap*sizeof(*next));
        if (!next) return;
        active->refs=next;active->capacity=cap;
    }
    active->refs[active->count++]=ref;
}

static void enter_camp(MacroWorld *home,const TerritoryFaction *f,QlcgDollLifeResident *r) {
    qlcg_doll_unplace(home,f,r);
    r->moving=false;r->indoor=false;r->active_motion=false;r->walk_arrived=false;
    r->cave_mode=DOLL_CAVE_NONE;r->cave_feet=false;r->cave_entered=false;
    r->wild_mode=DOLL_WILD_NONE;r->wild_unseen_minutes=0;
    r->nav_count=r->nav_index=0;
}

static float camp_distance_sq(const MacroWorld *home,const TerritoryFaction *f,QlcgDollLifeResident *r) {
    r->x=qlcg_camp_wrap_dx(home,r->wx-f->wx);r->z=r->wz-f->wz;
    return r->x*r->x+r->z*r->z;
}

static void update_wild_actor(MacroWorld *place,const QlcgWildView *view,QlcgDollLifeResident *r,
                              const TerritoryFaction *return_to,int64_t minute,int64_t elapsed) {
    bool tiered=view->scope && view->scope->tiered && r->tier_ready;
    QlcgDollPipeTier tier=wild_tier(view,place,r);
    if (tiered) {
        tier=r->movement_tier<=DOLL_TIER_T4?DOLL_PIPE_T0:r->sim_tier<=DOLL_TIER_T5?DOLL_PIPE_T1:
             r->sim_tier<=DOLL_TIER_T7?DOLL_PIPE_T2:DOLL_PIPE_T3;
        if (!place) tier=DOLL_PIPE_T3;
    }
    QlcgDollPipeTier prior=r->pipe_tier;
    r->pipe_tier=(uint8_t)tier;
    if (tier==DOLL_PIPE_T3) {
        r->moving=false;r->active_motion=false;
        return;
    }
    if (tier<=DOLL_PIPE_T1) r->wild_unseen_minutes=0;
    if (r->combat.unconscious) {
        r->moving=false;r->active_motion=false;
        return;
    }
    float x=r->wx,z=r->wz;
    if (tiered && r->sim_tier>DOLL_TIER_T2 && view->stats && qlcg_now_ms()>=view->deadline) {
        view->stats->deferred++;view->stats->deferred_tiers[r->sim_tier]++;
        return;
    }
    if (tiered && !qlcg_doll_tier_due(r,view->seconds,minute)) return;
    float enemy_x,enemy_z;
    if (tiered && r->battle_opponent.id && qlcg_doll_battle_goal(place,r,&enemy_x,&enemy_z)) {
        r->wild_mode=DOLL_WILD_ROAM;r->wild_goal_x=enemy_x;r->wild_goal_z=enemy_z;
    } else if (tiered && r->following_player && view->world->active_host.id && place==view->world && !r->cave_feet) {
        r->wild_mode=DOLL_WILD_ROAM;
        r->wild_goal_x=view->x-2.25f*sinf(view->scope->cam_yaw);
        r->wild_goal_z=view->z-2.25f*cosf(view->scope->cam_yaw);
    } else if (return_to && !r->cave_feet) {
        r->wild_mode=DOLL_WILD_RETURN;r->wild_goal_x=return_to->wx;r->wild_goal_z=return_to->wz;
    } else if (elapsed>0 || prior!=tier || r->wild_mode==DOLL_WILD_NONE) {
        plan_wild(place,r,minute);
    }
    if (tiered && tier!=DOLL_PIPE_T0 && !view->scope->atlas)
        step_wild_action(place,r,tier==DOLL_PIPE_T1?2.f:8.f,tier);
    else if (!tiered && tier!=DOLL_PIPE_T0 && elapsed>0) step_wild_action(place,r,(float)elapsed*8.f,tier);
    if (!tiered && (x!=r->wx || z!=r->wz)) r->pipe_tier=(uint8_t)wild_tier(view,place,r);
}

void qlcg_wild_update(MacroWorld *home,const QlcgWildView *view,int64_t minute,int64_t elapsed,
                      QlcgWildActive *active) {
    QlcgDollRef host=view->world->active_host;
    bool tiered=view->scope && view->scope->tiered;
    QlcgDollTierView tier_view=tiered?qlcg_doll_tier_view(view->world,view->scope,minute):(QlcgDollTierView){0};
    bool day_changed=elapsed>0 && game_day(minute)!=game_day(minute-elapsed);
    for (int fi=0;home->opt.artificial_enabled && home->placed_count && fi<home->faction_count;fi++) {
        const TerritoryFaction *f=home->factions+fi;
        QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp(home,f);
        if (!camp) continue;
        bool own=tiered?qlcg_doll_tier_owned(&tier_view,home,f):host.camp_uid[0]?host.plane_x==home->opt.plane_x && host.plane_z==home->opt.plane_z &&
            !strcmp(host.camp_uid,f->uid):f->is_player;
        int grace=(own?90:30)*1440;
        uint32_t residents=camp->active_slots&~qlcg_doll_away(camp);
        for (;residents;residents&=residents-1) {
            unsigned i=qlcg_ctz32(residents);
            QlcgDollLifeResident *r=camp->residents+i;
            if (!r->placed || r->controlled) continue;
            MacroWorld *place=qlcg_infinite_find(home,r->plane_x,r->plane_z);
            float x=r->wx,z=r->wz;
            float distance=place==home?camp_distance_sq(home,f,r):INFINITY;
            update_wild_actor(place,view,r,distance<=256.f*256.f?f:NULL,minute,elapsed);
            if (place==home && (x!=r->wx || z!=r->wz)) distance=camp_distance_sq(home,f,r);
            if (!r->following_player && distance<=16.f*16.f && r->wild_mode==DOLL_WILD_RETURN &&
                r->pipe_tier!=DOLL_PIPE_T3 && !r->combat.unconscious) {
                enter_camp(home,f,r);
                continue;
            }
            bool near_home=distance<=256.f*256.f;
            if (near_home) r->wild_unseen_minutes=0;
            if (!near_home && retirement_due(r,minute,elapsed,grace)) {
                uint32_t roll=qlcg_hash_u32(r->id^(uint32_t)minute^(uint32_t)fi*2654435761u)%100u;
                if (roll==0) {
                    enter_camp(home,f,r);
                    r->x=r->z=4.f;r->wx=f->wx+4.f;r->wz=f->wz+4.f;
                    r->plane_x=home->opt.plane_x;r->plane_z=home->opt.plane_z;
                } else qlcg_doll_retire_slot(home,f,camp,i);
            } else if (active && r->pipe_tier<=DOLL_PIPE_T1) {
                remember_active(active,qlcg_doll_ref(home,fi,r->id));
            }
        }
    }
    QlcgDollLifeResident **link=&home->independent;
    while (*link) {
        QlcgDollLifeResident *r=*link;
        if (r->controlled) {
            r->wild_unseen_minutes=0;
            link=&r->next_independent;
            continue;
        }
        MacroWorld *place=r->placed?qlcg_infinite_find(home,r->plane_x,r->plane_z):home;
        if (qlcg_doll_ops_hooks()->army_travelling_independent &&
            qlcg_doll_ops_hooks()->army_travelling_independent(home,r->id)) {
            link=&r->next_independent;
            continue;
        }
        const TerritoryFaction *affiliation=qlcg_polity_find_faction(home,r->affiliation);
        if (affiliation && day_changed && place==home && camp_distance_sq(home,affiliation,r)<=16.f*16.f &&
            qlcg_doll_join_expedition_host(home,r,affiliation->id)) continue;
        update_wild_actor(place,view,r,NULL,minute,elapsed);
        if (affiliation) {
            if (active && r->placed && r->pipe_tier<=DOLL_PIPE_T1)
                remember_active(active,qlcg_doll_ref(home,-1,r->id));
            link=&r->next_independent;
            continue;
        }
        if (place==home && home==view->world && elapsed>0 &&
            (r->pipe_tier!=DOLL_PIPE_T3 || day_changed) && qlcg_wild_try_found(home,link,minute)) continue;
        if (retirement_due(r,minute,elapsed,30*1440)) {
            uint32_t roll=qlcg_hash_u32(r->id^(uint32_t)minute^0x9e3779b9u)%100u;
            if (roll==0 && place==home && join_nearest_camp(home,link)) continue;
            if (roll!=0 && reclaim_independent(place,r)) {
                qlcg_doll_unplace(home,NULL,r);
                *link=r->next_independent;
                free(r);
                continue;
            }
        } else if (active && r->placed && r->pipe_tier<=DOLL_PIPE_T1) {
            remember_active(active,qlcg_doll_ref(home,-1,r->id));
        }
        link=&r->next_independent;
    }
}

void qlcg_wild_step_visible(const QlcgWildView *view,const QlcgWildActive *active,float dt) {
    if (!view->scope || dt<=0 || !isfinite(dt)) return;
    dt=fminf(.1f,dt);
    for (size_t i=0;i<active->count;i++) {
        MacroWorld *home;
        int faction;
        QlcgDollLifeResident *r=qlcg_doll_resolve(view->world,active->refs[i],&home,&faction);
        if (!r || !r->placed || r->controlled || r->combat.unconscious) continue;
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,faction);
        if ((camp && (qlcg_doll_away(camp)&(1u<<r->slot))) ||
            (faction<0 && qlcg_doll_ops_hooks()->army_travelling_independent &&
             qlcg_doll_ops_hooks()->army_travelling_independent(home,r->id))) continue;
        MacroWorld *place=qlcg_infinite_find(home,r->plane_x,r->plane_z);
        bool tiered=view->scope->tiered && r->tier_ready;
        QlcgDollPipeTier tier=tiered?(QlcgDollPipeTier)r->pipe_tier:wild_tier(view,place,r);
        r->pipe_tier=(uint8_t)tier;
        if (tier<=DOLL_PIPE_T1) r->wild_unseen_minutes=0;
        if (tier!=DOLL_PIPE_T0) continue;
        if (tiered && r->sim_tier>DOLL_TIER_T2 && view->stats && qlcg_now_ms()>=view->deadline) {
            view->stats->deferred++;view->stats->deferred_tiers[r->sim_tier]++;
            continue;
        }
        step_wild_action(place,r,dt,tier);
        if (tiered && view->scope->active && !view->scope->atlas && place==view->world && view->scope->region)
            qlcg_doll_social_step(place,home,faction,r,active->refs,active->count,home->life_minute,view->deadline);
        if (tiered && place==view->world && view->scope->region && !r->cave_feet) {
            const RegionData *region=view->scope->region;
            float x=view->x+qlcg_camp_wrap_dx(place,r->wx-view->x)-region->center_x,z=r->wz-region->center_z;
            float y=qlcg_region_height_at(region,x,z);
            if (isfinite(y)) r->eye_y=y+.94f*qlcg_doll_body_height(qlcg_doll_body(r,qlcg_doll_settlement_type(NULL,r->role,r->id)));
            if (r->following_player && qlcg_doll_contact_age(r,qlcg_doll_game_day(home->life_minute))>0 &&
                qlcg_dist_within(qlcg_camp_wrap_dx(place,r->wx-view->x),r->wz-view->z,8.f,false))
                qlcg_doll_record_contact(place,active->refs[i],home->life_minute*60000.,DOLL_CONTACT_FOLLOW);
        }
        if (faction>=0 && place==home && r->wild_mode==DOLL_WILD_RETURN) {
            const TerritoryFaction *f=home->factions+faction;
            if (camp_distance_sq(home,f,r)<=16.f*16.f) enter_camp(home,f,r);
        }
    }
}
