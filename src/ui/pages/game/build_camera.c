#include "build_workspace.h"
#include "terrain3d/terrain_settlement.h"
#include "terrain3d/terrain_shader_common.h"
#include "systems/world/world_infinite.h"
#include "systems/world/settlement/world_town.h"
#include "systems/model/plants/plant_material.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float build_ground(float wx, float wz) {
    return qlcg_region_height_at(build.region, wx - build.region->center_x, wz - build.region->center_z);
}

static bool build_water_tool(void) {
    return !build.mode && (build.action == B_EXPAND || build.action == B_RELEASE);
}

static float build_water_height(float x, float z) {
    return qlcg_region_water_at(build.region, x - build.region->center_x, z - build.region->center_z);
}

static float build_pick_height(float x, float z) {
    float land = build_ground(x, z);
    return build_water_tool() ? fmaxf(land, build_water_height(x, z)) : land;
}

void game_build_gesture(float zoom,float angle) {
    if(!game_build_editing() || build.dialog || build.styles) return;
    if(build.plan_map && !build.mode && build.plan_scale>0 && zoom>0) {
        build.plan_scale=qlcg_clampf(build.plan_scale/zoom,build.plan_min_scale,96);
        return;
    }
    QlcgParcel r=build_active_bounds();
    float span=fmaxf(1,fmaxf(r.width,r.depth)/32.f);
    build.distance=qlcg_clampf(build.distance*zoom,build.mode?6:48,build.mode?45.f*span:720.f);
    build.yaw+=angle;
}
void build_camera(UiContext *ui,bool canvas) {
    double now=qlcg_time_ms();
    float dt=(float)fmin(.08,fmax(0,(now-build.last_time)*.001));
    build.last_time=now;
    float c=cosf(build.yaw),s=sinf(build.yaw),v=dt*build.distance*.8f;
    float side=0,ahead=0;
    if(!app_text_input_active()) {
        side=v*(qlcg_platform_key_down('D')-qlcg_platform_key_down('A'));
        ahead=v*(qlcg_platform_key_down('W')-qlcg_platform_key_down('S'));
        build.yaw+=dt*1.45f*(qlcg_platform_key_down('E')-qlcg_platform_key_down('Q'));
    }
    if(canvas) {
        float dx=(float)(ui->mouse_x-build.last_x),dy=(float)(ui->mouse_y-build.last_y);
        if(ui->right_down) {
            build.yaw+=dx*.007f;build.pitch=qlcg_clampf(build.pitch-dy*.006f,-1.5359f,-.2618f);build.view=0;
        }
        if(qlcg_platform_key_down(4) || (ui->pointer_touch && ui->mouse_down && !ui->mouse_pressed && !build.area_drag && !build.painting && (build.mode || build.plan_tool==PLAN_POINT))) {
            float scale=build.distance/(float)ui->win_h;
            side-=dx*scale;ahead+=dy*scale;
        }
        if(ui->wheel_delta) build_nav_zoom(powf(.83f,ui->wheel_delta/120.f));
    }
    build.last_x=ui->mouse_x;build.last_y=ui->mouse_y;
    build.fx+=c*side+s*ahead;build.fz+=s*side-c*ahead;
    if(build.mode) {
        const QlcgLot *lot=build_lot();
        if(lot) {
            QlcgParcel r=build_active_bounds();
            build.fx=qlcg_clampf(build.fx,(float)r.x-4,(float)r.x+r.width+4);
            build.fz=qlcg_clampf(build.fz,(float)r.z-4,(float)r.z+r.depth+4);
        }
    }
}
bool build_project(UiContext *ui,float x,float y,float z,float *sx,float *sy) {
    float a[]={x-build.eye[0],y-build.eye[1],z-build.eye[2]};
    float d=qlcg_dot3(a,build.forward);
    if(!isfinite(d) || d<.15f) return false;
    float f=build.focal/(build.view==1?build.distance:d);
    *sx=ui->win_w*.5f+f*qlcg_dot3(a,build.right);
    *sy=ui->win_h*.5f-f*qlcg_dot3(a,build.up);
    return true;
}
static void build_pointer_ray(UiContext *ui, float origin[3], float dir[3]) {
    float u = (ui->mouse_x - ui->win_w * .5f) / build.focal;
    float v = (ui->win_h * .5f - ui->mouse_y) / build.focal;
    for (int i = 0; i < 3; i++) {
        float offset = u * build.right[i] + v * build.up[i];
        origin[i] = build.eye[i] + (build.view == 1 ? offset * build.distance : 0);
        dir[i] = build.forward[i] + (build.view == 1 ? 0 : offset);
    }
}

typedef struct { int west, north, east, south; } BuildPickCells;

static float build_pointer_limit(const float origin[3], bool land, float wx, float wz) {
    if (!land) return fmaxf(320, build.distance * 2);
    float height = workspace.room_mode == BUILD_ROOM_EDIT ? build_room_floor_y() : build_ground(wx, wz);
    float to_ground[] = { wx - origin[0], height - origin[1], wz - origin[2] };
    return qlcg_dot3(to_ground, build.forward) + .02f;
}

static BuildPickCells build_roof_pick_cells(const float origin[3], const float dir[3], float limit) {
    QlcgParcel r = build_active_bounds();
    double x = origin[0] + dir[0] * limit, z = origin[2] + dir[2] * limit;
    return (BuildPickCells){
        (int)floor(fmax(r.x, fmin(x, origin[0]) - 32) / 32),
        (int)floor(fmax(r.z, fmin(z, origin[2]) - 32) / 32),
        (int)floor(fmin(r.x + r.width - 1, fmax(x, origin[0]) + 32) / 32),
        (int)floor(fmin(r.z + r.depth - 1, fmax(z, origin[2]) + 32) / 32)
    };
}

bool build_is_roof_model(int model) {
    if (model < 0) return false;
    if (qlcg_building_roof_info(model, NULL)) return true;
    const QlcgBuildingItem *item = qlcg_building_item_from_handle(model);
    return item && (item->category == QLCG_ITEM_ROOF || item->category == QLCG_ITEM_ROOF_FRAME ||
                    item->subtype == QLCG_ITEM_ROOF_FRAME || item->category == QLCG_ITEM_ROOF_DECOR ||
                    item->subtype == QLCG_ITEM_ROOF_TILE || item->subtype == QLCG_ITEM_GABLE_WALL);
}

static void build_pick_mounted_fixture(UiContext *ui, float *wx, float *wz, bool land) {
    if ((build.mode != BUILD_HOUSE && build.mode != BUILD_BUY) || build.moving >= 0 ||
        (build.action != B_MOVE && build.action != B_COPY && build.action != B_REMOVE))
        return;
    float origin[3], dir[3];
    build_pointer_ray(ui, origin, dir);
    float nearest = build_pointer_limit(origin, land, *wx, *wz);
    BuildPickCells area = build_roof_pick_cells(origin, dir, nearest);
    for (int z = area.north; z <= area.south; z++) {
        for (int x = area.west; x <= area.east; x++) {
            if (!build_contains(x, z)) continue;
            const QlcgLot *lot = qlcg_lot_at(build.world, x, z);
            const RegionData *chunk = build_chunk(x, z);
            if (!lot || !chunk) continue;
            for (int i = 0; i < lot->count; i++) {
                const QlcgSettlementPart *part = lot->parts + i;
                const QlcgBuildingItem *item = qlcg_building_item_from_handle(part->model);
                bool roof = qlcg_building_roof_info(part->model, NULL) ||
                            ((part->flags & QLCG_PART_SURFACE) && part->parent >= 0 && part->slot >= 6 &&
                             qlcg_building_roof_info(lot->parts[part->parent].model, NULL) && qlcg_roof_ornament_role(part->model));
                bool ground = item && (item->category == QLCG_ITEM_FOUNDATION || item->category == QLCG_ITEM_FLOOR_TILE ||
                                       qlcg_lot_is_room_frame(part->model));
                if (workspace.room_mode != BUILD_ROOM_EDIT && workspace.floor_mode == BUILD_FLOOR_ALL && !roof && !ground && (!(part->flags & QLCG_PART_SURFACE) || !item ||
                    (item->category != QLCG_ITEM_WINDOW && !qlcg_lot_decoration_surface(item))))
                    continue;
                if (!build_part_pickable(lot, x, z, i)) continue;
                float hit = build_part_ray(chunk, lot, i, origin, dir, nearest, NULL);
                if (hit >= nearest || (!roof && part->parent >= 0 && build_part_pickable(lot,x,z,part->parent) &&
                    build_part_ray(chunk, lot, part->parent, origin, dir, hit, NULL) < hit - .001f))
                    continue;
                nearest = hit;
                *wx = origin[0] + dir[0] * hit;
                *wz = origin[2] + dir[2] * hit;
                build.mount_pick.hit = true;
                build.mount_pick.selection = true;
                build.mount_pick.cx = x;
                build.mount_pick.cz = z;
                build.mount_pick.host = i;
            }
        }
    }
}

