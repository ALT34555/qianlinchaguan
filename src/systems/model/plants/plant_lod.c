#include "plant_lod.h"
#include "systems/model/plants/items/plant_parts.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { ORGAN_DISCARDED, ORGAN_FULL, ORGAN_SIMPLIFIED };

typedef struct {
    double low[3], high[3], center[3], area;
    const LpPlantInstance *part;
    LpRgb stem_color;
    int first, triangles, parent, flower, next_petal;
    int material, kept, seen, sampled, reduced;
    unsigned instance, cling_sides;
    LpPlantOrgan kind;
} Organ;

typedef struct {
    int organ;
    double score;
} RankedOrgan;

static double point_delta2(const double a[3], const double b[3]) {
    double d[3] = {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
    return d[0]*d[0] + d[1]*d[1] + d[2]*d[2];
}

static double triangle_area(const double a[3], const double b[3], const double c[3]) {
    double u[3] = {b[0]-a[0], b[1]-a[1], b[2]-a[2]};
    double v[3] = {c[0]-a[0], c[1]-a[1], c[2]-a[2]};
    double x = u[1]*v[2] - u[2]*v[1];
    double y = u[2]*v[0] - u[0]*v[2];
    double z = u[0]*v[1] - u[1]*v[0];
    return sqrt(x*x + y*y + z*z)*.5;
}

static const double *attachment(const Organ *o) {
    return o->part ? o->part->ports[0] : o->center;
}

static int support(const Organ *o) {
    return o->kind == LP_ORGAN_STEM ||
           (o->kind == LP_ORGAN_ROOT && o->material == LP_MAT_SOLID);
}

static void include_face(Organ *o, const LpFace *face) {
    for (int i = 0; i < face->n; ++i)
        for (int k = 0; k < 3; ++k) {
            double value = face->pos[i*3+k];
            if (value < o->low[k]) o->low[k] = value;
            if (value > o->high[k]) o->high[k] = value;
        }
    for (int i = 2; i < face->n; ++i)
        o->area += triangle_area(face->pos, face->pos + 3*(i-1), face->pos + 3*i);
    o->triangles += face->n - 2;
}

static LpPlantOrgan face_kind(const LpFace *f) {
    if (f->plant_organ != LP_ORGAN_NONE) return f->plant_organ;
    if (f->mat == LP_MAT_FRUIT) return LP_ORGAN_FRUIT;
    if (f->mat == LP_MAT_BLOOM) return LP_ORGAN_PETAL;
    if (f->mat == LP_MAT_SNOW || f->wind == LP_WIND_CROWN) return LP_ORGAN_CROWN;
    if (f->wind == LP_WIND_BARK) return LP_ORGAN_STEM;
    if (f->wind == LP_WIND_LEAF) return LP_ORGAN_LEAF;
    return LP_ORGAN_NONE;
}

static int touching_faces(const LpFace *a, const LpFace *b) {
    if (a->mat != b->mat || a->wind != b->wind || a->plant_instance || b->plant_instance)
        return 0;
    for (int i = 0; i < a->n; ++i)
        for (int j = 0; j < b->n; ++j)
            if (point_delta2(a->pos + 3*i, b->pos + 3*j) < 1e-16)
                return 1;
    return 0;
}

static int read_organs(const LpBuilder *b, Organ organs[], int face_organ[],
                       int instance_organ[], int budget) {
    int count = 0, raw_start = 0;
    for (int i = 0; i < b->count; ++i) {
        const LpFace *face = &b->faces[i];
        unsigned instance = face->plant_instance;
        int index = instance ? instance_organ[instance-1] : -1;
        if (!instance && i > 0 && !b->faces[i-1].plant_instance) {
            int raw = face_organ[i-1];
            if (organs[raw].triangles < 50)
                for (int j = i-1; j >= raw_start; --j)
                    if (touching_faces(face, &b->faces[j])) {
                        index = raw;
                        break;
                    }
        }
        if (index < 0) {
            index = count++;
            Organ *o = &organs[index];
            o->first = i;
            o->instance = instance;
            o->kind = face_kind(face);
            o->material = face->mat;
            o->parent = o->flower = o->next_petal = -1;
            memcpy(o->low, face->pos, sizeof(o->low));
            memcpy(o->high, face->pos, sizeof(o->high));
            if (instance) {
                instance_organ[instance-1] = index;
                o->part = &b->plant_instances[instance-1];
            } else {
                raw_start = i;
            }
        }
        include_face(&organs[index], face);
        face_organ[i] = index;
    }
    for (int i = 0; i < count; ++i) {
        Organ *o = &organs[i];
        for (int axis = 0; axis < 3; ++axis)
            o->center[axis] = (o->high[axis] + o->low[axis])*.5;
        if (o->kind != LP_ORGAN_STEM || o->material != LP_MAT_SOLID ||
            !o->part || o->part->port_count != 2 || o->triangles <= STEM_LOD_TRIANGLES)
            continue;
        o->reduced = budget <= 80 && o->part->radius <= .012
                   ? PETIOLE_LOD_TRIANGLES : STEM_LOD_TRIANGLES;
        const LpFace *face = &b->faces[o->first];
        double shade = qlcg_lp_shade_of(face->nrm[0], face->nrm[1], face->nrm[2]);
        o->stem_color = qlcg_lp_wind_color(qlcg_lp_rgb(face->col[0]/shade, face->col[1]/shade,
                                                     face->col[2]/shade), face->wind);
    }
    return count;
}

static double along_member(const double point[3], const double start[3], const double end[3],
                            int exclude_start) {
    double length2 = point_delta2(start, end);
    if (length2 <= 1e-14) return HUGE_VAL;
    double t = 0;
    for (int k = 0; k < 3; ++k)
        t += (point[k]-start[k])*(end[k]-start[k])/length2;
    if (exclude_start && t < .06) return HUGE_VAL;
    double on[3];
    for (int k = 0; k < 3; ++k)
        on[k] = start[k] + (end[k]-start[k])*fmax(0, fmin(1, t));
    return point_delta2(point, on);
}

static double support_distance(const Organ *o, const double point[3], int stem) {
    if (!o->part) {
        if (point_delta2(point, o->center) < 1e-16) return HUGE_VAL;
        double distance2 = 0;
        for (int k = 0; k < 3; ++k) {
            double d = fmax(o->low[k]-point[k], point[k]-o->high[k]);
            if (d > 0) distance2 += d*d;
        }
        return distance2;
    }
    const LpPlantInstance *part = o->part;
    if (part->port_count < 2) return point_delta2(point, part->ports[0]);
    double best = along_member(point, part->ports[0], part->ports[1], stem);
    for (unsigned i = 2; i < part->port_count; ++i)
        best = fmin(best, along_member(point, part->ports[1], part->ports[i], 0));
    return best;
}

static int creates_cycle(const Organ organs[], int candidate, int child) {
    for (int p = candidate; p >= 0; p = organs[p].parent)
        if (p == child) return 1;
    return 0;
}

static int snow_support(const Organ organs[], int count, int index, double size) {
    const Organ *snow = &organs[index];
    int candidate = -1;
    double best = size*size*.0676;
    for (int i = 0; i < count; ++i) {
        const Organ *o = &organs[i];
        if (o->material != LP_MAT_SOLID || (o->kind != LP_ORGAN_CROWN && o->kind != LP_ORGAN_LEAF))
            continue;
        if (o->low[1] > snow->high[1] + size*.025) continue;
        double d2 = point_delta2(snow->center, o->center);
        if (d2 > best) continue;
        best = d2;
        candidate = i;
    }
    return candidate;
}

static void find_supports(Organ organs[], int count, double size) {
    double ground = size*.013 + 1e-5;
    for (int i = 0; i < count; ++i) {
        Organ *o = &organs[i];
        const double *at = attachment(o);
        int stem = support(o);
        if (o->kind == LP_ORGAN_ROOT || fabs(at[1]) <= ground) continue;
        if (o->material == LP_MAT_SNOW) {
            o->parent = snow_support(organs, count, i, size);
            if (o->parent >= 0) continue;
        }
        double reach = 0;
        if (o->part && (o->kind == LP_ORGAN_FRUIT || o->kind == LP_ORGAN_CROWN))
            reach = fmin(o->part->radius*.67, size*.11);
        double best = HUGE_VAL;
        for (int j = 0; j < count; ++j) {
            const Organ *candidate = &organs[j];
            if (j == i || !support(candidate)) continue;
            double radius = candidate->part ? candidate->part->radius : 0;
            double slack = ground + radius*.95 + reach;
            double d = support_distance(candidate, at, stem);
            if (d > slack*slack || d >= best || creates_cycle(organs, j, i)) continue;
            best = d;
            o->parent = j;
        }
    }

    /* 羽叶面板接点匹配叶脉端口 */
    double joint2 = size*size*1e-12 + 1e-16;
    for (int i = 0; i < count; ++i) {
        Organ *child = &organs[i];
        if (child->kind != LP_ORGAN_LEAF || !child->part) continue;
        for (int j = 0; j < i; ++j) {
            const Organ *panel = &organs[j];
            if (panel->kind != LP_ORGAN_LEAF || !panel->part || panel->part->port_count != 3) continue;
            const double *at = attachment(child);
            if (point_delta2(at, panel->part->ports[1]) > joint2 &&
                point_delta2(at, panel->part->ports[2]) > joint2) continue;
            child->parent = j;
            break;
        }
    }
}

static unsigned flower_id(const Organ *o) {
    return o->part ? o->part->flower : 0;
}

static int flower_member(const Organ *o) {
    return o->kind == LP_ORGAN_PETAL || o->kind == LP_ORGAN_CENTER ||
           (o->kind == LP_ORGAN_STEM && flower_id(o));
}

static int same_flower(const Organ *head, const Organ *member, double size) {
    unsigned a = flower_id(head), b = flower_id(member);
    if (a || b) return a && a == b;
    const double *p = attachment(head), *q = attachment(member);
    double radius = head->part ? head->part->radius : sqrt(head->area);
    double tolerance = fmax(size*.008 + 1e-6, radius*.08);
    return hypot(p[0]-q[0], p[2]-q[2]) <= tolerance &&
           fabs(p[1]-q[1]) <= fmax(tolerance, radius*.29);
}

static void link_flower(Organ organs[], int count, int head, double size) {
    Organ *o = &organs[head];
    o->flower = head;
    int last = head;
    for (int j = 0; j < count; ++j) {
        Organ *member = &organs[j];
        if (member->flower >= 0 || !flower_member(member)) continue;
        int shared_axis = !flower_id(o) && !flower_id(member) &&
                          o->kind == LP_ORGAN_CENTER && member->kind == LP_ORGAN_CENTER &&
                          o->material == LP_MAT_BLOOM && member->material == LP_MAT_BLOOM &&
                          o->parent >= 0 && o->parent == member->parent;
        if (!shared_axis && !same_flower(o, member, size)) continue;
        member->flower = head;
        organs[last].next_petal = j;
        last = j;
    }
    int support = o->parent;
    if (support < 0)
        for (int j = o->next_petal; j >= 0 && support < 0; j = organs[j].next_petal)
            support = organs[j].parent;
    if (support >= 0)
        for (int j = head; j >= 0; j = organs[j].next_petal)
            if (organs[j].parent < 0 && !creates_cycle(organs, support, j))
                organs[j].parent = support;
}

static void link_flowers(Organ organs[], int count, double size) {
    /* 优先匹配花瓣锚点，再补无瓣花序 */
    for (int i = 0; i < count; ++i)
        if (organs[i].kind == LP_ORGAN_PETAL && organs[i].flower < 0)
            link_flower(organs, count, i, size);
    for (int i = 0; i < count; ++i)
        if (organs[i].material == LP_MAT_BLOOM && organs[i].flower < 0)
            link_flower(organs, count, i, size);
}

static int compare_ranks(const void *a, const void *b) {
    const RankedOrgan *left = a, *right = b;
    if (left->score > right->score) return -1;
    if (left->score < right->score) return 1;
    return (left->organ > right->organ) - (left->organ < right->organ);
}

static void rank_organs(const LpBuilder *b, const Organ organs[], RankedOrgan ranks[],
                         int count, double size) {
    static const double type_weight[] = {1.05, 1.16, 1.04, 1.39, 1.04, 1.18, 1.31, 1.48};
    double maximum[LP_ORGAN_COUNT] = {0}, total_area = 0;
    for (int i = 0; i < count; ++i) {
        const Organ *o = &organs[i];
        maximum[o->kind] = fmax(maximum[o->kind], o->area);
        total_area += o->area;
    }
    double vicinity2 = size*size*.038;
    for (int i = 0; i < count; ++i) {
        const Organ *o = &organs[i];
        double diversity = 1;
        for (int j = 0; j < count; ++j) {
            if (organs[j].kind != o->kind || j == i || organs[j].area < o->area ||
                (organs[j].area == o->area && j > i))
                continue;
            double d2 = point_delta2(o->center, organs[j].center);
            if (d2 < vicinity2) diversity += 1 - d2/vicinity2;
        }
        double own = sqrt(o->area / fmax(maximum[o->kind], 1e-14));
        double comparable = sqrt(o->area / fmax(total_area, 1e-14));
        double score = type_weight[o->kind]*(.78*own + .75*comparable)/sqrt(diversity);
        if (support(o) && fabs(attachment(o)[1]) < size*.013 && o->area >= maximum[o->kind]*.70)
            score += .72;
        if (o->material == LP_MAT_SNOW) score *= .48;
        if (o->kind == LP_ORGAN_FRUIT || o->kind == LP_ORGAN_CENTER) {
            for (int j = 0; j < b->socket_count; ++j) {
                int kind = b->sockets[j].kind;
                if (kind == LP_SOCKET_SNOW_CANOPY || kind == LP_SOCKET_SNOW_SURFACE ||
                    kind == LP_SOCKET_SNOW_GROUND || kind == LP_SOCKET_CLING)
                    continue;
                if (point_delta2(attachment(o), b->sockets[j].translation) < vicinity2*.25) {
                    score += .26;
                    break;
                }
            }
        }
        ranks[i] = (RankedOrgan){i, score};
    }
    qsort(ranks, (size_t)count, sizeof(*ranks), compare_ranks);
}

typedef struct {
    int *path;
    int stamp, count, full, reduced;
} Selection;

static void include_part(Organ organs[], Selection *selection, int member) {
    for (int p = member; p >= 0 && !organs[p].kept && organs[p].seen != selection->stamp; p = organs[p].parent) {
        Organ *o = &organs[p];
        o->seen = selection->stamp;
        selection->path[selection->count++] = p;
        selection->full += o->triangles;
        selection->reduced += o->reduced ? o->reduced : o->triangles;
    }
}

static int commit_selection(Organ organs[], int organ_count, const Selection *selection,
                            int *remaining, int limit, int refine_supports) {
    int full = selection->full, reduced = selection->reduced;
    if (reduced > limit) return 0;
    if (reduced > *remaining && refine_supports) {
        int spare = 0;
        for (int i = 0; i < organ_count; ++i)
            if (organs[i].kept == ORGAN_FULL && organs[i].reduced)
                spare += organs[i].triangles - organs[i].reduced;
        if (reduced <= *remaining + spare)
            for (int i = organ_count-1; i >= 0 && reduced > *remaining; --i) {
                Organ *o = &organs[i];
                if (o->kept != ORGAN_FULL || !o->reduced) continue;
                *remaining += o->triangles - o->reduced;
                o->kept = ORGAN_SIMPLIFIED;
            }
    }
    if (reduced > *remaining) return 0;
    int available = *remaining < limit ? *remaining : limit;
    for (int i = 0; i < selection->count; ++i) {
        Organ *o = &organs[selection->path[i]];
        if (full > available && o->reduced) {
            full -= o->triangles - o->reduced;
            o->kept = ORGAN_SIMPLIFIED;
        } else {
            o->kept = ORGAN_FULL;
        }
    }
    *remaining -= full;
    return 1;
}


static int keep_bundle(Organ organs[], int count, int index, int *path, int stamp,
                       int *remaining, int refine_supports) {
    Selection selection = {path, stamp, 0, 0, 0};
    include_part(organs, &selection, index);
    return commit_selection(organs, count, &selection, remaining, INT_MAX, refine_supports);
}

static double petal_azimuth(const Organ *o, const double origin[3]) {
    return atan2(o->center[2]-origin[2], o->center[0]-origin[0]);
}

static void include_spaced_petals(Organ organs[], Selection *selection, int head, int count) {
    const double tau = 6.2831853071795864769;
    const double *origin = attachment(&organs[head]);
    double yaw = petal_azimuth(&organs[head], origin);
    for (int i = 0; i < count; ++i) {
        double angle = yaw + tau*i/count;
        double best = HUGE_VAL;
        int selected = -1;
        for (int j = head; j >= 0; j = organs[j].next_petal) {
            const Organ *o = &organs[j];
            if (o->kind != LP_ORGAN_PETAL || o->sampled == selection->stamp) continue;
            double azimuth = petal_azimuth(o, origin);
            /* 同方位多层重叠时优先外轮花瓣 */
            double reach = hypot(o->center[0]-origin[0], o->center[2]-origin[2]);
            double score = fabs(remainder(azimuth-angle, tau)) + .018/(.018 + reach);
            if (score < best) {
                best = score;
                selected = j;
            }
        }
        if (selected >= 0) {
            organs[selected].sampled = selection->stamp;
            include_part(organs, selection, selected);
        }
    }
}

static int keep_flower(Organ organs[], int count, int head, int leaf, int path[], int *stamp,
                       int *remaining, int limit) {
    Selection whole = {path, ++*stamp, 0, 0, 0};
    int petals = 0, core = -1;
    include_part(organs, &whole, leaf);
    for (int i = head; i >= 0; i = organs[i].next_petal) {
        include_part(organs, &whole, i);
        if (organs[i].kind == LP_ORGAN_PETAL) petals++;
        if (organs[i].kind == LP_ORGAN_CENTER &&
            (core < 0 || organs[i].area > organs[core].area))
            core = i;
    }
    if (commit_selection(organs, count, &whole, remaining, limit, 1)) return 1;
    int minimum = petals < 3 ? petals : 3;
    for (int keep = petals-1; keep >= minimum; --keep) {
        Selection subset = {path, ++*stamp, 0, 0, 0};
        include_part(organs, &subset, leaf);
        include_part(organs, &subset, core);
        include_spaced_petals(organs, &subset, head, keep);
        if (commit_selection(organs, count, &subset, remaining, limit, 1)) return 1;
    }
    return 0;
}

static int primary_leaf(const Organ organs[], int count) {
    int leaf = -1, cup = -1;
    double best = 0, best_cup = 0;
    for (int i = 0; i < count; ++i) {
        const Organ *o = &organs[i];
        if (o->kind != LP_ORGAN_LEAF || o->material != LP_MAT_SOLID) continue;
        if (o->area > best) {
            best = o->area;
            leaf = i;
        }
        const double *at = attachment(o);
        /* 保留定义轮廓的竖立辐射叶 */
        double dx = o->high[0]-o->low[0], dz = o->high[2]-o->low[2];
        if (o->triangles > 12 && fabs(at[0]-o->center[0]) < dx*.22 &&
            fabs(at[2]-o->center[2]) < dz*.22 && o->area > best_cup) {
            best_cup = o->area;
            cup = i;
        }
    }
    return best_cup > best*.095 ? cup : leaf;
}

static void keep_main_flower(Organ organs[], const RankedOrgan ranks[], int count,
                             int path[], int *stamp, int *remaining) {
    double main_fruit = 0;
    for (int i = 0; i < count; ++i)
        if (organs[i].material == LP_MAT_FRUIT)
            main_fruit = fmax(main_fruit, organs[i].area);
    int leaf = primary_leaf(organs, count);
    int share = *remaining*3/5;
    for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; i < count; ++i) {
            int head = ranks[i].organ;
            if (organs[head].flower != head) continue;
            double bloom_area = 0;
            for (int j = head; j >= 0; j = organs[j].next_petal)
                if (organs[j].material == LP_MAT_BLOOM) bloom_area += organs[j].area;
            if (main_fruit > 1.4*bloom_area) continue;
            int companion = pass < 2 ? leaf : -1;
            int limit = pass == 0 && share >= 54 ? share : *remaining;
            if (keep_flower(organs, count, head, companion, path, stamp, remaining, limit)) return;
        }
    }
}

