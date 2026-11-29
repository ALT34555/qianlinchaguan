/* 初始政体树与派生归属 */
#include "world_polity.h"
#include "world_internal.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int64_t distance2;
    uint8_t a,b,local;
    int8_t contact;
} PolityEdge;

typedef struct QlcgPolityGraph {
    int count;
    double regional_span;
    bool centers[MAX_FACTIONS];
    uint16_t by_pair[128*127/2];
    PolityEdge edges[];
} PolityGraph;

typedef struct {
    int parent[MAX_FACTIONS],children[MAX_FACTIONS],height[MAX_FACTIONS];
    bool reserved[MAX_FACTIONS];
} PolityTree;

bool qlcg_polity_stronger(const MacroWorld *w,int a,int b) {
    const TerritoryFaction *f=w->factions+a,*g=w->factions+b;
    if (f->era!=g->era) return f->era>g->era;
    if (w->civ_sites[a].score!=w->civ_sites[b].score) return w->civ_sites[a].score>w->civ_sites[b].score;
    if (f->cx!=g->cx) return f->cx<g->cx;
    if (f->cz!=g->cz) return f->cz<g->cz;
    return strcmp(f->uid,g->uid)<0;
}

static int cmp_edge(const void *left,const void *right) {
    const PolityEdge *a=left,*b=right;
    if (a->local!=b->local) return b->local-a->local;
    if (a->distance2!=b->distance2) return a->distance2<b->distance2?-1:1;
    return a->a!=b->a?a->a-b->a:a->b-b->b;
}

static int delta_x(const MacroWorld *w,int dx) {
    if (!qlcg_world_flat(w) && abs(dx)>w->equator_chunks/2)
        dx+=dx>0?-w->equator_chunks:w->equator_chunks;
    return dx;
}

int64_t qlcg_polity_distance(const MacroWorld *w,int a,int b) {
    int64_t dx=delta_x(w,w->factions[a].cx-w->factions[b].cx);
    int64_t dz=w->factions[a].cz-w->factions[b].cz;
    return dx*dx+dz*dz;
}

static int pair_slot(int a,int b) {
    int high=a>b?a:b,low=a>b?b:a;
    return high*(high-1)/2+low;
}

static PolityGraph *geography(const MacroWorld *w,int n) {
    size_t pairs=(size_t)n*(n-1)/2;
    PolityGraph *g=calloc(1,sizeof(*g)+pairs*sizeof(PolityEdge));
    if (!g) return NULL;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || f->is_player) continue;
        int group=w->civ_sites[i].group;
        g->centers[i]=true;
        for (int j=0;j<i;j++) {
            const TerritoryFaction *p=w->factions+j;
            if (!p->active || p->is_player) continue;
            int64_t dx=delta_x(w,f->cx-p->cx),dz=f->cz-p->cz;
            int64_t d=dx*dx+dz*dz;
            bool local=w->civ_sites[j].group==group;
            if (local) {
                int weaker=qlcg_polity_stronger(w,i,j)?j:i;
                g->centers[weaker]=false;
            }
            g->edges[g->count++]=(PolityEdge){d,(uint8_t)j,(uint8_t)i,(uint8_t)local,-1};
        }
    }
    qsort(g->edges,g->count,sizeof(*g->edges),cmp_edge);
    bool seen[MAX_FACTIONS]={0};
    double lengths[MAX_FACTIONS];
    int used=0;
    for (int k=0;k<g->count;k++) {
        PolityEdge *e=g->edges+k;
        g->by_pair[pair_slot(e->a,e->b)]=(uint16_t)k;
        if (e->local || !g->centers[e->a] || !g->centers[e->b]) continue;
        int ends[2]={e->a,e->b};
        for (int j=0;j<2;j++) if (!seen[ends[j]]) {
            seen[ends[j]]=true;
            lengths[used++]=sqrt((double)e->distance2);
        }
    }
    g->regional_span=used?fmax(625.,lengths[used/2]):625.;
    return g;
}

