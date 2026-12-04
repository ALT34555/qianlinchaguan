#include "app_state.h"
#include "systems/world/world_caves.h"
#include "systems/dolls/doll_caravan.h"
#include "systems/dolls/doll_social.h"
#include "app_doll_control.h"
#include "systems/world/world_infinite.h"
#include "systems/world/world_civ_economy.h"
#include "terrain3d/terrain_dolls.h"
#include "systems/world/world_settlement.h"
#include "systems/world/surface_stream.h"

static struct {
    TerrainDollRef host;
    bool saving;
    double work_minute;
    Inventory bag;
} control;

QlcgDollLifeResident *app_doll_lookup(TerrainDollRef ref,MacroWorld **world,int *faction) {
    MacroWorld *home=NULL;int id=-1;
    QlcgDollLifeResident *r=qlcg_doll_resolve(g_app.world,ref,&home,&id);
    if (!r && home && id>=0 && home->factions[id].additional_residents &&
        qlcg_doll_life_ensure_resident(home,home->factions+id,ref.id,g_app.clock.unix_ms))
        r=qlcg_doll_member(home,id,ref.id);
    if (world) *world=home;
    if (faction) *faction=id;
    return r;
}
bool app_doll_controlled(TerrainDollRef *out) {
    if (!control.host.id) return false;
    if (out) *out=control.host;
    return true;
}
const QlcgDollLifeResident *app_doll_controlled_resident(void) {
    return app_doll_lookup(control.host,NULL,NULL);
}
const char *app_doll_controlled_name(void) {
    MacroWorld *home=NULL;
    int faction=-1;
    const QlcgDollLifeResident *r=app_doll_lookup(control.host,&home,&faction);
    if (!r) return NULL;
    static char name[QLCG_DOLL_FULL_NAME_BYTES];
    qlcg_doll_display_name(r,name,sizeof(name));
    if (name[0]) return name;
    const QlcgDollType *type=qlcg_doll_resident_type(home,faction>=0?home->factions+faction:NULL,r);
    return qlcg_i18n_content_text(type?qlcg_doll_profession_name(type):qlcg_doll_role_name(r->role));
}
static bool nearby(TerrainDollRef ref,float pose[5]) {
    if (g_app.screen!=SCREEN_IN_GAME || g_app.view_mode!=VIEW_MODE_TERRAIN || !g_app.region ||
        !qlcg_terrain_doll_pose(&g_app.terrain,g_app.region,g_app.world,&ref,pose)) return false;
    TerrainRenderer *tr=&g_app.terrain;
    float dx=pose[0]-tr->x,dz=pose[2]-tr->z;
    float dy=tr->y-qlcg_clampf(tr->y,pose[1],pose[1]+pose[4]);
    return dx*dx+dy*dy+dz*dz<=QLCG_DOLL_INTERACT_REACH*QLCG_DOLL_INTERACT_REACH;
}
const QlcgDollLifeResident *app_doll_interact(TerrainDollRef ref) {
    float pose[5];
    return qlcg_doll_ref_equal(&ref,&control.host) || nearby(ref,pose)?app_doll_lookup(ref,NULL,NULL):NULL;
}
bool app_doll_give(TerrainDollRef ref,InventoryPosition item) {
    if (!control.host.id || control.saving || !app_doll_interact(ref)) return false;
    MacroWorld *w;
    int faction;
    QlcgDollLifeResident *recipient=app_doll_lookup(ref,&w,&faction);
    if (!recipient) return false;
    Inventory *bag=&g_app.world->inventory;
    bool share=recipient->durability>0 && recipient->satiety<=DOLL_SOCIAL_HUNGRY &&
        qlcg_doll_food_satiety(inventory_at(bag,&item)) && qlcg_doll_food_supplies(bag,NULL)>=2;
    if (!qlcg_doll_life_give(w,faction,ref.id,bag,item)) return false;
    qlcg_doll_record_contact(g_app.world,ref,g_app.clock.unix_ms,DOLL_CONTACT_GIFT);
    if (share) {
        MacroWorld *giver_home;
        int giver_faction;
        QlcgDollLifeResident *giver=app_doll_lookup(control.host,&giver_home,&giver_faction);
        int64_t minute=(int64_t)floor(g_app.clock.unix_ms/60000.0);
        qlcg_doll_reputation_award(giver_home,giver_faction,giver,w,recipient,DOLL_SHARE_FOOD,minute);
    }
    return true;
}
void app_doll_bind_inventory(void) {
    if (!control.host.id || control.saving || !g_app.world) return;
    MacroWorld *home=qlcg_infinite_find(g_app.world,control.host.plane_x,control.host.plane_z);
    if (home) home->active_host_inventory=&g_app.world->inventory;
}
bool app_doll_eat(InventoryPosition item) {
    MacroWorld *w=NULL;
    QlcgDollLifeResident *r=app_doll_lookup(control.host,&w,NULL);
    if (!r || control.saving || !g_app.world) return false;
    r->inventory=g_app.world->inventory;
    if (!qlcg_doll_eat_item(w,r,item)) return false;
    g_app.world->inventory=r->inventory;
    return true;
}
bool app_doll_rename(TerrainDollRef ref,const char *name) {
    MacroWorld *w;int f;
    return name && *name && app_doll_interact(ref) && app_doll_lookup(ref,&w,&f) &&
        qlcg_doll_life_set_name(w,f,ref.id,name);
}
bool app_doll_set_identity(TerrainDollRef ref,const char *clan_name,const char *name) {
    MacroWorld *w;int f;
    return app_doll_interact(ref) && app_doll_lookup(ref,&w,&f) &&
        qlcg_doll_life_set_identity(w,f,ref.id,clan_name,name);
}

