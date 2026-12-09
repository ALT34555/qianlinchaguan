#include "systems/operations/ops_caravan.h"
#include "core/mesh_ray.h"
/* 山川拾取：射线与瞄准探针 */
#include "systems/world/caves/cave_water.h"
#include "terrain_view.h"
#include "systems/world/caves/cave_deposits.h"
#include "terrain_dolls.h"
#include "systems/civilization/world_civ_economy.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_settlement.h"
#include "systems/world/settlement/world_lot.h"
#include "systems/model/buildings/flag_plot.h"
#include "systems/world/caves/world_caves.h"
#include "systems/world/caves/cave_works.h"
#include "systems/world/contract/world_prop_edit.h"
#include "core/i18n.h"
#include "systems/civilization/faction_naming.h"
#include "systems/calendar/gan_zhi.h"
#include "terrain_types.h"
#include "terrain_visibility.h"
#include "systems/model/plants/plant_material.h"
#include "core/math_util.h"
#include "core/measurements.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

extern const char *FLOW_DIR_NAMES[8];

bool qlcg_terrain_raycast(const TerrainRenderer *tr, const RegionData *reg,
                          float ray_ox, float ray_oy, float ray_oz,
                          float ray_dx, float ray_dy, float ray_dz,
                          float *out_lx, float *out_ly, float *out_lz, float *out_dist) {
    if (!reg) return false;
    bool submerged=ray_oy<qlcg_water_at_xyz(reg,ray_ox,ray_oy,ray_oz).level;
    float t = 0.25f, prev_t = 0.0f;
    for (int i = 0; i < 360; i++) {
        float px = ray_ox + ray_dx * t;
        float py = ray_oy + ray_dy * t;
        float pz = ray_oz + ray_dz * t;
        const RegionData *chunk = qlcg_region_chunk_at(reg,px,pz,NULL,NULL);
        if (!chunk) return false;
        if (reg->stream) {
            int dx = chunk->center_cx-reg->stream->center_cx;
            int dz = chunk->center_cz-reg->stream->center_cz;
            float radius = reg->stream->radius+0.5f;
            if (dx*dx+dz*dz > radius*radius) return false;
        }
        float gh = qlcg_region_height_at(reg, px, pz);
        float wl = qlcg_region_water_at(reg, px, pz);
        float surf = qlcg_maxf(gh, wl);
        if (chunk->caves) {
            float plane=qlcg_water_at_xyz(reg,px,py,pz).level;
            if (!submerged && py<=plane && ray_oy+ray_dy*prev_t>=plane-.05f) {
                wl=plane;
                if (out_lx)   *out_lx   = px;
                if (out_ly)   *out_ly   = wl;
                if (out_lz)   *out_lz   = pz;
                if (out_dist) *out_dist = t;
                return true;
            }
            float air = qlcg_cave_air_at(reg, px, py, pz);
            if (!isfinite(air)) return false;
            if (air <= 0.0f) {
                float lo = prev_t, hi = t;
                for (int k = 0; k < 5; k++) {
                    float mid = 0.5f * (lo + hi);
                    float ma = qlcg_cave_air_at(reg, ray_ox + ray_dx * mid, ray_oy + ray_dy * mid, ray_oz + ray_dz * mid);
                    if (ma <= 0.0f) hi = mid; else lo = mid;
                }
                float ht = 0.5f * (lo + hi);
                if (out_lx)   *out_lx   = ray_ox + ray_dx * ht;
                if (out_ly)   *out_ly   = ray_oy + ray_dy * ht;
                if (out_lz)   *out_lz   = ray_oz + ray_dz * ht;
                if (out_dist) *out_dist = ht;
                return true;
            }
            prev_t = t;
            float step = (py > surf + 2.5f) ? qlcg_maxf(0.6f, (py - surf) * 0.45f)
                                            : qlcg_clampf(air * 0.45f, 0.20f, 1.0f);
            t += step;
        } else {
            if (py <= surf) {
                if (out_lx)   *out_lx   = px;
                if (out_ly)   *out_ly   = surf;
                if (out_lz)   *out_lz   = pz;
                if (out_dist) *out_dist = t;
                return true;
            }
            prev_t = t;
            t += qlcg_maxf(0.6f, (py - surf) * 0.45f);
        }
        if (t > 280.0f) break;
    }
    (void)tr;
    return false;
}