static void keep_cling_surfaces(const LpBuilder *b, Organ organs[], const int face_organ[],
                                int count, int path[], int *stamp, int *remaining) {
    if (!(b->cling_height > 0)) return;
    for (int i = 0; i < b->count; ++i) {
        const LpFace *f = &b->faces[i];
        if (f->mat != LP_MAT_SOLID || f->n < 3) continue;
        /* 半空间与正高度判定对齐构建器 */
        double y = f->pos[1] + f->pos[4] + f->pos[7];
        double side = f->pos[0] + f->pos[3] + f->pos[6] + .43*(f->pos[2] + f->pos[5] + f->pos[8]);
        if (y > 0) organs[face_organ[i]].cling_sides |= side < 0 ? 2u : 1u;
    }
    unsigned needed = 3u;
    while (needed) {
        int best = -1;
        double best_score = HUGE_VAL;
        for (int i = 0; i < count; ++i) {
            const Organ *o = &organs[i];
            unsigned provided = o->cling_sides & needed;
            if (!provided) continue;
            int cost = o->triangles;
            for (int j = o->parent; j >= 0 && !organs[j].kept; j = organs[j].parent)
                cost += organs[j].reduced ? organs[j].reduced : organs[j].triangles;
            if (cost > *remaining / 2) continue;
            int wood = b->faces[o->first].wind == LP_WIND_BARK;
            double score = cost * (provided == 3u ? .58 : 1.0) + (wood ? 0 : 22);
            if (score >= best_score) continue;
            best = i;
            best_score = score;
        }
        if (best < 0) return;
        /* 保留原始采样表面，不做简模重网格 */
        organs[best].reduced = 0;
        if (!keep_bundle(organs, count, best, path, ++*stamp, remaining, 0)) return;
        needed &= ~organs[best].cling_sides;
    }
}

