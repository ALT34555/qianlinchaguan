#include "terrain_tools.h"
#include "terrain_dolls.h"
#include "systems/dolls/doll_life.h"
#include "core/math_util.h"
#include "systems/inventory/inventory.h"
#include "systems/world/surface/world_delta.h"
#include "systems/world/caves/cave_sites.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/world/contract/world_prop_edit.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/ecology/decoration_collision.h"
#include "systems/model/plants/plant_material.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static float tool_reach(InventoryItem item) {
    return qlcg_doll_attack_reach(item);
}

static int tool_cooldown(InventoryItem item) {
    return qlcg_doll_attack_cooldown(item);
}

static bool tool_swing(TerrainRenderer *tr, bool hand, InventoryItem item) {
    double now = qlcg_time_ms();
    if (tr->tool_swing_ms[hand] > 0 && now - tr->tool_swing_ms[hand] < tool_cooldown(tr->tool_swing_item[hand]))
        return false;
    tr->tool_swing_ms[hand] = now;
    tr->tool_swing_item[hand] = item;
    return true;
}

static bool workbench_site(const RegionData *reg,float wx,float wz) {
    float x=wx-reg->center_x,z=wz-reg->center_z;
    float ground=qlcg_region_height_at(reg,x,z);
    if (!isfinite(ground) || qlcg_settlement_blocked(reg,x,ground,z,1,.8f) ||
        qlcg_region_blocked(reg,x,ground,z,1,.8f)) return false;
    const float offsets[5][2]={{0,0},{-.75f,-.65f},{.75f,-.65f},{-.75f,.65f},{.75f,.65f}};
    for (int i=0;i<5;i++) {
        float lx=x+offsets[i][0],lz=z+offsets[i][1];
        float h=qlcg_region_height_at(reg,lx,lz);
        if (!isfinite(h) || fabsf(h-ground)>.22f || qlcg_region_water_at(reg,lx,lz)>h+.02f)
            return false;
    }
    return true;
}

static const float dig_radius = 2.6f;

static int tool_chunk(double meters) { return (int)floor(meters / CHUNK_SIZE); }

static bool dig_lot_blocked(const MacroWorld *w, const TerrainToolHit *hit) {
    const double half = CHUNK_SIZE * .5;
    int x0 = tool_chunk((double)hit->wx - dig_radius), x1 = tool_chunk((double)hit->wx + dig_radius);
    int z0 = tool_chunk((double)hit->wz - dig_radius), z1 = tool_chunk((double)hit->wz + dig_radius);
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        double dx = fmax(0, fabs(hit->wx - (x + .5) * CHUNK_SIZE) - half);
        double dz = fmax(0, fabs(hit->wz - (z + .5) * CHUNK_SIZE) - half);
        if (dx*dx + dz*dz < dig_radius*dig_radius && qlcg_lot_at(w, x, z)) return true;
    }
    return false;
}

static float shovel_resistance(RegionData *reg, const TerrainToolHit *hit) {
    const float max_root = 1.8f, range = dig_radius + max_root;
    int x0 = reg->center_cx, x1 = x0, z0 = reg->center_cz, z1 = z0;
    if (reg->stream) {
        x0 = tool_chunk((double)hit->wx - range); x1 = tool_chunk((double)hit->wx + range);
        z0 = tool_chunk((double)hit->wz - range); z1 = tool_chunk((double)hit->wz + range);
    }
    float resistance = 1.0f;
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        float lx = (x - reg->center_cx) * (float)CHUNK_SIZE;
        float lz = (z - reg->center_cz) * (float)CHUNK_SIZE;
        const RegionData *chunk = qlcg_region_chunk_at(reg, lx, lz, NULL, NULL);
        if (!chunk) {
            qlcg_region_stream_require(reg, lx, lz);
            chunk = qlcg_region_chunk_at(reg, lx, lz, NULL, NULL);
            if (!chunk) return 0;
        }
        double px = (double)hit->wx - chunk->center_x, pz = (double)hit->wz - chunk->center_z;
        for (int i = 0; i < chunk->tree_count; i++) {
            const PropInstance *p = &chunk->trees[i];
            if (p->hanging || (p->category != PLANT_CAT_SHU && p->category != PLANT_CAT_GUAN &&
                               p->category != PLANT_CAT_TENG)) continue;
            float radius = dig_radius + qlcg_clampf(.30f + .14f*p->scale_y, .45f, max_root);
            double dx = px - p->x, dz = pz - p->z;
            if (dx*dx + dz*dz >= radius*radius) continue;
            if (p->category == PLANT_CAT_SHU) return 0;
            resistance = 2.5f;
        }
    }
    return resistance;
}

