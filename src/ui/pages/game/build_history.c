#include "build_internal.h"
#include "systems/world/settlement/world_town.h"
#include "systems/world/world_infinite.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static BuildAction history[32];
static int count,cursor;
static BuildAction stroke,baseline;
static struct WorldClaims *original_claims;
static MacroWorld *claim_home;
static bool saved_view,planning_changed;

static BuildTile *new_tile(BuildAction *a) {
    if (a->count==a->capacity) {
        int cap=a->capacity?a->capacity*2:2;
        BuildTile *tiles=realloc(a->tiles,cap*sizeof(*tiles));
        if (!tiles) return NULL;
        a->tiles=tiles;
        a->capacity=cap;
    }
    return a->tiles+a->count++;
}

static BuildTile *capture_tile(BuildAction *a,int cx,int cz,bool lot,bool ground,bool claim) {
    double x=(cx+.5)*CHUNK_SIZE,z=(cz+.5)*CHUNK_SIZE;
    MacroWorld *owner=qlcg_infinite_resolve(build.world,x,z,&x,&z);
    int lx=(int)floor(x/CHUNK_SIZE),lz=(int)floor(z/CHUNK_SIZE);
    if(!owner || !qlcg_claims_canonical(owner,&lx,lz)) return NULL;
    int i=0;
    while(i<a->count && (a->tiles[i].water.key.kind || a->tiles[i].owner!=owner ||
        a->tiles[i].local_x!=lx || a->tiles[i].local_z!=lz)) i++;
    if(i==a->count) {
        BuildTile *t=new_tile(a);
        if (!t) return NULL;
        *t=(BuildTile){.cx=cx,.cz=cz,.owner=owner,.local_x=lx,.local_z=lz};
    }
    BuildTile *t=a->tiles+i;
    if(lot && !t->with_lot) {
        const QlcgLotEntry *old=qlcg_lot_entry(t->owner,t->local_x,t->local_z);
        if(old) {
            QlcgLotEntry *copy=malloc(sizeof(*copy));
            if(!copy) return NULL;
            *copy=*old;copy->next=NULL;
            if(!qlcg_lot_copy(&copy->lot,&old->lot)) {free(copy);return NULL;}
            t->saved=copy;
        }
        t->with_lot=true;
    }
    if(ground && !t->ground) {
        t->ground=qlcg_chd_lot_snapshot(build.world,cx,cz);
        if(!t->ground) return NULL;
    }
    if(claim && !t->with_claim) {
        t->claimed=qlcg_district_owner(t->owner,t->local_x,t->local_z)==build.faction->id;
        t->with_claim=true;
    }
    return t;
}
bool build_capture(BuildAction *a,int cx,int cz,bool lot,bool ground) {
    return capture_tile(&baseline,cx,cz,lot,ground,false) && capture_tile(a,cx,cz,lot,ground,false);
}
static bool change_claim(BuildTile *t,bool claimed) {
    if (!qlcg_claims_plan(t->owner,t->local_x,t->local_z,build.faction->id,claimed)) return false;
    t->owner->territory_revision++;
    if (build.world!=t->owner) build.world->territory_revision++;
    return true;
}
static bool swap_tile(BuildTile *t,bool claims) {
    if (t->water.key.kind) {
        int previous=qlcg_water_override(t->owner,&t->water);
        if (!qlcg_water_set(t->owner,&t->water,t->water_previous)) return false;
        t->water_previous=previous;
        return true;
    }
    if(t->ground && !qlcg_chd_lot_swap(build.world,t->cx,t->cz,t->ground)) return false;
    if(t->with_lot && !qlcg_lot_swap_entry(t->owner,t->local_x,t->local_z,&t->saved)) {
        if(t->ground) qlcg_chd_lot_swap(build.world,t->cx,t->cz,t->ground);
        return false;
    }
    if(t->with_purpose) {
        int old=qlcg_land_purpose(t->owner,t->local_x,t->local_z,build.faction->id);
        if(!qlcg_land_restore_purpose(t->owner,t->local_x,t->local_z,build.faction->id,t->purpose)) return false;
        t->purpose=old;
    }
    if (t->with_lot && t->owner!=build.world) build.world->territory_revision++;
    if (claims && t->with_claim) {
        bool owned=qlcg_district_owner(t->owner,t->local_x,t->local_z)==build.faction->id;
        if (owned!=t->claimed && !change_claim(t,t->claimed)) {
            if(t->with_lot) qlcg_lot_swap_entry(t->owner,t->local_x,t->local_z,&t->saved);
            if(t->ground) qlcg_chd_lot_swap(build.world,t->cx,t->cz,t->ground);
            return false;
        }
        t->claimed=owned;
    }
    return true;
}
static bool swap(BuildAction *a,bool claims,bool reverse) {
    int start=reverse?a->count-1:0,step=reverse?-1:1;
    for(int i=start;i>=0 && i<a->count;i+=step) if(!swap_tile(a->tiles+i,claims)) {
        while(i!=start) {i-=step;swap_tile(a->tiles+i,claims);}
        return false;
    }
    if(a->changes_roof) {
        MacroWorld *home=qlcg_lot_material_world(build.world);
        QlcgBuildingAppearance current=home->roof_finishes;
        home->roof_finishes=a->roof_finishes;
        a->roof_finishes=current;
        home->roof_finish_revision++;
    }
    if(a->changes_parcel) {
        QlcgParcel selection=build.parcel;int cx=build.cx,cz=build.cz;
        build.parcel=a->selection;build.cx=a->cx;build.cz=a->cz;
        a->selection=selection;a->cx=cx;a->cz=cz;
    }
    if(a->moves_road) {
        int head=build.road_head,price=build.road_price;
        build.road_head=a->road_head;build.road_price=a->road_price;
        a->road_head=head;a->road_price=price;
    }
    if(a->moves_flag) {
        BuildFlagMove previous=build.flag_move;
        build.flag_move=a->flag_move;a->flag_move=previous;
    }
    return true;
}
void build_discard(BuildAction *a,bool rollback) {
    if(rollback) swap(a,true,false);
    for(int i=0;i<a->count;i++) {
        BuildTile *t=a->tiles+i;
        if(t->saved) {free(t->saved->lot.parts);free(t->saved);}
        qlcg_chd_lot_dispose(t->ground);
    }
    free(a->tiles);*a=(BuildAction){0};
}
MacroWorld *build_material_owner(void) {
    QlcgCivTerritory t;
    if (!qlcg_civ_territory_at(build.world,build.flag_cx,build.flag_cz,&t) || t.faction!=build.faction) return NULL;
    return (MacroWorld *)t.owner;
}
bool build_flags_leader(void) {
    MacroWorld *home=build_material_owner();
    return home && build.faction && qlcg_civ_player_is_leader(home,build.faction);
}
static void save_purpose(BuildTile *tile) {
    if(!tile->with_purpose) {
        tile->purpose=qlcg_land_purpose(tile->owner,tile->local_x,tile->local_z,build.faction->id);
        tile->with_purpose=true;
    }
}
bool build_zone_locked(const QlcgCivTerritory *t) {
    if(t->type==QLCG_CENTER_CHUNK) return true;
    const QlcgLot *lot=qlcg_lot_local(t->owner,t->cx,t->cz);
    return lot?(lot->parcel_count || lot->type!=LOT_LAND):
        qlcg_civ_farm_chunk_type(t->owner,t->cx,t->cz)!=0;
}
bool build_change_purpose(int cx,int cz,int purpose) {
    QlcgCivTerritory t;
    if((unsigned)purpose>=LAND_PURPOSE_COUNT || !qlcg_civ_territory_at(build.world,cx,cz,&t) ||
       t.faction!=build.faction || build_zone_locked(&t)) return false;
    QlcgZone prior={t.cx,t.cz,t.faction->id,qlcg_land_purpose(t.owner,t.cx,t.cz,t.faction->id)};
    if(prior.purpose==purpose || !qlcg_civ_player_is_leader(t.owner,t.faction)) return false;
    BuildAction a={0};
    BuildTile *base=capture_tile(&baseline,cx,cz,false,false,false);
    BuildTile *tile=capture_tile(&a,cx,cz,false,false,false);
    bool ok=base && tile;
    if(ok) {
        save_purpose(base);save_purpose(tile);
        ok=qlcg_land_set_purpose((MacroWorld *)t.owner,t.faction,&prior,1,purpose);
    }
    if(!ok) {build_discard(&a,false);return false;}
    build_remember(a);return true;
}
bool build_change_claim(int cx,int cz,bool claimed) {
    BuildAction a={0};
    BuildTile *base=capture_tile(&baseline,cx,cz,true,false,true);
    if (!base) return false;
    if (!original_claims) {
        claim_home=base->owner;
        if (!qlcg_claims_copy_for_edit(claim_home,&original_claims)) return false;
    }
    BuildTile *t=capture_tile(&a,cx,cz,true,false,true);
    if (!t || t->owner!=claim_home || t->claimed==claimed) {build_discard(&a,false);return false;}
    if(!claimed) {
        const QlcgLot *lot=qlcg_lot_local(t->owner,t->local_x,t->local_z);
        for(unsigned i=0;lot && i<lot->parcel_count;i++) {
            QlcgParcel p=lot->parcels[i];
            if(p.x< -16 || p.z< -16 || p.x+p.width>16 || p.z+p.depth>16) {build_discard(&a,false);return false;}
        }
        save_purpose(base);save_purpose(t);
    }
    if (!change_claim(t,claimed)) {build_discard(&a,false);return false;}
    if (!claimed) {
        qlcg_land_restore_purpose(t->owner,t->local_x,t->local_z,build.faction->id,0);
        QlcgLotEntry *old=NULL;
        qlcg_lot_swap_entry(t->owner,t->local_x,t->local_z,&old);
        if (old) {free(old->lot.parts);free(old);}
    }
    build_remember(a);
    return true;
}