bool app_doll_can_reproduce(TerrainDollRef ref) {
    const QlcgDollLifeResident *host=app_doll_controlled_resident(),*other=app_doll_interact(ref);
    return qlcg_doll_can_conceive(other,host) || qlcg_doll_can_conceive(host,other);
}

bool app_doll_reproduce(TerrainDollRef ref,TerrainDollRef *mother_ref) {
    MacroWorld *home=NULL,*other_home=NULL;
    if (control.saving || !app_doll_can_reproduce(ref) ||
        !app_doll_lookup(control.host,&home,NULL) || !app_doll_lookup(ref,&other_home,NULL)) return false;
    qlcg_doll_life_clock(home,qlcg_doll_settled_time(home,g_app.clock.unix_ms));
    if (other_home!=home) qlcg_doll_life_clock(other_home,qlcg_doll_settled_time(other_home,g_app.clock.unix_ms));
    if (qlcg_doll_conceive(g_app.world,ref,control.host)) *mother_ref=ref;
    else if (qlcg_doll_conceive(g_app.world,control.host,ref)) *mother_ref=control.host;
    else return false;
    return true;
}

static float body_height(const MacroWorld *home,int faction,const QlcgDollLifeResident *r) {
    return qlcg_doll_body_height(qlcg_doll_body(r,qlcg_doll_resident_type(home,faction>=0?home->factions+faction:NULL,r)));
}