static void keep_harvest_fruit(const LpBuilder *b, Organ organs[], const RankedOrgan ranks[],
                               int count, int path[], int *stamp, int *remaining, double size) {
    for (int i = 0; i < count; ++i) {
        int organ = ranks[i].organ;
        const Organ *o = &organs[organ];
        if (o->kind != LP_ORGAN_FRUIT || o->material != LP_MAT_FRUIT) continue;
        double radius = o->part ? o->part->radius : sqrt(o->area);
        double reach = size*.012 + radius*.64;
        for (int j = 0; j < b->socket_count; ++j) {
            const LpSocket *socket = &b->sockets[j];
            if (socket->kind != LP_SOCKET_FRUIT && socket->kind != LP_SOCKET_FRUIT_CROP &&
                socket->kind != LP_SOCKET_FRUIT_FIBER) continue;
            if (point_delta2(attachment(o), socket->translation) > reach*reach) continue;
            if (keep_bundle(organs, count, organ, path, ++*stamp, remaining, 1)) return;
        }
    }
}

static int extremal_stem(const Organ organs[], int count, double threshold, int downward) {
    int selected = -1;
    for (int i = 0; i < count; ++i) {
        const Organ *o = &organs[i];
        if (o->kind != LP_ORGAN_STEM || !o->part || o->part->port_count < 2)
            continue;
        for (unsigned j = 1; j < o->part->port_count; ++j) {
            double height = o->part->ports[j][1]*(downward ? -1 : 1);
            if (height > threshold) {
                threshold = height;
                selected = i;
            }
        }
    }
    return selected;
}

