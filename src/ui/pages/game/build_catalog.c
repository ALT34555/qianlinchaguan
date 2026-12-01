#include "build_internal.h"
#include "systems/world/model/plant_material.h"
#include "systems/world/model/rocks/rock_def.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { int kind,value; const char *name; int land,model; } Card;
static const char *brushes[]={"抬升地面","降低地面","平滑坡面","整平用地","框选平整","挖池引水","填水造陆","加密草皮","清理草皮",
    "青石板","夯土","白沙","黄沙","溪砾","耕土"};
static const char *templates[]={"随机合院","二房一院","三房合院","四房大宅"};
static const char *const purposes[]={"未定用途","住宅","农业","商业","工坊","公共用地"};
static const char *const roads[]={"泥土小路","黄泥小路","石板小路","沙土小路","泥土马路","碎石马路","石板马路","沙石马路"};
uint32_t build_purpose_color(int purpose,unsigned alpha) {
    uint32_t rgb=qlcg_land_purpose_rgb(purpose);
    return ui_rgba((rgb>>16)&255,(rgb>>8)&255,rgb&255,(uint8_t)alpha);
}
static const char *style_name(int style) {
    return qlcg_lot_tent_half(style)>0?tr(qlcg_lot_style_id(style)):qlcg_lot_style_name(style);
}
static bool selected(Card card);

static int card_model(Card card) {
    return selected(card)?build.model:card.model?card.model:card.value;
}

static void choose(Card c) {
    if(c.kind==CAT_ZONE) {build_set_action(B_ZONE);build.purpose=c.value;return;}
    if(c.kind==CAT_ROAD) {build_set_action(B_ROAD);build.road_style=c.value;return;}
    int model=c.model?c.model:c.value;
    if (c.kind==CAT_MODEL && c.model && build.action==B_PLACE && selected(c)) {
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
        unsigned cm[3];
        if(build_frame_target(cm,NULL)>=0) {
            for(int axis=0;axis<3;axis++) cm[axis]=(unsigned)qlcg_clampi((int)(cm[axis]+50)/100,1,32)*100u;
            int fitted=qlcg_building_item_fitted(model,cm[0],cm[1],cm[2]);
            if(fitted>=0) build.model=fitted;
        }
        break;
    }
    case CAT_LOT: build.lot_type=c.value<0?LOT_PRESET:c.value;if(c.value<0) build.pack=-1-c.value;break;
    case CAT_FARM: build.crop=c.value;build.lot_type=c.land;break;
    case CAT_BRUSH: build.prop=0;build.brush_tool=c.value>=LOT_PAINT?LOT_PAINT:c.value;build.material=c.value>=LOT_PAINT?1+c.value-LOT_PAINT:0;break;
    case CAT_PLANT: build.prop=CHD_PROP_PLANT_BASE+c.value;break;
    case CAT_ROCK: build.prop=CHD_PROP_ROCK_BASE+c.value;break;
    case CAT_FLAG: build.action=B_FLAG;break;
    case CAT_TEMPLATE: build.action=B_TEMPLATE;build.rooms=c.value;break;
    }
}
static bool selected(Card c) {
    if(c.kind==CAT_ZONE) return build.action==B_ZONE && build.purpose==c.value;
    if(c.kind==CAT_ROAD) return build.action==B_ROAD && build.road_style==c.value;
    if(c.kind==CAT_TEMPLATE) return build.action==B_TEMPLATE && build.rooms==c.value;
    if(c.kind==CAT_FLAG) return build.action==B_FLAG;
    if(build.action!=B_PLACE && !build_surface_tool()) return false;
    switch(c.kind) {
    case CAT_MODEL: {
        if (qlcg_building_item_card_handle(build.model)!=c.value) return false;
        int level=build.faction?build.faction->level:0;
        return !c.model || qlcg_building_item_available(qlcg_building_item_from_handle(build.model),level);
    }
    case CAT_LOT:return c.value<0?build.lot_type==LOT_PRESET && build.pack==-1-c.value:build.lot_type==c.value;
    case CAT_FARM:return build.lot_type==c.land && build.crop==c.value;
    case CAT_PLANT:return build.prop==CHD_PROP_PLANT_BASE+c.value;
    case CAT_ROCK:return build.prop==CHD_PROP_ROCK_BASE+c.value;
    case CAT_BRUSH:return !build.prop && c.value==(build.brush_tool==LOT_PAINT?LOT_PAINT+build.material-1:build.brush_tool);
    default:return false;
    }
}
enum { CATALOG_COLUMNS_MAX = 16, CATALOG_VISIBLE_MAX = CATALOG_COLUMNS_MAX * 5 };
typedef struct {
    Card cards[CATALOG_VISIBLE_MAX];
    Card first,current;
    int start, visible, count;
} CatalogPage;

static void add_card(CatalogPage *page, Card card) {
    if(!page->count) page->first=card;
    if(!page->current.name && selected(card)) page->current=card;
    int index=page->count++ - page->start;
    if(index>=0 && index<page->visible) page->cards[index]=card;
}

typedef struct {
    int level,size,start[QLCG_ITEM_KIND_COUNT],count[QLCG_ITEM_KIND_COUNT];
    int *indices;
    bool ready;
} ItemCatalog;

static const ItemCatalog *item_catalog(int level) {
    static ItemCatalog items;
    int size=qlcg_building_item_count();
    if (items.ready && items.level==level && items.size==size) return &items;
    items.level=level;
    items.size=size;
    int *buffer=realloc(items.indices,(size_t)size*3*sizeof(*buffer));
    items.ready=buffer!=NULL;
    if (!buffer) return &items;
    items.indices=buffer;
    int *visible=buffer+2*size, count=0;
    memset(items.count,0,sizeof(items.count));
    for (int i=0;i<size;i++) {
        const QlcgBuildingItem *item=qlcg_building_item_at(i);
        if (!qlcg_building_item_available(item,level)) continue;
        visible[count++]=i;
        items.count[item->category]++;
        if (item->subtype) items.count[item->subtype]++;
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
    }
    return &items;
}

