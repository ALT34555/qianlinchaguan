#include "world_lot_internal.h"
#include "world_town.h"
#include "world_lot.h"
#include "systems/world/water/world_water_claims.h"
#include "systems/civilization/world_polity.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/surface/world_delta.h"
#include "systems/model/buildings/editor_buildings.h"
#include "world_claims.h"
#include "systems/world/world_infinite.h"
#include "systems/model/plants/plant_material.h"
#include "world_settlement.h"
#include "core/binary.h"
#include "core/math_util.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void qlcg_lot_free(MacroWorld *w) {
    w->territory_revision++;
    w->next_lot_expiry=0;
    free(w->zones);w->zones=NULL;w->zone_capacity=w->zone_count=0;
    free(w->lot_index);
    w->lot_index=NULL;w->lot_capacity=w->lot_count=w->spanning_lots=0;
    free(w->lots_by_faction);w->lots_by_faction=NULL;
    free(w->saved_materials);
    w->saved_materials=NULL;w->saved_material_count=w->saved_material_capacity=0;
    w->roof_finishes=(QlcgBuildingAppearance){0};w->roof_finish_revision++;
    w->seeding_lots=false;
    while(w->lots) {
        QlcgLotEntry *e=w->lots;w->lots=e->next;free(e->lot.parts);free(e);
    }
}

