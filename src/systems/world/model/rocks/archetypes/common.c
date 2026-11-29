#include "common.h"

#include <math.h>
#include <string.h>

double qlcg_ra_number(const RockBuildDef *d, const char *k, double dflt) {
    double v = pd_num(&d->params, k, NAN);
    return isnan(v) ? dflt : v;
}

int qlcg_ra_round(double v) { return (int)floor(v + 0.5); }

static LpRgb slot_color(const RockBuildDef *d, const char *slot) {
    const char *hex = pd_str(&d->palette, slot, NULL);
    if (!hex) return qlcg_lp_rgb(127, 127, 127);
    return qlcg_lp_hex(hex, 127, 127, 127);
}

void qlcg_ra_tones(const RockBuildDef *d, RockTones *t) {
    t->body = slot_color(d, "body");
    t->band = slot_color(d, "band");
    t->cap = slot_color(d, "cap");
    t->base = slot_color(d, "base");
}

void qlcg_ra_crust_plan(const RockBuildDef *d, RockPlan *p) {
    memset(p, 0, sizeof(*p));
    if (d->crust_material == ROCK_MAT_SNOW) return;
    double fallback = (d->crust_material >= 0) ? 0.75 : 0.16;
    p->amount = qlcg_lp_clamp01(qlcg_ra_number(d, "crust", fallback));
    p->slope = qlcg_ra_number(d, "crustSlope", 0.42);
    if (d->crust_material >= 0 && d->has_crust_color) {
        p->color = d->crust_rgb;
        p->mat = d->crust_material;
        p->has_color = 1;
        p->blend = (d->crust_material == ROCK_MAT_MOSS) ? 0.2 : 0.0;
    } else {
        p->mat = ROCK_MAT_SOLID;
        p->amount = 0.0;
        p->blend = 0.0;
    }
}

void qlcg_ra_crust_args(const RockPlan *p, RockCrust *out, int *has) {
    memset(out, 0, sizeof(*out));
    *has = 0;
    if (!p->has_color || p->amount <= 0.0) return;
    out->active = 1;
    out->mat = p->mat;
    out->amount = p->amount;
    out->slope = p->slope;
    out->color = p->color;
    out->seed = 0x51ed2701u;
    *has = 1;
}

int qlcg_ra_wants_stack(const RockBuildDef *d) {
    return d->form == ROCK_FORM_STACKED;
}

void qlcg_ra_resolve(const RockBuildDef *d, RockRes *r) {
    double diameter = qlcg_ra_number(d, "diameter", 2.0);
    double aspect = qlcg_ra_number(d, "aspect", 0.62);
    double height = qlcg_ra_number(d, "height", diameter * aspect);
    double size_scale = qlcg_ra_number(d, "sizeScale", 1.0);
    double spread_scale = qlcg_ra_number(d, "spreadScale", 1.0);
    r->diameter = diameter * size_scale * spread_scale;
    r->height = height * size_scale;
    double sides = qlcg_ra_number(d, "sides", 6.0);
    r->sides = qlcg_ra_round(sides) < 3 ? 3 : qlcg_ra_round(sides);
    r->jitter = qlcg_lp_clamp01(qlcg_ra_number(d, "jitter", 0.18));
    qlcg_lp_rng_seed(&r->rng, (uint32_t)(d->build_seed ^ d->shape_seed));
}

double qlcg_ra_random(RockRes *r) { return qlcg_lp_rng_next(&r->rng); }

void qlcg_ra_shell_defaults(RockShellOpts *o) {
    memset(o, 0, sizeof(*o));
    o->cap_color[0] = o->cap_color[1] = o->cap_color[2] = NAN;
    o->bottom_color[0] = o->bottom_color[1] = o->bottom_color[2] = NAN;
    o->side_color[0] = o->side_color[1] = o->side_color[2] = NAN;
    o->cap = NAN;
    o->bottom_cap = NAN;
    o->mat = -1;
    o->wobble_amount = 0.0;
}

void qlcg_ra_column_defaults(RockColumnOpts *o) {
    memset(o, 0, sizeof(*o));
    o->skew = NAN;
    o->twist = NAN;
    o->tip_color[0] = o->tip_color[1] = o->tip_color[2] = NAN;
    o->mat = -1;
}

