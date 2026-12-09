enum { WINDOW_CANOPY=1, WINDOW_SHELF=2, WINDOW_OPEN_SHUTTERS=4, WINDOW_BARS_MAX=18 };
enum { WINDOW_CURVE_ARCH=1, WINDOW_CURVE_ROUNDED, WINDOW_CURVE_CAPSULE, WINDOW_CURVE_POINTS=12 };
static const double curved_window_projection=.025;

typedef struct { QlcgBuildingMaterial material; uint32_t rgb; } WindowFinish;
typedef struct { float left,right,bottom,top; WindowFinish finish; } WindowBar;
typedef struct {
    const char *id;
    QlcgWindowOpening opening;
    float half_width,bottom,top;
    WindowFinish frame,jamb,sill,lintel;
    unsigned extras,bar_count;
    WindowBar bars[WINDOW_BARS_MAX];
    unsigned curve;
    WindowFinish pane;
} WindowProfile;

static const WindowProfile window_profiles[]={
#include "systems/model/buildings/items/windows/fitted_window_profiles.inc"
#include "systems/model/buildings/items/windows/laboratory_profiles.inc"
};

static const WindowProfile *window_profile(const char *id) {
    static const char prefix[]="item_windows_";
    if(strncmp(id,prefix,sizeof(prefix)-1)) return NULL;
    id+=sizeof(prefix)-1;
    for(unsigned i=0;i<COUNT(window_profiles);i++)
        if(!strcmp(id,window_profiles[i].id)) return window_profiles+i;
    return NULL;
}

static const WindowProfile *fitted_window_profile(const FittedItem *fit) {
    return window_profile(fit->layout && fit->layout->window_profile?
        fit->layout->window_profile:fit->base->model.id);
}

static bool window_has_pane(const WindowProfile *profile) {
    return profile && (profile->pane.material || profile->pane.rgb);
}

bool qlcg_building_window_opening(int handle,QlcgWindowOpening *out) {
    const FittedItem *fit=fitted_at(handle);
    if(!fit || fit->base->category!=QLCG_ITEM_WINDOW || !fit->cm[2] || !out) return false;
    *out=fit->window;
    return true;
}

int qlcg_building_window_pane_material(int handle) {
    const FittedItem *fit=fitted_at(handle);
    const QlcgBuildingItem *source=fit?fit->base:qlcg_building_item_from_handle(handle);
    if(!source || source->category!=QLCG_ITEM_WINDOW) return -1;
    const WindowProfile *profile=fit?fitted_window_profile(fit):window_profile(source->model.id);
    if(window_has_pane(profile)) return profile->pane.material;
    const QlcgBuildingModel *model=&source->model;
    for(unsigned i=0;i<model->material_span_count;i++)
        if(qlcg_material_code(model->material_spans[i])==QLCG_BMAT_PAPER) return QLCG_BMAT_PAPER;
    return QLCG_BMAT_GLASS;
}

void qlcg_window_outline(const QlcgWindowOpening *opening,float xy[4][2]) {
    float x=opening->x,y=opening->y,w=opening->half_width,h=opening->half_height;
    if(opening->diamond) {
        memcpy(xy,(float[4][2]){{x,y-h},{x+w,y},{x,y+h},{x-w,y}},sizeof(float[4][2]));
    } else {
        memcpy(xy,(float[4][2]){{x-w,y-h},{x+w,y-h},{x+w,y+h},{x-w,y+h}},sizeof(float[4][2]));
    }
}

static LpRgb window_rgb(WindowFinish finish) {
    return (LpRgb){(finish.rgb>>16)&255,(finish.rgb>>8)&255,finish.rgb&255};
}

static bool window_flank(const WindowProfile *profile,const WindowBar *bar) {
    const QlcgWindowOpening *opening=&profile->opening;
    return bar->right<=opening->x-opening->half_width+.035f || bar->left>=opening->x+opening->half_width-.035f;
}

static bool window_shelf(const WindowProfile *profile,const WindowBar *bar) {
    return (profile->extras&WINDOW_SHELF) && bar->top<profile->opening.y-profile->opening.half_height;
}

