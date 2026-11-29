typedef struct {
    double from_end, half_width;
    QlcgBuildingMaterial material;
    LpRgb color;
    bool upper;
    bool lobed;
    double shaft_fraction;
} PillarRing;

#define FOOT(y,r,m,red,green,blue) {y,r,QLCG_BMAT_##m,{red,green,blue},false}
#define HEAD(y,r,m,red,green,blue) {y,r,QLCG_BMAT_##m,{red,green,blue},true}
#define BAMBOO_END(y,r,upper,red,green,blue) {y,r,QLCG_BMAT_BAMBOO,{red,green,blue},upper,true}
#define SHAFT(f,y,r,m,red,green,blue,lobes) {y,r,QLCG_BMAT_##m,{red,green,blue},false,lobes,f}

static const PillarRing dark_timber_rings[] = {
    FOOT(0,.22,STONE,102,97,85), FOOT(.065,.22,STONE,102,97,85),
    FOOT(.093,.188,WOOD,101,84,65), FOOT(.155,.188,WOOD,101,84,65),
    FOOT(.18,.167,WOOD,101,84,65), HEAD(.17,.153,WOOD,93,77,60),
    HEAD(.137,.19,WOOD,84,70,56), HEAD(.06,.19,WOOD,84,70,56),
    HEAD(.038,.212,WOOD,92,76,59), HEAD(0,.212,WOOD,92,76,59),
};
static const PillarRing timber_rings[] = {
    FOOT(0,.25,STONE,123,119,103), FOOT(.066,.25,STONE,123,119,103),
    FOOT(.145,.196,STONE,136,129,111), FOOT(.183,.196,WOOD,121,87,59),
    FOOT(.218,.204,WOOD,121,87,59), FOOT(.248,.168,WOOD,142,104,71),
    HEAD(.205,.157,WOOD,113,77,50), HEAD(.178,.187,WOOD,110,77,48),
    HEAD(.095,.19,WOOD,110,77,48), HEAD(.065,.235,WOOD,118,82,52),
    HEAD(0,.235,WOOD,118,82,52),
};
static const PillarRing rammed_earth_rings[] = {
    FOOT(0,.29,STONE,114,105,91), FOOT(.12,.29,STONE,114,105,91),
    FOOT(.17,.268,PLASTER,129,114,93), FOOT(.205,.272,PLASTER,129,114,93),
    FOOT(.23,.239,EARTH,180,154,117), HEAD(.18,.224,EARTH,171,145,110),
    HEAD(.146,.255,EARTH,166,135,99), HEAD(.118,.255,EARTH,156,125,89),
    HEAD(.084,.29,EARTH,156,125,89), HEAD(.026,.29,EARTH,164,135,99),
    HEAD(0,.266,EARTH,164,135,99),
};
static const PillarRing blue_brick_rings[] = {
    FOOT(0,.25,BRICK,93,100,107), FOOT(.065,.25,BRICK,93,100,107),
    FOOT(.083,.223,BRICK,108,115,122), FOOT(.142,.223,BRICK,82,89,96),
    FOOT(.15,.216,BRICK,82,89,96), FOOT(.16,.223,BRICK,100,108,115),
    FOOT(.223,.223,BRICK,100,108,115), FOOT(.252,.238,BRICK,105,112,117),
    FOOT(.29,.238,PLASTER,238,234,222), FOOT(.317,.168,PLASTER,238,234,222),
    HEAD(.171,.168,PLASTER,227,224,213), HEAD(.143,.205,PLASTER,239,235,224),
    HEAD(.089,.205,BRICK,86,94,102), HEAD(.066,.23,BRICK,95,103,110),
    HEAD(0,.23,BRICK,95,103,110),
};
static const PillarRing clay_brick_rings[] = {
    FOOT(0,.25,BRICK,164,116,76), FOOT(.069,.25,BRICK,170,122,79),
    FOOT(.088,.23,BRICK,144,101,67), FOOT(.101,.243,BRICK,184,133,86),
    FOOT(.171,.243,BRICK,184,133,86), FOOT(.19,.214,BRICK,151,107,70),
    FOOT(.204,.226,BRICK,196,153,104), FOOT(.288,.226,BRICK,185,119,76),
    FOOT(.309,.203,BRICK,196,153,104), HEAD(.22,.203,BRICK,181,128,86),
    HEAD(.201,.219,BRICK,192,144,93), HEAD(.132,.219,BRICK,154,112,76),
    HEAD(.109,.25,BRICK,178,121,76), HEAD(.043,.25,BRICK,185,132,82),
    HEAD(0,.223,BRICK,185,132,82),
};
static const PillarRing cut_stone_rings[] = {
    FOOT(0,.27,STONE,124,130,122), FOOT(.09,.27,STONE,124,130,122),
    FOOT(.175,.218,STONE,132,137,128), FOOT(.219,.202,STONE,143,147,136),
    FOOT(.247,.207,STONE,141,145,135), FOOT(.284,.172,STONE,139,142,133),
    HEAD(.223,.159,STONE,149,149,137), HEAD(.145,.221,STONE,143,145,133),
    HEAD(.115,.221,STONE,129,135,125), HEAD(.084,.248,STONE,133,138,129),
    HEAD(.034,.248,STONE,141,145,135), HEAD(0,.215,STONE,141,145,135),
};
static const PillarRing tiled_plaster_rings[] = {
    FOOT(0,.255,STONE,112,118,122), FOOT(.167,.255,STONE,112,118,122),
    FOOT(.189,.27,STONE,126,134,141), FOOT(.231,.27,PLASTER,243,239,232),
    FOOT(.255,.205,PLASTER,243,239,232), HEAD(.178,.205,PLASTER,243,239,232),
    HEAD(.151,.241,TILE,69,89,98), HEAD(.119,.30,TILE,69,89,98),
    HEAD(.079,.30,TILE,75,94,101), HEAD(.017,.22,TILE,80,99,106),
    HEAD(0,.164,TILE,80,99,106),
};
static const PillarRing bamboo_rings[] = {
    FOOT(0,.224,WOOD,77,54,41), FOOT(.09,.224,WOOD,77,54,41),
    FOOT(.115,.205,WOOD,86,63,45), FOOT(.163,.205,WOOD,86,63,45),
    BAMBOO_END(.18,.174,false,183,145,85), BAMBOO_END(.203,.170,false,212,187,119),
    FOOT(.212,.194,ROPE,132,99,58), FOOT(.226,.204,ROPE,144,109,66),
    FOOT(.251,.204,ROPE,86,60,38), FOOT(.258,.196,ROPE,130,95,56),
    FOOT(.271,.204,ROPE,148,111,65), FOOT(.297,.204,ROPE,110,77,44),
    BAMBOO_END(.314,.171,false,217,191,120), BAMBOO_END(.34,.167,false,217,191,120),
    SHAFT(.22,-.020,.167,BAMBOO,209,184,115,true),
    SHAFT(.22,-.008,.179,BAMBOO,164,132,82,true),
    SHAFT(.22,.008,.179,BAMBOO,200,169,100,true),
    SHAFT(.22,.020,.167,BAMBOO,221,194,122,true),
    SHAFT(.5,-.046,.167,BAMBOO,211,185,117,true),
    SHAFT(.5,-.036,.204,ROPE,135,100,58,false),
    SHAFT(.5,-.023,.210,ROPE,152,115,70,false),
    SHAFT(.5,-.004,.210,ROPE,82,60,39,false),
    SHAFT(.5,.004,.198,ROPE,127,90,51,false),
    SHAFT(.5,.016,.210,ROPE,145,107,63,false),
    SHAFT(.5,.038,.210,ROPE,111,78,45,false),
    SHAFT(.5,.053,.167,BAMBOO,221,192,120,true),
    SHAFT(.8,-.020,.167,BAMBOO,213,188,118,true),
    SHAFT(.8,-.008,.179,BAMBOO,166,133,84,true),
    SHAFT(.8,.008,.179,BAMBOO,203,171,105,true),
    SHAFT(.8,.020,.167,BAMBOO,214,188,119,true),
    BAMBOO_END(.34,.167,true,208,182,112), BAMBOO_END(.317,.171,true,208,182,112),
    HEAD(.3,.199,ROPE,133,99,57), HEAD(.287,.207,ROPE,149,113,68),
    HEAD(.261,.207,ROPE,86,62,40), HEAD(.253,.197,ROPE,128,94,54),
    HEAD(.239,.207,ROPE,147,109,63), HEAD(.212,.207,ROPE,113,80,46),
    BAMBOO_END(.193,.172,true,224,201,145),
    HEAD(.169,.196,WOOD,77,54,41), HEAD(.082,.235,WOOD,77,54,41),
    HEAD(.049,.235,WOOD,87,63,46), HEAD(0,.213,WOOD,87,63,46),
};
static const PillarRing indigo_timber_rings[] = {
    FOOT(0,.245,WOOD,54,49,85), FOOT(.084,.245,WOOD,54,49,85),
    FOOT(.12,.218,WOOD,65,57,96), FOOT(.167,.218,BRASS,136,106,71),
    FOOT(.178,.206,BRASS,136,106,71), FOOT(.197,.206,WOOD,54,49,85),
    FOOT(.233,.177,WOOD,54,49,85), HEAD(.224,.177,WOOD,62,53,91),
    HEAD(.182,.202,PLASTER,186,164,180), HEAD(.159,.202,BRASS,143,114,81),
    HEAD(.139,.216,WOOD,64,55,95), HEAD(.091,.238,WOOD,54,49,85),
    HEAD(.041,.238,WOOD,60,54,90), HEAD(0,.218,WOOD,60,54,90),
};

