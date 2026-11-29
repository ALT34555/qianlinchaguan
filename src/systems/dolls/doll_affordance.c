#include "doll_affordance.h"
#include "doll_life.h"
#include "../world/world_claims.h"
#include "../world/world_lot.h"
#include "../world/world_settlement.h"
#include "../world/world_delta.h"
#include "../world/world_farm_work.h"
#include "../world/world_farm_surface.h"
#include "../world/climate_season.h"
#include "../world/world_civ_economy.h"
#include "../world/model/buildings/editor_buildings.h"
#include "../world/model/buildings/flag_plot.h"
#include "../../core/math_util.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void *grow_buf(void *ptr,int *cap,size_t elem) {
    if (*cap>INT_MAX/2) return NULL;
    int count=*cap?*cap*2:16;
    if ((size_t)count>SIZE_MAX/elem) return NULL;
    void *next=realloc(ptr,(size_t)count*elem);
    if (next) *cap=count;
    return next;
}

float qlcg_camp_wrap_dx(const MacroWorld *w, float dx) {
    if (w && !qlcg_world_flat(w) && w->circumference > 0)
        return remainderf(dx, w->circumference);
    return dx;
}

static void push_chunk(QlcgCampNavCache *nav, int cx, int cz, float rx, float rz) {
    if (nav->chunk_count==nav->chunk_cap) {
        QlcgNavChunk *next=grow_buf(nav->chunks,&nav->chunk_cap,sizeof(*next));
        if (!next) {nav->build_failed=true;return;}
        nav->chunks=next;
    }
    nav->chunks[nav->chunk_count++] = (QlcgNavChunk){
        .cx = cx, .cz = cz, .center_x = rx, .center_z = rz
    };
}

static void push_slot(QlcgCampNavCache *nav, QlcgAffordance slot) {
    if (nav->slot_count==nav->slot_cap) {
        QlcgAffordance *next=grow_buf(nav->slots,&nav->slot_cap,sizeof(*next));
        if (!next) {nav->build_failed=true;return;}
        nav->slots=next;
    }
    nav->home_count+=slot.kind==AFF_RABBIT_HOLE;
    nav->slots[nav->slot_count++] = slot;
}

static void push_obs(QlcgCampNavCache *nav, QlcgNavObstacle obs) {
    if (nav->obs_count==nav->obs_cap) {
        QlcgNavObstacle *next=grow_buf(nav->obstacles,&nav->obs_cap,sizeof(*next));
        if (!next) {nav->build_failed=true;return;}
        nav->obstacles=next;
    }
    nav->obstacles[nav->obs_count++] = obs;
}

static void push_portal(QlcgCampNavCache *nav, QlcgNavPortal p) {
    if (nav->portal_count==nav->portal_cap) {
        QlcgNavPortal *next=grow_buf(nav->portals,&nav->portal_cap,sizeof(*next));
        if (!next) {nav->build_failed=true;return;}
        nav->portals=next;
    }
    nav->portals[nav->portal_count++] = p;
}

static int find_chunk(const QlcgCampNavCache *nav, int cx, int cz) {
    for (int i = 0; i < nav->chunk_count; i++)
        if (nav->chunks[i].cx == cx && nav->chunks[i].cz == cz) return i;
    return -1;
}

static uint32_t hash_position(uint32_t h,int cx,int cz,float x,float z,float yaw);

static void hash_workbench(float x,float z,int kind,int state,void *context) {
    (void)kind;(void)state;
    uint32_t *hash=context;
    *hash=hash_position(*hash,0,0,x,z,0);
}

static uint32_t compute_lot_sig(const MacroWorld *w,const QlcgCampNavCache *nav) {
    uint32_t h=qlcg_hash_u32((uint32_t)nav->chunk_count);
    for (int i = 0; i < nav->chunk_count; i++) {
        const QlcgLot *l = qlcg_lot_local(w, nav->chunks[i].cx, nav->chunks[i].cz);
        h = qlcg_hash_u32(h ^ (uint32_t)nav->chunks[i].cx ^ ((uint32_t)nav->chunks[i].cz << 16));
        if (l) h = qlcg_hash_u32(h ^ l->revision ^ ((uint32_t)l->flag_phase << 8));
        qlcg_chd_visit_workbenches(w,nav->chunks[i].cx,nav->chunks[i].cz,hash_workbench,&h);
    }
    return h;
}

static uint32_t hash_position(uint32_t h,int cx,int cz,float x,float z,float yaw) {
    uint32_t bits[3];
    memcpy(bits,(float[]){x,z,yaw},sizeof(bits));
    h=qlcg_hash_u32(h^(uint32_t)cx);
    h=qlcg_hash_u32(h^(uint32_t)cz);
    for (int i=0;i<3;i++) h=qlcg_hash_u32(h^bits[i]);
    return h;
}

static uint32_t work_signature(const QlcgFarmPlot *farms,int count,const QlcgConstructionCrew *crew) {
    uint32_t h=qlcg_hash_u32((uint32_t)count);
    for (int i=0;i<count;i++) {
        const QlcgFarmPlot *plot=farms+i;
        h=hash_position(h^(uint32_t)plot->plot,plot->cx,plot->cz,plot->x,plot->z,plot->yaw);
        h=hash_position(h,plot->stage,plot->season,plot->width,plot->depth,0);
        for(const unsigned char *s=(const unsigned char *)plot->plant_id;s && *s;s++) h=qlcg_hash_u32(h^*s);
        for(const unsigned char *s=(const unsigned char *)plot->farm_type_id;s && *s;s++) h=qlcg_hash_u32(h^*s);
    }
    if (!crew || !crew->slots) return h;
    h=qlcg_hash_u32(h^crew->slots);
    for (int i=0;i<QLCG_CIV_POP_MAX;i++) if (crew->slots&(1u<<i))
        h=hash_position(h,crew->workers[i].cx,crew->workers[i].cz,crew->workers[i].x,crew->workers[i].z,
                         crew->workers[i].yaw);
    return h;
}

static void sock_world(const QlcgSettlementPart *part, const double pos[3],
                       const double quat[4], float *ox, float *oz, float *oyaw) {
    float c = cosf(part->yaw), s = sinf(part->yaw);
    *ox = part->x + (float)(c * pos[0] - s * pos[2]) * part->scale;
    *oz = part->z + (float)(s * pos[0] + c * pos[2]) * part->scale;
    if (oyaw) *oyaw = part->yaw - (float)atan2(2.0 * (quat[3] * quat[1] + quat[0] * quat[2]),
                                              1.0 - 2.0 * (quat[1] * quat[1] + quat[2] * quat[2]));
}

static int work_socket_number(const char *name,const char *prefix,size_t length) {
    if(!name || strncmp(name,prefix,length) ||
       name[length]<'0' || name[length]>'9' || name[length+1]<'0' ||
       name[length+1]>'9' || name[length+2]) return 0;
    return 10*(name[length]-'0')+name[length+1]-'0';
}

static bool add_workbench_slots(QlcgCampNavCache *nav,int cx,int cz,float ox,float oz,uint16_t part_index,
                                const QlcgSettlementPart *part,const QlcgSettlementPart *base,
                                const QlcgBuildingModel *model) {
    bool present=false;
    for(int i=0;i<model->socket_count;i++) {
        const QlcgBuildingSocket *stand=model->sockets+i;
        int number=work_socket_number(stand->name,"socket_work_",sizeof("socket_work_")-1);
        if(!number) continue;
        const QlcgBuildingSocket *target=NULL;
        for(int j=0;j<model->socket_count;j++) {
            const QlcgBuildingSocket *other=model->sockets+j;
            if(number==work_socket_number(other->name,"socket_work_target_",sizeof("socket_work_target_")-1)) {
                if(target) {target=NULL;break;}
                target=other;
            }
        }
        if(!target) continue;
        float x,z,syaw,tx,tz;
        sock_world(part,stand->position,stand->quaternion,&x,&z,&syaw);
        sock_world(part,target->position,target->quaternion,&tx,&tz,NULL);
        float foot_y=part->y+(float)stand->position[1]*part->scale;
        float height=(float)(target->position[1]-stand->position[1])*part->scale;
        float dx=tx-x,dz=tz-z, yaw=-syaw;
        float forward=dx*sinf(yaw)+dz*cosf(yaw);
        if(!isfinite(x) || !isfinite(z) || !isfinite(yaw) || !(fabsf(foot_y)<=.32f) ||
           !(height>=0 && height<=1.8f) || !(forward>.01f) || !(hypotf(dx,dz)<=1.15f)) continue;
        bool anchored=(base->flags&QLCG_PART_ANCHOR)!=0;
        if(anchored) {
            foot_y+=base->base_y+(x-base->x)*base->slope_x+(z-base->z)*base->slope_z;
            height+=dx*base->slope_x+dz*base->slope_z;
        }
        push_slot(nav,(QlcgAffordance){
            .kind=AFF_WORKBENCH,.capacity=1,.cx=cx,.cz=cz,.part_idx=part_index,
            .x=ox+x,.z=oz+z,.entry_x=ox+x-.5f*sinf(yaw),.entry_z=oz+z-.5f*cosf(yaw),.yaw=yaw,
            .work_dx=dx,.work_height=height,.work_dz=dz,.work_has_foot_y=anchored,.work_foot_y=foot_y,
            .work_has_model_base=!anchored,.work_flat_model_base=(base->flags&QLCG_PART_FLAT)!=0,
            .work_base_dx=base->x-x,.work_base_dz=base->z-z
        });
        present=true;
    }
    return present;
}

