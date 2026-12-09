#include "systems/model/buildings/items/item_geometry.h"
#include "core/math_util.h"
#include <math.h>

const QlcgBuildingSocket qlcg_item_pot_socket[]={
    {.name="socket_plant_hua_01",.position={0,.11,0},.quaternion={0,0,0,1},.plant_height=.5f},
};

void qlcg_item_flowerpot(QlcgItemBuilder *builder) {
    const LpRgb clay = qlcg_material_lp_rgb(QLCG_BMAT_CERAMIC),
                rim = qlcg_material_lp_rgb_shade(QLCG_BMAT_CERAMIC, 1.12),
                interior = qlcg_material_lp_rgb_shade(QLCG_BMAT_CERAMIC, 0.82);
    enum { SIDES=10 };
    qlcg_item_prism(builder,(double[]){0,0,0},.29,.29,.04,.11,SIDES,QLCG_BMAT_CERAMIC,interior);
    for (int i=0;i<SIDES;i++) {
        double a=2*QLCG_PI*i/SIDES,b=2*QLCG_PI*((i+1)%SIDES)/SIDES;
        double ax=cos(a),az=sin(a),bx=cos(b),bz=sin(b);
        double wall_a[]={.29*ax,.37,.29*az},wall_b[]={.29*bx,.37,.29*bz};
        double lip_a[]={.33*ax,.37,.33*az},lip_b[]={.33*bx,.37,.33*bz};
        double top_a[]={.33*ax,.46,.33*az},top_b[]={.33*bx,.46,.33*bz};
        double inner_a[]={.258*ax,.46,.258*az},inner_b[]={.258*bx,.46,.258*bz};
        qlcg_item_quad(builder,(double[]){.29*ax,.11,.29*az},wall_a,wall_b,
                      (double[]){.29*bx,.11,.29*bz},QLCG_BMAT_CERAMIC,clay);
        qlcg_item_quad(builder,wall_a,lip_a,lip_b,wall_b,QLCG_BMAT_CERAMIC,rim);
        qlcg_item_quad(builder,lip_a,top_a,top_b,lip_b,QLCG_BMAT_CERAMIC,rim);
        qlcg_item_quad(builder,top_a,inner_a,inner_b,top_b,QLCG_BMAT_CERAMIC,rim);
        qlcg_item_quad(builder,(double[]){.24*ax,.11,.24*az},(double[]){.24*bx,.11,.24*bz},
                      inner_b,inner_a,QLCG_BMAT_CERAMIC,interior);
    }
}
