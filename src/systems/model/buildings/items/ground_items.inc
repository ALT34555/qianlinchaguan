enum { FOUNDATION_BASE=ORNAMENT_BASE+COUNT(ornaments) };
static const QlcgFoundationSpec default_foundation={400,400,10,25};

#define FOUNDATION(i,key,label) {.handle=FOUNDATION_BASE+i,.category=QLCG_ITEM_FOUNDATION, \
    .model={.id=key,.name=label,.unit_id=key,.pack="lot",.kind=QLCG_BUILDING_ITEM, \
    .plot_size={4,.25f,4},.bounds_min={-2,-.25f,-2},.bounds_max={2,.001f,2}}}
static QlcgBuildingItem foundations[]={
    FOUNDATION(0,"item_foundation_earth","泥土地基"),
    FOUNDATION(1,"item_foundation_rubble","石磊地基"),
    FOUNDATION(2,"item_foundation_white_stone","白石地基"),
    FOUNDATION(3,"item_foundation_timber","木架地基"),
    FOUNDATION(4,"item_foundation_bamboo","竹架地基"),
};
#undef FOUNDATION

enum { FLOOR_BASE=FOUNDATION_BASE+COUNT(foundations) };
#define FLOOR(i,key,label,sub) {.handle=FLOOR_BASE+i,.category=QLCG_ITEM_FLOOR_TILE,.subtype=QLCG_ITEM_FLOOR_##sub, \
    .model={.id=key,.name=label,.unit_id=key,.pack="lot",.kind=QLCG_BUILDING_ITEM,.material_price=1, \
    .plot_size={1,.116f,1},.bounds_min={-.5f,-.10f,-.5f},.bounds_max={.5f,.016f,.5f}}}
static QlcgBuildingItem floor_tiles[]={
    FLOOR(0,"item_floor_tile_wood","木",WOOD),
    FLOOR(1,"item_floor_tile_stone","石",STONE),
    FLOOR(2,"item_floor_tile_brick","砖",BRICK),
    FLOOR(3,"item_floor_tile_earth","泥沙",EARTH),
    FLOOR(4,"item_floor_tile_other","其它",OTHER),
};
#undef FLOOR

static LpGeometry foundation_meshes[COUNT(foundations)],floor_meshes[COUNT(floor_tiles)];

static int foundation_boxes(QlcgFoundationSpec spec,int style,BuildingCollider *boxes) {
    float hx=spec.width*.005f,hz=spec.depth*.005f,drop=spec.drop*.01f;
    if(style<3) {
        boxes[0]=(BuildingCollider){0,0,hx,hz,-drop,0,false};
        return 1;
    }
    const float deck=.085f,post=style==3?.085f:.061f;
    boxes[0]=(BuildingCollider){0,0,hx,hz,-deck,0,false};
    int columns=(int)ceilf(hx*.5f),rows=(int)ceilf(hz*.5f),count=1;
    for(int z=0;z<=rows;z++) for(int x=0;x<=columns;x++) {
        float at_x=(2.f*x/columns-1)*(hx-.15f),at_z=(2.f*z/rows-1)*(hz-.15f);
        boxes[count++]=(BuildingCollider){at_x,at_z,post,post,-drop,-deck,style==4};
    }
    return count;
}

enum { FOUNDATION_BOXES_MAX=1+9*9 };