void app_doll_worked(void) {
    if (control.host.id) control.work_minute=floor(g_app.clock.unix_ms/60000.0)+1;
}
void app_doll_sync_pose(void) {
    MacroWorld *home;int f;
    QlcgDollLifeResident *r=app_doll_lookup(control.host,&home,&f);
    if (!r || !g_app.region) return;
    if (g_app.view_mode!=VIEW_MODE_TERRAIN) {r->active_motion=false;return;}
    TerrainRenderer *tr=&g_app.terrain;
    float height=body_height(home,f,r);
    if (tr->controlled_doll_height>0) tr->y+=(height-tr->controlled_doll_height)*.94f;
    tr->controlled_doll_height=height;
    if (r->plane_x!=g_app.world->opt.plane_x || r->plane_z!=g_app.world->opt.plane_z) {
        if (!qlcg_doll_index(g_app.world,control.host,true)) return;
        qlcg_doll_index(qlcg_infinite_find(home,r->plane_x,r->plane_z),control.host,false);
        QlcgDollLifeCamp *camp=f>=0?qlcg_doll_roster(home,f,home->life_minute*60000.):NULL;
        if (camp) qlcg_caravan_remove(home,camp,1u<<r->slot,false);
    }
    r->plane_x=g_app.world->opt.plane_x;r->plane_z=g_app.world->opt.plane_z;
    r->wx=g_app.region->center_x+tr->x;r->wz=g_app.region->center_z+tr->z;
    r->eye_y=tr->seat.pose?tr->seat.mount.floor+height*.94f:tr->y;
    r->yaw=tr->seat.pose?tr->seat.mount.yaw:tr->yaw;
    r->active_motion=(control.work_minute>floor(g_app.clock.unix_ms/60000.0) &&
                      control.work_minute<=floor(g_app.clock.unix_ms/60000.0)+1) || hypotf(tr->vx,tr->vz)>.12f;
    r->company=qlcg_terrain_dolls_near(tr,QLCG_DOLL_INTERACT_REACH);
    r->moving=false;
    r->indoor=isfinite(qlcg_settlement_ceiling(g_app.region,tr->x,tr->z,tr->y,tr->y+10,.05f));
    if (f>=0 && home==g_app.world) {
        r->x=r->wx-home->factions[f].wx;r->z=r->wz-home->factions[f].wz;
        if (!qlcg_world_flat(home) && home->circumference>0) r->x=remainderf(r->x,home->circumference);
    }
}
static void reset_control_input(void) {
    app_key_track_clear();
    ui_touch_reset(&g_app.touch);
    for (int i=0;i<ACT_COUNT;i++) app_action_set_virtual(i,false);
    TerrainRenderer *tr=&g_app.terrain;
    tr->last_jump_tap_ms=-1.0e30;
    tr->blocked_forward=false;
    tr->plant_contacts=0;
    memset(&tr->block_feedback,0,sizeof(tr->block_feedback));
    memset(tr->tool_swing_ms,0,sizeof(tr->tool_swing_ms));
    memset(tr->tool_swing_item,0,sizeof(tr->tool_swing_item));
    memset(tr->equipment_wear_fraction,0,sizeof(tr->equipment_wear_fraction));
    tr->probe_cache.valid=false;
    tr->aim=(AimProbeResult){0};
}

bool app_doll_plant_flag(InventorySlot hand) {
    MacroWorld *home=NULL;
    int faction=-1;
    const QlcgDollLifeResident *leader=app_doll_lookup(control.host,&home,&faction);
    TerrainRenderer *tr=&g_app.terrain;
    if (!leader || home!=g_app.world || !g_app.region || control.saving || !tr->on_ground ||
        tr->flying || tr->in_water || tr->seat.pose || leader->combat.unconscious ||
        qlcg_doll_work_blocked(leader)) return false;
    TerrainToolHit hit;
    if (!qlcg_terrain_tool_target(tr,g_app.region,home,QLCG_RETICLE_REACH,&hit) || hit.kind!=AIM_HIT_GROUND) return false;
    float ground=qlcg_region_height_at(g_app.region,hit.wx-g_app.region->center_x,hit.wz-g_app.region->center_z);
    float standing_ground=qlcg_region_height_at(g_app.region,tr->x,tr->z);
    float feet=tr->y-body_height(home,faction,leader)*.94f;
    if (!isfinite(ground) || hit.wy<ground-.18f ||
        !isfinite(standing_ground) || feet<standing_ground-.25f) return false;
    app_doll_sync_pose();
    QlcgDollRef next;
    if (!qlcg_caravan_plant_flag(home,faction,control.host.id,&home->inventory,hand,hit.wx,hit.wz,&next))
        return false;
    control.host=next;
    tr->controlled_doll=next;
    qlcg_world_set_active_host(home,next);
    app_doll_bind_inventory();
    qlcg_region_stream_sync_changed(g_app.region,g_app.region->climate_season,&g_app.settings);
    reset_control_input();
    return true;
}