/* 坐标与角度采用定点小端厘米/厘度编码 */
static float fixed(QlCodec *io,float v,float units) {
    return (int16_t)qlcg_io_uint(io,(uint16_t)(int16_t)lroundf(v*units),2)/units;
}
static bool part_model_codec(QlCodec *io,QlcgSettlementPart *part,const QlcgLot *lot,int index,bool *tile) {
    const QlcgBuildingItem *item=io->reading?NULL:qlcg_building_item_from_handle(part->model);
    unsigned model=item?UINT16_MAX:(unsigned)part->model;
    QlcgRoofSpec roof_cell={0};
    if(item && item->subtype==QLCG_ITEM_ROOF_TILE && !qlcg_roof_uses_source_mesh(item->handle)) {
        int material=qlcg_roof_tile_material(item->handle);
        if(material<0 || !qlcg_building_roof_info(item->handle,&roof_cell) || !roof_cell.shape) return false;
        model=0x8000u|((unsigned)material<<8)|(roof_cell.face<<6)|roof_cell.column;
    }
    const unsigned extended_token=UINT16_MAX-1u;
    if(!io->reading && qlcg_extended_model_id(part->model)) model=extended_token;
    model=(unsigned)qlcg_io_uint(io,model,2);
    if(!io->ok) return false;
    if(model==extended_token) {
        unsigned offset=(unsigned)qlcg_io_uint(io,io->reading?0u:(unsigned)(part->model-LOT_UPLAND_UNIT_BASE),2);
        if(!io->ok || offset>=LOT_EARLY_MANOR_END-LOT_UPLAND_UNIT_BASE) return false;
        part->model=LOT_UPLAND_UNIT_BASE+(int)offset;
        *tile=false;
        return qlcg_extra_model(part->model)!=NULL;
    }
    *tile=(model&0xe000u)==0x8000u;
    if(*tile) {
        int parent=(int)qlcg_io_uint(io,part->parent,2);
        int row=(int)qlcg_io_uint(io,roof_cell.row,1);
        if(!io->ok || parent<0 || parent>=index || row>=64) return false;
        if(io->reading) {
            part->model=qlcg_roof_tile_style((model>>8)&31);
            part->parent=parent;
            if(part->model<0 || !qlcg_lot_roof_socket(lot->parts+parent,part,(model>>6)&3,model&63,row)) return false;
        }
        return true;
    }
    if(model!=UINT16_MAX) {
        if(model>=QLCG_BUILDING_ITEM_BASE && !qlcg_high_manor_id((int)model)) return false;
        part->model=(int)model;
        return true;
    }

    char id[QLCG_BUILDING_ITEM_ID_BYTES]={0};
    size_t size=item?strlen(item->model.id):0;
    if(!io->reading && (!size || size>=sizeof(id))) return false;
    if(item) memcpy(id,item->model.id,size);
    size=(size_t)qlcg_io_uint(io,size,1);
    if(!io->ok || !size || size>=sizeof(id)) return false;
    qlcg_io_bytes(io,id,size);
    if(!io->ok || memchr(id,0,size)) return false;
    if(io->reading) part->model=qlcg_building_item_handle(id);
    {
        unsigned w=0,h=0,d=0;
        QlcgRoofSpec roof={0};
        unsigned fitted=0;
        if(!io->reading && qlcg_building_item_fit_info(part->model,NULL,&w,&h,&d))
            fitted=qlcg_building_roof_info(part->model,&roof)?2:qlcg_building_foundation_info(part->model,NULL)?3:1;
        fitted=(unsigned)qlcg_io_uint(io,fitted,1);
        if(!io->ok || fitted>3) return false;
        if(fitted) {
            const QlcgBuildingItem *base=qlcg_building_item_from_handle(part->model);
            bool roof_style=base && base->category==QLCG_ITEM_ROOF;
            if(!io->reading && fitted==1 && roof_style) h=qlcg_building_item_roof_finish(part->model);
            w=(unsigned)qlcg_io_uint(io,w,2);
            h=(unsigned)qlcg_io_uint(io,h,2);
            d=(unsigned)qlcg_io_uint(io,d,2);
            if(!io->ok) return false;
            if(fitted==2) {
                roof.width=(uint16_t)w;roof.height=(uint16_t)h;roof.depth=(uint16_t)d;
                roof.eave=(uint16_t)qlcg_io_uint(io,roof.eave,2);
                roof.shape=(uint8_t)qlcg_io_uint(io,roof.shape,1);
                roof.face=(uint8_t)qlcg_io_uint(io,roof.face,1);
                roof.column=(uint8_t)qlcg_io_uint(io,roof.column,1);
                roof.row=(uint8_t)qlcg_io_uint(io,roof.row,1);
                if(!io->reading && roof.finish>63) return false;
                /* 高六位保存屋面饰面。 */
                unsigned mode=roof.manual|((unsigned)roof.finish<<2);
                mode=(unsigned)qlcg_io_uint(io,mode,1);
                roof.manual=(uint8_t)(mode&3);roof.finish=(uint8_t)(mode>>2);
                if(!io->ok) return false;
                if(io->reading) part->model=qlcg_building_roof_fitted(part->model,roof);
            } else if(fitted==3) {
                QlcgFoundationSpec foundation={.width=(uint16_t)w,.depth=(uint16_t)d,.lift=(uint16_t)h};
                if(!io->reading && !qlcg_building_foundation_info(part->model,&foundation)) return false;
                foundation.drop=(uint16_t)qlcg_io_uint(io,foundation.drop,2);
                if(io->reading && io->ok) part->model=qlcg_building_foundation_fitted(part->model,foundation);
            } else {
                if(roof_style) {
                    unsigned finish=h;h=0;
                    if(io->reading && finish) {
                        part->model=qlcg_building_item_fitted(part->model,finish,0,0);
                        if(part->model<0) return false;
                    }
                }
                if(io->reading) part->model=qlcg_building_item_fitted(part->model,w,h,d);
            }
            return part->model>=QLCG_BUILDING_ITEM_BASE;
        }
    }
    return part->model>=QLCG_BUILDING_ITEM_BASE;
}

static bool saved_material_codec(QlCodec *io,QlcgSavedMaterial *material) {
    material->material=(uint8_t)qlcg_io_uint(io,material->material,1);
    material->controls=(uint32_t)qlcg_io_uint(io,material->controls,4);
    material->texture_depth=(uint8_t)qlcg_io_uint(io,material->texture_depth,1);
    return io->ok && qlcg_saved_material_valid(*material);
}