static Card item_card(const QlcgBuildingItem *item) {
    return (Card){.kind=CAT_MODEL,.value=item->handle,.name=item->model.name,.model=item->handle};
}

static void catalog_items(CatalogPage *page,int level) {
    int group=build.filter;
    if (group<=QLCG_ITEM_NONE || group>=QLCG_ITEM_KIND_COUNT) return;
    const ItemCatalog *items=item_catalog(level);
    if (!items->ready) {
        for (int i=0;i<items->size;i++) {
            const QlcgBuildingItem *item=qlcg_building_item_at(i);
            if ((item->category==group || item->subtype==group) && qlcg_building_item_available(item,level))
                add_card(page,item_card(item));
        }
        return;
    }
    if(!page->count && items->count[group]) {
        const QlcgBuildingItem *item=qlcg_building_item_at(items->indices[items->start[group]]);
        page->first=item_card(item);
    }
    if(!page->current.name && (build.action==B_PLACE || build_surface_tool())) {
        int card=qlcg_building_item_card_handle(build.model);
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(card);
        if(item && (item->category==group || item->subtype==group)) {
            Card current=item_card(item);
            if (current.name && selected(current)) page->current=current;
        }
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
#include "systems/world/model/buildings/items/catalog_source_doors.inc"
    };
    return model->kind==QLCG_BUILDING_DOOR &&
        !bsearch(model->id,covered,sizeof(covered)/sizeof(*covered),sizeof(*covered),compare_model_id);
}

static void catalog(CatalogPage *page) {
    const int level=build.faction?build.faction->level:0;
    if(!build.mode) {
        if(build.action==B_ZONE) {
            for(int i=0;i<LAND_PURPOSE_COUNT;i++) add_card(page,(Card){CAT_ZONE,i,purposes[i]});
            return;
        }
        if(build.action==B_ROAD) {
            for(int i=0;i<8;i++) add_card(page,(Card){CAT_ROAD,i,roads[i]});
            add_card(page,(Card){CAT_ROAD,-1,"拆除"});return;
        }
        add_card(page,(Card){CAT_FLAG,0,"移动主旗"});
        add_card(page,(Card){CAT_LOT,LOT_CUSTOM,"自定义用地"});
        add_card(page,(Card){CAT_LOT,LOT_LAND,"自然有主之地"});
        for(int i=0;i<qlcg_lot_style_count();i++) if(qlcg_lot_style_available(i,level))
            add_card(page,(Card){CAT_LOT,-1-i,style_name(i)});
        for(int i=0;i<qlcg_crop_type_count();i++) {
            const QlcgCropType *c=qlcg_crop_type_at(i);
            const QlcgFarmlandType *type=qlcg_farmland_type_find(c->farmland_id);
            if(!c->selectable || !type || !qlcg_chunk_is_farm(type->chunk_type)) continue;
            add_card(page,(Card){CAT_FARM,i,c->name,type->chunk_type});
            if(type->chunk_type==QLCG_CHUNK_PADDY) add_card(page,(Card){CAT_FARM,i,c->name,QLCG_CHUNK_TERRACE});
        }
        const char *garden[]={"yao.qiancao","nong.zisu","nong.dadou"};
        for(int i=0;i<3;i++) {
            int species=qlcg_plant_species_index(garden[i]);
            const PdSpecies *sp=qlcg_pd_species_by_id(garden[i]);
            if(species>=0 && sp) add_card(page,(Card){CAT_FARM,-1-species,sp->base.name,QLCG_CHUNK_GARDEN});
        }
    } else if(build.mode==BUILD_TERRAIN) {
        if(build.filter==0) for(int i=0;i<sizeof(brushes)/sizeof(*brushes);i++)
            add_card(page,(Card){CAT_BRUSH,i,brushes[i]});
        if(build.filter==1) for(int i=0;i<qlcg_plant_species_count();i++) {
            const PdSpecies *sp=qlcg_pd_species_by_id(qlcg_plant_species_id(i));
            add_card(page,(Card){CAT_PLANT,i,sp&&sp->base.name?sp->base.name:qlcg_plant_species_id(i)});
        }
        if(build.filter==2) for(int i=0;i<qlcg_rock_count();i++)
            add_card(page,(Card){CAT_ROCK,i,qlcg_rock_name(i)});
    } else {
        if(qlcg_lot_style_available(build.pack,level)) for(int ordinal=0;;ordinal++) {
            int i=qlcg_lot_style_unit(build.pack,ordinal);
            if(i<0) break;
            const QlcgBuildingModel *m=qlcg_lot_model(i);
            if ((build.filter==CATALOG_ROOMS && m->kind==QLCG_BUILDING_ROOM) ||
                (build.filter==CATALOG_YARDS && m->kind==QLCG_BUILDING_YARD) ||
                (build.filter==QLCG_ITEM_DOOR && standalone_preset_door(m)))
                add_card(page,(Card){CAT_MODEL,i,m->name});
        }
        if(build.mode==BUILD_HOUSE && build.filter==CATALOG_TEMPLATES) {
            int style_level=qlcg_lot_style_level(build.pack);
            for(int i=0;i<4;i++) if(!i || style_level<4 || (style_level==4 && i+1>=3))
                add_card(page,(Card){CAT_TEMPLATE,i?i+1:0,templates[i]});
        }
        catalog_items(page,level);
    }
}