static BuildTile *capture_water(BuildAction *action,MacroWorld *owner,const QlcgWaterTarget *target) {
    for (int i=0;i<action->count;i++) {
        BuildTile *tile=action->tiles+i;
        if (tile->owner==owner && qlcg_water_same_key(&tile->water.key,&target->key)) return tile;
    }
    BuildTile *tile=new_tile(action);
    if (!tile) return NULL;
    *tile=(BuildTile){.owner=owner,.water=*target,.water_previous=qlcg_water_override(owner,target),
        .claimed=qlcg_water_owner(owner,target)==build.faction->id};
    return tile;
}

bool build_change_water(MacroWorld *owner,const QlcgWaterTarget *target,bool claimed) {
    if (!owner || owner!=build_material_owner()) return false;
    int id=build.faction->id;
    if (claimed?!qlcg_water_can_claim(owner,target,id):qlcg_water_owner(owner,target)!=id) return false;
    BuildAction action={0};
    if (!capture_water(&baseline,owner,target) || !capture_water(&action,owner,target) ||
        !qlcg_water_set(owner,target,claimed?id:QLCG_WATER_UNOWNED)) {
        build_discard(&action,false);
        return false;
    }
    build_remember(action);
    return true;
}
bool build_flag_target(int cx,int cz) {
    return build.flag_move.pending?cx==build.flag_move.cx && cz==build.flag_move.cz:cx==build.flag_cx && cz==build.flag_cz;
}
void build_plan_flag_move(int cx,int cz,float x,float z) {
    if(!qlcg_community_center_can_move(build.world,build.flag_cx,build.flag_cz,cx,cz,x,z)) return;
    build_stroke_end();
    QlcgCommunityCenter site;
    if(!qlcg_community_center_get(build.world,build.flag_cx,build.flag_cz,&site)) return;
    bool pending=cx!=build.flag_cx || cz!=build.flag_cz || fabsf(x-site.x)>.005f || fabsf(z-site.z)>.005f;
    BuildAction action={.moves_flag=true,.flag_move=build.flag_move};
    build.flag_move=(BuildFlagMove){pending,cx,cz,x,z};
    build.cx=cx;build.cz=cz;
    build_remember(action);
}
BuildQuote build_plan_quote(void) {
    BuildQuote quote={0};
    bool buy_land=build.world->opt.play_mode==PLAY_MODE_SURVIVAL;
    int64_t price=0;
    for (int i=0;i<baseline.count;i++) {
        const BuildTile *t=baseline.tiles+i;
        if (t->water.key.kind) {
            if (buy_land && !t->claimed && qlcg_water_override(t->owner,&t->water)==build.faction->id)
                quote.new_claims++;
            continue;
        }
        if (buy_land && t->with_claim && !t->claimed && qlcg_district_owner(t->owner,t->local_x,t->local_z)==build.faction->id)
            quote.new_claims++;
        if (!t->with_lot) continue;
        const QlcgLot *lot=qlcg_lot_local(t->owner,t->local_x,t->local_z);
        for (int j=0;lot && j<lot->count;j++) {
            const QlcgSettlementPart *p=lot->parts+j;
            if (p->planned) price+=qlcg_lot_part_price(p->model,p->scale);
        }
    }
    quote.work=price>INT_MAX?INT_MAX:(int)price;
    quote.cost=qlcg_civ_plan_cost(quote.work>INT_MAX-build.road_price?INT_MAX:quote.work+build.road_price,quote.new_claims);
    return quote;
}
bool game_build_swap_saved(void) {
    if(!baseline.count && !baseline.changes_roof) return true;
    if(!swap(&baseline,false,saved_view)) return false;
    saved_view=!saved_view;
    if (original_claims) {
        struct WorldClaims *current=claim_home->chunk_claims;
        for (int i=0;i<baseline.count;i++) {
            BuildTile *tile=baseline.tiles+i;
            if (!tile->with_claim) continue;
            int overlay=qlcg_district_owner(claim_home,tile->local_x,tile->local_z);
            claim_home->chunk_claims=original_claims;
            int original=qlcg_district_owner(claim_home,tile->local_x,tile->local_z);
            claim_home->chunk_claims=current;
            qlcg_district_transfer(claim_home,tile->local_x,tile->local_z,overlay,original);
        }
        claim_home->chunk_claims=original_claims;original_claims=current;
        claim_home->territory_revision++;
        if (claim_home!=build.world) build.world->territory_revision++;
    }
    return true;
}
static void release_baseline(void) {
    build_discard(&baseline,false);saved_view=false;
    qlcg_claims_dispose(original_claims);original_claims=NULL;claim_home=NULL;
}
bool build_session_revert(void) {
    if (!saved_view && !game_build_swap_saved()) return false;
    release_baseline();
    return true;
}
static bool apply_flag_move(void *context) {
    const BuildFlagMove *move=context;
    return qlcg_community_center_move(build.world,build.flag_cx,build.flag_cz,move->cx,move->cz,move->x,move->z);
}