typedef struct {
    InventoryItem yield;
    unsigned count;
    int prop, depth, substrate, forest;
    bool reap;
    int cave_edit;
    const char *message;
} TerrainToolEffect;

static InventoryItem crop_yield(const TerrainToolHit *hit) {
    const char *id=qlcg_plant_species_id(hit->prop_kind-CHD_PROP_PLANT_BASE);
    if (!id) return INV_ITEM_FIBER;
    if (!strcmp(id,"nong.mai") || !strcmp(id,"nong.dao") || !strcmp(id,"nong.su") || !strcmp(id,"nong.da"))
        return INV_ITEM_GRAIN;
    const QlcgCropType *crop=qlcg_crop_type_find(id);
    if (crop) return crop->annual_food?INV_ITEM_PRODUCE:INV_ITEM_FIBER;
    static const char *const vegetables[]={"nong.bailuobo","nong.huluobo","nong.cong","nong.jiu","nong.ganzhe",
        "nong.huma","nong.youcai","nong.zisu","nong.song","nong.xie","nong.chun"};
    for (size_t i=0;i<sizeof(vegetables)/sizeof(*vegetables);i++)
        if (!strcmp(id,vegetables[i])) return INV_ITEM_PRODUCE;
    return INV_ITEM_FIBER;
}
static const char *tool_effect(const RegionData *reg, const MacroWorld *w, InventoryItem item,
                               TerrainToolHit *hit, TerrainToolEffect *effect) {
    bool plant = hit->kind == AIM_HIT_PLANT;
    bool woody = plant && (hit->category == PLANT_CAT_SHU || hit->category == PLANT_CAT_GUAN);
    bool planted = plant && (hit->state == PLANT_STATE_PLANTED || hit->state == PLANT_STATE_PLANTED_WITHERED);
    int state = 0;
    if (planted) {
        state = qlcg_chd_planted_state(w, hit->wx, hit->wz, hit->prop_kind);
        if (!state) return "inv.use.gone";
    } else if (hit->prop_kind) {
        state = qlcg_chd_prop_state(w, hit->wx, hit->wz, hit->prop_kind);
        if (state == CHD_PROP_REMOVED) return "inv.use.gone";
    }
    bool withered = plant && (state == CHD_PROP_WITHERED || state == CHD_PROP_PLANTED_WITHERED ||
                              hit->state == PLANT_STATE_WITHERED);
    *effect = (TerrainToolEffect){.count = 1};
    switch (item) {
    case INV_ITEM_SOIL:
        if (dig_lot_blocked(w,hit)) return "inv.use.blocked";
        if (hit->kind != AIM_HIT_GROUND && hit->kind != AIM_HIT_WATER) return "inv.use.fill.target";
        if (hit->kind==AIM_HIT_GROUND) {
            float x=hit->wx-reg->center_x,z=hit->wz-reg->center_z;
            if (hit->wy<qlcg_region_height_at(reg,x,z)-.3f || qlcg_cave_work_near(reg,x,hit->wy,z)) {
                effect->cave_edit=2;
                effect->message="inv.use.cave.fill";
                break;
            }
        }
        effect->depth = 26;
        effect->message = "inv.use.fill.done";
        break;
    case INV_ITEM_WOOD:
        hit->wx = floorf(hit->wx/2)*2+1;
        hit->wz = floorf(hit->wz/2)*2+1;
        if (hit->kind != AIM_HIT_GROUND || !workbench_site(reg, hit->wx, hit->wz)) return "inv.use.workbench.target";
        effect->message = "inv.use.workbench.done";
        break;
    case INV_ITEM_SAPLING: {
        if (hit->kind != AIM_HIT_GROUND) return "inv.use.sapling.target";
        int species = qlcg_plant_species_index("shu.huai");
        if (species < 0) return "inv.use.sapling.failed";
        hit->prop_kind = CHD_PROP_PLANT_BASE + species;
        effect->message = "inv.use.sapling.done";
        break;
    }
    case INV_ITEM_NONE:
        if (!plant || withered) return "inv.use.glove.target";
        effect->prop = CHD_PROP_WITHERED;
        effect->message = "inv.use.glove.done";
        break;
    case INV_ITEM_HOE:
        if (hit->kind != AIM_HIT_GROUND) return "inv.use.hoe.target";
        effect->depth = -6;
        effect->substrate = 2;
        effect->forest = -8;
        effect->message = "inv.use.hoe.done";
        break;
    case INV_ITEM_SHOVEL:
        if (hit->kind != AIM_HIT_GROUND) return "inv.use.shovel.target";
        effect->depth = -26;
        effect->yield = INV_ITEM_SOIL;
        effect->message = "inv.use.shovel.done";
        break;
    case INV_ITEM_AXE:
        if (!woody) return "inv.use.axe.target";
        effect->prop = CHD_PROP_REMOVED;
        effect->yield = INV_ITEM_WOOD;
        effect->count = hit->category == PLANT_CAT_SHU && !planted ? 2 : 1;
        effect->message = "inv.use.axe.done";
        break;
    case INV_ITEM_PICKAXE:
        if (hit->kind==AIM_HIT_ORE) {
            effect->yield=qlcg_cave_ore_item((QlcgCaveOreKind)(qlcg_ore_rock_index(hit->model_key)+1));
            break;
        }
        if (hit->kind==AIM_HIT_GROUND) {
            effect->cave_edit=1;
            effect->yield=INV_ITEM_STONE;
            effect->message="inv.use.cave.dig";
            break;
        }
        if (hit->kind != AIM_HIT_ROCK) return "inv.use.pickaxe.target";
        effect->prop = CHD_PROP_REMOVED;
        effect->yield = INV_ITEM_STONE;
        effect->count = 2;
        effect->message = "inv.use.pickaxe.done";
        break;
    case INV_ITEM_SICKLE:
        if (hit->kind==AIM_HIT_GROUND && qlcg_civ_reap_at((MacroWorld *)w,hit->wx,hit->wz,false)) {
            effect->reap=true;effect->message="inv.use.field.done";break;
        }
        if (!plant || (hit->category != PLANT_CAT_CAO && hit->category != PLANT_CAT_NONG))
            return "inv.use.sickle.target";
        effect->prop = CHD_PROP_REMOVED;
        effect->yield = INV_ITEM_FIBER;
        effect->count = 2;
        if (hit->category==PLANT_CAT_NONG && !withered && !planted) effect->yield=crop_yield(hit);
        effect->message = effect->yield==INV_ITEM_GRAIN?"inv.use.grain.done":
            effect->yield==INV_ITEM_PRODUCE?"inv.use.produce.done":"inv.use.sickle.done";
        break;
    case INV_ITEM_LONGSWORD:
        if (!plant || (hit->category != PLANT_CAT_GUAN && hit->category != PLANT_CAT_TENG))
            return "inv.use.longsword.target";
        effect->prop = CHD_PROP_REMOVED;
        effect->message = "inv.use.longsword.done";
        break;
    case INV_ITEM_SHORTSWORD:
        if (!plant || hit->category == PLANT_CAT_SHU || hit->category == PLANT_CAT_SHUI)
            return "inv.use.shortsword.target";
        effect->prop = CHD_PROP_REMOVED;
        effect->message = "inv.use.shortsword.done";
        break;
    default:
        if (!plant || woody || withered) return "inv.use.knife.target";
        effect->prop = CHD_PROP_WITHERED;
        effect->yield = INV_ITEM_FIBER;
        effect->message = "inv.use.knife.done";
        break;
    }
    return NULL;
}