static bool appearance_codec(QlCodec *io,QlcgBuildingAppearance *appearance) {
    uint32_t mask=(uint32_t)qlcg_io_uint(io,appearance->mask,4);
    if (!io->ok || !mask || (mask >> QLCG_BMAT_COUNT)) return false;
    for (int i=0;i<QLCG_BMAT_COUNT;i++) if (mask & (1u<<i)) {
        QlcgSurfaceFinish value=qlcg_io_uint(io,(uint32_t)appearance->slots[i],4);
        uint8_t depth=appearance->texture_depths[i];
        if(value&QLCG_FINISH_CUSTOM) {
            uint64_t controls=qlcg_io_uint(io,appearance->slots[i]>>32,4);
            value|=controls<<32;
            depth=(uint8_t)qlcg_io_uint(io,depth,1);
        }
        if (!io->ok || !value || !qlcg_surface_assign_with_depth(appearance,i,value,depth)) return false;
    }
    return true;
}

static bool planting_key_codec(QlCodec *io,char text[QLCG_LOT_PLANT_ID_BYTES],const char *source) {
    size_t source_length=source?strlen(source):0;
    if(!io->reading && (!source_length || source_length>=QLCG_LOT_PLANT_ID_BYTES)) return false;
    size_t length=(size_t)qlcg_io_uint(io,source_length,1);
    if(!io->ok || !length || length>=QLCG_LOT_PLANT_ID_BYTES) return false;
    if(!io->reading) memcpy(text,source,length);
    qlcg_io_bytes(io,text,length);
    text[length]=0;
    return io->ok && !memchr(text,0,length);
}

static bool plantings_codec(QlCodec *io,QlcgSettlementPart *part) {
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    unsigned count=(unsigned)qlcg_io_uint(io,part->planting_count,1);
    if(!io->ok || !model || !count || count>QLCG_PART_PLANTINGS) return false;
    if(!io->reading && !qlcg_lot_internal_valid_plantings(part)) return false;
    if(io->reading && !qlcg_plant_species_count() && !qlcg_plant_material_init()) return false;
    for(unsigned i=0;i<count;i++) {
        QlcgPartPlanting p=part->planting[i];
        char name[QLCG_LOT_PLANT_ID_BYTES],species[QLCG_LOT_PLANT_ID_BYTES];
        if(!planting_key_codec(io,name,io->reading?NULL:model->sockets[p.socket].name) ||
           !planting_key_codec(io,species,io->reading?NULL:qlcg_plant_species_id((int)p.species-1))) return false;
        if(!io->reading) continue;
        int slot=-1;
        for(int j=0;j<model->socket_count;j++) if(!strcmp(model->sockets[j].name,name)) {
            if(slot>=0) return false;
            slot=j;
        }
        int index=qlcg_plant_species_index(species);
        if(index<0 || !qlcg_lot_planting_set(part,slot,index) || part->planting_count!=i+1) return false;
    }
    return true;
}