bool build_session_accept(bool instant) {
    if (!game_build_editing() || saved_view || (instant && build.world->opt.play_mode!=PLAY_MODE_LEISURE)) return false;
    if(build.road_points>=2 && !build_road_finish()) return false;
    MacroWorld *home=build_material_owner();
    RoadNetwork *roads=NULL;int road_price=0;
    bool road_ok=!build.road_head || (home && build_road_prepare(home,&roads,&road_price));
    if(road_ok) build.road_price=road_price;
    build.quote=build_plan_quote();
    BuildFlagMove move=build.flag_move;
    bool movable=!move.pending || qlcg_community_center_can_move(build.world,build.flag_cx,build.flag_cz,move.cx,move.cz,move.x,move.z);
    bool convert=build.dialog==BUILD_DIALOG_CONVERT;
    bool authorized=true;
    for(int i=0;i<baseline.count && authorized;i++) {
        const BuildTile *t=baseline.tiles+i;
        if(t->with_purpose && t->purpose!=qlcg_land_purpose(t->owner,t->local_x,t->local_z,build.faction->id))
            authorized=qlcg_civ_player_is_leader(t->owner,build.faction);
    }
    build.block=home && movable && road_ok && authorized?CIV_BLOCK_NONE:CIV_BLOCK_FLAG;
    if (build.block==CIV_BLOCK_NONE) {
        if (!instant)
            build.block=qlcg_civ_economy_commit_plan(home,build.faction,
                build.quote.work>INT_MAX-road_price?INT_MAX:build.quote.work+road_price,build.quote.new_claims,
                convert,move.pending?apply_flag_move:NULL,&move);
        else if(road_price)
            build.block=qlcg_civ_economy_commit_plan(home,build.faction,road_price,0,convert,move.pending?apply_flag_move:NULL,&move);
        else if (move.pending && !apply_flag_move(&move)) build.block=CIV_BLOCK_FLAG;
    }
    if (build.block!=CIV_BLOCK_NONE) {
        if(instant) {build.quote.cost=qlcg_civ_plan_cost(road_price,0);build.quote.new_claims=0;}
        qlcg_road_dispose(roads);
        qlcg_civ_economy_snapshot(home,build.faction,&build.stock);
        if (!convert && (build.block==CIV_BLOCK_MATERIALS || build.block==CIV_BLOCK_FOOD) && home &&
            qlcg_civ_player_is_leader(home,build.faction) &&
            build.stock.population>=build.quote.cost.population && !build.stock.starvation_days &&
            (!build.quote.new_claims || build.stock.expansion_used+build.quote.new_claims<=build.stock.expansion_limit)) {
            int nm=build.quote.cost.materials>build.stock.materials?build.quote.cost.materials-build.stock.materials:0;
            int nf=build.quote.new_claims && build.quote.cost.food+build.stock.food_reserve>build.stock.food?
                build.quote.cost.food+build.stock.food_reserve-build.stock.food:0;
            if ((nm>0 || nf>0) && qlcg_civ_warehouse_can_cover(home,build.faction,nf,nm,0,true)) {
                build.convert_materials=nm;build.convert_food=nf;build.instant_conversion=instant;
                build.dialog=BUILD_DIALOG_CONVERT;return false;
            }
        }
        build.dialog=BUILD_DIALOG_SHORT;return false;
    }
    if(roads) qlcg_road_plan_install(home,roads);
    for (int i=0;i<baseline.count;i++) {
        BuildTile *t=baseline.tiles+i;
        if (t->with_claim) {
            bool claimed=qlcg_district_owner(t->owner,t->local_x,t->local_z)==build.faction->id;
            if (claimed!=t->claimed)
                qlcg_claims_apply_land(t->owner,t->local_x,t->local_z,build.faction->id,claimed);
        }
        if (t->with_lot) qlcg_lot_accept_plan(t->owner,t->local_x,t->local_z,instant);
    }
    if (baseline.count && home!=build.world) build.world->territory_revision++;
    release_baseline();build_forget();
    if(move.pending) {
        build.flag_cx=move.cx;build.flag_cz=move.cz;
        build.flag_move=(BuildFlagMove){0};
        qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
    }
    return true;
}
void build_forget(void) {
    build_discard(&stroke,false);build.painting=false;planning_changed=false;
    while(count) build_discard(history+--count,false);
    cursor=0;build_road_clear();
}
static void refresh(void) {
    qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
}
void build_plan_flush(void) {
    if(planning_changed) {planning_changed=false;refresh();}
}
static uint32_t current_work(const BuildTile *tile) {
    const QlcgLot *lot=qlcg_lot_at(build.world,tile->cx,tile->cz);
    return lot?lot->work_revision:0;
}
static void mark_work(BuildAction *a) {
    for (int i=0;i<a->count;i++) if (a->tiles[i].with_lot) a->tiles[i].work_revision=current_work(a->tiles+i);
}
QlcgParcel build_confirmation_parcel(void) {
    if(build_parcel_selected()) return build.parcel;
    for(int i=cursor-1;i>=0;i--) {
        QlcgParcel r=history[i].edited_parcel;
        if(!r.width) continue;
        int cx=(int)floor((r.x+r.width*.5)/32.),cz=(int)floor((r.z+r.depth*.5)/32.);
        QlcgParcel local=qlcg_parcel_local(r,cx,cz);
        QlcgParcel current=build_parcel_at(cx,cz,local.x+local.width*.5f,local.z+local.depth*.5f);
        if(qlcg_parcel_equal(current,r)) return current;
    }
    return (QlcgParcel){0};
}
static void push(BuildAction a) {
    mark_work(&a);
    while(count>cursor) build_discard(history+--count,false);
    if(count==32) {build_discard(history,false);memmove(history,history+1,31*sizeof(*history));count--;}
    history[count++]=a;cursor=count;
}

