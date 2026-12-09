#include "common.h"

#include <math.h>
#include <string.h>

typedef struct {
    double x, y, z, rx, rz, height, sink, mount_z;
    double taper, shoulder, crown, lean, twist, fracture, bedding;
    double lean_z;
    const double *joint_profile;
    int sides, tiers, beds, wall;
    uint32_t salt;
} RockMass;

static double mass_angle(const RockMass *m, double side, double t) {
    if (m->joint_profile) return TAU * side / m->sides + m->twist * sin(PI * t);
    if (!m->wall) return TAU * side / m->sides + m->twist * t;
    double u = side / (m->sides - 1);
    return (u - .5) * TAU * (2.0 / 3.0) + m->twist * t * sin(PI * u);
}

static void stack_ring(const RockMass *m, int row, double ring[16][3]) {
    const double joint_radius = 2.4;
    double t = (double)row / m->tiers;
    int segment = row == m->tiers ? 3 : (int)(4 * t);
    double fraction = 4 * t - segment;
    double profile = m->joint_profile[segment] * (1.0 - fraction) + m->joint_profile[segment + 1] * fraction;
    double blend = fmin(1.0, 8.0 * fmin(t, 1.0 - t));
    double drift = sin(PI * t);
    for (int i = 0; i < m->sides; i++) {
        double a = TAU * i / m->sides;
        double radius = i % 2 ? joint_radius * cos(PI / 8) : joint_radius;
        double x = radius * sin(a), z = radius * cos(a);
        if (row == 0 || row == m->tiers) {
            ring[i][0] = x;
            ring[i][1] = m->height * t;
            ring[i][2] = z;
            continue;
        }
        double angle = mass_angle(m, i, t);
        double fault = 2.0 * qlcg_lp_hash2(i, 0, (int32_t)m->salt) - 1.0;
        double chips = 2.0 * qlcg_lp_hash2(i, row, (int32_t)m->salt) - 1.0;
        double bed = .5 + .5 * cos(TAU * (m->beds * t + m->bedding * sin(angle)));
        double r = profile * (1.0 + m->fracture * (.72 * fault + .24 * chips - .38 * bed * bed));
        double body_x = m->rx * r * sin(angle) + m->lean * drift;
        double body_z = m->rz * r * cos(angle) + m->lean_z * drift;
        ring[i][0] = x + (body_x - x) * blend;
        ring[i][1] = m->height * (t + .45 * m->bedding * drift * sin(a));
        ring[i][2] = z + (body_z - z) * blend;
    }
}

static void mass_ring(const RockMass *m, int row, double ring[16][3]) {
    if (m->joint_profile) {
        stack_ring(m, row, ring);
        return;
    }
    double t = (double)row / m->tiers;
    double mid = sin(PI * t);
    double profile = fmax(.13, (1.0 - m->taper * t + m->shoulder * mid)
                                    * (1.0 - m->crown * pow(t, 7.0)));
    for (int i = 0; i < m->sides; i++) {
        double angle = mass_angle(m, i, t);
        double x = sin(angle), z = cos(angle);
        double fault = 2.0 * qlcg_lp_hash2(i, 0, (int32_t)m->salt) - 1.0;
        double chips = 2.0 * qlcg_lp_hash2(i, row + 1, (int32_t)m->salt) - 1.0;
        double bed = .5 + .5 * cos(TAU * (m->beds * t + m->bedding * x));
        double cut = bed * bed * bed;
        double r = profile * (1.0 + m->fracture * (.78 * fault + .22 * chips - .42 * cut));
        ring[i][0] = m->x + m->rx * (r * x + m->lean * t);
        ring[i][1] = m->y + m->height * ((1.0 + m->sink) * t - m->sink + m->bedding * mid * x);
        ring[i][2] = m->z + m->rz * r * z;
        if (m->wall)
            ring[i][2] = i == 0 || i == m->sides - 1 ? m->mount_z
                : fmax(ring[i][2], m->mount_z + .06 * m->rz);
    }
}

static void mass_cap(RockBuilder *b, const RockMass *m, double ring[16][3], LpRgb color, int top) {
    double center[3] = {0};
    if (m->wall) {
        for (int axis = 0; axis < 3; axis++)
            center[axis] = .5 * (ring[0][axis] + ring[m->sides - 1][axis]);
    } else {
        for (int i = 0; i < m->sides; i++)
            for (int axis = 0; axis < 3; axis++)
                center[axis] += ring[i][axis] / m->sides;
    }
    for (int i = 0; i < m->sides - m->wall; i++) {
        int j = (i + 1) % m->sides;
        qlcg_rock_tri(b, center, ring[top ? i : j], ring[top ? j : i], color, ROCK_MAT_SOLID);
    }
}

static void build_mass(RockBuilder *b, const RockMass *m, const RockTones *tones) {
    double rings[2][16][3];
    mass_ring(m, 0, rings[0]);
    mass_cap(b, m, rings[0], tones->base, 0);
    for (int row = 0; row < m->tiers; row++) {
        double (*low)[3] = rings[row % 2], (*high)[3] = rings[(row + 1) % 2];
        mass_ring(m, row + 1, high);
        double t = (row + .5) / m->tiers;
        for (int i = 0; i < m->sides - m->wall; i++) {
            int j = (i + 1) % m->sides;
            double angle = mass_angle(m, i + .5, t);
            double band = .5 + .5 * cos(TAU * (m->beds * t + m->bedding * sin(angle)));
            LpRgb color = qlcg_lp_mix(tones->body, tones->band, .58 * band * band);
            color = qlcg_lp_mix(color, tones->cap, .24 * t * t);
            qlcg_rock_quad(b, low[i], low[j], high[j], high[i], color, ROCK_MAT_SOLID);
        }
    }
    mass_cap(b, m, rings[m->tiers % 2], tones->cap, 1);
}