static bool fitted_window_mesh(FittedItem *fit);

static bool fitted_window_metadata(FittedItem *fit) {
    const WindowProfile *profile=fitted_window_profile(fit);
    if(!profile) return false;
    fit->window=profile->opening;
    QlcgBuildingModel *model=&fit->item.model;
    double casing=fit->cm[2]*.005+.012,half_depth=casing;
    if(profile->curve) half_depth+=curved_window_projection;
    double half_width=profile->half_width;
    double bottom=profile->bottom,top=profile->top;
    if(profile->extras&WINDOW_CANOPY) half_depth+=.16;
    for(unsigned i=0;i<profile->bar_count;i++) {
        const WindowBar *bar=profile->bars+i;
        half_width=fmax(half_width,fmax(-bar->left,bar->right));
        bottom=fmin(bottom,bar->bottom);
        top=fmax(top,bar->top);
        if(window_flank(profile,bar)) half_depth=fmax(half_depth,casing+.042);
        if(window_shelf(profile,bar)) half_depth=fmax(half_depth,casing+.20);
    }
    memcpy(model->bounds_min,(float[]){(float)-half_width,(float)bottom,(float)-half_depth},sizeof(model->bounds_min));
    memcpy(model->bounds_max,(float[]){(float)half_width,(float)top,(float)half_depth},sizeof(model->bounds_max));
    memcpy(model->plot_size,(float[]){(float)(2*half_width),(float)(top-bottom),(float)(2*half_depth)},sizeof(model->plot_size));
    fit->item.mount_depth=(float)fit->cm[2]*.01f;
    model->material_spans=NULL;
    model->material_span_count=0;
    model->sockets=NULL;
    model->socket_count=0;
    model->collider_data=NULL;
    model->collider_count=0;
    model->packed_collider_offset=0;
    model->draws=fit->window_draws;
    model->draw_count=2;
    /* 上传前套用成品色板 */
    return fitted_window_mesh(fit);
}

static void window_points(const float xy[4][2],double depth,double points[4][3]) {
    for(int i=0;i<4;i++) {
        points[i][0]=xy[i][0];
        points[i][1]=xy[i][1];
        points[i][2]=depth;
    }
}

static void window_ring(QlcgItemBuilder *builder,const WindowProfile *profile,
                        const float inside[4][2],double depth) {
    float outside[4][2];
    QlcgWindowOpening outline={0,(profile->top+profile->bottom)*.5f,profile->half_width,
                               (profile->top-profile->bottom)*.5f,profile->opening.diamond};
    qlcg_window_outline(&outline,outside);
    double outer[2][4][3],inner[2][4][3];
    for(int face=0;face<2;face++) {
        double z=face?depth:-depth;
        window_points(outside,z,outer[face]);
        window_points(inside,z,inner[face]);
    }
    WindowFinish sides[]={profile->sill,profile->jamb,profile->lintel,profile->jamb};
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        WindowFinish finish=profile->opening.diamond?profile->frame:sides[i];
        QlcgBuildingMaterial material=finish.material;
        LpRgb rgb=window_rgb(finish);
        qlcg_item_quad(builder,inner[1][i],outer[1][i],outer[1][j],inner[1][j],material,rgb);
        qlcg_item_quad(builder,inner[0][j],outer[0][j],outer[0][i],inner[0][i],material,rgb);
        qlcg_item_quad(builder,inner[0][i],inner[1][i],inner[1][j],inner[0][j],material,rgb);
        qlcg_item_quad(builder,outer[0][j],outer[1][j],outer[1][i],outer[0][i],material,rgb);
    }
}