static const char *tool_commit(const TerrainRenderer *player, RegionData *reg, MacroWorld *w, const GameSettings *settings,
                               InventorySlot slot, InventoryItem item, const TerrainToolHit *hit,
                               const TerrainToolEffect *effect, bool *worked) {
    Inventory next = w->inventory;
    if (effect->yield != INV_ITEM_NONE && inventory_add_count(&next, effect->yield, effect->count) != effect->count)
        return "inv.use.inventory.full";
    if ((item == INV_ITEM_SOIL || item == INV_ITEM_WOOD || item == INV_ITEM_SAPLING) &&
        !inventory_discard(&next, (InventoryPosition){.slot = slot})) return "inv.use.blocked";
    bool changed;
    if (hit->kind==AIM_HIT_ORE && item==INV_ITEM_PICKAXE) {
        changed=effect->yield!=INV_ITEM_NONE && qlcg_cave_deposit_take_element(w,hit->ore_cave,hit->ore_segment,
                                                          hit->ore_anchor_x,hit->ore_anchor_z,hit->ore_element);
        if (changed) qlcg_cave_discover_ore(w,reg,hit->ore_cave,hit->wx,hit->wz);
    } else if (effect->cave_edit) {
        bool fill=effect->cave_edit==2;
        float offset=fill?-.7f:.65f;
        CavePoint c={hit->wx+offset*hit->ray[0],hit->wy+offset*hit->ray[1],hit->wz+offset*hit->ray[2]};
        float height=player->controlled_doll_height>.1f?player->controlled_doll_height:settings->profile.height_cm*.01f;
        float feet=player->y-height*.94f-player->step_offset+player->crouch_offset;
        CaveOccupant body={reg->center_x+player->x,reg->center_z+player->z,feet,feet+height};
        changed=qlcg_cave_hand_edit(w,reg,c,fill,&body);
    } else if (effect->reap) changed=qlcg_civ_reap_at(w,hit->wx,hit->wz,true);
    else if (item == INV_ITEM_WOOD) changed = qlcg_chd_place_workbench(w, hit->wx, hit->wz);
    else if (item == INV_ITEM_SAPLING) changed = qlcg_chd_plant(w, hit->wx, hit->wz, hit->prop_kind);
    else if (effect->prop && hit->kind==AIM_HIT_PLANT) changed = qlcg_chd_harvest_prop(w, hit->wx, hit->wz, hit->prop_kind, effect->prop);
    else if (effect->prop) changed = qlcg_chd_set_prop(w, hit->wx, hit->wz, hit->prop_kind, effect->prop);
    else changed = qlcg_chd_edit(w, hit->wx, hit->wz, dig_radius, effect->depth, effect->substrate, effect->forest);
    if (!changed) return "inv.use.blocked";
    if (!inventory_scope_applies(w->inventory_rules.no_wear,true,false)) {
        InventorySlot used=item ? slot : inventory_active_slot(&next,INV_ITEM_WITHERING_GLOVES);
        inventory_wear_equipped(&next,used,INV_WEAR_POINT);
    }
    w->inventory = next;
    qlcg_region_stream_sync_changed(reg, reg->climate_season, settings);
    *worked = true;
    return effect->message;
}

