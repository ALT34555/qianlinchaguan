#include "doll_family.h"
#include "core/i18n.h"
#include "../world/world_infinite.h"
#include <stdlib.h>
#include <string.h>

struct QlcgDollFamily {
    QlcgDollFamilyNode *nodes;
    size_t count,capacity;
};

static uint64_t revision=1,walk_id;

static QlcgDollFamilyRef at_home(const MacroWorld *w,uint32_t id) {
    return id?(QlcgDollFamilyRef){id,w->opt.plane_x,w->opt.plane_z}:(QlcgDollFamilyRef){0};
}

QlcgDollFamilyRef qlcg_doll_family_ref(const MacroWorld *w,const QlcgDollLifeResident *r) {
    return at_home(w,r->family_id);
}

bool qlcg_doll_family_same(QlcgDollFamilyRef a,QlcgDollFamilyRef b) {
    return a.id && a.id==b.id && a.plane_x==b.plane_x && a.plane_z==b.plane_z;
}

static QlcgDollFamilyNode *family_node(const MacroWorld *root,QlcgDollFamilyRef ref) {
    if (!root || !ref.id) return NULL;
    const MacroWorld *home=qlcg_infinite_find(root,ref.plane_x,ref.plane_z);
    return home && home->doll_family && ref.id<=home->doll_family->count?home->doll_family->nodes+ref.id-1:NULL;
}

const QlcgDollFamilyNode *qlcg_doll_family_node(const MacroWorld *root,QlcgDollFamilyRef ref) {
    return family_node(root,ref);
}

static void snapshot(QlcgDollFamilyNode *node,const QlcgDollLifeResident *r) {
    memcpy(node->name,r->name,sizeof(node->name));
}

void qlcg_doll_family_sync(MacroWorld *home,const QlcgDollLifeResident *r) {
    QlcgDollFamilyNode *node=family_node(home,qlcg_doll_family_ref(home,r));
    if (node && strcmp(node->name,r->name)) {snapshot(node,r);revision++;}
}

void qlcg_doll_family_move(MacroWorld *home,int faction,const QlcgDollLifeResident *r) {
    QlcgDollFamilyNode *node=family_node(home,qlcg_doll_family_ref(home,r));
    if (node) {node->person=qlcg_doll_ref(home,faction,r->id);revision++;}
}

static QlcgDollFamilyRef enroll(MacroWorld *home,QlcgDollRef ref,QlcgDollLifeResident *r) {
    if (r->family_id) return qlcg_doll_family_ref(home,r);
    if (!home->doll_family) home->doll_family=calloc(1,sizeof(*home->doll_family));
    struct QlcgDollFamily *family=home->doll_family;
    if (!family || family->count==UINT32_MAX) return (QlcgDollFamilyRef){0};
    if (family->count==family->capacity) {
        size_t cap=family->capacity?family->capacity*2:16;
        if (cap<family->capacity || cap>SIZE_MAX/sizeof(*family->nodes)) return (QlcgDollFamilyRef){0};
        QlcgDollFamilyNode *nodes=realloc(family->nodes,cap*sizeof(*nodes));
        if (!nodes) return (QlcgDollFamilyRef){0};
        family->nodes=nodes;family->capacity=cap;
    }
    QlcgDollFamilyNode *node=family->nodes+family->count++;
    *node=(QlcgDollFamilyNode){.person=ref};
    snapshot(node,r);
    r->family_id=(uint32_t)family->count;
    revision++;
    return qlcg_doll_family_ref(home,r);
}

QlcgDollFamilyRef qlcg_doll_family_register(MacroWorld *home,int faction,QlcgDollLifeResident *r) {
    return enroll(home,qlcg_doll_ref(home,faction,r->id),r);
}

bool qlcg_doll_conceive(const MacroWorld *root,QlcgDollRef mother_ref,QlcgDollRef other_ref) {
    MacroWorld *home=NULL,*other_home=NULL;
    QlcgDollLifeResident *mother=qlcg_doll_resolve(root,mother_ref,&home,NULL);
    QlcgDollLifeResident *other=qlcg_doll_resolve(root,other_ref,&other_home,NULL);
    if (!qlcg_doll_can_conceive(mother,other)) return false;
    QlcgDollFamilyRef parent=enroll(other_home,other_ref,other);
    if (!parent.id || !enroll(home,mother_ref,mother).id) return false;
    mother->gestation_parent=parent;
    mother->gestation_minutes=QLCG_DOLL_GESTATION_MINUTES;
    mother->miscarried=false;mother->miscarriage_loss=0;
    return true;
}

static void link_child(QlcgDollFamilyNode *parent,QlcgDollFamilyNode *child,QlcgDollFamilyRef ref,int slot) {
    child->sibling[slot]=parent->children[slot];
    parent->children[slot]=ref;
}