static int curved_window_outline(unsigned curve,double w,double bottom,double top,
                                 double z,double lap,double points[WINDOW_CURVE_POINTS][3]) {
    const double half_pi=1.5707963267948966;
    double h=top-bottom;
    if(curve==WINDOW_CURVE_ARCH) {
        memcpy(points,(double[2][3]){{-w-lap,bottom-lap,z},{w+lap,bottom-lap,z}},
               sizeof(double[2][3]));
        for(int i=0;i<=8;i++) {
            double angle=i*half_pi*.25;
            double y=lap?top+lap:top-h*.40*(1-sin(angle));
            double x=w*cos(angle);
            if(lap && (i==0 || i==8)) x+=copysign(lap,x);
            memcpy(points[2+i],(double[3]){x,y,z},sizeof(double[3]));
        }
        return 11;
    }
    double ry=h*(curve==WINDOW_CURVE_CAPSULE?.45:.33);
    double rx=curve==WINDOW_CURVE_CAPSULE?fmin(w*.80,ry*1.23):fmin(w*.42,ry*1.34);
    for(int corner=0;corner<4;corner++) {
        double sx=corner<2?1:-1,sy=corner==1 || corner==2?1:-1;
        double y=sy>0?top:bottom;
        for(int step=0;step<3;step++) {
            double angle=(corner-1+step*.5)*half_pi;
            double x=sx*(w-rx)+rx*cos(angle), vy=y-sy*ry+ry*sin(angle);
            if(lap) {
                bool horizontal=(corner&1)!=(step==0);
                if(step==1 || !horizontal) x=sx*(w+lap);
                if(step==1 || horizontal) vy=y+sy*lap;
            }
            memcpy(points[3*corner+step],(double[3]){x,vy,z},sizeof(double[3]));
        }
    }
    return WINDOW_CURVE_POINTS;
}

static unsigned curved_window(QlcgItemBuilder *builder,const WindowProfile *profile,double depth,
                              WindowFinish pane_finish) {
    const QlcgWindowOpening *fit=&profile->opening;
    double bottom=fit->y-fit->half_height,top=fit->y+fit->half_height;
    double cut[2][WINDOW_CURVE_POINTS][3],inner[2][WINDOW_CURVE_POINTS][3];
    double casing[2][WINDOW_CURVE_POINTS][3],rim[2][WINDOW_CURVE_POINTS][3];
    double pane[WINDOW_CURVE_POINTS][3];
    int count=curved_window_outline(profile->curve,fit->half_width,bottom,top,0,0,pane);
    for(int i=0;i<count;i++) qlcg_item_triangle(builder,(double[3]){0,fit->y,0},pane[i],pane[(i+1)%count],
                                               pane_finish.material,window_rgb(pane_finish));
    for(int side=0;side<2;side++) {
        double sign=side?1:-1;
        curved_window_outline(profile->curve,fit->half_width,bottom,top,sign*(depth-.034),.006,cut[side]);
        curved_window_outline(profile->curve,fit->half_width,bottom,top,sign*(depth-.034),0,inner[side]);
        curved_window_outline(profile->curve,profile->half_width,profile->bottom,profile->top,sign*depth,0,casing[side]);
        curved_window_outline(profile->curve,fit->half_width,bottom,top,sign*(depth-.029),0,rim[side]);
    }
    WindowFinish finish=profile->frame;
    LpRgb rgb=window_rgb(finish);
    for(int i=0;i<count;i++) {
        int j=(i+1)%count;
        qlcg_item_quad(builder,inner[1][i],cut[1][i],cut[1][j],inner[1][j],finish.material,rgb);
        qlcg_item_quad(builder,inner[0][j],cut[0][j],cut[0][i],inner[0][i],finish.material,rgb);
        qlcg_item_quad(builder,rim[1][i],casing[1][i],casing[1][j],rim[1][j],finish.material,rgb);
        qlcg_item_quad(builder,rim[0][j],casing[0][j],casing[0][i],rim[0][i],finish.material,rgb);
        qlcg_item_quad(builder,rim[0][i],rim[1][i],rim[1][j],rim[0][j],finish.material,rgb);
    }
    return 3u*(unsigned)count;
}

