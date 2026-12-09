/* 植物共用几何构件 */
#include "plant_arch_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --------- 参数与颜色 --------- */

double qlcg_pa_pnum(const PdDef *def, const char *key, double dflt) {
    double v = pd_num(&def->params, key, NAN);
    return isnan(v) ? dflt : v;
}

LpRgb qlcg_pa_palette_fallback(const PdDict *pal, const char *key, const char *alternate,
                               const char *fallback) {
    const char *value = key ? pd_str(pal, key, NULL) : NULL;
    if (!value && alternate) value = pd_str(pal, alternate, NULL);
    return qlcg_lp_hex(value ? value : fallback, 255, 0, 255);
}

int qlcg_pa_js_round(double v) { return (int)floor(v + 0.5); }

double qlcg_pa_clampd(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static double clamp_color(double v) { return qlcg_pa_clampd(v, 0.0, 255.0); }

static const char *const WITHEBLE_KEYS[] = {
    "foliage", "foliageDark", "foliageDeep", "canopy", "conifer", "coniferDark", "coniferDeep",
    "larch", "jungle", "jungleDark", "jungleDeep", "palmFrond", "bamboo", "bambooCulm",
    "tea", "mulberry", "cropGreen", "riceGreen", "cropGold", "sorghum",
};

static int str_in(const char *const *list, int n, const char *v) {
    if (!v) return 0;
    for (int i = 0; i < n; i++) if (list[i] && strcmp(list[i], v) == 0) return 1;
    return 0;
}

static const char *wither_key(const char *key) {
    if (!key) return "withered";
    if (strcmp(key, "foliageDark") == 0 || strcmp(key, "foliageDeep") == 0 ||
        strcmp(key, "coniferDark") == 0 || strcmp(key, "coniferDeep") == 0 ||
        strcmp(key, "jungleDark") == 0 || strcmp(key, "jungleDeep") == 0) return "witheredDark";
    if (strcmp(key, "conifer") == 0 || strcmp(key, "larch") == 0) return "witheredNeedle";
    if (strcmp(key, "cropGold") == 0 || strcmp(key, "sorghum") == 0) return "withered";
    return "withered";
}

LpRgb qlcg_pa_tone(const PdDef *def, const char *key, double scale) {
    const char *base = NULL;
    if (key && strcmp(key, "bloom") == 0) {
        base = def->has_bloom_color ? def->bloom_color : qlcg_pd_palette_color(def, "bloom");
        if (!base) base = "#a8456b";
    } else if (key && def->state == PD_STATE_WITHERED &&
               str_in(WITHEBLE_KEYS, (int)(sizeof(WITHEBLE_KEYS) / sizeof(WITHEBLE_KEYS[0])), key)) {
        base = qlcg_pd_palette_color(def, wither_key(key));
        if (!base) base = qlcg_pd_palette_color(def, key);
    } else {
        base = qlcg_pd_palette_color(def, key);
    }
    LpRgb c = qlcg_lp_hex(base ? base : "#ff00ff", 255, 0, 255);
    c.r = clamp_color(c.r * scale);
    c.g = clamp_color(c.g * scale);
    c.b = clamp_color(c.b * scale);
    return qlcg_lp_wind_color(c, qlcg_lp_palette_wind(key));
}

LpRgb qlcg_pa_deepen(LpRgb c, double depth) {
    if (depth <= 0.01) return c;
    double k = 1.0 + (0.52 - 1.0) * qlcg_pa_clampd(depth, 0.0, 1.0);
    LpRgb o = c;
    o.r = clamp_color(c.r * k);
    o.g = clamp_color(c.g * k);
    o.b = clamp_color(c.b * k);
    return o;
}

/* --------- 雪 --------- */

int qlcg_pa_wants_snow_on(const PdDef *def, const char *target) {
    return def->snow && qlcg_pa_has_snow_target(def, target);
}

int qlcg_pa_has_snow_target(const PdDef *def, const char *target) {
    if (!(qlcg_pa_pnum(def, "snow", 0.0) > 0.01)) return 0;
    const char *list = pd_str(&def->params, "snowOn", "canopy");
    if (!list) return 0;
    size_t n = strlen(target);
    const char *p = list;
    while (*p) {
        const char *comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (len == n && strncmp(p, target, n) == 0) return 1;
        if (!comma) break;
        p = comma + 1;
    }
    return 0;
}

LpRgb qlcg_pa_snow_color(const PdDef *def) {
    return qlcg_pa_tone(def, "snow", 1.0);
}

void qlcg_pa_snow_cap(LpBuilder *b, const PdDef *def, const double center[3], double r, double y_scale) {
    double thickness = qlcg_pa_pnum(def, "snow", 0.18);
    LpRgb col = qlcg_pa_snow_color(def);
    LpRng rng;
    qlcg_lp_rng_seed(&rng, def->build_seed ^ 0x51ed270bu);
    double c[3] = { center[0], center[1] + r * 0.42 + thickness * 0.35, center[2] };
    LpOpts o = qlcg_lp_opts();
    o.floor_on = 0; o.jitter = 0.1; o.rand = &rng; o.mat = LP_MAT_SNOW;
    qlcg_lp_dome(b, c, r * 0.86, r * 0.5 * y_scale, r * 0.86, 5, col, &o);
}

/* --------- 数量推导 --------- */

int qlcg_pa_bloom_count_for(const PdDef *def, int requested, int fallback) {
    if (!def->bloom) return 0;
    return requested > fallback ? requested : fallback;
}

int qlcg_pa_fruit_count_for(const PdDef *def, int requested, int fallback) {
    if (!def->fruit) return 0;
    int base = requested > 0 ? requested : fallback;
    if (base <= 0) return 0;
    double scale = qlcg_pa_pnum(def, "fruitScale", 1.0);
    if (!isfinite(scale) || scale <= 0.0) scale = 1.0;
    int v = qlcg_pa_js_round((double)base * scale);
    return v < 1 ? 1 : v;
}

static int petal_count_of(const PdDef *def) {
    return qlcg_pa_js_round(qlcg_pa_clampd(qlcg_pa_pnum(def, "petals", 5.0), 2.0, 16.0));
}

static double petal_width_ratio(int petals) {
    return qlcg_pa_clampd(1.0 - (double)petals * 0.055, 0.24, 0.6);
}

/* --------- 花叶果积木 --------- */

void qlcg_pa_flower_at(LpBuilder *b, const PdDef *def, const double center[3], double radius, LpRng *rand) {
    unsigned first = b->plant_instance_count;
    int petals = petal_count_of(def);
    LpRgb col = qlcg_pa_tone(def, "bloom", 1.0);
    LpRgb core = qlcg_pa_tone(def, "pollen", 1.0);
    double w = radius * 2.5 * petal_width_ratio(petals);
    double phase = qlcg_lp_rng_next(rand) * TAU;
    for (int i = 0; i < petals; i++) {
        double a = phase + ((double)i / (double)petals) * TAU;
        double len = radius * (0.8 + qlcg_lp_rng_next(rand) * 0.25);
        double wid = w * (0.85 + qlcg_lp_rng_next(rand) * 0.3);
        double dep = (i % 2 == 0) ? 0.04 + qlcg_lp_rng_next(rand) * 0.1
                                  : 0.26 + qlcg_lp_rng_next(rand) * 0.16;
        double pitch = 0.3 + qlcg_lp_rng_next(rand) * 0.3;
        double pos[3] = { center[0], center[1] + radius * 0.14, center[2] };
        qlcg_part_leaf(b, petals > 8 ? LEAF_LANCE : LEAF_OBOVATE, 0, pos, a, len, wid,
                       sin(pitch) * len, 0, qlcg_pa_deepen(col, dep), LP_MAT_BLOOM);
    }
    double c2[3] = { center[0], center[1] + radius * 0.3, center[2] };
    qlcg_part_center(b, CENTER_DOME, c2, radius * .42, radius * .50, core, LP_MAT_BLOOM);
    qlcg_lp_flower_group(b, first);
}

void qlcg_pa_fruit_layout(LpBuilder *b, const PdDef *def, const double center[3],
                          double r, int count, LpRng *rand, double size,
                          int sockets, PaFruitBuilder draw) {
    double explicit_r = pd_num(&def->params, "fruitRadius", NAN);
    double fr = (!isnan(explicit_r) && explicit_r > 0.0) ? qlcg_pa_clampd(explicit_r, 0.02, 0.5)
                                                         : qlcg_pa_clampd(size, 0.035, 0.24);
    for (int i = 0; i < count; i++) {
        double t = ((double)i + 0.5) / (double)count;
        double a = (double)i * GOLDEN + (double)def->build_seed * 0.0013 + qlcg_lp_rng_next(rand) * 0.5;
        double rad = r * (0.8 + 0.35 * qlcg_lp_rng_next(rand)) * (0.9 + 0.2 * sqrt(t));
        double y = center[1] - (0.15 + qlcg_lp_rng_next(rand) * 0.6) * r * 0.5;
        double pos[3] = { center[0] + cos(a) * rad, y, center[2] + sin(a) * rad };
        if (sockets) qlcg_lp_socket(b, pos, LP_SOCKET_FRUIT);
        if (draw) draw(b, def, pos, fr, rand);
    }
}

void qlcg_pa_limb_to(LpBuilder *b, const double start[3], const double dir[3],
                    double length, double radius, LpRgb col, double out_end[3]) {
    double len = sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (len == 0.0) len = 1.0;
    double end[3];
    for (int i = 0; i < 3; ++i) end[i] = start[i] + dir[i] * length / len;
    qlcg_part_stem(b, STEM_HERB, 0, start, end, radius, .42, atan2(dir[2],dir[0]), col);
    if (out_end) memcpy(out_end, end, sizeof(end));
}

int qlcg_pa_tag_has(const PdDef *def, const char *tag) {
    for (int i = 0; i < def->tag_count; i++)
        if (def->tags[i] && strcmp(def->tags[i], tag) == 0) return 1;
    return 0;
}

int qlcg_pa_tolerance(const PdDef *def, const char *prefix, int fallback) {
    char tag[16];
    for (int i = 0; i < 4; i++) {
        snprintf(tag, sizeof(tag), "%s_%d", prefix, i);
        if (qlcg_pa_tag_has(def, tag)) return i;
    }
    return fallback;
}
