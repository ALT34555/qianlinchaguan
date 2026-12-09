#include "common.h"

#include <math.h>
#include <stdlib.h>

/* ---------- 冰岩 ---------- */

void qlcg_rock_arch_floe(RockBuilder *b, const RockBuildDef *def) {
    RockRes r; qlcg_ra_resolve(def, &r);
    RockTones t; qlcg_ra_tones(def, &t);
    RockPlan plan; qlcg_ra_crust_plan(def, &plan);
    RockCrust crust; int has_crust; qlcg_ra_crust_args(&plan, &crust, &has_crust);
    double sink = qlcg_ra_number(def, "sink", 0.22) * r.height;
    int shells = qlcg_ra_round(qlcg_ra_number(def, "shells", 3.0));
    if (shells < 2) shells = 2;
    double taper = qlcg_ra_number(def, "shellTaper", 0.84);
    double span = r.height - sink;
    if (span < r.height * 0.15) span = r.height * 0.15;
    int sides_min = r.sides > 5 ? r.sides : 5;

    double *steps = (double *)malloc((size_t)shells * sizeof(double));
    int rl = shells + 2;
    double *rip = (double *)malloc((size_t)(rl * sides_min) * sizeof(double));
    double *wob = (double *)malloc((size_t)(rl * sides_min) * sizeof(double));
    if (!steps || !rip || !wob) { free(steps); free(rip); free(wob); return; }
    double step_sum = 0.0;
    for (int s = 0; s < shells; s++) { steps[s] = 0.7 + qlcg_ra_random(&r) * 0.6; step_sum += steps[s]; }
    qlcg_ra_ripple(&r, sides_min, rl, rip);
    qlcg_ra_wobble(&r, sides_min, rl, wob);

    double rx = r.diameter / 2.0;
    double rz = rx * (0.8 + qlcg_ra_random(&r) * 0.3);
    double y = -sink;
    int shell_denom = shells > 1 ? shells - 1 : 1;
    for (int s = 0; s < shells; s++) {
        double k = pow(taper, s);
        double h = (span * steps[s]) / step_sum;
        double blend = (double)s / (double)shell_denom;
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.09 * rx;
        o.center[1] = y + h / 2.0;
        o.center[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.09 * rz;
        o.rx = rx * k;
        o.rz = rz * k;
        o.thickness = h * 1.04;
        o.sides = (double)sides_min;
        o.normal[0] = 0; o.normal[1] = 1; o.normal[2] = 0;
        o.color = qlcg_lp_mix(qlcg_lp_deepen(t.body, 0.18), t.body, blend);
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.4);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.6;
        o.radius_scale = rip + (size_t)s * (size_t)sides_min;
        o.wobble = wob + (size_t)s * (size_t)sides_min;
        o.wobble_amount = 0.45;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
        y += h * 0.95;
        rx *= taper;
        rz *= taper;
    }
    free(steps); free(rip); free(wob);

    int plates = qlcg_ra_round(qlcg_ra_number(def, "plates", 2.0));
    if (plates < 1) plates = 1;
    double rad = r.diameter / 2.0;
    for (int i = 0; i < plates; i++) {
        double bearing = qlcg_ra_random(&r) * TAU;
        double tilt = 0.12 + qlcg_ra_random(&r) * 0.3;
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * rad * 0.32;
        o.center[1] = r.height * (0.46 + qlcg_ra_random(&r) * 0.16);
        o.center[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * rad * 0.32;
        o.rx = rad * (0.42 + qlcg_ra_random(&r) * 0.3);
        o.rz = rad * (0.3 + qlcg_ra_random(&r) * 0.26);
        o.thickness = r.height * (0.12 + qlcg_ra_random(&r) * 0.1);
        o.sides = (double)(4 + qlcg_ra_round(qlcg_ra_random(&r) * 2.0));
        o.normal[0] = sin(tilt) * cos(bearing);
        o.normal[1] = cos(tilt);
        o.normal[2] = sin(tilt) * sin(bearing);
        o.color = t.body;
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.35);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.4;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.mat = ROCK_MAT_ICE;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
