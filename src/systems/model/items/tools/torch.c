#include "systems/model/buildings/items/item_geometry.h"
#include "systems/world/caves/cave_works.h"
#include "torch.h"
#include <stdlib.h>

const QlcgBuildingSocket qlcg_item_torch_flame[] = {
    {.name="socket_fire", .position={0,.99,0}, .quaternion={0,0,0,1}}
};

void qlcg_item_torch(QlcgItemBuilder *builder) {
    const double center[] = {0,0,0};
    qlcg_item_prism(builder,center,QLCG_TORCH_SHAFT_RADIUS,QLCG_TORCH_SHAFT_RADIUS,0,.82,6,
                    QLCG_BMAT_WOOD,qlcg_material_lp_rgb(QLCG_BMAT_WOOD));
    qlcg_item_box(builder,.031,.39,0,.007,.27,.010,QLCG_BMAT_WOOD,qlcg_material_lp_rgb_shade(QLCG_BMAT_WOOD,.72));
    qlcg_item_prism(builder,center,.057,.057,QLCG_TORCH_BUNDLE_START,.9,7,
                    QLCG_BMAT_CLOTH,qlcg_material_lp_rgb(QLCG_BMAT_CLOTH));
    qlcg_item_prism(builder,center,QLCG_TORCH_BUNDLE_RADIUS,.065,.9,.99,7,
                    QLCG_BMAT_CLOTH,qlcg_material_lp_rgb_shade(QLCG_BMAT_CLOTH,.42));
    const LpRgb rope = qlcg_material_lp_rgb(QLCG_BMAT_ROPE);
    for (int i=0; i<3; ++i) {
        double y=.71+.064*i;
        qlcg_item_prism(builder,center,.064,.064,y,y+.026,7,QLCG_BMAT_ROPE,rope);
    }
}

void qlcg_item_torch_build(LpGeometry *geometry,QlcgBuildingMaterialSpan **spans,unsigned *span_count) {
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    qlcg_item_torch(&builder);
    if(!builder.failed) qlcg_lp_build(&builder.mesh,geometry);
    qlcg_lp_free(&builder.mesh);
    if(spans && span_count && geometry->index_count) {
        *spans=builder.spans;
        *span_count=builder.count;
    } else {
        free(builder.spans);
        if(spans) *spans=NULL;
        if(span_count) *span_count=0;
    }
}
