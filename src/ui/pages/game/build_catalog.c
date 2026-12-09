#include "build_workspace.h"
#include "systems/dolls/doll_life.h"
#include "systems/model/plants/plant_material.h"
#include "systems/model/rocks/rock_def.h"
#include <math.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const char *brushes[]={"抬升地面","降低地面","平滑坡面","整平用地","框选平整","挖池引水","填水造陆","加密草皮","清理草皮",
    "青石板","夯土","白沙","黄沙","溪砾","耕土"};
static const char *templates[]={"随机合院","二房一院","三房合院","四房大宅"};
static const char *const purposes[]={"未定用途","住宅","农业","商业","工坊","公共用地"};
static const char *const custom_lots[]={
    "自定义用地","自定义住宅","自定义农田","自定义商业用地","自定义工坊","自定义公共用地"
};
static const char *const roads[]={"泥土小路","黄泥小路","石板小路","沙土小路","泥土马路","碎石马路","石板马路","沙石马路"};
uint32_t build_purpose_color(int purpose,unsigned alpha) {
    uint32_t rgb=qlcg_land_purpose_rgb(purpose);
    return ui_rgba((rgb>>16)&255,(rgb>>8)&255,rgb&255,(uint8_t)alpha);
}
const char *build_style_name(int style) {
    return qlcg_lot_tent_half(style)>0?tr(qlcg_lot_style_id(style)):qlcg_lot_style_name(style);
}
bool build_card_selected(BuildCard card);

static int card_model(BuildCard card) {
    return build_card_selected(card)?build.model:card.model?card.model:card.value;
}

void build_choose_card(BuildCard c) {
    if(!build.mode) build.plan_assign=false;
    if(c.kind==CAT_ZONE) {build_set_action(B_ZONE);build.purpose=c.value;return;}
    if(c.kind==CAT_ROAD) {build_set_action(B_ROAD);build.road_style=c.value;return;}
    int model=c.model?c.model:c.value;
    if (c.kind==CAT_MODEL && c.model && build.action==B_PLACE && build_card_selected(c)) {
        int next=qlcg_building_item_next_spec(build.model);
        if (next<0 || next==build.model) return;
        model=next;
    }
    build_set_action(B_PLACE);
    build.copy_appearance=(QlcgBuildingAppearance){0};
    build.copy_planting_count=0;
    build.copy_scale=1;build.manual_yaw=false;
    switch(c.kind) {
    case CAT_MODEL: {
        build.model=model;
        int pane=qlcg_building_window_pane_material(model);
        if(pane>=0)
            qlcg_surface_assign(&build.copy_appearance,QLCG_BMAT_GLASS,qlcg_surface_replace(0,QLCG_BMAT_GLASS,pane));
        unsigned cm[4];
        if(!qlcg_building_roof_info(model,NULL) && !qlcg_building_foundation_info(model,NULL) && build_frame_target(cm,NULL)>=0) {
            for(int axis=0;axis<3;axis++) cm[axis]=(unsigned)qlcg_clampi((int)(cm[axis]+50)/100,1,32)*100u;
            int fitted=qlcg_building_item_fitted(model,cm[0],cm[1],cm[2]);
            if(fitted>=0) build.model=fitted;
        }
        break;
    }
    case CAT_LOT:
        build.lot_type=c.value<0?LOT_PRESET:c.value;
        if(c.value==LOT_CUSTOM) build.lot_purpose=c.land;
        if(c.value<0) build.pack=-1-c.value;
        break;
    case CAT_FARM: build.crop=c.value;build.lot_type=c.land;break;
    case CAT_BRUSH: build.prop=0;build.brush_tool=c.value>=LOT_PAINT?LOT_PAINT:c.value;build.material=c.value>=LOT_PAINT?1+c.value-LOT_PAINT:0;break;
    case CAT_PLANT: build.prop=CHD_PROP_PLANT_BASE+c.value;break;
    case CAT_ROCK: build.prop=CHD_PROP_ROCK_BASE+c.value;break;
    case CAT_FLAG: build.action=B_FLAG;break;
    case CAT_TEMPLATE: build.action=B_TEMPLATE;build.rooms=c.value;break;
    }
}
bool build_card_selected(BuildCard c) {
    if(c.kind==CAT_ZONE) return build.action==B_ZONE && build.purpose==c.value;
    if(c.kind==CAT_ROAD) return build.action==B_ROAD && build.road_tool==ROAD_DRAW && build.road_style==c.value;
    if(c.kind==CAT_TEMPLATE) return build.action==B_TEMPLATE && build.rooms==c.value;
    if(c.kind==CAT_FLAG) return build.action==B_FLAG;
    if(build.action!=B_PLACE && !build_surface_tool()) return false;
    switch(c.kind) {
    case CAT_MODEL: {
        if (qlcg_building_item_card_handle(build.model)!=c.value) return false;
        int level=build.faction?build.faction->level:0;
        return !c.model || qlcg_building_item_available(qlcg_building_item_from_handle(build.model),level);
    }
    case CAT_LOT:
        if(c.value<0) return build.lot_type==LOT_PRESET && build.pack==-1-c.value;
        return build.lot_type==c.value && (c.value!=LOT_CUSTOM || build.lot_purpose==c.land);
    case CAT_FARM:return build.lot_type==c.land && build.crop==c.value;
    case CAT_PLANT:return build.prop==CHD_PROP_PLANT_BASE+c.value;
    case CAT_ROCK:return build.prop==CHD_PROP_ROCK_BASE+c.value;
    case CAT_BRUSH:return !build.prop && c.value==(build.brush_tool==LOT_PAINT?LOT_PAINT+build.material-1:build.brush_tool);
    default:return false;
    }
}
typedef struct {
    BuildCard *cards;
    int start,visible,count;
} CatalogPage;

