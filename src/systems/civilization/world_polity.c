/* 初始政体树与派生归属 */
#include "world_polity.h"
#include "systems/world/contract/world_doll_hooks.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_coords.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool qlcg_polity_stronger(const MacroWorld *w,int a,int b) {
    const TerritoryFaction *f=w->factions+a,*g=w->factions+b;
    if (f->era!=g->era) return f->era>g->era;
    if (w->civ_sites[a].score!=w->civ_sites[b].score) return w->civ_sites[a].score>w->civ_sites[b].score;
    if (f->cx!=g->cx) return f->cx<g->cx;
    if (f->cz!=g->cz) return f->cz<g->cz;
    return strcmp(f->uid,g->uid)<0;
}

int64_t qlcg_polity_distance(const MacroWorld *w,int a,int b) {
    const TerritoryFaction *first=w->factions+a,*second=w->factions+b;
    return qlcg_chunk_distance_sq(w,first->cx,first->cz,second->cx,second->cz);
}

bool qlcg_polity_contact(const MacroWorld *w,int first,int second,int64_t distance2) {
    const TerritoryFaction *a=w->factions+first,*b=w->factions+second;
    if (a->flag_cell==b->flag_cell) return true;
    double side=w->opt.chunks_per_cell,length=sqrt((double)distance2);
    int steps=qlcg_clampi((int)ceil(length/(side*.5)),1,128);
    double dx=(double)qlcg_chunk_delta_x(w,(int64_t)b->cx-a->cx),dz=b->cz-a->cz,water_run=0;
    double step_length=length/steps,max_water=side*1.5;
    for (int i=1;i<steps;i++) {
        double t=(double)i/steps;
        int cell=qlcg_world_cell_at_wxz(w,(float)((a->cx+.5+t*dx)*CHUNK_SIZE),
                                          (float)((a->cz+.5+t*dz)*CHUNK_SIZE));
        int water=w->water[cell];
        water_run=water==1 || water==2?water_run+step_length:0;
        if (water_run>max_water) return false;
    }
    return true;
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
        if (parent<0 || f[parent].provisional || f[i].provisional) return false;
        f[parent].direct_children++;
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
        if (root!=i && f[i].governance.regime && f[root].governance.regime) {
            f[i].governance.regime=f[root].governance.regime;
            f[i].governance.unlocked=f[root].governance.unlocked;
        }
    }
    return true;
}

void qlcg_polity_summary(MacroWorld *w) {
    int top[3]={0};
    w->civ_generation.polity_roots=0;
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        if (!qlcg_faction_has_territory(f) || f->is_player || f->parent_uid[0]) continue;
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
    return qlcg_polity_density(w,layers);
}

void qlcg_polity_disband(MacroWorld *w,const char *uid) {
    qlcg_polity_forget_faction(w,uid);
    qlcg_governance_forget(w,uid);
    free(w->creator_links);w->creator_links=NULL;
    for (int i=0;i<w->faction_count;i++)
        if (w->factions[i].active && !strcmp(w->factions[i].parent_uid,uid)) w->factions[i].parent_uid[0]=0;
    qlcg_polity_derive(w->factions,w->faction_count);
    qlcg_polity_summary(w);
    qlcg_governance_refresh(w);
    if (w->jurisdiction) qlcg_polity_jurisdictions(w);
    const QlcgWorldDollHooks *hooks=qlcg_world_doll_hooks();
    if (hooks && hooks->armies_revalidate) hooks->armies_revalidate(w);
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
    if (!w || !qlcg_faction_has_territory(f) || (unsigned)f->id>=(unsigned)w->faction_count || f!=w->factions+f->id ||
        !(policy&QLCG_FACTION_POLICY_ALL) || (policy&(policy-1)) ||
        (unsigned)mode>QLCG_POLICY_OFF) return false;
    uint16_t declared=f->policies_declared,enabled=f->policies_enabled;
    if (mode==QLCG_POLICY_INHERIT) f->policies_declared&=(uint16_t)~policy;
    else f->policies_declared|=(uint16_t)policy;
    if (mode==QLCG_POLICY_ON) f->policies_enabled|=(uint16_t)policy;
    else f->policies_enabled&=(uint16_t)~policy;
    if (declared!=f->policies_declared || enabled!=f->policies_enabled) qlcg_governance_refresh(w);
    return true;
}

uint16_t qlcg_faction_policy_effective(const MacroWorld *w,const TerritoryFaction *f) {
    return qlcg_governance_policies(w,f);
}
