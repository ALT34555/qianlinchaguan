/* 按实际可达旗位组成政体 */
#include "world_polity.h"
#include "core/math_util.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int64_t distance;
    uint16_t a,b;
    uint8_t local,layer;
} Link;

typedef struct {
    int count,offset[MAX_FACTIONS+1];
    Link links[];
} Contacts;

typedef struct { Link *items;int count,capacity; } ContactPairs;
typedef struct { int id,z; } ContactFlag;

static int compare_links(const void *va,const void *vb) {
    const Link *a=va,*b=vb;
    if (a->local!=b->local) return b->local-a->local;
    /* 非组内边的层级随距离递增 */
    if (a->distance!=b->distance) return a->distance<b->distance?-1:1;
    return a->a!=b->a?a->a-b->a:a->b-b->b;
}

static int compare_distances(const void *va,const void *vb) {
    int64_t a=*(const int64_t *)va,b=*(const int64_t *)vb;
    return a<b?-1:a>b;
}

static int compare_flag_z(const void *va,const void *vb) {
    const ContactFlag *a=va,*b=vb;
    return (a->z>b->z)-(a->z<b->z);
}

static bool ai_flag(const TerritoryFaction *f) {return f->active && !f->is_player;}

static double regional_span(const MacroWorld *w) {
    int center[MAX_FACTIONS+1],list[MAX_FACTIONS],n=0;
    for (int i=0;i<=MAX_FACTIONS;i++) center[i]=-1;
    for (int i=0;i<w->faction_count;i++) {
        if (!ai_flag(w->factions+i)) continue;
        int *best=center+w->civ_sites[i].group;
        if (*best<0 || qlcg_polity_stronger(w,i,*best)) *best=i;
    }
    for (int i=0;i<=MAX_FACTIONS;i++) if (center[i]>=0) list[n++]=center[i];
    if (n<2) return 625.;
    int64_t nearest[MAX_FACTIONS];
    for (int i=0;i<n;i++) nearest[i]=INT64_MAX;
    for (int i=1;i<n;i++) for (int j=0;j<i;j++) {
        int64_t d=qlcg_polity_distance(w,list[i],list[j]);
        if (d<nearest[i]) nearest[i]=d;
        if (d<nearest[j]) nearest[j]=d;
    }
    qsort(nearest,n,sizeof(*nearest),compare_distances);
    return fmax(625.,sqrt((double)nearest[n/2]));
}

static bool add_contact(const MacroWorld *w,ContactPairs *pairs,int a,int b,bool local,const double limit[10]) {
    int high=a>b?a:b,low=a<b?a:b;
    int64_t d=qlcg_polity_distance(w,high,low);
    if ((!local && d>limit[9]) || !qlcg_polity_contact(w,high,low,d)) return true;
    int layer=1;
    if (!local) while (layer<9 && d>limit[layer]) layer++;
    if (pairs->count==pairs->capacity) {
        int capacity=pairs->capacity?pairs->capacity*2:128;
        Link *items=realloc(pairs->items,(size_t)capacity*sizeof(*items));
        if (!items) return false;
        pairs->items=items;pairs->capacity=capacity;
    }
    pairs->items[pairs->count++]=(Link){d,(uint16_t)low,(uint16_t)high,local,(uint8_t)layer};
    return true;
}

static bool collect_contacts(const MacroWorld *w,ContactPairs *pairs) {
    bool primitive=w->opt.civ_degree==1;
    double limit[10],span=primitive?0.:regional_span(w);
    for (int l=1;l<=9;l++) {double r=span*(.8+.55*(l-1));limit[l]=r*r;}
    int last[MAX_FACTIONS+1]={0},previous[MAX_FACTIONS],count=0;
    ContactFlag flags[MAX_FACTIONS];
    for (int i=0;i<w->faction_count;i++) {
        if (!ai_flag(w->factions+i)) continue;
        int group=w->civ_sites[i].group;
        for (int j=last[group];j;j=previous[j-1])
            if (!add_contact(w,pairs,i,j-1,true,limit)) return false;
        previous[i]=last[group];last[group]=i+1;
        flags[count++]=(ContactFlag){i,w->factions[i].cz};
    }
    if (primitive) return true;
    qsort(flags,count,sizeof(*flags),compare_flag_z);
    for (int i=0;i<count;i++) {
        int a=flags[i].id;
        for (int j=i-1;j>=0;j--) {
            int64_t dz=(int64_t)flags[i].z-flags[j].z;
            if (dz*dz>limit[9]) break;
            int b=flags[j].id;
            if (w->civ_sites[a].group!=w->civ_sites[b].group && !add_contact(w,pairs,a,b,false,limit)) return false;
        }
    }
    return true;
}

