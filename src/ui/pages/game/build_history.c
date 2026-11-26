#include "build_internal.h"
#include "systems/world/world_town.h"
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
static bool saved_view;

static BuildTile *capture_tile(BuildAction *a,int cx,int cz,bool lot,bool ground,bool claim) {
    double x=(cx+.5)*CHUNK_SIZE,z=(cz+.5)*CHUNK_SIZE;
    MacroWorld *owner=qlcg_infinite_resolve(build.world,x,z,&x,&z);
    int lx=(int)floor(x/CHUNK_SIZE),lz=(int)floor(z/CHUNK_SIZE);
    if(!owner || !qlcg_claims_canonical(owner,&lx,lz)) return NULL;
    int i=0;
    while(i<a->count && (a->tiles[i].owner!=owner || a->tiles[i].local_x!=lx || a->tiles[i].local_z!=lz)) i++;
    if(i==a->count) {
        if(i==a->capacity) {
            int cap=a->capacity?a->capacity*2:2;
            BuildTile *tiles=realloc(a->tiles,cap*sizeof(*tiles));
            if(!tiles) return NULL;
            a->tiles=tiles;a->capacity=cap;
        }
        a->tiles[a->count++]=(BuildTile){.cx=cx,.cz=cz,.owner=owner,.local_x=lx,.local_z=lz};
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
    if(t->ground && !qlcg_chd_lot_swap(build.world,t->cx,t->cz,t->ground)) return false;
    if(t->with_lot && !qlcg_lot_swap_entry(t->owner,t->local_x,t->local_z,&t->saved)) {
        if(t->ground) qlcg_chd_lot_swap(build.world,t->cx,t->cz,t->ground);
        return false;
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
    if (!change_claim(t,claimed)) {build_discard(&a,false);return false;}
    if (!claimed) {
        QlcgLotEntry *old=NULL;
        qlcg_lot_swap_entry(t->owner,t->local_x,t->local_z,&old);
        if (old) {free(old->lot.parts);free(old);}
    }
    build_remember(a);
    return true;
}
bool build_flag_target(int cx,int cz) {
    return build.flag_move.pending?cx==build.flag_move.cx && cz==build.flag_move.cz:cx==build.flag_cx && cz==build.flag_cz;
}
void build_plan_flag_move(int cx,int cz,float x,float z) {
    if(!qlcg_flag_site_can_move(build.world,build.flag_cx,build.flag_cz,cx,cz,x,z)) return;
    build_stroke_end();
    QlcgFlagSite site;
    if(!qlcg_flag_site_get(build.world,build.flag_cx,build.flag_cz,&site)) return;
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
    quote.cost=qlcg_civ_plan_cost(quote.work,quote.new_claims);
    return quote;
}
bool game_build_swap_saved(void) {
    if(!baseline.count) return true;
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
    return qlcg_flag_site_move(build.world,build.flag_cx,build.flag_cz,move->cx,move->cz,move->x,move->z);
}

bool build_session_accept(bool instant) {
    if (!game_build_editing() || saved_view || (instant && build.world->opt.play_mode!=PLAY_MODE_LEISURE)) return false;
    MacroWorld *home=build_material_owner();
    build.quote=build_plan_quote();
    BuildFlagMove move=build.flag_move;
    bool movable=!move.pending || qlcg_flag_site_can_move(build.world,build.flag_cx,build.flag_cz,move.cx,move.cz,move.x,move.z);
    bool convert=build.dialog==BUILD_DIALOG_CONVERT;
    build.block=home && movable?CIV_BLOCK_NONE:CIV_BLOCK_FLAG;
    if (build.block==CIV_BLOCK_NONE) {
        if (!instant)
            build.block=qlcg_civ_economy_commit_plan(home,build.faction,build.quote.work,build.quote.new_claims,
                convert,move.pending?apply_flag_move:NULL,&move);
        else if (move.pending && !apply_flag_move(&move)) build.block=CIV_BLOCK_FLAG;
    }
    if (build.block!=CIV_BLOCK_NONE) {
        qlcg_civ_economy_snapshot(home,build.faction,&build.stock);
        if (!convert && (build.block==CIV_BLOCK_MATERIALS || build.block==CIV_BLOCK_FOOD) && home &&
            qlcg_civ_player_is_leader(home,build.faction) &&
            build.stock.population>=build.quote.cost.population && !build.stock.starvation_days &&
            (!build.quote.new_claims || build.stock.expansion_used+build.quote.new_claims<=build.stock.expansion_limit)) {
            int nm=build.quote.cost.materials>build.stock.materials?build.quote.cost.materials-build.stock.materials:0;
            int nf=build.quote.new_claims && build.quote.cost.food+build.stock.food_reserve>build.stock.food?
                build.quote.cost.food+build.stock.food_reserve-build.stock.food:0;
            if ((nm>0 || nf>0) && qlcg_civ_warehouse_can_cover(home,build.faction,nf,nm,0,true)) {
                build.convert_materials=nm;build.convert_food=nf;
                build.dialog=BUILD_DIALOG_CONVERT;return false;
            }
        }
        build.dialog=BUILD_DIALOG_SHORT;return false;
    }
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
    if(move.pending) qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
    return true;
}
void build_forget(void) {
    build_discard(&stroke,false);build.painting=false;
    while(count) build_discard(history+--count,false);
    cursor=0;
}
static void refresh(void) {
    qlcg_region_stream_sync_changed(build.region,build.region->climate_season,&g_app.settings);
}
static uint32_t current_work(const BuildTile *tile) {
    const QlcgLot *lot=qlcg_lot_at(build.world,tile->cx,tile->cz);
    return lot?lot->work_revision:0;
}
static void mark_work(BuildAction *a) {
    for (int i=0;i<a->count;i++) if (a->tiles[i].with_lot) a->tiles[i].work_revision=current_work(a->tiles+i);
}
static void push(BuildAction a) {
    mark_work(&a);
    while(count>cursor) build_discard(history+--count,false);
    if(count==32) {build_discard(history,false);memmove(history,history+1,31*sizeof(*history));count--;}
    history[count++]=a;cursor=count;
}
void build_stroke_end(void) {
    if(stroke.count) push(stroke);
    stroke=(BuildAction){0};build.painting=false;
}
void build_remember(BuildAction a) {
    if(!build.painting) push(a);
    else {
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
            while(j<stroke.count && (stroke.tiles[j].cx!=t->cx || stroke.tiles[j].cz!=t->cz)) j++;
            if(j==stroke.count) {stroke.tiles[stroke.count++]=*t;*t=(BuildTile){0};}
        }
        build_discard(&a,false);
    }
    refresh();
}
void build_history(bool redo) {
    build_stroke_end();
    if(redo?cursor==count:cursor==0) return;
    BuildAction *a=history+(redo?cursor:cursor-1);
    for (int i=0;i<a->count;i++) if (a->tiles[i].with_lot && a->tiles[i].work_revision!=current_work(a->tiles+i)) {
        snprintf(build.message,sizeof(build.message),"%s",tr("build.workAdvanced"));
        return;
    }
    if(!swap(a,true,false)) return;
    mark_work(a);
    cursor+=redo?1:-1;
    build.moving=-1;build.moving_plant=false;build.has_start=false;
    if(build.mode && (!build_lot() || build_lot()->type!=LOT_CUSTOM)) build_mode(BUILD_MACRO);
    refresh();
    snprintf(build.message,sizeof(build.message),"%s",redo?"已重做":"已撤销");
}