static void build_pick_foundation_deck(UiContext *ui, float *wx, float *wz, bool land) {
    if (build.mode != BUILD_HOUSE || (build.action != B_PLACE && !(build.action == B_MOVE && build.moving >= 0)))
        return;
    const QlcgBuildingItem *item = qlcg_building_item_from_handle(build.model);
    if (!item || (item->category != QLCG_ITEM_FLOOR_TILE && !qlcg_lot_is_room_frame(build.model))) return;
    float origin[3], dir[3];
    build_pointer_ray(ui, origin, dir);
    if (dir[1] >= -.0001f) return;
    float nearest = build_pointer_limit(origin, land, *wx, *wz);
    BuildPickCells area = build_roof_pick_cells(origin, dir, nearest);
    for (int z = area.north; z <= area.south; z++) {
        for (int x = area.west; x <= area.east; x++) {
            if (!build_contains(x, z)) continue;
            const QlcgLot *lot = qlcg_lot_at(build.world, x, z);
            const RegionData *chunk = build_chunk(x, z);
            if (!lot || !chunk) continue;
            for (int i = 0; i < lot->count; i++) {
                const QlcgSettlementPart *host = lot->parts + i;
                if (!qlcg_building_foundation_info(host->model, NULL) || !build_part_pickable(lot, x, z, i) ||
                    (x == build.move_cx && z == build.move_cz && qlcg_lot_branch_contains(lot, build.moving, i)))
                    continue;
                float t = (host->base_y + host->y - origin[1]) / dir[1];
                if (t <= 0 || t >= nearest) continue;
                float px = origin[0] + dir[0] * t, pz = origin[2] + dir[2] * t;
                if (!qlcg_lot_foundation_contains(host, px - chunk->center_x, pz - chunk->center_z)) continue;
                nearest = t;
                *wx = px;
                *wz = pz;
                build.mount_pick.hit = build.mount_pick.foundation = true;
                build.mount_pick.cx = x;
                build.mount_pick.cz = z;
                build.mount_pick.host = i;
            }
        }
    }
    build_layers_pick_top(origin, dir, nearest, wx, wz);
}

static bool build_pick_roof_socket(const QlcgSettlementPart *host, const QlcgBuildingItem *item, int kind,
                                 const float a[3], const float v[3], float *nearest, int *face, int *column, int *row) {
    *column = *row = 0;
    if (kind == QLCG_ITEM_ROOF_FRAME) {
        if (!qlcg_lot_is_room_frame(host->model) || fabsf(v[1]) < .00001f) return false;
        const float *lo = item->model.bounds_min, *hi = item->model.bounds_max;
        float t = (hi[1] * host->scale - a[1]) / v[1];
        float x = (a[0] + t * v[0]) / host->scale, z = (a[2] + t * v[2]) / host->scale;
        if (t <= 0 || t >= *nearest || x < lo[0] || x > hi[0] || z < lo[2] || z > hi[2]) return false;
        *nearest = t;
        *face = 0;
        return true;
    }
    QlcgRoofSpec s;
    if (item->subtype != QLCG_ITEM_ROOF_FRAME || !qlcg_building_roof_info(host->model, &s)) return false;
    double origin[3], ray[3], closest = *nearest;
    for (int i = 0; i < 3; i++) { origin[i] = a[i] / host->scale; ray[i] = v[i] / host->scale; }
    bool tile = kind == QLCG_ITEM_ROOF_TILE || kind == QLCG_ITEM_ROOF_DECOR, hit = false;
    if (kind == QLCG_ITEM_ROOF_DECOR && qlcg_roof_ornament_role(build.model) == ROOF_DECOR_DECK && s.shape != ROOF_FLAT)
        return false;
    for (int i = tile ? 0 : ROOF_END; i < (tile ? ROOF_END : ROOF_FACE_COUNT); i++) {
        QlcgRoofFace f;
        if (!qlcg_roof_face(&s, i, &f) || f.normal[0] * ray[0] + f.normal[1] * ray[1] + f.normal[2] * ray[2] >= 0)
            continue;
        if (qlcg_roof_hit(&f, origin, ray, &closest, tile ? column : NULL, tile ? row : NULL)) {
            *face = i;
            hit = true;
        }
    }
    if (hit) *nearest = (float)closest;
    return hit;
}

static void build_pick_fixture_wall(UiContext *ui, float *wx, float *wz, bool land) {
    if ((build.mode != BUILD_HOUSE && build.mode != BUILD_BUY) ||
        (build.action != B_PLACE && !(build.action == B_MOVE && build.moving >= 0)))
        return;
    const QlcgBuildingItem *fixture = qlcg_building_item_from_handle(build.model);
    const QlcgBuildingItemKind decor = qlcg_lot_decoration_surface(fixture);
    if (!fixture) return;
    int roof = fixture->category == QLCG_ITEM_WALL ? QLCG_ITEM_GABLE_WALL :
               qlcg_building_roof_info(build.model, NULL) ? fixture->subtype : QLCG_ITEM_NONE;
    if (build.mode == BUILD_HOUSE && qlcg_roof_ornament_role(build.model)) roof = QLCG_ITEM_ROOF_DECOR;
    if (!roof && !decor && fixture->category != QLCG_ITEM_DOOR && fixture->category != QLCG_ITEM_WINDOW) return;
    if (!land && !roof && workspace.room_mode != BUILD_ROOM_EDIT) return;
    const bool hanging = decor == QLCG_ITEM_PENDANT;
    const bool horizontal = hanging || decor == QLCG_ITEM_TABLE_DECOR || decor == QLCG_ITEM_FLOOR_DECOR;
    build.mount_pick.active = decor != QLCG_ITEM_NONE || (roof && roof != QLCG_ITEM_GABLE_WALL);
    float origin[3], dir[3];
    build_pointer_ray(ui, origin, dir);
    int cx = (int)floorf(*wx / 32), cz = (int)floorf(*wz / 32);
    bool ray_cells = roof || workspace.room_mode == BUILD_ROOM_EDIT;
    float nearest = ray_cells ? build_pointer_limit(origin, land, *wx, *wz) : INFINITY;
    BuildPickCells area = ray_cells ? build_roof_pick_cells(origin, dir, nearest) : (BuildPickCells){ cx - 1, cz - 1, cx + 1, cz + 1 };
    for (int z = area.north; z <= area.south; z++) {
        for (int x = area.west; x <= area.east; x++) {
            if (!build_contains(x, z)) continue;
            const QlcgLot *lot = qlcg_lot_at(build.world, x, z);
            RegionData *chunk = qlcg_region_chunk_at(build.region, (x - build.region->center_cx) * 32.f,
                                                     (z - build.region->center_cz) * 32.f, NULL, NULL);
            if (!lot || !chunk) continue;
            for (int i = 0; i < lot->count; i++) {
                if (!build_part_pickable(lot, x, z, i) ||
                    (x == build.move_cx && z == build.move_cz && qlcg_lot_branch_contains(lot, build.moving, i)))
                    continue;
                const QlcgSettlementPart *wall = lot->parts + i;
                const QlcgBuildingItem *item = qlcg_building_item_from_handle(wall->model);
                if (!item) continue;
                if (roof) {
                    if (item->category != QLCG_ITEM_FRAME) continue;
                } else if (hanging || decor == QLCG_ITEM_FLOOR_DECOR) {
                    if (item->category != QLCG_ITEM_ROOF && item->category != QLCG_ITEM_FRAME) continue;
                } else if (item->category != (horizontal ?
                    (decor == QLCG_ITEM_TABLE_DECOR ? QLCG_ITEM_TABLE : QLCG_ITEM_ROOF) : QLCG_ITEM_WALL))
                    continue;
                const float *lo = item->model.bounds_min, *hi = item->model.bounds_max;
                int axis = hi[2] - lo[2] > hi[0] - lo[0] ? 2 : 0, normal = 2 - axis;
                float xx = chunk->center_x + wall->x, zz = chunk->center_z + wall->z;
                float base, sx, sz;
                const QlcgSettlementPart *root = wall;
                while (root->parent >= 0) root = lot->parts + root->parent;
                if (!qlcg_settlement_part_base(chunk, root, &base, &sx, &sz)) continue;
                base += (wall->x - root->x) * sx + (wall->z - root->z) * sz;
                float c = cosf(wall->yaw), s = sinf(wall->yaw), ox = origin[0] - xx, oz = origin[2] - zz;
                float a[] = { c * ox + s * oz, origin[1] - base - wall->y - sx * ox - sz * oz, c * oz - s * ox };
                float v[] = { c * dir[0] + s * dir[2], dir[1] - sx * dir[0] - sz * dir[2], c * dir[2] - s * dir[0] };
                if (roof) {
                    int face, col, row;
                    if (build_pick_roof_socket(wall, item, roof, a, v, &nearest, &face, &col, &row)) {
                        *wx = origin[0] + dir[0] * nearest;
                        *wz = origin[2] + dir[2] * nearest;
                        build.mount_pick.roof = build.mount_pick.hit = true;
                        build.mount_pick.cx = x;
                        build.mount_pick.cz = z;
                        build.mount_pick.host = i;
                        build.mount_pick.slot = face;
                        build.mount_pick.column = col;
                        build.mount_pick.row = row;
                    }
                    continue;
                }
                if (horizontal) { axis = 0; normal = 1; }
                if (fabsf(v[normal]) < .0001f || (horizontal && v[normal] >= 0)) continue;
                for (int slot = 0; slot < (hanging ? 16 : 1); slot++) {
                    float fl[3], cl[3], edge;
                    if (horizontal) {
                        bool exists = hanging ? qlcg_lot_hanging_surface(item, slot, fl, cl) :
                                                qlcg_lot_horizontal_surface(item, fl, cl);
                        if (!exists) break;
                        edge = fl[1] * wall->scale;
                    } else edge = (float)(v[normal] < 0 ? hi[normal] : lo[normal]) * wall->scale;
                    float t = (edge - a[normal]) / v[normal];
                    if (t <= 0 || t >= nearest) continue;
                    if (decor == QLCG_ITEM_WALL_DECOR && !qlcg_lot_wall_aperture_at(lot, i,
                        origin[0] - chunk->center_x + t * dir[0], wall->y + a[1] + t * v[1],
                        origin[2] - chunk->center_z + t * dir[2])) {
                        t = build_part_ray(chunk, lot, i, origin, dir, nearest, NULL);
                        if (t >= nearest) continue;
                    }
                    const float hit_axis = a[axis] + t * v[axis], hit_y = a[1] + t * v[1], hit_z = a[2] + t * v[2];
                    if (horizontal) {
                        if (hit_axis < fl[0] * wall->scale || hit_axis > cl[0] * wall->scale ||
                            hit_z < fl[2] * wall->scale || hit_z > cl[2] * wall->scale) continue;
                    } else if (hit_axis < lo[axis] * wall->scale || hit_axis > hi[axis] * wall->scale ||
                               hit_y < lo[1] * wall->scale || hit_y > hi[1] * wall->scale) continue;
                    nearest = t;
                    *wx = origin[0] + dir[0] * t;
                    *wz = origin[2] + dir[2] * t;
                    if (decor) {
                        build.mount_pick.hit = true;
                        build.mount_pick.cx = x;
                        build.mount_pick.cz = z;
                        build.mount_pick.host = i;
                        build.mount_pick.slot = slot;
                        build.mount_pick.height = wall->y + hit_y;
                    }
                }
            }
        }
    }
    if (build.mount_pick.roof && build.action == B_PLACE && (roof == QLCG_ITEM_ROOF_TILE || roof == QLCG_ITEM_GABLE_WALL))
        build.mount_pick.replace = qlcg_lot_roof_cover_at(qlcg_lot_at(build.world, build.mount_pick.cx, build.mount_pick.cz),
            build.mount_pick.host, build.mount_pick.slot, build.mount_pick.column, build.mount_pick.row);
}