bool qlcg_doll_family_birth(MacroWorld *home,int child_faction,QlcgDollLifeResident *child,
                            int mother_faction,QlcgDollLifeResident *mother) {
    QlcgDollFamilyRef maternal=enroll(home,qlcg_doll_ref(home,mother_faction,mother->id),mother);
    QlcgDollFamilyRef other=mother->gestation_parent;
    if (!maternal.id || (other.id && !family_node(home,other))) return false;
    QlcgDollFamilyRef ref=enroll(home,qlcg_doll_ref(home,child_faction,child->id),child);
    if (!ref.id) return false;
    QlcgDollFamilyNode *node=family_node(home,ref);
    node->parents[0]=maternal;node->parents[1]=other;
    for (int i=0;i<2;i++) {
        QlcgDollFamilyNode *parent=family_node(home,node->parents[i]);
        if (!parent) continue;
        if (node->generation<=parent->generation) node->generation=parent->generation+1;
        link_child(parent,node,ref,i);
    }
    return true;
}

static bool related(const QlcgDollFamilyNode *node) {
    return node->parents[0].id || node->parents[1].id || node->children[0].id || node->children[1].id;
}

static bool add_row(QlcgDollFamilyTree *tree,QlcgDollFamilyRef ref,QlcgDollFamilyNode *node,size_t parent,unsigned depth) {
    if (tree->count==tree->capacity) {
        size_t cap=tree->capacity?tree->capacity*2:16;
        if (cap<tree->capacity || cap>SIZE_MAX/sizeof(*tree->rows)) return false;
        QlcgDollFamilyRow *rows=realloc(tree->rows,cap*sizeof(*rows));
        if (!rows) return false;
        tree->rows=rows;tree->capacity=cap;
    }
    node->visit=walk_id;
    tree->rows[tree->count++]=(QlcgDollFamilyRow){ref,{node->children[0],node->children[1]},parent,depth,0};
    return true;
}

static bool walk_family(const MacroWorld *root,QlcgDollFamilyRef focus,QlcgDollFamilyTree *tree,bool whole,
                        bool *other_named) {
    tree->count=0;
    QlcgDollFamilyNode *first=family_node(root,focus);
    if (!first) return false;
    walk_id++;
    if (!add_row(tree,focus,first,SIZE_MAX,0)) return false;
    for (size_t at=0;at!=SIZE_MAX;) {
        QlcgDollFamilyRow *row=tree->rows+at;
        QlcgDollFamilyRef next;
        int slot=row->next[0].id?0:1;
        if (row->next[slot].id) {
            next=row->next[slot];
            const QlcgDollFamilyNode *child=family_node(root,next);
            row->next[slot]=child?child->sibling[slot]:(QlcgDollFamilyRef){0};
        } else if (whole && row->upwards<2) {
            next=family_node(root,row->ref)->parents[row->upwards++];
        } else {
            at=row->parent;
            continue;
        }
        QlcgDollFamilyNode *node=family_node(root,next);
        if (!node || node->visit==walk_id) continue;
        if (whole && node->name[0]) {*other_named=true;return true;}
        size_t added=tree->count;
        if (!add_row(tree,next,node,at,row->depth+1)) {tree->count=0;return false;}
        at=added;
    }
    return true;
}

bool qlcg_doll_family_visible(const MacroWorld *home,const QlcgDollLifeResident *r) {
    if (qlcg_doll_named(r)) return true;
    QlcgDollFamilyRef focus=qlcg_doll_family_ref(home,r);
    QlcgDollFamilyNode *node=family_node(home,focus);
    if (!node || !related(node)) return false;
    if (node->name_revision!=revision) {
        bool named=false;
        QlcgDollFamilyTree walk={0};
        bool ok=walk_family(home,focus,&walk,true,&named);
        free(walk.rows);
        if (!ok) return false;
        node->has_named_member=named;node->name_revision=revision;
    }
    return node->has_named_member;
}

bool qlcg_doll_family_tree(const MacroWorld *root,QlcgDollFamilyRef focus,QlcgDollFamilyTree *tree) {
    return walk_family(root,focus,tree,false,NULL);
}

void qlcg_doll_family_name(const QlcgDollFamilyNode *node,char *out,size_t size) {
    snprintf(out,size,"%s",node->name[0]?node->name:tr("doll.unnamed"));
}

uint64_t qlcg_doll_family_revision(void) {return revision;}

void qlcg_doll_family_ref_fields(QlCodec *io,QlcgDollFamilyRef *ref) {
    ref->id=(uint32_t)qlcg_io_uint(io,ref->id,4);
    ref->plane_x=qlcg_io_i32(io,ref->plane_x);
    ref->plane_z=qlcg_io_i32(io,ref->plane_z);
    if (!ref->id && (ref->plane_x || ref->plane_z)) io->ok=false;
}