bool build_roof_finish(int material,QlcgSurfaceFinish finish,uint8_t depth) {
    MacroWorld *home=qlcg_lot_material_world(build.world);
    if(!home || saved_view) return false;
    BuildAction action={.changes_roof=true,.roof_finishes=home->roof_finishes};
    if(!qlcg_surface_assign_with_depth(&home->roof_finishes,material,finish,depth)) return false;
    if(!baseline.changes_roof) {baseline.changes_roof=true;baseline.roof_finishes=action.roof_finishes;}
    home->roof_finish_revision++;
    build_stroke_end();
    build_remember(action);
    return true;
}
void build_stroke_end(void) {
    if(stroke.count) push(stroke);
    stroke=(BuildAction){0};build.painting=false;
    build_plan_flush();
}
void build_remember(BuildAction a) {
    for(int i=0;build.parcel.width && i<a.count;i++) {
        const BuildTile *tile=&a.tiles[i];
        QlcgParcel cell={tile->cx*32,tile->cz*32,32,32};
        if((tile->with_lot || tile->ground) && qlcg_parcel_intersects(build.parcel,cell)) {
            a.edited_parcel=build.parcel;
            break;
        }
    }
    if(!build.painting) push(a);
    else {
        if(a.edited_parcel.width) stroke.edited_parcel=a.edited_parcel;
        int required=stroke.count+a.count;
        if(required>stroke.capacity) {
            int capacity=required*2;
            BuildTile *next=realloc(stroke.tiles,capacity*sizeof(*next));
            if(!next) {build_discard(&a,true);build_stroke_end();return;}
            stroke.tiles=next;stroke.capacity=capacity;
        }
        for(int i=0;i<a.count;i++) {
            BuildTile *t=a.tiles+i;
            int j=0;
            while (j<stroke.count) {
                const BuildTile *previous=stroke.tiles+j;
                if (t->water.key.kind?previous->owner==t->owner && qlcg_water_same_key(&previous->water.key,&t->water.key):
                    !previous->water.key.kind && previous->cx==t->cx && previous->cz==t->cz) break;
                j++;
            }
            if(j==stroke.count) {stroke.tiles[stroke.count++]=*t;*t=(BuildTile){0};}
        }
        build_discard(&a,false);
    }
    if(build.plan_drag) planning_changed=true;
    else refresh();
}
void build_history(bool redo) {
    build_plan_cancel();build_stroke_end();
    if(!build.mode && build.plan==PLAN_PARCEL) build.area_drag=false;
    if(redo?cursor==count:cursor==0) return;
    BuildAction *a=history+(redo?cursor:cursor-1);
    for (int i=0;i<a->count;i++) if (a->tiles[i].with_lot && a->tiles[i].work_revision!=current_work(a->tiles+i)) {
        snprintf(build.message,sizeof(build.message),"%s",tr("build.workAdvanced"));
        return;
    }
    if(!swap(a,true,false)) return;
    mark_work(a);
    cursor+=redo?1:-1;
    if(a->moves_road) build_road_refresh();
    build_road_cancel_pointer();
    build.road_points=build.road_redo_points=0;
    build.surface.sources=0;build.energy_cached=false;
    build.moving=-1;build.moving_plant=false;build.has_start=false;
    if(build.parcel.width && !build_parcel_selected()) build.parcel=build_parcel_at(build.cx,build.cz,0,0);
    if(build.mode && (!build_lot() || build_lot()->type!=LOT_CUSTOM || build.parcel.type!=LOT_CUSTOM)) build_mode(BUILD_MACRO);
    refresh();
    snprintf(build.message,sizeof(build.message),"%s",redo?"已重做":"已撤销");
}
