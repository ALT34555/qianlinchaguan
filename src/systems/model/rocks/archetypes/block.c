#include "common.h"

#include <math.h>
#include <stdlib.h>

/* ---------- 岩块 ---------- */

void qlcg_rock_arch_block(RockBuilder *b, const RockBuildDef *def) {
    RockRes r;
    qlcg_ra_resolve(def, &r);
    RockTones t;
    qlcg_ra_tones(def, &t);
    RockPlan plan;
    qlcg_ra_crust_plan(def, &plan);

    int shells = qlcg_ra_round(qlcg_ra_number(def, "shells", 4.0));
    if (shells < 1) shells = 1;
    double taper = qlcg_ra_number(def, "shellTaper", 0.9);
    double skew = qlcg_ra_number(def, "shellSkew", 0.12);
    double twist = qlcg_ra_number(def, "shellTwist", 0.7);
    double tilt_x = qlcg_ra_number(def, "tiltX", 0.06);
    double tilt_z = qlcg_ra_number(def, "tiltZ", -0.05);
    double normal[3] = { sin(tilt_z), cos(tilt_z) * cos(tilt_x), sin(tilt_x) };
    double sink = qlcg_ra_number(def, "sink", 0.1) * r.height;
    double layer_h = r.height / ((double)shells * 0.86);

    int rl = shells + 2;
    double *ripple = (double *)malloc((size_t)(rl * r.sides) * sizeof(double));
    double *wobble = (double *)malloc((size_t)(rl * r.sides) * sizeof(double));
    if (!ripple || !wobble) { free(ripple); free(wobble); return; }
    qlcg_ra_ripple(&r, r.sides, rl, ripple);
    qlcg_ra_wobble(&r, r.sides, rl, wobble);

    double y = -sink;
    double rx = r.diameter / 2.0;
    double rz = rx * (0.72 + qlcg_ra_random(&r) * 0.3);
    RockCrust crust; int has_crust;
    qlcg_ra_crust_args(&plan, &crust, &has_crust);
    double rot_base = qlcg_ra_number(def, "rotY", 0.0);

    for (int s = 0; s < shells; s++) {
        double k = pow(taper, s);
        double cx = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew * rx;
        double cz = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew * rz;

        RockShellOpts o;
        qlcg_ra_shell_defaults(&o);
        o.center[0] = cx; o.center[1] = y + layer_h / 2.0; o.center[2] = cz;
        o.rx = rx * k;
        o.rz = rz * k;
        o.thickness = layer_h * 1.02;
        o.sides = (double)r.sides;
        o.normal[0] = normal[0]; o.normal[1] = normal[1]; o.normal[2] = normal[2];
        o.color = (s % 2 == 1) ? qlcg_lp_mix(t.body, t.band, 0.35) : t.body;
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.45);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.55;
        o.radius_scale = ripple + (size_t)s * (size_t)r.sides;
        o.wobble = wobble + (size_t)s * (size_t)r.sides;
        o.wobble_amount = 0.45;
        o.rot_y = (double)s * twist + rot_base;
        o.crust = crust;
        o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);

        y += layer_h * 0.82;
        rx *= taper;
        rz *= taper;
    }

    /* 一道外凸的棱 */
    {
        RockShellOpts o;
        qlcg_ra_shell_defaults(&o);
        o.center[0] = 0; o.center[1] = r.height * 0.5; o.center[2] = 0;
        o.rx = r.diameter * 0.44;
        o.rz = r.diameter * 0.3;
        o.thickness = r.height * 0.1;
        int sides2 = r.sides - 1;
        if (sides2 < 4) sides2 = 4;
        o.sides = (double)sides2;
        o.normal[0] = 0.24; o.normal[1] = 0.96; o.normal[2] = -0.14;
        o.color = qlcg_lp_deepen(t.band, 0.1);
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.band, 0.4);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.4;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust;
        o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
    free(ripple);
    free(wobble);
}
