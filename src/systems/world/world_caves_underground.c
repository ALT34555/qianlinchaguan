#include "world_caves_internal.h"
#include "../../core/math_util.h"

enum { GALLERY_SEGMENTS = 4, JUNCTION = 2 };

typedef struct {
    float x, y, z, distance;
} GalleryPoint;

static bool dry_ground(const struct MacroWorld *w, float x, float z, float *height) {
    float water;
    qlcg_cave_sample_ground(w, x, z, height, &water);
    return isfinite(*height) && *height > fmaxf(0.0f, water) + 1.5f;
}

static bool sample_roof(const struct MacroWorld *w, const GalleryPoint *p, float radius, float *low) {
    *low = INFINITY;
    for (int i = 0; i < GALLERY_SEGMENTS; i++) {
        float dx = p[i+1].x - p[i].x, dz = p[i+1].z - p[i].z;
        float length = hypotf(dx, dz);
        int steps = (int)ceilf(length / 6.0f);
        for (int j = i ? 1 : 0; j <= steps; j++) {
            float t = (float)j / (float)steps;
            float x = p[i].x + t * dx, z = p[i].z + t * dz;
            for (int side = -1; side <= 1; side++) {
                float h, offset = side * radius / length;
                if (!dry_ground(w, x - offset * dz, z + offset * dx, &h)) return false;
                *low = fminf(*low, h);
            }
        }
    }
    return true;
}

bool qlcg_cave_build_underground(const struct MacroWorld *w, const QlcgCaveConfig *cfg,
                                float x, float z, uint32_t seed, QlcgCave *out) {
    uint32_t rng = seed;
    float angle = QLCG_TAU * qlcg_rand01(&rng);
    float dx = cosf(angle), dz = sinf(angle);
    float span = 15.0f + 6.0f * qlcg_rand01(&rng);
    float rx = 3.0f + 1.2f * qlcg_rand01(&rng);
    float ry = 2.1f + 0.6f * qlcg_rand01(&rng);
    GalleryPoint p[GALLERY_SEGMENTS+1] = {0};
    for (int i = 0; i <= GALLERY_SEGMENTS; i++) {
        float along = (i-JUNCTION) * span;
        float bend = (qlcg_rand01(&rng) - 0.5f) * 14.0f;
        p[i].x = x + along * dx - bend * dz;
        p[i].z = z + along * dz + bend * dx;
        p[i].y = qlcg_rand01(&rng) * 1.2f;
        if (i) p[i].distance = p[i-1].distance + hypotf(p[i].x-p[i-1].x, p[i].z-p[i-1].z);
    }
    float low;
    if (!sample_roof(w, p, rx + 1.0f, &low)) return false;
    float floor = low - 2.0f * ry - cfg->min_cover_m - 3.0f - 5.0f * qlcg_rand01(&rng);
    for (int i = 0; i <= GALLERY_SEGMENTS; i++) p[i].y += floor;

    *out = (QlcgCave){.id = seed, .kind = CAVE_KIND_UNDERGROUND_TUNNEL, .seg_count = GALLERY_SEGMENTS};
    GalleryPoint joint = p[JUNCTION];
    float entrance_length = 0.0f;
    if (qlcg_rand01(&rng) < cfg->underground_entrance_chance) {
        bool vertical = qlcg_rand01(&rng) < 0.5f;
        float run = vertical ? 0.0f : 6.0f + 5.0f * qlcg_rand01(&rng);
        float px = joint.x - dz * run, pz = joint.z + dx * run;
        float width = 2.1f + 0.6f * qlcg_rand01(&rng);
        float bottom = joint.y + width + 0.25f;
        float h;
        if (dry_ground(w, px, pz, &h) && h-bottom >= fmaxf(run, 4.0f) &&
            h-bottom <= 36.0f && !qlcg_cave_portal_reserved(w, px, pz)) {
            float rise = h - bottom;
            entrance_length = hypotf(run, rise);
            float extension = 3.0f / rise;
            QlcgCaveSegment *shaft = &out->segs[out->seg_count++];
            *shaft = (QlcgCaveSegment){
                .ax=joint.x, .ay=bottom, .az=joint.z,
                .bx=px+(px-joint.x)*extension, .by=h+3.0f, .bz=pz+(pz-joint.z)*extension,
                .rx=4.5f+2.0f*qlcg_rand01(&rng), .ry=width, .noise_amp=0.20f,
                .sky_a=qlcg_cave_portal_light(entrance_length), .sky_b=1.0f, .portal_mask=1u,
                .fissure_axis=(uint8_t)(1u+(seed & 7u))
            };
            out->portal_count=1;
            out->portal_x[0]=px; out->portal_y[0]=h; out->portal_z[0]=pz;
            out->portal_r[0]=shaft->rx+1.5f;
        }
    }
    for (int i = 0; i < GALLERY_SEGMENTS; i++) {
        float da = entrance_length + fabsf(p[i].distance - joint.distance);
        float db = entrance_length + fabsf(p[i+1].distance - joint.distance);
        out->segs[i] = (QlcgCaveSegment){
            .ax=p[i].x, .ay=p[i].y, .az=p[i].z, .bx=p[i+1].x, .by=p[i+1].y, .bz=p[i+1].z,
            .rx=rx, .ry=ry, .floor_flat=0.85f, .noise_amp=0.38f,
            .sky_a=out->portal_count ? qlcg_cave_portal_light(da) : 0.0f,
            .sky_b=out->portal_count ? qlcg_cave_portal_light(db) : 0.0f
        };
    }
    return true;
}