#undef FOOT
#undef HEAD
#undef BAMBOO_END
#undef SHAFT

typedef struct {
    const PillarRing *rings;
    int count;
    double chamfer;
    bool bundle;
} PillarProfile;

static const PillarProfile pillar_profiles[] = {
    {dark_timber_rings, COUNT(dark_timber_rings), .13},
    {timber_rings, COUNT(timber_rings), .23},
    {rammed_earth_rings, COUNT(rammed_earth_rings), .07},
    {blue_brick_rings, COUNT(blue_brick_rings), .10},
    {clay_brick_rings, COUNT(clay_brick_rings), .06},
    {cut_stone_rings, COUNT(cut_stone_rings), .54},
    {tiled_plaster_rings, COUNT(tiled_plaster_rings), .11},
    {bamboo_rings, COUNT(bamboo_rings), 0., true},
    {indigo_timber_rings, COUNT(indigo_timber_rings), .36},
};

enum { PILLAR_BEVEL_POINTS=8, PILLAR_BUNDLE_POINTS=16 };
static const double bamboo_end=.34;

/* 四根圆竹成束并保留沿柱凹槽 */
static void bamboo_profile_ring(const PillarRing *ring,double y,double out[PILLAR_BUNDLE_POINTS][3]) {
    const double quarter[][2]={{.804165739,0},{1,.43},{.833050865,.833050865},{.43,1}};
    for(int j=0;j<COUNT(quarter);j++) {
        double x=quarter[j][0],z=quarter[j][1];
        double radius=ring->half_width;
        if(!ring->lobed) radius/=hypot(x,z);
        x*=radius;z*=radius;
        for(int q=0;q<4;q++) {
            int i=q*COUNT(quarter)+j;
            out[i][0]=x;out[i][1]=y;out[i][2]=z;
            double next=-z;z=x;x=next;
        }
    }
}

