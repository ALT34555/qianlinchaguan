#include "ops_army.h"
#include "ops_hooks.h"
#include "systems/model/buildings/editor_buildings.h"
#include "systems/world/settlement/world_claims.h"
#include "systems/civilization/world_civ_economy.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

static void fields(QlCodec *io,QlcgArmy *army) {
    army->id=(uint32_t)qlcg_io_uint(io,army->id,4);
    army->leader=(uint32_t)qlcg_io_uint(io,army->leader,4);
    army->members=(uint32_t)qlcg_io_uint(io,army->members,4);
    army->original_ruler=(uint32_t)qlcg_io_uint(io,army->original_ruler,4);
    for (int i=0;i<2;i++) army->officers[i]=(uint32_t)qlcg_io_uint(io,army->officers[i],4);
    army->profession_degree=(uint8_t)qlcg_io_uint(io,army->profession_degree,1);
    army->faction=qlcg_io_i32(io,army->faction);
    army->cx=qlcg_io_i32(io,army->cx);army->cz=qlcg_io_i32(io,army->cz);
    army->target_x=qlcg_io_i32(io,army->target_x);army->target_z=qlcg_io_i32(io,army->target_z);
    army->next_x=qlcg_io_i32(io,army->next_x);army->next_z=qlcg_io_i32(io,army->next_z);
    army->food=qlcg_io_i32(io,army->food);army->fed_day=qlcg_io_i32(io,army->fed_day);
    army->next_minute=(int64_t)qlcg_io_uint(io,(uint64_t)army->next_minute,8);
    army->leg_start=(int64_t)qlcg_io_uint(io,(uint64_t)army->leg_start,8);
    qlcg_io_string(io,army->owner,sizeof(army->owner));
    qlcg_io_string(io,army->host,sizeof(army->host));
    char tent[64]={0};
    if (!io->reading) snprintf(tent,sizeof(tent),"%s",qlcg_lot_style_id(army->tent));
    qlcg_io_string(io,tent,sizeof(tent));
    int style=qlcg_lot_style_find(tent);
    if (style<0 || style>UINT8_MAX) io->ok=false;
    army->tent=(uint8_t)style;
    army->phase=(uint8_t)qlcg_io_uint(io,army->phase,1);
    army->steps=(uint8_t)qlcg_io_uint(io,army->steps,1);
    army->retries=(uint8_t)qlcg_io_uint(io,army->retries,1);
    army->charter=qlcg_io_bool(io,army->charter);
    army->center=qlcg_io_bool(io,army->center);
    army->moving=qlcg_io_bool(io,army->moving);
    army->returning=qlcg_io_bool(io,army->returning);
    army->exile=qlcg_io_bool(io,army->exile);
}

