/* 穿山洞与悬崖洞生成 */








#include "systems/world/planet_macro.h"
#include "world_caves_internal.h"
#include "core/math_util.h"
#include <math.h>
#include <string.h>

void qlcg_cave_sample_grad(const MacroWorld *w, float wx, float wz, float eps,
                           float *out_h, float *out_wl, float *out_gx, float *out_gz) {
    float hc = 0.0f, wc = -1e9f, hx0 = 0.0f, hx1 = 0.0f, hz0 = 0.0f, hz1 = 0.0f;
    qlcg_cave_sample_ground(w, wx, wz, &hc, &wc);
    qlcg_cave_sample_ground(w, wx - eps, wz, &hx0, NULL);
    qlcg_cave_sample_ground(w, wx + eps, wz, &hx1, NULL);
    qlcg_cave_sample_ground(w, wx, wz - eps, &hz0, NULL);
    qlcg_cave_sample_ground(w, wx, wz + eps, &hz1, NULL);
    *out_h = hc;
    *out_wl = wc;
    *out_gx = (hx1 - hx0) / (2.0f * eps);
    *out_gz = (hz1 - hz0) / (2.0f * eps);
}

bool qlcg_cave_build_through_tunnel(const MacroWorld *w, const QlcgCaveConfig *cfg,
                                    float cx, float cz, uint32_t seed, QlcgCave *out) {
    float best_h = -1e9f, peak_x = cx, peak_z = cz;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        float px = cx + (float)i * 32.0f, pz = cz + (float)j * 32.0f, h = 0.0f, wl = -1e9f;
        qlcg_cave_sample_ground(w, px, pz, &h, &wl);
        if (h > best_h) { best_h = h; peak_x = px; peak_z = pz; }
    }
    if (best_h < 10.0f) return false;

    float rx = 3.2f + ((seed >> 4) & 255u) / 255.0f * 1.4f;
    float ry = 2.5f + ((seed >> 12) & 255u) / 255.0f * 0.9f;
    float base_ang = ((seed >> 20) & 255u) / 255.0f * QLCG_PI;
    for (int d = 0; d < 4; d++) {
        float ang = base_ang + (float)d * (QLCG_PI * 0.25f);
        float dx = cosf(ang), dz = sinf(ang);
        float ax = 0, az = 0, ah = 0, bx = 0, bz = 0, bh = 0;
        bool found_a = false, found_b = false;
        for (float dist = 12.0f; dist <= 64.0f; dist += 6.0f) {
            if (!found_a) {
                float px = peak_x - dx * dist, pz = peak_z - dz * dist, h = 0, wl = -1e9f, gx = 0, gz = 0;
                qlcg_cave_sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
                float slope = hypotf(gx, gz);
                if (h > fmaxf(0.0f, wl) + 1.5f && best_h - h >= 8.0f &&
                    slope >= cfg->min_slope_tunnel && gx * dx + gz * dz > slope * 0.35f) {
                    ax = px; az = pz; ah = h; found_a = true;
                }
            }
            if (!found_b) {
                float px = peak_x + dx * dist, pz = peak_z + dz * dist, h = 0, wl = -1e9f, gx = 0, gz = 0;
                qlcg_cave_sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
                float slope = hypotf(gx, gz);
                if (h > fmaxf(0.0f, wl) + 1.5f && best_h - h >= 8.0f &&
                    slope >= cfg->min_slope_tunnel && -(gx * dx + gz * dz) > slope * 0.35f) {
                    bx = px; bz = pz; bh = h; found_b = true;
                }
            }
            if (found_a && found_b) break;
        }
        if (!found_a || !found_b) continue;
        float span = hypotf(bx - ax, bz - az);

        if (span < 22.0f || span > 90.0f) continue;
        if (fabsf(ah - bh) / span > 0.25f) continue;
        if (qlcg_cave_portal_reserved(w, ax, az) || qlcg_cave_portal_reserved(w, bx, bz)) continue;

        float sx = ax - dx * 3.0f, sz = az - dz * 3.0f;
        float ex = bx + dx * 3.0f, ez = bz + dz * 3.0f;
        float ay = ah - 0.15f, by = bh - 0.15f;
        float bend = (((seed >> 8) & 255u) / 255.0f - 0.5f) * fminf(14.0f, span * 0.16f);
        float nx = -dz, nz = dx;
        int nseg = span > 55.0f ? 5 : 4;
        float pts_x[6], pts_y[6], pts_z[6];
        for (int k = 0; k <= nseg; k++) {
            float t = (float)k / (float)nseg;
            float arch = sinf(t * QLCG_PI);
            pts_x[k] = qlcg_lerpf(sx, ex, t) + nx * bend * arch;
            pts_z[k] = qlcg_lerpf(sz, ez, t) + nz * bend * arch;
            pts_y[k] = qlcg_lerpf(ay, by, t);
            if (k > 0 && k < nseg) {
                float mh = 0.0f;
                qlcg_cave_sample_ground(w, pts_x[k], pts_z[k], &mh, NULL);
                if (mh - (pts_y[k] + 2.0f * ry) < fmaxf(6.0f,cfg->min_cover_m)) {
                    nseg = 0;
                    break;
                }
            }
        }
        if (nseg == 0) continue;

        float total_len = 0.0f, acc_len[6] = {0.0f};
        for (int k = 0; k < nseg; k++) {
            total_len += hypotf(pts_x[k + 1] - pts_x[k], pts_z[k + 1] - pts_z[k]);
            acc_len[k + 1] = total_len;
        }
        memset(out, 0, sizeof(*out));
        out->id = seed;
        out->kind = CAVE_KIND_NATURAL_TUNNEL;
        out->seg_count = (uint8_t)nseg;
        out->portal_count = 2;
        out->portal_x[0] = ax; out->portal_y[0] = ay; out->portal_z[0] = az; out->portal_r[0] = rx + 2.0f;
        out->portal_x[1] = bx; out->portal_y[1] = by; out->portal_z[1] = bz; out->portal_r[1] = rx + 2.0f;
        for (int k = 0; k < nseg; k++) {
            float da = acc_len[k], db = acc_len[k + 1];
            float sa = fmaxf(qlcg_cave_portal_light(da), qlcg_cave_portal_light(total_len - da));
            float sb = fmaxf(qlcg_cave_portal_light(db), qlcg_cave_portal_light(total_len - db));
            out->segs[k] = (QlcgCaveSegment){
                .ax = pts_x[k], .ay = pts_y[k], .az = pts_z[k],
                .bx = pts_x[k + 1], .by = pts_y[k + 1], .bz = pts_z[k + 1],
                .rx = rx, .ry = ry, .floor_flat = 0.90f, .noise_amp = 0.42f,
                .sky_a = sa, .sky_b = sb,
                .portal_mask = (uint8_t)((k == 0 ? 1u : 0u) | (k == nseg - 1 ? 2u : 0u))
            };
        }
        return true;
    }
    return false;
}

