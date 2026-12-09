#include "build_internal.h"
#include "systems/civilization/faction_naming.h"
#include "systems/civilization/world_governance.h"
#include "systems/world/world_infinite.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { GOV_ROWS=144, GOV_RESOURCE_ROWS=48 };
enum { PAGE_INSTITUTIONS,PAGE_ORDERS,PAGE_TRAITS,PAGE_RESOURCES,PAGE_DIPLOMACY,PAGE_COUNT };
enum { ACT_REGIME,ACT_POLICY,ACT_ORDER,ACT_RESPONSE,ACT_DIPLOMACY,ACT_TOTAL };

typedef struct { QlcgDollRef ref; uint32_t id; int type,a,b; const char *label; bool selected; } Action;
typedef struct { char text[224],detail[224]; Action actions[5]; unsigned count; } Row;

static struct {
    QlcgDollRef opened;
    Row rows[GOV_ROWS];
    int page,count,top,cursor,choice,visible;
    bool total,resource_cached;
    int resource_day;
    size_t resource_count;
    QlcgGovResource cached[GOV_RESOURCE_ROWS];
} dashboard;

static const char *const tabs[PAGE_COUNT]={"gov.regimes","gov.orders","gov.traits","gov.resources","gov.diplomacy"};
static const char *const slots[GOV_SLOT_TYPES]={"gov.slot.civic","gov.slot.admin","gov.slot.military","gov.slot.foreign","gov.slot.wild"};

static void select_tab(int page) {
    dashboard.page=page;
    dashboard.top=dashboard.cursor=dashboard.choice=0;
    dashboard.resource_cached=false;
}

void flag_governance_open(MacroWorld *home) {
    dashboard.opened=qlcg_polity_faction_ref(home,build.faction);
    dashboard.total=false;dashboard.count=0;
    select_tab(PAGE_INSTITUTIONS);
    qlcg_governance_touch(home,build.faction,true);
}

void flag_governance_close(void) {
    if (g_app.world && dashboard.opened.camp_uid[0]) {
        MacroWorld *home=qlcg_infinite_find(g_app.world,dashboard.opened.plane_x,dashboard.opened.plane_z);
        qlcg_governance_touch(home,NULL,false);
    }
    dashboard.opened=(QlcgDollRef){0};
}

static Row *row(const char *text) {
    if (dashboard.count>=GOV_ROWS) return NULL;
    Row *r=dashboard.rows+dashboard.count++;
    r->count=0;r->detail[0]=0;
    snprintf(r->text,sizeof(r->text),"%s",text);
    return r;
}

static void action(Row *r,Action command) {
    if (r && r->count<sizeof(r->actions)/sizeof(*r->actions)) r->actions[r->count++]=command;
}

static bool can_govern(MacroWorld *home) {
    return qlcg_governance_player(home,build.faction) && home->last_civ_day==floor(g_app.clock.unix_ms/86400000.);
}

static void apply(MacroWorld *home,Action a) {
    dashboard.resource_cached=false;
    if (a.type==ACT_TOTAL) {dashboard.total=!dashboard.total;return;}
    if (!can_govern(home)) return;
    TerritoryFaction *f=(TerritoryFaction *)build.faction;
    switch (a.type) {
    case ACT_REGIME: qlcg_governance_reform(home,f,(unsigned)a.a);break;
    case ACT_POLICY: qlcg_governance_set_policy(home,f,(unsigned)a.a,(QlcgFactionPolicyMode)a.b);break;
    case ACT_ORDER: qlcg_governance_issue(home,f,(unsigned)a.a);break;
    case ACT_RESPONSE: qlcg_governance_order_action(home,f,a.ref,a.id,a.a!=0);break;
    case ACT_DIPLOMACY: qlcg_governance_diplomatic_action(home,f,a.ref,(QlcgPolityEvent)a.a);break;
    }
}