static const PropInstance *probe_plant(const TerrainRenderer *tr,const RegionData *reg,
                                       const float dir[3],float *limit,const RegionData **hit_chunk) {
    if (!reg->stream || tr->bound_stream!=reg->stream || tr->bound_stream_identity!=reg->stream->identity || !tr->plant_inst_total) return NULL;
    float radius=tr->probe_plant_radius+TERRAIN_GRID;
    float end_x=tr->x+dir[0]*(*limit),end_z=tr->z+dir[2]*(*limit);
    float half=CHUNK_SIZE*.5f;
    int x0=(int)floorf((fminf(tr->x,end_x)-radius+half)/CHUNK_SIZE);
    int x1=(int)floorf((fmaxf(tr->x,end_x)+radius+half)/CHUNK_SIZE);
    int z0=(int)floorf((fminf(tr->z,end_z)-radius+half)/CHUNK_SIZE);
    int z1=(int)floorf((fmaxf(tr->z,end_z)+radius+half)/CHUNK_SIZE);
    float horizontal_sq=dir[0]*dir[0]+dir[2]*dir[2];
    const PropInstance *hit=NULL;
    for (int dz=z0;dz<=z1;dz++) for (int dx=x0;dx<=x1;dx++) {
        const RegionData *chunk=qlcg_region_chunk_at(reg,dx*CHUNK_SIZE,dz*CHUNK_SIZE,NULL,NULL);
        if (!chunk) continue;
        float ox=tr->x-dx*CHUNK_SIZE,oz=tr->z-dz*CHUNK_SIZE;
        for (int i=0;i<chunk->tree_count;i++) {
            const PropInstance *p=chunk->trees+i;
            if (p->species>=255 || p->visual_season>=PD_SEASON_COUNT || p->scale_y<=0 ||
                !qlcg_terrain_plant_rendered(tr,reg,chunk,i)) continue;
            int form=qlcg_plant_placed_form(qlcg_plant_model_form(tr->props_form,p->shape_variant),p->hanging);
            const PlantBatch *b=qlcg_terrain_plant_batch(tr,qlcg_plant_batch_key(p->species,p->visual_season,form));
            if (!b) continue;
            float x=ox-p->x,z=oz-p->z,y=tr->y-p->y;
            float along=horizontal_sq>1e-8f?qlcg_clampf(-(x*dir[0]+z*dir[2])/horizontal_sq,0,*limit):0;
            float near_x=x+along*dir[0],near_z=z+along*dir[2];
            float scale=qlcg_plant_instance_scale(p->scale_y,b->height),reach=b->radius*scale;
            if (near_x*near_x+near_z*near_z>reach*reach ||
                fminf(y,y+*limit*dir[1])>b->high_y*scale || fmaxf(y,y+*limit*dir[1])<b->low_y*scale) continue;
            const LpGeometry *g=qlcg_plant_geometry(p->species,form,p->visual_season);
            if (!g) continue;
            float c=cosf(p->rot_y),s=sinf(p->rot_y);
            float local_origin[3]={(x*c+z*s)/scale,y/scale,(z*c-x*s)/scale};
            float local_dir[3]={(dir[0]*c+dir[2]*s)/scale,dir[1]/scale,(dir[2]*c-dir[0]*s)/scale};
            float distance=qlcg_ray_mesh_hit(g->positions,g->indices,g->index_count,local_origin,local_dir,*limit);
            if (distance<*limit) {
                *limit=distance;hit=p;
                if (hit_chunk) *hit_chunk=chunk;
            }
        }
    }
    return hit;
}

static float rock_tool_distance(const PropInstance *rock, const float ray[3],
                                float x, float y, float z) {
    float c = cosf(rock->rot_y), s = sinf(rock->rot_y);
    float rx = fmaxf(.04f, rock->scale_x * .45f);
    float ry = fmaxf(.04f, rock->scale_y * .55f);
    float rz = fmaxf(.04f, rock->scale_z * .45f);
    const float o[3] = {(x*c + z*s)/rx, (y - rock->scale_y*.45f)/ry, (z*c - x*s)/rz};
    const float d[3] = {(ray[0]*c + ray[2]*s)/rx, ray[1]/ry, (ray[2]*c - ray[0]*s)/rz};
    float a = qlcg_dot3(d, d), b = qlcg_dot3(o, d), outside = qlcg_dot3(o, o) - 1.0f;
    if (outside <= 0) return 0;
    float discriminant = b*b - a*outside;
    return discriminant >= 0 && b < 0 ? (-b - sqrtf(discriminant))/a : INFINITY;
}

static float rock_mesh_distance(const PropInstance *p,const float ray[3],float x,float y,float z,
                                int season,bool require_geometry,float limit) {
    const RockGeometry *g=qlcg_rock_geometry(p->archetype,ROCK_FORM_OUTCROP,season,1);
    if (!g) return require_geometry?limit:rock_tool_distance(p,ray,x,y,z);
    float c=cosf(p->rot_y),s=sinf(p->rot_y);
    float scale=qlcg_outcrop_instance_scale(p->archetype,p->scale_x,g->radius);
    if (scale<=0) return limit;
    if (fminf(y,y+ray[1]*limit)>g->height*scale ||
        fmaxf(y,y+ray[1]*limit)<g->bottom*scale) return limit;
    const float o[]={(x*c+z*s)/scale,y/scale,(z*c-x*s)/scale};
    const float d[]={(ray[0]*c+ray[2]*s)/scale,ray[1]/scale,(ray[2]*c-ray[0]*s)/scale};
    return qlcg_ray_mesh_hit(g->positions,g->indices,g->index_count,o,d,limit);
}

static float flag_cylinder(const float o[3],const float d[3],float radius,float height) {
    float a=d[0]*d[0]+d[2]*d[2],b=o[0]*d[0]+o[2]*d[2],c=o[0]*o[0]+o[2]*o[2]-radius*radius;
    float enter=0,leave=INFINITY;
    if(a<1e-8f) {if(c>0) return INFINITY;}
    else {
        float disc=b*b-a*c;if(disc<0) return INFINITY;
        float root=sqrtf(disc);
        enter=fmaxf(0,(-b-root)/a);leave=(-b+root)/a;
    }
    if(fabsf(d[1])<1e-6f) {if(o[1]<0 || o[1]>height) return INFINITY;}
    else {
        float t=-o[1]/d[1],u=(height-o[1])/d[1];
        enter=fmaxf(enter,fminf(t,u));leave=fminf(leave,fmaxf(t,u));
    }
    return enter<=leave?enter:INFINITY;
}

typedef struct {
    const RegionData *reg;
    const TerrainRenderer *tr;
    const float *ray;
    TerrainToolHit *hit;
    float limit;
} TorchProbe;