static int template_price(int pack,int rooms) {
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

static UiRect dock_slot(UiRect row,int index,int count,float gap) {
    float step=(row.w+gap)/count;
    return (UiRect){row.x+index*step,row.y,step-gap,row.h};
}

typedef struct { int id;const char *label;BuildIcon icon;float width; } CatalogTab;

static const CatalogTab item_labels[]={
    [QLCG_ITEM_WALL]={QLCG_ITEM_WALL,"build.item.wall",BI_WALL},
    [QLCG_ITEM_FENCE]={QLCG_ITEM_FENCE,"build.item.fence",BI_WALL},
    [QLCG_ITEM_ROOF]={QLCG_ITEM_ROOF,"build.item.roof",BI_ROOM},
    [QLCG_ITEM_WINDOW]={QLCG_ITEM_WINDOW,"build.item.window",BI_BLOCK},
    [QLCG_ITEM_DOOR]={QLCG_ITEM_DOOR,"build.item.door",BI_DOOR},
    [QLCG_ITEM_SEAT]={QLCG_ITEM_SEAT,"build.item.seat",BI_SEAT},
    [QLCG_ITEM_GARDEN]={QLCG_ITEM_GARDEN,"build.item.garden",BI_PLANT},
    [QLCG_ITEM_LIVESTOCK]={QLCG_ITEM_LIVESTOCK,"build.item.livestock",BI_YARD},
    [QLCG_ITEM_LIGHT]={QLCG_ITEM_LIGHT,"build.item.light",BI_LAMP},
    [QLCG_ITEM_FIRE]={QLCG_ITEM_FIRE,"build.item.fire",BI_SUN},
    [QLCG_ITEM_WORKBENCH]={QLCG_ITEM_WORKBENCH,"build.item.workbench",BI_YARD},
    [QLCG_ITEM_FRAME]={QLCG_ITEM_FRAME,"build.item.frame",BI_HOUSE},
    [QLCG_ITEM_PILLAR]={QLCG_ITEM_PILLAR,"build.item.pillar",BI_BLOCK},
    [QLCG_ITEM_PLATFORM]={QLCG_ITEM_PLATFORM,"build.item.platform",BI_LOT},
    [QLCG_ITEM_STAIRS]={QLCG_ITEM_STAIRS,"build.item.stairs",BI_LOT},
    [QLCG_ITEM_LADDER]={QLCG_ITEM_LADDER,"build.item.ladder"},
    [QLCG_ITEM_STAIRCASE]={QLCG_ITEM_STAIRCASE,"build.item.staircase"},
    [QLCG_ITEM_TABLE]={QLCG_ITEM_TABLE,"build.item.table",BI_YARD},
    [QLCG_ITEM_DECORATING]={QLCG_ITEM_DECORATING,"build.item.decorating",BI_YARD},
    [QLCG_ITEM_TENT]={QLCG_ITEM_TENT,"build.item.tent",BI_HOUSE},
    [QLCG_ITEM_RESTING]={QLCG_ITEM_RESTING,"build.item.resting",BI_ROOM},
    [QLCG_ITEM_CHAIR]={QLCG_ITEM_CHAIR,"build.item.chair"},
    [QLCG_ITEM_MAT]={QLCG_ITEM_MAT,"build.item.mat"},
    [QLCG_ITEM_STOOL]={QLCG_ITEM_STOOL,"build.item.stool"},
    [QLCG_ITEM_BENCH]={QLCG_ITEM_BENCH,"build.item.bench"},
    [QLCG_ITEM_PENDANT]={QLCG_ITEM_PENDANT,"build.item.pendant"},
    [QLCG_ITEM_TABLE_LAMP]={QLCG_ITEM_TABLE_LAMP,"build.item.table_lamp"},
    [QLCG_ITEM_FLOOR_LAMP]={QLCG_ITEM_FLOOR_LAMP,"build.item.floor_lamp"},
    [QLCG_ITEM_WALL_LAMP]={QLCG_ITEM_WALL_LAMP,"build.item.wall_lamp"},
    [QLCG_ITEM_COOKING_FIRE]={QLCG_ITEM_COOKING_FIRE,"build.item.cooking_fire"},
    [QLCG_ITEM_TORCH]={QLCG_ITEM_TORCH,"build.item.torch"},
    [QLCG_ITEM_FLOOR_DECOR]={QLCG_ITEM_FLOOR_DECOR,"build.item.floor_decor"},
    [QLCG_ITEM_TABLE_DECOR]={QLCG_ITEM_TABLE_DECOR,"build.item.table_decor"},
    [QLCG_ITEM_WALL_DECOR]={QLCG_ITEM_WALL_DECOR,"build.item.wall_decor"},
    [CATALOG_ROOMS]={CATALOG_ROOMS,"build.item.room",BI_ROOM},
    [CATALOG_YARDS]={CATALOG_YARDS,"build.item.yard",BI_YARD},
    [CATALOG_TEMPLATES]={CATALOG_TEMPLATES,"build.item.template",BI_ACTION}
};

enum { ITEM_FILTERS_MAX=5 };
static const int item_groups[][ITEM_FILTERS_MAX]={
    {QLCG_ITEM_SEAT,QLCG_ITEM_CHAIR,QLCG_ITEM_MAT,QLCG_ITEM_STOOL,QLCG_ITEM_BENCH},
    {QLCG_ITEM_DECORATING,QLCG_ITEM_FLOOR_DECOR,QLCG_ITEM_TABLE_DECOR,QLCG_ITEM_WALL_DECOR},
    {QLCG_ITEM_LIGHT,QLCG_ITEM_PENDANT,QLCG_ITEM_TABLE_LAMP,QLCG_ITEM_FLOOR_LAMP,QLCG_ITEM_WALL_LAMP},
    {QLCG_ITEM_FIRE,QLCG_ITEM_COOKING_FIRE,QLCG_ITEM_TORCH},
    {QLCG_ITEM_STAIRS,QLCG_ITEM_LADDER,QLCG_ITEM_STAIRCASE},
};

static const int *item_group(int filter) {
    if (filter<=QLCG_ITEM_NONE) return NULL;
    for (int i=0;i<sizeof(item_groups)/sizeof(*item_groups);i++)
        for (int j=0;j<ITEM_FILTERS_MAX && item_groups[i][j];j++)
            if (item_groups[i][j]==filter) return item_groups[i];
    return NULL;
}

static int item_tabs(CatalogTab *tabs) {
    static const int house[]={CATALOG_ROOMS,CATALOG_YARDS,QLCG_ITEM_FRAME,QLCG_ITEM_PILLAR,QLCG_ITEM_ROOF,QLCG_ITEM_WALL,QLCG_ITEM_TENT,
        QLCG_ITEM_FENCE,QLCG_ITEM_PLATFORM,QLCG_ITEM_STAIRS,QLCG_ITEM_DOOR,QLCG_ITEM_WINDOW,CATALOG_TEMPLATES};
    static const int buy[]={QLCG_ITEM_SEAT,QLCG_ITEM_TABLE,QLCG_ITEM_DECORATING,QLCG_ITEM_RESTING,QLCG_ITEM_LIGHT,QLCG_ITEM_FIRE,
        QLCG_ITEM_WORKBENCH,QLCG_ITEM_LIVESTOCK,QLCG_ITEM_GARDEN,CATALOG_YARDS};
    const int *order=build.mode==BUILD_HOUSE?house:buy;
    int count=build.mode==BUILD_HOUSE?sizeof(house)/sizeof(*house):sizeof(buy)/sizeof(*buy);
    int level=build.faction?build.faction->level:0;
    const ItemCatalog *items=item_catalog(level);
    const int *group=item_group(build.filter);
    int category=group?group[0]:build.filter;
    if (group && build.filter!=category && !items->count[build.filter]) {
        build.filter=category;build.catalog_scroll=0;
    }
    bool has_rooms=false,has_yards=false,has_doors=false;
    if(qlcg_lot_style_available(build.pack,level)) for(int ordinal=0;;ordinal++) {
        int i=qlcg_lot_style_unit(build.pack,ordinal);
        if (i<0) break;
        const QlcgBuildingModel *model=qlcg_lot_model(i);
        has_rooms|=model->kind==QLCG_BUILDING_ROOM;
        has_yards|=model->kind==QLCG_BUILDING_YARD;
        has_doors|=standalone_preset_door(model);
    }
    int visible=0;
    bool current=false;
    for (int i=0;i<count;i++) {
        int id=order[i];
        bool available=id<QLCG_ITEM_KIND_COUNT?(items->count[id]>0 || (id==QLCG_ITEM_DOOR && has_doors)):
            id==CATALOG_ROOMS?has_rooms:id==CATALOG_YARDS?has_yards:has_rooms;
        if (!available) continue;
        tabs[visible]=item_labels[id];tabs[visible++].label=tr(item_labels[id].label);
        current|=category==id;
    }
    if (visible && !current) {
        build.filter=tabs[0].id;build.catalog_scroll=build.category_scroll=build.filter_scroll=0;
    }
    return visible;
}

static void macro_tab(int action) {
    if(action<0) {
        build.seed=build.seed*1664525u+1013904223u;
        build_set_action(B_PLACE);build.lot_type=LOT_PRESET;
        return;
    }
    if(action==B_RESIZE) {
        if(!build_parcel_selected() || build.parcel.type!=LOT_CUSTOM) return;
        build.width=build.parcel.width;build.depth=build.parcel.depth;
    }
    if((action==B_ZONE || action==B_ROAD) && !build_flags_leader()) return;
    build_set_action(action);
    build.catalog_scroll=0;
}

static void catalog_tabs(UiContext *ui,UiRect row,float u) {
    static const CatalogTab macro[]={
        {B_SELECT,"选区块",BI_BLOCK},{B_EXPAND,"拓地",BI_NONE},{B_RELEASE,"收地",BI_NONE},
        {-1,"换种子",BI_ROTATE},{B_RESIZE,"调整尺寸",BI_LOT},
        {B_ZONE,"区块用途设定",BI_BLOCK},{B_ROAD,"路径编辑",BI_NONE}};
    static const CatalogTab terrain[]={
        {0,"地形与粉刷",BI_BRUSH},{1,"植栽",BI_PLANT},{2,"山石",BI_STONE}};
    CatalogTab tabs[CATALOG_TEMPLATES]={0};
    int count;
    if (build.mode==BUILD_MACRO) {count=build_flags_leader()?7:5;memcpy(tabs,macro,(size_t)count*sizeof(*tabs));}
    else if (build.mode==BUILD_TERRAIN) {count=sizeof(terrain)/sizeof(*terrain);memcpy(tabs,terrain,sizeof(terrain));}
    else count=item_tabs(tabs);
    if (!count) return;
    float gap=4*u,total=-gap,px=build_font(ui,13,row.h*.84f);
    for (int i=0;i<count;i++) {
        float text=(float)ui_text_width_px(ui,UI_FACE_BODY,px,true,qlcg_i18n_content_text(tabs[i].label));
        tabs[i].width=fmaxf(62*u,text+(tabs[i].icon==BI_NONE?18:34)*u);
        total+=tabs[i].width+gap;
    }
    if (total>row.w) {
        float arrow=row.h*.84f;
        UiRect button={row.x,row.y,arrow,row.h};
        if (build_button(ui,button,NULL,BI_LEFT,false)) build.category_scroll-=row.w*.58f;
        button.x=row.x+row.w-arrow;
        if (build_button(ui,button,NULL,BI_RIGHT,false)) build.category_scroll+=row.w*.58f;
        if (build_hit(ui,row) && ui->wheel_delta) build.category_scroll-=ui->wheel_delta*.58f*u;
        row.x+=arrow+gap;row.w-=2*(arrow+gap);
    }
    build.category_scroll=qlcg_clampf(build.category_scroll,0,fmaxf(0,total-row.w));
    ui_clip_push(ui,row.x,row.y,row.w,row.h);
    float x=row.x-build.category_scroll;
    int mode=build.mode;
    const int *group=build_can_edit_surface()?item_group(build.filter):NULL;
    int active=group?group[0]:mode?build.filter:build.action;
    for (int i=0;i<count;i++) {
        CatalogTab tab=tabs[i];
        UiRect box={x,row.y,tab.width,row.h};
        x+=tab.width+gap;
        bool on=active==tab.id;
        if (!build_button(ui,box,tab.label,tab.icon,on)) continue;
        if (mode) {build.filter=tab.id;build.catalog_scroll=build.filter_scroll=0;}
        else macro_tab(tab.id);
    }
    ui_clip_pop(ui);
}

static void brush_control(UiContext *ui,UiRect box,bool strength) {
    float *value=strength?&build.strength:&build.brush;
    float label=box.w*.50f;
    build_panel(ui,box,QL_SURFACE_HI);
    if (build_slider(ui,(UiRect){box.x+label,box.y,box.w-label-2,box.h},strength?5:4,value,
        strength?.25f:2,strength?2:12)) *value=strength?roundf(*value*20)/20:roundf(*value);
    char text[56];
    if (strength) snprintf(text,sizeof(text),tr("build.brushStrength"),*value);
    else snprintf(text,sizeof(text),tr("build.brushRadius"),*value);
    build_text(ui,(UiRect){box.x+3,box.y,label-4,box.h},11,true,true,text,tk_of(ui,QL_INK));
}

static void dimension(UiContext *ui,UiRect box,int *value,int id,const char *name) {
    float step=fminf(box.h*.82f,box.w*.15f);
    if(build_button(ui,(UiRect){box.x,box.y,step,box.h},"−",BI_NONE,false)) *value=qlcg_clampi(*value-1,8,640);
    if(build_button(ui,(UiRect){box.x+box.w-step,box.y,step,box.h},"＋",BI_NONE,false)) *value=qlcg_clampi(*value+1,8,640);
    box.x+=step;box.w-=2*step;
    float v=(float)*value;
    if(build_slider(ui,box,id,&v,8,640)) *value=(int)lroundf(v);
    char label[32];snprintf(label,sizeof(label),"%s %d m",name,*value);
    build_text(ui,box,11,true,true,label,tk_of(ui,QL_INK));
}
static void catalog_options(UiContext *ui,UiRect row,float gap,int upgrade,bool dimensions) {
    if (build.mode==BUILD_TERRAIN) {
        if (build_button(ui,dock_slot(row,0,3,gap),tr(build.square?"build.squareBrush":"build.roundBrush"),BI_NONE,build.square))
            build.square=!build.square;
        brush_control(ui,dock_slot(row,1,3,gap),false);
        brush_control(ui,dock_slot(row,2,3,gap),true);
    } else if (build_can_edit_surface()) {
        if (build_button(ui,dock_slot(row,0,3,gap),style_name(build.pack),BI_NONE,build.styles)) build.styles=!build.styles;
        if (build_button(ui,dock_slot(row,1,3,gap),build.foundation?"整平地基":"随坡地基",BI_NONE,build.foundation))
            build.foundation=!build.foundation;
        if (build_button(ui,dock_slot(row,2,3,gap),tr("build.itemEdit"),BI_NONE,build_surface_tool())) build_surface_tool_set();
    } else if (dimensions) {
        bool resize=build.action==B_RESIZE;
        dimension(ui,dock_slot(row,0,resize?3:2,gap),&build.width,12,"宽");
        dimension(ui,dock_slot(row,1,resize?3:2,gap),&build.depth,13,"长");
        if(resize && build_button(ui,dock_slot(row,2,3,gap),"确定",BI_CHECK,false)) {
            QlcgParcel r=build.parcel;r.width=build.width;r.depth=build.depth;
            if(build_parcel_selected() && build_parcel_change(r,&build.parcel)) build_set_action(B_SELECT);
        }
    } else if(build.action==B_ROAD) {
        if(build_button(ui,dock_slot(row,0,2,gap),NULL,BI_UNDO,false) && build.road_points) build.road_points--;
        if(build_button(ui,dock_slot(row,1,2,gap),"确定路径",BI_CHECK,false)) build_road_finish();
    } else if (upgrade>=0) {
        char action[80];
        snprintf(action,sizeof(action),tr("build.tentUpgrade"),qlcg_lot_style_level(upgrade));
        if (build_button(ui,row,action,BI_NONE,false)) build_upgrade_tent();
    }
}

static void style_menu(UiContext *ui,const BuildHud *hud) {
    int styles=qlcg_lot_style_count(),available=0,level=build.faction?build.faction->level:0;
    for (int i=0;i<styles;i++) if (qlcg_lot_style_available(i,level)) available++;
    if (!available) return;
    float u=hud->unit,pad=6*u,gap=4*u;
    int columns=hud->safe.w>600*u?4:3,rows=(available+columns-1)/columns;
    float row=fminf(32*u,(hud->toggle.y-hud->left.y-2*pad+gap)/rows-gap);
    UiRect box={hud->safe.x+10*u,hud->toggle.y-(row+gap)*rows-2*pad,
        hud->safe.w-20*u,(row+gap)*rows+2*pad};
    build_panel(ui,box,QL_SURFACE);
    for (int i=0,at=0;i<styles;i++) {
        if (!qlcg_lot_style_available(i,level)) continue;
        int slot=at++;
        UiRect line={box.x+pad,box.y+pad+(slot/columns)*(row+gap),box.w-2*pad,row};
        if (!build_button(ui,dock_slot(line,slot%columns,columns,gap),style_name(i),BI_NONE,i==build.pack)) continue;
        build_set_action(B_SELECT);
        build.pack=i;build.catalog_scroll=0;build.styles=false;
    }
}

static void describe_card(Card card,char *text,size_t size) {
    if(size) text[0]=0;
    if(card.kind==CAT_ZONE) text[0]=0;
    else if(card.kind==CAT_ROAD) snprintf(text,size,"%s",card.value<0?"":card.value<4?"免费":"1 建材 / 16 m");
    else if(card.kind==CAT_MODEL) {
        bool active=selected(card);
        int handle=card_model(card);
        const QlcgBuildingModel *m=qlcg_lot_model(handle);
        float scale=active && build.copy_scale>0?build.copy_scale:1;
        int price=qlcg_lot_part_price(handle,scale);
        snprintf(text,size,tr("build.modelPrice"),price,price,
            (m->bounds_max[0]-m->bounds_min[0])*scale,(m->bounds_max[2]-m->bounds_min[2])*scale);
    } else if(card.kind==CAT_TEMPLATE || (card.kind==CAT_LOT && card.value<0)) {
        int price=template_price(card.kind==CAT_TEMPLATE?build.pack:-1-card.value,card.kind==CAT_TEMPLATE?card.value:0);
        if(price) snprintf(text,size,tr("build.templatePrice"),price,price);
        else snprintf(text,size,"%s",tr("build.noTemplate"));
        if(card.kind==CAT_LOT) {
            QlcgParcel r=build_preset_size(-1-card.value,build.seed,(int)(build.angle/90)%4);
            size_t written=strlen(text);
            if(r.width && written<size) snprintf(text+written,size-written," · %d × %d m",r.width,r.depth);
        }
    } else if(card.kind==CAT_LOT && card.value==LOT_CUSTOM) {
        snprintf(text,size,"%d × %d m",build.width,build.depth);
    } else if(card.kind==CAT_FARM) {
        snprintf(text,size,"%s",qlcg_chunk_type_name(qlcg_get_chunk_type(card.land)));
    } else if(card.kind==CAT_BRUSH) snprintf(text,size,"2 m 网格");
    else if(card.kind==CAT_PLANT || card.kind==CAT_ROCK || card.kind==CAT_FLAG) snprintf(text,size,"定点放置");
}

static void thumbnail(UiContext *ui,Card card,UiRect box,float u) {
    build_panel(ui,box,QL_BG);
    if(card.kind==CAT_ZONE || card.kind==CAT_ROAD) {
        if(card.kind==CAT_ZONE) ui_draw_rect(ui,box.x+box.w*.15f,box.y+box.h*.18f,box.w*.70f,box.h*.64f,build_purpose_color(card.value,230));
        else if(card.value<0) build_icon(ui,BI_REMOVE,box.x+box.w*.2f,box.y+box.h*.2f,box.h*.6f,tk_of(ui,QL_INK));
        else {
            static const unsigned char color[][3]={{131,91,67},{198,151,70},{136,151,158},{203,178,126},{140,93,68},{139,139,133},{112,133,150},{178,154,117}};
            const unsigned char *c=color[card.value];
            ui_draw_line(ui,box.x+box.w*.14f,box.y+box.h*.77f,box.x+box.w*.85f,box.y+box.h*.23f,box.h*(card.value<4?.16f:.28f),ui_rgba(c[0],c[1],c[2],255));
        }
        return;
    }
    int value=card.kind==CAT_MODEL?card_model(card):card.value;
    if (card.name) build_thumbnail(ui,(UiRect){box.x+2*u,box.y+2*u,box.w-4*u,box.h-4*u},
        card.kind,value,card.land);
}

static void frame_controls(UiContext *ui,UiRect body,float u,int handle,const unsigned cm[3]) {
    static const int axis[]={0,2,1};
    static const char *const labels[]={"build.frameWidth","build.frameDepth","build.frameHeight"};
    float gap=2*u,row=fminf(31*u,(body.h-2*gap)/3);
    if(row<=0) return;
    const QlcgBuildingModel *frame=qlcg_lot_model(handle);
    float art=fminf(76*u,body.w*.34f);
    if(frame && body.w-art>102*u) {
        float side=fminf(art,body.h);
        thumbnail(ui,(Card){CAT_MODEL,handle,frame->name},(UiRect){body.x,body.y,side,side},u);
        body.x+=art+4*u;body.w-=art+4*u;
    }
    float button=fminf(row,body.w*.21f);
    for(int i=0;i<3;i++) {
        float y=body.y+i*(row+gap);
        char value[56];
        snprintf(value,sizeof(value),"%s %g m",tr(labels[i]),cm[axis[i]]*.01);
        if(build_button(ui,(UiRect){body.x,y,button,row},"−",BI_NONE,false)) build_frame_step(axis[i],-1);
        build_text(ui,(UiRect){body.x+button,y,body.w-2*button,row},13,true,true,value,tk_of(ui,QL_INK));
        if(build_button(ui,(UiRect){body.x+body.w-button,y,button,row},"+",BI_NONE,false)) build_frame_step(axis[i],1);
    }
}

static void catalog_preview(UiContext *ui,UiRect box,float u,Card card) {
    build_panel(ui,box,QL_SURFACE_HI);
    unsigned cm[3];
    int frame=build_frame_target(cm,NULL);
    if(frame>=0) card=(Card){CAT_MODEL,frame,qlcg_lot_model(frame)->name};
    float head=fminf(26*u,box.h);
    if (build.preview_folded) {
        if (build_button(ui,(UiRect){box.x+3*u,box.y+3*u,box.w-6*u,head*.84f},NULL,BI_RIGHT,false))
            build.preview_folded=false;
        float size=box.w-6*u;
        if (card.name && box.h>head+size+3*u)
            thumbnail(ui,card,(UiRect){box.x+3*u,box.y+head+3*u,size,size},u);
        if (build_hit(ui,box) && ui->mouse_clicked) {build.preview_folded=false;ui_pointer_consume(ui);}
        return;
    }
    bool compact=box.h<100*u;
    float pad=(compact?4:8)*u;
    if (!compact) build_panel(ui,(UiRect){box.x,box.y,box.w,head},QL_SURFACE);
    float arrow=fminf(22*u,head);
    if (build_button(ui,(UiRect){box.x+box.w-arrow-2*u,box.y+2*u,arrow,head-4*u},NULL,BI_LEFT,false))
        build.preview_folded=true;
    if (!card.name) return;
    if (!compact) build_text(ui,(UiRect){box.x+pad,box.y,box.w-arrow-2*pad,head},12,true,false,card.name,tk_of(ui,QL_INK));
    float body_y=box.y+(compact?0:head)+pad;
    if(frame>=0) {
        frame_controls(ui,(UiRect){box.x+pad,body_y,box.w-2*pad-(compact?arrow:0),box.y+box.h-pad-body_y},u,frame,cm);
        return;
    }
    float art=fminf(84*u,fminf(box.w*.38f,box.y+box.h-body_y-pad));
    if (art<8*u) return;
    UiRect thumb={box.x+pad,body_y,art,art};
    thumbnail(ui,card,thumb,u);
    UiRect meta={thumb.x+art+8*u,thumb.y,box.w-art-2*pad-8*u-(compact?arrow+3*u:0),18*u};
    build_text(ui,meta,13,true,false,card.name,tk_of(ui,QL_INK));
    char details[192];
    describe_card(card,details,sizeof(details));
    meta.y+=meta.h;meta.h=15*u;
    for (char *line=details;line && meta.y+meta.h<=box.y+box.h;meta.y+=meta.h) {
        char *next=strstr(line," · ");
        if (next) {*next=0;next+=strlen(" · ");}
        build_text(ui,meta,11,false,false,line,tk_of(ui,QL_INK_2));
        line=next;
    }
}

static void catalog_card(UiContext *ui,UiRect box,float u,Card card) {
    bool on=selected(card),hover=build_hit(ui,box);
    if (hover && ui->mouse_clicked && !build.catalog_moved) {
        choose(card);on=true;ui_pointer_consume(ui);
    }
    if (card.kind==CAT_MODEL) card.name=qlcg_lot_model(card_model(card))->name;
    thumbnail(ui,card,box,u);
    float caption=fminf(24*u,box.h*.27f);
    ui_draw_rect(ui,box.x+1,box.y+box.h-caption-1,box.w-2,caption,with_alpha(tk_of(ui,QL_SURFACE_HI),.84f));
    build_text(ui,(UiRect){box.x+4*u,box.y+box.h-caption,box.w-8*u,caption},
        12,on,true,card.name,tk_of(ui,QL_INK));
    if (on || hover) ui_draw_border(ui,box.x,box.y,box.w,box.h,on?2*u:1,tk_of(ui,on?QL_PRIMARY_UI:QL_LINE_PRIMARY));
}

enum { CATALOG_DRAG_GRID=1,CATALOG_DRAG_FILTERS };

static void catalog_scroll(UiContext *ui,UiRect body,UiRect track,float total,float u,int target,float *offset) {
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

static void catalog_filters(UiContext *ui,UiRect *grid,float u) {
    const int *group=item_group(build.filter);
    if (!group) return;
    const ItemCatalog *items=item_catalog(build.faction?build.faction->level:0);
    CatalogTab filters[ITEM_FILTERS_MAX]={{group[0],tr("build.item.all")}};
    int count=1;
    for (int i=1;i<ITEM_FILTERS_MAX && group[i];i++) {
        int id=group[i];
        if (items->count[id]) filters[count++]=(CatalogTab){id,tr(item_labels[id].label)};
    }
    if (count==1) return;

    float gap=4*u,row=qlcg_clampf((grid->h-(count-1)*gap)/count,22*u,30*u);
    float total=count*(row+gap)-gap,bar=total>grid->h+.5f?8*u:0;
    float width=100*u,px=build_font(ui,13,row*.84f);
    for (int i=0;i<count;i++) {
        float label=(float)ui_text_width_px(ui,UI_FACE_BODY,px,true,qlcg_i18n_content_text(filters[i].label));
        width=fmaxf(width,label+14*u);
    }
    width=fminf(width+bar,grid->w*.42f);
    UiRect rail={grid->x,grid->y,width-bar,grid->h};
    grid->x+=width+8*u;grid->w-=width+8*u;
    if (bar>0) {
        UiRect track={rail.x+rail.w,rail.y,bar,rail.h};
        catalog_scroll(ui,rail,track,total,u,CATALOG_DRAG_FILTERS,&build.filter_scroll);
    } else build.filter_scroll=0;

    bool blocked=ui->input_blocked;
    if (build.catalog_moved) ui->input_blocked=true;
    ui_clip_push(ui,rail.x,rail.y,rail.w,rail.h);
    for (int i=0;i<count;i++) {
        UiRect button={rail.x,rail.y+i*(row+gap)-build.filter_scroll,rail.w,row};
        if (build_button(ui,button,filters[i].label,BI_NONE,build.filter==filters[i].id)) {
            build.filter=filters[i].id;build.catalog_scroll=0;
        }
    }
    ui_clip_pop(ui);
    ui->input_blocked=blocked;
}

static void dock_corners(UiContext *ui,UiRect box,float u) {
    uint32_t ink=tk_of(ui,QL_ACCENT_UI);
    for (int y=0;y<2;y++) for (int x=0;x<2;x++) {
        float ox=box.x+(x?box.w-5*u:3*u),oy=box.y+(y?box.h-5*u:3*u);
        ui_draw_rect(ui,ox-(x?7*u:0),oy,9*u,2*u,ink);
        ui_draw_rect(ui,ox,oy-(y?7*u:0),2*u,9*u,ink);
    }
}

void build_catalog_draw(UiContext *ui,const BuildHud *hud) {
    UiRect box=hud->dock;
    float u=hud->unit,gap=6*u,pad=10*u;
    build_panel(ui,box,QL_SURFACE);
    bool blocked=ui->input_blocked,styles=build.styles;
    if (styles) ui->input_blocked=true;
    int upgrade=build.mode?-1:build_tent_upgrade_target();
    bool dimensions=!build.mode && ((build.action==B_PLACE && build.lot_type==LOT_CUSTOM) || build.action==B_RESIZE);
    bool options=build.mode || dimensions || build.action==B_ROAD || upgrade>=0;
    UiRect tabs={box.x+pad,box.y+6*u,box.w-2*pad,hud->tabs};
    if(build_can_open_parcel()) {
        const char *label=tr("build.editLot");
        float label_px=build_font(ui,13,tabs.h*.84f);
        float button_width=(float)ui_text_width_px(ui,UI_FACE_BODY,label_px,true,label)+40*u;
        UiRect edit={tabs.x+tabs.w-button_width,tabs.y,button_width,tabs.h};
        tabs.w-=button_width+gap;
        if(build_button(ui,edit,label,BI_HOUSE,true) && build_open_parcel()) {
            ui->input_blocked=blocked;
            return;
        }
    }
    UiRect controls=tabs;
    bool split=options && hud->split_dock;
    if (split) controls.y+=tabs.h+gap;
    else if (options) {
        controls.w=fminf(460*u,tabs.w*.47f);
        controls.x+=tabs.w-controls.w;
        tabs.w-=controls.w+gap;
    }
    catalog_tabs(ui,tabs,u);
    ui->input_blocked=blocked;
    if (options) catalog_options(ui,controls,4*u,upgrade,dimensions);
    if (styles) ui->input_blocked=true;
    float y=tabs.y+tabs.h+gap+(split?controls.h+gap:0);
    float preview_w=build.preview_folded?34*u:fminf(236*u,box.w*.29f);
    UiRect preview={box.x+pad,y,preview_w,box.y+box.h-y-8*u};
    UiRect grid={preview.x+preview.w+8*u,y,box.w-2*pad-preview.w-22*u,preview.h};
    if (build_can_edit_surface()) catalog_filters(ui,&grid,u);
    UiRect track={grid.x+grid.w+2*u,y,11*u,grid.h};
    float preferred=fminf(106*u,fmaxf(28*u,grid.h));
    int columns=qlcg_clampi((int)((grid.w+gap)/(preferred+gap)),1,CATALOG_COLUMNS_MAX);
    float card_w=fminf(preferred,(grid.w-(columns-1)*gap)/columns),stride=card_w+gap;
    int visible=columns*((int)ceilf(grid.h/stride)+1);
    int first=(int)(build.catalog_scroll/stride)*columns;
    CatalogPage page={.start=first,.visible=visible};
    catalog(&page);
    int rows=(page.count+columns-1)/columns;
    catalog_scroll(ui,grid,track,fmaxf(0,rows*stride-gap),u,CATALOG_DRAG_GRID,&build.catalog_scroll);
    first=(int)(build.catalog_scroll/stride)*columns;
    if (first!=page.start) {
        page=(CatalogPage){.start=first,.visible=visible};
        catalog(&page);
    }
    ui_clip_push(ui,grid.x,grid.y,grid.w,grid.h);
    for (int i=0;i<visible && page.start+i<page.count;i++) {
        Card card=page.cards[i];
        float at=grid.y+(page.start/columns+i/columns)*stride-build.catalog_scroll;
        UiRect tile={grid.x+(i%columns)*(card_w+gap),at,card_w,stride-gap};
        catalog_card(ui,tile,u,card);
        if (selected(card)) page.current=card;
    }
    ui_clip_pop(ui);
    ui_clip_push(ui,preview.x,preview.y,preview.w,preview.h);
    catalog_preview(ui,preview,u,page.current.name?page.current:page.first);
    ui_clip_pop(ui);
    if (!ui->mouse_down) build.catalog_moved=false;
    ui->input_blocked=blocked;
    dock_corners(ui,box,u);
    if (build.styles && build_can_edit_surface()) style_menu(ui,hud);
}

void build_draw_status(UiContext *ui,UiRect box,float u) {
    if (box.w<=0 || build_surface_selected()) return;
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
    const char *type=build_flag_target(build.cx,build.cz)?qlcg_flag_site_name(build.world,build.cx,build.cz):
        lot && lot->type!=LOT_FLAG?qlcg_chunk_type_name(qlcg_lot_type_def(lot->type)):"领地";
    MacroWorld *home=build_material_owner();
    int materials=qlcg_civ_materials(home,build.faction);
    if(build.action==B_ZONE) snprintf(title,sizeof(title),"%s · %s","区块用途设定",purposes[build.purpose]);
    else if(build.action==B_ROAD) {
        double metres=build_road_length();
        const char *name=build.road_style<0?"拆除":roads[build.road_style];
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
    ui_draw_rect(ui,box.x,box.y,3*u,box.h,tk_of(ui,QL_PRIMARY_UI));
    build_text(ui,(UiRect){box.x+10*u,box.y,box.w-19*u,box.h},12,true,true,title,tk_of(ui,QL_INK));
}

void build_dialog_open(int dialog) {
    build_stroke_end();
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
    if (build.dialog==BUILD_DIALOG_CONVERT) {
        if (!build_session_accept(build.instant_conversion)) return;
        game_build_close();return;
    }
    if (build.dialog==BUILD_DIALOG_CONFIRM && !build_session_accept(instant)) return;
    if (build.dialog==BUILD_DIALOG_CONFIRM || build.dialog==BUILD_DIALOG_CANCEL) game_build_close();
}
void build_dialog_draw(UiContext *ui) {
    bool confirm=build.dialog==BUILD_DIALOG_CONFIRM,shortage=build.dialog==BUILD_DIALOG_SHORT;
    bool convert=build.dialog==BUILD_DIALOG_CONVERT;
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
    const char *title=convert?tr("civ.wh.deficitTitle"):shortage?qlcg_civ_economy_block_name(build.block):tr(confirm?confirm_title:"build.cancelTitle");
    char body[192];
    const QlcgCivEconomySnapshot *stock=&build.stock;
    if(convert)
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
        if(build_button(ui,(UiRect){x,y,w,row-gap},tr(!convert && !confirm?"build.discard":convert || saving_lot?"build.confirm":"build.order"),BI_NONE,true)) {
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
    if(build_button(ui,(UiRect){x,y,w,row-gap},tr("build.keepEditing"),BI_NONE,false)) build.dialog=BUILD_DIALOG_NONE;
}