static const TerritoryFaction *find(const MacroWorld *w,QlcgDollRef ref) {
    const TerritoryFaction *f=qlcg_polity_find_faction(qlcg_infinite_find(w,ref.plane_x,ref.plane_z),ref.camp_uid);
    return qlcg_faction_has_territory(f)?f:NULL;
}

static const char *ref_name(const MacroWorld *w,QlcgDollRef ref) {
    const TerritoryFaction *f=find(w,ref);
    return f?qlcg_faction_display_name(f):tr("gov.no_target");
}

static void institutions(MacroWorld *home,bool edit) {
    const TerritoryFaction *f=build.faction,*root=qlcg_polity_root(home,f);
    unsigned current=qlcg_governance_regime_id(home,f);
    const QlcgGovRegime *regime=qlcg_governance_regime(current);
    Row *header=row(tr(regime->key));
    bool border=qlcg_governance_border_child(home,f);
    snprintf(header->detail,sizeof(header->detail),"%s %u · %s%s%s",tr("gov.degree"),
        qlcg_governance_unlocked(home,f),qlcg_faction_display_name(root),border?" · ":"",border?tr("gov.border_child"):"");
    char names[224]={0};size_t used=0;
    for (unsigned i=0;i<GOV_SLOT_TYPES;i++) if (regime->slots[i] && used<sizeof(names)-1) {
        int n=snprintf(names+used,sizeof(names)-used,"%s%s %u",used?" · ":"",tr(slots[i]),regime->slots[i]);
        if (n>0) used+=(size_t)n;
    }
    row(names);
    if (edit && f==root) for (unsigned i=1;i<=3u*qlcg_governance_unlocked(home,f);i++) {
        const QlcgGovRegime *choice=qlcg_governance_regime(i);
        Row *r=row(tr(choice->key));
        snprintf(r->detail,sizeof(r->detail),"%s %u",tr("gov.degree"),choice->degree);
        action(r,(Action){.type=ACT_REGIME,.a=(int)i,.label=i==current?"gov.active":"gov.choose",.selected=i==current});
    }
    uint16_t effective=qlcg_governance_policies(home,f);
    for (unsigned i=0;qlcg_governance_policy(i);i++) {
        uint16_t bit=(uint16_t)(1u<<i);
        if (!(regime->policies&bit)) continue;
        const QlcgGovPolicy *p=qlcg_governance_policy(i);
        Row *r=row(tr(p->key));
        static const char *const modes[]={"gov.inherit","gov.on","gov.off"};
        int mode=!(f->policies_declared&bit)?QLCG_POLICY_INHERIT:
            (f->policies_enabled&bit)?QLCG_POLICY_ON:QLCG_POLICY_OFF;
        snprintf(r->detail,sizeof(r->detail),"%s · %s · %s",tr(slots[p->category]),tr(modes[mode]),
            tr(effective&bit?"gov.active":"gov.inactive"));
        if (edit) for (int j=0;j<3;j++)
            action(r,(Action){.type=ACT_POLICY,.a=(int)i,.b=j,.label=modes[j],.selected=j==mode});
    }
}

static const char *resource_name(unsigned id) {
    static const char *const keys[]={"civ.food","civ.materials","civ.energy"};
    return id<GOV_RESOURCES_BASE?tr(keys[id]):"";
}

