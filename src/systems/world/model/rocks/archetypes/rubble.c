#include "common.h"

#include <math.h>

/* ---------- 碎石堆 ---------- */

void qlcg_rock_arch_rubble(RockBuilder *b, const RockBuildDef *def) {
    RockRes r;
    qlcg_ra_resolve(def, &r);
    RockTones t;
    qlcg_ra_tones(def, &t);
    RockPlan plan;
    qlcg_ra_crust_plan(def, &plan);
    int chunks = qlcg_ra_round(qlcg_ra_number(def, "chunks", 6.0));
    if (chunks < 2) chunks = 2;
    double spread = qlcg_ra_number(def, "spread", 0.8) * r.diameter;
    RockCrust crust; int has_crust;
    qlcg_ra_crust_args(&plan, &crust, &has_crust);

    for (int i = 0; i < chunks; i++) {
        int main_chunk = (i == 0);
        double k = main_chunk ? 0.52 : 0.2 + qlcg_ra_random(&r) * 0.26;
        double rad = (r.diameter * k) / 2.0;
        double a = qlcg_ra_random(&r) * TAU;
        double d = main_chunk ? 0.0 : spread * (0.35 + qlcg_ra_random(&r) * 0.75);
        double h = rad * (1.1 + qlcg_ra_random(&r) * 0.9);

        RockShellOpts o;
        qlcg_ra_shell_defaults(&o);
        o.center[0] = cos(a) * d;
        o.center[1] = -h * 0.34 + h * 0.5;
        o.center[2] = sin(a) * d;
        o.rx = rad;
        o.rz = rad * (0.7 + qlcg_ra_random(&r) * 0.6);
        o.thickness = h * 0.82;
        int sides2 = r.sides - (main_chunk ? 1 : 2);
        if (sides2 < 4) sides2 = 4;
        o.sides = (double)sides2;
        o.normal[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.36;
        o.normal[1] = 1.0;
        o.normal[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.36;
        o.color = qlcg_lp_mix(t.body, t.band, qlcg_ra_random(&r) * 0.45);
        LpRgb capm = qlcg_lp_mix(t.cap, t.body, qlcg_ra_random(&r) * 0.3);
        o.cap_color[0] = capm.r; o.cap_color[1] = capm.g; o.cap_color[2] = capm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.5);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 1.3;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust;
        o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    int litter = qlcg_ra_round((double)chunks / 3.0);
    if (litter < 1) litter = 1;
    for (int i = 0; i < litter; i++) {
        double a = qlcg_ra_random(&r) * TAU;
        double d = spread * (0.6 + qlcg_ra_random(&r) * 0.6);
        RockShellOpts o;
        qlcg_ra_shell_defaults(&o);
        o.center[0] = cos(a) * d;
        o.center[1] = r.height * 0.06;
        o.center[2] = sin(a) * d;
        o.rx = r.diameter * (0.08 + qlcg_ra_random(&r) * 0.1);
        o.rz = r.diameter * (0.06 + qlcg_ra_random(&r) * 0.1);
        o.thickness = r.height * 0.16;
        o.sides = 4;
        o.normal[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.5;
        o.normal[1] = 1.0;
        o.normal[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * 0.5;
        o.color = qlcg_lp_deepen(t.base, 0.12);
        LpRgb cm = qlcg_lp_mix(t.cap, t.base, 0.4);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.55);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