static bool build_pick_surface(UiContext *ui, float *wx, float *wz) {
    float origin[3], dir[3];
    build_pointer_ray(ui, origin, dir);
    if (workspace.room_mode == BUILD_ROOM_EDIT) return build_room_floor_hit(origin, dir, wx, wz);
    float previous = 0;
    for (float t = .2f; t < fmaxf(320, build.distance * 2);) {
        float x = origin[0] + dir[0] * t, z = origin[2] + dir[2] * t;
        float diff = origin[1] + dir[1] * t - build_pick_height(x, z);
        if (isfinite(diff) && diff <= 0) {
            float hi = t, lo = previous;
            for (int j = 0; j < 12; j++) {
                float m = (lo + hi) * .5f;
                float h = build_pick_height(origin[0] + dir[0] * m, origin[2] + dir[2] * m);
                if (origin[1] + dir[1] * m > h) lo = m; else hi = m;
            }
            *wx = origin[0] + dir[0] * hi;
            *wz = origin[2] + dir[2] * hi;
            return true;
        }
        previous = t;
        t += isfinite(diff) ? qlcg_clampf(diff * .42f, .30f, 5) : 3;
    }
    return false;
}

static const PropInstance *build_ray_plant(UiContext *ui, float wx, float wz, int *cx, int *cz) {
    float y = build_ground(wx, wz);
    if (!isfinite(y)) return NULL;
    float o[3], dir[3];
    build_pointer_ray(ui, o, dir);
    float best = (wx - o[0]) * build.forward[0] + (y - o[1]) * build.forward[1] + (wz - o[2]) * build.forward[2] + .2f;
    const PropInstance *picked = NULL;
    const QlcgLot *lot = build_lot();
    if (!lot) return NULL;
    int west = build.cx - lot->offset_x, north = build.cz - lot->offset_z;
    RegionStream *stream = build.region->stream;
    for (int i = 0; i < stream->count; i++) {
        const RegionData *c = stream->slots[stream->active[i]].data;
        if (!c || !c->tree_count || c->center_cx < west || c->center_cx > west + lot->extra_x ||
            c->center_cz < north || c->center_cz > north + lot->extra_z) continue;
        for (int j = 0; j < c->tree_count; j++) {
            const PropInstance *p = c->trees + j;
            float rx = fmaxf(.3f, p->scale_x * .38f), ry = fmaxf(.3f, p->scale_y * .5f);
            float sx = (o[0] - c->center_x - p->x) / rx, sz = (o[2] - c->center_z - p->z) / rx;
            float sy = (o[1] - p->y - ry) / ry, dx = dir[0] / rx, dz = dir[2] / rx, dy = dir[1] / ry;
            float a = dx * dx + dy * dy + dz * dz, b = sx * dx + sy * dy + sz * dz, disc = b * b - a * (sx * sx + sy * sy + sz * sz - 1);
            if (disc < 0) continue;
            float t = (-b - sqrtf(disc)) / a;
            if (t < 0 || t >= best) continue;
            if (!build_contains(c->center_cx, c->center_cz)) break;
            picked = p;
            best = t;
            *cx = c->center_cx;
            *cz = c->center_cz;
        }
    }
    return picked;
}

static void build_ground_line(UiContext *ui, float x, float z, float ex, float ez, uint32_t color, float weight, bool dashed) {
    int n = (int)ceilf(hypotf(ex - x, ez - z) / 2);
    float ax = 0, ay = 0;
    bool prev = false;
    for (int i = 0; i <= n; i++) {
        float t = n ? (float)i / n : 0, wx = x + (ex - x) * t, wz = z + (ez - z) * t, bx = 0, by = 0;
        bool visible = build_project(ui, wx, build_pick_height(wx, wz) + .06f, wz, &bx, &by);
        if (prev && visible && (!dashed || (i % 2))) ui_draw_line(ui, ax, ay, bx, by, weight, color);
        prev = visible;
        ax = bx;
        ay = by;
    }
}

static void build_draw_parcel(UiContext *ui, QlcgParcel r, uint32_t color, float weight, bool dash) {
    float x = (float)r.x, z = (float)r.z, ex = x + r.width, ez = z + r.depth;
    build_ground_line(ui, x, z, ex, z, color, weight, dash);
    build_ground_line(ui, x, ez, ex, ez, color, weight, dash);
    build_ground_line(ui, x, z, x, ez, color, weight, dash);
    build_ground_line(ui, ex, z, ex, ez, color, weight, dash);
}

static void build_outline(UiContext *ui, int cx, int cz, uint32_t color, float weight, bool dash) {
    build_draw_parcel(ui, (QlcgParcel){ cx * 32, cz * 32, 32, 32 }, color, weight, dash);
}

static void build_water_outline(UiContext *ui, MacroWorld *owner, const QlcgWaterTarget *target,
                              float x, float z, int cx, int cz, uint32_t color) {
    QlcgWaterSectionPoint points[QLCG_WATER_RIVER_POINTS];
    QlcgWaterTarget found;
    if (!qlcg_water_river_piece(owner, &target->key, 0, &found, points)) {
        build_outline(ui, cx, cz, color, 2.2f, false);
        return;
    }
    double local_x, local_z;
    qlcg_infinite_resolve(build.world, x, z, &local_x, &local_z);
    float ox = x - (float)local_x, oz = z - (float)local_z;
    for (int i = 1; i < QLCG_WATER_RIVER_POINTS; i++) {
        const QlcgWaterSectionPoint *a = points + i - 1, *b = points + i;
        build_ground_line(ui, (float)a->left_x + ox, (float)a->left_z + oz, (float)b->left_x + ox, (float)b->left_z + oz, color, 2.4f, false);
        build_ground_line(ui, (float)a->right_x + ox, (float)a->right_z + oz, (float)b->right_x + ox, (float)b->right_z + oz, color, 2.4f, false);
    }
}

static void build_draw_world_pill(UiContext *ui, float sx, float sy, const char *label, uint32_t bg, uint32_t border, uint32_t ink, float u) {
    if (!label || !label[0]) return;
    float px = build_workspace_font(ui, 11.5f, 20 * u);
    float tw = (float)ui_text_width_px(ui, UI_FACE_BODY, px, true, label);
    float w = tw + 12 * u, h = 20 * u;
    float x = sx - w * .5f, y = sy - h * .5f;
    ui_draw_rect(ui, x, y, w, h, bg);
    ui_draw_border(ui, x, y, w, h, 1, border);
    ui_draw_text_px_center(ui, UI_FACE_BODY, px, true, sx, y + (h - ui_line_height(UI_FACE_BODY, px)) * .5f, label, ink);
}

static bool build_owns_chunk(int cx, int cz) {
    QlcgCivTerritory t;
    return qlcg_civ_territory_at(build.world, cx, cz, &t) && t.faction == build.faction;
}

static const char *const build_zone_names[] = { "未定", "住宅", "农业", "商业", "工坊", "公共" };