static bool lot_codec(QlCodec *io,QlcgLotEntry *e) {
    QlcgLot *l=&e->lot;
    e->cx=qlcg_io_i32(io,e->cx);e->cz=qlcg_io_i32(io,e->cz);
    e->faction=qlcg_io_i32(io,e->faction);
    e->expires=qlcg_io_f64(io,e->expires);
    if (!isfinite(e->expires) || e->expires<0 || e->faction < -1 ||
        ((e->faction==-1)!=(e->expires>0))) return false;
    {
        l->parcel_count=(unsigned)qlcg_io_uint(io,l->parcel_count,1);
        if(l->parcel_count>QLCG_PARCELS_PER_CELL) return false;
        for(unsigned i=0;i<l->parcel_count;i++) {
            QlcgParcel *p=l->parcels+i;
            p->x=(int)qlcg_io_uint(io,p->x+QLCG_PARCEL_MAX+16,2)-QLCG_PARCEL_MAX-16;
            p->z=(int)qlcg_io_uint(io,p->z+QLCG_PARCEL_MAX+16,2)-QLCG_PARCEL_MAX-16;
            p->width=(int)qlcg_io_uint(io,p->width,2);p->depth=(int)qlcg_io_uint(io,p->depth,2);
            p->type=(int)qlcg_io_uint(io,p->type,2);
            p->assignee=(uint32_t)qlcg_io_uint(io,p->assignee,4);
            if(p->type==LOT_PRESET) {
                p->pack=(uint8_t)qlcg_io_uint(io,p->pack,1);
                p->turn=(uint8_t)qlcg_io_uint(io,p->turn,1);
                p->seed=(uint32_t)qlcg_io_uint(io,p->seed,4);
            }
        }
    }
    /* 最高位标记含网格槽与地基标志的记录 */
    unsigned rectangle=(l->extra_x || l->extra_z)?0x4000u:0;
    unsigned code=(unsigned)qlcg_io_uint(io,(unsigned)l->type|0x8000u|rectangle,2);
    if(code&0x4000u) {
        unsigned size=(unsigned)qlcg_io_uint(io,l->extra_x|(l->extra_z<<4),1);
        unsigned offset=(unsigned)qlcg_io_uint(io,l->offset_x|(l->offset_z<<4),1);
        l->extra_x=size&15;l->extra_z=size>>4;l->offset_x=offset&15;l->offset_z=offset>>4;
    }
    if(!(code&0x8000u)) return false;
    l->type=(int)(code&0x3fffu);l->pack=(int)qlcg_io_uint(io,l->pack,1);
    l->turn=(int)qlcg_io_uint(io,l->turn,1);l->seed=(uint32_t)qlcg_io_uint(io,l->seed,4);
    l->flag_moved=qlcg_io_bool(io,l->flag_moved);l->flag_x=fixed(io,l->flag_x,100);l->flag_z=fixed(io,l->flag_z,100);
    qlcg_io_string(io,l->crop,sizeof(l->crop));
    unsigned camp=(unsigned)qlcg_io_uint(io,(unsigned)l->has_chair|((unsigned)l->natural_camp<<1)|((unsigned)l->farm_sown<<2)|((unsigned)(l->flag_phase!=0)<<3),1);
    if (camp>15) return false;
    if (camp&8) {
        unsigned phase=(unsigned)qlcg_io_uint(io,l->flag_phase|(l->flag_underlay_land?128u:0)|(l->flag_default_camp?64u:0),1);
        l->flag_underlay_land=(phase&128u)!=0;
        l->flag_default_camp=(phase&64u)!=0;
        l->flag_phase=(uint8_t)(phase&63u);
        l->flag_level=(uint8_t)qlcg_io_uint(io,l->flag_level,1);
        l->flag_complete_day=qlcg_io_f64(io,l->flag_complete_day);
        if (!l->flag_phase || e->faction<0) return false;
    }
    l->farm_sown=(camp&4)!=0;
    if (l->farm_sown) {
        l->farm_sown_day=qlcg_io_i32(io,l->farm_sown_day);
        if (!qlcg_lot_farm_type(l) || l->farm_sown_day==INT_MIN) return false;
    }
    l->has_chair=(camp&1)!=0;l->natural_camp=(camp&2)!=0;
    if (l->natural_camp) l->camp_yaw=qlcg_io_f32(io,l->camp_yaw);
    if (l->has_chair) {
        l->chair_x=qlcg_io_f32(io,l->chair_x);l->chair_z=qlcg_io_f32(io,l->chair_z);
        l->chair_yaw=qlcg_io_f32(io,l->chair_yaw);
    }
    l->farm_frozen=qlcg_io_bool(io,l->farm_frozen);
    if (l->farm_frozen) {
        l->farm_yaw=qlcg_io_f32(io,l->farm_yaw);
        l->farm_stage=(uint8_t)qlcg_io_uint(io,l->farm_stage,1);
        l->farm_season=(uint8_t)qlcg_io_uint(io,l->farm_season,1);
        if (!qlcg_lot_farm_type(l) || l->farm_season>3 || l->farm_stage>15) return false;
    }
    l->count=(int)qlcg_io_uint(io,l->count,2);
    if(io->reading && l->count) {
        if(!io->ok || (io->limit-io->bytes)/6<(unsigned)l->count) return false;
        l->parts=calloc(l->count,sizeof(*l->parts));
        if(!l->parts) return false;
    }
    for(int i=0;io->ok && i<l->count;i++) {
        QlcgSettlementPart p=l->parts[i];
        if (!io->reading && p.planned) return false;
        bool tile;
        if(!part_model_codec(io,&p,l,i,&tile)) return false;
        if(!tile) {
            p.parent=(int)qlcg_io_uint(io,p.parent+1,2)-1;
            p.x=fixed(io,p.x,100);p.y=fixed(io,p.y,100);p.z=fixed(io,p.z,100);
            p.yaw=fixed(io,remainderf(p.yaw,6.28318530718f),5729.577951f);
            p.scale=fixed(io,p.scale,1000);
            unsigned slot=(unsigned)qlcg_io_uint(io,p.slot<0?255u:(unsigned)p.slot,1);
            p.slot=slot==255?-1:(int)slot;
        }
        {
            unsigned flags=(unsigned)qlcg_io_uint(io,p.flags|(p.work_total?8u:0u)|(p.appearance.mask?16u:0u)|
                (p.planting_count?32u:0u)|(p.primary_entrance?128u:0u),1);
            p.flags=flags&(7u|QLCG_PART_SURFACE);
            p.primary_entrance=(flags&128u)!=0;
            if (p.flags&QLCG_PART_ANCHOR) {
                p.base_y=qlcg_io_f32(io,p.base_y);p.slope_x=qlcg_io_f32(io,p.slope_x);p.slope_z=qlcg_io_f32(io,p.slope_z);
            }
            if (flags&8u) {
                p.work_total=(uint16_t)qlcg_io_uint(io,p.work_total,2);
                p.work_left=(uint16_t)qlcg_io_uint(io,p.work_left,2);
                if (!p.work_total || p.work_left>p.work_total) return false;
            }
            if ((flags&16u) && !appearance_codec(io,&p.appearance)) return false;
            if ((flags&32u) && (l->type!=LOT_CUSTOM || !plantings_codec(io,&p))) return false;
        }
        if(io->reading) l->parts[i]=p;
    }
    return io->ok && qlcg_lot_internal_valid(l);
}
bool qlcg_lot_write(FILE *file,const MacroWorld *w) {
    long start=qlcg_section_begin_ver(file,QLCG_LOT_SECTION_MAGIC,QLCG_LOT_SECTION_VERSION);
    if(start<0) return false;
    QlCodec io=qlcg_codec(file,false,QLCG_FILE_LIMIT);
    QlcgBuildingAppearance finishes=w->roof_finishes;
    qlcg_io_bool(&io,finishes.mask!=0);
    if(finishes.mask && !appearance_codec(&io,&finishes)) return false;
    {
        qlcg_io_uint(&io,w->saved_material_count,2);
        for(unsigned i=0;i<w->saved_material_count;i++) {
            QlcgSavedMaterial material=w->saved_materials[i];
            if(!saved_material_codec(&io,&material)) return false;
        }
    }
    {
        qlcg_io_uint(&io,w->zone_count,4);
        for(int i=0;i<w->zone_count;i++) {
            QlcgZone z=w->zones[i];
            qlcg_io_i32(&io,z.cx);qlcg_io_i32(&io,z.cz);
            qlcg_io_uint(&io,z.faction,2);qlcg_io_uint(&io,z.purpose,1);
        }
        if(!io.ok) return false;
    }
    for(const QlcgLotEntry *e=w->lots;e;e=e->next) {
        QlcgLotEntry copy=*e;
        if(!lot_codec(&io,&copy)) return false;
    }
    return qlcg_section_finish(file,start);
}
bool qlcg_lot_read(FILE *file,long limit,MacroWorld *w) {
    long end;
    uint32_t version;
    if(!qlcg_section_open_ver(file,QLCG_LOT_SECTION_MAGIC,limit,QLCG_LOT_SECTION_VERSION,&version,&end) ||
       version!=QLCG_LOT_SECTION_VERSION) return false;
    return qlcg_lot_read_payload(file,end,w);
}