static void probe_torch(const CaveTorch *torch,float x,float y,float z,void *context) {
    TorchProbe *probe=context;
    const RegionData *reg=probe->reg;
    const TerrainRenderer *tr=probe->tr;
    if(!qlcg_region_chunk_at(reg,(float)(x-reg->center_x),(float)(z-reg->center_z),NULL,NULL)) return;
    CaveTorchPose pose;
    qlcg_cave_torch_pose(torch,(float)(x-reg->center_x),y,(float)(z-reg->center_z),&pose);
    float axis[]={pose.axis.x,pose.axis.y,pose.axis.z},side[]={axis[2],0,-axis[0]},cross[3];
    if(fabsf(axis[1])>.999f) {side[0]=1;side[2]=0;}
    qlcg_vec3_norm(side,side+1,side+2);
    qlcg_cross3(side,axis,cross);
    float from[]={tr->x-pose.base.x,tr->y-pose.base.y,tr->z-pose.base.z};
    float length=hypotf(hypotf(pose.tip.x-pose.base.x,pose.tip.y-pose.base.y),pose.tip.z-pose.base.z);
    float o[]={qlcg_dot3(from,side),qlcg_dot3(from,axis),qlcg_dot3(from,cross)};
    float d[]={qlcg_dot3(probe->ray,side),qlcg_dot3(probe->ray,axis),qlcg_dot3(probe->ray,cross)};
    float bundle=QLCG_TORCH_BUNDLE_START*length;
    float t=flag_cylinder(o,d,QLCG_TORCH_SHAFT_RADIUS+.035f,bundle);
    o[1]-=bundle;
    t=fminf(t,flag_cylinder(o,d,QLCG_TORCH_BUNDLE_RADIUS+.035f,length-bundle));
    if(t>=probe->limit) return;
    *probe->hit=(TerrainToolHit){.kind=AIM_HIT_TORCH,.wx=x,.wy=y,.wz=z};
    probe->limit=t;
}

static float torch_shell_hit(const RegionData *reg,const TerrainRenderer *tr,const float ray[3],
                             float a,float b,TerrainToolHit *hit) {
    for(int i=0;i<7;i++) {
        float mid=.5f*(a+b);
        float air=qlcg_cave_air_at(reg,tr->x+ray[0]*mid,tr->y+ray[1]*mid,tr->z+ray[2]*mid);
        if(air>0) a=mid;
        else b=mid;
    }
    float t=.5f*(a+b),x=tr->x+ray[0]*t,y=tr->y+ray[1]*t,z=tr->z+ray[2]*t;
    hit->wx=(float)(reg->center_x+x);hit->wy=y;hit->wz=(float)(reg->center_z+z);
    if(!qlcg_cave_environment(reg,x,y,z,NULL)) return t;
    const float step=.055f;
    float *n=hit->surface_normal;
    n[0]=qlcg_cave_air_at(reg,x+step,y,z)-qlcg_cave_air_at(reg,x-step,y,z);
    n[1]=qlcg_cave_air_at(reg,x,y+step,z)-qlcg_cave_air_at(reg,x,y-step,z);
    n[2]=qlcg_cave_air_at(reg,x,y,z+step)-qlcg_cave_air_at(reg,x,y,z-step);
    if(isfinite(n[0]+n[1]+n[2])) qlcg_vec3_norm(n,n+1,n+2);
    return t;
}

static void prop_origin(const TerrainRenderer *tr,const RegionData *chunk,
                        const PropInstance *prop,float origin[3]) {
    origin[0]=(float)((double)chunk->center_x-tr->anchor_x)+prop->x;
    origin[1]=prop->y;
    origin[2]=(float)((double)chunk->center_z-tr->anchor_z)+prop->z;
}

static bool flag_plot_probe(const MacroWorld *w,const RegionData *chunk,const float origin[3],
                            const float ray[3],float limit,TerrainToolHit *hit) {
    const QlcgLot *lot=qlcg_lot_at(w,chunk->center_cx,chunk->center_cz);
    QlcgSettlementPart part;
    if(!lot || lot->type!=LOT_FLAG || !lot->count ||
       !qlcg_lot_scene_part(lot->parts,0,&part) || !(part.scale>0)) return false;
    float base,sx,sz;
    if(!qlcg_settlement_part_base(chunk,&part,&base,&sx,&sz)) return false;
    float x=origin[0]-part.x,z=origin[2]-part.z;
    float c=cosf(part.yaw),s=sinf(part.yaw),scale=part.scale;
    const float local_origin[]={ (c*x+s*z)/scale,(origin[1]-base-part.y-x*sx-z*sz)/scale,(c*z-s*x)/scale };
    const float local_ray[]={ (c*ray[0]+s*ray[2])/scale,(ray[1]-ray[0]*sx-ray[2]*sz)/scale,(c*ray[2]-s*ray[0])/scale };
    float t=qlcg_flag_plot_cloth_distance(part.model,local_origin,local_ray);
    if(t>=limit) return false;
    *hit=(TerrainToolHit){.kind=AIM_HIT_FLAG,.distance=t,.wx=chunk->center_x,.wz=chunk->center_z,
                          .wy=origin[1]+t*ray[1]};
    return true;
}