static void add_model_obstacles(QlcgCampNavCache *nav,int cx,int cz,float ox,float oz,
                               const QlcgSettlementPart *part,const QlcgBuildingModel *model,float floor) {
    float c=cosf(part->yaw),s=sinf(part->yaw), scale=part->scale;
    for(int i=0;;i++) {
        BuildingCollider box;
        if(!qlcg_building_collider_at(model,i,&box)) break;
        if(part->y+box.top*scale<=floor+.015f || part->y+box.bottom*scale>=floor+1.5f) continue;
        push_obs(nav,(QlcgNavObstacle){
            .cx=cx,.cz=cz,.x=ox+part->x+(c*box.x-s*box.z)*scale,
            .z=oz+part->z+(s*box.x+c*box.z)*scale,
            .half_x=box.half_x*scale,.half_z=box.half_z*scale,.yaw=part->yaw
        });
    }
}

static void add_hearth_ring(QlcgCampNavCache *nav, int cx, int cz, float hx, float hz) {
    for (int k = 0; k < 6; k++) {
        float a = (float)k * (6.2831853f / 6.f);
        float rx = hx + cosf(a) * 1.65f, rz = hz + sinf(a) * 1.65f;
        push_slot(nav, (QlcgAffordance){
            .kind = AFF_HEARTH, .perm = AFF_PERM_ALL, .capacity = 1,
            .cx = cx, .cz = cz, .part_idx = (uint16_t)k,
            .x = rx, .z = rz, .entry_x = rx, .entry_z = rz,
            .yaw = atan2f(hx - rx, hz - rz)
        });
    }
}

enum { ENTRY_COMPOUND=1, ENTRY_SEALED=2, ENTRY_BUILTIN=4, ENTRY_WORK=8 };

static unsigned extract_entrances(QlcgCampNavCache *nav, int cx, int cz,
                                  float ox, float oz, uint16_t part_i,
                                  const QlcgSettlementPart *part,
                                  const QlcgBuildingModel *m, unsigned mode,
                                  uint16_t home_i,const QlcgSettlementPart *home) {
    static const char name[]="socket_rabbit_hole";
    const bool compound=(mode&ENTRY_COMPOUND)!=0;
    unsigned count=0;
    for(int j=0;j<m->socket_count && count<(compound?8u:1u);j++) {
        const QlcgBuildingSocket *socket=m->sockets+j;
        if(strncmp(socket->name,name,sizeof(name)-1)) continue;
        const char *suffix=socket->name+sizeof(name)-1;
        if(mode&ENTRY_BUILTIN) {
            if(strcmp(suffix,"_builtin")) continue;
        } else if(*suffix && (!compound || *suffix!='_' || suffix[1]<'0' || suffix[1]>'9')) continue;
        float x,z,yaw;
        sock_world(part,socket->position,socket->quaternion,&x,&z,&yaw);
        float nx=-sinf(yaw),nz=cosf(yaw);
        float inside=.45f*fminf(1.f,part->scale);
        push_slot(nav,(QlcgAffordance){
            .kind=mode&ENTRY_WORK?AFF_WORK_ENTRY:AFF_RABBIT_HOLE,.perm=AFF_PERM_ALL,.capacity=4,
            .cx=cx,.cz=cz,.part_idx=(uint16_t)(compound?part_i*8u+count:part_i),
            .home_part_idx=compound?(int)(home_i*8u+count):home_i,
            .home_x=ox+home->x,.home_z=oz+home->z,
            .x=ox+x-nx*inside,.z=oz+z-nz*inside,
            .entry_x=ox+x+nx*.65f,.entry_z=oz+z+nz*.65f,.yaw=yaw,
            .sealed_entrance=(mode&ENTRY_SEALED)!=0
        });
        count++;
    }
    return count;
}