bool qlcg_lot_read_payload(FILE *file,long end,MacroWorld *w) {
    long start=ftell(file);
    if (start<0 || end<start || end>QLCG_FILE_LIMIT) return false;
    QlCodec io=qlcg_codec(file,true,end-start);
    QlcgBuildingAppearance finishes={0};
    if(qlcg_io_bool(&io,false) && !appearance_codec(&io,&finishes)) return false;
    unsigned materials=(unsigned)qlcg_io_uint(&io,0,2);
    if(!io.ok || materials>(io.limit-io.bytes)/6) return false;
    QlcgSavedMaterial *palette=w && materials?malloc(materials*sizeof(*palette)):NULL;
    if(w && materials && !palette) return false;
    for(unsigned i=0;i<materials;i++) {
        QlcgSavedMaterial material={0};
        if(!saved_material_codec(&io,&material)) {free(palette);return false;}
        if(palette) palette[i]=material;
    }
    unsigned zones=(unsigned)qlcg_io_uint(&io,0,4);
    if(!io.ok || zones>QLCG_MAX_CHUNK_CLAIMS || zones>(io.limit-io.bytes)/11) {free(palette);return false;}
    QlcgZone *zone_data=zones?malloc(zones*sizeof(*zone_data)):NULL;
    if(zones && !zone_data) {free(palette);return false;}
    for(unsigned i=0;i<zones;i++) {
        QlcgZone *z=zone_data+i;
        z->cx=qlcg_io_i32(&io,0);z->cz=qlcg_io_i32(&io,0);
        z->faction=(int)qlcg_io_uint(&io,0,2);z->purpose=(int)qlcg_io_uint(&io,0,1);
        if(!io.ok || z->faction>=MAX_FACTIONS || !z->purpose || z->purpose>=LAND_PURPOSE_COUNT ||
           (i && (z[-1].cz>z->cz || (z[-1].cz==z->cz && z[-1].cx>=z->cx)))) {free(zone_data);free(palette);return false;}
    }
    QlcgLotEntry *head=NULL,**tail=&head,*prev=NULL;
    bool ok=true;int count=0;
    while(io.bytes<io.limit && ok) {
        QlcgLotEntry *e=calloc(1,sizeof(*e));
        if(!e) {ok=false;break;}
        *tail=e;tail=&e->next;e->prev=prev;
        ok=++count<=QLCG_MAX_CHUNK_CLAIMS && lot_codec(&io,e) && e->faction<MAX_FACTIONS &&
           (!prev || prev->cz<e->cz || (prev->cz==e->cz && prev->cx<e->cx));
        if(ok && w) {
            const QlcgChunkClaim *claim=qlcg_claims_at(w,e->cx,e->cz);
            if (e->faction==-1) ok=!claim;
            else if (e->faction>=w->faction_count || !w->factions[e->faction].active) ok=false;
            else if (w->factions[e->faction].provisional) {
                const TerritoryFaction *f=w->factions+e->faction;
                int x=e->cx;
                ok=qlcg_claims_canonical(w,&x,e->cz) && e->cx==x && x==f->cx && e->cz==f->cz &&
                    e->lot.type==LOT_FLAG && (e->lot.flag_phase==QLCG_FLAG_BARE || e->lot.flag_phase==QLCG_FLAG_BUILDING);
            } else ok=qlcg_district_owner(w,e->cx,e->cz)==e->faction &&
                (!e->lot.flag_phase || (claim && claim->type==QLCG_CENTER_CHUNK));
        }
        prev=e;
    }
    if(ok && io.ok && w) {qlcg_lot_free(w);w->lots=head;head=NULL;w->next_lot_expiry=0;
        w->zones=zone_data;zone_data=NULL;w->zone_count=w->zone_capacity=(int)zones;
        w->saved_materials=palette;palette=NULL;
        w->saved_material_count=w->saved_material_capacity=materials;
        w->roof_finishes=finishes;
        w->lot_count=(size_t)count;
        qlcg_lot_reserve(w,w->lot_count);
        qlcg_lot_internal_link_predecessors(w);
        for (QlcgLotEntry *e=w->lots;e;e=e->next) {
            w->spanning_lots+=e->lot.extra_x || e->lot.extra_z;
            if (e->expires>0 && (!w->next_lot_expiry || e->expires<w->next_lot_expiry)) w->next_lot_expiry=e->expires;
        }
    }
    free(zone_data);free(palette);
    while(head) {QlcgLotEntry *next=head->next;free(head->lot.parts);free(head);head=next;}
    return ok && io.ok;
}