static bool matches_search(const char *name) {
    if (!workspace.search[0]) return true;
    if (!name || !name[0]) return false;
    const char *needle = workspace.search;
    size_t nlen = strlen(needle);
    for (const char *p = name; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nlen) return true;
    }
    return false;
}

static void add_card(CatalogPage *page,BuildCard card) {
    if (workspace.search[0] && !matches_search(qlcg_i18n_content_text(card.name))) return;
    int index=page->count++-page->start;
    if (index>=0 && index<page->visible) page->cards[index]=card;
}

typedef struct {
    int level,size,start[QLCG_ITEM_KIND_COUNT],count[QLCG_ITEM_KIND_COUNT];
    int *indices;
    bool ready;
} ItemCatalog;

static bool catalog_available(const QlcgBuildingItem *item,int level) {
    if(!qlcg_building_item_available(item,level)) return false;
    return item->category!=QLCG_ITEM_ROOF || qlcg_roof_uses_source_mesh(item->handle) ||
        qlcg_roof_tile_style(qlcg_roof_tile_material(item->handle))==item->handle;
}

static const ItemCatalog *item_catalog(int level) {
    static ItemCatalog items;
    int size=qlcg_building_item_count();
    if (items.ready && items.level==level && items.size==size) return &items;
    items.level=level;
    items.size=size;
    int *buffer=realloc(items.indices,(size_t)size*4*sizeof(*buffer));
    items.ready=buffer!=NULL;
    if (!buffer) return &items;
    items.indices=buffer;
    int *visible=buffer+3*size, count=0;
    memset(items.count,0,sizeof(items.count));
    for (int i=0;i<size;i++) {
        const QlcgBuildingItem *item=qlcg_building_item_at(i);
        if (!catalog_available(item,level)) continue;
        visible[count++]=i;
        items.count[item->category]++;
        if (item->subtype) items.count[item->subtype]++;
        if(item->category!=QLCG_ITEM_ROOF_DECOR && qlcg_roof_ornament_role(item->handle)) items.count[QLCG_ITEM_ROOF_DECOR]++;
    }
    int total=0, cursor[QLCG_ITEM_KIND_COUNT];
    for (int kind=0;kind<QLCG_ITEM_KIND_COUNT;kind++) {
        items.start[kind]=cursor[kind]=total;
        total+=items.count[kind];
    }
    for (int i=0;i<count;i++) {
        const QlcgBuildingItem *item=qlcg_building_item_at(visible[i]);
        buffer[cursor[item->category]++]=visible[i];
        if (item->subtype) buffer[cursor[item->subtype]++]=visible[i];
        if(item->category!=QLCG_ITEM_ROOF_DECOR && qlcg_roof_ornament_role(item->handle))
            buffer[cursor[QLCG_ITEM_ROOF_DECOR]++]=visible[i];
    }
    return &items;
}

