#include "systems/model/plants/teng/teng_model.h"
#include "systems/model/plants/plant_formula_data.h"
#include "systems/model/plants/plant_forms.h"
#include <math.h>
#include <string.h>

typedef enum { CUCUMBER, BOTTLE_GOURD, GRAPE } VineCrop;

/* 叶缘按叶柄、侧裂、叶尖排列 */
static void vine_leaf(LpBuilder *b, VineCrop crop, const double at[3], double angle,
                      double length, double droop, LpRgb leaf, LpRgb shade, int simple) {
    PlantLeafShape outline = crop == GRAPE ? LEAF_FAN : LEAF_HEART;
    unsigned lobes = simple ? 0 : crop == GRAPE ? 5 : 3;
    qlcg_part_leaf(b, outline, lobes, at, angle, length, length*1.06,
                   length*.16, droop + length*.16, qlcg_lp_mix(leaf, shade, .25), LP_MAT_SOLID);
}

/* 瓜身纵剖面从果梗向下旋转 */
static void melon(LpBuilder *b, VineCrop crop, const double at[3], double size, double angle, LpRgb skin, int simple) {
    qlcg_part_gourd(b, crop == BOTTLE_GOURD, at, size, angle, skin, simple);
}

static void grape_bunch(LpBuilder *b, const double at[3], double size, double angle, LpRgb skin, int simple) {
    static const double berries[][3] = {{-.64,.60,.10},{.62,.67,.08},{-.05,1.19,.73},{.18,1.62,-.36},{-.08,2.30,.14}};
    for (int i=0; i<5; i++) {
        if (simple && (i==2 || i==3)) continue;
        double x=berries[i][0]*size, z=berries[i][2]*size;
        double center[3]={at[0]+cos(angle)*x-sin(angle)*z,at[1]-berries[i][1]*size,at[2]+sin(angle)*x+cos(angle)*z};
        double r=(i==4 ? .57 : .70)*size;
        if (simple && i==4) center[1]=at[1]-1.62*size;
        qlcg_part_fruit(b, FRUIT_BERRY, (unsigned)(i % 3), center, r, r*.93, r,
                        angle+i*.63, i%2 ? skin : qlcg_lp_lighten(skin,.14), LP_MAT_FRUIT);
    }
}

static void blossom(LpBuilder *b, const double at[3], double angle, double r, LpRgb color) {
    unsigned first = b->plant_instance_count;
    for (int i = 0; i < 5; i++)
        qlcg_part_leaf(b, LEAF_OBOVATE, 0, at, angle+i*TAU/5, r*1.28, r*.94,
                       r*.46, 0, color, LP_MAT_BLOOM);
    qlcg_lp_flower_group(b, first);
}