static void order_target(const MacroWorld *home,const QlcgGovOrder *o,char *out,size_t cap) {
    size_t used=0;out[0]=0;
    for (unsigned i=0;i<o->targets && used<cap-1;i++) {
        const QlcgGovTarget *t=o->target+i;
        int size=0;
        if ((o->kind==GOV_MATCH || o->kind==GOV_IMPORT) && i>0)
            size=snprintf(out+used,cap-used,"%s%s %s %d",used?" · ":"",ref_name(home,t->faction),
                resource_name((unsigned)t->reference),t->goal);
        else if (o->kind==GOV_CHILD_FOOD || o->kind==GOV_REPORT)
            size=snprintf(out+used,cap-used,"%s%s",used?" · ":"",ref_name(home,t->faction));
        else if (o->kind==GOV_HARVEST || o->kind==GOV_ALTAR || o->kind==GOV_CLAIM || o->kind==GOV_WORKS)
            size=snprintf(out+used,cap-used,"%s(%d, %d)",used?" · ":"",t->x,t->z);
        else if (o->kind==GOV_ROAD || o->kind==GOV_LINK)
            size=snprintf(out+used,cap-used,"%s#%d",used?" · ":"",t->reference+1);
        else if (o->kind==GOV_STOCK_FOOD || o->kind==GOV_STOCK_ENERGY)
            size=snprintf(out+used,cap-used,"%d",t->goal);
        if (size>0) used+=(size_t)size;
    }
}

static void orders(MacroWorld *home,bool edit) {
    const TerritoryFaction *f=build.faction;
    const QlcgGovRegime *regime=qlcg_governance_regime(qlcg_governance_regime_id(home,f));
    if (edit) for (unsigned i=0;i<2;i++) {
        Row *r=row(tr(qlcg_governance_order_key(regime->orders[i].kind)));
        QlcgGovOrder draft;
        if (qlcg_governance_preview_order(home,f,i,&draft)) {
            order_target(home,&draft,r->detail,sizeof(r->detail));
            action(r,(Action){.type=ACT_ORDER,.a=(int)i,.label="gov.issue"});
        } else snprintf(r->detail,sizeof(r->detail),"%s",tr("gov.no_target"));
    }
    QlcgGovOrder records[36];
    QlcgDollRef issuers[36];
    for (int incoming=0;incoming<2;incoming++) {
        size_t n=qlcg_governance_orders(home,f,incoming!=0,issuers,records,36);
        for (size_t i=0;i<n;i++) {
            const QlcgGovOrder *o=records+i;
            char line[224],target[120];
            order_target(home,o,target,sizeof(target));
            snprintf(line,sizeof(line),"%s  %u/%u",tr(qlcg_governance_order_key(o->kind)),o->progress,o->amount);
            Row *r=row(line);
            const char *const state[]={"gov.running","gov.waiting","gov.complete","gov.cancelled"};
            if (incoming)
                snprintf(r->detail,sizeof(r->detail),"%s · %s",ref_name(home,issuers[i]),tr(state[o->state]));
            else snprintf(r->detail,sizeof(r->detail),"%s%s%s",tr(state[o->state]),target[0]?" · ":"",target);
            if (!edit || o->state>=GOV_COMPLETE) continue;
            if (incoming) action(r,(Action){.type=ACT_RESPONSE,.ref=issuers[i],.id=o->id,.a=1,.label="gov.accept"});
            action(r,(Action){.type=ACT_RESPONSE,.ref=issuers[i],.id=o->id,.label=incoming?"gov.decline":"gov.withdraw"});
        }
    }
}

static void traits(MacroWorld *home) {
    static const char *const names[GOV_TRAITS]={"gov.expansion","gov.militancy","gov.centralization",
        "gov.obedience","gov.openness","gov.conservatism"};
    for (unsigned i=0;i<GOV_TRAITS;i++) {
        Row *r=row(tr(names[i]));
        snprintf(r->detail,sizeof(r->detail),"%d / 9",qlcg_governance_trait(home,build.faction,i));
    }
}

static void add_resource(QlcgGovResource *total,const QlcgGovResource *r) {
    total->stock=total->stock>INT_MAX-r->stock?INT_MAX:total->stock+r->stock;
    total->need=total->need>INT_MAX-r->need?INT_MAX:total->need+r->need;
    total->produce=total->produce>INT_MAX-r->produce?INT_MAX:total->produce+r->produce;
    total->exportable=total->exportable>INT_MAX-r->exportable?INT_MAX:total->exportable+r->exportable;
    total->source|=r->source;
    if (r->next_harvest && r->next_harvest<total->next_harvest) total->next_harvest=r->next_harvest;
}