static void leave_body(bool write_bag) {
    qlcg_terrain_stand(&g_app.terrain,g_app.region,&g_app.settings);
    MacroWorld *home;int f;
    QlcgDollLifeResident *r=app_doll_lookup(control.host,&home,&f);
    if (control.host.id && g_app.world) {
        MacroWorld *owner=qlcg_infinite_find(g_app.world,control.host.plane_x,control.host.plane_z);
        if (owner) owner->active_host_inventory=NULL;
    }
    if (r) {
        if (write_bag) r->inventory=g_app.world->inventory;
        qlcg_doll_life_set_controlled(home,f,r->id,false);
        r->active_motion=false;r->company=false;
        float ground=g_app.region?qlcg_region_height_at(g_app.region,g_app.terrain.x,g_app.terrain.z):NAN;
        const QlcgDollLifeCamp *camp=qlcg_doll_life_camp_at(home,f);
        uint32_t slot=r->slot<QLCG_LIFE_RESIDENTS?1u<<r->slot:0;
        bool caravan=camp && (camp->caravan.members&slot);
        float eye_height=body_height(home,f,r)*.94f;
        if (caravan && g_app.region) {
            r->cave_feet=qlcg_cave_environment(g_app.region,g_app.terrain.x,r->eye_y,g_app.terrain.z,NULL);
            if (r->cave_feet) r->cave_y=r->eye_y-eye_height;
        }
        if (f>=0 && r->placed && !(camp && (qlcg_doll_away(camp)&slot)) &&
            home->opt.plane_x==r->plane_x && home->opt.plane_z==r->plane_z &&
            fabsf(r->x)<16 && fabsf(r->z)<16 && isfinite(ground) && fabsf(r->eye_y-eye_height-ground)<=.25f) {
            qlcg_doll_unplace(home,home->factions+f,r);
        }
    }
    control.host=(TerrainDollRef){0};control.work_minute=-INFINITY;
    qlcg_world_set_active_host(g_app.world,(QlcgDollRef){0});
    g_app.river_craft=(RiverCraft){0};g_app.road_craft=(RoadCraft){0};
    g_app.atlas.eng_tool=ENG_TOOL_NONE;g_app.terrain.eng_tool=ENG_TOOL_NONE;
    g_app.atlas.river_Release_pending=false;g_app.terrain.river_pt_count=0;
    g_app.terrain.controlled_doll=(TerrainDollRef){0};g_app.terrain.controlled_doll_height=0;
}
static void observe_here(bool write_bag) {
    leave_body(write_bag);
    g_app.world->inventory=(Inventory){0};
    if (g_app.view_mode==VIEW_MODE_ATLAS && g_app.region) {
        g_app.player_cx=g_app.region->center_cx;g_app.player_cz=g_app.region->center_cz;
        qlcg_atlas_center_on(&g_app.atlas,g_app.world,g_app.region->center_x+g_app.terrain.x,
                             g_app.region->center_z+g_app.terrain.z,true);
    }
}
static bool bind_body(TerrainDollRef ref,bool move,const float near_pose[5]) {
    MacroWorld *home;int f;
    QlcgDollLifeResident *r=app_doll_lookup(ref,&home,&f);
    if (!r || control.saving) return false;
    bool same=qlcg_doll_ref_equal(&ref,&control.host);
    if (same && !move) return true;
    MacroWorld *place=home;
    float wx=r->wx,wz=r->wz;
    if (r->placed) place=qlcg_infinite_find(g_app.world,r->plane_x,r->plane_z);
    else if (f>=0) {wx=home->factions[f].wx+r->x;wz=home->factions[f].wz+r->z;}
    if (!place) return false;
    float height=body_height(home,f,r);
    if (near_pose) {
        place=g_app.world;wx=g_app.region->center_x+near_pose[0];wz=g_app.region->center_z+near_pose[2];
        height=near_pose[4];
    }
    qlcg_terrain_stand(&g_app.terrain,g_app.region,&g_app.settings);
    app_doll_sync_pose();
    MacroWorld *old_place=r->placed?qlcg_infinite_find(home,r->plane_x,r->plane_z):NULL;
    if (!move) place=g_app.world;
    bool new_index=old_place!=place;
    if (new_index && !qlcg_doll_index(place,ref,true)) return false;
    if (move && (place!=g_app.world || !g_app.region ||
        !qlcg_region_chunk_at(g_app.region,wx-g_app.region->center_x,wz-g_app.region->center_z,NULL,NULL))) {
        if (!app_doll_restore_chunk(place,(int)floorf(wx/CHUNK_SIZE),(int)floorf(wz/CHUNK_SIZE))) {
            if (new_index) qlcg_doll_index(place,ref,false);
            return false;
        }
    }
    if (!g_app.region) {
        if (new_index) qlcg_doll_index(place,ref,false);
        return false;
    }
    if (new_index) qlcg_doll_index(old_place,ref,false);
    if (!same) leave_body(true);
    TerrainRenderer *tr=&g_app.terrain;
    if (move) {
        tr->x=wx-g_app.region->center_x;tr->z=wz-g_app.region->center_z;
        float feet=r->placed?r->eye_y-height*.94f:r->cave_feet?r->cave_y:-INFINITY;
        float ground=qlcg_cave_support_at(g_app.region,tr->x,tr->z,feet,height)+height*.94f;
        tr->y=r->placed?fmaxf(ground,r->eye_y):r->cave_feet?fmaxf(ground,r->cave_y+height*.94f):ground;
        if (near_pose) tr->y=near_pose[1]+height*.94f;
        tr->yaw=near_pose?near_pose[3]:r->yaw;tr->pitch=0;tr->flying=false;
        tr->vx=tr->vy=tr->vz=tr->step_offset=tr->crouch_offset=0;tr->on_ground=true;
        g_app.view_mode=VIEW_MODE_TERRAIN;
    }
    control.host=ref;qlcg_doll_life_set_controlled(home,f,r->id,true);
    qlcg_world_set_active_host(g_app.world,ref);
    r->following_player=false;
    if (!same && move) qlcg_doll_record_contact(g_app.world,ref,g_app.clock.unix_ms,DOLL_CONTACT_POSSESSION);
    if (f>=0) qlcg_civ_touch_faction(home,home->factions+f);
    if (!r->placed && f>=0) home->placed_count++;
    r->placed=true;
    r->plane_x=g_app.world->opt.plane_x;r->plane_z=g_app.world->opt.plane_z;
    r->wx=g_app.region->center_x+tr->x;r->wz=g_app.region->center_z+tr->z;r->eye_y=tr->y;
    tr->controlled_doll=ref;tr->controlled_doll_height=height;
    if (!same) g_app.world->inventory=r->inventory;
    app_doll_bind_inventory();
    reset_control_input();
    return true;
}
bool app_doll_possess(TerrainDollRef ref) {
    float pose[5];
    return g_app.world && g_app.world->opt.play_mode==PLAY_MODE_LEISURE && nearby(ref,pose) && bind_body(ref,true,pose);
}
bool app_doll_remote(TerrainDollRef ref) {
    if (!g_app.world || g_app.world->opt.play_mode!=PLAY_MODE_LEISURE) return false;
    MacroWorld *home=qlcg_infinite_find(g_app.world,ref.plane_x,ref.plane_z);
    if (!home) return false;
    qlcg_doll_life_clock(home,qlcg_doll_settled_time(home,g_app.clock.unix_ms));
    if (ref.camp_uid[0] && !qlcg_doll_resolve(home,ref,NULL,NULL)) {
        for (int i=0;i<home->faction_count;i++) {
            const TerritoryFaction *f=home->factions+i;
            if (f->active && !strcmp(f->uid,ref.camp_uid)) {
                qlcg_doll_life_ensure_resident(home,f,ref.id,g_app.clock.unix_ms);
                break;
            }
        }
    }
    bool ok=bind_body(ref,true,NULL);
    if (ok) g_app.view_mode=VIEW_MODE_TERRAIN;
    return ok;
}
bool app_doll_release(void) {
    if (!control.host.id || !g_app.world || g_app.world->opt.play_mode!=PLAY_MODE_LEISURE || control.saving) return false;
    app_doll_sync_pose();observe_here(true);
    reset_control_input();return true;
}
void app_doll_control_reset(void) {
    if (control.host.id) leave_body(false);
    memset(&control,0,sizeof(control));
    control.work_minute=-INFINITY;
}
bool app_doll_start(void) {
    MacroWorld *w=g_app.world;
    if (!w || !g_app.region) return false;
    if (w->opt.play_mode==PLAY_MODE_LEISURE && !w->opt.initial_doll) return true;
    int f=-1;QlcgDollLifeResident *r=NULL;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active && w->factions[i].is_player) {
        f=i;qlcg_doll_roster(w,f,g_app.clock.unix_ms);
        r=qlcg_doll_member(w,f,w->factions[f].leader_id);break;
    }
    if (f<0) r=qlcg_doll_new_body(w,-1,w->opt.ren_ming,g_app.clock.unix_ms);
    if (!r) return false;
    if (w->opt.ren_ming[0]) qlcg_doll_life_set_name(w,f,r->id,w->opt.ren_ming);
    if (g_app.creator_clan_name[0])
        qlcg_doll_life_set_identity(w,f,r->id,g_app.creator_clan_name,r->name);
    if (w->opt.play_mode==PLAY_MODE_SURVIVAL) inventory_seed_survival(&r->inventory);
    r->height=w->opt.height_cm*.01f;
    return bind_body(qlcg_doll_ref(w,f,r->id),false,NULL);
}
bool app_doll_resume(void) {
    TerrainDollRef saved=g_app.world->saved_host;
    g_app.world->saved_host=(TerrainDollRef){0};
    if (saved.id) return bind_body(saved,false,NULL);
    return g_app.world->opt.play_mode==PLAY_MODE_LEISURE;
}
void app_doll_check_host(void) {
    if (!control.host.id || !g_app.world) return;
    TerrainDollRef old=control.host;
    if (app_doll_controlled_resident()) return;
    TerrainDollRef relocated=g_app.world->active_host;
    if (relocated.id==old.id && relocated.plane_x==old.plane_x && relocated.plane_z==old.plane_z &&
        strcmp(relocated.camp_uid,old.camp_uid)) {
        const QlcgDollLifeResident *r=app_doll_lookup(relocated,NULL,NULL);
        if (r && r->controlled) {
            control.host=relocated;g_app.terrain.controlled_doll=relocated;app_doll_bind_inventory();
            return;
        }
    }
    MacroWorld *home=qlcg_infinite_find(g_app.world,old.plane_x,old.plane_z);
    int f=-1;
    if (home) for (int i=0;i<home->faction_count;i++)
        if (home->factions[i].active && !strcmp(home->factions[i].uid,old.camp_uid)) {f=i;break;}
    if (g_app.world->opt.play_mode==PLAY_MODE_SURVIVAL) {
        if (f<0 && qlcg_world_flat(g_app.world)) home=qlcg_infinite_find(g_app.world,0,0);
        if (!home) home=g_app.world;
        int cx=f>=0?home->factions[f].cx:home->spawn_cx,cz=f>=0?home->factions[f].cz:home->spawn_cz;
        bool restored=app_doll_restore_chunk(home,cx,cz);
        QlcgDollLifeResident *r=restored?qlcg_doll_new_body(home,f,home->opt.ren_ming,g_app.clock.unix_ms):NULL;
        bool rebound=false;
        if (r) {
            inventory_seed_survival(&r->inventory);
            rebound=bind_body(qlcg_doll_ref(home,f,r->id),false,NULL);
        }
        if (rebound && f>=0) home->factions[f].rebuilding_host=false;
        if (!rebound) observe_here(false);
    } else {
        observe_here(false);
    }
    game_doll_panel_close();g_app.inventory_ui=(InventoryUi){0};
    app_push_toast_k(UI_TOAST_WARNING,NULL,tr("doll.broken"));reset_control_input();
}
bool app_doll_save_begin(float *x,float *y,float *z,float *yaw,float *pitch,bool *flying) {
    MacroWorld *home=NULL;
    QlcgDollLifeResident *r=app_doll_lookup(control.host,&home,NULL);
    if (!r || !g_app.region || control.saving) return false;
    app_doll_sync_pose();r->inventory=g_app.world->inventory;
    home->active_host_inventory=NULL;
    control.bag=r->inventory;g_app.world->inventory=(Inventory){0};control.saving=true;
    g_app.world->saved_host=control.host;
    const TerrainRenderer *tr=&g_app.terrain;
    *x=r->wx;*z=r->wz;*y=r->eye_y;*yaw=tr->yaw;*pitch=tr->pitch;*flying=tr->flying;
    if (tr->seat.pose) {
        *x+=tr->seat.return_dx;*z+=tr->seat.return_dz;
        *y=tr->seat.return_floor+tr->controlled_doll_height*.94f;
    }
    return true;
}
MacroWorld *app_doll_save_world(void) {return g_app.world;}
void app_doll_save_end(void) {
    if (!control.saving) return;
    g_app.world->saved_host=(TerrainDollRef){0};
    g_app.world->inventory=control.bag;control.saving=false;
    app_doll_bind_inventory();
}