static bool flag_probe(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                       const float ray[3],float limit,TerrainToolHit *hit) {
    bool found=false;
    int extent=reg->stream?1:0;
    for(int dz=-extent;dz<=extent;dz++) for(int dx=-extent;dx<=extent;dx++) {
        float x,z;
        const RegionData *chunk=qlcg_region_chunk_at(reg,tr->x+dx*CHUNK_SIZE,tr->z+dz*CHUNK_SIZE,&x,&z);
        if(!chunk) continue;
        x-=dx*CHUNK_SIZE;z-=dz*CHUNK_SIZE;
        for(int i=0;i<chunk->flag_count;i++) {
            const PropInstance *f=chunk->flags+i;
            float o[]={x-f->x,tr->y-f->y,z-f->z};
            float t=fminf(flag_cylinder(o,ray,.15f,6.5f),flag_cylinder(o,ray,.85f,.28f));
            t=fminf(t,qlcg_ray_box_distance(o,ray,(float[]){-1.86f,1.8f,.08f},(float[]){1.86f,5.95f,.47f}));
            t=fminf(t,qlcg_ray_box_distance(o,ray,(float[]){-2.04f,5.89f,-.01f},(float[]){2.04f,6.11f,.21f}));
            if(t>=limit) continue;
            *hit=(TerrainToolHit){.kind=AIM_HIT_FLAG,.distance=t,.wx=chunk->center_x+f->x,.wz=chunk->center_z+f->z};
            prop_origin(tr,chunk,f,hit->model_origin);
            found=true;limit=t;
        }
        float plot_limit=fminf(limit,QLCG_FLAG_INTERACT_REACH);
        float chunk_reach=CHUNK_SIZE*.5f+plot_limit;
        if(fabsf(x)<=chunk_reach && fabsf(z)<=chunk_reach &&
           flag_plot_probe(w,chunk,(float[]){x,tr->y,z},ray,plot_limit,hit)) {
            found=true;limit=hit->distance;
        }
    }
    return found;
}

static bool flag_room_at(const RegionData *reg,const MacroWorld *w,float x,float z) {
    float lx,lz;
    const RegionData *chunk=qlcg_region_chunk_at(reg,x,z,&lx,&lz);
    if(!chunk) return false;
    const QlcgLot *lot=qlcg_lot_at(w,chunk->center_cx,chunk->center_cz);
    return lot && lot->type==LOT_FLAG && lot->count && qlcg_flag_plot_room_hit(lot->parts,lx,lz);
}