static void keep_extreme(Organ organs[], int selected, int original_budget, int *remaining) {
    if (selected < 0) return;
    int full = 0, reduced = 0;
    for (int i = selected; i >= 0 && !organs[i].kept; i = organs[i].parent) {
        const Organ *o = &organs[i];
        full += o->triangles;
        reduced += o->reduced ? o->reduced : o->triangles;
    }
    if (reduced > *remaining) return;
    /* 长支撑杆让渡三角预算至末端器官 */
    int use_reduced = full > *remaining || full > original_budget*.27;
    for (int i = selected; i >= 0 && !organs[i].kept; i = organs[i].parent) {
        Organ *o = &organs[i];
        o->kept = use_reduced && o->reduced ? ORGAN_SIMPLIFIED : ORGAN_FULL;
    }
    *remaining -= use_reduced ? reduced : full;
}

static void trim_prefix(LpBuilder *b, int budget) {
    int kept = 0;
    while (kept < b->count) {
        int next = kept;
        unsigned instance = b->faces[kept].plant_instance;
        int cost = 0;
        do {
            cost += b->faces[next++].n - 2;
        } while (instance && next < b->count && b->faces[next].plant_instance == instance);
        if (cost > budget) break;
        kept = next;
        budget -= cost;
    }
    for (int i = kept; i < b->count; ++i) free(b->faces[i].pos);
    b->count = kept;
}