static bool preferred_root(const MacroWorld *w,const PolityGraph *g,const int64_t *near,int a,int b) {
    if (b<0) return true;
    if (g->centers[a]!=g->centers[b]) return g->centers[a];
    if (w->factions[a].era!=w->factions[b].era) return w->factions[a].era>w->factions[b].era;
    if (near[a]!=near[b]) return near[a]>near[b];
    return qlcg_polity_stronger(w,a,b);
}

static void reserve_roots(const MacroWorld *w,const PolityGraph *g,PolityTree *tree,int target) {
    int fixed=0;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || f->is_player || f->era!=QLCG_CIV_PRIMITIVE) continue;
        uint32_t key=w->opt.seed^(0x9e3779b9u*w->civ_sites[i].group)^0x66726565u;
        if (qlcg_hash_u32(key)&1u) {tree->reserved[i]=true;fixed++;}
    }
    int wanted=target-fixed;
    if (wanted<1) wanted=1;
    int64_t near[MAX_FACTIONS];
    for (int i=0;i<w->faction_count;i++) near[i]=INT64_MAX;
    for (int k=0;k<wanted;k++) {
        int best=-1;
        for (int i=0;i<w->faction_count;i++) {
            const TerritoryFaction *f=w->factions+i;
            if (!f->active || f->is_player || tree->reserved[i] || f->era<=QLCG_CIV_PRIMITIVE) continue;
            if (preferred_root(w,g,near,i,best)) best=i;
        }
        if (best<0) break;
        tree->reserved[best]=true;
        for (int i=0;i<w->faction_count;i++) {
            if (tree->reserved[i] || !w->factions[i].active || w->factions[i].is_player) continue;
            const PolityEdge *edge=g->edges+g->by_pair[pair_slot(i,best)];
            if (edge->distance2<near[i]) near[i]=edge->distance2;
        }
    }
}

bool qlcg_polity_contact(const MacroWorld *w,int first,int second,int64_t distance2) {
    const TerritoryFaction *a=w->factions+first,*b=w->factions+second;
    if (a->flag_cell==b->flag_cell) return true;
    double side=w->opt.chunks_per_cell,length=sqrt((double)distance2);
    int steps=qlcg_clampi((int)ceil(length/(side*.5)),1,128);
    double dx=delta_x(w,b->cx-a->cx),dz=b->cz-a->cz,water_run=0;
    for (int i=1;i<steps;i++) {
        double t=(double)i/steps;
        int cell=qlcg_world_cell_at_wxz(w,(float)((a->cx+.5+t*dx)*CHUNK_SIZE),
                                          (float)((a->cz+.5+t*dz)*CHUNK_SIZE));
        int water=w->water[cell];
        water_run=water==1 || water==2?water_run+length/steps:0;
        if (water_run>side*1.5) return false;
    }
    return true;
}

static bool can_attach(const MacroWorld *w,const PolityTree *t,int child,int parent,int limit) {
    if (t->parent[child]>=0 || t->reserved[child] || t->children[parent]>=4) return false;
    if (w->factions[parent].era<=QLCG_CIV_PRIMITIVE || w->factions[parent].era<w->factions[child].era) return false;
    int depth=1;
    for (int i=parent;i>=0;i=t->parent[i],depth++) {
        if (i==child || depth+1+t->height[child]>limit) return false;
    }
    return true;
}

static void join(PolityTree *t,int child,int parent) {
    t->parent[child]=parent;
    t->children[parent]++;
    int h=t->height[child]+1;
    for (int i=parent;i>=0 && t->height[i]<h;i=t->parent[i],h++) t->height[i]=h;
}

static int uid_slot(const uint16_t *slots,const TerritoryFaction *f,const char *uid) {
    unsigned mask=2*MAX_FACTIONS-1,slot=qlcg_hash_str(uid)&mask;
    while (slots[slot] && strcmp(f[slots[slot]-1].uid,uid)) slot=(slot+1)&mask;
    return (int)slot;
}

