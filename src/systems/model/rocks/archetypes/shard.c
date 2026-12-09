#include "common.h"

#include <math.h>

/* ---------- 碎岩 ---------- */

void qlcg_rock_arch_shard(RockBuilder *b, const RockBuildDef *def) {
    RockRes r; qlcg_ra_resolve(def, &r);
    RockTones t; qlcg_ra_tones(def, &t);
    RockPlan plan; qlcg_ra_crust_plan(def, &plan);
    RockCrust crust; int has_crust; qlcg_ra_crust_args(&plan, &crust, &has_crust);

    {
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = 0; o.center[1] = -r.height * 0.1; o.center[2] = 0;
        o.rx = r.diameter / 2.0;
        o.rz = (r.diameter / 2.0) * (0.72 + qlcg_ra_random(&r) * 0.3);
        o.thickness = r.height * 0.3;
        int sides2 = r.sides > 5 ? r.sides : 5;
        o.sides = (double)sides2;
        o.normal[0] = 0; o.normal[1] = 1; o.normal[2] = 0;
        o.color = t.body;
        LpRgb cm = qlcg_lp_mix(t.cap, t.body, 0.35);
        o.cap_color[0] = cm.r; o.cap_color[1] = cm.g; o.cap_color[2] = cm.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.45);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.7;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    int plates = qlcg_ra_round(qlcg_ra_number(def, "plates", 3.0));
    if (plates < 2) plates = 2;
    for (int i = 0; i < plates; i++) {
        double bearing = ((double)i / (double)plates) * TAU + qlcg_ra_random(&r) * 0.8;
        double tilt = 0.55 + qlcg_ra_random(&r) * 0.55;
        double len = (r.diameter / 2.0) * (0.5 + qlcg_ra_random(&r) * 0.42);
        double h = r.height * (0.9 + qlcg_ra_random(&r) * 0.7);
        RockShellOpts o; qlcg_ra_shell_defaults(&o);
        o.center[0] = cos(bearing) * len * 0.45;
        o.center[1] = r.height * (0.16 + qlcg_ra_random(&r) * 0.2);
        o.center[2] = sin(bearing) * len * 0.45;
        o.rx = len;
        o.rz = len * (0.34 + qlcg_ra_random(&r) * 0.24);
        o.thickness = h * 0.42;
        o.sides = (double)(4 + qlcg_ra_round(qlcg_ra_random(&r)));
        o.normal[0] = sin(tilt) * cos(bearing);
        o.normal[1] = cos(tilt);
        o.normal[2] = sin(tilt) * sin(bearing);
        o.color = qlcg_lp_mix(t.body, t.band, 0.18 + qlcg_ra_random(&r) * 0.3);
        o.cap_color[0] = t.cap.r; o.cap_color[1] = t.cap.g; o.cap_color[2] = t.cap.b;
        LpRgb bc = qlcg_lp_deepen(t.base, 0.5);
        o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
        o.jitter = r.jitter * 0.8;
        o.rot_y = bearing + PI / 2.0;
        o.crust = crust; o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_shell(b, &o);
    }
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