static void crop_vine(LpBuilder *b, const PdDef *def, int season, int form, VineCrop crop) {
    int simple=form==VEG_FORM_SIMPLE, seedling=def->state==PD_STATE_SEEDLING;
    int bare=def->state==PD_STATE_WITHERED || season==PD_SEASON_WINTER;
    int fruit=def->fruit && (def->state==PD_STATE_FRUITING || season==PD_SEASON_SUMMER || season==PD_SEASON_AUTUMN);
    int flower=def->bloom && (def->state==PD_STATE_FLOWERING || season==(crop==GRAPE ? PD_SEASON_SPRING : PD_SEASON_SUMMER));
    unsigned variant=qlcg_pa_shape_variant(def);
    double h=qlcg_pa_pnum(def,"height",1.8), spread=qlcg_pa_pnum(def,"spread",.38);
    if (season==PD_SEASON_SPRING) h*=crop==GRAPE ? .85 : .65;
    if (bare && crop!=GRAPE) h*=.37;
    h*=1+.055*variant;
    double phase=.73+1.6*crop+variant*1.94+qlcg_pa_pnum(def,"formulaPhase",0);
    int nodes = seedling ? 3 : qlcg_pa_js_round(fmax(4, (simple ? 4 : 7) * qlcg_pa_pnum(def, "formulaBranchFactor", 1)));
    double leaf_reach = qlcg_pa_pnum(def, "formulaLeafFactor", 1);
    LpRgb stem=qlcg_pa_tone(def,bare && def->state==PD_STATE_WITHERED ? "witheredStem" : "barkLight",1);
    if (bare && crop!=GRAPE) stem=qlcg_lp_wind_color(qlcg_lp_rgb(146,123,75),LP_WIND_BARK);
    LpRgb leaf=qlcg_pa_tone(def,"foliage",1), shade=qlcg_lp_mix(leaf,qlcg_pa_tone(def,"foliageDark",1),.52);
    double prev[3]={0,0,0};
    for (int i=1; i<=nodes; i++) {
        double t=(double)i/nodes, a=phase+t*TAU*(1.30+.15*variant);
        double wrap=i==nodes ? 0 : .034*h;
        double node[3]={wrap*cos(a),h*t,wrap*sin(a)};
        qlcg_part_stem(b, STEM_VINE, variant + (unsigned)crop, prev, node,
                       h*(crop==GRAPE ? .017 : .011)*(1-.52*t), .90, a, stem);
        memcpy(prev,node,sizeof(prev));
        if (i==nodes) continue;
        double bearing=phase+i*GOLDEN, len=spread*(.76+.24*sin(t*PI));
        if (i==nodes-1) len*=.73;
        double stalk=len*(bare ? .31 : .42);
        double end[3]={node[0]+stalk*cos(bearing),node[1]+stalk*.43,node[2]+stalk*sin(bearing)};
        qlcg_pa_vine_ribbon(b,node,end,bearing,h*.005,stem);
        if (bare) continue;
        vine_leaf(b,crop,end,bearing,len*leaf_reach,len*leaf_reach*(.24+.11*(i%3)),leaf,shade,simple || i==nodes-1);
        int fruit_node=i==(simple ? 2 : 3) || (!simple && i==5);
        if (fruit && fruit_node) {
            double tip[3]={end[0]+.07*h*cos(bearing+.7),end[1]-.045*h,end[2]+.07*h*sin(bearing+.7)};
            qlcg_pa_vine_ribbon(b,end,tip,bearing+.7,h*.006,stem);
            double size=h*(crop==GRAPE ? .070 : crop==CUCUMBER ? .255 : .24)*(i==5 ? .88 : 1);
            if (crop==GRAPE) grape_bunch(b,tip,size,bearing,qlcg_pa_tone(def,"fruit",1),simple);
            else melon(b,crop,tip,size,bearing,qlcg_pa_tone(def,"fruit",1),simple);
            qlcg_lp_socket(b,tip,LP_SOCKET_FRUIT_CROP);
        } else if (flower && (i==2 || (i==4 && !fruit)) && !(simple && fruit)) {
            blossom(b,end,bearing,len*(crop==GRAPE ? .14 : .29),qlcg_pa_tone(def,"bloom",1));
        } else if (!simple && i==nodes-1) {
            double curl[3]={end[0],end[1],end[2]};
            for (int k=1; k<=3; k++) {
                double theta=bearing+k*1.55;
                double next[3]={curl[0]+len*.19*cos(theta),curl[1]+len*.10,curl[2]+len*.19*sin(theta)};
                qlcg_pa_vine_ribbon(b,curl,next,theta,h*.003,stem);
                memcpy(curl,next,sizeof(curl));
            }
        }
    }
}

QLCG_SPECIES_FORMULA(nong, huanggua, VINE, HERBACEOUS, 4, 6, FORM_SITE_CROP, 0);

void qlcg_plant_nong_huanggua(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,CUCUMBER);
}

QLCG_SPECIES_FORMULA(nong, hulu, VINE, HERBACEOUS, 4, 6, FORM_SITE_CROP, 0);

void qlcg_plant_nong_hulu(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,BOTTLE_GOURD);
}

QLCG_SPECIES_FORMULA(nong, putao, VINE, HERBACEOUS, 4, 6, FORM_SITE_CROP, 0);

void qlcg_plant_nong_putao(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,GRAPE);
}