static void extract_flag_plot_doors(QlcgCampNavCache *nav, int cx, int cz,
                                    float ox, float oz, uint16_t part_i,
                                    const QlcgSettlementPart *part,
                                    const QlcgBuildingModel *m,
                                    float fire_lx, float fire_lz, bool has_fire) {
    bool authored=extract_entrances(nav,cx,cz,ox,oz,part_i,part,m,ENTRY_COMPOUND,part_i,part)>0;
    float tx = has_fire ? fire_lx : part->x;
    float tz = has_fire ? fire_lz : part->z;
    float bx[4] = {0}, bz[4] = {0}, ex[4] = {0}, ez[4] = {0}, bs[4] = {1e9f, 1e9f, 1e9f, 1e9f};
    int found = 0;
    float rad = fmaxf(fmaxf(fabsf(m->bounds_min[0]), fabsf(m->bounds_max[0])),
                      fmaxf(fabsf(m->bounds_min[2]), fabsf(m->bounds_max[2]))) * part->scale;
    float x0 = part->x - rad, x1 = part->x + rad;
    float z0 = part->z - rad, z1 = part->z + rad;
    float step = 1.0f;
    static const float dirs[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (float lz = z0 + 0.5f; lz <= z1 - 0.5f; lz += step) {
        for (float lx = x0 + 0.5f; lx <= x1 - 0.5f; lx += step) {
            if (!qlcg_flag_plot_room_hit(part, lx, lz)) continue;
            if ((((int)floorf(lx - x0)) & 1) == 0 && (((int)floorf(lz - z0)) & 1) == 0) {
                push_obs(nav, (QlcgNavObstacle){
                    .cx = cx, .cz = cz, .x = ox + lx, .z = oz + lz,
                    .half_x = 0.85f, .half_z = 0.85f
                });
            }
            if(authored) continue;
            for (int d = 0; d < 4; d++) {
                float nlx = lx + dirs[d][0] * 1.1f, nlz = lz + dirs[d][1] * 1.1f;
                if (qlcg_flag_plot_room_hit(part, nlx, nlz)) continue;
                float dist = hypotf(nlx - tx, nlz - tz);
                int slot = -1;
                for (int k = 0; k < found; k++) {
                    if (hypotf((ox + nlx) - ex[k], (oz + nlz) - ez[k]) < 3.4f) {
                        slot = k;
                        break;
                    }
                }
                if (slot < 0 && found < 4) slot = found++;
                else if (slot < 0) {
                    int worst = 0;
                    for (int k = 1; k < 4; k++) if (bs[k] > bs[worst]) worst = k;
                    if (dist < bs[worst]) slot = worst;
                }
                if (slot >= 0 && dist < bs[slot]) {
                    bs[slot] = dist;
                    bx[slot] = ox + lx;
                    bz[slot] = oz + lz;
                    ex[slot] = ox + nlx;
                    ez[slot] = oz + nlz;
                }
            }
        }
    }
    for (int k = 0; k < found; k++) {
        float dx = ex[k] - bx[k], dz = ez[k] - bz[k];
        push_slot(nav, (QlcgAffordance){
            .kind = AFF_RABBIT_HOLE, .perm = AFF_PERM_ALL, .capacity = 4,
            .cx = cx, .cz = cz, .part_idx = (uint16_t)(part_i * 8u + (uint16_t)k),
            .home_part_idx=part_i*8+k,.home_x=ox+part->x,.home_z=oz+part->z,
            .x = bx[k], .z = bz[k], .entry_x = ex[k], .entry_z = ez[k],
            .yaw = atan2f(-dx, dz)
        });
    }
}

static void extract_room_door(QlcgCampNavCache *nav, int cx, int cz,
                              float ox, float oz, uint16_t part_i,
                              const QlcgSettlementPart *parts,int count,const QlcgSettlementPart *part,
                              const QlcgBuildingModel *m,int work_start,bool custom) {
    float in_x = ox + part->x, in_z = oz + part->z;
    int entrance_index=nav->slot_count;
    unsigned mode=custom?ENTRY_WORK:0;
    bool has_door=false;
    for(int i=part_i+1;i<count;i++) {
        const QlcgSettlementPart *door=parts+i;
        if(door->parent!=part_i) continue;
        const QlcgBuildingModel *model=qlcg_lot_model(door->model);
        if(!model || model->kind!=QLCG_BUILDING_DOOR) continue;
        has_door=true;
        if(!door->planned && !door->work_left)
            extract_entrances(nav,cx,cz,ox,oz,(uint16_t)i,door,model,mode|ENTRY_SEALED,part_i,part);
    }
    if(nav->slot_count==entrance_index &&
       !extract_entrances(nav,cx,cz,ox,oz,part_i,part,m,mode|ENTRY_BUILTIN|ENTRY_SEALED,part_i,part) &&
       !has_door && qlcg_lot_default_door(part->model)<0)
        extract_entrances(nav,cx,cz,ox,oz,part_i,part,m,mode,part_i,part);
    const bool authored=nav->slot_count>entrance_index;
    if(work_start<entrance_index && authored) {
        BuildingCollider collider;
        if(qlcg_building_collider_at(m,0,&collider)) {
            float floor=0;
            for(int i=work_start;i<entrance_index;i++) {
                QlcgAffordance *slot=nav->slots+i;
                if(slot->kind!=AFF_WORKBENCH) continue;
                slot->work_door=entrance_index+1;
                floor=fmaxf(floor,slot->work_foot_y-(slot->work_has_foot_y?part->base_y:0));
            }
            add_model_obstacles(nav,cx,cz,ox,oz,part,m,floor);
            return;
        }
    }
    float hx = 0.5f * (m->bounds_max[0] - m->bounds_min[0]) * part->scale;
    float hz = 0.5f * (m->bounds_max[2] - m->bounds_min[2]) * part->scale;
    if (fabsf(sinf(part->yaw)) > 0.707f) {
        float t = hx;
        hx = hz;
        hz = t;
    }
    if (hx > 0.25f && hz > 0.25f) {
        QlcgNavObstacle obstacle={
            .cx = cx, .cz = cz, .x = in_x, .z = in_z,
            .half_x = fmaxf(0.4f, hx - 0.15f), .half_z = fmaxf(0.4f, hz - 0.15f)
        };
        if(authored && nav->slot_count>entrance_index) {
            const QlcgAffordance *entry=nav->slots+entrance_index;
            float side_x=-sinf(entry->yaw),side_z=cosf(entry->yaw);
            bool axis_x=fabsf(side_x)>fabsf(side_z);
            float side=axis_x?side_x:side_z;
            float *center=axis_x?&obstacle.x:&obstacle.z;
            float *half=axis_x?&obstacle.half_x:&obstacle.half_z;
            float approach=axis_x?entry->entry_x:entry->entry_z;
            float old_edge=*center+copysignf(*half,side);
            float intrusion=(old_edge-approach)*copysignf(1.f,side)+.38f;
            float clip=qlcg_clampf(intrusion,0.f,2.f*(*half)-.8f)*.5f;
            *center-=copysignf(clip,side);
            *half-=clip;
        }
        push_obs(nav,obstacle);
    }
}

static void add_field_point(QlcgCampNavCache *nav,int cx,int cz,float ox,float oz,uint16_t plot,
                            const QlcgFarmWorkPoint *point,float fallback_yaw,const QlcgSettlementPart *part) {
    float dx=point->target[0]-point->foot[0],dz=point->target[2]-point->foot[2];
    float height=point->target[1]-point->foot[1];
    if(!isfinite(point->foot[0]) || !isfinite(point->foot[2]) ||
       !(fabsf(point->foot[1])<=.32f) || !(height>=0 && height<=1.8f) ||
       !(hypotf(dx,dz)<=1.15f)) return;
    float foot_y=point->foot[1];
    bool anchored=part && (part->flags&QLCG_PART_ANCHOR);
    if(anchored) {
        foot_y+=part->base_y+(point->foot[0]-part->x)*part->slope_x+(point->foot[2]-part->z)*part->slope_z;
        height+=dx*part->slope_x+dz*part->slope_z;
    }
    float x=ox+point->foot[0],z=oz+point->foot[2];
    push_slot(nav,(QlcgAffordance){
        .kind=AFF_FIELD_WORK,.capacity=1,.cx=cx,.cz=cz,.part_idx=plot,
        .x=x,.z=z,.entry_x=x,.entry_z=z,.yaw=fabsf(dx)+fabsf(dz)>.001f?atan2f(dx,dz):fallback_yaw,
        .work_dx=dx,.work_height=height,.work_dz=dz,.work_terrain_target=!part,
        .work_has_foot_y=anchored,.work_foot_y=foot_y,
        .work_has_model_base=part&&!anchored,.work_flat_model_base=part&&(part->flags&QLCG_PART_FLAT),
        .work_base_dx=part?part->x-point->foot[0]:0,.work_base_dz=part?part->z-point->foot[2]:0
    });
}

static void extract_primary_entrance(const MacroWorld *w,QlcgCampNavCache *nav,int cx,int cz,float ox,float oz,
                                     const QlcgLot *lot,int index,const QlcgBuildingModel *model) {
    const QlcgSettlementPart *door=lot->parts+index;
    if (!qlcg_lot_entrance_ready(lot,index)) return;
    int x=cx-lot->offset_x,z=cz-lot->offset_z;
    if (!qlcg_claims_canonical(w,&x,z)) return;
    int anchor=find_chunk(nav,x,z);
    if (anchor<0 || nav->chunks[anchor].custom_home_slot) return;
    int slot=nav->slot_count;
    extract_entrances(nav,cx,cz,ox,oz,(uint16_t)index,door,model,door->parent>=0?ENTRY_SEALED:0,QLCG_CUSTOM_HOME_PART,door);
    if (slot==nav->slot_count) return;
    nav->chunks[anchor].custom_home_slot=slot+1;
    nav->slots[slot].custom_home_chunk=anchor;
}

static void extract_parts(const MacroWorld *w,QlcgCampNavCache *nav, int cx, int cz,
                          float ox, float oz, const QlcgSettlementPart *parts,
                          int count, const QlcgLot *lot, bool lot_ready) {
    const bool custom=lot && lot->type==LOT_CUSTOM;
    for (int i = 0; i < count; i++) {
        QlcgSettlementPart part = parts[i];
        if (lot && !qlcg_lot_scene_part(parts, i, &part)) continue;
        const QlcgBuildingModel *m = qlcg_lot_model(part.model);
        if (!m) continue;
        bool unfinished = part.work_left > 0 || !lot_ready;
        if (unfinished) {
            float rad = fmaxf(fabsf(m->bounds_max[0]), fabsf(m->bounds_max[2])) * part.scale + 0.75f;
            float wx = ox + part.x, wz = oz + part.z + rad;
            push_slot(nav, (QlcgAffordance){
                .kind = AFF_WORKSITE, .perm = AFF_PERM_ALL, .capacity = 2,
                .cx = cx, .cz = cz, .part_idx = (uint16_t)i,
                .x = wx, .z = wz, .entry_x = wx, .entry_z = wz, .yaw = 3.1415926f
            });
            continue;
        }
        if (custom && part.primary_entrance) extract_primary_entrance(w,nav,cx,cz,ox,oz,lot,i,m);
        bool is_seat_furn = qlcg_lot_is_seat(part.model);
        int work_start=nav->slot_count;
        const QlcgSettlementPart *base=part.parent>=0 && part.parent<i?parts+part.parent:&part;
        bool workbench=!part.planned && add_workbench_slots(nav,cx,cz,ox,oz,(uint16_t)i,&part,base,m);
        if(!part.planned && (is_seat_furn || (workbench && m->kind!=QLCG_BUILDING_ROOM)))
            add_model_obstacles(nav,cx,cz,ox,oz,&part,m,.235f);
        bool seat_emitted = false;
        float fire_lx = part.x, fire_lz = part.z;
        bool has_fire = false;
        bool allows_hearth = qlcg_building_item_allows_hearth(part.model);
        for (int j = 0; j < m->socket_count; j++) {
            const QlcgBuildingSocket *sk = m->sockets + j;
            float sx, sz, syaw;
            if (allows_hearth && qlcg_settlement_fire_socket(sk->name)) {
                sock_world(&part,sk->position,sk->quaternion,&sx,&sz,NULL);
                fire_lx = sx;
                fire_lz = sz;
                has_fire = true;
                add_hearth_ring(nav, cx, cz, ox + sx, oz + sz);
            } else if (qlcg_settlement_seat_socket(sk->name) != QLCG_SEAT_NONE) {
                sock_world(&part,sk->position,sk->quaternion,&sx,&sz,&syaw);
                seat_emitted = true;
                push_slot(nav, (QlcgAffordance){
                    .kind = is_seat_furn ? AFF_SEAT_FREE : AFF_SEAT_SOCKET,
                    .perm = is_seat_furn ? AFF_PERM_NAMED_ONLY : AFF_PERM_ALL,
                    .capacity = 1, .cx = cx, .cz = cz, .part_idx = (uint16_t)i,
                    .x = ox + sx, .z = oz + sz, .entry_x = ox + sx, .entry_z = oz + sz,
                    .yaw = QLCG_PI - syaw
                });
            } else if(!part.planned && (sk->plant_model || part.planting_count)) {
                QlcgFarmWorkPoint local,point;
                if(qlcg_farm_planter_part_work(&part,m,j,nav->planter_season,&local)) {
                    double foot[]={local.foot[0],local.foot[1],local.foot[2]};
                    double target[]={local.target[0],local.target[1],local.target[2]};
                    sock_world(&part,foot,NULL,&point.foot[0],&point.foot[2],NULL);
                    sock_world(&part,target,NULL,&point.target[0],&point.target[2],NULL);
                    point.foot[1]=part.y+local.foot[1]*part.scale;
                    point.target[1]=part.y+local.target[1]*part.scale;
                    add_field_point(nav,cx,cz,ox,oz,UINT16_MAX,&point,-part.yaw,base);
                }
            }
        }
        if (is_seat_furn && !seat_emitted) {
            push_slot(nav, (QlcgAffordance){
                .kind = AFF_SEAT_FREE, .perm = AFF_PERM_NAMED_ONLY, .capacity = 1,
                .cx = cx, .cz = cz, .part_idx = (uint16_t)i,
                .x = ox + part.x, .z = oz + part.z,
                .entry_x = ox + part.x, .entry_z = oz + part.z,
                .yaw = QLCG_PI - part.yaw
            });
        }
        if (!part.planned && m->kind == QLCG_BUILDING_ROOM) {
            if (qlcg_flag_plot_level(part.model) >= 0) {
                extract_flag_plot_doors(nav, cx, cz, ox, oz, (uint16_t)i, &part, m,
                                        fire_lx, fire_lz, has_fire);
            } else {
                extract_room_door(nav,cx,cz,ox,oz,(uint16_t)i,parts,count,&part,m,workbench?work_start:nav->slot_count,custom);
            }
        } else if(!part.planned && part.parent>=0 && part.parent<i) {
            const QlcgBuildingItem *fixture=qlcg_building_item_from_handle(part.model);
            if(fixture && (fixture->category==QLCG_ITEM_WALL || fixture->category==QLCG_ITEM_PILLAR)) {
                add_model_obstacles(nav,cx,cz,ox,oz,&part,m,0);
            } else if(!custom && fixture && fixture->category==QLCG_ITEM_DOOR && !parts[part.parent].planned) {
                const QlcgBuildingItem *host=qlcg_building_item_from_handle(parts[part.parent].model);
                if(host && host->category==QLCG_ITEM_WALL)
                    extract_entrances(nav,cx,cz,ox,oz,(uint16_t)i,&part,m,ENTRY_SEALED,(uint16_t)i,&part);
            }
        } else if (qlcg_lot_is_wall(part.model)) {
            float hx = 0.5f * (m->bounds_max[0] - m->bounds_min[0]) * part.scale;
            float hz = 0.5f * (m->bounds_max[2] - m->bounds_min[2]) * part.scale;
            if (fabsf(sinf(part.yaw)) > 0.707f) {
                float t = hx;
                hx = hz;
                hz = t;
            }
            push_obs(nav, (QlcgNavObstacle){
                .cx = cx, .cz = cz, .x = ox + part.x, .z = oz + part.z,
                .half_x = fmaxf(0.3f, hx), .half_z = fmaxf(0.3f, hz)
            });
        } else if(!part.planned) {
            const QlcgBuildingItem *item=qlcg_building_item_from_handle(part.model);
            if(item && (item->category==QLCG_ITEM_WALL || item->category==QLCG_ITEM_PILLAR))
                add_model_obstacles(nav,cx,cz,ox,oz,&part,m,0);
        }
    }
}

static bool has_slot_near(const QlcgCampNavCache *nav, QlcgAffordanceKind kind, float x, float z, float r) {
    for (int i = 0; i < nav->slot_count; i++) {
        if (nav->slots[i].kind == kind && hypotf(nav->slots[i].x - x, nav->slots[i].z - z) < r)
            return true;
    }
    return false;
}

static bool edge_blocked(const QlcgCampNavCache *nav, int ci, float px, float pz) {
    const QlcgNavChunk *c = nav->chunks + ci;
    for (int k = 0; k < c->obs_count; k++) {
        const QlcgNavObstacle *o = nav->obstacles + c->obs_start + k;
        float x=px-o->x,z=pz-o->z,c=cosf(o->yaw),s=sinf(o->yaw);
        if (fabsf(c*x+s*z) < o->half_x + 0.5f && fabsf(-s*x+c*z) < o->half_z + 0.5f)
            return true;
    }
    return false;
}

typedef struct {
    const MacroWorld *world;
    QlcgCampNavCache *nav;
    const QlcgNavChunk *chunk;
    const QlcgBuildingModel *model;
} PlacedWorkbenches;

static void placed_workbench(float x,float z,int kind,int state,void *context) {
    (void)kind;(void)state;
    PlacedWorkbenches *work=context;
    const QlcgNavChunk *chunk=work->chunk;
    QlcgSettlementPart part={
        .x=qlcg_camp_wrap_dx(work->world,x-work->nav->flag_x)-chunk->center_x,
        .z=z-work->nav->flag_z-chunk->center_z,.scale=QLCG_WORKBENCH_SCALE,.flags=QLCG_PART_FLAT
    };
    if(add_workbench_slots(work->nav,chunk->cx,chunk->cz,chunk->center_x,chunk->center_z,
                           UINT16_MAX,&part,&part,work->model))
        add_model_obstacles(work->nav,chunk->cx,chunk->cz,chunk->center_x,chunk->center_z,&part,work->model,.235f);
}

static bool work_point_clear(const QlcgCampNavCache *nav,float x,float z) {
    const float clearance=.22f;
    for(int c=0;c<nav->chunk_count;c++) {
        const QlcgNavChunk *chunk=nav->chunks+c;
        if(fabsf(x-chunk->center_x)>chunk->obs_extent_x+clearance ||
           fabsf(z-chunk->center_z)>chunk->obs_extent_z+clearance) continue;
        for(int i=chunk->obs_start;i<chunk->obs_start+chunk->obs_count;i++) {
            const QlcgNavObstacle *o=nav->obstacles+i;
            float dx=x-o->x,dz=z-o->z,c=cosf(o->yaw),s=sinf(o->yaw);
            if(fabsf(dx*c+dz*s)<o->half_x+clearance && fabsf(-dx*s+dz*c)<o->half_z+clearance) return false;
        }
    }
    return true;
}

static bool work_lane_clear(const QlcgCampNavCache *nav,float x,float z,float to_x,float to_z) {
    int steps=(int)ceilf(10.f*hypotf(to_x-x,to_z-z));
    if(!steps) return work_point_clear(nav,x,z);
    for(int i=0;i<=steps;i++) {
        float t=(float)i/(float)steps;
        if(!work_point_clear(nav,x+(to_x-x)*t,z+(to_z-z)*t)) return false;
    }
    return true;
}

static void check_production_slots(QlcgCampNavCache *nav) {
    for(int i=0;i<nav->slot_count;i++) {
        QlcgAffordance *slot=nav->slots+i;
        if(slot->kind!=AFF_WORKBENCH && slot->kind!=AFF_FIELD_WORK) continue;
        if(!work_lane_clear(nav,slot->x,slot->z,slot->entry_x,slot->entry_z)) {
            slot->capacity=0;
            continue;
        }
        if(slot->kind!=AFF_WORKBENCH) continue;
        if(slot->work_door) {
            const QlcgAffordance *door=nav->slots+slot->work_door-1;
            bool clear=door->sealed_entrance?work_point_clear(nav,door->entry_x,door->entry_z):
                work_lane_clear(nav,door->x,door->z,door->entry_x,door->entry_z);
            if(!clear) {
                slot->capacity=0;
                continue;
            }
        }
        for(int j=0;j<i;j++) {
            const QlcgAffordance *other=nav->slots+j;
            if(other->kind==AFF_WORKBENCH && other->capacity &&
               hypotf(slot->x-other->x,slot->z-other->z)<.48f) {slot->capacity=0;break;}
        }
        nav->workbench_count+=slot->capacity!=0;
    }
}

static void build_portals(const MacroWorld *w, QlcgCampNavCache *nav) {
    static const int dirs[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (int i = 0; i < nav->chunk_count; i++) {
        nav->chunks[i].portal_start = nav->portal_count;
        int cx = nav->chunks[i].cx, cz = nav->chunks[i].cz;
        for (int d = 0; d < 4; d++) {
            int ncx = cx + dirs[d][0], ncz = cz + dirs[d][1];
            qlcg_claims_canonical(w, &ncx, ncz);
            int nb = find_chunk(nav, ncx, ncz);
            if (nb < 0 || nb == i) continue;
            float px = nav->chunks[i].center_x + dirs[d][0] * (CHUNK_SIZE * 0.5f);
            float pz = nav->chunks[i].center_z + dirs[d][1] * (CHUNK_SIZE * 0.5f);
            if (edge_blocked(nav, i, px, pz) || edge_blocked(nav, nb, px, pz)) {
                px += dirs[d][1] * 4.5f;
                pz += dirs[d][0] * 4.5f;
            }
            push_portal(nav, (QlcgNavPortal){.to_chunk = nb, .x = px, .z = pz});
        }
        nav->chunks[i].portal_count = nav->portal_count - nav->chunks[i].portal_start;
    }
}

static void rebuild_nav(const MacroWorld *w,const TerritoryFaction *f,QlcgCampNavCache *nav,
                        const QlcgFarmPlot *farms,int farm_count,const QlcgConstructionCrew *crew) {
    float altar_x = 0, altar_z = 0;
    bool has_altar = qlcg_lot_altar(w, f, &altar_x, &altar_z);
    int altar_cx=(int)floorf((f->wx+altar_x)/CHUNK_SIZE);
    int altar_cz=(int)floorf((f->wz+altar_z)/CHUNK_SIZE);
    if (has_altar) has_altar=qlcg_claims_canonical(w,&altar_cx,altar_cz);
    nav->altar_slot=-1;
    for (int ci = 0; ci < nav->chunk_count; ci++) {
        QlcgNavChunk *nc = nav->chunks + ci;
        nc->slot_start = nav->slot_count;
        nc->obs_start = nav->obs_count;
        float ox = nc->center_x, oz = nc->center_z;
        const QlcgLot *lot = qlcg_lot_local(w, nc->cx, nc->cz);
        if (lot && lot->count > 0) {
            bool ready = lot->type != LOT_FLAG || lot->flag_phase == QLCG_FLAG_READY;
            extract_parts(w,nav,nc->cx,nc->cz,ox,oz,lot->parts,lot->count,lot,ready);
        } else if (nc->cx == f->cx && nc->cz == f->cz) {
            QlcgSettlementPart gen[QLCG_SETTLEMENT_PARTS];
            int cnt = qlcg_settlement_layout(f, gen);
            extract_parts(w,nav,nc->cx,nc->cz,ox,oz,gen,cnt,NULL,true);
        }
        if(qlcg_chd_workbench_count(w,nc->cx,nc->cz)) {
            const QlcgBuildingModel *model=qlcg_building_model_find_info(QLCG_WORKBENCH_MODEL);
            if(model) {
                PlacedWorkbenches work={w,nav,nc,model};
                qlcg_chd_visit_workbenches(w,nc->cx,nc->cz,placed_workbench,&work);
            }
        }
        for (int p = 0; p < farm_count; p++) {
            int fcx = farms[p].cx, fcz = farms[p].cz;
            qlcg_claims_canonical(w, &fcx, fcz);
            if (fcx == nc->cx && fcz == nc->cz) {
                for(unsigned station=0;station<2;station++) {
                    QlcgFarmWorkPoint point;
                    if(qlcg_farm_plot_work(farms+p,station,&point))
                        add_field_point(nav,nc->cx,nc->cz,ox,oz,(uint16_t)farms[p].plot,&point,farms[p].yaw,NULL);
                }
            }
        }
        if (crew) {
            for (int k = 0; k < QLCG_CIV_POP_MAX; k++) {
                if (!(crew->slots & (1u << k))) continue;
                int wcx = crew->workers[k].cx, wcz = crew->workers[k].cz;
                qlcg_claims_canonical(w, &wcx, wcz);
                if (wcx == nc->cx && wcz == nc->cz) {
                    float wx = ox + crew->workers[k].x, wz = oz + crew->workers[k].z;
                    push_slot(nav, (QlcgAffordance){
                        .kind = AFF_WORKSITE, .perm = AFF_PERM_ALL, .capacity = 1,
                        .cx = nc->cx, .cz = nc->cz, .part_idx = (uint16_t)k,
                        .x = wx, .z = wz, .entry_x = wx, .entry_z = wz, .yaw = crew->workers[k].yaw
                    });
                }
            }
        }
        if (has_altar && altar_cx == nc->cx && altar_cz == nc->cz) {
            nav->altar_slot=nav->slot_count;
            push_slot(nav, (QlcgAffordance){
                .kind = AFF_ALTAR, .perm = AFF_PERM_ALL, .capacity = QLCG_ALTAR_CAPACITY,
                .cx = nc->cx, .cz = nc->cz, .part_idx = 0,
                .x = altar_x, .z = altar_z, .entry_x = altar_x, .entry_z = altar_z
            });
        }
        if (nc->cx == f->cx && nc->cz == f->cz) {
            if (nav->chair_generated && qlcg_camp_seat_at(nav,nav->chair_x,nav->chair_z,.35f)<0) {
                push_slot(nav, (QlcgAffordance){
                    .kind=AFF_SEAT_SOCKET,.perm=AFF_PERM_ALL,.capacity=1,.cx=nc->cx,.cz=nc->cz,
                    .part_idx=UINT16_MAX,.x=nav->chair_x,.z=nav->chair_z,.entry_x=nav->chair_x,
                    .entry_z=nav->chair_z,.yaw=QLCG_PI-nav->chair_yaw
                });
            }
            if (!has_slot_near(nav, AFF_HEARTH, 0, 0, 4.f))
                add_hearth_ring(nav, nc->cx, nc->cz, 0, 0);
            for (int gs = 0; gs < 2; gs++) {
                float gx = gs == 0 ? 1.85f : -1.85f, gz = 1.45f;
                push_slot(nav, (QlcgAffordance){
                    .kind = AFF_SEAT_FREE, .perm = AFF_PERM_NAMED_ONLY, .capacity = 1,
                    .cx = nc->cx, .cz = nc->cz, .part_idx = (uint16_t)gs,
                    .x = gx, .z = gz, .entry_x = gx, .entry_z = gz, .yaw = 3.1415926f
                });
            }
            push_slot(nav, (QlcgAffordance){
                .kind = AFF_GRANARY, .perm = AFF_PERM_ALL, .capacity = 4,
                .cx = nc->cx, .cz = nc->cz, .x = 0.8f, .z = -0.8f, .entry_x = 0.8f, .entry_z = -0.8f
            });
            static const float guards[4][2] = {{0,9.f},{9.f,0},{0,-9.f},{-9.f,0}};
            for (int g = 0; g < 4; g++) {
                push_slot(nav, (QlcgAffordance){
                    .kind = AFF_WATCH_POST, .perm = AFF_PERM_ALL, .capacity = 1,
                    .cx = nc->cx, .cz = nc->cz, .part_idx = (uint16_t)g,
                    .x = guards[g][0], .z = guards[g][1],
                    .entry_x = guards[g][0], .entry_z = guards[g][1]
                });
            }
        }
        nc->slot_count = nav->slot_count - nc->slot_start;
        nc->obs_count = nav->obs_count - nc->obs_start;
        for (int i=nc->obs_start;i<nav->obs_count;i++) {
            const QlcgNavObstacle *obs=nav->obstacles+i;
            float c=fabsf(cosf(obs->yaw)),s=fabsf(sinf(obs->yaw));
            nc->obs_extent_x=fmaxf(nc->obs_extent_x,fabsf(obs->x-ox)+c*obs->half_x+s*obs->half_z);
            nc->obs_extent_z=fmaxf(nc->obs_extent_z,fabsf(obs->z-oz)+s*obs->half_x+c*obs->half_z);
        }
        if (nav->build_failed) return;
    }
    check_production_slots(nav);
    build_portals(w, nav);
}

void qlcg_camp_nav_free(QlcgCampNavCache *nav) {
    if (!nav) return;
    free(nav->slots);
    free(nav->obstacles);
    free(nav->chunks);
    free(nav->portals);
    free(nav->route_steps);
    free(nav);
}

static bool same_claims(const MacroWorld *w,const TerritoryFaction *f,const QlcgCampNavCache *nav,bool flag_claimed) {
    if (nav->flag_claimed!=flag_claimed ||
        nav->chunk_count!=qlcg_claims_count(w,f->id)+!flag_claimed) return false;
    for (int i=1;i<nav->chunk_count;i++) {
        const QlcgChunkClaim *claim=qlcg_claims_at(w,nav->chunks[i].cx,nav->chunks[i].cz);
        if (!claim || claim->faction!=f->id) return false;
    }
    return true;
}

static int remap_slot(const QlcgCampNavCache *next,const QlcgCampNavCache *old,int slot) {
    if (slot<0 || slot>=old->slot_count) return -1;
    const QlcgAffordance *prior=old->slots+slot;
    if (prior->kind==AFF_RABBIT_HOLE && prior->home_part_idx==QLCG_CUSTOM_HOME_PART)
        return qlcg_camp_home_at(next,qlcg_camp_home_address(old,slot));
    int chunk=find_chunk(next,prior->cx,prior->cz);
    if (chunk<0) return -1;
    const QlcgNavChunk *area=next->chunks+chunk;
    float x=prior->x+old->flag_x-next->flag_x,z=prior->z+old->flag_z-next->flag_z;
    float home_x=prior->home_x+old->flag_x-next->flag_x,home_z=prior->home_z+old->flag_z-next->flag_z;
    int replacement=-1;
    float replacement_dist=INFINITY;
    for (int i=area->slot_start;i<area->slot_start+area->slot_count;i++) {
        const QlcgAffordance *s=next->slots+i;
        if(s->kind!=prior->kind || s->perm!=prior->perm) continue;
        if(prior->kind==AFF_RABBIT_HOLE &&
           (s->home_part_idx==QLCG_CUSTOM_HOME_PART || fabsf(s->home_x-home_x)>=.02f || fabsf(s->home_z-home_z)>=.02f))
            continue;
        if (fabsf(s->x-x)<.02f && fabsf(s->z-z)<.02f &&
            fabsf((s->entry_x-s->x)-(prior->entry_x-prior->x))<.02f &&
            fabsf((s->entry_z-s->z)-(prior->entry_z-prior->z))<.02f) return i;
        if(prior->kind==AFF_RABBIT_HOLE && s->home_part_idx==prior->home_part_idx) {
            float distance=hypotf(s->x-x,s->z-z);
            if(distance<replacement_dist) {
                replacement=i;
                replacement_dist=distance;
            }
        }
    }
    return replacement;
}

static void remap_residents(const QlcgCampNavCache *next,const QlcgCampNavCache *old,QlcgDollLifeCamp *camp) {
    for (int i=0;i<QLCG_LIFE_RESIDENTS;i++) if (camp->active_slots&(1u<<i)) {
        QlcgDollLifeResident *r=camp->residents+i;
        r->seat_slot=remap_slot(next,old,r->seat_slot);
        if(r->work_lease) {
            int prior_work=r->work_lease-1;
            int station=remap_slot(next,old,prior_work);
            if(r->work_approach>=2 && prior_work<old->slot_count) {
                int entry=old->slots[prior_work].work_door-1;
                if(entry>=0 && old->slots[entry].sealed_entrance) {
                    r->x=old->slots[entry].entry_x+old->flag_x-next->flag_x;
                    r->z=old->slots[entry].entry_z+old->flag_z-next->flag_z;
                }
            }
            r->work_lease=station>=0 && next->slots[station].capacity?station+1:0;
            r->work_approach=0;
            r->work.active=false;
            if(!r->work_lease) {
                r->moving=false;
                r->routine_state=DOLL_STATE_IDLE;
            }
        }
        int prior_home=r->home_slot;
        r->home_slot=remap_slot(next,old,prior_home);
        r->nav_count=r->nav_index=0;
        if (r->home_slot>=0) {
            const QlcgAffordance *home=next->slots+r->home_slot;
            if (r->home_bound) qlcg_camp_bind_home(next,r->home_slot,r);
            if (home->home_part_idx==QLCG_CUSTOM_HOME_PART && r->indoor && !r->placed && !r->controlled) {
                r->x=home->x;r->z=home->z;
            }
        } else if (prior_home>=0 && r->home_slot<0) {
            r->home_bound=false;
            if (r->indoor && !r->placed && prior_home<old->slot_count) {
                r->x=old->slots[prior_home].entry_x+old->flag_x-next->flag_x;
                r->z=old->slots[prior_home].entry_z+old->flag_z-next->flag_z;
                r->indoor=false;
            }
        }
    }
}

QlcgCampNavCache *qlcg_camp_nav_sync(const MacroWorld *w, const TerritoryFaction *f,
                                     QlcgDollLifeCamp *camp) {
    if (!w || !f || !camp) return NULL;
    QlcgCampNavCache *old=camp->nav;
    int planter_season=w->plant_season_forced && w->plant_calendar?w->plant_calendar->season_index:
        qlcg_climate_season_index(w,f->flag_cell,w->plant_calendar);
    uint32_t farms_rev = qlcg_civ_farms_revision(w);
    bool same_anchor=old && old->chunk_count>0 && old->faction_id==f->id &&
        old->chunks[0].cx==f->cx && old->chunks[0].cz==f->cz &&
        old->flag_x==f->wx && old->flag_z==f->wz && old->planter_season==planter_season &&
        old->chair_generated==camp->chair_generated &&
        old->chair_x==camp->chair_x && old->chair_z==camp->chair_z && old->chair_yaw==camp->chair_yaw;
    if (same_anchor && old->territory_revision==w->territory_revision && old->farms_revision==farms_rev &&
        old->construction_revision==w->construction_revision && old->surface_revision==w->surface_revision) return old;

    const QlcgChunkClaim *flag=qlcg_claims_at(w,f->cx,f->cz);
    bool flag_claimed=flag && flag->faction==f->id;
    QlcgFarmPlot farms[QLCG_CIV_FARMS];
    int farm_count=qlcg_civ_farms(w,f,farms,QLCG_CIV_FARMS);
    for(int i=0;i<farm_count;i++) {
        QlcgFarmPlot *plot=farms+i;
        if((!f->is_player || plot->seasonal_garden) && w->plant_calendar) {
            int cell=qlcg_world_cell_at_wxz(w,(plot->cx+.5f)*CHUNK_SIZE,(plot->cz+.5f)*CHUNK_SIZE);
            plot->season=w->plant_season_forced?w->plant_calendar->season_index:
                qlcg_climate_season_index(w,cell,w->plant_calendar);
        }
        plot->season=qlcg_farm_crop_season(plot,f->is_player);
    }
    const QlcgConstructionCrew *crew=qlcg_civ_construction_crew(w,f);
    uint32_t work=work_signature(farms,farm_count,crew);
    if (same_anchor && work==old->work_signature && same_claims(w,f,old,flag_claimed) &&
        compute_lot_sig(w,old)==old->lot_signature) {
        old->territory_revision=w->territory_revision;old->farms_revision=farms_rev;
        old->construction_revision=w->construction_revision;
        old->surface_revision=w->surface_revision;
        return old;
    }

    QlcgCampNavCache *nav=calloc(1,sizeof(*nav));
    if (!nav) return old;
    nav->faction_id=f->id;nav->flag_claimed=flag_claimed;
    nav->planter_season=planter_season;
    nav->flag_x=f->wx;nav->flag_z=f->wz;nav->chair_generated=camp->chair_generated;
    nav->chair_x=camp->chair_x;nav->chair_z=camp->chair_z;nav->chair_yaw=camp->chair_yaw;
    float flag_x=flag_claimed?qlcg_camp_wrap_dx(w,(f->cx+.5f)*CHUNK_SIZE-f->wx):0.f;
    float flag_z=flag_claimed?(f->cz+.5f)*CHUNK_SIZE-f->wz:0.f;
    push_chunk(nav,f->cx,f->cz,flag_x,flag_z);
    size_t claim_count;
    const QlcgChunkClaim *claims=qlcg_claims_list(w,&claim_count);
    for (const QlcgChunkClaim *claim=qlcg_claims_first(w,f->id);claim && !nav->build_failed;
         claim=claim->next?claims+claim->next-1:NULL) {
        if (claim==flag) continue;
        float x=qlcg_camp_wrap_dx(w,(claim->cx+.5f)*CHUNK_SIZE-f->wx);
        float z=(claim->cz+.5f)*CHUNK_SIZE-f->wz;
        push_chunk(nav,claim->cx,claim->cz,x,z);
    }
    if (!nav->build_failed) rebuild_nav(w,f,nav,farms,farm_count,crew);
    if (nav->build_failed) {qlcg_camp_nav_free(nav);return old;}
    nav->territory_revision=w->territory_revision;nav->farms_revision=farms_rev;
    nav->construction_revision=w->construction_revision;
    nav->surface_revision=w->surface_revision;
    nav->lot_signature=compute_lot_sig(w,nav);nav->work_signature=work;
    if (old) {
        remap_residents(nav,old,camp);
        qlcg_camp_nav_free(old);
    }
    camp->nav=nav;
    return nav;
}

void qlcg_camp_nav_clear_usage(QlcgCampNavCache *nav) {
    if (!nav) return;
    if (++nav->usage_epoch==0) {
        for (int i=0;i<nav->slot_count;i++) {
            nav->slots[i].used=0;nav->slots[i].usage_epoch=0;
        }
    }
}

static int slot_used(const QlcgCampNavCache *nav,const QlcgAffordance *s) {
    return nav->usage_epoch==s->usage_epoch?s->used:0;
}

bool qlcg_camp_nav_mark_used(QlcgCampNavCache *nav, int slot_idx, uint32_t owner_id) {
    if (!nav || slot_idx < 0 || slot_idx >= nav->slot_count) return false;
    QlcgAffordance *s=nav->slots+slot_idx;
    int used=slot_used(nav,s);
    for (int i=0;i<used;i++) if (s->owners[i]==owner_id) return true;
    if (used>=s->capacity || used>=(int)(sizeof(s->owners)/sizeof(*s->owners))) return false;
    s->usage_epoch=nav->usage_epoch;s->used=(uint8_t)(used+1);s->owners[used]=owner_id;
    return true;
}

void qlcg_camp_nav_release_slot(QlcgCampNavCache *nav,int slot_idx,uint32_t owner_id) {
    if (!nav || slot_idx<0 || slot_idx>=nav->slot_count) return;
    QlcgAffordance *s=nav->slots+slot_idx;
    for (int i=0;i<slot_used(nav,s);i++) if (s->owners[i]==owner_id) {
        s->owners[i]=s->owners[--s->used];
        return;
    }
}

static bool slot_allowed(const QlcgCampNavCache *nav,const QlcgAffordance *s,
                         QlcgAffordanceKind kind,bool named,uint32_t self_id) {
    if (s->kind != kind) return false;
    if (s->perm == AFF_PERM_NAMED_ONLY && !named) return false;
    int used=slot_used(nav,s);
    if (used<s->capacity) return true;
    for (int i=0;self_id && i<used;i++) if (s->owners[i]==self_id) return true;
    return false;
}

int qlcg_camp_seat_at(const QlcgCampNavCache *nav,float x,float z,float radius) {
    if (!nav) return -1;
    int best=-1;
    float distance=radius*radius;
    for (int i=0;i<nav->slot_count;i++) {
        const QlcgAffordance *s=nav->slots+i;
        if (s->kind!=AFF_SEAT_SOCKET && s->kind!=AFF_SEAT_FREE) continue;
        float dx=s->x-x,dz=s->z-z,d2=dx*dx+dz*dz;
        if (d2<distance) {best=i;distance=d2;}
    }
    return best;
}

int qlcg_camp_workbench_at(const QlcgCampNavCache *nav,float x,float z,float radius) {
    if(!nav || !nav->workbench_count) return -1;
    int best=-1;
    float distance=radius*radius;
    for(int i=0;i<nav->slot_count;i++){
        const QlcgAffordance *slot=nav->slots+i;
        if(slot->kind!=AFF_WORKBENCH || !slot->capacity) continue;
        float dx=slot->x-x,dz=slot->z-z,d2=dx*dx+dz*dz;
        if(d2<distance){best=i;distance=d2;}
    }
    return best;
}

static int find_slot(const QlcgCampNavCache *nav, QlcgAffordanceKind kind, int part, bool named,
                        float from_x, float from_z, uint32_t self_id,
                        float avoid_x, float avoid_z) {
    if (!nav || !nav->slot_count) return -1;
    int home_ci = -1;
    float best_cd = 1e9f;
    for (int c = 0; c < nav->chunk_count; c++) {
        float d = hypotf(nav->chunks[c].center_x - from_x, nav->chunks[c].center_z - from_z);
        if (d < best_cd) {
            best_cd = d;
            home_ci = c;
        }
    }
    int best = -1;
    float best_score = 1e9f;
    if (home_ci >= 0) {
        const QlcgNavChunk *hc = nav->chunks + home_ci;
        for (int i = hc->slot_start; i < hc->slot_start + hc->slot_count; i++) {
            const QlcgAffordance *s = nav->slots + i;
            if ((part>=0 && s->part_idx!=part) || !slot_allowed(nav,s,kind,named,self_id)) continue;
            if (hypotf(s->x - avoid_x, s->z - avoid_z) < 0.25f) continue;
            float d = hypotf(s->entry_x - from_x, s->entry_z - from_z);
            if (d < best_score) {
                best_score = d;
                best = i;
            }
        }
        if (best >= 0) return best;
    }
    for (int i = 0; i < nav->slot_count; i++) {
        const QlcgAffordance *s = nav->slots + i;
        if ((part>=0 && s->part_idx!=part) || !slot_allowed(nav,s,kind,named,self_id)) continue;
        if (hypotf(s->x - avoid_x, s->z - avoid_z) < 0.25f) continue;
        float d = hypotf(s->entry_x - from_x, s->entry_z - from_z);
        if (d < best_score) {
            best_score = d;
            best = i;
        }
    }
    return best;
}

int qlcg_camp_find_slot(const QlcgCampNavCache *nav,QlcgAffordanceKind kind,bool named,
                        float from_x,float from_z,uint32_t self_id,float avoid_x,float avoid_z) {
    return find_slot(nav,kind,-1,named,from_x,from_z,self_id,avoid_x,avoid_z);
}

int qlcg_camp_find_field_work(const QlcgCampNavCache *nav,int plot,float x,float z,uint32_t self_id) {
    return find_slot(nav,AFF_FIELD_WORK,plot,true,x,z,self_id,1e6f,1e6f);
}

int qlcg_camp_find_seat(const QlcgCampNavCache *nav, bool named,
                        float from_x, float from_z, uint32_t self_id) {
    int s = qlcg_camp_find_slot(nav, AFF_SEAT_SOCKET, named, from_x, from_z, self_id, 1e6f, 1e6f);
    if (s >= 0) return s;
    if (!named) return -1;
    return qlcg_camp_find_slot(nav, AFF_SEAT_FREE, true, from_x, from_z, self_id, 1e6f, 1e6f);
}

QlcgCampHome qlcg_camp_home_address(const QlcgCampNavCache *nav,int slot) {
    const QlcgAffordance *s=nav->slots+slot;
    if (s->home_part_idx==QLCG_CUSTOM_HOME_PART) {
        const QlcgNavChunk *anchor=nav->chunks+s->custom_home_chunk;
        return (QlcgCampHome){anchor->cx,anchor->cz,QLCG_CUSTOM_HOME_PART};
    }
    return (QlcgCampHome){s->cx,s->cz,(uint16_t)s->home_part_idx};
}

int qlcg_camp_home_at(const QlcgCampNavCache *nav,QlcgCampHome home) {
    int chunk=nav?find_chunk(nav,home.cx,home.cz):-1;
    if (chunk<0) return -1;
    const QlcgNavChunk *area=nav->chunks+chunk;
    if (home.part==QLCG_CUSTOM_HOME_PART) return area->custom_home_slot-1;
    for (int i=area->slot_start;i<area->slot_start+area->slot_count;i++)
        if (nav->slots[i].kind==AFF_RABBIT_HOLE && nav->slots[i].home_part_idx==home.part) return i;
    return -1;
}

void qlcg_camp_bind_home(const QlcgCampNavCache *nav,int slot,QlcgDollLifeResident *r) {
    QlcgCampHome home=qlcg_camp_home_address(nav,slot);
    r->home_slot=slot;
    r->home_bound=true;
    r->home_cx=home.cx;r->home_cz=home.cz;r->home_part=home.part;
}

static bool home_bound_to(const QlcgDollLifeResident *r,QlcgCampHome home) {
    return r->home_bound && r->home_cx==home.cx && r->home_cz==home.cz && r->home_part==home.part;
}

int qlcg_camp_resolve_home(const QlcgCampNavCache *nav, const QlcgDollLifeCamp *camp,
                           QlcgDollLifeResident *r) {
    if (!nav || !r) return -1;
    bool is_named = qlcg_doll_named(r);
    if (is_named && r->home_bound) {
        if (r->home_slot>=0 && r->home_slot<nav->slot_count) {
            if (nav->slots[r->home_slot].kind==AFF_RABBIT_HOLE &&
                home_bound_to(r,qlcg_camp_home_address(nav,r->home_slot)))
                return r->home_slot;
        }
        int slot=qlcg_camp_home_at(nav,(QlcgCampHome){r->home_cx,r->home_cz,r->home_part});
        if (slot>=0) return r->home_slot=slot;
        r->home_bound = false;
    }
    if (is_named && camp) {
        int best_free = -1, best_any = -1;
        float df = 1e9f, da = 1e9f;
        for (int i = 0; i < nav->slot_count; i++) {
            const QlcgAffordance *s = nav->slots + i;
            if (s->kind != AFF_RABBIT_HOLE) continue;
            QlcgCampHome home=qlcg_camp_home_address(nav,i);
            bool claimed = false;
            for (int k = 0; k < QLCG_LIFE_RESIDENTS; k++) {
                if (!(camp->active_slots & (1u << k))) continue;
                const QlcgDollLifeResident *o = camp->residents + k;
                if (o->id != r->id && home_bound_to(o,home)) {
                    claimed = true;
                    break;
                }
            }
            float d = hypotf(s->entry_x - r->x, s->entry_z - r->z);
            if (!claimed && d < df) {
                df = d;
                best_free = i;
            }
            if (d < da) {
                da = d;
                best_any = i;
            }
        }
        int pick = best_free >= 0 ? best_free : best_any;
        if (pick>=0) qlcg_camp_bind_home(nav,pick,r);
        else r->home_slot=-1;
        return pick;
    }
    if (r->indoor && r->home_slot>=0 && r->home_slot<nav->slot_count &&
        slot_allowed(nav,nav->slots+r->home_slot,AFF_RABBIT_HOLE,false,r->id)) return r->home_slot;
    r->home_slot=qlcg_camp_find_slot(nav,AFF_RABBIT_HOLE,false,r->x,r->z,r->id,1e6f,1e6f);
    return r->home_slot;
}

int qlcg_camp_nav_obstacles_near(const QlcgCampNavCache *nav, float x, float z,
                                 float radius, QlcgWatchObstacle *out, int cap) {
    if (!nav || !out || cap <= 0) return 0;
    int n = 0;
    for (int ci=0;ci<nav->chunk_count;ci++) {
        const QlcgNavChunk *area=nav->chunks+ci;
        if (!area->obs_count || fabsf(area->center_x-x)>radius+area->obs_extent_x ||
            fabsf(area->center_z-z)>radius+area->obs_extent_z) continue;
        for (int i=area->obs_start;i<area->obs_start+area->obs_count;i++) {
            const QlcgNavObstacle *o=nav->obstacles+i;
            float dx=o->x-x,dz=o->z-z,c=cosf(o->yaw),s=sinf(o->yaw);
            if(fabsf(dx*c+dz*s)>radius+o->half_x || fabsf(-dx*s+dz*c)>radius+o->half_z) continue;
            int index=n;
            if(n<cap) n++;
            else {
                float farthest=dx*dx+dz*dz;
                for(int k=0;k<n;k++) {
                    float rx=out[k].x-x,rz=out[k].z-z,d=rx*rx+rz*rz;
                    if(d>farthest) {farthest=d;index=k;}
                }
                if(index==n) continue;
            }
            out[index]=(QlcgWatchObstacle){o->x,o->z,o->half_x,o->half_z,o->yaw};
        }
    }
    return n;
}

static int nearest_chunk_pt(const QlcgCampNavCache *nav, float x, float z) {
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < nav->chunk_count; i++) {
        float d = hypotf(nav->chunks[i].center_x - x, nav->chunks[i].center_z - z);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

struct QlcgNavRouteStep {
    float cost,estimate;
    int parent,portal,chain;
    bool closed;
};

int qlcg_camp_nav_route(QlcgCampNavCache *nav, float sx, float sz,
                        float gx, float gz, float out_x[], float out_z[], int max_pts) {
    if (!out_x || !out_z || max_pts <= 0) return 0;
    if (!nav || nav->chunk_count <= 1 || max_pts == 1) {
        out_x[0] = gx;
        out_z[0] = gz;
        return 1;
    }
    int sc = nearest_chunk_pt(nav, sx, sz), gc = nearest_chunk_pt(nav, gx, gz);
    if (sc < 0 || gc < 0 || sc == gc) {
        out_x[0] = gx;
        out_z[0] = gz;
        return 1;
    }
    int n = nav->chunk_count;
    if (!nav->route_steps) nav->route_steps=malloc((size_t)n*sizeof(*nav->route_steps));
    struct QlcgNavRouteStep *nodes=nav->route_steps;
    int out_n = 0;
    if (!nodes) goto done;
    for (int i=0;i<n;i++) nodes[i]=(struct QlcgNavRouteStep){.cost=INFINITY,.estimate=INFINITY,.parent=-1,.portal=-1};
    nodes[sc].cost=0;
    nodes[sc].estimate=hypotf(nav->chunks[gc].center_x-nav->chunks[sc].center_x,
                              nav->chunks[gc].center_z-nav->chunks[sc].center_z);
    for (int step = 0; step < n; step++) {
        int cur = -1;
        float bf = INFINITY;
        for (int i = 0; i < n; i++) {
            if (!nodes[i].closed && nodes[i].estimate<bf) {
                bf=nodes[i].estimate;
                cur = i;
            }
        }
        if (cur < 0 || cur == gc) break;
        nodes[cur].closed=true;
        const QlcgNavChunk *nc = nav->chunks + cur;
        for (int p = 0; p < nc->portal_count; p++) {
            const QlcgNavPortal *pt = nav->portals + nc->portal_start + p;
            int nb = pt->to_chunk;
            if (nodes[nb].closed) continue;
            float cost=nodes[cur].cost+hypotf(nav->chunks[nb].center_x-nc->center_x,
                                             nav->chunks[nb].center_z-nc->center_z);
            if (cost<nodes[nb].cost) {
                nodes[nb].cost=cost;
                nodes[nb].estimate=cost+hypotf(nav->chunks[gc].center_x-nav->chunks[nb].center_x,
                                               nav->chunks[gc].center_z-nav->chunks[nb].center_z);
                nodes[nb].parent=cur;nodes[nb].portal=nc->portal_start+p;
            }
        }
    }
    if (nodes[gc].parent>=0) {
        int len = 0;
        for (int at=gc;at!=sc && at>=0 && len<n;at=nodes[at].parent)
            nodes[len++].chain=nodes[at].portal;
        int keep = len < max_pts - 1 ? len : max_pts - 1;
        for (int k = 0; k < keep; k++) {
            int idx = len - 1 - (k * len) / keep;
            const QlcgNavPortal *pt=nav->portals+nodes[idx].chain;
            out_x[out_n] = pt->x;
            out_z[out_n] = pt->z;
            out_n++;
        }
    }
done:
    out_x[out_n] = gx;
    out_z[out_n] = gz;
    return out_n + 1;
}

bool qlcg_camp_seat_occupied(const MacroWorld *w, const TerritoryFaction *f,
                             float camp_rel_x, float camp_rel_z) {
    const QlcgDollLifeCamp *camp = qlcg_doll_life_camp(w, f);
    if (!camp || !camp->nav) return false;
    const QlcgCampNavCache *nav = camp->nav;
    for (int i = 0; i < nav->slot_count; i++) {
        const QlcgAffordance *s = nav->slots + i;
        if (s->kind != AFF_SEAT_SOCKET && s->kind != AFF_SEAT_FREE) continue;
        if (slot_used(nav,s)>0 && hypotf(s->x - camp_rel_x, s->z - camp_rel_z) < 0.35f)
            return true;
    }
    for (int i = 0; i < QLCG_LIFE_RESIDENTS; i++) {
        if (!(camp->active_slots & (1u << i))) continue;
        const QlcgDollLifeResident *r = camp->residents + i;
        if (!r->placed && r->seat_slot >= 0 && r->task == DOLL_LIFE_TEA && !r->moving &&
            hypotf(r->x - camp_rel_x, r->z - camp_rel_z) < 0.35f)
            return true;
    }
    return false;
}