static void node_fields(QlCodec *io,QlcgDollFamilyNode *node) {
    for (int i=0;i<2;i++) qlcg_doll_family_ref_fields(io,node->parents+i);
    node->person.id=(uint32_t)qlcg_io_uint(io,node->person.id,4);
    qlcg_io_string(io,node->person.camp_uid,sizeof(node->person.camp_uid));
    node->generation=(uint32_t)qlcg_io_uint(io,node->generation,4);
    if (qlcg_io_bool(io,node->name[0]!=0)) {
        qlcg_io_string(io,node->name,sizeof(node->name));
        if (!node->name[0]) io->ok=false;
    }
    if (!node->person.id ||
        (!node->parents[0].id && (node->parents[1].id || node->generation)) ||
        (node->parents[0].id && !node->generation) ||
        qlcg_doll_family_same(node->parents[0],node->parents[1])) io->ok=false;
}

void qlcg_doll_family_write(QlCodec *io,const MacroWorld *home) {
    const struct QlcgDollFamily *family=home->doll_family;
    size_t count=family?family->count:0;
    qlcg_io_uint(io,count,4);
    for (size_t i=0;i<count && io->ok;i++) {
        QlcgDollFamilyNode copy=family->nodes[i];
        node_fields(io,&copy);
    }
}

void qlcg_doll_family_read(QlCodec *io,MacroWorld *home) {
    enum { MIN_FAMILY_NODE_BYTES=52 };
    size_t count=(size_t)qlcg_io_uint(io,0,4);
    if (!count || !io->ok) return;
    if (count>(io->limit-io->bytes)/MIN_FAMILY_NODE_BYTES || count>SIZE_MAX/sizeof(QlcgDollFamilyNode)) {
        io->ok=false;
        return;
    }
    struct QlcgDollFamily *family=calloc(1,sizeof(*family));
    if (!family) {io->ok=false;return;}
    home->doll_family=family;
    family->nodes=calloc(count,sizeof(*family->nodes));
    if (!family->nodes) {io->ok=false;return;}
    family->count=family->capacity=count;
    for (size_t i=0;i<count && io->ok;i++) {
        QlcgDollFamilyNode *node=family->nodes+i;
        node_fields(io,node);
        node->person.plane_x=home->opt.plane_x;node->person.plane_z=home->opt.plane_z;
    }
}

static bool reindex_plane(MacroWorld *home,bool all) {
    struct QlcgDollFamily *family=home->doll_family;
    for (size_t i=0;family && i<family->count;i++) {
        QlcgDollFamilyNode *node=family->nodes+i;
        QlcgDollFamilyRef ref=at_home(home,(uint32_t)(i+1));
        for (int j=0;j<2;j++) {
            QlcgDollFamilyRef link=node->parents[j];
            if (!link.id || (!all && (link.plane_x!=ref.plane_x || link.plane_z!=ref.plane_z))) continue;
            QlcgDollFamilyNode *parent=family_node(home,link);
            if (!parent || parent->generation>=node->generation) return false;
            link_child(parent,node,ref,j);
        }
    }
    return true;
}

bool qlcg_doll_family_reindex(MacroWorld *root,bool all) {
    bool infinite=all && root->planes;
    size_t count=infinite?root->planes->count:1;
    for (size_t t=0;t<count;t++) {
        const MacroWorld *home=infinite?root->planes->items[t]:root;
        struct QlcgDollFamily *family=home->doll_family;
        for (size_t i=0;family && i<family->count;i++) {
            QlcgDollFamilyNode *node=family->nodes+i;
            memset(node->children,0,sizeof(node->children));
            memset(node->sibling,0,sizeof(node->sibling));
        }
    }
    for (size_t t=0;t<count;t++) if (!reindex_plane(infinite?root->planes->items[t]:root,all)) return false;
    revision++;
    return true;
}

bool qlcg_doll_family_member_valid(const MacroWorld *home,int faction,const QlcgDollLifeResident *r) {
    if (!r->family_id) return !r->gestation_parent.id;
    const QlcgDollFamilyNode *node=family_node(home,qlcg_doll_family_ref(home,r));
    QlcgDollRef ref=qlcg_doll_ref(home,faction,r->id);
    return node && node->person.id==r->id && !strcmp(node->person.camp_uid,ref.camp_uid);
}

void qlcg_doll_family_free(MacroWorld *home) {
    if (!home->doll_family) return;
    free(home->doll_family->nodes);
    free(home->doll_family);
    home->doll_family=NULL;
    revision++;
}