static BuildCard item_card(const QlcgBuildingItem *item) {
    if(item->category==QLCG_ITEM_ROOF) {
        bool modeled=qlcg_roof_uses_source_mesh(item->handle);
        int material=qlcg_roof_tile_material(item->handle);
        return (BuildCard){.kind=CAT_MODEL,.value=item->handle,
            .name=modeled?item->model.name:build_material_label(material),.model=qlcg_building_roof_sample(item->handle)};
    }
    return (BuildCard){.kind=CAT_MODEL,.value=item->handle,.name=item->model.name,.model=item->handle};
}

static void catalog_items(CatalogPage *page,int level) {
    int group=build.filter;
    if (group<=QLCG_ITEM_NONE || group>=QLCG_ITEM_KIND_COUNT) return;
    const ItemCatalog *items=item_catalog(level);
    if (items->ready && workspace.search[0]) {
        for (int i=0;i<items->count[group];i++) {
            const QlcgBuildingItem *item=qlcg_building_item_at(items->indices[items->start[group]+i]);
            add_card(page,item_card(item));
        }
        return;
    }
    if (!items->ready) {
        for (int i=0;i<items->size;i++) {
            const QlcgBuildingItem *item=qlcg_building_item_at(i);
            if ((item->category==group || item->subtype==group || (group==QLCG_ITEM_ROOF_DECOR && qlcg_roof_ornament_role(item->handle))) && catalog_available(item,level))
                add_card(page,item_card(item));
        }
        return;
    }
    int offset=page->count-page->start,n=items->count[group];
    int first=qlcg_clampi(-offset,0,n),end=qlcg_clampi(page->visible-offset,0,n);
    for(int i=first;i<end;i++) {
        const QlcgBuildingItem *item=qlcg_building_item_at(items->indices[items->start[group]+i]);
        page->cards[offset+i]=item_card(item);
    }
    page->count+=n;
}

static int compare_model_id(const void *key,const void *row) {
    return strcmp(key,*(const char *const *)row);
}

static bool standalone_preset_door(const QlcgBuildingModel *model) {
    static const char *const covered[]={
        "",
#include "systems/model/buildings/items/catalog_source_doors.inc"
    };
    return model->kind==QLCG_BUILDING_DOOR &&
        !bsearch(model->id,covered,sizeof(covered)/sizeof(*covered),sizeof(*covered),compare_model_id);
}

static void catalog_farms(CatalogPage *page) {
    for(int i=0;i<qlcg_crop_type_count();i++) {
        const QlcgCropType *c=qlcg_crop_type_at(i);
        const QlcgFarmlandType *type=qlcg_farmland_type_find(c->farmland_id);
        if(!c->selectable || !type || !qlcg_chunk_is_farm(type->chunk_type)) continue;
        add_card(page,(BuildCard){CAT_FARM,i,c->name,type->chunk_type});
        if(type->chunk_type==QLCG_CHUNK_PADDY) add_card(page,(BuildCard){CAT_FARM,i,c->name,QLCG_CHUNK_TERRACE});
    }
    const char *garden[]={"yao.qiancao","nong.zisu","nong.dadou"};
    for(int i=0;i<3;i++) {
        int species=qlcg_plant_species_index(garden[i]);
        const PdSpecies *sp=qlcg_pd_species_by_id(garden[i]);
        if(species>=0 && sp) add_card(page,(BuildCard){CAT_FARM,-1-species,sp->base.name,QLCG_CHUNK_GARDEN});
    }
}