static float tool_duration(RegionData *reg, const MacroWorld *w, InventoryItem item, const TerrainToolHit *hit) {
    if ((item == INV_ITEM_HOE || item == INV_ITEM_SHOVEL) && dig_lot_blocked(w, hit)) return 0;
    switch (item) {
    case INV_ITEM_HOE: return .65f;
    case INV_ITEM_SHOVEL: return .9f * shovel_resistance(reg, hit);
    case INV_ITEM_AXE:
        return hit->category == PLANT_CAT_SHU ? qlcg_clampf(1.3f + .22f*hit->size, 1.5f, 4.5f)
                                             : qlcg_clampf(.8f + .16f*hit->size, .9f, 2.2f);
    case INV_ITEM_PICKAXE: return qlcg_clampf(.9f + .25f*hit->size, 1.2f, 4.0f);
    case INV_ITEM_SICKLE: return qlcg_clampf(.55f + .14f*hit->size, .6f, 1.5f);
    default: return qlcg_clampf(.7f + .16f*hit->size, .8f, 2.5f);
    }
}

static bool same_work_target(const TerrainToolHit *start, const TerrainToolHit *current) {
    if (start->kind != current->kind || start->prop_kind != current->prop_kind || start->state != current->state)
        return false;
    if (start->kind==AIM_HIT_ORE)
        return start->ore_cave==current->ore_cave && start->ore_segment==current->ore_segment &&
               start->ore_element==current->ore_element && start->ore_anchor_x==current->ore_anchor_x &&
               start->ore_anchor_z==current->ore_anchor_z;
    if (start->kind != AIM_HIT_GROUND) return start->wx == current->wx && start->wz == current->wz;
    float dx = start->wx - current->wx, dz = start->wz - current->wz;
    float dy=start->wy-current->wy;
    return dx*dx + dy*dy + dz*dz <= .45f*.45f;
}