static bool build_draw_macro_grid(UiContext *ui, float u, bool canvas) {
    bool switched = false;
    uint32_t gold = ui_rgba(247, 198, 92, 250);
    uint32_t edge_col = ui_rgba(92, 230, 198, 225);
    int cx = (int)floorf(build.fx / 32), cz = (int)floorf(build.fz / 32);
    int radius = qlcg_clampi((int)ceilf(build.distance / 32) + 2, 4, 24);
    bool show_zones = workspace.show_zone_overlay || build.action == B_ZONE;

    for (int z = cz - radius; z <= cz + radius; z++) {
        for (int x = cx - radius; x <= cx + radius; x++) {
            const RegionData *chunk = qlcg_region_chunk_at(build.region, (x - build.region->center_cx) * 32.f,
                                                           (z - build.region->center_cz) * 32.f, NULL, NULL);
            if (!chunk) continue;
            float sx, sy;
            if (!build_project(ui, (x + .5f) * 32, qlcg_region_height_at(chunk, 0, 0), (z + .5f) * 32, &sx, &sy) ||
                sx < -ui->win_w * .25f || sx > ui->win_w * 1.25f || sy < -ui->win_h * .25f || sy > ui->win_h * 1.25f)
                continue;
            QlcgCivTerritory t;
            if (qlcg_civ_territory_at(build.world, x, z, &t) && t.faction == build.faction) {
                float wx0 = x * 32.f, wz0 = z * 32.f, wx1 = wx0 + 32.f, wz1 = wz0 + 32.f;
                if (!build_owns_chunk(x - 1, z)) build_ground_line(ui, wx0, wz0, wx0, wz1, edge_col, 2.8f, false);
                if (!build_owns_chunk(x + 1, z)) build_ground_line(ui, wx1, wz0, wx1, wz1, edge_col, 2.8f, false);
                if (!build_owns_chunk(x, z - 1)) build_ground_line(ui, wx0, wz0, wx1, wz0, edge_col, 2.8f, false);
                if (!build_owns_chunk(x, z + 1)) build_ground_line(ui, wx0, wz1, wx1, wz1, edge_col, 2.8f, false);

                if (build_flag_target(x, z)) {
                    build_outline(ui, x, z, gold, 3.0f, false);
                    if (build.distance < 360) {
                        const char *site_name = qlcg_site_display_name(build.world, x, z);
                        build_draw_world_pill(ui, sx, sy - 14 * u,
                                            (site_name && site_name[0]) ? site_name : "社区中心",
                                            ui_rgba(32, 24, 18, 220), gold, gold, u);
                    }
                }

                const QlcgLot *lot = qlcg_lot_local(t.owner, t.cx, t.cz);
                bool locked = build_zone_locked(&t);
                if (show_zones) {
                    int purpose = qlcg_land_purpose(t.owner, t.cx, t.cz, t.faction->id);
                    if (locked && build.action == B_ZONE) {
                        build_draw_parcel(ui, (QlcgParcel){ x * 32 + 1, z * 32 + 1, 30, 30 }, ui_rgba(235, 86, 76, 240), 2.5f, true);
                    } else if (purpose > 0 && purpose < LAND_PURPOSE_COUNT) {
                        uint32_t zcol = build_purpose_color(purpose, 235);
                        build_draw_parcel(ui, (QlcgParcel){ x * 32 + 2, z * 32 + 2, 28, 28 }, zcol, 2.4f, false);
                        if (build.distance < 240 && !build_flag_target(x, z) && (!lot || (!lot->parcel_count && lot->type == LOT_LAND))) {
                            build_draw_world_pill(ui, sx, sy, build_zone_names[purpose],
                                                ui_rgba(20, 24, 28, 185), zcol, ui_rgba(248, 246, 240, 240), u);
                        }
                    }
                }

                if (lot && !lot->parcel_count && lot->type == LOT_PRESET) {
                    build_draw_parcel(ui, qlcg_parcel_world(qlcg_lot_footprint(lot), x, z), ui_rgba(241, 232, 202, 220), 1.8f, false);
                }
                for (unsigned i = 0; lot && i < lot->parcel_count; i++) {
                    QlcgParcel p = qlcg_parcel_world(lot->parcels[i], x, z);
                    int west = x * 32, north = z * 32, east = west + 32, south = north + 32;
                    float l = fmaxf(west, p.x), n = fmaxf(north, p.z), r = fminf(east, p.x + p.width), b = fminf(south, p.z + p.depth);
                    uint32_t edge = ui_rgba(241, 232, 202, 220);
                    if (l == p.x) build_ground_line(ui, l, n, l, b, edge, 1.8f, false);
                    if (r == p.x + p.width) build_ground_line(ui, r, n, r, b, edge, 1.8f, false);
                    if (n == p.z) build_ground_line(ui, l, n, r, n, edge, 1.8f, false);
                    if (b == p.z + p.depth) build_ground_line(ui, l, b, r, b, edge, 1.8f, false);
                }
            } else if (build.action == B_EXPAND && build_candidate(x, z)) {
                build_outline(ui, x, z, ui_rgba(148, 236, 178, 175), 1.4f, true);
            }
        }
    }

    if (build_parcel_selected()) {
        build_draw_parcel(ui, build.parcel, ui_rgba(255, 246, 178, 255), 2.8f, false);
    } else {
        build_outline(ui, build.cx, build.cz, ui_rgba(255, 246, 178, 230), 2.0f, false);
    }

    if (workspace.show_parcel_badges && build.distance < 360 && build.plan == PLAN_PARCEL) {
        for (int z = cz - 5; z <= cz + 5; z++) {
            for (int x = cx - 5; x <= cx + 5; x++) {
                if (!build_owns_chunk(x, z) || build_flag_target(x, z)) continue;
                const QlcgLot *lot = qlcg_lot_at(build.world, x, z);
                if (!lot) continue;
                if (lot->parcel_count > 0) {
                    for (unsigned i = 0; i < lot->parcel_count; i++) {
                        QlcgParcel p = qlcg_parcel_world(lot->parcels[i], x, z);
                        int ocx = (int)floor((p.x + p.width * .5) / 32.0);
                        int ocz = (int)floor((p.z + p.depth * .5) / 32.0);
                        if (ocx != x || ocz != z) continue;
                        if (p.type != LOT_CUSTOM && p.type != LOT_PRESET) continue;
                        float px = p.x + p.width * .5f, pz = p.z + p.depth * .5f;
                        float sx, sy;
                        if (!build_project(ui, px, build_ground(px, pz) + 1.8f, pz, &sx, &sy)) continue;
                        bool sel = build_parcel_selected() && qlcg_parcel_equal(build.parcel, p);
                        char tag[64];
                        snprintf(tag, sizeof(tag), "%s %dx%dm",
                                 p.type == LOT_PRESET ? "营地院落" : "自定义用地", p.width, p.depth);
                        build_draw_world_pill(ui, sx, sy, tag,
                                            sel ? ui_rgba(28, 62, 52, 230) : ui_rgba(24, 26, 30, 200),
                                            sel ? ui_rgba(120, 238, 178, 255) : ui_rgba(240, 213, 156, 200),
                                            ui_rgba(252, 250, 244, 255), u);
                        if (sel && build_can_open_parcel()) {
                            UiRect b1 = { sx - 64 * u, sy + 13 * u, 62 * u, 21 * u };
                            UiRect b2 = { sx + 2 * u, sy + 13 * u, 62 * u, 21 * u };
                            bool h1 = canvas && !ui_pointer_blocked(ui) && build_hit(ui, b1);
                            bool h2 = canvas && !ui_pointer_blocked(ui) && build_hit(ui, b2);
                            ui_draw_rect(ui, b1.x, b1.y, b1.w, b1.h, h1 ? tk_of(ui, QL_ACCENT_UI) : ui_rgba(40, 96, 76, 235));
                            ui_draw_border(ui, b1.x, b1.y, b1.w, b1.h, 1, ui_rgba(130, 242, 184, 245));
                            build_workspace_text(ui, b1, 10.5f, true, 1, "建造框架", ui_rgba(255, 252, 246, 255));
                            ui_draw_rect(ui, b2.x, b2.y, b2.w, b2.h, h2 ? tk_of(ui, QL_ACCENT_UI) : ui_rgba(52, 72, 104, 235));
                            ui_draw_border(ui, b2.x, b2.y, b2.w, b2.h, 1, ui_rgba(160, 205, 248, 245));
                            build_workspace_text(ui, b2, 10.5f, true, 1, "室内陈设", ui_rgba(255, 252, 246, 255));
                            if (h1 && ui->mouse_clicked) {
                                ui_pointer_consume(ui);
                                build_workspace_switch_stage(BUILD_STAGE_HOUSE);
                                switched = true;
                            } else if (h2 && ui->mouse_clicked) {
                                ui_pointer_consume(ui);
                                build_workspace_switch_stage(BUILD_STAGE_BUY);
                                switched = true;
                            }
                        }
                    }
                } else if (lot->type == LOT_PRESET && !lot->offset_x && !lot->offset_z) {
                    QlcgParcel p = qlcg_parcel_world(qlcg_lot_footprint(lot), x, z);
                    float px = p.x + p.width * .5f, pz = p.z + p.depth * .5f;
                    float sx, sy;
                    if (build_project(ui, px, build_ground(px, pz) + 1.8f, pz, &sx, &sy)) {
                        char tag[64];
                        snprintf(tag, sizeof(tag), "营地院落 %dx%dm", p.width, p.depth);
                        build_draw_world_pill(ui, sx, sy, tag, ui_rgba(24, 26, 30, 200),
                                            ui_rgba(240, 213, 156, 200), ui_rgba(252, 250, 244, 255), u);
                    }
                }
            }
        }
    }
    return switched;
}

enum { BUILD_GHOST_MESHES = 36 };
typedef struct {
    const LpGeometry *geometry;
    GLuint vao, pos_vbo, col_vbo, ebo;
    bool has_colors;
    unsigned used;
} BuildGhostMesh;

static struct {
    GLuint program;
    BuildGhostMesh meshes[BUILD_GHOST_MESHES];
    unsigned serial;
    bool preset_ready;
    int pack, turn;
    uint32_t seed;
    QlcgLot preset;
} ghost_preview;

static void build_ghost_mesh_free(BuildGhostMesh *mesh) {
    qlcg_gl_delete_vertex_arrays(1, &mesh->vao);
    GLuint buffers[] = { mesh->pos_vbo, mesh->col_vbo, mesh->ebo };
    qlcg_gl_delete_buffers(3, buffers);
    *mesh = (BuildGhostMesh){0};
}

void build_preview_release(void) {
    for (int i = 0; i < BUILD_GHOST_MESHES; i++) build_ghost_mesh_free(ghost_preview.meshes + i);
    qlcg_gl_delete_program(ghost_preview.program);
    free(ghost_preview.preset.parts);
    memset(&ghost_preview, 0, sizeof(ghost_preview));
}

static BuildGhostMesh *build_ghost_mesh(const LpGeometry *geometry) {
    BuildGhostMesh *slot = ghost_preview.meshes;
    for (int i = 0; i < BUILD_GHOST_MESHES; i++) {
        BuildGhostMesh *p = ghost_preview.meshes + i;
        if (p->geometry == geometry) {
            p->used = ++ghost_preview.serial;
            return p;
        }
        if (p->used < slot->used) slot = p;
    }
    if (slot->vao) build_ghost_mesh_free(slot);
    glGenVertexArrays(1, &slot->vao);
    glBindVertexArray(slot->vao);

    glGenBuffers(1, &slot->pos_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, slot->pos_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)geometry->vertex_count * 3 * sizeof(float), geometry->positions, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);

    slot->has_colors = geometry->colors != NULL;
    if (slot->has_colors) {
        glGenBuffers(1, &slot->col_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, slot->col_vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)geometry->vertex_count * 3 * sizeof(unsigned char), geometry->colors, GL_STATIC_DRAW);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 3, GL_UNSIGNED_BYTE, GL_TRUE, 0, NULL);
    }

    glGenBuffers(1, &slot->ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, slot->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)geometry->index_count * sizeof(uint32_t), geometry->indices, GL_STATIC_DRAW);
    slot->geometry = geometry;
    slot->used = ++ghost_preview.serial;
    return slot;
}