static Contacts *build_contacts(const MacroWorld *w) {
    ContactPairs collected={0};
    if (!collect_contacts(w,&collected)) {free(collected.items);return NULL;}
    Link *pairs=collected.items;
    int used=collected.count;
    Contacts *g=calloc(1,sizeof(*g)+(size_t)used*3*sizeof(Link));
    if (!g) {free(pairs);return NULL;}
    g->count=used;
    if (used) {
        qsort(pairs,used,sizeof(*pairs),compare_links);
        memcpy(g->links,pairs,(size_t)used*sizeof(*pairs));
    }
    int next[MAX_FACTIONS];
    for (int k=0;k<used;k++) {g->offset[pairs[k].a+1]++;g->offset[pairs[k].b+1]++;}
    g->offset[0]=used;
    for (int i=0;i<w->faction_count;i++) {g->offset[i+1]+=g->offset[i];next[i]=g->offset[i];}
    for (int k=0;k<used;k++) {
        Link edge=pairs[k];
        g->links[next[edge.a]++]=edge;
        uint16_t swap=edge.a;edge.a=edge.b;edge.b=swap;
        g->links[next[edge.a]++]=edge;
    }
    free(pairs);
    return g;
}

typedef struct {
    int parent,children,size,height,preferred_height;
    bool reserved;
} Node;

typedef struct {
    int16_t parent[MAX_FACTIONS],order[MAX_FACTIONS];
    uint8_t depth[MAX_FACTIONS];
    int count,groups;
    int64_t length;
} Crown;

typedef struct {
    int link;
    uint8_t outside,depth,era;
    int64_t distance;
} Choice;

typedef struct {
    MacroWorld *world;
    const Contacts *graph;
    int layers,count,major[3],major_count,small_cap;
    Node node[MAX_FACTIONS];
    Crown trial,best;
    Choice *heap;
} Assembly;

static bool earlier(Choice a,Choice b) {
    if (a.outside!=b.outside) return a.outside<b.outside;
    if (a.depth!=b.depth) return a.depth<b.depth;
    if (a.era!=b.era) return a.era>b.era;
    return a.distance!=b.distance?a.distance<b.distance:a.link<b.link;
}

static void push(Choice *heap,int *count,Choice value) {
    int i=(*count)++;
    while (i>0) {
        int up=(i-1)/2;
        if (!earlier(value,heap[up])) break;
        heap[i]=heap[up];i=up;
    }
    heap[i]=value;
}

static Choice pop(Choice *heap,int *count) {
    Choice result=heap[0],last=heap[--*count];
    int i=0;
    while (2*i+1<*count) {
        int child=2*i+1;
        if (child+1<*count && earlier(heap[child+1],heap[child])) child++;
        if (!earlier(heap[child],last)) break;
        heap[i]=heap[child];i=child;
    }
    heap[i]=last;
    return result;
}

static bool eligible(const Assembly *s,int parent,int child) {
    const TerritoryFaction *f=s->world->factions;
    return f[parent].era>=f[child].era && (f[parent].era>QLCG_CIV_PRIMITIVE || s->world->opt.civ_degree==1);
}

static void offer(const Assembly *s,int parent,int style,int *count) {
    const Crown *t=&s->trial;
    if (t->depth[parent]>=s->layers) return;
    for (int k=s->graph->offset[parent];k<s->graph->offset[parent+1];k++) {
        Link e=s->graph->links[k];
        if (e.layer>s->layers) break;
        if (s->node[e.b].reserved || t->depth[e.b] || !eligible(s,parent,e.b)) continue;
        Choice v={.link=k,.outside=(uint8_t)(style==1?0:!e.local),.depth=(uint8_t)(style==2?0:t->depth[parent]),
                  .era=s->world->factions[e.b].era,.distance=e.distance};
        push(s->heap,count,v);
    }
}

