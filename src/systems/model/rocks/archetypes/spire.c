#include "common.h"

#include <math.h>

/* ---------- 尖石 ---------- */

void qlcg_rock_arch_spire(RockBuilder *b, const RockBuildDef *def) {
    RockRes r; qlcg_ra_resolve(def, &r);
    RockTones t; qlcg_ra_tones(def, &t);
    RockPlan plan; qlcg_ra_crust_plan(def, &plan);
    RockCrust crust; int has_crust; qlcg_ra_crust_args(&plan, &crust, &has_crust);
    double sink = qlcg_ra_number(def, "sink", 0.06) * r.height;

    {
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = 0; o.center[1] = -sink + r.height * 0.1; o.center[2] = 0;
        o.rx = (r.diameter / 2.0) * (0.8 + qlcg_ra_random(&r) * 0.2);
        o.rz = (r.diameter / 2.0) * (0.66 + qlcg_ra_random(&r) * 0.24);
        o.thickness = r.height * 0.22;
        int sides2 = r.sides > 5 ? r.sides : 5;
        o.sides = (double)sides2;
        o.normal[0] = 0; o.normal[1] = 1; o.normal[2] = 0;
        o.color = t.body;
        LpRgb cm = qlcg_lp_mix(t.cap, t.body, 0.3);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.45);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.7;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    {
        RockColumnOpts o; qlcg_ra_column_defaults(&o);
        o.base[0] = 0; o.base[1] = -sink + r.height * 0.18; o.base[2] = 0;
        o.radius = (r.diameter / 2.0) * qlcg_ra_number(def, "baseRatio", 0.55);
        o.height = r.height * 0.86;
        int segs = qlcg_ra_round(qlcg_ra_number(def, "segments", 3.0));
        o.segments = (double)(segs < 1 ? 1 : segs);
        o.tip_ratio = qlcg_ra_number(def, "tipRatio", 0.0);
        int sides2 = r.sides - 1;
        if (sides2 < 4) sides2 = 4;
        o.sides = (double)sides2;
        o.color = t.body;
        o.skew = qlcg_ra_number(def, "nodeSkew", 0.16);
        o.twist = qlcg_ra_number(def, "nodeTwist", 0.4);
        LpRgb tc = qlcg_lp_mix(t.cap, qlcg_lp_lighten(t.body, 0.12), 0.5);
        o.tip_color[0] = tc.r; o.tip_color[1] = tc.g; o.tip_color[2] = tc.b;
        o.jitter = r.jitter * 1.2;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_column(b, &o);
    }
    int chips = qlcg_ra_round(qlcg_ra_number(def, "chunks", 2.0));
    if (chips < 1) chips = 1;
    for (int i = 0; i < chips; i++) {
        double a = qlcg_ra_random(&r) * TAU;
        double d = (r.diameter / 2.0) * (0.5 + qlcg_ra_random(&r) * 0.4);
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = cos(a) * d;
        o.center[1] = r.height * (0.06 + qlcg_ra_random(&r) * 0.16);
        o.center[2] = sin(a) * d;
        o.rx = r.diameter * (0.12 + qlcg_ra_random(&r) * 0.1);
        o.rz = r.diameter * (0.1 + qlcg_ra_random(&r) * 0.08);
        o.thickness = r.height * 0.2;
        o.sides = (double)(4 + qlcg_ra_round(qlcg_ra_random(&r)));
        o.normal[0] = cos(a) * 0.4; o.normal[1] = 1.0; o.normal[2] = sin(a) * 0.4;
        o.color = qlcg_lp_mix(t.body, t.band, 0.3);
        LpRgb cm = qlcg_lp_mix(t.cap, t.body, 0.3);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.5);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