static bool build_cliff_shelter(const MacroWorld *w, float x, float z, float ux, float uz,
                                uint32_t seed, QlcgCave *out) {
    const float width = 5.5f + ((seed >> 4) & 255u) / 255.0f * 4.0f;
    const float height = 3.8f + ((seed >> 12) & 255u) / 255.0f * 2.4f;
    const float depth = 6.5f + ((seed >> 20) & 255u) / 255.0f * 7.0f;
    const float offsets[] = {0, -5, 5, -9, 9};
    for (float setback = 2; setback <= 10; setback += 4) for (int i=0;i<5;i++) {
        float side_offset = offsets[i];
        float mouth_x = x - ux * setback - uz * side_offset;
        float mouth_z = z - uz * setback + ux * side_offset;
        float floor, water;
        qlcg_cave_sample_ground(w,mouth_x,mouth_z,&floor,&water);
        if (floor < fmaxf(0.0f, water) + 0.75f ||
            qlcg_cave_portal_reserved(w, mouth_x, mouth_z)) continue;
        float ax = mouth_x - ux * 2, az = mouth_z - uz * 2;
        float entry, entry_water;
        qlcg_cave_sample_ground(w, ax, az, &entry, &entry_water);
        if (fabsf(floor - entry) > 0.85f || entry < entry_water + 0.5f) continue;
        float run = depth * 0.81f;
        float bx = mouth_x + ux * run, bz = mouth_z + uz * run;
        float cover = INFINITY;
        for (int side = -1; side <= 1; side++) {
            float off = side * width * 0.55f, h;
            qlcg_cave_sample_ground(w, bx - uz * off, bz + ux * off, &h, NULL);
            cover = fminf(cover, h - floor);
        }
        if (cover < 2 * height + 1.0f) continue;
        *out = (QlcgCave){
            .id = seed, .kind = CAVE_KIND_CLIFF_CAVE, .shelter = true, .seg_count = 1,
            .portal_count = 1, .portal_x = {mouth_x}, .portal_y = {floor}, .portal_z = {mouth_z},
            .portal_r = {width + 2.2f},
            .segs = {{.ax = ax, .ay = floor + 0.03f, .az = az,
                      .bx = bx, .by = floor - 0.16f, .bz = bz,
                      .rx = width, .ry = height, .cap_rx = depth - run,
                      .floor_flat = 0.92f, .noise_amp = 0.26f,
                      .sky_a = 1.0f, .sky_b = 0.43f, .portal_mask = 1u}}
        };
        return true;
    }
    return false;
}