static void grow_crown(Assembly *s,int root,int quota,int style) {
    Crown *t=&s->trial;
    memset(t,0,sizeof(*t));
    t->order[0]=(int16_t)root;t->parent[root]=-1;t->depth[root]=1;t->count=1;
    int group=s->world->civ_sites[root].group,queued=0;
    offer(s,root,style,&queued);
    while (queued && t->count<quota) {
        Link e=s->graph->links[pop(s->heap,&queued).link];
        if (t->depth[e.b]) continue;
        t->parent[e.b]=(int16_t)e.a;t->depth[e.b]=t->depth[e.a]+1;
        t->order[t->count++]=(int16_t)e.b;t->length+=e.distance;
        if (s->world->civ_sites[e.b].group!=group) t->groups=1;
        offer(s,e.b,style,&queued);
    }
}

static bool better_center(const Assembly *s,int a,int b,const int *degree) {
    if (b<0) return true;
    const TerritoryFaction *f=s->world->factions;
    if (f[a].era!=f[b].era) return f[a].era>f[b].era;
    if (degree[a]!=degree[b]) return degree[a]>degree[b];
    return qlcg_polity_stronger(s->world,a,b);
}

static int choose_crown(Assembly *s,int quota) {
    bool seen[MAX_FACTIONS]={0};
    int queue[MAX_FACTIONS],degree[MAX_FACTIONS]={0};
    const MacroWorld *w=s->world;
    int64_t best_far=-1;
    s->best.count=0;
    for (int start=0;start<w->faction_count;start++) {
        if (seen[start] || s->node[start].reserved) continue;
        int ends=1,centers[8],used=0;
        queue[0]=start;seen[start]=true;
        for (int q=0;q<ends;q++) {
            int i=queue[q];
            for (int k=s->graph->offset[i];k<s->graph->offset[i+1];k++) {
                Link e=s->graph->links[k];
                if (e.layer>s->layers) break;
                if (s->node[e.b].reserved) continue;
                degree[i]+=eligible(s,i,e.b);
                if (seen[e.b] || (w->factions[i].era==1 && w->factions[e.b].era==1)) continue;
                seen[e.b]=true;queue[ends++]=e.b;
            }
            if (degree[i]) {
                int at=0;
                while (at<used && !better_center(s,i,centers[at],degree)) at++;
                if (at<8) {
                    if (used<8) used++;
                    for (int j=used-1;j>at;j--) centers[j]=centers[j-1];
                    centers[at]=i;
                }
            }
        }
        if (ends<3 || ends<s->best.count) continue;
        for (int j=0;j<used;j++) {
            int center=centers[j];
            int64_t far=INT64_MAX;
            for (int b=0;b<s->major_count;b++) {
                int64_t d=qlcg_polity_distance(w,s->major[b],center);
                if (d<far) far=d;
            }
            for (int style=0;style<3;style++) {
                grow_crown(s,center,quota,style);
                Crown *t=&s->trial;
                if (!t->groups || t->count<3) continue;
                if (t->count>s->best.count || (t->count==s->best.count &&
                    (far>best_far || (far==best_far && t->length<s->best.length)))) {
                    s->best=*t;best_far=far;
                }
                if (t->count==quota) break;
            }
        }
    }
    Crown *t=&s->best;
    if (!t->count) return 0;
    for (int k=0;k<t->count;k++) {
        int i=t->order[k];
        s->node[i].parent=t->parent[i];s->node[i].reserved=true;
    }
    s->major[s->major_count++]=t->order[0];
    return t->count;
}

static void attach(Node *n,int child,int parent) {
    n[child].parent=parent;n[parent].children++;
    for (int i=parent,h=n[child].height+1;i>=0;i=n[i].parent,h++) {
        n[i].size+=n[child].size;
        if (h>n[i].height) n[i].height=h;
    }
}