bool qlcg_armies_write(FILE *file,const MacroWorld *w) {
    long begin=qlcg_section_begin(file,"ARMY");
    if (begin<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    uint32_t count=0;
    for (const QlcgArmy *a=w->armies;a;a=a->next) if (a->phase!=ARMY_DONE) count++;
    qlcg_io_uint(&io,w->army_serial,4);
    qlcg_io_uint(&io,count,4);
    for (const QlcgArmy *a=w->armies;a && io.ok;a=a->next) if (a->phase!=ARMY_DONE) {
        QlcgArmy copy=*a;
        fields(&io,&copy);
    }

    uint32_t districts=0;
    for (int i=0;w->annex_owners && i<w->cell_count;i++) districts+=w->annex_owners[i]!=0;
    qlcg_io_uint(&io,districts,4);
    for (int i=0;w->annex_owners && io.ok && i<w->cell_count;i++) if (w->annex_owners[i]) {
        qlcg_io_i32(&io,i);
        qlcg_io_uint(&io,w->annex_owners[i]-1,2);
    }
    return io.ok && qlcg_section_finish(file,begin);
}

static bool coordinates(const WorldCreatorOptions *opt,int x,int z) {
    int64_t width=(int64_t)opt->columns*opt->chunks_per_cell;
    int64_t height=opt->map_mode==WORLD_MAP_INFINITE?width:width/2;
    return x>=-width/2 && x<width/2 && z>=-height/2 && z<height/2;
}

static bool valid(const QlcgArmy *a,const WorldCreatorOptions *opt,uint32_t previous,uint32_t serial,
                  const char owners[MAX_FACTIONS][17],uint32_t masks[MAX_FACTIONS]) {
    if (a->id<=previous || a->id>serial || a->phase>=ARMY_DONE ||
        !qlcg_lot_tent_for(a->tent,!a->exile) || a->retries>3 ||
        a->profession_degree<1 || a->profession_degree>4 ||
        !coordinates(opt,a->cx,a->cz) || !coordinates(opt,a->target_x,a->target_z) ||
        a->food<0 || a->food>QLCG_CIV_RESOURCE_MAX ||
        a->next_minute<(int64_t)INT32_MIN*1440 || a->next_minute>(int64_t)INT32_MAX*1440 ||
        a->leg_start<(int64_t)INT32_MIN*1440 || a->leg_start>(int64_t)INT32_MAX*1440 ||
        (a->moving && (a->next_minute<=a->leg_start || !coordinates(opt,a->next_x,a->next_z))) ||
        ((a->phase==ARMY_CAMPED || a->phase==ARMY_CONTESTING || a->phase==ARMY_VICTORIOUS) && a->moving))
        return false;
    if (a->exile) return a->leader && a->faction==-1 && !a->members && !a->officers[0] && !a->officers[1] &&
        !a->charter && !a->center && !a->food &&
        !a->returning && (a->phase==ARMY_MARCHING || a->phase==ARMY_CAMPED);
    if ((unsigned)a->faction>=MAX_FACTIONS || !owners[a->faction][0] || !a->members ||
        (a->members&masks[a->faction]) || (!a->leader && !a->returning)) return false;
    for (int i=0;i<2;i++) if (a->officers[i] &&
        (a->officers[i]==a->leader || a->officers[i]==a->officers[1-i])) return false;
    masks[a->faction]|=a->members;
    return true;
}

bool qlcg_armies_read(FILE *file,long limit,MacroWorld *w,const WorldCreatorOptions *opt,
                      const char owners[MAX_FACTIONS][17]) {
    qlcg_ops_register_hooks();
    long end;
    if (!qlcg_section_open(file,"ARMY",limit,&end)) return false;
    QlCodec io=qlcg_codec(file,true,(uint64_t)(end-ftell(file)));
    uint32_t serial=(uint32_t)qlcg_io_uint(&io,0,4);
    uint32_t count=(uint32_t)qlcg_io_uint(&io,0,4);
    if (!io.ok || count>serial || count>(io.limit-io.bytes)/64) return false;
    QlcgArmy *first=NULL,**tail=&first;
    uint32_t masks[MAX_FACTIONS]={0},previous=0;
    for (uint32_t i=0;i<count && io.ok;i++) {
        QlcgArmy army={0};
        fields(&io,&army);
        if (!io.ok || !valid(&army,opt,previous,serial,owners,masks)) {io.ok=false;break;}
        previous=army.id;
        if (!w) continue;
        *tail=malloc(sizeof(army));
        if (!*tail) {io.ok=false;break;}
        **tail=army;
        tail=&(*tail)->next;
    }

    uint32_t districts=(uint32_t)qlcg_io_uint(&io,0,4);
    int cells=opt->columns*(opt->map_mode==WORLD_MAP_INFINITE?opt->columns:opt->columns/2);
    if (districts>(uint32_t)cells || districts>(io.limit-io.bytes)/6) io.ok=false;
    uint16_t *annexed=w && io.ok && districts?calloc((size_t)cells,sizeof(*annexed)):NULL;
    if (w && districts && !annexed) io.ok=false;
    int prior=-1;
    for (uint32_t i=0;i<districts && io.ok;i++) {
        int cell=qlcg_io_i32(&io,0);
        unsigned owner=(unsigned)qlcg_io_uint(&io,0,2);
        if (cell<=prior || cell>=cells || owner>=MAX_FACTIONS || !owners[owner][0]) {io.ok=false;break;}
        prior=cell;
        if (annexed) annexed[cell]=(uint16_t)(owner+1);
    }
    if (io.ok && ftell(file)==end) {
        if (w) {
            qlcg_armies_free(w);
            w->army_serial=serial;w->armies=first;
            free(w->annex_owners);w->annex_owners=annexed;
        }
        return true;
    }
    while (first) {
        QlcgArmy *next=first->next;
        free(first);first=next;
    }
    free(annexed);
    return false;
}

bool qlcg_armies_restore(MacroWorld *w) {
    for (QlcgArmy *a=w->armies;a;a=a->next) {
        if (a->exile) {
            if (!qlcg_doll_member(w,-1,a->leader)) return false;
        } else {
            QlcgDollLifeCamp *camp=(QlcgDollLifeCamp *)qlcg_doll_life_camp_at(w,a->faction);
            if (!camp || (a->members&~camp->active_slots) || (a->members&qlcg_doll_away(camp))) return false;
            const QlcgDollLifeResident *leader=qlcg_doll_member(w,a->faction,a->leader);
            if (a->leader && (!leader || !(a->members&(1u<<leader->slot)))) return false;
            for (int i=0;i<2;i++) if (a->officers[i]) {
                const QlcgDollLifeResident *officer=qlcg_doll_member(w,a->faction,a->officers[i]);
                if (!officer || !(a->members&(1u<<officer->slot))) return false;
            }
            camp->army_members|=a->members;
        }
        if (a->phase==ARMY_CAMPED && !qlcg_army_restore_camp(w,a)) {
            a->phase=a->returning?ARMY_RETURNING:ARMY_MARCHING;
            a->next_minute=w->life_minute;
        }
    }
    return true;
}