void qlcg_ra_blob_defaults(RockBlobOpts *o) {
    memset(o, 0, sizeof(*o));
    o->cap_color[0] = o->cap_color[1] = o->cap_color[2] = NAN;
    o->rings = NAN;
    o->mat = -1;
}

/* 环半径抖动表 */
void qlcg_ra_ripple(RockRes *r, int sides, int layers, double *out) {
    for (int l = 0; l < layers; l++)
        for (int i = 0; i < sides; i++)
            out[l * sides + i] = 0.78 + qlcg_ra_random(r) * 0.38;
}

/* 环沿法线位移表 */
void qlcg_ra_wobble(RockRes *r, int sides, int layers, double *out) {
    for (int l = 0; l < layers; l++)
        for (int i = 0; i < sides; i++)
            out[l * sides + i] = (qlcg_ra_random(r) * 2.0 - 1.0) * 0.9;
}


/* 试算主石顶面高：按 outcrop 独立重建 */
static double main_span(const RockBuildDef *def);

/* 叠置档的小石 */
void qlcg_ra_stack(RockBuilder *b, const RockBuildDef *def, RockRes *r,
                       const RockTones *t, const RockPlan *plan) {
    double ratio = qlcg_ra_number(def, "stackRatio", 0.42);
    double base_diameter = qlcg_ra_number(def, "diameter", 2.0);
    double size_scale = qlcg_ra_number(def, "sizeScale", 1.0);
    double spread_scale = qlcg_ra_number(def, "spreadScale", 1.0);
    double rad = (base_diameter * size_scale * spread_scale * ratio) / 2.0;
    double off = qlcg_ra_number(def, "stackOffset", 0.3) * base_diameter;
    double y = main_span(def);

    RockShellOpts o;
    qlcg_ra_shell_defaults(&o);
    o.center[0] = off;
    o.center[1] = y - rad * 0.15;
    o.center[2] = off * 0.5;
    o.rx = rad;
    o.rz = rad * (0.8 + qlcg_ra_random(r) * 0.35);
    o.thickness = rad * 1.5;
    int sides2 = r->sides - 1;
    if (sides2 < 4) sides2 = 4;
    o.sides = (double)sides2;
    o.normal[0] = sin(qlcg_ra_random(r) * 0.5 - 0.25);
    o.normal[1] = 1.0;
    o.normal[2] = sin(qlcg_ra_random(r) * 0.5 - 0.25);
    o.color = qlcg_lp_mix(t->body, t->band, 0.25);
    LpRgb capm = plan->has_color ? qlcg_lp_mix(t->cap, plan->color, plan->blend) : t->cap;
    o.cap_color[0] = capm.r; o.cap_color[1] = capm.g; o.cap_color[2] = capm.b;
    LpRgb bc = qlcg_lp_deepen(t->base, 0.5);
    o.bottom_color[0] = bc.r; o.bottom_color[1] = bc.g; o.bottom_color[2] = bc.b;
    o.jitter = qlcg_ra_number(def, "jitter", 0.18) * 1.2;
    o.rot_y = qlcg_ra_random(r) * TAU;
    o.bottom_cap = 0;
    RockCrust crust; int has_crust;
    qlcg_ra_crust_args(plan, &crust, &has_crust);
    o.crust = crust;
    o.has_crust = has_crust ? 1 : 0;
    qlcg_rock_shell(b, &o);
}

static double main_span(const RockBuildDef *def) {
    RockArchFn fn = qlcg_rock_arch_fn(def->archetype);
    if (!fn) return 0.5;
    LpRng rng;
    qlcg_lp_rng_seed(&rng, (uint32_t)(def->build_seed ^ def->shape_seed ^ 0x9e3779b9u));
    RockBuilder probe;
    qlcg_rock_builder_init(&probe, &rng);
    RockBuildDef copy = *def;
    copy.form = ROCK_FORM_OUTCROP;
    fn(&probe, &copy);
    RockGeometry g;
    qlcg_rock_build(&probe, &g);
    double h = (g.height > 0.05) ? g.height : 0.05;
    qlcg_rock_geometry_free(&g);
    qlcg_rock_builder_free(&probe);
    return h;
}