static int minor_target(int count,int reference,int layers) {
    double base=pow(reference/100.,.86135);
    if (layers<5) return (int)lround(count+(36.*base-count)*(layers-1)/4.);
    return (int)lround((36.-4.5*(layers-5))*base);
}

static bool build_minor_chain(const Assembly *s,bool used[],int start,int height,int chain[]) {
    const TerritoryFaction *f=s->world->factions;
    int length=1;
    chain[0]=start;used[start]=true;
    while (length<height) {
        int parent=chain[length-1],best=-1;
        for (int k=s->graph->offset[parent];k<s->graph->offset[parent+1];k++) {
            Link e=s->graph->links[k];
            if (e.layer>s->layers) break;
            if (used[e.b] || !eligible(s,parent,e.b)) continue;
            if (length+1==height) {best=e.b;break;}
            if (f[e.b].era<=QLCG_CIV_PRIMITIVE) continue;
            if (best<0 || f[e.b].era>f[best].era) best=e.b;
        }
        if (best<0) break;
        chain[length++]=best;used[best]=true;
    }
    if (length==height) return true;
    for (int j=0;j<length;j++) used[chain[j]]=false;
    return false;
}

static int seed_minor_depths(Assembly *s,int roots,int target) {
    int max_height=qlcg_clampi(s->small_cap,1,s->layers);
    if (max_height<3 || roots<=target) return roots;
    double progress=(qlcg_civ_progress(&s->world->opt)-2)/7.;
    double retention=.40+.20*progress+.025*(s->layers-5);
    double cost=2.,weight=1.;
    for (int h=4;h<=max_height;h++) {weight*=retention;cost+=weight;}
    int minors=target-s->major_count;
    int merges=roots-target;
    double deep_countries=fmin(minors*(.28+.34*progress),merges*(.76+.16*progress)/cost);
    int quota[QLCG_POLITY_DEPTH_MAX+1]={0};
    for (int h=3;h<=max_height;h++) {
        quota[h]=(int)lround(deep_countries);
        deep_countries*=retention;
    }
    bool used[MAX_FACTIONS];
    for (int i=0;i<s->world->faction_count;i++) used[i]=s->node[i].reserved;
    int formed=0;
    for (int h=max_height;h>=3;h--) {
        for (int i=0;i<s->world->faction_count && formed<quota[h] && roots-target>=h-1;i++) {
            if (used[i] || s->world->factions[i].era<=QLCG_CIV_PRIMITIVE) continue;
            int chain[QLCG_POLITY_DEPTH_MAX];
            if (!build_minor_chain(s,used,i,h,chain)) continue;
            for (int j=1;j<h;j++) attach(s->node,chain[j],chain[j-1]);
            s->node[i].preferred_height=h;
            roots-=h-1;formed++;
        }
    }
    return roots;
}

static void join_minors(Assembly *s,int roots,int target) {
    const MacroWorld *w=s->world;
    Node *n=s->node;
    bool primitive=w->opt.civ_degree==1;
    int singles=roots;
    for (int pass=0;pass<2 && roots>target;pass++) {
        int before;
        do {
            before=roots;
            for (int k=0;k<s->graph->count && roots>target;k++) {
                Link e=s->graph->links[k];
                if (e.layer>s->layers) break;
                if (n[e.a].reserved || n[e.b].reserved) continue;
                int a=e.a,b=e.b;
                if (!qlcg_polity_stronger(w,b,a)) {a=e.b;b=e.a;}
                for (int dir=0;dir<2;dir++) {
                    int child=dir?b:a,parent=dir?a:b;
                    if (n[child].parent>=0 || n[parent].children>=4 || !eligible(s,parent,child)) continue;
                    int root=parent,depth=1;
                    while (n[root].parent>=0) {root=n[root].parent;depth++;}
                    int height=depth+n[child].height;
                    if (root==child || height>s->layers || (!pass && (n[child].preferred_height ||
                        (n[root].preferred_height && height>n[root].preferred_height)))) continue;
                    int cap=s->small_cap;
                    if (!primitive && !pass && cap>2) {
                        double rank=qlcg_hash_u32(w->opt.seed^(unsigned)root)/4294967296.;
                        cap=2+(int)((cap-2)*rank*rank);
                    }
                    if (n[root].size+n[child].size>cap) continue;
                    if (primitive) {
                        int lost=(n[child].size==1)+(n[root].size==1);
                        if (2*(singles-lost)<=s->count) continue;
                        singles-=lost;
                    }
                    attach(n,child,parent);roots--;break;
                }
            }
        } while (roots>target && roots<before);
    }
}