void qlcg_rock_arch_mega(RockBuilder *b, const RockBuildDef *def) {
    double h = def->height_m * qlcg_ra_number(def, "sizeScale", 1.0);
    if (!(h > 0.0)) return;
    RockTones tones;
    qlcg_ra_tones(def, &tones);
    RockRes r;
    qlcg_ra_resolve(def, &r);
    double spread = qlcg_ra_number(def, "spreadScale", 1.0);
    int wall = strcmp(def->archetype, "escarpment") == 0;
    RockMass main = {
        .rx = h * spread * qlcg_ra_number(def, "widthRatio", .75) * .5,
        .rz = h * spread * qlcg_ra_number(def, "depthRatio", .58) * .5,
        .height = h, .sink = qlcg_ra_number(def, "sink", wall ? .45 : .20),
        .taper = qlcg_ra_number(def, "taper", .52), .shoulder = qlcg_ra_number(def, "shoulder", .08),
        .crown = qlcg_ra_number(def, "crown", .44), .lean = qlcg_ra_number(def, "lean", .12),
        .twist = qlcg_ra_number(def, "twist", .15), .fracture = qlcg_ra_number(def, "fracture", .22),
        .bedding = qlcg_ra_number(def, "bedding", .05),
        .sides = (int)qlcg_lp_clamp(r.sides, 8, 16),
        .tiers = (int)qlcg_lp_clamp(qlcg_ra_number(def, "tiers", 16), 12, 24),
        .beds = (int)qlcg_lp_clamp(qlcg_ra_number(def, "beds", 6), 3, 9),
        .wall = wall, .salt = def->build_seed ^ def->shape_seed,
    };
    if (wall) {
        main.sides = (main.sides * 2 + 1) / 3 + 1;
        main.mount_z = -.52 * main.rz;
    }
    build_mass(b, &main, &tones);

    int ribs = (int)qlcg_lp_clamp(qlcg_ra_number(def, "ribs", 2), 1, 4);
    double relief = qlcg_lp_clamp(qlcg_ra_number(def, "relief", .58), .20, .99);
    for (int i = 0; i < ribs; i++) {
        RockMass rib = main;
        double across = (i + .5) / ribs * 2.0 - 1.0;
        rib.x = main.rx * (across * (wall ? .85 : 1.18) + (qlcg_ra_random(&r) - .5) * .18);
        rib.z = main.rz * (wall ? .57 + qlcg_ra_random(&r) * .24 : .12 + qlcg_ra_random(&r) * .43);
        if (!wall && (i % 2)) rib.z = -rib.z;
        rib.rx *= (wall ? .34 : .50) + qlcg_ra_random(&r) * .19;
        rib.rz *= .49 + qlcg_ra_random(&r) * .24;
        rib.height *= relief * (.60 + qlcg_ra_random(&r) * .40);
        rib.sink = main.sink * h / rib.height;
        rib.lean = main.lean * .5 + (qlcg_ra_random(&r) - .5) * .37;
        rib.twist = -main.twist * .7;
        rib.sides = wall ? 6 : 9;
        rib.tiers = main.tiers / 2 + 2;
        rib.salt ^= (uint32_t)(i + 1) * 0x9e3779b9u;
        RockTones shade = tones;
        shade.body = qlcg_lp_mix(tones.body, tones.band, .12 + qlcg_ra_random(&r) * .22);
        build_mass(b, &rib, &shade);
    }
}

void qlcg_rock_arch_stone_forest(RockBuilder *b, const RockBuildDef *def) {
    if (!(def->height_m > 0.0)) return;
    RockTones tones;
    qlcg_ra_tones(def, &tones);
    const double profile[] = {
        qlcg_ra_number(def, "foot", .8), qlcg_ra_number(def, "lower", .9), qlcg_ra_number(def, "waist", .85),
        qlcg_ra_number(def, "upper", .8), qlcg_ra_number(def, "head", .7)
    };
    RockMass mass = {
        .rx = qlcg_ra_number(def, "widthMeters", 8.0) * .5,
        .rz = qlcg_ra_number(def, "depthMeters", 7.0) * .5,
        .height = def->height_m, .joint_profile = profile,
        .lean = qlcg_ra_number(def, "leanX", 0.0), .lean_z = qlcg_ra_number(def, "leanZ", 0.0),
        .twist = qlcg_ra_number(def, "twist", .14), .fracture = qlcg_ra_number(def, "fracture", .22),
        .bedding = qlcg_lp_clamp(qlcg_ra_number(def, "bedding", .08), -.24, .24),
        .sides = 16, .tiers = (int)qlcg_lp_clamp(qlcg_ra_number(def, "tiers", 16), 12, 22),
        .beds = (int)qlcg_lp_clamp(qlcg_ra_number(def, "beds", 5), 3, 9),
        .salt = def->build_seed,
    };
    build_mass(b, &mass, &tones);
}
