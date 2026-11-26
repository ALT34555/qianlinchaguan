#include "build_internal.h"
#include "app/app_doll_control.h"
#include "systems/world/world_infinite.h"
#include "ui/ui_sprite.h"
#include "systems/world/model/plant_material.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

BuildEditor build;
const QlcgLot *build_lot(void) {return qlcg_lot_at(build.world,build.cx,build.cz);}
bool game_build_open(void) {return build.region && build.world==g_app.world && g_app.screen==SCREEN_IN_GAME;}
bool game_build_editing(void) {return game_build_open() && build.flag_page==FLAG_EDIT;}
bool game_build_stores_open(void) {return game_build_open() && build.flag_page==FLAG_STORES;}
bool game_build_pointer_down(UiContext *ui) {return flag_warehouse_pointer_down(ui);}
void game_build_pointer_cancel(void) {flag_warehouse_pointer_cancel();}
bool game_build_warehouse_dragging(void) {return flag_warehouse_dragging();}
bool build_contains(int cx,int cz) {
    const QlcgLot *lot=build_lot();
    if(!lot || lot->type!=LOT_CUSTOM) return false;
    int dx=cx-build.cx+lot->offset_x,dz=cz-build.cz+lot->offset_z;
    if(dx<0 || dz<0 || dx>lot->extra_x || dz>lot->extra_z) return false;
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t) || t.faction!=build.faction) return false;
    const QlcgLot *cell=qlcg_lot_local(t.owner,t.cx,t.cz);
    return cell && cell->type==LOT_CUSTOM && cell->offset_x==dx && cell->offset_z==dz &&
           cell->extra_x==lot->extra_x && cell->extra_z==lot->extra_z;
}
static bool can_enter(void) {
    return g_app.screen==SCREEN_IN_GAME && g_app.view_mode==VIEW_MODE_TERRAIN && g_app.world && g_app.region &&
        g_app.world->opt.artificial_enabled && app_doll_controlled(NULL) &&
        !g_app.esc_paused && !g_app.chat_open && !game_inventory_modal() && !g_app.settings_in_drawer &&
        !g_app.touch_layout_edit && !game_doll_panel_open() && !settings_confirm_active() &&
        g_app.terrain.eng_tool==ENG_TOOL_NONE && (!g_app.terrain.external_camera || g_app.terrain.camera_reticle_visible);
}
static bool can_edit(const QlcgCivTerritory *t) {
    if (t->faction->is_player) return true;
    TerrainDollRef ref;MacroWorld *owner=NULL;int faction=-1;
    return app_doll_controlled(&ref) && app_doll_lookup(ref,&owner,&faction) && owner==t->owner &&
           faction==t->faction->id && qlcg_civ_player_is_leader(owner,t->faction);
}
static const TerritoryFaction *flag_owner(float wx,float wz) {
    QlcgCivTerritory flag;
    if (!qlcg_civ_territory_at(g_app.world,(int)floorf(wx/32),(int)floorf(wz/32),&flag) ||
        flag.type!=QLCG_FLAG_CHUNK || !can_edit(&flag)) return NULL;
    return flag.faction;
}
MacroWorld *build_flag_home(void) {
    if(!game_build_open() || build.region!=g_app.region || !can_enter()) return NULL;
    float x=(build.flag_cx+.5f)*CHUNK_SIZE,z=(build.flag_cz+.5f)*CHUNK_SIZE;
    const TerritoryFaction *f=flag_owner(x,z);
    if(!f || f!=build.faction || strcmp(f->uid,build.flag_uid)) return NULL;
    double lx,lz;
    return qlcg_infinite_resolve(build.world,x,z,&lx,&lz);
}
static bool prompted(void) {
    AimProbeResult *aim=&g_app.terrain.aim;
    return can_enter() && aim->kind==AIM_HIT_FLAG && aim->dist_m<=QLCG_FLAG_INTERACT_REACH && flag_owner(aim->wx,aim->wz);
}
static UiRect prompt_rect(UiContext *ui) {
    float w=fminf(164*ui->met.size,ui->win_w*.7f),h=38*ui->met.size;
    float x=g_app.terrain.external_camera?g_app.terrain.camera_reticle[0]:.5f;
    float y=g_app.terrain.external_camera?g_app.terrain.camera_reticle[1]:.5f;
    return (UiRect){qlcg_clampf(x*ui->win_w-w*.5f,0,ui->win_w-w),fminf(ui->win_h-h,y*ui->win_h+24*ui->met.size),w,h};
}
bool game_build_prompt_over(UiContext *ui) {
    if(!g_app.settings.touch_controls || !prompted()) return false;
    UiRect r=prompt_rect(ui);return ui_pointer_in_rect(ui,r.x,r.y,r.w,r.h);
}
void game_build_prompt(UiContext *ui) {
    if(!prompted()) return;
    UiRect r=prompt_rect(ui);
    if(g_app.settings.touch_controls) {
        if(ui_button(ui,r.x,r.y,r.w,r.h,tr("flag.actions"),true,false)) {
            game_build_interact();ui_pointer_consume(ui);
        }
        const SpriteDef *sprite=ui_sprite_by_name("btn-interact");
        if(sprite) ui_sprite_icon4(ui,sprite,r.x+4,r.y+4,r.h-8,tk_of(ui,QL_SURFACE),tk_of(ui,QL_PRIMARY_UI),tk_of(ui,QL_ACCENT_UI));
    } else {
        const QlBind *bind=&g_app.settings.binds[ACT_INTERACT];
        char key[64], hint[128];
        qlcg_bind_key_label(bind->key,bind->mods,key,sizeof(key));
        snprintf(hint,sizeof(hint),"[%s] %s",key,tr("flag.actions"));
        ui_draw_rect(ui,r.x,r.y,r.w,r.h,with_alpha(ui->pal.bg_card,.94f));
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,14*ui->met.scale,true,r.x+4*ui->met.size,r.y+r.h*.21f,
            r.w-8*ui->met.size,1,hint,ui->pal.text_main);
    }
}
static bool open_editor(const TerritoryFaction *f,int cx,int cz,int flag_x,int flag_z,bool remote) {
    RegionData *region=g_app.region;
    float x=(cx+.5f)*CHUNK_SIZE,z=(cz+.5f)*CHUNK_SIZE;
    if (!remote) {
        qlcg_region_stream_require(region,x-region->center_x,z-region->center_z);
        if (!qlcg_region_chunk_at(region,x-region->center_x,z-region->center_z,NULL,NULL)) return false;
    }
    if (g_app.inventory_ui.quick) game_inventory_quick_toggle();
    build=(BuildEditor){.world=g_app.world,.region=region,.faction=f,.cx=cx,.cz=cz,.flag_cx=flag_x,.flag_cz=flag_z,.from_atlas=remote,
        .flag_page=remote?FLAG_EDIT:FLAG_ACTIONS,.flag_choice=0,
        .fx=x,.fz=z,.pitch=-.96f,.yaw=.32f,.distance=90,.grid=true,
        .lot_type=LOT_CUSTOM,.action=B_SELECT,.moving=-1,.width=1,.depth=1,.brush=4,.strength=.75f,.season=-1,
        .seed=g_app.world->opt.seed,.entered_ms=qlcg_time_ms(),.last_x=g_app.ui.mouse_x,.last_y=g_app.ui.mouse_y};
    memcpy(build.flag_uid,f->uid,sizeof(build.flag_uid));
    app_key_track_clear();ui_touch_reset(&g_app.touch);app_set_mouse_lock(false);
    return true;
}
bool game_build_interact(void) {
    TerrainToolHit hit;
    if (game_build_open() || !can_enter() ||
        !qlcg_terrain_tool_target(&g_app.terrain,g_app.region,g_app.world,QLCG_FLAG_INTERACT_REACH,&hit) || hit.kind!=AIM_HIT_FLAG) return false;
    const TerritoryFaction *f=flag_owner(hit.wx,hit.wz);
    int cx=(int)floorf(hit.wx/32),cz=(int)floorf(hit.wz/32);
    return f && open_editor(f,cx,cz,cx,cz,false);
}
bool game_build_remote(int cx,int cz) {
    QlcgCivTerritory t;
    if (game_build_open() || !g_app.region || !app_doll_controlled(NULL) || g_app.view_mode!=VIEW_MODE_ATLAS ||
        !qlcg_civ_territory_at(g_app.world,cx,cz,&t) || !can_edit(&t)) return false;
    app_toggle_world_view();
    if (!can_enter()) {g_app.view_mode=VIEW_MODE_ATLAS;return false;}
    qlcg_lot_models_init();
    return open_editor(t.faction,cx,cz,cx+(t.faction->cx-t.cx),cz+(t.faction->cz-t.cz),true);
}
void game_build_close(void) {
    if(!build.region || !build_session_revert()) return;
    flag_warehouse_pointer_cancel();
    build_forget();
    build_preview_release();
    if (build.from_atlas) g_app.view_mode=VIEW_MODE_ATLAS;
    if (build.region==g_app.region)
        qlcg_region_stream_require(build.region,g_app.terrain.x,g_app.terrain.z);
    build=(BuildEditor){0};
    g_app.terrain.probe_cache.valid=false;app_key_track_clear();
}
void build_mode(int mode) {
    build_stroke_end();
    if(mode && (!build_lot() || build_lot()->type!=LOT_CUSTOM)) {
        snprintf(build.message,sizeof(build.message),"先选择己方区块，再点“编辑此用地”");return;
    }
    bool changed_layer=(!mode)!=(!build.mode);
    build.copy_scale=1;build.mode=mode;build.action=mode?B_PLACE:B_SELECT;build.moving=-1;build.moving_plant=false;build.has_start=false;build.page=build.filter=0;
    build.manual_yaw=false;build.area_drag=false;build.styles=false;build.message[0]=0;
    if(changed_layer) {
        build.entered_ms=0;
        build.fx=(build.cx+.5f)*32;build.fz=(build.cz+.5f)*32;
        const QlcgLot *lot=build_lot();
        if(mode && lot) {
            build.fx+=(lot->extra_x*.5f-lot->offset_x)*32;
            build.fz+=(lot->extra_z*.5f-lot->offset_z)*32;
        }
        build.distance=mode?39*(1+fmaxf(lot->extra_x,lot->extra_z)):90;build.pitch=-.96f;build.view=0;
    }
    if(mode==BUILD_BUY) build.model=LOT_TEA;
    if(mode==BUILD_HOUSE) for(int ordinal=0;;ordinal++) {
        int i=qlcg_lot_style_unit(build.pack,ordinal);
        if(i<0) break;
        const QlcgBuildingModel *model=qlcg_lot_model(i);
        if(model&&model->kind==QLCG_BUILDING_ROOM) {build.model=i;break;}
    }
}
void build_back(void) {
    build_stroke_end();
    if(build.styles) {build.styles=false;return;}
    if(build.moving>=0 || build.moving_plant || build.has_start || build.area_drag) {build.moving=-1;build.moving_plant=false;build.has_start=false;build.area_drag=false;}
    else if(build.mode) build_mode(BUILD_MACRO);
    else build_dialog_open(BUILD_DIALOG_CANCEL);
}
void build_rotate(void) {
    float step=build.mode==BUILD_BUY?(qlcg_platform_key_down(QL_KEY_MENU)?1:45):90;
    build.angle=fmodf(build.angle+step,360);build.manual_yaw=true;
}
void game_build_key(unsigned key,bool repeat) {
    if(build.flag_page!=FLAG_EDIT) {if(!repeat) flag_actions_key(key);return;}
    if(build.dialog) {
        if (!repeat && key==QL_KEY_ESCAPE) build.dialog=BUILD_DIALOG_NONE;
        else if (!repeat && key==QL_KEY_RETURN) build_dialog_accept(false);
        return;
    }
    if(key==QL_KEY_ESCAPE && !repeat) {build_back();return;}
    bool ctrl=qlcg_platform_key_down(QL_KEY_CONTROL);
    if(!repeat && ctrl && (key=='Z'||key=='Y')) {build_history(key=='Y');return;}
    if(!repeat && key=='R') build_rotate();
    if(!repeat && key=='G') build.grid=!build.grid;
    if(build.mode && !repeat && (key=='V'||key=='X'||key=='K'||key==QL_KEY_DELETE)) {
        build_stroke_end();
        build.action=key=='V'?B_MOVE:key=='K'?B_COPY:B_REMOVE;build.moving=-1;build.moving_plant=false;build.has_start=false;
    }
}
bool build_candidate(int cx,int cz) {
    QlcgCivTerritory t;
    if(qlcg_civ_territory_at(build.world,cx,cz,&t)) return false;
    double lx,lz;
    MacroWorld *w=qlcg_infinite_resolve(build.world,(cx+.5)*32,(cz+.5)*32,&lx,&lz);
    if(!w) return false;
    for(int i=0;i<4;i++)
        if(qlcg_civ_territory_at(build.world,cx+qlcg_claim_directions[i][0],cz+qlcg_claim_directions[i][1],&t) &&
           t.owner==w && t.faction==build.faction) return qlcg_claims_land(w,(int)floor(lx/32),(int)floor(lz/32));
    return false;
}
static bool plan_lot(int cx,int cz,QlcgLot *next) {
    BuildAction action={0};
    bool reset_ground=next->type==LOT_LAND;
    if(!build_capture(&action,cx,cz,true,reset_ground) || !qlcg_lot_commit(build.world,cx,cz,next)) {
        build_discard(&action,false);
        return false;
    }
    build.message[0]=0;
    if(reset_ground) qlcg_chd_lot_reset(build.world,cx,cz);
    build_remember(action);
    return true;
}
static bool plan_preset(int cx,int cz,int pack,uint32_t seed,int turn) {
    QlcgLot next={0};
    if(!qlcg_lot_preset(&next,pack,seed,turn)) return false;
    for(int i=0;i<next.count;i++) next.parts[i].planned=true;
    bool ok=plan_lot(cx,cz,&next);
    free(next.parts);
    return ok;
}
int build_tent_upgrade_target(void) {
    const QlcgLot *lot=build_lot();
    if(!lot || lot->type!=LOT_PRESET) return -1;
    int target=qlcg_lot_tent_upgrade(lot->pack);
    for(int i=0;target>=0 && i<lot->count;i++)
        if(lot->parts[i].work_left || lot->parts[i].planned) return -1;
    return target;
}
void build_upgrade_tent(void) {
    QlcgCivTerritory territory;
    if(!qlcg_civ_territory_at(build.world,build.cx,build.cz,&territory) || territory.faction!=build.faction) return;
    int pack=build_tent_upgrade_target();
    if(pack<0) return;
    const QlcgLot *lot=build_lot();
    if(plan_preset(build.cx,build.cz,pack,lot->seed,lot->turn)) build.action=B_SELECT;
}
static void macro_click(int cx,int cz,bool twice) {
    QlcgCivTerritory t;
    if(!qlcg_civ_territory_at(build.world,cx,cz,&t)) {
        if(build.action!=B_EXPAND || !build_candidate(cx,cz)) return;
        if(build_change_claim(cx,cz,true)) {build.cx=cx;build.cz=cz;}
        return;
    }
    if(t.faction!=build.faction) return;
    build.cx=cx;build.cz=cz;
    const QlcgLot *old=build_lot();
    if(t.type==QLCG_FLAG_CHUNK || build_flag_target(cx,cz)) return;
    if(twice && old && old->type==LOT_CUSTOM) {build_mode(BUILD_HOUSE);return;}
    if((build.action==B_RELEASE || (build.action==B_PLACE && build.lot_type!=LOT_CUSTOM)) &&
       old && (old->extra_x || old->extra_z)) {
        snprintf(build.message,sizeof(build.message),"先将此用地调整为 1×1，即可分别规划各区块");return;
    }
    if(build.action==B_RELEASE) {
        if(t.type==QLCG_FLAG_CHUNK) return;
        build_change_claim(cx,cz,false);return;
    }
    if(build.action!=B_PLACE) {
        build.width=old?old->extra_x+1:1;build.depth=old?old->extra_z+1:1;
        return;
    }
    if(build.lot_type==LOT_CUSTOM) {build_resize(cx,cz,build.width,build.depth);return;}
    if(build.lot_type==LOT_PRESET && old && old->type==LOT_PRESET && old->pack==build.pack &&
       old->seed==build.seed && old->turn==(int)(build.angle/90)%4) {build.message[0]=0;return;}
    QlcgLot next={.type=build.lot_type,.turn=(int)(build.angle/90)%4};
    if(next.type==LOT_PRESET) {
        plan_preset(cx,cz,build.pack,build.seed,next.turn);
        return;
    } else if(next.type>=9010) {
        const QlcgCropType *crop=build.crop>=0?qlcg_crop_type_at(build.crop):NULL;
        const char *id=crop?crop->id:build.crop<0?qlcg_plant_species_id(-1-build.crop):NULL;
        if(!id) return;
        snprintf(next.crop,sizeof(next.crop),"%s",id);
    }
    plan_lot(cx,cz,&next);
}
static RegionData *selected_chunk(void) {
    return qlcg_region_chunk_at(build.region,(build.cx-build.region->center_cx)*32.f,(build.cz-build.region->center_cz)*32.f,NULL,NULL);
}
static bool neighbors_clear(int cx,int cz,const QlcgSettlementPart *p) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot || (!lot->extra_x && !lot->extra_z)) return true;
    for(int z=-1;z<=1;z++) for(int x=-1;x<=1;x++) {
        if((!x && !z) || !build_contains(cx+x,cz+z)) continue;
        QlcgSettlementPart local=*p;local.x-=x*32;local.z-=z*32;
        int ignore=cx+x==build.move_cx && cz+z==build.move_cz?build.moving:-1;
        if(qlcg_lot_overlaps(qlcg_lot_at(build.world,cx+x,cz+z),&local,ignore)) return false;
    }
    return true;
}
static bool ground_allows(const RegionData *chunk,const QlcgSettlementPart *p) {
    if(!chunk || !neighbors_clear(chunk->center_cx,chunk->center_cz,p)) return false;
    if(chunk->flag_count) {
        QlcgLot one={.parts=(QlcgSettlementPart *)p,.count=1};
        if(qlcg_lot_pick(&one,chunk->flags[0].x,chunk->flags[0].z,.85f)>=0) return false;
    }
    /* 平台与台阶可跨越池塘 */
    if(p->model==LOT_DECK || p->model==LOT_STEPS) return true;
    return qlcg_region_water_at(chunk,p->x,p->z)<=qlcg_region_height_at(chunk,p->x,p->z)+.45f;
}
bool build_line_tool(void) {
    return build.mode && build.action==B_PLACE &&
        ((build.mode==BUILD_TERRAIN && !build.prop && build.brush_tool==LOT_RECT) ||
         (build.mode!=BUILD_TERRAIN && qlcg_lot_is_wall(build.model)));
}
void build_remove_area(int cx,int cz,float x,float z) {
    float ax=build.start_x,az=build.start_z;
    float bx=x+(cx-build.start_cx)*32,bz=z+(cz-build.start_cz)*32;
    BuildAction a={0};
    int dx=cx-build.start_cx,dz=cz-build.start_cz;
    for(int j=(dz<0?dz:0);j<=(dz>0?dz:0);j++) for(int i=(dx<0?dx:0);i<=(dx>0?dx:0);i++) {
        int xx=build.start_cx+i,zz=build.start_cz+j;
        if(!build_contains(xx,zz)) continue;
        const QlcgLot *lot=qlcg_lot_at(build.world,xx,zz);
        QlcgLot next;
        if(!qlcg_lot_copy(&next,lot)) {build_discard(&a,true);return;}
        for(int k=next.count-1;k>=0;k--) {
            float px=next.parts[k].x+i*32,pz=next.parts[k].z+j*32;
            if(px>=fminf(ax,bx) && px<=fmaxf(ax,bx) && pz>=fminf(az,bz) && pz<=fmaxf(az,bz)) qlcg_lot_remove(&next,k);
        }
        bool ok=next.count==lot->count || (build_capture(&a,xx,zz,true,false) && qlcg_lot_commit(build.world,xx,zz,&next));
        free(next.parts);
        if(!ok) {build_discard(&a,true);return;}
    }
    if(a.count) build_remember(a);else build_discard(&a,false);
}
int build_wall_steps(int cx,int cz,float x,float z,float *step_x,float *step_z) {
    float dx=roundf(x/2)*2+(cx-build.start_cx)*32-build.start_x;
    float dz=roundf(z/2)*2+(cz-build.start_cz)*32-build.start_z;
    bool along_x=fabsf(dx)>=fabsf(dz);
    *step_x=along_x?copysignf(2,dx):0;
    *step_z=along_x?0:copysignf(2,dz);
    return (int)(fabsf(along_x?dx:dz)/2);
}
static void build_wall_line(int cx,int cz,float x,float z) {
    float step_x,step_z;
    int n=build_wall_steps(cx,cz,x,z,&step_x,&step_z);
    BuildAction a={0};
    if(!n) return;
    for(int i=0;i<n;i++) {
        float px=build.start_x+(i+.5f)*step_x,pz=build.start_z+(i+.5f)*step_z;
        int ox=(int)floorf((px+16)/32),oz=(int)floorf((pz+16)/32);
        int xx=build.start_cx+ox,zz=build.start_cz+oz;
        QlcgSettlementPart part={.model=build.model,.parent=-1,.scale=1,.yaw=step_x?0:1.5707963f,.x=px-ox*32,.z=pz-oz*32};
        part.planned=true;
        QlcgLot next={0};
        bool ok=build_contains(xx,zz) && ground_allows(build_chunk(xx,zz),&part) && build_capture(&a,xx,zz,true,false) &&
            qlcg_lot_copy(&next,qlcg_lot_at(build.world,xx,zz)) && qlcg_lot_put(&next,part,-1) && qlcg_lot_commit(build.world,xx,zz,&next);
        free(next.parts);
        if(!ok) {build_discard(&a,true);snprintf(build.message,sizeof(build.message),"围墙与已有物件或用地边界相交");return;}
    }
    build_remember(a);build.message[0]=0;
}
bool build_preview(int cx,int cz,float x,float z,QlcgSettlementPart *out) {
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if(!lot) return false;
    const QlcgLot *src=build.moving>=0?qlcg_lot_at(build.world,build.move_cx,build.move_cz):NULL;
    QlcgSettlementPart p=src && build.moving<src->count?src->parts[build.moving]:
        (QlcgSettlementPart){.model=build.model,.slot=-1,.parent=-1,.scale=build.copy_scale>0?build.copy_scale:1};
    const QlcgBuildingModel *m=qlcg_lot_model(p.model);
    if(!m) return false;
    bool furniture=build.mode==BUILD_BUY || p.model>=LOT_TEA;
    float step=furniture?.5f:2;
    if(qlcg_platform_key_down(QL_KEY_MENU)) step=.01f;
    else if(!furniture && m->kind!=QLCG_BUILDING_DOOR) {
        step=p.scale>1 || m->plot_size[0]>12 || m->plot_size[2]>12?16:8;x-=step*.5f;z-=step*.5f;
    }
    p.x=roundf(x/step)*step;p.z=roundf(z/step)*step;
    if(step>=8) {p.x+=step*.5f;p.z+=step*.5f;}
    if(!furniture && m->kind!=QLCG_BUILDING_DOOR) {
        p.slot=qlcg_clampi((int)floorf((p.z+16)/8),0,3)*4+qlcg_clampi((int)floorf((p.x+16)/8),0,3);
        if(m->kind==QLCG_BUILDING_ROOM && (build.moving<0 || build.foundation))
            p.flags=build.foundation?QLCG_PART_FLAT:QLCG_PART_SLOPE;
    }
    p.yaw=build.angle*.01745329252f;p.parent=-1;
    if(!build.manual_yaw && m->kind==QLCG_BUILDING_ROOM) {
        float near=12;
        for(int i=0;i<lot->count;i++) if(qlcg_lot_model(lot->parts[i].model)->kind==QLCG_BUILDING_YARD) {
            float dx=lot->parts[i].x-p.x,dz=lot->parts[i].z-p.z,d=hypotf(dx,dz);
            if(d<near) {near=d;p.yaw=roundf(atan2f(-dx,dz)/1.5707963f)*1.5707963f;}
        }
    }
    bool mounted=m->kind!=QLCG_BUILDING_DOOR || qlcg_lot_door(lot,&p);
    *out=p;
    return mounted && qlcg_lot_placeable(lot,&p,cx==build.move_cx && cz==build.move_cz?build.moving:-1) && ground_allows(build_chunk(cx,cz),&p);
}
/* 跨格构件及其门归属同一区块。 */
void build_target_cell(int *cx,int *cz,float *x,float *z) {
    if(!build.mode || build.mode==BUILD_TERRAIN || !build_contains(*cx,*cz) || build.moving_plant) return;
    const QlcgLot *current=qlcg_lot_at(build.world,*cx,*cz);
    if(!current->extra_x && !current->extra_z) return;
    bool select=build.moving<0 && (build.action==B_MOVE || build.action==B_REMOVE || build.action==B_COPY);
    if(select && qlcg_lot_pick(current,*x,*z,0)>=0) return;
    const QlcgBuildingModel *model=qlcg_lot_model(build.model);
    bool mount=build.mode==BUILD_HOUSE && (build.action==B_PLACE || build.moving>=0) && model && model->kind==QLCG_BUILDING_DOOR;
    if(!select && !mount) return;
    int best_x=0,best_z=0;
    float best=INFINITY;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) {
        const QlcgLot *lot=qlcg_lot_neighbor(build.world,current,*cx,*cz,i,j);
        if(!lot || !lot->count) continue;
        float px=*x-i*32,pz=*z-j*32;
        if(select) {
            if(qlcg_lot_pick(lot,px,pz,0)>=0) {best_x=i;best_z=j;best=0;}
        } else {
            QlcgSettlementPart door={.model=build.model,.x=px,.z=pz};
            if(!qlcg_lot_door(lot,&door)) continue;
            float d=hypotf(door.x-px,door.z-pz);
            if(d<best) {best=d;best_x=i;best_z=j;}
        }
    }
    *cx+=best_x;*cz+=best_z;*x-=best_x*32;*z-=best_z*32;
}
bool build_make_template(QlcgLot *out,int pack,uint32_t seed,int turn,int rooms) {
    float half=qlcg_lot_tent_half(pack);
    for (int i=0;i<(rooms?160:1);i++) {
        QlcgLot candidate={0};
        if (!qlcg_lot_preset(&candidate,pack,seed+i,turn)) return false;
        int count=0;
        for (int j=0;rooms && j<candidate.count;j++) {
            const QlcgSettlementPart *p=candidate.parts+j;
            const QlcgBuildingModel *model=qlcg_lot_model(p->model);
            if(model->kind==QLCG_BUILDING_ROOM) {
                count+=(p->scale>1 || (half>0 && model->plot_size[0]>=2*half && model->plot_size[2]>=2*half))?4:1;
            }
        }
        if (!rooms || rooms==count) {*out=candidate;return true;}
        free(candidate.parts);
    }
    return false;
}
void build_click(int cx,int cz,float x,float z,bool twice) {
    if(!build.mode) {
        if(build.action==B_FLAG) {
            bool same=cx==build.flag_cx && cz==build.flag_cz;
            build_plan_flag_move(cx,cz,same?x:0,same?z:0);
        }
        else macro_click(cx,cz,twice);
        return;
    }
    if(!build_contains(cx,cz)) return;
    build_target_cell(&cx,&cz,&x,&z);
    build.cx=cx;build.cz=cz;
    const QlcgLot *old=build_lot();
    if(!old || old->type!=LOT_CUSTOM) return;
    int pick=qlcg_lot_pick(old,x,z,0);
    if((build.action==B_COPY || build.action==B_REMOVE || (build.action==B_MOVE && build.moving<0)) &&
       (build.moving_plant || build.mode==BUILD_TERRAIN || pick<0)) {
        if(build_plant_click(cx,cz,x,z)) return;
        if(build.moving_plant) {snprintf(build.message,sizeof(build.message),"此处无法移栽");return;}
        if(build.mode==BUILD_TERRAIN) return;
    }
    if(build.action==B_COPY || (build.action==B_MOVE && build.moving<0)) {
        if(pick<0) return;
        QlcgSettlementPart p=old->parts[pick];
        build.model=p.model;build.angle=p.yaw*57.29578f;build.manual_yaw=true;
        const QlcgBuildingModel *model=qlcg_lot_model(p.model);
        for(int i=0;i<qlcg_lot_style_count();i++) if(!strcmp(model->pack,qlcg_lot_style_id(i))) build.pack=i;
        bool structural=qlcg_lot_is_wall(p.model) || p.model==LOT_GATE || p.model==LOT_WIDE_GATE ||
            p.model==LOT_STEPS || p.model==LOT_DECK || model->kind==QLCG_BUILDING_ROOM || model->kind==QLCG_BUILDING_DOOR;
        build.mode=structural?BUILD_HOUSE:BUILD_BUY;
        if(build.action==B_COPY) {build.action=B_PLACE;build.copy_scale=p.scale;}
        else {build.moving=pick;build.move_cx=cx;build.move_cz=cz;}
        return;
    }
    bool terrain=build.mode==BUILD_TERRAIN && build.action==B_PLACE;
    bool linear=build.action==B_PLACE && qlcg_lot_is_wall(build.model) && !terrain;
    if((linear || (terrain && !build.prop && build.brush_tool==LOT_RECT)) && !build.has_start) {
        build.start_cx=cx;build.start_cz=cz;build.start_x=roundf(x/2)*2;build.start_z=roundf(z/2)*2;build.has_start=true;return;
    }
    if(terrain) {
        bool ok=build_landscape(cx,cz,x,z);
        build.has_start=false;
        snprintf(build.message,sizeof(build.message),"%s",ok?"":"此处没有可修改的地形或植栽");
        return;
    }
    if(linear) {build_wall_line(cx,cz,x,z);build.has_start=false;return;}
    BuildAction a={0};
    if(!build_capture(&a,cx,cz,true,build.foundation)) {build_discard(&a,false);return;}
    QlcgLot next;
    if(!qlcg_lot_copy(&next,old)) {build_discard(&a,false);return;}
    bool ok=false;
    if(build.action==B_REMOVE && pick>=0) {qlcg_lot_remove(&next,pick);ok=true;}
    else if(build.action==B_TEMPLATE) {
        QlcgLot prefab={0};
        if(build_make_template(&prefab,build.pack,build.seed,(int)(build.angle/90)%4,build.rooms)) {
            float ox=qlcg_clampf(roundf(x/8)*8,-8,8),oz=qlcg_clampf(roundf(z/8)*8,-8,8);
            RegionData *chunk=build_chunk(cx,cz);
            int start=next.count;ok=true;
            for(int j=0;j<prefab.count && ok;j++) {
                QlcgSettlementPart p=prefab.parts[j];p.planned=true;p.x+=ox;p.z+=oz;if(p.parent>=0) p.parent+=start;
                ok=ground_allows(chunk,&p) && qlcg_lot_put(&next,p,-1);
            }
            free(prefab.parts);
        }
    } else if(build.action==B_PLACE || (build.action==B_MOVE && build.moving>=0)) {
        QlcgSettlementPart p;
        bool transfer=build.moving>=0 && (cx!=build.move_cx || cz!=build.move_cz);
        ok=build_preview(cx,cz,x,z,&p);
        if(ok && build.action==B_PLACE && p.parent>=0) {
            for(int i=0;i<old->count;i++) if(old->parts[i].parent==p.parent && old->parts[i].model==p.model) {
                free(next.parts);build_discard(&a,false);build.message[0]=0;return;
            }
        }
        if(ok && build.action==B_PLACE) p.planned=true;
        if(ok) ok=qlcg_lot_put(&next,p,transfer?-1:build.moving);
        if(ok && transfer) {
            const QlcgLot *old_source=qlcg_lot_at(build.world,build.move_cx,build.move_cz);
            QlcgLot source={0};
            ok=old_source && build_capture(&a,build.move_cx,build.move_cz,true,false) && qlcg_lot_copy(&source,old_source);
            int parent=next.count-1;
            for(int i=build.moving+1;ok && i<source.count;i++) if(source.parts[i].parent==build.moving) {
                QlcgSettlementPart child=source.parts[i];child.parent=parent;
                ok=qlcg_lot_socket(&p,&child) && qlcg_lot_put(&next,child,-1);
            }
            if(ok) {
                qlcg_lot_remove(&source,build.moving);
                ok=qlcg_lot_commit(build.world,build.move_cx,build.move_cz,&source);
            }
            free(source.parts);
        }
        if(ok && build.foundation && qlcg_lot_model(p.model)->kind==QLCG_BUILDING_ROOM) {
            float half=4*p.scale;
            ChdLotBrush brush={.tool=LOT_RECT,.x=p.x-half,.z=p.z-half,.end_x=p.x+half,.end_z=p.z+half,.radius=half};
            qlcg_chd_lot_brush(build.world,selected_chunk(),&brush);
        }
    }
    build.has_start=false;
    if(ok && !terrain && !qlcg_lot_commit(build.world,cx,cz,&next)) {
        build_discard(&a,true);
        ok=false;
    }
    if(ok) {build_remember(a);build.moving=-1;build.message[0]=0;}
    else {build_discard(&a,false);snprintf(build.message,sizeof(build.message),"此处无法放置或没有可修改的目标");}
    free(next.parts);
}
void game_build_draw(UiContext *ui) {
    if(build.flag_page!=FLAG_EDIT) {game_view_terrain(ui);flag_actions_draw(ui);return;}
    float h=ui->win_h-ui->safe_edges[1]-ui->safe_edges[3];
    float row=fminf(32*ui->met.size,h*.070f);
    float top=ui->safe_edges[1]+row*2+6,bottom=ui->win_h-ui->safe_edges[3]-row*(build.compact?1:3)-6;
    bool canvas=!build.styles && ui->mouse_y>top && ui->mouse_y<bottom && !ui->toast_blocked;
    if(build.dialog) {
        build_scene(ui,false);
        bool blocked=ui->input_blocked;
        int wheel=ui->wheel_delta;
        ui->input_blocked=true;ui->wheel_delta=0;
        build_toolbar(ui,top,bottom,row);
        ui->input_blocked=blocked;ui->wheel_delta=wheel;
        build_dialog_draw(ui);
    } else {
        build_camera(ui,canvas);build_scene(ui,canvas);
        build_toolbar(ui,top,bottom,row);
        if(build.dialog) build_dialog_draw(ui);
    }
}