static bool terrain_pick_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                 float reach,bool include_workbench,bool strike,bool through_water,bool torches,
                                 TerrainToolHit *hit) {
    if (!tr || !reg || !w || !hit || reach <= 0) return false;
    *hit = (TerrainToolHit){0};
    if(torches && qlcg_cave_air_at(reg,tr->x,tr->y,tr->z)<-.035f) return false;
    float cp = cosf(tr->pitch);
    const float ray[3] = {sinf(tr->yaw)*cp, sinf(tr->pitch), -cosf(tr->yaw)*cp};
    float limit = reach;
    float workbench[3] = {NAN,0,0};
    QlcgSeatMount seat={0};
    bool seating=include_workbench && tr->controlled_doll.id && tr->on_ground && !tr->seat.pose && !tr->flying && !tr->in_water;
    for(float t=.06f,prev=0;t<=reach || (torches && prev<reach);prev=t,t+=.06f) {
        if(torches && t>reach) t=reach;
        float x = tr->x + t*ray[0], z = tr->z + t*ray[2];
        float y = tr->y + t*ray[1];
        float ground = qlcg_region_height_at(reg, x, z);
        if (!isfinite(ground) || qlcg_settlement_trace(reg,x,y,z,include_workbench ? workbench : NULL,
                                                     seating && t<=QLCG_SEAT_REACH ? &seat : NULL)) {
            if (seat.kind) {
                hit->kind=AIM_HIT_SEAT;hit->seat=seat;
                hit->wx=reg->center_x+seat.x;hit->wz=reg->center_z+seat.z;
            } else if (isfinite(workbench[0])) {
                hit->kind = AIM_HIT_WORKBENCH;
                hit->wx = workbench[0];
                hit->wz = workbench[2];
                hit->model_origin[0] = (float)((double)workbench[0] - tr->anchor_x);
                hit->model_origin[1] = workbench[1];
                hit->model_origin[2] = (float)((double)workbench[2] - tr->anchor_z);
            } else if(isfinite(ground) && flag_room_at(reg,w,x,z)) {
                *hit=(TerrainToolHit){.kind=AIM_HIT_FLAG,.wx=reg->center_x+x,.wy=y,.wz=reg->center_z+z};
            }
            limit = t;
            break;
        }
        float water=through_water?-1e9f:qlcg_water_at_xyz(reg,x,y,z).level;
        bool wet_hit=y<=water && tr->y>=water-.02f;
        if(!wet_hit && (y>ground || qlcg_cave_air_at(reg,x,y,z)>0))continue;
        *hit = (TerrainToolHit){.kind = wet_hit ? AIM_HIT_WATER : AIM_HIT_GROUND,
                                .wx = reg->center_x + x, .wy = y, .wz = reg->center_z + z,
                                .ray = {ray[0],ray[1],ray[2]}};
        limit = torches && !wet_hit?torch_shell_hit(reg,tr,ray,prev,t,hit):t;
        break;
    }
    float distance = limit;
    const RegionData *plant_chunk=NULL;
    const PropInstance *plant=probe_plant(tr,reg,ray,&distance,&plant_chunk);
    if (plant && distance < limit) {
        *hit = (TerrainToolHit){.kind = AIM_HIT_PLANT,
                                .wx = plant->edit_x,
                                .wz = plant->edit_z,
                                .size = plant->scale_y,
                                .prop_kind = CHD_PROP_PLANT_BASE + plant->species,
                                .category = plant->category, .state = plant->model_state};
        int form = qlcg_plant_placed_form(qlcg_plant_model_form(tr->props_form,plant->shape_variant),plant->hanging);
        hit->model_key = qlcg_plant_batch_key(plant->species,plant->visual_season,form);
        prop_origin(tr,plant_chunk,plant,hit->model_origin);
        limit = distance;
    }
    int extent = reg->stream ? 1 : 0;
    for (int dz = -extent; dz <= extent; ++dz) for (int dx = -extent; dx <= extent; ++dx) {
        float x, z;
        const RegionData *chunk = qlcg_region_chunk_at(reg, tr->x + dx*CHUNK_SIZE,
                                                       tr->z + dz*CHUNK_SIZE, &x, &z);
        if (!chunk) continue;
        x -= dx*CHUNK_SIZE;
        z -= dz*CHUNK_SIZE;
        for (int i = 0; i < chunk->rock_count; ++i) {
            const PropInstance *rock = &chunk->rocks[i];
            if (qlcg_coral_index(rock->archetype) >= 0) continue;
            float ox = x - rock->x, oz = z - rock->z;
            bool ore=qlcg_ore_rock_index(rock->archetype)>=0;
            bool speleothem=qlcg_speleothem_index(rock->archetype)>=0;
            bool exact=ore || speleothem;
            if (hypotf(ox, oz) > reach + rock->scale_x*(exact?1.6f:1.0f)) continue;
            float size=fmaxf(rock->scale_x,rock->scale_z);
            if(exact && rock->collider.kind==HARD_ROCK) {
                const DecorationShape *c=&rock->collider;
                float lo[]={c->x-c->rx-.002f,c->bottom-.002f,c->z-c->rz-.002f};
                float hi[]={c->x+c->rx+.002f,c->top+.002f,c->z+c->rz+.002f};
                if(qlcg_ray_box_distance((float[]){x,tr->y,z},ray,lo,hi)>=limit)continue;
                if(rock->archetype>=ROCK_ORE_BOULDER_BASE)size=2*fmaxf(c->rx,c->rz);
            }
            float wx=(float)(chunk->center_x+rock->x),wz=(float)(chunk->center_z+rock->z);
            if (ore && (qlcg_cave_deposit_mask(w,rock->ore_cave,rock->ore_segment,
                        rock->ore_anchor_x,rock->ore_anchor_z) & (1u<<rock->ore_element))) continue;
            distance=rock_mesh_distance(rock,ray,ox,tr->y-rock->y,oz,tr->plant_season,exact,limit);
            if (distance >= limit) continue;
            *hit = (TerrainToolHit){.kind = ore?AIM_HIT_ORE:(speleothem?AIM_HIT_SPELEOTHEM:AIM_HIT_ROCK),
                                    .wx=wx,.wy=rock->y,.wz=wz,
                                    .size = size,
                                    .prop_kind = exact?0:CHD_PROP_ROCK_BASE + rock->archetype,
                                    .model_key=rock->archetype,.ore_cave=rock->ore_cave,.ore_segment=rock->ore_segment,
                                    .ore_element=rock->ore_element,.ore_anchor_x=rock->ore_anchor_x,.ore_anchor_z=rock->ore_anchor_z};
            prop_origin(tr,chunk,rock,hit->model_origin);
            limit = distance;
        }
    }
    TerrainToolHit flag;
    if(flag_probe(tr,reg,w,ray,limit,&flag)) {*hit=flag;limit=flag.distance;}
    AimProbeResult doll;
    if (qlcg_terrain_dolls_pick(tr,reg,w,ray,limit,strike,&doll)) {
        *hit=(TerrainToolHit){.kind=AIM_HIT_DOLL,.wx=doll.wx,.wz=doll.wz,.doll=doll.doll,.doll_part=doll.doll_part};
        limit=doll.dist_m;
    }
    if(torches) {
        TorchProbe probe={.reg=reg,.tr=tr,.ray=ray,.hit=hit,.limit=limit};
        qlcg_cave_visit_torches(w,(float)(reg->center_x+tr->x),(float)(reg->center_z+tr->z),
                               reach+1,probe_torch,&probe);
        limit=probe.limit;
    }
    hit->distance=limit;
    return hit->kind != AIM_HIT_NONE;
}

static bool aim_probe_matches(const TerrainRenderer *tr, const RegionData *reg, const MacroWorld *w,
                              const float pose[5], uint64_t revision) {
    return tr->probe_cache.valid && tr->eng_tool == ENG_TOOL_NONE &&
           tr->probe_cache.region == reg && tr->probe_cache.world == w &&
           !memcmp(tr->probe_cache.pose, pose, sizeof(tr->probe_cache.pose)) && tr->probe_cache.stream == revision &&
           tr->probe_cache.mesh == tr->mesh_version && tr->probe_cache.props == tr->props_revision &&
           tr->probe_cache.dolls == qlcg_terrain_dolls_revision(tr) && tr->probe_cache.delta == w->delta_version &&
           tr->probe_cache.surface == w->surface_revision && tr->probe_cache.water_revision==qlcg_cave_water_revision(w) && tr->probe_cache.territory == w->territory_revision &&
           tr->probe_cache.farms==qlcg_civ_farms_revision(w) && tr->probe_cache.artificial==w->opt.artificial_enabled &&
           tr->probe_cache.region_revision == reg->mesh_revision && tr->probe_cache.season==tr->plant_season &&
           ((tr->aim.kind!=AIM_HIT_WATER && tr->aim_target.kind!=AIM_HIT_WATER) ||
            tr->probe_cache.water_minute==floor(tr->weather_unix_ms/60000.0));
}

