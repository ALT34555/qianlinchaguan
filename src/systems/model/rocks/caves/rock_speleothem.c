#include "rock_speleothem.h"
#include "systems/model/rocks/rock_def.h"
#include <math.h>
#include <stdbool.h>

enum { SIDES=8, LEVELS=8, FOLDS=8 };

static LpRgb limestone(int variant, double mineral) {
    LpRgb calcite=variant?qlcg_lp_rgb(221,202,172):qlcg_lp_rgb(204,190,158);
    LpRgb clay=variant?qlcg_lp_rgb(157,106,70):qlcg_lp_rgb(147,120,94);
    return qlcg_lp_mix(calcite,clay,mineral);
}

static void band(RockBuilder *b, const double a[3], const double p[3],
                 const double q[3], const double z[3], LpRgb color, bool reverse) {
    if(reverse) qlcg_rock_quad(b,a,z,q,p,color,ROCK_MAT_SOLID);
    else qlcg_rock_quad(b,a,p,q,z,color,ROCK_MAT_SOLID);
}

static void deposit(RockBuilder *b, int variant, bool hanging) {
    static const double levels[LEVELS]={0,.13,.26,.39,.53,.69,.85,1};
    static const double radius[2][2][LEVELS]={
        {{.35,.36,.30,.235,.22,.165,.125,.067},{.31,.35,.26,.235,.178,.153,.102,.045}},
        {{.225,.172,.137,.118,.083,.065,.033,.007},{.257,.208,.149,.126,.114,.064,.039,.013}}
    };
    static const double ripple[SIDES]={1.05,.84,1.13,.91,1.06,.81,1.10,.93};
    static const double layers[LEVELS-1]={.52,.25,.69,.07,.41,.12,.21};
    double rings[LEVELS][SIDES][3];
    for(int j=0;j<LEVELS;j++) for(int i=0;i<SIDES;i++) {
        double t=levels[j], a=6.283185307179586*i/SIDES+.17*variant+.16*t;
        double r=radius[hanging][variant][j]*ripple[(i+variant)%SIDES];
        double wobble=j>0 && j<LEVELS-1?.037*sin(2*a+3*t):0;
        rings[j][i][0]=cos(a)*r+t*t*(variant?-.069:.043);
        rings[j][i][1]=(t+wobble)*(hanging?-1:1);
        rings[j][i][2]=sin(a)*r*(variant?.77:.91)+.052*t;
    }
    for(int j=0;j<LEVELS-1;j++) for(int i=0;i<SIDES;i++) {
        int next=(i+1)%SIDES;
        double stain=layers[j]*(1-.19*((i+variant)%3));
        band(b,rings[j][i],rings[j+1][i],rings[j+1][next],rings[j][next],limestone(variant,stain),hanging);
    }
    for(int i=1;i<SIDES-1;i++) {
        int left=hanging?i+1:i, right=hanging?i:i+1;
        qlcg_rock_tri(b,rings[0][0],rings[0][left],rings[0][right],limestone(variant,.49),ROCK_MAT_SOLID);
        qlcg_rock_tri(b,rings[LEVELS-1][0],rings[LEVELS-1][right],rings[LEVELS-1][left],
                      limestone(variant,.09),ROCK_MAT_SOLID);
    }
}

static void curtain(RockBuilder *b, int variant) {
    static const double edge[2][FOLDS]={
        {.32,.54,.43,.78,.63,1,.71,.40}, {.39,.68,.58,.92,1,.73,.62,.28}
    };
    static const double pleat[FOLDS]={-.045,.088,-.091,.071,-.084,.127,-.055,.013};
    static const double strata[]={0,.28,.47,.55,.74,1};
    for(int i=0;i<FOLDS-1;i++) {
        for(unsigned j=0;j+1<sizeof(strata)/sizeof(*strata);j++) {
            double p[2][2][2][3];
            for(int end=0;end<2;end++) for(int level=0;level<2;level++) {
                int k=i+end;
                double t=strata[j+level], x=-.61+.174*k+.17*t;
                double z=pleat[k]*(1+.65*t)+.13*t*t*cos(.93*k);
                double y=-(t+.06*t*(1-t)*sin(k))*edge[variant][k];
                double width=.051-.037*t;
                for(int face=0;face<2;face++) {
                    p[face][level][end][0]=x;
                    p[face][level][end][1]=y;
                    p[face][level][end][2]=z+(face?width:-width);
                }
            }
            LpRgb vein=limestone(variant,j==2?.77:.21+.065*(i%3));
            band(b,p[0][0][0],p[0][1][0],p[0][1][1],p[0][0][1],vein,true);
            band(b,p[1][0][0],p[1][1][0],p[1][1][1],p[1][0][1],vein,false);
            if(i==0) band(b,p[1][0][0],p[0][0][0],p[0][1][0],p[1][1][0],vein,false);
            if(i==FOLDS-2) band(b,p[0][0][1],p[1][0][1],p[1][1][1],p[0][1][1],vein,false);
            if(j==0) band(b,p[0][0][0],p[0][0][1],p[1][0][1],p[1][0][0],vein,true);
            if(j+2==sizeof(strata)/sizeof(*strata))
                band(b,p[0][1][0],p[1][1][0],p[1][1][1],p[0][1][1],vein,true);
        }
    }
}

void qlcg_speleothem_build(int index, RockGeometry *out) {
    int kind=index/ROCK_SPELEOTHEM_VARIANTS, variant=index%ROCK_SPELEOTHEM_VARIANTS;
    if(index<0 || index>=ROCK_SPELEOTHEM_COUNT) return;
    LpRng rng;
    qlcg_lp_rng_seed(&rng,0x534c494du+(unsigned)index);
    RockBuilder b;
    qlcg_rock_builder_init(&b,&rng);
    if(kind==SPELEOTHEM_CURTAIN) curtain(&b,variant);
    else deposit(&b,variant,kind==SPELEOTHEM_STALACTITE);
    qlcg_rock_build(&b,out);
    qlcg_rock_builder_free(&b);
}