static bool place_torch(MacroWorld *w,const RegionData *reg,const TerrainToolHit *hit) {
    const float *n=hit->surface_normal;
    if(hit->kind!=AIM_HIT_GROUND || !isfinite(n[0]+n[1]+n[2]) || n[1]<=-.65f ||
       qlcg_dot3(n,n)<.9f) return false;
    CaveTorch direction={.nx=(int8_t)lroundf(n[0]*127),.ny=(int8_t)lroundf(n[1]*127),.nz=(int8_t)lroundf(n[2]*127)};
    CaveTorchPose pose;
    qlcg_cave_torch_pose(&direction,(float)(hit->wx-reg->center_x),hit->wy,
                        (float)(hit->wz-reg->center_z),&pose);
    CavePoint flame=pose.flame_center;
    if(!(qlcg_cave_air_at(reg,flame.x,flame.y,flame.z)>.05f)) return false;
    return qlcg_cave_torch_add_at(w,reg,hit->wx,hit->wy,hit->wz,n[0],n[1],n[2]);
}

static bool main_hand_torch_action(TerrainRenderer *tr,RegionData *reg,MacroWorld *w,
                                  InventoryItem item,bool *worked) {
    if(item!=INV_ITEM_NONE && item!=INV_ITEM_TORCH && item!=INV_ITEM_COAL) return false;
    TerrainToolHit hit;
    const float reach=tool_reach(INV_ITEM_NONE);
    bool aimed=item==INV_ITEM_COAL?qlcg_terrain_workbench_target(tr,reg,w,reach,&hit):
                                  qlcg_terrain_torch_target(tr,reg,w,reach,&hit);
    if(item==INV_ITEM_NONE && (!aimed || hit.kind!=AIM_HIT_TORCH)) return false;
    if(item==INV_ITEM_COAL && (!aimed || hit.kind!=AIM_HIT_WORKBENCH)) return false;
    tr->tool_work[0]=(TerrainToolWork){0};
    if(!aimed) return true;
    const QlcgDollLifeResident *host=qlcg_doll_resolve(w,tr->controlled_doll,NULL,NULL);
    if((host && (host->combat.unconscious || qlcg_doll_work_blocked(host))) || !tool_swing(tr,false,item))
        return true;
    Inventory next=w->inventory;
    bool changed;
    if(item==INV_ITEM_TORCH)
        changed=inventory_discard(&next,(InventoryPosition){.slot=INV_SLOT_MAIN_HAND}) && place_torch(w,reg,&hit);
    else if(item==INV_ITEM_NONE)
        changed=inventory_add(&next,INV_ITEM_TORCH) && qlcg_cave_torch_remove_near(w,hit.wx,hit.wy,hit.wz,.4f);
    else
        changed=inventory_craft_torch(&next);
    if(changed) {
        w->inventory=next;
        tr->probe_cache.valid=false;
        *worked=true;
    }
    return true;
}