static void catalog(CatalogPage *page) {
    const int level=build.faction?build.faction->level:0;
    if(!build.mode) {
        if(build.plan==PLAN_ZONE || build.action==B_ZONE) {
            for(int i=0;i<LAND_PURPOSE_COUNT;i++) add_card(page,(BuildCard){CAT_ZONE,i,purposes[i]});
            return;
        }
        if(build.plan==PLAN_ROAD || build.action==B_ROAD) {
            for(int i=0;i<8;i++) add_card(page,(BuildCard){CAT_ROAD,i,roads[i]});
            return;
        }
        if(build.plan==PLAN_TERRITORY) {
            if (build_flags_leader()) add_card(page,(BuildCard){CAT_FLAG,0,tr("build.moveCommunityCenter")});
            return;
        }
        int filter=workspace.parcel_filter;
        if ((!filter || filter==1) && !build.lot_filter) {
            if (build_flags_leader()) add_card(page,(BuildCard){CAT_FLAG,0,tr("build.moveCommunityCenter")});
            add_card(page,(BuildCard){CAT_LOT,LOT_CUSTOM,custom_lots[LAND_UNASSIGNED]});
            add_card(page,(BuildCard){CAT_LOT,LOT_LAND,"自然有主之地"});
        }
        for(int purpose=LAND_UNASSIGNED;purpose<LAND_PURPOSE_COUNT;purpose++) {
            if (build.lot_filter && build.lot_filter!=purpose) continue;
            if(purpose && (!filter || filter==1)) add_card(page,(BuildCard){CAT_LOT,LOT_CUSTOM,custom_lots[purpose],purpose});
            if(purpose==LAND_FARM && (!filter || filter==3)) catalog_farms(page);
            if((!filter || filter==2) && (purpose==LAND_UNASSIGNED || purpose==LAND_HOUSING || purpose==LAND_PUBLIC))
                for(int i=0;i<qlcg_lot_style_count();i++) if(qlcg_lot_style_available(i,level) &&
                    qlcg_parcel_required_purpose(LOT_PRESET,i)==purpose)
                    add_card(page,(BuildCard){CAT_LOT,-1-i,build_style_name(i)});
        }
    } else if(build.mode==BUILD_TERRAIN) {
        if(build.filter==0) for(int i=0;i<sizeof(brushes)/sizeof(*brushes);i++)
            add_card(page,(BuildCard){CAT_BRUSH,i,brushes[i]});
        if(build.filter==1) for(int i=0;i<qlcg_plant_species_count();i++) {
            const PdSpecies *sp=qlcg_pd_species_by_id(qlcg_plant_species_id(i));
            add_card(page,(BuildCard){CAT_PLANT,i,sp&&sp->base.name?sp->base.name:qlcg_plant_species_id(i)});
        }
        if(build.filter==2) for(int i=0;i<qlcg_rock_count();i++)
            add_card(page,(BuildCard){CAT_ROCK,i,qlcg_rock_name(i)});
    } else {
        if(qlcg_lot_style_available(build.pack,level)) for(int ordinal=0;;ordinal++) {
            int i=qlcg_lot_style_unit(build.pack,ordinal);
            if(i<0) break;
            const QlcgBuildingModel *m=qlcg_lot_model(i);
            if ((build.filter==CATALOG_ROOMS && m && m->kind==QLCG_BUILDING_ROOM) ||
                (build.filter==CATALOG_YARDS && m && m->kind==QLCG_BUILDING_YARD) ||
                (build.filter==QLCG_ITEM_DOOR && m && standalone_preset_door(m)))
                add_card(page,(BuildCard){CAT_MODEL,i,m->name});
        }
        if(build.mode==BUILD_HOUSE && build.filter==CATALOG_TEMPLATES) {
            int style_level=qlcg_lot_style_level(build.pack);
            bool manor=qlcg_lot_manor_grid(build.pack)>0;
            for(int i=0;i<4;i++) {
                int rooms=i?i+1:0;
                if(!i || (manor?qlcg_lot_manor_has_rooms(build.pack,rooms):style_level<4))
                    add_card(page,(BuildCard){CAT_TEMPLATE,rooms,templates[i]});
            }
        }
        catalog_items(page,level);
    }
}

int build_template_price(int pack,int rooms) {
    typedef struct { bool valid;int pack,rooms,price;uint32_t seed; } Quote;
    static Quote quotes[128];
    Quote *q=&quotes[((unsigned)pack*5u+(unsigned)rooms)%128];
    if (!q->valid || q->pack!=pack || q->rooms!=rooms || q->seed!=build.seed) {
        QlcgLot lot={0};
        int price=build_make_template(&lot,pack,build.seed,0,rooms)?qlcg_lot_price(&lot):0;
        free(lot.parts);
        *q=(Quote){true,pack,rooms,price,build.seed};
    }
    return q->price;
}

void build_catalog_page(BuildCard *cards,int start,int visible,int *count) {
    CatalogPage page={cards,start,visible,0};
    catalog(&page);
    *count=page.count;
}