bool qlcg_polity_derive(TerritoryFaction *f,int count) {
    if (count<0 || count>MAX_FACTIONS) return false;
    uint16_t slots[2*MAX_FACTIONS]={0};
    int parents[MAX_FACTIONS];
    for (int i=0;i<count;i++) {
        parents[i]=-1;f[i].polity_parent=-1;
        if (!f[i].active) continue;
        if (!f[i].uid[0]) return false;
        int at=uid_slot(slots,f,f[i].uid);
        if (slots[at]) return false;
        slots[at]=(uint16_t)(i+1);
        f[i].direct_children=0;f[i].subtree_size=1;
    }
    for (int i=0;i<count;i++) {
        if (!f[i].active || !f[i].parent_uid[0]) continue;
        int parent=slots[uid_slot(slots,f,f[i].parent_uid)]-1;
        if (parent<0 || ++f[parent].direct_children>4) return false;
        parents[i]=parent;f[i].polity_parent=(int16_t)parent;
    }
    for (int i=0;i<count;i++) {
        if (!f[i].active) continue;
        int root=i,depth=0;
        while (parents[root]>=0) {
            if (++depth>=QLCG_POLITY_DEPTH_MAX) return false;
            root=parents[root];f[root].subtree_size++;
        }
        f[i].depth=(uint8_t)depth;f[i].polity_root=(uint16_t)root;
        memcpy(f[i].polity_uid,f[root].uid,sizeof(f[i].polity_uid));
    }
    return true;
}

void qlcg_polity_summary(MacroWorld *w) {
    int top[3]={0};
    w->civ_generation.polity_roots=0;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!f->active || f->is_player || f->parent_uid[0]) continue;
        w->civ_generation.polity_roots++;
        int size=f->subtree_size;
        for (int j=0;j<3;j++) if (size>top[j]) {
            int previous=top[j];top[j]=size;size=previous;
        }
    }
    w->civ_generation.largest_polity=top[0];
    w->civ_generation.top_three_flags=top[0]+top[1]+top[2];
}

bool qlcg_polity_generate(MacroWorld *w,int layers) {
    if (w->opt.initial_civ_limit<=QLCG_CIV_USE_HABITABILITY || w->faction_count>128)
        return qlcg_polity_density(w,layers);
    int n=0;
    for (int i=0;i<w->faction_count;i++) if (w->factions[i].active && !w->factions[i].is_player) n++;
    layers=qlcg_clampi(layers,1,QLCG_POLITY_DEPTH_MAX);
    int minimum=w->civ_generation.required_roots;
    if (minimum<1 && n) minimum=1;
    int target=qlcg_clampi((int)lround(n/pow(1.8,layers-1)),minimum<n?minimum:n,n);
    PolityTree tree={0};
    for (int i=0;i<w->faction_count;i++) tree.parent[i]=-1;
    if (target<n) {
        PolityGraph *g=w->creator_links?w->creator_links:geography(w,n);
        if (!g) return false;
        if (w->creator_regions) w->creator_links=g;
        reserve_roots(w,g,&tree,target);
        double radius=g->regional_span*(.8+.55*(layers-1));
        int roots=n,last;
        do {
            last=roots;
            for (int k=0;k<g->count && roots>target;k++) {
                PolityEdge *e=g->edges+k;
                if (!e->local && e->distance2>radius*radius) break;
                int a=e->a,b=e->b;
                bool to_a=can_attach(w,&tree,b,a,layers),to_b=can_attach(w,&tree,a,b,layers);
                if (!to_a && !to_b) continue;
                if (e->contact<0) e->contact=(int8_t)qlcg_polity_contact(w,e->a,e->b,e->distance2);
                if (!e->contact) continue;
                if (to_a && (!to_b || qlcg_polity_stronger(w,a,b))) join(&tree,b,a); else join(&tree,a,b);
                roots--;
            }
        } while (roots>target && roots<last);
        if (!w->creator_regions) free(g);
    }
    for (int i=0;i<w->faction_count;i++) {
        if (!w->factions[i].active || w->factions[i].is_player) continue;
        if (tree.parent[i]<0) w->factions[i].parent_uid[0]=0;
        else memcpy(w->factions[i].parent_uid,w->factions[tree.parent[i]].uid,sizeof(w->factions[i].parent_uid));
    }
    if (!qlcg_polity_derive(w->factions,w->faction_count)) return false;
    w->civ_generation.polity_target=target;
    w->territory_revision++;
    qlcg_polity_summary(w);
    return true;
}