const char *qlcg_terrain_tool_use(TerrainRenderer *tr, RegionData *reg, MacroWorld *w,
                                  const GameSettings *settings, bool off_hand, TerrainToolInput input, bool *worked) {
    *worked = false;
    TerrainToolWork *work = &tr->tool_work[off_hand];
    if (!reg || !w) { *work = (TerrainToolWork){0}; return NULL; }
    InventorySlot slot = off_hand ? INV_SLOT_OFF_HAND : INV_SLOT_MAIN_HAND;
    InventoryItem item = inventory_equipped(&w->inventory, slot);
    if (item && !inventory_equipment_works(&w->inventory,slot)) {
        *work=(TerrainToolWork){0};
        return NULL;
    }
    if(!off_hand && input.pressed && main_hand_torch_action(tr,reg,w,item,worked)) return NULL;
    bool timed = item >= INV_ITEM_HOE && item <= INV_ITEM_KNIFE;
    TerrainToolHit hit;
    bool checked=false,found=false;
    const QlcgDollLifeResident *host=NULL;
    if (input.pressed) {
        *work = (TerrainToolWork){.item = item, .active = timed && input.held};
        host=qlcg_doll_resolve(w,tr->controlled_doll,NULL,NULL);
        if (host && host->combat.unconscious) {*work=(TerrainToolWork){0};return NULL;}
        bool swung=tool_swing(tr,off_hand,item);
        int power=qlcg_doll_attack_power(item);
        float reach=tool_reach(item);
        if (power && qlcg_terrain_dolls_near(tr,reach+2)) {
            checked=true;
            found=qlcg_terrain_strike_target(tr,reg,w,reach,&hit);
            if (found && hit.kind==AIM_HIT_DOLL) {
                *work=(TerrainToolWork){0};
                if (!swung) return NULL;
                if (host) power=(int)lroundf(power*qlcg_doll_hand_strength(&host->combat,off_hand)*
                                             qlcg_doll_trait_strength(host->id));
                uint32_t roll=qlcg_hash_u32(hit.doll.id^(uint32_t)(uint64_t)(tr->tool_swing_ms[off_hand]*1000));
                int damage=qlcg_doll_strike_from(w,tr->controlled_doll,hit.doll,hit.doll_part,item,power,roll,tr->weather_unix_ms);
                if (damage) {
                    qlcg_doll_record_contact(w,hit.doll,tr->weather_unix_ms,DOLL_CONTACT_COMBAT);
                    if (!inventory_scope_applies(w->inventory_rules.no_wear,true,false))
                        inventory_wear_equipped(&w->inventory,slot,INV_WEAR_POINT);
                    qlcg_terrain_doll_impact(tr,reg,w,hit.doll,damage,settings->damage_numbers);
                    tr->probe_cache.valid=false;
                    *worked=true;
                }
                return NULL;
            }
        }
        if (!swung && !timed) return NULL;
    } else if (!input.held || !work->active || item != work->item) {
        *work = (TerrainToolWork){0};
        return NULL;
    }
    if (timed) {
        if (!work->active) return NULL;
    } else if (item != INV_ITEM_SAPLING && item != INV_ITEM_SOIL && item != INV_ITEM_WOOD &&
               !(item == INV_ITEM_NONE && inventory_has_equipped(&w->inventory, INV_ITEM_WITHERING_GLOVES))) {
        return NULL;
    }

    if (!input.pressed) host=qlcg_doll_resolve(w,tr->controlled_doll,NULL,NULL);
    if (host && qlcg_doll_work_blocked(host)) {
        *work=(TerrainToolWork){0};
        return "doll.cannotWork";
    }
    if((item==INV_ITEM_PICKAXE || item==INV_ITEM_SOIL) && w->opt.cave_generation){
        found=qlcg_terrain_bed_target(tr,reg,w,tool_reach(item),&hit);checked=true;
    }
    if (!(checked?found:qlcg_terrain_tool_target(tr,reg,w,tool_reach(item),&hit))) {
        work->duration = 0;
        return "inv.use.unreachable";
    }
    TerrainToolEffect effect;
    const char *error = tool_effect(reg, w, item, &hit, &effect);
    if (error) {
        work->duration = 0;
        return error;
    }
    if (timed) {
        bool continuing = work->duration > 0 && !work->completed && same_work_target(&work->target, &hit);
        if (!continuing) {
            work->target = hit;
            work->elapsed = 0;
            work->completed = false;
        } else {
            work->elapsed += fmaxf(0, input.dt);
            tool_swing(tr, off_hand, item);
            if (work->elapsed < work->duration) return NULL;
        }
        if (hit.kind == AIM_HIT_GROUND) hit = work->target;
        work->duration = tool_duration(reg, w, item, &hit);
        if (work->duration <= 0) {
            *work = (TerrainToolWork){0};
            return "inv.use.blocked";
        }
        if (work->elapsed < work->duration) return NULL;
    }

    const char *message = tool_commit(tr, reg, w, settings, slot, item, &hit, &effect, worked);
    if (*worked) {
        tr->probe_cache.valid = false;
        work->completed = timed;
    } else {
        *work = (TerrainToolWork){0};
    }
    return message;
}

void qlcg_terrain_tools_cancel(TerrainRenderer *tr) {
    memset(tr->tool_work, 0, sizeof(tr->tool_work));
    tr->tool_key_pressed = tr->tool_key_down = 0;
}

float qlcg_terrain_tool_progress(const TerrainRenderer *tr, bool off_hand) {
    const TerrainToolWork *work = &tr->tool_work[off_hand];
    return work->duration > 0 ? qlcg_clampf(work->elapsed / work->duration, 0, 1) : -1;
}

float qlcg_terrain_hand_swing(const TerrainRenderer *tr,int hand,double now,InventoryItem *active) {
    float elapsed=(float)(now-tr->tool_swing_ms[hand]);
    int duration=tool_cooldown(tr->tool_swing_item[hand]);
    if (tr->tool_swing_ms[hand]<=0 || elapsed<0 || elapsed>=duration) return -1;
    if(active && *active!=tr->tool_swing_item[hand] &&
       (*active==INV_ITEM_TORCH || tr->tool_swing_item[hand]==INV_ITEM_TORCH)) return -1;
    if (active) *active=tr->tool_swing_item[hand];
    return sinf(QLCG_PI*elapsed/duration);
}