static void resources(MacroWorld *home) {
    const TerritoryFaction *f=build.faction;
    const TerritoryFaction *root=qlcg_polity_root(home,f);
    bool aggregate=f==root && f->subtree_size>1 && dashboard.total;
    if (f==root && f->subtree_size>1) {
        Row *r=row(tr(aggregate?"gov.subtree":"gov.local"));
        action(r,(Action){.type=ACT_TOTAL,.label=aggregate?"gov.local":"gov.subtree"});
    }
    QlcgGovResource *entries=dashboard.cached;
    size_t n=dashboard.resource_count;
    if (!aggregate || !dashboard.resource_cached || dashboard.resource_day!=home->last_civ_day) {
        n=qlcg_governance_resources(home,f,entries,GOV_RESOURCE_ROWS);
        if (aggregate) for (int i=0;i<home->faction_count;i++) {
            const TerritoryFaction *child=home->factions+i;
            if (!child->active || child==f || qlcg_polity_root(home,child)!=root) continue;
            QlcgGovResource local[GOV_RESOURCE_ROWS];
            size_t count=qlcg_governance_resources(home,child,local,GOV_RESOURCE_ROWS);
            for (size_t j=0;j<count;j++) {
                size_t k=0;
                while (k<n && strcmp(entries[k].id,local[j].id)) k++;
                if (k<n) add_resource(entries+k,local+j);
                else if (n<GOV_RESOURCE_ROWS) entries[n++]=local[j];
            }
        }
        dashboard.resource_cached=aggregate;dashboard.resource_day=home->last_civ_day;dashboard.resource_count=n;
    }
    const char *const group[]={"gov.need","gov.production","gov.export"};
    for (int g=0;g<3;g++) {
        row(tr(group[g]));
        for (size_t i=0;i<n;i++) {
            const QlcgGovResource *r=entries+i;
            int qty=g==0?r->need:g==1?r->produce:r->exportable;
            if (!qty && !(g==1 && r->source)) continue;
            const InventoryItemInfo *item=r->item?inventory_item_info(inventory_item_find(r->id)):NULL;
            Row *entry=row(item?tr(item->name_key):tr(r->id));
            if (!entry) return;
            if (g==1 && r->next_harvest!=INT_MAX && r->next_harvest!=0) {
                int days=r->next_harvest-home->last_civ_day;
                snprintf(entry->detail,sizeof(entry->detail),tr("gov.forecast_harvest"),qty,days);
            } else snprintf(entry->detail,sizeof(entry->detail),tr(g==1 && !r->item?"gov.forecast":
                r->item?"gov.units":"gov.points"),qty);
        }
    }
}