bool qlcg_terrain_tool_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                              float reach,TerrainToolHit *hit) {
    if (tr && reg && w && hit && reach > 0 && reach <= QLCG_RETICLE_REACH && tr->probe_cache.highlight) {
        const float pose[5] = {tr->x, tr->y, tr->z, tr->yaw, tr->pitch};
        if (aim_probe_matches(tr, reg, w, pose, reg->stream ? reg->stream->revision : 0)) {
            *hit = tr->aim_target;
            if (hit->kind != AIM_HIT_NONE && hit->kind != AIM_HIT_WORKBENCH &&
                hit->kind != AIM_HIT_SEAT && hit->distance <= reach) return true;
            *hit = (TerrainToolHit){0};
            return false;
        }
    }
    return terrain_pick_target(tr,reg,w,reach,false,false,false,false,hit);
}

bool qlcg_terrain_torch_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                               float reach,TerrainToolHit *hit) {
    return terrain_pick_target(tr,reg,w,reach,false,false,false,true,hit);
}

bool qlcg_terrain_workbench_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                   float reach,TerrainToolHit *hit) {
    return terrain_pick_target(tr,reg,w,reach,true,false,false,true,hit);
}

bool qlcg_terrain_bed_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,float reach,TerrainToolHit *hit) {
    return terrain_pick_target(tr,reg,w,reach,false,false,true,false,hit);
}

bool qlcg_terrain_strike_target(const TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                float reach,TerrainToolHit *hit) {
    return terrain_pick_target(tr,reg,w,reach,false,true,false,false,hit);
}