static void pillar_ring(const PillarRing *ring,double height,const PillarProfile *profile,double out[PILLAR_BUNDLE_POINTS][3]) {
    const double r=ring->half_width,t=r*(1-profile->chamfer);
    double y=ring->upper?height-ring->from_end:ring->from_end;
    if(ring->shaft_fraction) y+=bamboo_end+(height-2*bamboo_end)*ring->shaft_fraction;
    if(profile->bundle) {
        bamboo_profile_ring(ring,y,out);
        return;
    }
    const double points[][2]={{-t,-r},{t,-r},{r,-t},{r,t},{t,r},{-t,r},{-r,t},{-r,-t}};
    for(int i=0;i<COUNT(points);i++) {
        out[i][0]=points[i][0];
        out[i][1]=y;
        out[i][2]=points[i][1];
    }
}

static void pillar_mesh(QlcgItemBuilder *builder,int style,double height) {
    const PillarProfile *profile=pillar_profiles+style;
    const PillarRing *ring=profile->rings;
    int sides=profile->bundle?PILLAR_BUNDLE_POINTS:PILLAR_BEVEL_POINTS;
    double previous[PILLAR_BUNDLE_POINTS][3],next[PILLAR_BUNDLE_POINTS][3];
    pillar_ring(ring,height,profile,previous);
    for(int i=1;i<sides-1;i++)
        qlcg_item_triangle(builder,previous[0],previous[i],previous[i+1],ring->material,ring->color);
    for(int n=1;n<profile->count;n++,ring++) {
        pillar_ring(ring+1,height,profile,next);
        for(int i=0;i<sides;i++) {
            int j=(i+1)%sides;
            LpRgb color=ring->color;
            if(ring->lobed) {
                const double shade[]={.88,1.04,.96,1.08};
                double s=shade[i/4];
                color.r*=s;color.g*=s;color.b*=s;
            }
            qlcg_item_quad(builder,previous[i],next[i],next[j],previous[j],ring->material,color);
        }
        memcpy(previous,next,(size_t)sides*sizeof(*previous));
    }
    for(int i=1;i<sides-1;i++)
        qlcg_item_triangle(builder,previous[0],previous[i+1],previous[i],ring->material,ring->color);
}