static void diplomacy(MacroWorld *home,bool edit) {
    const TerritoryFaction *f=build.faction;
    QlcgGovDiplomacyView items[128];
    size_t n=qlcg_governance_diplomacy(home,f,items,128);
    for (size_t i=0;i<n && dashboard.count<GOV_ROWS;i++) {
        QlcgGovDiplomacyView p=items[i];
        Row *r=row(ref_name(home,p.partner));
        const char *const relations[]={"gov.neutral","gov.war","gov.allied","gov.friendly"};
        snprintf(r->detail,sizeof(r->detail),"%s · %s %d · %s %s %d",tr(relations[p.status]),
            tr("gov.friction"),p.friction,tr("gov.match"),p.quantity?resource_name((unsigned)p.resource):"",p.quantity);
        if (!edit) continue;
        if (p.proposal && p.incoming)
            action(r,(Action){.type=ACT_DIPLOMACY,.a=p.proposal-1,.ref=p.partner,.label="gov.accept"});
        if (p.status==POLITY_NEUTRAL || p.status==POLITY_FRIENDLY) {
            if (p.status==POLITY_NEUTRAL)
                action(r,(Action){.type=ACT_DIPLOMACY,.a=POLITY_FORM_FRIENDSHIP,.ref=p.partner,.label="gov.friendly"});
            else action(r,(Action){.type=ACT_DIPLOMACY,.a=POLITY_END_FRIENDSHIP,.ref=p.partner,.label="gov.end_friend"});
            action(r,(Action){.type=ACT_DIPLOMACY,.a=POLITY_FORM_ALLIANCE,.ref=p.partner,.label="gov.ally"});
            action(r,(Action){.type=ACT_DIPLOMACY,.a=POLITY_DECLARE_WAR,.ref=p.partner,.label="gov.declare"});
        } else action(r,(Action){.type=ACT_DIPLOMACY,.a=p.status==POLITY_AT_WAR?POLITY_PEACE:POLITY_END_ALLIANCE,
            .ref=p.partner,.label=p.status==POLITY_AT_WAR?"gov.peace":"gov.end_ally"});
        if (p.local_override)
            action(r,(Action){.type=ACT_DIPLOMACY,.a=POLITY_CLEAR_OVERRIDE,.ref=p.partner,.label="gov.inherit_relation"});
    }
}

static void scroll_to_cursor(void) {
    if (dashboard.cursor<dashboard.top) dashboard.top=dashboard.cursor;
    if (dashboard.visible>0 && dashboard.cursor>=dashboard.top+dashboard.visible)
        dashboard.top=dashboard.cursor-dashboard.visible+1;
}

void flag_governance_key(unsigned key) {
    if (key==QL_KEY_ESCAPE) {flag_governance_close();build.flag_page=FLAG_ACTIONS;return;}
    MacroWorld *home=build_flag_home();
    if (!home) {game_build_close();return;}
    if (key==QL_KEY_TAB) {select_tab((dashboard.page+1)%PAGE_COUNT);return;}
    if (!dashboard.count) return;
    int change=key==QL_KEY_UP?-1:key==QL_KEY_DOWN?1:key==QL_KEY_PRIOR?-dashboard.visible:key==QL_KEY_NEXT?dashboard.visible:0;
    if (change) {
        dashboard.cursor=qlcg_clampi(dashboard.cursor+change,0,dashboard.count-1);
        dashboard.choice=0;scroll_to_cursor();return;
    }
    Row *current=dashboard.rows+dashboard.cursor;
    if (!current->count) return;
    if (key==QL_KEY_LEFT || key==QL_KEY_RIGHT)
        dashboard.choice=(dashboard.choice+(key==QL_KEY_RIGHT?1:(int)current->count-1))%(int)current->count;
    if (key==QL_KEY_RETURN && dashboard.choice<(int)current->count) apply(home,current->actions[dashboard.choice]);
}