bool qlcg_cave_build_cliff_cave(const MacroWorld *w, const QlcgCaveConfig *cfg,
                                float cx, float cz, uint32_t seed, QlcgCave *out) {
    float best_score = 0.0f, sx = cx, sz = cz, sh = 0.0f, sgx = 0.0f, sgz = 0.0f;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        float px = cx + (float)i * 28.0f, pz = cz + (float)j * 28.0f;
        float h = 0, wl = -1e9f, gx = 0, gz = 0;
        qlcg_cave_sample_grad(w, px, pz, 4.0f, &h, &wl, &gx, &gz);
        float slope = hypotf(gx, gz);
        if (h > fmaxf(0.0f, wl) + 1.5f && slope >= cfg->min_slope_cave && slope > best_score) {
            best_score = slope; sx = px; sz = pz; sh = h; sgx = gx; sgz = gz;
        }
    }
    if (best_score <= 0.0f || qlcg_cave_portal_reserved(w, sx, sz)) return false;

    float ux = sgx / best_score, uz = sgz / best_score;
    if (best_score >= 0.55f &&
        qlcg_hash_u32(seed ^ 0x5348454cu) % 100u < 36u &&
        build_cliff_shelter(w, sx, sz, ux, uz, seed, out)) return true;
    float base_rx = 2.6f + ((seed >> 4) & 255u) / 255.0f * 1.4f;
    float base_ry = 2.2f + ((seed >> 12) & 255u) / 255.0f * 1.0f;
    float px = sx - ux * 3.0f, py = sh - 0.15f, pz = sz - uz * 3.0f;
    float ang = atan2f(uz, ux);

    memset(out, 0, sizeof(*out));
    out->id = seed;
    out->kind = CAVE_KIND_CLIFF_CAVE;
    out->portal_count = 1;
    out->portal_x[0] = sx; out->portal_y[0] = py; out->portal_z[0] = sz; out->portal_r[0] = base_rx + 2.0f;

    bool deep = (seed & 1u) != 0;
    float roll=((seed>>8)&255u)/255.0f;
    float target_length=deep?46+73*roll:16+18*roll;
    int target_segs=deep?5+(int)((seed>>20)%4u):3;
    int chamber_idx=deep?2:-1;
    int branches=0, chambers=0;
    {




    }
    float dist_acc = 0.0f;
    uint32_t rng = seed ^ 0x9e3779b9u;
    for (int k = 0; k < target_segs && out->seg_count < QLCG_CAVE_MAX_SEGS; k++) {
        float step_len = (k == 0) ? 10.0f : (target_length - 10) / (target_segs - 1);

        float turn = (k == 0) ? 0.0f : (qlcg_rand01(&rng) - 0.5f) * 0.72f;
        ang += turn;
        float grade = (k == 0) ? -0.02f : -0.10f + qlcg_rand01(&rng) * 0.14f;
        float nx = px + cosf(ang) * step_len;
        float nz = pz + sinf(ang) * step_len;
        float ny = py + step_len * grade;
        float seg_rx = base_rx * (0.85f + 0.30f * qlcg_rand01(&rng));
        float seg_ry = base_ry * (0.85f + 0.25f * qlcg_rand01(&rng));
        bool chamber=k==chamber_idx || (deep && target_segs>=7 && (seed&16u) && k==target_segs-2);
        if (chamber) { seg_rx *= 1.65f; seg_ry *= 1.45f; }

        float mh = 0.0f;
        qlcg_cave_sample_ground(w, nx, nz, &mh, NULL);
        float max_floor = mh - 2.0f * seg_ry - cfg->min_cover_m;
        if (k > 0 && ny > max_floor) {
            float clamped = max_floor;
            if ((py - clamped) / step_len <= 0.26f) ny = clamped;
            else break;
        }
        if (k == 0 && mh - (ny + 2.0f * seg_ry) < 2.2f) return false;

        float next_dist = dist_acc + step_len;
        out->segs[out->seg_count++] = (QlcgCaveSegment){
            .ax = px, .ay = py, .az = pz,
            .bx = nx, .by = ny, .bz = nz,
            .rx = seg_rx, .ry = seg_ry, .floor_flat = 0.85f, .noise_amp = 0.45f,
            .sky_a = qlcg_cave_portal_light(dist_acc), .sky_b = qlcg_cave_portal_light(next_dist),
            .portal_mask = (uint8_t)(k == 0 ? 1u : 0u)
        };
        if (chamber) chambers++;
        bool fork = deep && (k==2 || ((seed&32u) && k==target_segs-2));

        if (fork && out->seg_count + 2 <= QLCG_CAVE_MAX_SEGS) {
            float bang = ang + (k & 1 ? 0.95f : -0.95f);
            float bx = nx + cosf(bang) * 9.0f, bz = nz + sinf(bang) * 9.0f, by = ny - 0.5f;
            float bh = 0.0f;
            qlcg_cave_sample_ground(w, bx, bz, &bh, NULL);
            if (bh - (by + 2.0f * base_ry) >= cfg->min_cover_m) {
                branches++;
                out->segs[out->seg_count++] = (QlcgCaveSegment){
                    .ax = nx, .ay = ny, .az = nz, .bx = bx, .by = by, .bz = bz,
                    .rx = base_rx * 0.85f, .ry = base_ry * 0.85f,
                    .floor_flat = 0.80f, .noise_amp = 0.45f,
                    .sky_a = qlcg_cave_portal_light(next_dist),
                    .sky_b = qlcg_cave_portal_light(next_dist + 9.0f),
                    .portal_mask = 0u
                };
            }
        }
        px = nx; py = ny; pz = nz; dist_acc = next_dist;
    }
    if (out->seg_count < 2) return false;
    {
        if (deep && (dist_acc<45 || !chambers || !branches)) return false;
        if (!deep && dist_acc<15) return false;
        if (deep) qlcg_cave_add_skylight(w,out);
    }
    return true;
}
