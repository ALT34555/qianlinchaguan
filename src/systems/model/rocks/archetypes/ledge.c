#include "common.h"

#include <math.h>
#include <stdlib.h>

/* ---------- 石台 ---------- */

void qlcg_rock_arch_ledge(RockBuilder *b, const RockBuildDef *def) {
    RockRes r; qlcg_ra_resolve(def, &r);
    RockTones t; qlcg_ra_tones(def, &t);
    RockPlan plan; qlcg_ra_crust_plan(def, &plan);
    double tilt_x_def = 0.05 + (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.05;
    double tilt_z_def = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.05;
    double tilt_x = qlcg_ra_number(def, "tiltX", tilt_x_def);
    double tilt_z = qlcg_ra_number(def, "tiltZ", tilt_z_def);
    double normal[3] = { sin(tilt_z), cos(tilt_z) * cos(tilt_x), sin(tilt_x) };
    double sink = qlcg_ra_number(def, "sink", 0.34) * r.height;
    double main_top = qlcg_ra_number(def, "baseFlatten", 0.86) * r.height;
    double main_thick = main_top + sink;
    RockCrust crust; int has_crust; qlcg_ra_crust_args(&plan, &crust, &has_crust);

    double *rip = (double *)malloc((size_t)(2 * r.sides) * sizeof(double));
    if (!rip) return;

    {
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = 0; o.center[1] = main_top - main_thick / 2.0; o.center[2] = 0;
        o.rx = r.diameter / 2.0;
        o.rz = (r.diameter / 2.0) * (0.7 + qlcg_ra_random(&r) * 0.35);
        qlcg_ra_ripple(&r, r.sides, 2, rip);
        o.thickness = main_thick;
        int sides2 = r.sides > 5 ? r.sides : 5;
        o.sides = (double)sides2;
        o.normal[0] = normal[0]; o.normal[1] = normal[1]; o.normal[2] = normal[2];
        o.color = t.body;
        LpRgb cm = qlcg_lp_mix(t.cap, t.body, 0.25);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.45);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.6;
        o.radius_scale = rip;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    {
        double step_h = r.height * 0.4;
        double step_top = main_top + step_h * 0.92;
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * r.diameter * 0.16;
        o.center[1] = step_top - step_h / 2.0;
        o.center[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * r.diameter * 0.12;
        o.rx = r.diameter * 0.3;
        o.rz = r.diameter * 0.24 * (0.8 + qlcg_ra_random(&r) * 0.4);
        qlcg_ra_ripple(&r, r.sides, 2, rip);
        o.thickness = step_h;
        int sides2 = r.sides - 1;
        if (sides2 < 4) sides2 = 4;
        o.sides = (double)sides2;
        o.normal[0] = sin(tilt_z * 0.6);
        o.normal[1] = cos(tilt_z * 0.6) * cos(tilt_x * 0.6);
        o.normal[2] = sin(tilt_x * 0.6);
        o.color = qlcg_lp_mix(t.body, t.band, 0.2);
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.5);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.7;
        o.radius_scale = rip + r.sides;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    free(rip);

    double cap_y = main_top + r.height * 0.015;
    for (int i = 0; i < 2; i++) {
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * r.diameter * 0.2;
        o.center[1] = cap_y;
        o.center[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * r.diameter * 0.2;
        o.rx = r.diameter * (0.3 + qlcg_ra_random(&r) * 0.2);
        o.rz = r.diameter * (0.05 + qlcg_ra_random(&r) * 0.04);
        o.thickness = r.height * 0.1;
        o.sides = 4;
        o.normal[0] = 0; o.normal[1] = 1; o.normal[2] = 0;
        o.color = qlcg_lp_deepen(t.band, 0.28);
        LpRgb cm = qlcg_lp_deepen(t.band, 0.2);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.band, 0.5);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.5;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