static void foundation_mesh(QlcgItemBuilder *builder,int style,QlcgFoundationSpec spec) {
    static const QlcgBuildingMaterial materials[]={QLCG_BMAT_EARTH,QLCG_BMAT_STONE,QLCG_BMAT_STONE,QLCG_BMAT_WOOD,QLCG_BMAT_BAMBOO};
    const QlcgBuildingMaterial material=materials[style];
    LpRgb color=style==2?(LpRgb){212,211,194}:qlcg_material_lp_rgb(material);
    double hx=spec.width*.005,hz=spec.depth*.005,drop=spec.drop*.01;
    if(style<3) {
        double band=fmin(drop*.6,style==0?.06:.10),side=style==0?0:.026;
        qlcg_item_box(builder,0,-(drop+band)*.5,0,hx-side,(drop-band)*.5,hz-side,material,color);
        LpRgb tread=style==0?(LpRgb){149,119,83}:style==1?(LpRgb){157,155,142}:(LpRgb){229,228,213};
        qlcg_item_box(builder,0,(.001-band)*.5,0,hx,(.001+band)*.5,hz,material,tread);
        if(!style || drop<=band+.015) return;
        for(int side_index=0;side_index<4;side_index++) {
            bool along_x=!(side_index&1);
            double half=along_x?hx:hz,edge=along_x?hz:hx;
            double sign=side_index<2?1:-1;
            int columns=(int)ceil(2*half/(style==1?.52:.82));
            double cell=2*half/columns,height=fmin(.30,drop-band);
            for(int i=0;i<columns;i++) {
                double x=-half+cell*(i+.5),z=sign*(edge-.04);
                LpRgb rock=style==1?(i%2?(LpRgb){141,134,120}:(LpRgb){120,122,115}):
                    (i%2?(LpRgb){219,217,201}:(LpRgb){199,201,190});
                qlcg_item_box(builder,along_x?x:z,-band-height*.5,along_x?z:x,
                    along_x?cell*.47:.039,height*.48,along_x?.039:cell*.47,material,rock);
            }
        }
        return;
    }
    BuildingCollider boxes[FOUNDATION_BOXES_MAX];
    int count=foundation_boxes(spec,style,boxes);
    for(int i=1;i<count;i++) {
        const BuildingCollider *box=boxes+i;
        if(box->rounded)
            qlcg_item_prism(builder,(double[]){box->x,0,box->z},box->half_x,box->half_z,box->bottom,box->top,8,material,color);
        else qlcg_item_box(builder,box->x,(box->top+box->bottom)*.5,box->z,
            box->half_x,(box->top-box->bottom)*.5,box->half_z,material,color);
    }
    int boards=(int)ceil(2*hx/(style==3?.34:.16));
    double width=2*hx/boards;
    for(int i=0;i<boards;i++)
        qlcg_item_box(builder,-hx+width*(i+.5),-.042,0,width*.496,.043,hz,material,
            qlcg_material_lp_rgb_shade(material,.96+.07*(i%3)));
}

static void floor_tile_mesh(QlcgItemBuilder *builder,int style) {
    static const QlcgBuildingMaterial materials[]={QLCG_BMAT_WOOD,QLCG_BMAT_STONE,QLCG_BMAT_BRICK,QLCG_BMAT_EARTH,QLCG_BMAT_CERAMIC};
    QlcgBuildingMaterial material=materials[style];
    qlcg_item_box(builder,0,-.047,0,.5,.053,.5,material,qlcg_material_lp_rgb(material));
    int rows=style==0?5:style==2?4:style==1 || style==4?2:1;
    int columns=style==0 || style==3?1:style==2?4:2;
    for(int z=0;z<rows;z++) for(int x=0;x<columns;x++) {
        double shade=.99+.08*((z*13+x*5)%3);
        LpRgb color=style==4?(z==x?(LpRgb){82,142,148}:(LpRgb){174,193,172}):qlcg_material_lp_rgb_shade(material,shade);
        qlcg_item_box(builder,(x+.5)/columns-.5,.010,(z+.5)/rows-.5,
            .49/columns,.006,.49/rows,material,color);
    }
}

static bool build_ground_mesh(QlcgBuildingItem *item,LpGeometry *mesh,int style,const QlcgFoundationSpec *spec) {
    QlcgItemBuilder builder={0};
    qlcg_lp_init(&builder.mesh);
    if(spec) foundation_mesh(&builder,style,*spec);
    else floor_tile_mesh(&builder,style);
    if(!builder.failed) qlcg_lp_build(&builder.mesh,mesh);
    qlcg_lp_free(&builder.mesh);
    if(!mesh->index_count) {free(builder.spans);return false;}
    if(item->model.material_spans) free(builder.spans);
    else {
        item->model.material_spans=builder.spans;
        item->model.material_span_count=builder.count;
    }
    item->model.geometry=mesh;
    return true;
}
