#include "common.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------- 板岩席 ---------- */

void qlcg_rock_arch_slab(RockBuilder *b, const RockBuildDef *def) {
    RockRes r; qlcg_ra_resolve(def, &r);
    RockTones t; qlcg_ra_tones(def, &t);
    RockPlan plan; qlcg_ra_crust_plan(def, &plan);
    int plates = qlcg_ra_round(qlcg_ra_number(def, "plates", 3.0));
    if (plates < 1) plates = 1;
    double thickness = qlcg_ra_number(def, "plateThickness", 0.12) * r.diameter;
    double rise = qlcg_ra_number(def, "plateRise", 1.0);
    double skew = qlcg_ra_number(def, "plateSkew", 0.14) * r.diameter;
    double tilt = qlcg_ra_number(def, "plateTilt", 0.14);
    int rl = plates + 1;
    double *wob = (double *)malloc((size_t)(rl * r.sides) * sizeof(double));
    if (!wob) return;
    qlcg_ra_wobble(&r, r.sides, rl, wob);
    RockCrust crust; int has_crust; qlcg_ra_crust_args(&plan, &crust, &has_crust);
    double y = -r.height * 0.08;
    int denom = plates > 1 ? plates : 1;
    for (int i = 0; i < plates; i++) {
        double k = 1.0 - ((double)i / (double)denom) * 0.32;
        RockSlabOpts o;
        memset(&o, 0, sizeof(o));
        o.center[0] = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew;
        o.center[1] = y + thickness / 2.0;
        o.center[2] = (qlcg_ra_random(&r) * 2.0 - 1.0) * skew * 0.7;
        o.rx = (r.diameter / 2.0) * k;
        o.rz = (r.diameter / 2.0) * k * (0.66 + qlcg_ra_random(&r) * 0.4);
        o.thickness = thickness * (0.8 + qlcg_ra_random(&r) * 0.5);
        o.sides = (double)r.sides;
        o.tilt = tilt * (0.6 + qlcg_ra_random(&r) * 0.9);
        o.bearing = qlcg_ra_random(&r) * TAU;
        o.color = (i % 2 == 1) ? qlcg_lp_mix(t.body, t.band, 0.4) : t.body;
        o.mat = -1;
        o.jitter = r.jitter * 0.8;
        o.wobble = wob + (size_t)i * (size_t)r.sides;
        o.wobble_amount = 0.55;
        o.rot_y = qlcg_ra_random(&r) * TAU;
        o.crust = crust;
        o.has_crust = has_crust ? 1 : 0;
        qlcg_rock_slab(b, &o);
        y += thickness * (0.86 + qlcg_ra_random(&r) * 0.3) * rise;
    }
    free(wob);
    if (qlcg_ra_wants_stack(def)) qlcg_ra_stack(b, def, &r, &t, &plan);
}
