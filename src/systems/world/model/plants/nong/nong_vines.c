#include "../teng/teng_model.h"
#include "../../plant_forms.h"
#include <math.h>
#include <string.h>

typedef enum { CUCUMBER, BOTTLE_GOURD, GRAPE } VineCrop;

/* 叶缘按叶柄、侧裂、叶尖排列 */
static void vine_leaf(LpBuilder *b, VineCrop crop, const double at[3], double angle,
                      double length, double droop, LpRgb leaf, LpRgb shade, int simple) {
    static const double cucumber[][2] = {{0,0},{-.10,.37},{.24,.55},{.47,.29},{1,0},{.47,-.29},{.24,-.55},{-.10,-.37}};
    static const double bottle[][2] = {{0,0},{-.15,.30},{.15,.57},{.63,.51},{1,0},{.63,-.51},{.15,-.57},{-.15,-.30}};
    static const double grape[][2] = {{0,0},{-.12,.43},{.23,.30},{.46,.63},{.58,.22},{1,0},{.58,-.22},{.46,-.63},{.23,-.30},{-.12,-.43}};
    static const double diamond[][2] = {{0,0},{.30,.48},{1,0},{.30,-.48}};
    const double (*edge)[2] = simple ? diamond : crop == CUCUMBER ? cucumber : crop == GRAPE ? grape : bottle;
    int count = simple ? 4 : crop == GRAPE ? 10 : 8;
    double x = cos(angle)*length, z = sin(angle)*length;
    double ridge[3] = {at[0]+.35*x, at[1]+length*.16-droop*.18, at[2]+.35*z};
    double points[10][3];
    for (int i=0; i<count; i++) {
        double along=edge[i][0], across=edge[i][1];
        points[i][0]=at[0]+along*x-across*z;
        points[i][1]=at[1]-along*droop+across*length*.18;
        points[i][2]=at[2]+along*z+across*x;
    }
    for (int i=0; i<count; i++)
        qlcg_lp_triangle(b,ridge,points[i],points[(i+1)%count],i<count/2 ? leaf : shade,LP_MAT_SOLID);
}

/* 瓜身纵剖面从果梗向下旋转 */
static void melon(LpBuilder *b, VineCrop crop, const double at[3], double size, double angle, LpRgb skin, int simple) {
    static const double cucumber[][2] = {{.14,.14},{.74,.15},{.92,.105}};
    static const double bottle[][2] = {{.15,.19},{.40,.095},{.68,.30},{.88,.25}};
    const double (*profile)[2] = crop == CUCUMBER ? cucumber : bottle;
    int layers=crop==CUCUMBER ? 3 : 4;
    int sides=simple ? 4 : crop==CUCUMBER ? 6 : 5;
    double rings[4][6][3], tip[3];
    double curve=crop==CUCUMBER ? .22*size : .025*size;
    for (int i=0; i<layers; i++) {
        double t=profile[i][0],r=size*profile[i][1];
        for (int j=0; j<sides; j++) {
            double a=angle+TAU*j/sides;
            rings[i][j][0]=at[0]+cos(angle)*curve*t*t+cos(a)*r;
            rings[i][j][1]=at[1]-size*t;
            rings[i][j][2]=at[2]+sin(angle)*curve*t*t+sin(a)*r;
        }
    }
    tip[0]=at[0]+cos(angle)*curve; tip[1]=at[1]-size; tip[2]=at[2]+sin(angle)*curve;
    for (int j=0; j<sides; j++) {
        int k=(j+1)%sides;
        LpRgb facet=crop==CUCUMBER && j%3==0 ? qlcg_lp_lighten(skin,.14) : skin;
        qlcg_lp_triangle(b,at,rings[0][k],rings[0][j],facet,LP_MAT_FRUIT);
        for (int i=0; i<layers-1; i++)
            qlcg_lp_quad(b,rings[i][j],rings[i][k],rings[i+1][k],rings[i+1][j],facet,LP_MAT_FRUIT);
        qlcg_lp_triangle(b,rings[layers-1][j],rings[layers-1][k],tip,facet,LP_MAT_FRUIT);
    }
}