static const QlcgLot *build_preset_preview(int pack, uint32_t seed, int turn) {
    if (!qlcg_lot_style_available(pack, build.faction ? build.faction->level : 0)) return NULL;
    if (!ghost_preview.preset_ready || ghost_preview.pack != pack || ghost_preview.seed != seed || ghost_preview.turn != turn) {
        free(ghost_preview.preset.parts);
        ghost_preview.preset = (QlcgLot){0};
        ghost_preview.preset_ready = qlcg_lot_preset(&ghost_preview.preset, pack, seed, turn);
        ghost_preview.pack = pack;
        ghost_preview.seed = seed;
        ghost_preview.turn = turn;
    }
    return ghost_preview.preset_ready ? &ghost_preview.preset : NULL;
}

float build_ghost_base(int cx,int cz,const QlcgSettlementPart *part,const QlcgSettlementPart *host,
                       float base,float slope[2]) {
    slope[0]=slope[1]=0;
    if(!host && part->parent>=0 && (qlcg_lot_mounted_item(part) || qlcg_compound_manor_id(part->model))) {
        const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
        if(lot && part->parent<lot->count) {
            host=&lot->parts[part->parent];
            while(host->parent>=0) host=lot->parts+host->parent;
        }
    }
    if(!host && part->parent<0 && qlcg_compound_manor_id(part->model) && !part->flags) host=part;
    if(host) {
        const RegionData *chunk=build_chunk(cx,cz);
        float height,dx,dz;
        if(chunk && qlcg_settlement_part_base(chunk,host,&height,&dx,&dz)) {
            base=height+(part->x-host->x)*dx+(part->z-host->z)*dz;
            if(qlcg_compound_manor_id(host->model) && !host->flags) {slope[0]=dx;slope[1]=dz;}
        }
    }
    return base+part->y;
}
static void build_draw_ghost_3d(UiContext *ui, int cx, int cz, QlcgSettlementPart p, bool valid, int tint_mode,
                              const QlcgSettlementPart *preview_host) {
    if (!qlcg_extra_load(p.model)) return;
    const QlcgBuildingModel *m = qlcg_lot_model(p.model);
    if (!m || !m->geometry || !m->geometry->index_count) return;
    float wx = (cx + .5f) * CHUNK_SIZE + p.x, wz = (cz + .5f) * CHUNK_SIZE + p.z;
    float slope[2];
    float base = build_ghost_base(cx, cz, &p, preview_host,
                                 p.flags & QLCG_PART_ANCHOR ? p.base_y : build_ground(wx, wz), slope);
    if (!isfinite(base)) return;
    if (!ghost_preview.program) {
        static const char *vs =
            "layout(location=0) in vec3 aPosition;\n"
            "layout(location=2) in vec3 aColor;\n"
            "uniform vec3 uOffset,uForward,uRight,uUp;\n"
            "uniform vec2 uPixels,uYaw,uSlope;uniform bool uHasColor;\n"
            "uniform float uScale,uOrtho;\n"
            "out vec3 vPosition, vViewDir, vVertColor;\n"
            "void main(){\n"
            " vec3 rawC = uHasColor ? aColor : vec3(0.85);\n"
            " vec3 v=vec3(uYaw.x*aPosition.x-uYaw.y*aPosition.z,aPosition.y,uYaw.y*aPosition.x+uYaw.x*aPosition.z);\n"
            " v.y+=dot(v.xz,uSlope);\n"
            " vec3 p=uOffset+v*uScale;\n"
            " float d=dot(p,uForward), w=uOrtho>0.0?uOrtho:d;\n"
            " float ndcZ = uOrtho>0.0 ? clamp((d-0.15)/(uOrtho*3.0)*1.8-0.9, -0.95, 0.95) * w : (d<0.15 ? -2.0*w : w-0.25);\n"
            " gl_Position=vec4(dot(p,uRight)*uPixels.x,dot(p,uUp)*uPixels.y,ndcZ,w);\n"
            " vPosition = p;\n"
            " vViewDir = uOrtho>0.0 ? -uForward : normalize(-p);\n"
            " vVertColor = rawC;\n"
            "}\n";
        static const char *fs =
            QLCG_FACET_NORMAL
            "in vec3 vPosition, vViewDir, vVertColor;\n"
            "uniform vec4 uColor;\n"
            "out vec4 outColor;\n"
            "void main(){\n"
            " vec3 n = qlcgFacetNormal(vPosition);\n"
            " vec3 l = normalize(vec3(0.45, 0.82, 0.35));\n"
            " float diff = clamp(dot(n, l) * 0.5 + 0.5, 0.25, 1.0);\n"
            " float rim = pow(1.0 - clamp(abs(dot(n, normalize(vViewDir))), 0.0, 1.0), 2.0);\n"
            " vec3 base = mix(uColor.rgb, uColor.rgb * (0.55 + 0.45 * vVertColor), 0.35);\n"
            " vec3 col = base * diff + uColor.rgb * (rim * 0.45);\n"
            " float alpha = clamp(uColor.a + rim * 0.25, 0.15, 0.92);\n"
            " outColor = vec4(col, alpha);\n"
            "}\n";
        ghost_preview.program = qlcg_gl_compile_program(vs, fs);
        if (!ghost_preview.program) return;
    }

    ui_flush(ui);
    GLuint program = ghost_preview.program;
    const BuildGhostMesh *mesh = build_ghost_mesh(m->geometry);
    if (m->grounding) {
        float *positions = qlcg_settlement_grounded_positions(build_chunk(cx,cz),&p,m,base,slope[0],slope[1]);
        glBindBuffer(GL_ARRAY_BUFFER,mesh->pos_vbo);
        glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)m->geometry->vertex_count*3*sizeof(float),
            positions?positions:m->geometry->positions,GL_STREAM_DRAW);
        if (positions) slope[0]=slope[1]=0;
        free(positions);
    }
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glUseProgram(program);
    glUniform3f(qlcg_gl_uniform(program, "uOffset"), wx - build.eye[0], base - build.eye[1], wz - build.eye[2]);
    glUniform3fv(qlcg_gl_uniform(program, "uForward"), 1, build.forward);
    glUniform3fv(qlcg_gl_uniform(program, "uRight"), 1, build.right);
    glUniform3fv(qlcg_gl_uniform(program, "uUp"), 1, build.up);
    glUniform2f(qlcg_gl_uniform(program, "uPixels"), 2 * build.focal / ui->win_w, 2 * build.focal / ui->win_h);
    glUniform2f(qlcg_gl_uniform(program, "uYaw"), cosf(p.yaw), sinf(p.yaw));
    glUniform2f(qlcg_gl_uniform(program, "uSlope"), slope[0], slope[1]);
    glUniform1i(qlcg_gl_uniform(program, "uHasColor"), mesh->has_colors);
    glUniform1f(qlcg_gl_uniform(program, "uScale"), p.scale);
    glUniform1f(qlcg_gl_uniform(program, "uOrtho"), build.view == 1 ? build.distance : 0);

    float cr = .32f, cg = .88f, cb = .66f, ca = .56f;
    if (tint_mode == 1 || !valid) {
        cr = .94f; cg = .34f; cb = .28f; ca = .62f;
    } else if (tint_mode == 2) {
        cr = .98f; cg = .80f; cb = .36f; ca = .60f;
    }
    glUniform4f(qlcg_gl_uniform(program, "uColor"), cr, cg, cb, ca);
    glBindVertexArray(mesh->vao);
    glDrawElements(GL_TRIANGLES, m->geometry->index_count, GL_UNSIGNED_INT, 0);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    float x0 = m->bounds_min[0] * p.scale, x1 = m->bounds_max[0] * p.scale;
    float z0 = m->bounds_min[2] * p.scale, z1 = m->bounds_max[2] * p.scale;
    float c = cosf(p.yaw), s = sinf(p.yaw);
    float corners_x[4] = { x0, x1, x1, x0 };
    float corners_z[4] = { z0, z0, z1, z1 };
    bool isolated = workspace.room_mode == BUILD_ROOM_EDIT;
    float gy = isolated ? build_room_floor_y() : build_ground(wx, wz);
    float box_y = isfinite(gy) ? fmaxf(base + m->bounds_min[1] * p.scale, gy + .05f) : base;
    uint32_t frame_col = !valid || tint_mode == 1 ? ui_rgba(240, 96, 84, 240)
                       : tint_mode == 2 ? ui_rgba(250, 210, 96, 245)
                       : ui_rgba(104, 238, 176, 245);
    float sx[4], sy[4], gsx[4], gsy[4];
    bool vis[4], gvis[4];
    for (int i = 0; i < 4; i++) {
        float wpx = wx + c * corners_x[i] - s * corners_z[i];
        float wpz = wz + s * corners_x[i] + c * corners_z[i];
        vis[i] = build_project(ui, wpx, box_y, wpz, &sx[i], &sy[i]);
        float lgy = isolated ? gy : build_ground(wpx, wpz);
        gvis[i] = isfinite(lgy) && build_project(ui, wpx, lgy + .04f, wpz, &gsx[i], &gsy[i]);
    }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) & 3;
        if (vis[i] && vis[j]) ui_draw_line(ui, sx[i], sy[i], sx[j], sy[j], 2.0f, frame_col);
        if (vis[i] && gvis[i] && box_y > gy + .18f) {
            ui_draw_line(ui, sx[i], sy[i], gsx[i], gsy[i], 1.2f, with_alpha(frame_col, .55f));
            ui_draw_circle(ui, gsx[i], gsy[i], 2.5f, frame_col);
        }
    }

    float span_z = fmaxf(.45f, (z1 - z0) * .5f);
    float f_tip_x = wx - s * (span_z + .55f), f_tip_z = wz + c * (span_z + .55f);
    float f_l_x = wx - s * (span_z + .12f) - c * .26f, f_l_z = wz + c * (span_z + .12f) - s * .26f;
    float f_r_x = wx - s * (span_z + .12f) + c * .26f, f_r_z = wz + c * (span_z + .12f) + s * .26f;
    float tx, ty, lx, ly, rx, ry;
    if (build_project(ui, f_tip_x, box_y + .06f, f_tip_z, &tx, &ty) &&
        build_project(ui, f_l_x, box_y + .06f, f_l_z, &lx, &ly) &&
        build_project(ui, f_r_x, box_y + .06f, f_r_z, &rx, &ry)) {
        float pxs[3] = { tx, lx, rx }, pys[3] = { ty, ly, ry };
        ui_draw_poly(ui, pxs, pys, 3, ui_rgba(255, 232, 128, 240));
    }
}