bool qlcg_lot_restore_founding_sites(MacroWorld *w) {
    bool changed=false;
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!f->active) continue;
        QlcgLotEntry *entry=qlcg_lot_internal_find(w,f->cx,f->cz);
        if (f->provisional && (!entry || entry->faction!=i)) return false;
        if (!f->legacy_site_status) continue;
        f->legacy_site_status=false;
        if (!entry || entry->faction!=i || entry->lot.type!=LOT_FLAG) continue;
        const QlcgLot *lot=&entry->lot;
        if (lot->flag_phase!=QLCG_FLAG_BARE &&
            (lot->flag_phase!=QLCG_FLAG_BUILDING || lot->flag_level>0 || lot->flag_default_camp)) continue;
        f->provisional=true;
        f->parent_uid[0]=0;
        qlcg_claims_remove_faction(w,i,qlcg_terrain_edit_day(w->life_minute*60000.));
        qlcg_claims_refresh_center_cell(w,f->flag_cell);
        qlcg_water_remove_faction(w,i);
        qlcg_polity_forget_faction(w,f->uid);
        qlcg_governance_forget(w,f->uid);
        f->policies_declared=f->policies_enabled=0;
        f->governance=(QlcgGovernanceProfile){.founded_by_caravan=f->governance.founded_by_caravan};
        changed=true;
    }
    if (!changed) return true;
    double expires=fmax(0.,w->life_minute/1440.)+QLCG_TERRAIN_KEEP_DAYS;
    for (QlcgLotEntry *e=w->lots;e;e=e->next) {
        const TerritoryFaction *f=e->faction>=0?w->factions+e->faction:NULL;
        if (!f || !f->provisional || (e->cx==f->cx && e->cz==f->cz)) continue;
        e->faction=-1;e->expires=expires;
        if (!w->next_lot_expiry || expires<w->next_lot_expiry) w->next_lot_expiry=expires;
    }
    qlcg_lot_internal_rebuild_factions(w);
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        const TerritoryFaction *parent=qlcg_polity_find_faction(w,f->parent_uid);
        if (parent && parent->provisional) f->parent_uid[0]=0;
    }
    if (!qlcg_polity_derive(w->factions,w->faction_count)) return false;
    qlcg_polity_summary(w);
    return qlcg_polity_jurisdictions(w);
}