void qlcg_terrain_update_aim_probe(TerrainRenderer *tr, const RegionData *reg,
                                   const MacroWorld *w, const GameSettings *s, bool inspect_plants) {
    if (!reg || !w) {
        tr->aim_target = (TerrainToolHit){0};
        memset(&tr->aim,0,sizeof(tr->aim));tr->has_hover=false;tr->probe_cache.valid=false;return;
    }
    bool precise = tr->eng_tool == ENG_TOOL_NONE &&
        (s->aim_highlight || s->camera_view!=CAMERA_FIRST_PERSON || tr->tool_work[0].active || tr->tool_work[1].active ||
         (tr->controlled_doll.id && tr->on_ground && !tr->seat.pose));
    float pose[5]={tr->x,tr->y,tr->z,tr->yaw,tr->pitch};
    uint64_t revision=reg->stream?reg->stream->revision:0;
    int locale=qlcg_i18n_get_index();
    if(!inspect_plants && !tr->probe_cache.inspecting && tr->probe_cache.highlight==precise &&
       aim_probe_matches(tr,reg,w,pose,revision) &&
       tr->probe_cache.measurement==s->measurement_system && tr->probe_cache.locale==locale)return;
    tr->probe_cache.valid=tr->eng_tool==ENG_TOOL_NONE;
    tr->probe_cache.region=reg;tr->probe_cache.world=w;tr->probe_cache.inspecting=inspect_plants;
    memcpy(tr->probe_cache.pose,pose,sizeof(pose));tr->probe_cache.stream=revision;
    tr->probe_cache.mesh=tr->mesh_version;tr->probe_cache.props=tr->props_revision;
    tr->probe_cache.dolls=qlcg_terrain_dolls_revision(tr);
    tr->probe_cache.delta=w->delta_version;tr->probe_cache.surface=w->surface_revision;
    tr->probe_cache.territory=w->territory_revision;tr->probe_cache.region_revision=reg->mesh_revision;
    tr->probe_cache.farms=qlcg_civ_farms_revision(w);tr->probe_cache.artificial=w->opt.artificial_enabled;
    tr->probe_cache.measurement=s->measurement_system;tr->probe_cache.locale=locale;
    tr->probe_cache.highlight=precise;
    tr->probe_cache.season=tr->plant_season;
    tr->probe_cache.water_revision=qlcg_cave_water_revision(w);
    tr->probe_cache.water_minute=floor(tr->weather_unix_ms/60000.0);
    memset(&tr->aim,0,sizeof(tr->aim));
    tr->aim_target = (TerrainToolHit){0};
    if (precise) terrain_pick_target(tr,reg,w,QLCG_RETICLE_REACH,true,false,false,false,&tr->aim_target);

    float cp = cosf(tr->pitch), sp = sinf(tr->pitch);
    float cy = cosf(tr->yaw),   sy = sinf(tr->yaw);
    float dx = sy * cp, dy = sp, dz = -cy * cp;

    float hx = 0, hy = 0, hz = 0, hdist = 0;
    tr->has_hover = qlcg_terrain_raycast(tr, reg, tr->x, tr->y, tr->z, dx, dy, dz,
                                          &hx, &hy, &hz, &hdist);
    if (tr->has_hover) {
        tr->hover_lx = hx;
        tr->hover_ly = hy;
        tr->hover_lz = hz;
    }

    const float doll_direction[3]={dx,dy,dz};
    TerrainToolHit flag;
    bool focused=precise && tr->aim_target.kind==AIM_HIT_FLAG;
    if(focused) flag=tr->aim_target;
    else if(!precise && tr->controlled_doll.id &&
            (flag_room_at(reg,w,tr->x,tr->z) || flag_room_at(reg,w,tr->x+dx*QLCG_FLAG_INTERACT_REACH,tr->z+dz*QLCG_FLAG_INTERACT_REACH)))
        focused=qlcg_terrain_tool_target(tr,reg,w,QLCG_FLAG_INTERACT_REACH,&flag) && flag.kind==AIM_HIT_FLAG;
    if(focused || flag_probe(tr,reg,w,doll_direction,tr->has_hover?hdist:280,&flag)) {
        TerrainToolHit front;
        if(focused || flag.distance>QLCG_FLAG_INTERACT_REACH ||
           (qlcg_terrain_tool_target(tr,reg,w,fminf(QLCG_FLAG_INTERACT_REACH+.001f,flag.distance+.06f),&front) && front.kind==AIM_HIT_FLAG)) {
            int cx=(int)floorf(flag.wx/CHUNK_SIZE),cz=(int)floorf(flag.wz/CHUNK_SIZE);
            const MacroWorld *home=NULL;
            const QlcgLotEntry *camp=qlcg_temporary_site_at(w,cx,cz,&home);
            bool caravan=camp && !camp->expedition;
            if (!camp) camp=qlcg_main_flag_at(w,cx,cz,&home);
            const TerritoryFaction *owner=camp?
                ((unsigned)camp->faction<(unsigned)home->faction_count?home->factions+camp->faction:NULL):
                qlcg_settlement_chunk(w,cx,cz);
            const char *name=qlcg_site_display_name(w,cx,cz);
            tr->aim=(AimProbeResult){.kind=AIM_HIT_FLAG,.dist_m=flag.distance,.wx=flag.wx,.wz=flag.wz,
                .lx=tr->x+dx*flag.distance,.ly=tr->y+dy*flag.distance,.lz=tr->z+dz*flag.distance};
            if (caravan && owner && qlcg_caravan_on_border(home,camp))
                snprintf(tr->aim.title,sizeof(tr->aim.title),"%s · %s",qlcg_faction_display_name(owner),qlcg_t("gov.border_caravan"));
            else snprintf(tr->aim.title,sizeof(tr->aim.title),"%s",owner?qlcg_faction_display_name(owner):name);
            snprintf(tr->aim.detail1,sizeof(tr->aim.detail1),qlcg_t("probe.flag.detail"),name,flag.distance);
            QlcgCivEconomySnapshot economy;
            if(!camp && qlcg_civ_economy_at(w,cx,cz,NULL,NULL,&economy)) {
                char population[24];snprintf(population,sizeof(population),"%llu",(unsigned long long)economy.total_population);
                snprintf(tr->aim.detail2,sizeof(tr->aim.detail2),qlcg_t("civ.flagStock"),population,economy.food,economy.materials);
            }
            return;
        }
    }
    if (qlcg_terrain_dolls_probe(tr,reg,w,doll_direction,tr->has_hover?hdist:280.0f,&tr->aim)) {
        if (tr->aim.dist_m>QLCG_DOLL_INTERACT_REACH) return;
        TerrainToolHit hit;
        float reach=fminf(QLCG_DOLL_INTERACT_REACH,tr->aim.dist_m+.12f);
        if (qlcg_terrain_tool_target(tr,reg,w,reach,&hit) && hit.kind==AIM_HIT_DOLL) return;
        tr->aim=(AimProbeResult){0};
    }

    if (inspect_plants) {
        const float dir[3] = {dx, dy, dz};
        float distance = tr->has_hover ? hdist : 280.0f;
        const PropInstance *plant = probe_plant(tr,reg,dir,&distance,NULL);
        if (plant) {
            tr->aim.kind = AIM_HIT_PLANT;
            tr->aim.lx = tr->x + dx * distance;
            tr->aim.ly = tr->y + dy * distance;
            tr->aim.lz = tr->z + dz * distance;
            tr->aim.wx = reg->center_x + tr->aim.lx;
            tr->aim.wz = reg->center_z + tr->aim.lz;
            tr->aim.dist_m = distance;
            snprintf(tr->aim.title, sizeof(tr->aim.title), qlcg_i18n_content_text("植物 · %s"), qlcg_i18n_content_text(plant->label));
            snprintf(tr->aim.detail1, sizeof(tr->aim.detail1), qlcg_i18n_content_text("季相：%s | 株高 %.*f m"),
                     qlcg_season_name(plant->visual_season),
                     plant->scale_y < 1.0f ? 2 : 1, plant->scale_y);
            snprintf(tr->aim.detail2, sizeof(tr->aim.detail2), qlcg_i18n_content_text("距离 %.1f m"), distance);
            return;
        }
    }
    if (!tr->has_hover) return;

    tr->aim.lx     = hx;
    tr->aim.ly     = hy;
    tr->aim.lz     = hz;
    tr->aim.wx     = reg->center_x + hx;
    tr->aim.wz     = reg->center_z + hz;
    tr->aim.dist_m = hdist;

    float chunk_hx, chunk_hz;
    const RegionData *hit_chunk = qlcg_region_chunk_at(reg,hx,hz,&chunk_hx,&chunk_hz);
    if (!hit_chunk) return;

    for (int i = 0; i < hit_chunk->rock_count; i++) {
        const PropInstance *rk = &hit_chunk->rocks[i];
        if (qlcg_coral_index(rk->archetype)>=0 || qlcg_ore_rock_index(rk->archetype)>=0 ||
            qlcg_speleothem_index(rk->archetype)>=0) continue;
        if (hypotf(rk->x - chunk_hx, rk->z - chunk_hz) < 2.4f) {
            tr->aim.kind = AIM_HIT_ROCK;
            snprintf(tr->aim.title, sizeof(tr->aim.title), qlcg_i18n_content_text("山石 · %s"), qlcg_i18n_content_text(rk->label));
            snprintf(tr->aim.detail1, sizeof(tr->aim.detail1), qlcg_i18n_content_text("岩体原型 #%d | 粒径 %.1f m"), (int)rk->archetype + 1, rk->scale_x);
            snprintf(tr->aim.detail2, sizeof(tr->aim.detail2), qlcg_i18n_content_text("距离 %.1f m"), hdist);
            return;
        }
    }

    float gh = qlcg_region_height_at(reg, hx, hz);
    float wl = qlcg_region_water_at(reg, hx, hz);
    bool in_cave_hit = qlcg_cave_is_inside(reg, hx, hy + 0.15f, hz) || hy < gh - 0.15f;
    float cave_level=in_cave_hit?qlcg_water_at_xyz(reg,hx,hy-.04f,hz).level:-1e9f;
    bool cave_surface=in_cave_hit && fabsf(hy-cave_level)<.12f;
    int cx = (int)floorf(tr->aim.wx / (float)QLCG_CHUNK_SIZE_M);
    int cz = (int)floorf(tr->aim.wz / (float)QLCG_CHUNK_SIZE_M);
    ChunkInspectInfo ci={0};
    if((in_cave_hit || wl<=gh+.1f) && reg->stream && reg->stream->delta_revision==w->delta_version &&
       reg->stream->surface_revision==w->surface_revision) {
        ci.natural_type_def=qlcg_get_chunk_type(hit_chunk->site_natural_chunk_type);
        ci.artificial_type_id=qlcg_civ_artificial_chunk_type(w,cx,cz,-1);
        double lx=((double)cx+.5)*CHUNK_SIZE,lz=((double)cz+.5)*CHUNK_SIZE;
        const MacroWorld *owner=qlcg_world_flat(w)?qlcg_infinite_resolve(w,lx,lz,&lx,&lz):w;
        if (!owner) owner=w;
        int cell=qlcg_world_cell_at_wxz(owner,(float)lx,(float)lz);
        ci.temperature=owner->temperature[cell];ci.moisture=owner->moisture[cell];
    } else qlcg_world_inspect_chunk(w,cx,cz,&ci);

    if (cave_surface || (!in_cave_hit && wl > gh + 0.1f)) {
        SurfaceWater sw;
        qlcg_sample_water(w, tr->aim.wx, tr->aim.wz, tr->plant_season, &sw, NULL);
        if(cave_surface){
            wl=cave_level;
            gh=qlcg_cave_floor_below(reg,hx,hz,gh,hy,.15f);
            sw=(SurfaceWater){.kind=WATER_KIND_STATIC,.level=wl,.bed=gh,.temperature=sw.temperature};
        }
        const char *kind = qlcg_t("probe.water.generic");
        if (sw.kind == WATER_KIND_SEA) kind = qlcg_t("probe.water.sea");
        else if (sw.kind == WATER_KIND_LAKE) kind = qlcg_t("probe.water.lake");
        else if (sw.kind == WATER_KIND_RIVER) kind = qlcg_t("probe.water.river");
        else if (sw.kind == WATER_KIND_FALL) kind = qlcg_t("probe.water.fall");
        else if (sw.kind == WATER_KIND_STATIC) kind = qlcg_t("probe.water.still");
        const char *wf = (sw.form == WATER_FORM_LOW) ? qlcg_i18n_content_text("枯水期") :
                         ((sw.form == WATER_FORM_DRY) ? qlcg_i18n_content_text("断流态") :
                         ((sw.form == WATER_FORM_FLOODED) ? qlcg_i18n_content_text("泛滥期") : qlcg_i18n_content_text("正常水体")));
        const char *fz = (sw.freeze == WATER_FREEZE_FULL) ? qlcg_i18n_content_text("厚冰壳") :
                         ((sw.freeze == WATER_FREEZE_PARTIAL) ? qlcg_i18n_content_text("薄冰层") : qlcg_i18n_content_text("未结冰"));
        tr->aim.kind = AIM_HIT_WATER;
        snprintf(tr->aim.title, sizeof(tr->aim.title), qlcg_t("probe.water.title"), kind, qlcg_chunk_type_name(ci.natural_type_def));
        snprintf(tr->aim.detail1, sizeof(tr->aim.detail1),
                 qlcg_i18n_content_text("形态：%s | 冻结：%s（%.2f m）| 水深 %.1f m | 水温 %.1f℃"),
                 wf, fz, sw.ice_thickness, wl - gh, sw.temperature);
        if (sw.speed > 0.05f) {
            float ang = atan2f(-sw.vz, sw.vx);
            int dir8 = ((int)roundf(ang / (QLCG_PI * 0.25f)) + 8) % 8;
            snprintf(tr->aim.detail2, sizeof(tr->aim.detail2),
                     qlcg_i18n_content_text("流向：%s | 流速 %.1f m/s | 流量 %.0f m³/s | 河宽 %.0f m"),
                     qlcg_i18n_content_text(FLOW_DIR_NAMES[dir8]), sw.speed, sw.discharge, sw.width_m);
        } else {
            snprintf(tr->aim.detail2, sizeof(tr->aim.detail2), qlcg_i18n_content_text("静水 | 冰厚 %.2f m | 距离 %.1f m"),
                     sw.ice_thickness, hdist);
        }
    } else {
        tr->aim.kind = AIM_HIT_GROUND;
        char elev_str[48];
        float elev_y = in_cave_hit ? hy : gh;
        qlcg_format_elevation(s->measurement_system, elev_y, elev_str, sizeof(elev_str));
        const ChunkTypeDef *display=qlcg_inspect_display_type(&ci);
        snprintf(tr->aim.title, sizeof(tr->aim.title), qlcg_t("probe.surface.title"), display->code, qlcg_inspect_display_name(w,&ci));
        snprintf(tr->aim.detail1, sizeof(tr->aim.detail1), qlcg_i18n_content_text("海拔 %s | 气温 %.1f℃ | 湿润 %.0f%%"),
                 elev_str, ci.temperature, ci.moisture * 100.0f);
        snprintf(tr->aim.detail2, sizeof(tr->aim.detail2), qlcg_i18n_content_text("区块 (%d, %d) | 距离 %.1f m"), cx, cz, hdist);
    }
}