static void window_bars(QlcgItemBuilder *builder,const WindowProfile *profile,double depth) {
    for(unsigned i=0;i<profile->bar_count;i++) {
        const WindowBar *bar=profile->bars+i;
        double hx=(bar->right-bar->left)*.5,hy=(bar->top-bar->bottom)*.5;
        if(hx<=.001 || hy<=.001) continue;
        double x=(bar->left+bar->right)*.5,y=(bar->bottom+bar->top)*.5;
        LpRgb rgb=window_rgb(bar->finish);
        if(window_shelf(profile,bar)) {
            double z=bar->finish.material==QLCG_BMAT_BRASS?.175:.076;
            double hz=bar->finish.material==QLCG_BMAT_WOOD?.110:.025;
            for(int face=-1;face<=1;face+=2)
                qlcg_item_box(builder,x,y,face*(depth+z),hx,hy,hz,bar->finish.material,rgb);
            continue;
        }
        if((profile->extras&WINDOW_OPEN_SHUTTERS) && hx>.07 && hy>.20) {
            x+=copysign(hx*.35,x);
            hx*=.65;
        }
        if(window_flank(profile,bar)) {
            /* 侧窗扉及浮雕位于墙面两侧 */
            double z=depth+(hx>hy?.033:.010);
            for(int face=-1;face<=1;face+=2)
                qlcg_item_box(builder,x,y,face*z,hx,hy,.009,bar->finish.material,rgb);
            continue;
        }
        /* 次深度错开横竖窗棂 */
        double hz=hy>hx?fmin(depth*.56,.045):fmin(depth*.38,.030);
        qlcg_item_box(builder,x,y,0,hx,hy,hz,bar->finish.material,rgb);
    }
}

static void window_canopy(QlcgItemBuilder *builder,const WindowProfile *profile,double depth) {
    double x=profile->half_width-.02,y=profile->top-.045,tip_z=depth+.16;
    LpRgb color={124,88,58};
    for(int sign=-1;sign<=1;sign+=2) {
        double side=x*sign;
        double shape[4][3]={{side,y,sign*depth},{-side,y,sign*depth},
                            {-side,y-.095,sign*tip_z},{side,y-.095,sign*tip_z}};
        double below[4][3];
        memcpy(below,shape,sizeof(shape));
        for(int i=0;i<4;i++) below[i][1]-=.022;
        qlcg_item_quad(builder,shape[0],shape[1],shape[2],shape[3],QLCG_BMAT_WOOD,color);
        qlcg_item_quad(builder,below[3],below[2],below[1],below[0],QLCG_BMAT_WOOD,color);
        for(int i=0;i<4;i++) {
            int j=(i+1)&3;
            qlcg_item_quad(builder,shape[j],shape[i],below[i],below[j],QLCG_BMAT_WOOD,color);
        }
    }
}

static bool fitted_window_mesh(FittedItem *fit) {
    const WindowProfile *profile=fitted_window_profile(fit);
    if(!profile) return false;
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    double depth=fit->cm[2]*.005+.012;
    WindowFinish pane_finish=window_has_pane(profile)?profile->pane:
        (WindowFinish){QLCG_BMAT_GLASS,qlcg_building_material_rgb(QLCG_BMAT_GLASS)};
    unsigned pane_count=6;
    if(profile->curve) {
        depth+=curved_window_projection;
        pane_count=curved_window(&builder,profile,depth,pane_finish);
    } else {
        float outline[4][2];
        qlcg_window_outline(&fit->window,outline);
        double pane[4][3];
        window_points(outline,0,pane);
        qlcg_item_quad(&builder,pane[0],pane[1],pane[2],pane[3],pane_finish.material,window_rgb(pane_finish));
        window_ring(&builder,profile,outline,depth);
    }
    window_bars(&builder,profile,depth);
    if(profile->extras&WINDOW_CANOPY) window_canopy(&builder,profile,depth);
    if(!builder.failed) qlcg_lp_build(&builder.mesh,&fit->mesh);
    qlcg_lp_free(&builder.mesh);
    if(!fit->mesh.index_count) {free(builder.spans);return false;}
    fit->window_draws[0]=(QlcgBuildingDraw){.count=pane_count,.side=2,.polished_glass=pane_finish.material==QLCG_BMAT_GLASS};
    fit->window_draws[1]=(QlcgBuildingDraw){.start=pane_count,.count=fit->mesh.index_count-pane_count};
    if(fit->owned_spans) free(builder.spans);
    else {
        fit->owned_spans=builder.spans;
        fit->item.model.material_spans=builder.spans;
        fit->item.model.material_span_count=builder.count;
    }
    return true;
}