static TerrainEditArea build_brush_area(const QlcgLot *lot, float wx, float wz) {
    TerrainEditArea area = {0};
    if (!lot || build.mode != BUILD_TERRAIN || build.action != B_PLACE || build.prop ||
        !build_contains((int)floorf(wx / CHUNK_SIZE), (int)floorf(wz / CHUNK_SIZE)))
        return area;
    QlcgParcel r = build_active_bounds();
    double west = r.x, north = r.z, east = west + r.width, south = north + r.depth;
    if (build.brush_tool == LOT_FLAT)
        return (TerrainEditArea){ .shape = TERRAIN_EDIT_BOX, .x0 = west, .z0 = north, .x1 = east, .z1 = south };
    area.clipped = true;
    memcpy(area.limits, (double[]){ west, north, east, south }, sizeof(area.limits));
    area.x1 = wx;
    area.z1 = wz;
    if (build.brush_tool == LOT_RECT) {
        if (!build.has_start) return area;
        area.shape = TERRAIN_EDIT_BOX;
        area.x0 = (build.start_cx + .5) * CHUNK_SIZE + build.start_x;
        area.z0 = (build.start_cz + .5) * CHUNK_SIZE + build.start_z;
    } else if (build.square) {
        area.shape = TERRAIN_EDIT_BOX;
        area.x0 = wx - build.brush;
        area.z0 = wz - build.brush;
        area.x1 = wx + build.brush;
        area.z1 = wz + build.brush;
    } else {
        area.shape = TERRAIN_EDIT_ROUND;
        area.x0 = wx;
        area.z0 = wz;
        area.radius = build.brush;
    }
    return area;
}

static bool build_render_world(UiContext *ui, bool canvas, float *wx, float *wz) {
    bool isolated = workspace.room_mode == BUILD_ROOM_EDIT;
    RegionData *r = build.region;
    TerrainRenderer *tr = &g_app.terrain;
    float saved[] = { tr->x, tr->y, tr->z, tr->yaw, tr->pitch, tr->cam_shake };
    int season = tr->plant_season;
    bool force = build.world->plant_season_forced;
    GameSettings settings = g_app.settings;
    settings.camera_view = CAMERA_FIRST_PERSON;
    settings.fov = build.view == 2 ? (int)lroundf(workspace.eye_fov) : 52;
    settings.decorative_clouds = false;
    settings.weather_atmosphere = false;
    settings.particles = false;
    settings.natural_physics = false;
    settings.water_mist = false;
    if (isolated) {
        settings.enhanced_lighting = false;
        settings.scroll_style = false;
    }
    float rain = tr->rain_override, wind = tr->wind_strength;
    double weather_time = tr->weather_unix_ms;
    bool paused = tr->dolls_paused;
    tr->rain_override = tr->wind_strength = 0;
    tr->build_camera = true;
    tr->build_faction = build.faction;
    tr->build_owner = build_material_owner();
    tr->build_zone_grid = build.grid;
    tr->x = build.fx - r->center_x;
    tr->z = build.fz - r->center_z;
    tr->yaw = build.yaw;
    tr->cam_shake = 0;
    if (build.season >= 0) {
        build.world->plant_season_forced = true;
        tr->plant_season = build.season;
    }
    int overview = (int)ceilf(build.distance / 32) + 2;
    settings.render_distance = qlcg_clampi(overview, settings.render_distance, MAX_RENDER_DISTANCE);
    build.hidden_parts = build.mode ? build_layers_hidden : NULL;
    tr->build_hidden_parts = build.hidden_parts;
    tr->build_room_cell = isolated ? build_room_cell : NULL;
    qlcg_terrain_prepare_frame(tr, r, &settings);

    const BuildSurface *edit = &build.surface;
    TerrainSettlementPreview preview = { build.cx, build.cz, edit->part, edit->preview_revision, &edit->draft, edit->roof };
    qlcg_terrain_settlement_prepare_editor(tr, r, build.world, edit->changed && build_surface_selected() ? &preview : NULL);

    float pitch = build_nav_pitch();
    float c = cosf(build.yaw), s = sinf(build.yaw), cp = cosf(pitch), sp = sinf(pitch);
    memcpy(build.forward, (float[]){ s * cp, sp, -c * cp }, sizeof(build.forward));
    memcpy(build.right, (float[]){ c, 0, s }, sizeof(build.right));
    memcpy(build.up, (float[]){ -s * sp, cp, c * sp }, sizeof(build.up));
    float base = build_ground(build.fx, build.fz);
    if (isolated && build.view == 2) base = build_room_floor_y();
    if (!build.mode) base = fmaxf(base, build_water_height(build.fx, build.fz));
    if (!isfinite(base) || base < -1e8f) base = saved[1];
    if (build.view != 2) base += workspace.orbit_height;
    float distance = build.view == 2 ? 0 : build.distance;
    if (!build.mode && build.view == 0 && build.entered_ms > 0 && !ui->reduce_motion) {
        float t = qlcg_clampf((float)((qlcg_time_ms() - build.entered_ms) / 450.0), 0, 1);
        distance = qlcg_lerpf(9, distance, t * t * (3 - 2 * t));
    }
    build.eye[0] = build.fx - distance * build.forward[0];
    build.eye[2] = build.fz - distance * build.forward[2];
    build.eye[1] = base - distance * sp + (build.view == 2 ? 1.65f : 0);
    build.focal = ui->win_h * .5f / tanf(settings.fov * (QLCG_PI / 360.f));
    tr->x = build.eye[0] - r->center_x;
    tr->y = build.eye[1];
    tr->z = build.eye[2] - r->center_z;
    tr->pitch = pitch;
    const QlcgLot *lot = build_lot();
    QlcgParcel bounds = build_active_bounds();
    tr->lot_grid_x = bounds.x;
    tr->lot_grid_z = bounds.z;
    tr->lot_grid_width = bounds.width;
    tr->lot_grid_depth = bounds.depth;
    tr->lot_grid_detail = build.mode && build.grid && build.view != 2 ? (build.mode == BUILD_BUY || build.distance < 22 ? 2 : 1) : 0;
    tr->build_ortho = build.view == 1 ? distance : 0;
    tr->dolls_paused = true;
    bool picked = canvas && !build.dialog &&
                  build.view != 2 && build_pick_surface(ui, wx, wz);
    TerrainEditArea edit_area = picked ? build_brush_area(lot, *wx, *wz) : (TerrainEditArea){0};
    tr->build_edit_area = &edit_area;
    CalendarClock clock = g_app.clock;
    if (build.day) clock.unix_ms += 43200000;
    ui_flush(ui);
    qlcg_terrain_render(tr, r, build.world, &clock, g_app.snap.utc_offset_min, &settings, ui->win_w, ui->win_h);

    tr->build_hidden_parts = NULL;
    tr->build_room_cell = NULL;
    tr->build_edit_area = NULL;
    tr->build_faction = NULL;
    tr->build_owner = NULL;
    tr->build_camera = false;
    tr->build_ortho = 0;
    tr->rain_override = rain;
    tr->wind_strength = wind;
    tr->dolls_paused = paused;
    tr->weather_unix_ms = weather_time;
    tr->x = saved[0];
    tr->y = saved[1];
    tr->z = saved[2];
    tr->yaw = saved[3];
    tr->pitch = saved[4];
    tr->cam_shake = saved[5];
    tr->plant_season = season;
    build.world->plant_season_forced = force;
    return picked;
}

static void build_pick_appearance(UiContext *ui, bool land, float wx, float wz) {
    float origin[3], dir[3];
    build_pointer_ray(ui, origin, dir);
    build_surface_pick(origin, dir, build_pointer_limit(origin, land, wx, wz));
}

typedef struct { UiContext *ui; const MacroWorld *home; double x, z; float u; } BuildRoadOverlay;

static void build_road_line(RoadPoint a, RoadPoint b, int tier, void *context) {
    BuildRoadOverlay *c = context;
    float x = (float)(build.fx + qlcg_road_dx(c->home, c->x, a.x)), z = (float)(build.fz + a.z - c->z);
    float ex = x + (float)qlcg_road_dx(c->home, a.x, b.x), ez = z + (float)(b.z - a.z);
    if (fmaxf(x, ex) < build.fx - build.distance * 2 || fminf(x, ex) > build.fx + build.distance * 2 ||
        fmaxf(z, ez) < build.fz - build.distance * 2 || fminf(z, ez) > build.fz + build.distance * 2)
        return;
    uint32_t col = tier < 0 ? ui_rgba(232, 98, 82, 240)
                 : tier == 2 ? ui_rgba(248, 208, 96, 255)
                 : ui_rgba(118, 232, 178, 250);
    build_ground_line(c->ui, x, z, ex, ez, col, tier == 1 ? 4.2f : 2.6f, tier < 0);

    float sx, sy;
    if (build_project(c->ui, x, build_ground(x, z) + .12f, z, &sx, &sy)) {
        if (tier == 2 || tier == -2) {
            ui_draw_circle(c->ui, sx, sy, 5.f * c->u, ui_rgba(250, 214, 102, 240));
            ui_draw_circle(c->ui, sx, sy, 2.5f * c->u, ui_rgba(28, 22, 16, 240));
        }
    }
    if (tier == 2 || tier == -2) {
        float mx = (x + ex) * .5f, mz = (z + ez) * .5f;
        float msx, msy;
        double len = hypot((double)ex - x, (double)ez - z);
        if (len >= 1.0 && build_project(c->ui, mx, build_ground(mx, mz) + .25f, mz, &msx, &msy)) {
            char label[32];
            snprintf(label, sizeof(label), "%.1fm", len);
            build_draw_world_pill(c->ui, msx, msy, label, ui_rgba(22, 24, 28, 215), col,
                                tier == -2 ? ui_rgba(255, 160, 148, 255) : ui_rgba(255, 238, 170, 255), c->u);
        }
    }
}