enum { CATALOG_DRAG_ASSIGNEES=2 };

void build_catalog_scroll(UiContext *ui,UiRect body,UiRect track,float total,float u,int target,float *offset) {
    float max=fmaxf(0,total-body.h);
    float thumb=fminf(track.h,fmaxf(18*u,track.h*body.h/fmaxf(1,total)));
    bool on_track=build_hit(ui,track),over=build_hit(ui,body) || on_track;
    if (over && ui->wheel_delta) *offset-=ui->wheel_delta*.40f*u;
    if (ui->mouse_pressed && over) {
        build.catalog_thumb=on_track;
        build.catalog_drag=(on_track || ui->pointer_touch)?target:0;
        build.catalog_drag_y=(float)ui->mouse_y;
        build.catalog_moved=false;
    }
    if (build.catalog_drag==target && ui->mouse_down && !ui_pointer_blocked(ui)) {
        float y=(float)ui->mouse_y,dy=y-build.catalog_drag_y;
        if (build.catalog_thumb && max>0) *offset=max*(y-track.y-thumb*.5f)/fmaxf(1,track.h-thumb);
        else if (build.catalog_moved || fabsf(dy)>4*u) {
            *offset-=dy;build.catalog_drag_y=y;build.catalog_moved=true;
        }
    }
    if (!ui->mouse_down) build.catalog_drag=0;
    *offset=qlcg_clampf(*offset,0,max);
    if (max>0) {
        float x=track.x+track.w*.33f,w=track.w*.42f;
        ui_draw_rect(ui,x,track.y,w,track.h,tk_of(ui,QL_LINE_SOFT));
        ui_draw_rect(ui,x,track.y+(track.h-thumb)*(*offset)/max,w,thumb,tk_of(ui,QL_PRIMARY_UI));
    }
}

void build_assignment_rows(UiContext *ui,UiRect area,float u) {
    float height=fminf(26*u,area.h*.37f),gap=3*u;
    if(height<=0) return;
    if(build_button(ui,(UiRect){area.x,area.y,area.w,height},tr("doll.back"),BI_BACK,false)) {
        build.plan_assign=false;
        return;
    }
    area.y+=height+gap;area.h-=height+gap;
    if(area.h<=0) return;
    MacroWorld *home=build_material_owner();
    QlcgDollLifeCamp *camp=home?qlcg_doll_roster(home,build.faction->id,home->life_minute*60000.):NULL;
    uint32_t ids[QLCG_LIFE_RESIDENTS+1]={0};
    const QlcgDollLifeResident *residents[QLCG_LIFE_RESIDENTS+1]={0};
    int count=1;
    for(int i=0;camp && i<QLCG_LIFE_RESIDENTS;i++) if((camp->active_slots&(1u<<i)) && qlcg_doll_named(camp->residents+i)) {
        ids[count]=camp->residents[i].id;residents[count++]=camp->residents+i;
    }

    UiRect track={area.x+area.w-11*u,area.y,11*u,area.h};
    area.w-=15*u;
    build_catalog_scroll(ui,area,track,count*(height+gap)-gap,u,CATALOG_DRAG_ASSIGNEES,&build.plan_assign_scroll);
    bool blocked=ui->input_blocked;
    ui->input_blocked=blocked || build.catalog_moved;
    ui_clip_push(ui,area.x,area.y,area.w,area.h);
    for(int i=0;i<count;i++) {
        float y=area.y+i*(height+gap)-build.plan_assign_scroll;
        if(y+height<area.y || y>=area.y+area.h) continue;
        char name[72]="取消指派";
        if(residents[i]) qlcg_doll_display_name(residents[i],name,sizeof(name));
        if(build_button(ui,(UiRect){area.x,y,area.w,height},name,BI_NONE,ids[i]==build.parcel.assignee))
            build_assign_parcel(ids[i]);
    }
    ui_clip_pop(ui);
    ui->input_blocked=blocked;
}