static void grape_bunch(LpBuilder *b, const double at[3], double size, double angle, LpRgb skin, int simple) {
    static const double berries[][3] = {{-.64,.60,.10},{.62,.67,.08},{-.05,1.19,.73},{.18,1.62,-.36},{-.08,2.30,.14}};
    LpOpts o=qlcg_lp_opts();
    o.mat=LP_MAT_FRUIT;
    for (int i=0; i<5; i++) {
        if (simple && (i==2 || i==3)) continue;
        double x=berries[i][0]*size, z=berries[i][2]*size;
        double center[3]={at[0]+cos(angle)*x-sin(angle)*z,at[1]-berries[i][1]*size,at[2]+sin(angle)*x+cos(angle)*z};
        double r=(i==4 ? .57 : .70)*size;
        if (simple && i==4) center[1]=at[1]-1.62*size;
        o.rot_y=angle+i*.63;
        qlcg_lp_ico(b,center,(double[3]){r,r*.93,r},4,i%2 ? skin : qlcg_lp_lighten(skin,.14),&o);
    }
}

static void blossom(LpBuilder *b, const double at[3], double angle, double r, LpRgb color) {
    for (int i=0; i<5; i++) {
        double a=angle+i*TAU/5;
        double left[3]={at[0]+r*cos(a-.49),at[1]+r*.30,at[2]+r*sin(a-.49)};
        double tip[3]={at[0]+r*1.28*cos(a),at[1]+r*.46,at[2]+r*1.28*sin(a)};
        double right[3]={at[0]+r*cos(a+.49),at[1]+r*.30,at[2]+r*sin(a+.49)};
        qlcg_lp_triangle(b,at,right,tip,color,LP_MAT_BLOOM);
        qlcg_lp_triangle(b,at,tip,left,color,LP_MAT_BLOOM);
    }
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
    double phase=.73+1.6*crop+variant*1.94;
    int nodes=seedling ? 3 : simple ? 4 : 7;
    LpRgb stem=qlcg_pa_tone(def,bare && def->state==PD_STATE_WITHERED ? "witheredStem" : "barkLight",1);
    if (bare && crop!=GRAPE) stem=qlcg_lp_wind_color(qlcg_lp_rgb(146,123,75),LP_WIND_BARK);
    LpRgb leaf=qlcg_pa_tone(def,"foliage",1), shade=qlcg_lp_mix(leaf,qlcg_pa_tone(def,"foliageDark",1),.52);
    double prev[3]={0,0,0};
    for (int i=1; i<=nodes; i++) {
        double t=(double)i/nodes, a=phase+t*TAU*(1.30+.15*variant);
        double wrap=i==nodes ? 0 : .034*h;
        double node[3]={wrap*cos(a),h*t,wrap*sin(a)};
        qlcg_pa_vine_twig(b,prev,node,h*(crop==GRAPE ? .017 : .011)*(1-.52*t),.90,stem);
        memcpy(prev,node,sizeof(prev));
        if (i==nodes) continue;
        double bearing=phase+i*GOLDEN, len=spread*(.76+.24*sin(t*PI));
        if (i==nodes-1) len*=.73;
        double stalk=len*(bare ? .31 : .42);
        double end[3]={node[0]+stalk*cos(bearing),node[1]+stalk*.43,node[2]+stalk*sin(bearing)};
        qlcg_pa_vine_ribbon(b,node,end,bearing,h*.005,stem);
        if (bare) continue;
        vine_leaf(b,crop,end,bearing,len,len*(.24+.11*(i%3)),leaf,shade,simple || i==nodes-1);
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

void qlcg_plant_nong_huanggua(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,CUCUMBER);
}

void qlcg_plant_nong_hulu(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,BOTTLE_GOURD);
}

void qlcg_plant_nong_putao(LpBuilder *b, const PdDef *def, int season, int form) {
    crop_vine(b,def,season,form,GRAPE);
}
