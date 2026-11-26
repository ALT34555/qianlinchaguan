#include "doll_life.h"
#include "core/binary.h"
#include <stdio.h>
#include <string.h>

bool qlcg_doll_ref_equal(const QlcgDollRef *a,const QlcgDollRef *b) {
    return a->id && a->id==b->id && a->plane_x==b->plane_x && a->plane_z==b->plane_z &&
           !strncmp(a->camp_uid,b->camp_uid,sizeof(a->camp_uid));
}

bool qlcg_doll_named(const QlcgDollLifeResident *r) {
    return r->name[0]!=0;
}

void qlcg_doll_display_name(const QlcgDollLifeResident *r,char *out,size_t size) {
    snprintf(out,size,"%s",r->name);
}

bool qlcg_doll_same_clan(const QlcgDollClan *a,const QlcgDollClan *b) {
    return a->serial && a->serial==b->serial && a->plane_x==b->plane_x && a->plane_z==b->plane_z;
}

bool qlcg_doll_found_clan(MacroWorld *w,QlcgDollClan *out,const char *name) {
    size_t length=name?strlen(name):0;
    if (w->clan_serial==UINT64_MAX || length>=QLCG_DOLL_NAME_BYTES ||
        (length && !qlcg_utf8_valid(name,length))) return false;
    QlcgDollClan clan={.serial=++w->clan_serial,.plane_x=w->opt.plane_x,.plane_z=w->opt.plane_z};
    if (length) memcpy(clan.name,name,length);
    *out=clan;
    return true;
}

bool qlcg_doll_can_conceive(const QlcgDollLifeResident *mother,const QlcgDollLifeResident *other) {
    return mother && other && mother!=other && mother->durability>0 && other->durability>0 &&
        mother->age_days>=QLCG_DOLL_CONCEPTION_MIN_DAYS && mother->age_days<=QLCG_DOLL_CONCEPTION_MAX_DAYS &&
        !qlcg_doll_in_danger(mother) && qlcg_doll_adult(other) && mother->can_gestate &&
        other->can_impregnate && !mother->gestation_minutes;
}
