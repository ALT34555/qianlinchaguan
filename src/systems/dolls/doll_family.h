#ifndef QLCG_DOLL_FAMILY_H
#define QLCG_DOLL_FAMILY_H

#include "doll_life.h"
#include "systems/civilization/world_chronicle.h"
#include "core/binary.h"

typedef struct {
    QlcgDollFamilyRef parents[2],children[2],sibling[2];
    QlcgDollRef person;
    uint32_t generation;
    uint64_t visit,name_revision;
    bool has_named_member;
    char name[QLCG_DOLL_NAME_BYTES];
} QlcgDollFamilyNode;

typedef struct {
    QlcgDollFamilyRef ref,next[2];
    size_t parent;
    unsigned depth,upwards;
} QlcgDollFamilyRow;

typedef struct {
    QlcgDollFamilyRow *rows;
    size_t count,capacity;
} QlcgDollFamilyTree;

QlcgDollFamilyRef qlcg_doll_family_ref(const MacroWorld *home,const QlcgDollLifeResident *resident);
const QlcgDollFamilyNode *qlcg_doll_family_node(const MacroWorld *root,QlcgDollFamilyRef ref);
QlcgDollFamilyRef qlcg_doll_family_register(MacroWorld *home,int faction,QlcgDollLifeResident *resident);
void qlcg_doll_chronicle_death(MacroWorld *w,const TerritoryFaction *f,QlcgDollLifeResident *r,int64_t minute);
bool qlcg_doll_family_birth(MacroWorld *home,int child_faction,QlcgDollLifeResident *child,
                            int mother_faction,QlcgDollLifeResident *mother);
void qlcg_doll_family_sync(MacroWorld *home,const QlcgDollLifeResident *r);
void qlcg_doll_family_move(MacroWorld *home,int faction,const QlcgDollLifeResident *r);
bool qlcg_doll_family_visible(const MacroWorld *home,const QlcgDollLifeResident *r);
bool qlcg_doll_family_tree(const MacroWorld *root,QlcgDollFamilyRef focus,QlcgDollFamilyTree *tree);
void qlcg_doll_family_name(const QlcgDollFamilyNode *node,char *out,size_t size);
uint64_t qlcg_doll_family_revision(void);
void qlcg_doll_family_write(QlCodec *io,const MacroWorld *home);
void qlcg_doll_family_read(QlCodec *io,MacroWorld *home);
bool qlcg_doll_family_reindex(MacroWorld *root,bool all_planes);
bool qlcg_doll_family_member_valid(const MacroWorld *home,int faction,const QlcgDollLifeResident *r);
void qlcg_doll_family_free(MacroWorld *home);

#endif