static bool assemble(Assembly *s) {
    const MacroWorld *w=s->world;
    int roots=0;
    bool primitive=w->opt.civ_degree==1;
    for (int i=0;i<w->faction_count;i++) {
        Node *n=s->node+i;
        n->parent=-1;n->height=n->size=1;
        const TerritoryFaction *f=w->factions+i;
        if (!ai_flag(f)) {n->reserved=true;continue;}
        roots++;
        uint32_t key=w->opt.seed^(0x9e3779b9u*w->civ_sites[i].group)^0x66726565u;
        n->reserved=!primitive && f->era==QLCG_CIV_PRIMITIVE && (qlcg_hash_u32(key)&1u);
    }
    int target=roots;
    if (s->layers>1 && roots>1) {
        if (primitive) {
            target=qlcg_clampi(w->civ_generation.required_roots,1,roots);
            s->small_cap=3;
        } else {
            int total=(int)lround(roots*(.25+.0625*(s->layers-5)));
            int hard=(int)floor(roots*(30+7.5*(s->layers-5))/100.);
            int weights[]={40,32,28},quota[3],fraction[3],given=0;
            for (int j=0;j<3;j++) {
                quota[j]=total*weights[j]/100;fraction[j]=total*weights[j]%100;given+=quota[j];
            }
            while (given++<total) {
                int best=0;for (int j=1;j<3;j++) if (fraction[j]>fraction[best]) best=j;
                quota[best]++;fraction[best]=-1;
            }
            s->small_cap=hard/3;
            if (total>=9) {
                s->heap=malloc(((size_t)s->graph->count*2+1)*sizeof(*s->heap));
                if (!s->heap) return false;
                for (int j=0;j<3;j++) {
                    int size=choose_crown(s,quota[j]);
                    if (!size) break;
                    roots-=size-1;
                    int cap=3*size/4;
                    if (cap<s->small_cap) s->small_cap=cap;
                }
                free(s->heap);s->heap=NULL;
            }
            if (s->small_cap<1) s->small_cap=1;
            int reference=s->count;
            if (qlcg_civ_progress(&w->opt)>5 && w->civ_generation.baseline_flags>0)
                reference=w->civ_generation.baseline_flags;
            target=qlcg_clampi(minor_target(s->count,reference,s->layers)+s->major_count,
                               w->civ_generation.required_roots,roots);
            if (w->opt.initial_civ_limit==QLCG_CIV_CONTINUOUS)
                roots=seed_minor_depths(s,roots,target);
        }
        join_minors(s,roots,target);
    }
    s->world->civ_generation.polity_target=target;
    return true;
}

bool qlcg_polity_density(MacroWorld *w,int layers) {
    Assembly *s=calloc(1,sizeof(*s));
    if (!s) return false;
    s->world=w;s->layers=layers;
    for (int i=0;i<w->faction_count;i++) s->count+=ai_flag(w->factions+i);
    Contacts *g=w->creator_links;
    if (layers>1 && s->count>1 && !g) {
        g=build_contacts(w);
        if (!g) {free(s);return false;}
        if (w->creator_regions) w->creator_links=g;
    }
    s->graph=g;
    bool ok=assemble(s);
    if (ok) {
        for (int i=0;i<w->faction_count;i++) if (ai_flag(w->factions+i)) {
            int parent=s->node[i].parent;
            if (parent<0) w->factions[i].parent_uid[0]=0;
            else memcpy(w->factions[i].parent_uid,w->factions[parent].uid,sizeof(w->factions[i].parent_uid));
        }
        ok=qlcg_polity_derive(w->factions,w->faction_count);
        if (ok) {
            w->territory_revision++;
            if (w->jurisdiction) w->jurisdiction_revision++;
            qlcg_polity_summary(w);
        }
    }
    if (!w->creator_regions) free(g);
    free(s);
    return ok;
}