void qlcg_plant_fit_budget(LpBuilder *b, int budget) {
    int triangles = 0;
    for (int i = 0; i < b->count; ++i) triangles += b->faces[i].n - 2;
    if (triangles <= budget) return;
    if (budget <= 0) {
        trim_prefix(b, 0);
        return;
    }

    size_t faces = (size_t)b->count;
    Organ *organs = calloc(faces, sizeof(*organs));
    RankedOrgan *ranks = malloc(faces*sizeof(*ranks));
    int *mapping = malloc((faces*2 + b->plant_instance_count)*sizeof(*mapping));
    if (!organs || !ranks || !mapping) {
        free(organs);
        free(ranks);
        free(mapping);
        trim_prefix(b, budget);
        return;
    }
    int *face_organ = mapping, *path = mapping + faces, *instance_organ = mapping + 2*faces;
    for (unsigned i = 0; i < b->plant_instance_count; ++i) instance_organ[i] = -1;
    int count = read_organs(b, organs, face_organ, instance_organ, budget);
    double low[3], high[3];
    memcpy(low, organs[0].low, sizeof(low));
    memcpy(high, organs[0].high, sizeof(high));
    for (int i = 1; i < count; ++i)
        for (int k = 0; k < 3; ++k) {
            low[k] = fmin(low[k], organs[i].low[k]);
            high[k] = fmax(high[k], organs[i].high[k]);
        }
    double size = fmax(.01, sqrt(point_delta2(low, high)));
    find_supports(organs, count, size);
    link_flowers(organs, count, size);
    rank_organs(b, organs, ranks, count, size);
    int remaining = budget, stamp = 0;
    keep_cling_surfaces(b, organs, face_organ, count, path, &stamp, &remaining);
    keep_harvest_fruit(b, organs, ranks, count, path, &stamp, &remaining, size);
    keep_main_flower(organs, ranks, count, path, &stamp, &remaining);
    /* 保留最远端主茎以维持株高跨度 */
    int top = extremal_stem(organs, count, fmax(size*.32, high[1]-size*.14), 0);
    int bottom = extremal_stem(organs, count, fmax(size*.22, -low[1]-size*.13), 1);
    keep_extreme(organs, bottom, budget, &remaining);
    keep_extreme(organs, top, budget, &remaining);
    for (int i = 0; i < count; ++i) {
        int organ = ranks[i].organ;
        if (organs[organ].flower >= 0 && organs[organ].flower != organ) continue;
        int refine = organs[organ].kind == LP_ORGAN_FRUIT || organs[organ].kind == LP_ORGAN_CENTER ||
                     (organs[organ].kind == LP_ORGAN_CROWN && organs[organ].material == LP_MAT_SOLID) ||
                     (organs[organ].kind == LP_ORGAN_LEAF && ranks[i].score > .86);
        if (organs[organ].flower == organ)
            keep_flower(organs, count, organ, -1, path, &stamp, &remaining, remaining);
        else
            keep_bundle(organs, count, organ, path, ++stamp, &remaining, refine);
    }
    int kept = 0;
    for (int i = 0; i < b->count; ++i) {
        if (organs[face_organ[i]].kept == ORGAN_FULL) b->faces[kept++] = b->faces[i];
        else free(b->faces[i].pos);
    }
    b->count = kept;
    for (int i = 0; i < count; ++i)
        if (organs[i].kept == ORGAN_SIMPLIFIED)
            qlcg_part_stem_lod(b, organs[i].instance, organs[i].reduced, organs[i].stem_color);
    free(mapping);
    free(ranks);
    free(organs);
}