static bool build_parcel_grab(UiContext *ui, bool picked, float wx, float wz) {
    if (build.mode || build.plan != PLAN_PARCEL || build.action != B_SELECT) return false;
    if (picked && ui->mouse_pressed && !ui->right_down) {
        int cx = (int)floorf(wx / 32), cz = (int)floorf(wz / 32);
        float x = wx - (cx + .5f) * 32, z = wz - (cz + .5f) * 32;
        QlcgCivTerritory t;
        if (qlcg_civ_territory_at(build.world, cx, cz, &t) && t.faction == build.faction && t.type != QLCG_CENTER_CHUNK &&
            build_parcel_at(cx, cz, x, z).width) {
            if (ui->mouse_dblclicked) {
                build_click(cx, cz, x, z, false);
                if (build_can_open_parcel()) {
                    build_workspace_switch_stage(BUILD_STAGE_HOUSE);
                    ui_pointer_consume(ui);
                    return true;
                }
            }
            build_click(cx, cz, x, z, false);
            if (build_can_manage_parcel()) {
                build.area_drag = true;
                build.press_x = ui->mouse_x;
                build.press_y = ui->mouse_y;
                build.start_x = wx - build.parcel.x;
                build.start_z = wz - build.parcel.z;
            }
        }
    }
    if (!build.area_drag) return false;
    bool moved = hypotf((float)(ui->mouse_x - build.press_x), (float)(ui->mouse_y - build.press_y)) > 5 * ui->met.size;
    if (picked && moved) {
        QlcgParcel next = build.parcel;
        next.x = (int)lroundf(wx - build.start_x);
        next.z = (int)lroundf(wz - build.start_z);
        bool valid = build_parcel_move_check(next);
        build_draw_parcel(ui, next, valid ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 235), 2.5f, false);
        if (valid && !ui->mouse_down) build_move_parcel(next);
    }
    if (!ui->mouse_down) {
        build.area_drag = false;
        ui_pointer_consume(ui);
    }
    return true;
}