void build_draw_status(UiContext *ui,UiRect box,float u) {
    if (box.w<=0 || build_surface_selected()) return;
    if (!build.message[0] && build.action!=B_ROAD && !build.has_start) {
        const QlcgLot *lot=build_lot();
        if (!build.mode || !lot || !lot->work_revision) return;
    }
    char title[220];
    const char *hint=build.has_start?"选择终点":build.action==B_MOVE?(build.moving>=0 || build.moving_plant?"选择新位置":"选择要移动的物件"):
        build.action==B_COPY?"点击物件复制":build.action==B_REMOVE?"点击物件拆除":
        build.action==B_RELEASE?"点击要收回的区块":build.action==B_SELECT && build.mode?"选择目录中的物件":build.mode?"点击地面放置":"点击区块";
    if(build.mode==BUILD_TERRAIN && !build.has_start) {
        if(build.action==B_MOVE) hint=build.moving_plant?"点地面移栽":"点击要移栽的植物";
        if(build.action==B_REMOVE) hint="点击要拔除的植物";
        if(build.action==B_PLACE && !build.prop) hint=build.brush_tool==LOT_FLAT?"点击选择整平高度":
            build.brush_tool==LOT_RECT?"拖出要整平的范围":"按住并拖动笔刷";
    }
    const QlcgLot *lot=build_lot();
    const char *type=build_flag_target(build.cx,build.cz)?qlcg_site_display_name(build.world,build.flag_cx,build.flag_cz):
        lot && lot->type!=LOT_FLAG?qlcg_chunk_type_name(qlcg_lot_type_def(lot->type)):"领地";
    MacroWorld *home=build_material_owner();
    int materials=qlcg_civ_materials(home,build.faction);
    if(build.action==B_ZONE) snprintf(title,sizeof(title),"%s · %s","区块用途规划",purposes[build.purpose]);
    else if(build.action==B_ROAD) {
        double metres=build_road_length();
        const char *name=build.road_tool==ROAD_GRAB?tr("build.hand"):
            build.road_tool==ROAD_DELETE || build.road_style<0?tr("build.remove"):roads[build.road_style];
        if(build.road_points) snprintf(title,sizeof(title),"%s · %.1f m · %d 建材",name,metres,build.road_style<4?0:(int)ceil(metres/16.));
        else snprintf(title,sizeof(title),"%s · %d 建材",name,build.road_price);
    }
    else if(build.message[0]) snprintf(title,sizeof(title),"%s",build.message);
    else if(build.has_start && build.wall_segments>0)
        snprintf(title,sizeof(title),tr("build.wallQuote"),build.wall_segments,
            build.wall_segments*qlcg_lot_part_price(build.model,1),materials);
    else if(home && lot && (lot->type==LOT_CUSTOM || lot->type==LOT_PRESET)) {
        if(!build.energy_cached || build.energy_cx!=build.cx || build.energy_cz!=build.cz ||
            build.work_revision!=home->construction_revision || build.energy_revision!=home->territory_revision) {
            QlcgCivTerritory t;
            if(qlcg_civ_territory_at(build.world,build.cx,build.cz,&t)) {
                build.lot_energy=build.parcel.width?build_parcel_energy(build.parcel,&build.lot_sockets):
                    qlcg_lot_energy(home,t.cx,t.cz,lot,&build.lot_sockets);
                qlcg_lot_work_amount(home,t.cx,t.cz,lot,&build.work_total,&build.work_left);
                build.work_revision=home->construction_revision;
                build.anchor_cx=t.cx-lot->offset_x;build.anchor_cz=t.cz-lot->offset_z;
                qlcg_claims_canonical(home,&build.anchor_cx,build.anchor_cz);
                build.energy_cx=build.cx;build.energy_cz=build.cz;build.energy_revision=home->territory_revision;
                build.energy_cached=true;
            }
        }
        if(build.work_left) {
            const QlcgConstructionCrew *crew=qlcg_civ_construction_crew(home,build.faction);
            int assigned=0;
            for (int i=0;crew && i<QLCG_CIV_POP_MAX;i++) if (crew->slots&(1u<<i)) {
                int cx=crew->workers[i].cx,cz=crew->workers[i].cz;
                const QlcgLot *member=qlcg_lot_local(home,cx,cz);
                if (!member) continue;
                cx-=member->offset_x;cz-=member->offset_z;
                if (qlcg_claims_canonical(home,&cx,cz) && cx==build.anchor_cx && cz==build.anchor_cz) assigned++;
            }
            snprintf(title,sizeof(title),tr("build.workProgress"),build.work_total-build.work_left,build.work_total,
                assigned,qlcg_lot_crew_limit(build.lot_energy-1),build.lot_energy-1,build.lot_energy,materials);
        } else if(lot->type==LOT_CUSTOM)
            snprintf(title,sizeof(title),tr("build.customEnergy"),materials,build.lot_sockets,build.lot_energy-1,build.lot_energy,hint);
        else snprintf(title,sizeof(title),tr("build.presetEnergy"),materials,build.lot_energy-1,build.lot_energy,hint);
    } else snprintf(title,sizeof(title),tr("build.landMaterials"),materials,type,build.cx,build.cz,hint);
    if (build_surface_tool() && !build.message[0])
        snprintf(title,sizeof(title),"%s",tr("build.itemEdit"));
    float px=build_font(ui,12,box.h);
    float width=(float)ui_text_width_px(ui,UI_FACE_BODY,px,true,qlcg_i18n_content_text(title));
    float sw=fminf(box.w,width+25*u);
    box.x+=(box.w-sw)*.5f;
    box.w=sw;
    build_panel(ui,box,QL_SURFACE_GLASS);
    build_text(ui,(UiRect){box.x+10*u,box.y,box.w-19*u,box.h},12,true,true,title,tk_of(ui,QL_INK));
}