void qlcg_polity_disband(MacroWorld *w,const char *uid) {
    qlcg_polity_forget_faction(w,uid);
    free(w->creator_links);w->creator_links=NULL;
    for (int i=0;i<w->faction_count;i++)
        if (w->factions[i].active && !strcmp(w->factions[i].parent_uid,uid)) w->factions[i].parent_uid[0]=0;
    qlcg_polity_derive(w->factions,w->faction_count);
    qlcg_polity_summary(w);
    if (w->jurisdiction) qlcg_polity_jurisdictions(w);
}

const TerritoryFaction *qlcg_polity_at_depth(const MacroWorld *w,const TerritoryFaction *flag,int depth) {
    if (depth<=0) return qlcg_polity_root(w,flag);
    while (flag->depth>depth) {
        int parent=flag->polity_parent;
        if ((unsigned)parent>=(unsigned)w->faction_count || w->factions[parent].depth>=flag->depth) break;
        flag=w->factions+parent;
    }
    return flag;
}

const TerritoryFaction *qlcg_polity_root(const MacroWorld *w,const TerritoryFaction *f) {
    if (f->polity_root>=w->faction_count) return f;
    const TerritoryFaction *root=w->factions+f->polity_root;
    return root->active && !strcmp(root->uid,f->polity_uid)?root:f;
}

bool qlcg_faction_policy_set(MacroWorld *w,TerritoryFaction *f,QlcgFactionPolicy policy,QlcgFactionPolicyMode mode) {
    if (!w || !f || !f->active || (unsigned)f->id>=(unsigned)w->faction_count || f!=w->factions+f->id ||
        (policy!=QLCG_FACTION_POLICY_EXCLUSION && policy!=QLCG_FACTION_POLICY_PRAYER) ||
        (unsigned)mode>QLCG_POLICY_OFF) return false;
    uint8_t declared=f->policies_declared,enabled=f->policies_enabled;
    if (mode==QLCG_POLICY_INHERIT) f->policies_declared&=(uint8_t)~policy;
    else f->policies_declared|=(uint8_t)policy;
    if (mode==QLCG_POLICY_ON) f->policies_enabled|=(uint8_t)policy;
    else f->policies_enabled&=(uint8_t)~policy;
    if (declared!=f->policies_declared || enabled!=f->policies_enabled) w->doll_importance_revision++;
    return true;
}

uint8_t qlcg_faction_policy_effective(const MacroWorld *w,const TerritoryFaction *f) {
    uint8_t enabled=0, undecided=QLCG_FACTION_POLICY_MASK;
    if (!w) return 0;
    for (int depth=0;f && f->active && undecided && depth<QLCG_POLITY_DEPTH_MAX;depth++) {
        uint8_t declared=f->policies_declared&undecided;
        enabled|=f->policies_enabled&declared;
        undecided&=(uint8_t)~declared;
        int parent=f->polity_parent;
        if (!f->parent_uid[0] || (unsigned)parent>=(unsigned)w->faction_count ||
            strcmp(f->parent_uid,w->factions[parent].uid)) break;
        f=w->factions+parent;
    }
    return enabled;
}