void build_scene(UiContext *ui, const BuildHud *hud, bool canvas) {
    if (!build.dialog) build_camera(ui, canvas);
    build.wall_segments = 0;
    build.mount_pick.active = false;
    build.mount_pick.hit = false;
    build.mount_pick.selection = false;
    build.mount_pick.roof = false;
    build.mount_pick.foundation = false;
    build.mount_pick.frame_top = false;
    build.mount_pick.room_floor = false;
    build.mount_pick.replace = -1;

    float wx = 0, wz = 0;
    bool picked = build_render_world(ui, canvas, &wx, &wz);
    float u = hud->unit;
    bool isolated = workspace.room_mode == BUILD_ROOM_EDIT;
    if (workspace.room_mode == BUILD_ROOM_PICK) {
        if (canvas) {
            float origin[3], dir[3];
            BuildRoomRef ref;
            build_pointer_ray(ui, origin, dir);
            if (build_room_pick(origin, dir, build_pointer_limit(origin, picked, wx, wz), &ref)) {
                const QlcgLot *lot = qlcg_lot_scene_at(build.world, ref.cx, ref.cz);
                build_draw_ghost_3d(ui, ref.cx, ref.cz, lot->parts[ref.part], true, 2, NULL);
                if (ui->mouse_clicked || ui->mouse_dblclicked) {
                    build_room_enter(ref);
                    ui_pointer_consume(ui);
                }
            }
        }
        return;
    }

    if ((build.grid || build.action == B_ZONE || workspace.show_zone_overlay) && !build.mode && build.view != 2)
        if (build_draw_macro_grid(ui, u, canvas)) return;

    if (!build.mode && build.action == B_RESIZE && build_parcel_selected()) {
        QlcgParcel r = build.parcel;
        r.width = build.width;
        r.depth = build.depth;
        build_draw_parcel(ui, r, build_parcel_check(r, &build.parcel) ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 235), 2.5f, false);
    }

    if (build.mode && !isolated && build.grid && build.parcel.width)
        build_draw_parcel(ui, build.parcel, ui_rgba(240, 213, 156, 235), 2.2f, false);

    bool road_grab = !build.dialog &&
                     build_road_pointer(ui, canvas && picked && build.view != 2, wx, wz, 4);
    if (!build.mode && (build.road_head || build.action == B_ROAD)) {
        BuildRoadOverlay overlay = { .ui = ui, .u = u };
        overlay.home = qlcg_infinite_resolve(build.world, build.fx, build.fz, &overlay.x, &overlay.z);
        if (overlay.home == build_material_owner() && overlay.home) {
            build_road_lines(build_road_line, &overlay);
            RoadPoint a, b;
            bool valid;
            if (picked && build_road_cursor(wx, wz, &a, &b, &valid))
                build_road_line(a, b, valid ? 2 : -2, &overlay);
        }
    }
    if (build.dialog || road_grab) return;
    if (build_parcel_grab(ui, canvas && picked && build.view != 2, wx, wz)) return;

    if (!build.mode) {
        int cell_x = (int)floorf(wx / 32), cell_z = (int)floorf(wz / 32);
        if (build_plan_input(ui, canvas && picked && build.view != 2, cell_x, cell_z)) {
            int x0, z0, x1, z1;
            if (build_plan_box(&x0, &z0, &x1, &z1)) {
                build_draw_parcel(ui, (QlcgParcel){ x0 * 32, z0 * 32, (x1 - x0 + 1) * 32, (z1 - z0 + 1) * 32 },
                                ui_rgba(248, 214, 128, 255), 2.5f, false);
            } else if (picked) {
                build_outline(ui, cell_x, cell_z, ui_rgba(248, 214, 128, 235), 2.2f, false);
            }
            return;
        }
    }

    bool brush = build.mode == BUILD_TERRAIN && build.action == B_PLACE && !build.prop &&
                 build.brush_tool != LOT_FLAT && build.brush_tool != LOT_RECT;
    if (build.painting && (!canvas || !brush || !ui->mouse_down || build.view == 2)) {
        build_stroke_end();
        if (!ui->mouse_down) return;
    }
    if (!canvas || build.view == 2) {
        if (!ui->mouse_down) {
            if (build.area_drag) build.has_start = false;
            build.area_drag = false;
        }
        return;
    }

    if (build_surface_tool() || (build_can_edit_surface() && build.action == B_SELECT)) {
        if (ui->mouse_clicked || ui->mouse_dblclicked) {
            build_pick_appearance(ui, picked, wx, wz);
            if (build_surface_tool()) ui_pointer_consume(ui);
        }
        if (build_surface_tool()) return;
    }

    build_pick_mounted_fixture(ui, &wx, &wz, picked);
    build_pick_foundation_deck(ui, &wx, &wz, picked);
    build_pick_fixture_wall(ui, &wx, &wz, picked);
    if (isolated && picked && !build.mount_pick.hit && build.action == B_MOVE && build.moving == workspace.room.part &&
        build.move_cx == workspace.room.cx && build.move_cz == workspace.room.cz) {
        const QlcgLot *lot = qlcg_lot_at(build.world, workspace.room.cx, workspace.room.cz);
        int parent = lot->parts[workspace.room.part].parent;
        if (parent >= 0 && qlcg_lot_is_room_frame(lot->parts[parent].model)) {
            build.mount_pick.hit = build.mount_pick.frame_top = true;
            build.mount_pick.cx = workspace.room.cx;
            build.mount_pick.cz = workspace.room.cz;
            build.mount_pick.host = parent;
        }
    }
    if (isolated && picked && !build.mount_pick.hit && (build.action == B_PLACE || build.moving >= 0) &&
        qlcg_lot_room_floor_item(build.model)) {
        build.mount_pick.hit = build.mount_pick.room_floor = true;
        build.mount_pick.cx = workspace.room.cx;
        build.mount_pick.cz = workspace.room.cz;
        build.mount_pick.host = workspace.room.part;
    }
    if (isolated && build.moving < 0 && !build.mount_pick.selection &&
        (build.action == B_MOVE || build.action == B_COPY || (build.action == B_REMOVE && !build.area_drag))) return;
    if (!picked && !build.mount_pick.hit) {
        if (isolated && !ui->mouse_down && build.area_drag) build.area_drag = build.has_start = false;
        return;
    }

    int cx = (int)floorf(wx / 32), cz = (int)floorf(wz / 32);
    float x = wx - (cx + .5f) * 32, z = wz - (cz + .5f) * 32;
    if (build.mode == BUILD_TERRAIN && (ui->mouse_clicked || ui->mouse_dblclicked)) {
        float origin[3], direction[3];
        build_pointer_ray(ui, origin, direction);
        if (build_edit_planting(cx, cz, x, z, origin, direction)) {
            ui_pointer_consume(ui);
            return;
        }
    }

    const PropInstance *hover = NULL;
    if (build.mode && !isolated && !build.moving_plant && build.moving < 0 &&
        (build.action == B_MOVE || build.action == B_REMOVE || build.action == B_COPY) &&
        !build.mount_pick.selection &&
        (build.mode == BUILD_TERRAIN || build_pick_lot_part(qlcg_lot_at(build.world, cx, cz), cx, cz, x, z) < 0)) {
        hover = build_ray_plant(ui, wx, wz, &cx, &cz);
        if (hover) { x = hover->x; z = hover->z; }
    }
    if (!hover) build_target_cell(&cx, &cz, &x, &z);

    if (!build.mode) {
        QlcgCivTerritory t;
        bool own = qlcg_civ_territory_at(build.world, cx, cz, &t) && t.faction == build.faction;
        bool editable = own && (build.action != B_ZONE || !build_zone_locked(&t));
        uint32_t ink = editable || (build.action == B_EXPAND && build_candidate(cx, cz))
                     ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 225);
        QlcgWaterTarget target;
        MacroWorld *water = build_water_tool() && build_water_height(wx, wz) > build_ground(wx, wz) + .02f
                          ? build_water_at(wx, wz, &target) : NULL;
        if (water) {
            int id = build.faction->id;
            bool valid = water == build_material_owner() && (build.action == B_EXPAND
                         ? qlcg_water_can_claim(water, &target, id)
                         : qlcg_water_owner(water, &target) == id);
            ink = valid ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 225);
            build_water_outline(ui, water, &target, wx, wz, cx, cz, ink);
        } else if (build.action == B_FLAG) {
            bool same = cx == build.flag_cx && cz == build.flag_cz;
            bool valid = qlcg_community_center_can_move(build.world, build.flag_cx, build.flag_cz, cx, cz, same ? x : 0, same ? z : 0);
            build_outline(ui, cx, cz, valid ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 225), 2.6f, false);
        } else if (build.action == B_PLACE && build.lot_type != LOT_LAND) {
            QlcgParcel hit = build_parcel_at(cx, cz, x, z);
            QlcgParcel r = build_footprint(wx, wz);
            bool same = hit.width && 2 * hit.x + hit.width == 2 * r.x + r.width &&
                        2 * hit.z + hit.depth == 2 * r.z + r.depth &&
                        (hit.type == LOT_PRESET || r.type == LOT_PRESET || (hit.width == r.width && hit.depth == r.depth));
            bool valid = build_parcel_place_check(r, same ? &hit : NULL);
            ink = valid ? ui_rgba(117, 229, 168, 245) : ui_rgba(228, 132, 106, 235);
            build_draw_parcel(ui, r, ink, 2.5f, false);
            if (r.type == LOT_PRESET) {
                const QlcgLot *preset = build_preset_preview(build.pack, build.seed, (int)(build.angle / 90) % 4);
                QlcgParcel local = qlcg_parcel_local(r, cx, cz);
                for (int i = 0; preset && i < preset->count; i++) {
                    QlcgSettlementPart part = preset->parts[i];
                    part.x += local.x + local.width * .5f;
                    part.z += local.z + local.depth * .5f;
                    QlcgSettlementPart host;
                    const QlcgSettlementPart *preview_host = NULL;
                    if (qlcg_compound_manor_id(part.model) && part.parent >= 0) {
                        host = preset->parts[part.parent];
                        host.x += local.x + local.width * .5f;
                        host.z += local.z + local.depth * .5f;
                        preview_host = &host;
                    }
                    build_draw_ghost_3d(ui, cx, cz, part, valid, 0, preview_host);
                }
            }
        } else if (build.action != B_ROAD && build.action != B_RESIZE) {
            build_outline(ui, cx, cz, ink, 2.4f, false);
        }
    } else if (build_parcel_hit(cx, cz, x, z)) {
        if (hover || build.moving_plant || (build.mode == BUILD_TERRAIN && build.prop && build.action == B_PLACE)) {
            float px = (cx + .5f) * 32 + x, pz = (cz + .5f) * 32 + z;
            float radius = hover ? fmaxf(.5f, hover->scale_x * .4f) : build.moving_plant ? fmaxf(.5f, build.plant.scale_x * .4f) : .65f;
            uint32_t ink = build.action == B_REMOVE ? ui_rgba(235, 110, 80, 245) : ui_rgba(125, 235, 165, 245);
            for (int k = 0; k < 24; k++)
                build_ground_line(ui, px + radius * cosf(k * .2617994f), pz + radius * sinf(k * .2617994f),
                                px + radius * cosf((k + 1) * .2617994f), pz + radius * sinf((k + 1) * .2617994f), ink, 2.4f, false);
        } else if ((build.action == B_PLACE && build.mode != BUILD_TERRAIN) || (build.action == B_MOVE && build.moving >= 0)) {
            QlcgSettlementPart p = {0};
            bool valid = build_preview(cx, cz, x, z, &p);
            build_draw_ghost_3d(ui, cx, cz, p, valid, 0, NULL);
        } else if (build.action == B_COPY || build.action == B_REMOVE || build.action == B_MOVE) {
            const QlcgLot *lot = qlcg_lot_at(build.world, cx, cz);
            int index = build_pick_lot_part(lot, cx, cz, x, z);
            if (index >= 0) {
                int tint = build.action == B_REMOVE ? 1 : 2;
                build_draw_ghost_3d(ui, cx, cz, lot->parts[index], build.action != B_REMOVE, tint, NULL);
            }
        }
        bool terrain_rect = build.mode == BUILD_TERRAIN && !build.prop && build.action == B_PLACE && build.brush_tool == LOT_RECT;
        if (!terrain_rect && (build.has_start || (build.area_drag && build.action == B_REMOVE))) {
            float ax = (build.start_cx + .5f) * 32 + build.start_x, az = (build.start_cz + .5f) * 32 + build.start_z;
            uint32_t ink = ui_rgba(246, 207, 111, 240);
            if (build.mode == BUILD_TERRAIN || build.action == B_REMOVE) {
                build_ground_line(ui, ax, az, wx, az, ink, 2.4f, false);
                build_ground_line(ui, wx, az, wx, wz, ink, 2.4f, false);
                build_ground_line(ui, wx, wz, ax, wz, ink, 2.4f, false);
                build_ground_line(ui, ax, wz, ax, az, ink, 2.4f, false);
            } else {
                float step_x, step_z;
                build.wall_segments = build_wall_steps(cx, cz, x, z, &step_x, &step_z);
                float ex = ax + step_x * build.wall_segments, ez = az + step_z * build.wall_segments;
                build_ground_line(ui, ax, az, ex, ez, ink, 3.0f, false);
                float asx, asy;
                if (build_project(ui, ax, build_ground(ax, az) + .1f, az, &asx, &asy)) {
                    ui_draw_circle(ui, asx, asy, 5 * u, ink);
                }
            }
        }
    } else if (build.mode) {
        if (build.mode != BUILD_TERRAIN && (build.action == B_PLACE || (build.action == B_MOVE && build.moving >= 0))) {
            QlcgSettlementPart p = {
                .model = build.model, .slot = -1, .parent = -1, .x = x, .z = z,
                .yaw = build.angle * .01745329252f, .scale = build.copy_scale > 0 ? build.copy_scale : 1
            };
            build_draw_ghost_3d(ui, cx, cz, p, false, 0, NULL);
        }
    }

    if (brush && build_parcel_hit(cx, cz, x, z) && (ui->mouse_pressed || build.painting)) {
        if (!build.painting) {
            build.painting = true;
            build.paint_x = wx;
            build.paint_z = wz;
            build_landscape(cx, cz, x, z);
        } else {
            float dx = wx - build.paint_x, dz = wz - build.paint_z, length = hypotf(dx, dz);
            float spacing = fmaxf(1.f, build.brush * .5f);
            if (length >= spacing) {
                int steps = qlcg_clampi((int)(length / spacing), 1, 32);
                for (int i = 1; i <= steps; i++) {
                    float px = build.paint_x + dx * i / steps, pz = build.paint_z + dz * i / steps;
                    int xx = (int)floorf(px / 32), zz = (int)floorf(pz / 32);
                    if (build_contains(xx, zz)) build_landscape(xx, zz, px - (xx + .5f) * 32, pz - (zz + .5f) * 32);
                }
                build.paint_x = wx;
                build.paint_z = wz;
            }
        }
        return;
    }

    if (build.mode && build_parcel_hit(cx, cz, x, z) && (build_line_tool(cx, cz, x, z) || (build.action == B_REMOVE && build.mode != BUILD_TERRAIN))) {
        if (ui->mouse_pressed && !build.area_drag) {
            build.press_x = ui->mouse_x;
            build.press_y = ui->mouse_y;
            if (build.action == B_REMOVE) {
                build.start_cx = cx;
                build.start_cz = cz;
                build.start_x = x;
                build.start_z = z;
                build.area_drag = true;
            } else if (!build.has_start) {
                build_click(cx, cz, x, z, false);
                build.area_drag = true;
            } else if (!ui->pointer_touch) {
                build_click(cx, cz, x, z, false);
                ui_pointer_consume(ui);
                return;
            }
        }
        if (build.area_drag) {
            if (!ui->mouse_down) {
                bool moved = hypotf((float)(ui->mouse_x - build.press_x), (float)(ui->mouse_y - build.press_y)) > 5 * ui->met.size;
                if (moved && build.action == B_REMOVE) build_remove_area(cx, cz, x, z);
                else if (moved || build.action == B_REMOVE) build_click(cx, cz, x, z, false);
                build.area_drag = false;
            }
            return;
        }
    } else if (build.area_drag && !ui->mouse_down) {
        build.area_drag = false;
        build.has_start = false;
        return;
    }

    if (ui->mouse_clicked || ui->mouse_dblclicked) {
        build.message[0] = 0;
        QlcgSettlementPart frame;
        bool moving_room = isolated && build.action == B_MOVE && build.moving == workspace.room.part &&
            build.move_cx == workspace.room.cx && build.move_cz == workspace.room.cz && build_preview(cx, cz, x, z, &frame);
        build_click(cx, cz, x, z, ui->mouse_dblclicked || ui->touch_double_tap);
        if (moving_room && build.moving < 0 && !build.message[0]) build_room_moved(cx, cz, &frame);
        ui_pointer_consume(ui);
    }
}
