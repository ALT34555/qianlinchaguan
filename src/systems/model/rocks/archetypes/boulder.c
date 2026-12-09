#include "common.h"

#include <math.h>
#include <stdlib.h>

/* ---------- 巨砾 ---------- */

void qlcg_rock_arch_boulder(RockBuilder *b, const RockBuildDef *def) {
    RockRes r;
    qlcg_ra_resolve(def, &r);
    RockTones t;
    qlcg_ra_tones(def, &t);
    RockPlan plan;
    qlcg_ra_crust_plan(def, &plan);

    int shells = qlcg_ra_round(qlcg_ra_number(def, "shells", 5.0));
    if (shells < 1) shells = 1;
    double taper = qlcg_ra_number(def, "shellTaper", 0.85);
    double skew = qlcg_ra_number(def, "shellSkew", 0.11);
    double twist = qlcg_ra_number(def, "shellTwist", 0.5);
    double flatten = qlcg_ra_number(def, "baseFlatten", 0.95);
    double tilt_x = qlcg_ra_number(def, "tiltX", 0.0);
    double tilt_z = qlcg_ra_number(def, "tiltZ", 0.0);
    double normal[3] = { sin(tilt_z), cos(tilt_z) * cos(tilt_x), sin(tilt_x) };
    double sink = qlcg_ra_number(def, "sink", 0.16) * r.height;
    double span = r.height * flatten - sink;
    if (span < r.height * 0.12) span = r.height * 0.12;

    double *steps = (double *)malloc((size_t)shells * sizeof(double));
    int rl = shells + 2;
    double *ripple = (double *)malloc((size_t)(rl * r.sides) * sizeof(double));
    double *wobble = (double *)malloc((size_t)(rl * r.sides) * sizeof(double));
    if (!steps || !ripple || !wobble) { free(steps); free(ripple); free(wobble); return; }

    double step_sum = 0.0;
    for (int s = 0; s < shells; s++) { steps[s] = 0.6 + qlcg_ra_random(&r) * 0.8; step_sum += steps[s]; }
    qlcg_ra_ripple(&r, r.sides, rl, ripple);
    qlcg_ra_wobble(&r, r.sides, rl, wobble);
    double base_phase = qlcg_ra_random(&r) * TAU;

    double rx = r.diameter / 2.0;
    double rz = rx * (0.82 + qlcg_ra_random(&r) * 0.3);
    double y = -sink;
    RockCrust crust; int has_crust;
    qlcg_ra_crust_args(&plan, &crust, &has_crust);

    for (int s = 0; s < shells; s++) {
        double k = pow(taper, s);
        double h = (span * steps[s]) / step_sum;
        double cx = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew * rx;
        double cz = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew * rz;

        RockShellOpts o;
        qlcg_ra_shell_defaults(&o);
        o.center[0] = cx; o.center[1] = y + h / 2.0; o.center[2] = cz;
        o.rx = rx * k;
        o.rz = rz * k;
        o.thickness = h * 1.08;
        o.sides = (double)r.sides;
        o.normal[0] = normal[0]; o.normal[1] = normal[1]; o.normal[2] = normal[2];
        double blend = s * 0.08;
        if (blend > 0.5) blend = 0.5;
        o.color = qlcg_lp_mix(t.body, t.band, blend);
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.42);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter;
        o.radius_scale = ripple + (size_t)s * (size_t)r.sides;
        o.wobble = wobble + (size_t)s * (size_t)r.sides;
        o.wobble_amount = 0.5;
        o.rot_y = base_phase + (double)s * twist;
        o.crust = crust;
        o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);

        y += h * 0.93;
        rx *= taper;
        rz *= taper;
    }
    if (qlcg_ra_wants_stack(def) && shells <= 3) qlcg_ra_stack(b, def, &r, &t, &plan);
    free(steps);
    free(ripple);
    free(wobble);
}