void build_dialog_open(int dialog) {
    build_plan_cancel();build_stroke_end();
    build.area_drag=false;
    build.dialog=dialog;
    if (dialog==BUILD_DIALOG_CONFIRM) {
        if(build.road_points>=2 && !build_road_finish()) {build.dialog=BUILD_DIALOG_NONE;return;}
        build.quote=build_plan_quote();
        QlcgParcel lot=build_confirmation_parcel();
        build.confirm_lot=lot.width>0;
        build.confirm_lot_energy=build_parcel_energy(lot,NULL);
        qlcg_civ_economy_snapshot(build_material_owner(),build.faction,&build.stock);
    }
}
void build_dialog_accept(bool instant) {
    if (build.dialog==BUILD_DIALOG_SHORT) {build.dialog=BUILD_DIALOG_NONE;return;}
    if(build.dialog==BUILD_DIALOG_REMOVE_FOUNDATION) {build_confirm_removal();return;}
    if(build.dialog==BUILD_DIALOG_CANCEL) {game_build_close();return;}
    if(build.dialog==BUILD_DIALOG_CONFIRM || build.dialog==BUILD_DIALOG_CONVERT) {
        bool direct=build.dialog==BUILD_DIALOG_CONVERT?build.instant_conversion:instant;
        if(build_session_accept(direct)) build_saved_return();
    }
}
void build_dialog_draw(UiContext *ui) {
    bool confirm=build.dialog==BUILD_DIALOG_CONFIRM,shortage=build.dialog==BUILD_DIALOG_SHORT;
    bool convert=build.dialog==BUILD_DIALOG_CONVERT;
    bool removal=build.dialog==BUILD_DIALOG_REMOVE_FOUNDATION;
    bool direct=confirm && build.world->opt.play_mode==PLAY_MODE_LEISURE;
    bool land=confirm && build.quote.new_claims>0;
    int buttons=shortage?1:direct?3:2;
    BuildHud hud=build_hud_layout(ui);
    if (hud.unit<=0) return;
    float left=hud.safe.x,top=hud.safe.y,width=hud.safe.w,height=hud.safe.h;
    float row=fminf(40*hud.unit,fminf(width*.12f,height/(buttons+4.f)));
    float w=fminf(440*hud.unit,width*.94f);
    bool saving_lot=build.mode!=BUILD_MACRO && build.confirm_lot;
    const char *confirm_title=saving_lot?"build.confirmLotTitle":"build.confirmTitle";
    const char *title=removal?tr("build.remove"):
        convert?tr("civ.wh.deficitTitle"):shortage?qlcg_civ_economy_block_name(build.block):tr(confirm?confirm_title:"build.cancelTitle");
    char body[192];
    const QlcgCivEconomySnapshot *stock=&build.stock;
    if(removal) snprintf(body,sizeof(body),"%s",tr("build.removeFoundationBody"));
    else if(convert)
        snprintf(body,sizeof(body),tr("civ.wh.deficitBuild"),build.convert_materials,build.convert_food);
    else if(shortage && build.block==CIV_BLOCK_MATERIALS)
        snprintf(body,sizeof(body),tr("build.shortQuote"),build.quote.cost.materials,stock->materials,build.quote.cost.materials-stock->materials);
    else if(shortage && build.block==CIV_BLOCK_FOOD)
        snprintf(body,sizeof(body),tr("build.shortFood"),build.quote.cost.food,stock->food,stock->food_reserve);
    else if(shortage && build.block==CIV_BLOCK_LAND_LIMIT)
        snprintf(body,sizeof(body),tr("build.landLimit"),build.quote.new_claims,stock->expansion_used,stock->expansion_limit);
    else if(shortage && build.block==CIV_BLOCK_POPULATION)
        snprintf(body,sizeof(body),tr("build.landPopulation"),build.quote.cost.population,stock->population);
    else if(confirm) snprintf(body,sizeof(body),tr("build.planQuote"),build.quote.cost.materials,stock->materials,build.quote.work);
    else snprintf(body,sizeof(body),"%s",tr(shortage?"build.keepEditing":"build.cancelBody"));
    char details[3][192];
    int detail_count=0;
    if(confirm && build.confirm_lot) {
        snprintf(details[detail_count++],sizeof(details[0]),tr("build.confirmLotEnergy"),
            build.confirm_lot_energy>0?build.confirm_lot_energy-1:0,build.confirm_lot_energy);
    }
    if(land) snprintf(details[detail_count++],sizeof(details[0]),tr("build.landQuote"),
        build.quote.new_claims,build.quote.cost.food,stock->food);
    if(direct && build.road_price)
        snprintf(details[detail_count++],sizeof(details[0]),"%s · %d 建材","马路",build.road_price);
    else if(direct)
        snprintf(details[detail_count++],sizeof(details[0]),"%s",tr("build.instantHint"));
    float pad,inner,line,body_h,h,px,detail_height[3];
    for (int attempt=0;;attempt++) {
        pad=row*.45f;inner=w-2*pad;line=row*.54f;
        px=fminf(build_font(ui,13,row),row*.42f);
        int lines=ui_measure_text_wrapped(ui,UI_FACE_BODY,px,false,inner,body);
        body_h=row+fmaxf(0,lines-1)*line;
        h=(buttons+1)*row+body_h+2*pad;
        for(int i=0;i<detail_count;i++) {
            lines=ui_measure_text_wrapped(ui,UI_FACE_BODY,px,false,inner,details[i]);
            detail_height[i]=row+fmaxf(0,lines-1)*line;
            h+=detail_height[i];
        }
        if (h<=height || attempt==3) break;
        row*=.94f*height/h;
    }
    float gap=row*.13f;
    float x=left+(width-w)*.5f,y=top+(height-h)*.5f;
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(18,12,16,140));
    build_panel(ui,(UiRect){x,y,w,h},QL_SURFACE);
    ui_draw_rect(ui,x,y,w,3*hud.unit,tk_of(ui,QL_PRIMARY_UI));
    x+=pad;y+=pad;w=inner;
    build_text(ui,(UiRect){x,y,w,row},16,true,false,title,tk_of(ui,QL_INK));
    y+=row;
    ui_draw_text_wrapped(ui,UI_FACE_BODY,px,false,x,y,w,line,body,tk_of(ui,QL_INK));
    y+=body_h;
    for(int i=0;i<detail_count;i++) {
        ui_draw_text_wrapped(ui,UI_FACE_BODY,px,false,x,y,w,line,details[i],tk_of(ui,QL_INK_2));
        y+=detail_height[i];
    }
    if(!shortage) {
        const char *accept=removal?"build.confirm":!convert && !confirm?"build.discard":convert || saving_lot?"build.confirm":"build.order";
        if(build_button(ui,(UiRect){x,y,w,row-gap},tr(accept),BI_NONE,true)) {
            build_dialog_accept(false);return;
        }
        y+=row;
    }
    if(direct) {
        if(build_button(ui,(UiRect){x,y,w,row-gap},tr("build.instant"),BI_NONE,false)) {
            build_dialog_accept(true);return;
        }
        y+=row;
    }
    if(build_button(ui,(UiRect){x,y,w,row-gap},tr(removal?"inv.cancel":"build.keepEditing"),BI_NONE,false))
        build.dialog=BUILD_DIALOG_NONE;
}