void flag_governance_draw(UiContext *ui,MacroWorld *home) {
    float safe_width=ui->win_w-ui->safe_edges[0]-ui->safe_edges[2];
    float safe_height=ui->win_h-ui->safe_edges[1]-ui->safe_edges[3];
    float w=fminf(670*ui->met.size,safe_width*.96f),h=fminf(620*ui->met.size,safe_height*.94f);
    float x=ui->safe_edges[0]+(safe_width-w)*.5f,y=ui->safe_edges[1]+(safe_height-h)*.5f;
    float pad=fminf(12*ui->met.size,w*.035f),height=fminf(44*ui->met.size,h/5);
    float font=fminf(15*ui->met.scale,height*.43f);
    ui_draw_rect(ui,0,0,(float)ui->win_w,(float)ui->win_h,ui_rgba(0,0,0,95));
    ui_draw_rect(ui,x,y,w,h,ui->pal.bg_card);ui_draw_border(ui,x,y,w,h,1,ui->pal.border_gold);
    x+=pad;y+=pad;w-=2*pad;
    char title[224];
    snprintf(title,sizeof(title),"%s · %s",tr("flag.governance"),qlcg_faction_display_name(build.faction));
    float back=fminf(84*ui->met.size,w*.23f);
    ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x,y+height*.20f,w-back-pad,0,title,ui->pal.text_main);
    if (ui_button(ui,x+w-back,y,back,height-pad*.4f,tr("doll.back"),false,false)) {
        ui_pointer_consume(ui);flag_governance_key(QL_KEY_ESCAPE);return;
    }
    y+=height;
    float width=(w-pad*(PAGE_COUNT-1)*.4f)/PAGE_COUNT;
    for (int i=0;i<PAGE_COUNT;i++)
        if (ui_button(ui,x+i*(width+pad*.4f),y,width,height-pad*.4f,tr(tabs[i]),i==dashboard.page,false)) {
            ui_pointer_consume(ui);select_tab(i);
        }
    y+=height+pad*.3f;
    dashboard.count=0;
    bool edit=can_govern(home);
    switch (dashboard.page) {
    case PAGE_INSTITUTIONS: institutions(home,edit);break;
    case PAGE_ORDERS: orders(home,edit);break;
    case PAGE_TRAITS: traits(home);break;
    case PAGE_RESOURCES: resources(home);break;
    case PAGE_DIPLOMACY: diplomacy(home,edit);break;
    }
    dashboard.visible=qlcg_clampi((int)((h-2*height-3*pad)/height)-1,1,GOV_ROWS);
    int max_top=qlcg_clampi(dashboard.count-dashboard.visible,0,GOV_ROWS);
    if (ui->wheel_delta) dashboard.top=qlcg_clampi(dashboard.top+(ui->wheel_delta>0?-1:1),0,max_top);
    dashboard.top=qlcg_clampi(dashboard.top,0,max_top);
    dashboard.cursor=qlcg_clampi(dashboard.cursor,0,dashboard.count?dashboard.count-1:0);
    for (int n=0;n<dashboard.visible && dashboard.top+n<dashboard.count;n++,y+=height) {
        int i=dashboard.top+n;
        Row *r=dashboard.rows+i;
        float button_width=fminf(75*ui->met.size,w/(r->count+3));
        float text_width=w-r->count*(button_width+pad*.35f);
        if (i==dashboard.cursor) ui_draw_border(ui,x,y,w,height-pad*.25f,1,ui->pal.border_gold);
        ui_draw_text_ellipsis(ui,UI_FACE_BODY,font,true,x+pad*.35f,y+height*(r->detail[0]?.09f:.25f),
            text_width-pad*.6f,0,r->text,ui->pal.text_main);
        if (r->detail[0])
            ui_draw_text_ellipsis(ui,UI_FACE_BODY,font*.84f,false,x+pad*.35f,y+height*.52f,
                text_width-pad*.6f,0,r->detail,ui->pal.text_main);
        for (unsigned j=0;j<r->count;j++) {
            if (ui_button(ui,x+text_width+j*(button_width+pad*.35f),y+height*.11f,button_width,height*.72f,
                tr(r->actions[j].label),r->actions[j].selected,i==dashboard.cursor && j==(unsigned)dashboard.choice)) {
                dashboard.cursor=i;dashboard.choice=(int)j;ui_pointer_consume(ui);apply(home,r->actions[j]);return;
            }
        }
    }
    if (max_top) {
        float button=fminf(96*ui->met.size,w*.25f);
        if (ui_button(ui,x,y,button,height-pad*.6f,"↑",false,false)) {
            dashboard.top=qlcg_clampi(dashboard.top-dashboard.visible,0,max_top);ui_pointer_consume(ui);
        }
        if (ui_button(ui,x+w-button,y,button,height-pad*.6f,"↓",false,false)) {
            dashboard.top=qlcg_clampi(dashboard.top+dashboard.visible,0,max_top);ui_pointer_consume(ui);
        }
    }
}
